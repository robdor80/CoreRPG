#include "development_internal.hpp"
#include <algorithm>
#include <limits>

namespace corerpg::psych::detail::development {
bool valid(const Profile& p) noexcept {
    if (!p.id || !p.version || p.type.empty() || p.type.size() > 64 || p.gates.size() > 256)
        return false;
    for (unsigned n = 0; n < p.axes.size(); ++n) {
        const auto& a = p.axes[n];
        if (!a.subsystem || !a.denominator || a.rate < 0 || a.maximum < 0 ||
            a.unit.empty() || a.unit.size() > 64 || a.count > a.thresholds.size() ||
            (n == 0 && (!a.rate || a.count))) return false;
        for (unsigned m = 0; m < n; ++m)
            if (p.axes[m].subsystem == a.subsystem) return false;
        I previous = 0;
        for (unsigned m = 0; m < a.thresholds.size(); ++m) {
            const auto v = a.thresholds[m];
            if (m < a.count) {
                if (v <= previous || v > a.maximum) return false;
                previous = v;
            } else if (v) return false;
        }
    }
    U previous{};
    for (const auto& g : p.gates) {
        if (g.action <= previous || g.first > g.last || g.last > p.axes[1].count)
            return false;
        previous = g.action;
    }
    return true;
}
bool valid(const Profile& p, const Admission& a) noexcept {
    if (!valid(p) || p.id != a.profile || !a.owner.is_valid()) return false;
    switch (a.origin) {
    case Origin::known: if (!a.source || a.precision) return false; break;
    case Origin::estimated: if (!a.source || !a.precision) return false; break;
    case Origin::unknown: if (a.source || a.precision || a.initial[0]) return false; break;
    default: return false;
    }
    for (unsigned i = 0; i < a.initial.size(); ++i)
        if (a.initial[i] < 0 || a.initial[i] > p.axes[i].maximum) return false;
    return true;
}
std::optional<I> project(I value, I rate, I maximum, U delta) noexcept {
    if (value < 0 || rate < 0 || maximum < value) return {};
    if (!rate) return value;
    if (delta > static_cast<U>((maximum - value) / rate)) return {};
    return value + static_cast<I>(delta) * rate;
}
U safe_until(I value, I rate, I maximum, U tick) noexcept {
    if (!project(value, rate, maximum, 0)) return 0;
    if (!rate) return UINT64_MAX;
    const auto duration = static_cast<U>((maximum - value) / rate);
    return duration > UINT64_MAX - tick ? UINT64_MAX : tick + duration;
}
Exact split(I numerator, std::uint32_t denominator) noexcept {
    return {numerator / denominator, static_cast<std::uint32_t>(numerator % denominator), denominator};
}
const Profile* State::profile(U id) const noexcept {
    const auto at = std::ranges::lower_bound(profiles, id, {}, &Profile::id);
    return at != profiles.end() && at->id == id ? &*at : nullptr;
}
// Canonical immutable pack binding. Explicit LE fields, no ABI-dependent bytes.
// This binds configuration only; individual state is deliberately NOT encoded.
std::vector<std::uint8_t> binding(std::span<const Profile> profiles) {
    if (profiles.empty() || profiles.size() > 256) return {};
    std::vector<std::uint8_t> out{'C','R','P','G','D','E','V',1};
    const auto append = [&](U v, unsigned bytes) {
        for (unsigned i = 0; i < bytes; ++i) out.push_back(static_cast<std::uint8_t>(v >> (8*i)));
    };
    const auto str = [&](const std::string& value) {
        append(value.size(), 1);
        out.insert(out.end(), value.begin(), value.end());
    };
    append(profiles.size(), 2);
    U previous{};
    for (const auto& p : profiles) {
        if (!valid(p) || p.id <= previous) return {};
        previous = p.id;
        append(p.id, 8); append(p.version, 4); str(p.type);
        for (const auto& a : p.axes) {
            append(a.subsystem, 4); append(a.denominator, 4);
            append(static_cast<U>(a.rate),8); append(static_cast<U>(a.maximum),8);
            append(a.count,1);
            for (const auto v : a.thresholds) append(static_cast<U>(v),8);
            str(a.unit);
        }
        append(p.gates.size(),2);
        for (const auto& g : p.gates) { append(g.action,8); append(g.first,1); append(g.last,1); }
    }
    return out;
}
} // namespace corerpg::psych::detail::development

#include "psychology_internal.hpp"
#include "agenda_internal.hpp"
#include <bit>
namespace corerpg::psych::detail {
using enum TimelineStatus;
namespace {
const development::AxisRule* axis_for(const development::Profile& p, std::uint32_t subsystem) noexcept {
    const auto at = std::ranges::find(p.axes, subsystem, &development::AxisRule::subsystem);
    return at == p.axes.end() ? nullptr : &*at;
}
const AgendaTemporalChange* direct_edit(const AgendaRequest& request) noexcept {
    const auto* edit = std::get_if<AgendaTemporalChange>(&request.payload);
    return edit && !edit->dependency ? edit : nullptr;
}
U deadline(const TemporalAnchor& a) noexcept {
    return development::safe_until(a.definition.value, a.definition.rule.rate, a.definition.rule.maximum, a.tick);
}
// A sealed mortality clock owns an immutable crossing and the following
// control. Always use the trusted initial anchor, even after its wake ran.
bool seed_margin(development::State& dev, const bonds::Seal& seal) noexcept {
    dev.unclocked = 0;
    dev.last_sealed_control = 0;
    for (const auto& member : seal.members)
        if (member.second != typed::Lifecycle::deceased) ++dev.unclocked;
    for (const auto& [slot, anchor] : seal.vital_anchors) {
        const auto key = corerpg::detail::plan(anchor, slot).key;
        if (!dev.unclocked || !key || key->due <= seal.tick || key->due >= UINT64_MAX - 1) return false;
        --dev.unclocked;
        dev.last_sealed_control = std::max(dev.last_sealed_control, key->due + 1);
    }
    return !dev.unclocked || !seal.vital->rules.empty();
}
bool room(U last, U tick, U sealed, U count, U additions = 0) noexcept {
    const U start = std::max(tick, sealed);
    return start <= last && count <= last - start && additions <= last - start - count;
}
bool add_axis(development::State& dev, std::optional<U> control, U last, std::uint32_t slot) {
    if (control) return last >= *control;
    return dev.deadlines.emplace(last, slot).second;
}
bool rate_fits(const development::State& dev, std::optional<U> control, U last, U tick) noexcept {
    // The edit runs after autonomous priority. Keep the next source key
    // accessible even when there is no pending proof at this tick.
    if (control) return tick < *control && last >= *control;
    return tick != UINT64_MAX && room(last, tick + 1, dev.last_sealed_control, dev.unclocked);
}
bool approve_anchor(const WorldState&, const TemporalEnrollment&) noexcept { return true; }
}
bool development::State::covers(U tick, U additions) const noexcept {
    return deadlines.empty() || room(deadlines.begin()->first, tick, last_sealed_control, unclocked, additions);
}
bool development::State::blocks_late_key(AgendaKey key) const noexcept {
    return key.priority > AgendaClass::autonomous && key.due != UINT64_MAX &&
        covers(key.due) && !covers(key.due + 1);
}
std::optional<U> Root::development_control(EntityId owner) const noexcept {
    if (!seal->vital->subsystem) return {};
    const auto slot = timeline.temporal_slots_.find({owner, seal->vital->subsystem});
    if (slot == timeline.temporal_slots_.end()) return {};
    const auto& clocks = seal->vital_anchors;
    const auto it = std::ranges::lower_bound(clocks, slot->second, {},
        &std::pair<std::uint32_t, TemporalAnchor>::first);
    // verify_vital_anchors and seed_margin have established the correspondence.
    if (it == clocks.end() || it->first != slot->second) return {};
    const auto key = corerpg::detail::plan(it->second, it->first).key;
    return key ? std::optional<U>{key->due + 1} : std::nullopt;
}
bool Root::development_allows_admission(const development::State& dev, U additions) const noexcept {
    const U tick = timeline.now();
    const auto& frontier = timeline.state_.frontier;
    const bool past_source = frontier && frontier->due == tick && frontier->priority > AgendaClass::autonomous;
    if (past_source || vital_pending())
        return tick != UINT64_MAX && dev.covers(tick + 1, additions);
    return dev.covers(tick, additions);
}
bool Root::development_activation_cut(std::span<const development::Profile> profiles,
                                      const bonds::Authority& authority) const noexcept {
    if (!preparing.expired() || pending_choice || vital_due() || current() ||
        timeline.advancing_ || timeline.state_.continuation ||
        (!timeline.queue_.empty() && timeline.queue_.front().due <= timeline.now()))
        return false;
    // The seal precedes individual admissions, so reserve the bound axes of
    // every potential living member of the corresponding type, including
    // unknown chronology. An ordinary edit already queued for one of those
    // identities cannot acquire development's admission-time credentials.
    // Do not guess individual permissions or consume/ignore pending work.
    for (const auto& [id, record] : timeline.pending_) {
        (void)id;
        const auto* edit = direct_edit(record.request);
        if (!edit) continue;
        const auto owner = typed::TypedState::entity(world, edit->identity.owner);
        if (!owner || owner->lifecycle == typed::Lifecycle::deceased ||
            !authority.member(edit->identity.owner, owner->type))
            continue;
        if (std::ranges::any_of(profiles, [&](const auto& p) {
                return owner->type.value() == p.type && axis_for(p, edit->identity.subsystem);
            }))
            return false;
    }
    return true;
}
TimelineStatus Root::activate_development(Campaign& campaign, std::span<const development::Profile> profiles,
                                          std::span<const development::Admission> rows) {
    auto* r = campaign.root.get();
    if (!r || !r->seal || !r->seal->vital || !r->development_pending || r->development_state ||
        r->timeline.now() != r->seal->tick || r->world.revision() != r->seal->revision ||
        r->timeline.last_id_ != r->seal->migration.activation_id ||
        !r->seal->authority->available(r->seal->lineage) || rows.empty())
        return authorization_required;
    try {
        const auto bound = development::binding(profiles);
        const auto mortality = r->seal->vital->binding();
        const View manifest = r->seal->independent_vital ? View(r->seal->vital_manifest) :
            r->adaptation ? View(*r->adaptation) : View{};
        if (bound.empty() || manifest.size() < bound.size() + mortality.size() ||
            !std::ranges::equal(manifest.subspan(manifest.size()-mortality.size()-bound.size(), bound.size()), bound))
            return authorization_required;
        if (!r->development_activation_cut(profiles, *r->seal->authority))
            return authorization_required;
        auto state = std::make_unique<development::State>();
        state->profiles.assign(profiles.begin(), profiles.end());
        if (!seed_margin(*state, *r->seal)) return limit_exceeded;
        auto staged = r->timeline;
        const auto& config = *staged.state_.agenda;
        // Count configuration once, plus bounded owner rows. The packed
        // profile binding is also held by the sealed manifest.
        if (rows.size() > config.entry_bytes / development::row_charge)
            return limit_exceeded;
        const U overhead = development::frame_charge + bound.size() + rows.size() * development::row_charge;
        if (overhead > config.entry_bytes - staged.charged_bytes_ - staged.reserved_crossings_)
            return limit_exceeded;
        staged.charged_bytes_ += overhead;
        staged.state_.development_charge = overhead;
        std::set<TemporalIdentity> pending_edits;
        for (const auto& [id, record] : staged.pending_)
            if (const auto* edit = direct_edit(record.request))
                pending_edits.insert(edit->identity);
        EntityId previous;
        for (const auto& a : rows) {
            const auto* p = state->profile(a.profile);
            const auto entity = typed::TypedState::entity(r->world, a.owner);
            if (!p || !development::valid(*p, a) || (previous.is_valid() && a.owner <= previous) ||
                !entity || entity->lifecycle == typed::Lifecycle::deceased ||
                entity->type.value() != p->type ||
                !r->seal->authority->member(a.owner, entity->type) ||
                !r->seal->authority->admit_development(r->seal->lineage, a))
                return authorization_required;
            previous = a.owner;
            const auto control = r->development_control(a.owner);
            development::Row row;
            row.profile = a.profile; row.origin = a.origin; row.source = a.source; row.precision = a.precision; row.initial = a.initial;
            for (unsigned n = 0; n < p->axes.size(); ++n) {
                const auto& rule = p->axes[n];
                const TemporalIdentity identity{a.owner, rule.subsystem};
                // Even an unknown chronological coordinate is reserved.
                if (r->vital_reserved(identity) || staged.temporal_slots_.contains(identity))
                    return key_conflict;
                if (pending_edits.contains(identity)) return key_conflict;
                if (!n && a.origin == development::Origin::unknown) continue;
                TemporalEnrollment e{identity,
                    TemporalRule{rule.rate, 0, rule.maximum, 1, true, rule.count, rule.thresholds},
                    a.initial[n], {}};
                const auto slot = static_cast<std::uint32_t>(staged.state_.anchors.size());
                const auto status = staged.enroll_temporal(r->world, e, approve_anchor);
                if (status != completed) return status;
                row.slots[n] = slot;
                const auto last = deadline(staged.state_.anchors[slot]);
                if (!add_axis(*state, control, last, slot)) return limit_exceeded;
            }
            state->rows.emplace(a.owner, row);
        }
        // Keep the entire terminal and exit envelope, including global IDs.
        const U crossings = staged.reserved_crossings_ / corerpg::detail::crossing_charge;
        if (crossings > UINT64_MAX - staged.last_id_ ||
            !r->fits_bonds(r->ledger, staged.charged_bytes_ - r->ledger.bytes + staged.reserved_crossings_,
                staged.last_id_ + crossings, r->world.revision())) return limit_exceeded;
        if (!r->development_allows_admission(*state, 0)) return limit_exceeded;
        staged.state_.development_frozen.resize(staged.state_.anchors.size());
        r->timeline.swap(staged);
        r->development_state.swap(state);
        r->development_pending = false;
        return completed;
    } catch (const std::bad_alloc&) { return allocation_failure; }
      catch (const std::length_error&) { return capacity_failure; }
}
bool Root::development_reserved(TemporalIdentity identity) const noexcept {
    if (!development_state) return false;
    const auto row = development_state->rows.find(identity.owner);
    return row != development_state->rows.end() &&
        axis_for(*development_state->profile(row->second.profile), identity.subsystem);
}
bool Root::development_edit_allowed(const AgendaRequest& req, bool execution) const noexcept {
    const auto* edit = std::get_if<AgendaTemporalChange>(&req.payload);
    if (!edit || !development_reserved(edit->identity)) return true;
    const auto& row = development_state->rows.find(edit->identity.owner)->second;
    const auto* p = development_state->profile(row.profile);
    const auto* rule = axis_for(*p, edit->identity.subsystem);
    if (execution) {
        const auto control = development_control(edit->identity.owner);
        const auto expected = development_state->pending_generations.find(req.key.id);
        const auto slot = timeline.temporal_slots_.find(edit->identity);
        if (expected == development_state->pending_generations.end() ||
            slot == timeline.temporal_slots_.end() ||
            expected->second != timeline.state_.anchors[slot->second].generation ||
            (!control && !development_state->deadlines.contains({deadline(timeline.state_.anchors[slot->second]), slot->second})))
            return false;
        const auto& anchor = timeline.state_.anchors[slot->second];
        const auto value = development::project(anchor.definition.value, anchor.definition.rule.rate,
            anchor.definition.rule.maximum, req.key.due - anchor.tick);
        if (!value) return false;
        const auto last = development::safe_until(*value, edit->rate, rule->maximum, req.key.due);
        if (!rate_fits(*development_state, control, last, req.key.due)) return false;
    }
    // Chronology never stops; rate edits address one exact live segment.
    return !row.death_tick && rule != &p->axes[0] && !edit->dependency &&
        !edit->replace_dependencies && edit->dependencies == TemporalDependencies{} &&
        edit->minimum == 0 && edit->maximum == rule->maximum && edit->rate >= 0 &&
        seal->authority->available(seal->lineage) && seal->authority->change_development(seal->lineage, req);
}
TimelineStatus Root::schedule_development(const AgendaRequest& req) {
    if (!development_edit_allowed(req)) return authorization_required;
    if (timeline.find(req.key.id)) return timeline.schedule(world, req);
    const auto& edit = std::get<AgendaTemporalChange>(req.payload);
    const auto slot = timeline.temporal_slots_.find(edit.identity);
    if (slot == timeline.temporal_slots_.end()) return invalid_request;
    const auto limit = timeline.state_.agenda->entry_bytes;
    if (development::request_charge > limit - timeline.charged_bytes_ - timeline.reserved_crossings_)
        return limit_exceeded;
    try {
        const auto generation = timeline.state_.anchors[slot->second].generation;
        if (!development_state->pending_generations.emplace(req.key.id, generation).second)
            return key_conflict;
        timeline.charged_bytes_ += development::request_charge;
        timeline.state_.development_charge += development::request_charge;
        try {
            const auto result = timeline.schedule(world, req);
            if (result != completed) development_rate_finished(req.key.id);
            return result;
        } catch (...) {
            development_rate_finished(req.key.id);
            throw;
        }
    } catch (const std::bad_alloc&) { return allocation_failure; }
      catch (const std::length_error&) { return capacity_failure; }
}
void Root::development_rate_finished(U id) noexcept {
    if (development_state && development_state->pending_generations.erase(id)) {
        timeline.charged_bytes_ -= development::request_charge;
        timeline.state_.development_charge -= development::request_charge;
    }
}
std::optional<U> Root::development_deadline(TemporalIdentity identity) const noexcept {
    if (!development_reserved(identity) || development_control(identity.owner)) return {};
    const auto slot = timeline.temporal_slots_.find(identity);
    if (slot == timeline.temporal_slots_.end()) return {};
    return deadline(timeline.state_.anchors[slot->second]);
}
void Root::development_rekey(TemporalIdentity identity, U old) noexcept {
    const auto slot = timeline.temporal_slots_.find(identity)->second;
    auto node = development_state->deadlines.extract({old, slot});
    if (node.empty()) std::terminate(); // writer invariant: checked before the edit
    node.value().first = deadline(timeline.state_.anchors[slot]);
    development_state->deadlines.insert(std::move(node));
}
void Root::development_crossing(const AgendaRecord& event) noexcept {
    const auto* c = std::get_if<AgendaTemporalCrossing>(&event.request.payload);
    if (!c || !development_reserved({event.request.actor, c->subsystem})) return;
    development_state->rows.find(event.request.actor)->second.last_transition = event.request.key.id;
}
void Root::development_death(EntityId actor, U tick, U cause) noexcept {
    if (!development_state) return;
    // Called exactly once per confirmed death. No row is required to
    // release a domain member's temporal guarantee.
    if (!development_control(actor)) --development_state->unclocked;
    auto i = development_state->rows.find(actor);
    if (i == development_state->rows.end() || i->second.death_tick) return;
    auto& row = i->second;
    for (const auto slot : row.slots) {
        if (slot == UINT32_MAX) continue;
        const auto& a = timeline.state_.anchors[slot];
        development_state->deadlines.erase({deadline(a), slot});
        timeline.reserved_crossings_ -= corerpg::detail::plan(a, slot).crossings * corerpg::detail::crossing_charge;
        timeline.update_wake(slot, {});
        timeline.state_.development_frozen[slot] = 1;
    }
    row.death_tick = tick;
    row.last_transition = cause;
    if (timeline.state_.continuation) {
        if (timeline.queue_.empty() || timeline.queue_.front().due > timeline.state_.continuation->horizon)
            timeline.state_.continuation.reset();
        else timeline.state_.continuation->next = timeline.queue_.front();
    }
}
bool Root::development_allows_tick(U tick) const noexcept {
    return !development_state || development_state->covers(tick);
}
bool Root::development_allows_origin(U tick, EntityId subject, bool terminal) const noexcept {
    return !development_state || development_origin_fits(*development_state, tick, subject, terminal);
}
bool Root::development_origin_fits(const development::State& dev, U tick, EntityId subject, bool terminal) const noexcept {
    if (tick == UINT64_MAX) return false;
    // At t an independent terminal source may spend exactly its own tick:
    // D - t >= N implies D - (t + 1) >= N - 1. No other death is assumed.
    // Reversible sources do not release anything. Sealed controls already
    // fit through last_sealed_control, even in a mixed domain.
    const bool spends = terminal && !development_control(subject);
    return dev.covers(spends ? tick : tick + 1);
}
bool Root::development_allows_frontier(const development::State* dev, U tick, const AgendaRecord* proof) const noexcept {
    if (!dev || dev->covers(tick)) return true;
    // Earlier control keys may run on an authenticated H1's due tick
    // without borrowing the margin of another living member.
    if (!proof || proof->request.key.due == UINT64_MAX || proof->request.key.due + 1 != tick) return false;
    const auto origin = vital_origin(*proof);
    return origin && development_origin_fits(*dev, proof->request.key.due, origin->subject, origin->cause == 1);
}
bool Root::development_action_allowed(EntityId actor, U action) const noexcept {
    return development_action_allowed(actor, action, timeline.now());
}
bool Root::development_action_allowed(EntityId actor, U action, U tick) const noexcept {
    if (!development_state) return true;
    const auto it = development_state->rows.find(actor);
    if (it == development_state->rows.end()) return true;
    const auto& row = it->second;
    if (row.death_tick) return false;
    const auto* p = development_state->profile(row.profile);
    const auto gate = std::ranges::lower_bound(p->gates, action, {}, &development::Gate::action);
    if (gate == p->gates.end() || gate->action != action) return true;
    const auto slot = row.slots[1];
    const auto& anchor = timeline.state_.anchors[slot];
    // Existing agenda priorities stay unchanged. A dependent act cannot use
    // either stale or speculative eligibility while a crossing is due.
    const auto next = corerpg::detail::plan(anchor, slot).key;
    if (next && next->due <= tick) return false;
    const auto stage = std::popcount(anchor.sides);
    return stage >= gate->first && stage <= gate->last;
}
bool Root::development_read_allowed(EntityId principal, EntityId owner) const noexcept {
    // The permission is independent of whether the private row exists.
    // An empty institutional slot has no owner and exposes no profile.
    return !development_state || !owner.is_valid() ||
        (seal->authority->available(seal->lineage) && seal->authority->read_development(seal->lineage, principal, owner));
}
std::optional<development::Reading> Root::read_development(EntityId principal, EntityId owner) const noexcept {
    if (!development_state || partial() || !development_read_allowed(principal, owner)) return {};
    const auto it = development_state->rows.find(owner);
    if (it == development_state->rows.end()) return {};
    const auto& row = it->second;
    const auto* p = development_state->profile(row.profile);
    const auto tick = row.death_tick.value_or(timeline.now());
    development::Reading value{row.origin, row.source, row.precision, row.last_transition, {},
        {}, {}, static_cast<std::uint8_t>(std::popcount(timeline.state_.anchors[row.slots[1]].sides)), bool(row.death_tick)};
    for (unsigned n = 0; n < row.slots.size(); ++n) {
        if (row.slots[n] == UINT32_MAX) continue;
        const auto& a = timeline.state_.anchors[row.slots[n]];
        const auto v = development::project(a.definition.value, a.definition.rule.rate, a.definition.rule.maximum, tick-a.tick);
        if (!v) return {};
        const auto exact = development::split(*v, p->axes[n].denominator);
        if (!n) value.chronology = exact;
        else if (n == 1) value.maturation = exact;
        else value.biology = exact;
    }
    return value;
}
std::optional<std::int64_t> Root::development_measure(TemporalIdentity id, U tick,
        std::string_view unit, unsigned scale) const noexcept {
    if (!development_reserved(id)) return {};
    const auto& row = development_state->rows.find(id.owner)->second;
    const auto* rule = axis_for(*development_state->profile(row.profile), id.subsystem);
    // Body uses decimal places 0..3. Round down only at this read boundary;
    // exact fractional coordinates remain intact in their temporal anchors.
    if (rule->unit != unit || scale > 3) return {};
    const auto it = timeline.temporal_slots_.find(id);
    if (it == timeline.temporal_slots_.end()) return {};
    const auto& a = timeline.state_.anchors[it->second];
    tick = std::min(tick, row.death_tick.value_or(tick));
    if (tick < a.tick) return {};
    const auto v = development::project(a.definition.value, a.definition.rule.rate, a.definition.rule.maximum, tick-a.tick);
    if (!v) return {};
    U factor = 1;
    for (unsigned n = 0; n < scale; ++n) factor *= 10;
    const auto exact = development::split(*v, rule->denominator);
    if (static_cast<U>(exact.whole) > static_cast<U>(INT32_MAX) / factor) return {};
    const auto subunits = static_cast<U>(exact.whole) * factor +
        static_cast<U>(exact.remainder) * factor / exact.denominator;
    return subunits <= INT32_MAX ? std::optional{static_cast<std::int64_t>(subunits)} : std::nullopt;
}
} // namespace corerpg::psych::detail

#include "persistence_internal.hpp"
#include "initiative_agenda.hpp"
namespace corerpg::psych::detail::development {
namespace {
using Bytes = std::vector<std::uint8_t>;
using View = std::span<const std::uint8_t>;
constexpr std::array<std::uint8_t,8> magic{'C','R','P','G','D','V','P','1'};
constexpr std::array<std::uint8_t,8> profile_magic{'C','R','P','G','D','E','V',1};
void put(Bytes& out, U v, unsigned n) {
    for (unsigned i=0;i<n;++i) out.push_back(static_cast<std::uint8_t>(v>>(8*i)));
}
void patch(Bytes& out, std::size_t offset, U v, unsigned n) {
    for (unsigned i=0;i<n;++i) out[offset+i]=static_cast<std::uint8_t>(v>>(8*i));
}
struct Reader {
    View left;
    bool ok{true};
    U get(unsigned n) {
        if (n>left.size()) {ok=false; return 0;}
        U v{}; for(unsigned i=0;i<n;++i) v|=U(left[i])<<(8*i);
        left=left.subspan(n); return v;
    }
    View take(U n) {
        if (n>left.size()) {ok=false; return {};}
        auto result=left.first(static_cast<std::size_t>(n)); left=left.subspan(result.size()); return result;
    }
    I signed64() {return std::bit_cast<I>(get(8));}
    std::string str() {
        auto n=get(1);
        auto v=take(n);
        return {v.begin(),v.end()};
    }
};
bool crc_valid(View v) {
    if(v.size()<4)return false;
    Reader r{v.last(4)};
    return r.get(4)==corerpg::detail::save_checksum(v.first(v.size()-4));
}
std::vector<Profile> parse_binding(View bytes) {
    Reader r{bytes};
    if (!std::ranges::equal(r.take(8),profile_magic)) return {};
    U n=r.get(2);
    if(!n || n>256) return {};
    std::vector<Profile> profiles;
    for(U i=0;i<n;++i) {
        Profile p;
        p.id=r.get(8); p.version=static_cast<std::uint32_t>(r.get(4)); p.type=r.str();
        for(auto& a:p.axes) {
            a.subsystem=static_cast<std::uint32_t>(r.get(4));
            a.denominator=static_cast<std::uint32_t>(r.get(4));
            a.rate=r.signed64(); a.maximum=r.signed64();
            a.count=static_cast<std::uint8_t>(r.get(1));
            for(auto& t:a.thresholds) t=r.signed64();
            a.unit=r.str();
        }
        auto ng=r.get(2);
        if (!r.ok || ng>256 || ng>r.left.size()/10) return {};
        for(U j=0;j<ng;++j) p.gates.push_back({r.get(8),static_cast<std::uint8_t>(r.get(1)),static_cast<std::uint8_t>(r.get(1))});
        if(!r.ok || !valid(p))return {};
        profiles.push_back(std::move(p));
    }
    if(!r.ok || !r.left.empty() || !std::ranges::equal(binding(profiles),bytes))return {};
    return profiles;
}
}
// Separate immutable admission binding, independent of current coordinate and receipt state.
Bytes admissions(const State& state) {
    auto out=binding(state.profiles);
    put(out,state.rows.size(),4);
    for(const auto& [id,row]:state.rows) {
        put(out,id.value(),8);put(out,row.profile,8);put(out,row.source,8);put(out,row.precision,8);
        put(out,static_cast<U>(row.origin),1);
        for(auto slot:row.slots)put(out,slot,4);
        for(auto value:row.initial)put(out,static_cast<U>(value),8);
    }
    return out;
}
bool wrapped(View v) noexcept {return v.size()>=magic.size() && std::ranges::equal(v.first(magic.size()),magic);}
std::vector<Profile> bound_profiles(View v, std::size_t mortality_size) {
    if(mortality_size>v.size())return {};
    v=v.first(v.size()-mortality_size);
    for(auto at=std::ranges::search(v,profile_magic); !at.empty(); at=std::ranges::search(v,profile_magic)) {
        auto offset=static_cast<std::size_t>(at.begin()-v.begin());
        auto profiles=parse_binding(v.subspan(offset));
        if(!profiles.empty())return profiles;
        v=v.subspan(offset+1);
    }
    return {};
}
bool bound_manifest(View v, std::size_t mortality_size) {
    return !bound_profiles(v, mortality_size).empty();
}
Bytes pack(Bytes inner,const State& state,U limit) {
    auto bind=binding(state.profiles);
    if(bind.empty() || state.rows.empty() || state.rows.size()>UINT32_MAX || state.pending_generations.size()>UINT32_MAX ||
       inner.size()<16 || (inner[8]!=19 && inner[8]!=20) || !crc_valid(inner))return {};
    const U charge=frame_charge+bind.size()+row_charge*state.rows.size()+request_charge*state.pending_generations.size();
    if(charge>limit || inner.size()>limit-charge || charge+inner.size()>inner.max_size())return {};
    Bytes prefix(magic.begin(),magic.end());
    put(prefix,inner.size(),8); put(prefix,bind.size(),4); put(prefix,state.rows.size(),4);
    put(prefix,state.pending_generations.size(),4); put(prefix,0,4);
    prefix.insert(prefix.end(),bind.begin(),bind.end());
    for(const auto& [id,row]:state.rows) {
        put(prefix,id.value(),8); put(prefix,row.profile,8); put(prefix,row.source,8); put(prefix,row.precision,8);
        put(prefix,row.last_transition,8); put(prefix,static_cast<U>(row.origin),1);
        for(auto slot:row.slots)put(prefix,slot,4);
        put(prefix,row.death_tick.has_value(),1); put(prefix,row.death_tick.value_or(0),8); put(prefix,0,2);
        for(auto v:row.initial)put(prefix,static_cast<U>(v),8);
    }
    for(const auto& [id,g]:state.pending_generations){put(prefix,id,8);put(prefix,g,8);}
    if(prefix.size()+4!=charge)return {};
    patch(inner,8,inner[8]+2,4);
    patch(inner,inner.size()-4,corerpg::detail::save_checksum(View(inner).first(inner.size()-4)),4);
    inner.insert(inner.begin(),prefix.begin(),prefix.end());
    put(inner,corerpg::detail::save_checksum(inner),4);
    return inner;
}
std::optional<Image> unpack(View bytes,U limit) {
    if(bytes.size()>limit || bytes.size()<frame_charge || !wrapped(bytes) || !crc_valid(bytes))return {};
    Reader r{bytes.subspan(8,bytes.size()-12)};
    auto inner_size=r.get(8),bind_size=r.get(4),rows=r.get(4),pending=r.get(4);
    if(r.get(4) || !rows || rows>AgendaConfig::max_pending_entries || pending>AgendaConfig::max_pending_entries ||
       inner_size<16 || bind_size>r.left.size())return {};
    const U charge=frame_charge+bind_size+rows*row_charge+pending*request_charge;
    if(charge>bytes.size() || inner_size!=bytes.size()-charge)return {};
    Image result;
    result.charge=charge;
    result.state.profiles=parse_binding(r.take(bind_size));
    if(result.state.profiles.empty())return {};
    U previous=0;
    std::set<std::uint32_t> slots;
    for(U i=0;i<rows;++i) {
        auto id=r.get(8); Row row;
        row.profile=r.get(8);row.source=r.get(8);row.precision=r.get(8);row.last_transition=r.get(8);
        row.origin=static_cast<Origin>(r.get(1));
        for(auto& slot:row.slots)slot=static_cast<std::uint32_t>(r.get(4));
        auto dead=r.get(1),tick=r.get(8);
        if(r.get(2) || dead>1 || (!dead&&tick) || id<=previous)return {};
        if(dead)row.death_tick=tick;
        for(auto& v:row.initial)v=r.signed64();
        const auto* p=result.state.profile(row.profile);
        if(!p || !valid(*p,{EntityId{id},row.profile,row.origin,row.source,row.precision,row.initial}))return {};
        previous=id;
        for(unsigned j=0;j<3;++j) {
            auto slot=row.slots[j];
            if (j==0 && row.origin==Origin::unknown) {if(slot!=UINT32_MAX)return {};continue;}
            if(slot>=AgendaConfig::max_pending_entries || !slots.insert(slot).second)return {};
            if(result.frozen.size()<=slot)result.frozen.resize(slot+1);
            result.frozen[slot]=static_cast<std::uint8_t>(dead);
        }
        result.state.rows.emplace(EntityId{id},row);
    }
    previous=0;
    for(U i=0;i<pending;++i) {
        auto id=r.get(8),g=r.get(8);
        if(id<=previous||!g)return {};
        result.state.pending_generations.emplace(id,g);previous=id;
    }
    auto inner=r.take(inner_size);
    if(!r.ok || !r.left.empty() || !crc_valid(inner) || (inner[8]!=21 && inner[8]!=22) || inner[9]||inner[10]||inner[11])return {};
    result.inner.assign(inner.begin(),inner.end());
    patch(result.inner,8,inner[8]-2,4);
    patch(result.inner,result.inner.size()-4,corerpg::detail::save_checksum(View(result.inner).first(result.inner.size()-4)),4);
    return result;
}
} // namespace corerpg::psych::detail::development

namespace corerpg::psych::detail {
bool Root::restore_development(development::State& dev, std::span<const AgendaRecord* const> vital_prefixes) {
    using namespace development;
    const auto bound=binding(dev.profiles);
    const auto mortality=seal->vital->binding();
    const View manifest=seal->independent_vital ? View(seal->vital_manifest) : View(*adaptation);
    if(bound.empty() || manifest.size()<bound.size()+mortality.size() ||
       !std::ranges::equal(manifest.subspan(manifest.size()-mortality.size()-bound.size(),bound.size()),bound))return false;
    if (!seed_margin(dev, *seal)) return false;
    const auto& anchors=timeline.state_.anchors;
    std::map<std::uint32_t,TemporalAnchor> reconstructed;
    std::map<EntityId,std::pair<std::optional<U>,U>> transitions;
    std::map<TemporalIdentity,std::uint32_t> identities;
    for(const auto& [owner,row]:dev.rows) {
        const auto* p=dev.profile(row.profile);
        const auto person=typed::TypedState::entity(world,owner);
        if(!p || !person || person->type.value()!=p->type || !seal->authority->member(owner,person->type) ||
           (person->lifecycle==typed::Lifecycle::deceased)!=row.death_tick.has_value())return false;
        transitions.emplace(owner,std::pair<std::optional<U>,U>{});
        const auto control = development_control(owner);
        if (owner.value() > seal->entities) return false;
        for(unsigned n=0;n<3;++n) {
            const auto& a=p->axes[n];
            const TemporalIdentity identity{owner,a.subsystem};
            if(vital_reserved(identity))return false;
            const auto slot=row.slots[n];
            if(slot==UINT32_MAX) {
                if(n || row.origin!=Origin::unknown || timeline.temporal_slots_.contains(identity))return false;
                continue;
            }
            if(slot>=anchors.size() || anchors[slot].definition.identity!=identity ||
               !identities.emplace(identity,slot).second)return false;
            const TemporalEnrollment enrollment{identity,{a.rate,0,a.maximum,1,true,a.count,a.thresholds},row.initial[n],{}};
            const TemporalAnchor initial{enrollment,seal->tick,1,0,corerpg::detail::sides(enrollment)};
            if (!reconstructed.emplace(slot,initial).second || !add_axis(dev,control,deadline(initial),slot)) return false;
        }
    }
    // Rebuild guarantees at the actual admission cuts, not from final
    // membership. Bond replay already checked the ordering and group sizes.
    if (seal->terminals > timeline.event_ids_.size() ||
        vital_prefixes.size() != timeline.event_ids_.size() - seal->terminals + 1) return false;
    std::size_t next_cut = 0, ordinal = 0;
    std::optional<AgendaKey> previous;
    const auto admit = [&](U tick, U added, const AgendaRecord* proof) {
        const bool late = (previous && previous->due == tick && previous->priority > AgendaClass::autonomous)
                       || proof;
        if ((late && tick == UINT64_MAX) || !dev.covers(tick + U(late), added)) return false;
        dev.unclocked += added;
        return true;
    };
    const auto admissions_at = [&](std::size_t position, const AgendaRecord* proof) {
        while (next_cut < admission_cuts.size() && admission_cuts[next_cut].terminals == position) {
            const auto& cut = admission_cuts[next_cut];
            if (!cut.group_count || cut.group_count > admission_cuts.size() - next_cut ||
                !admit(cut.tick, cut.group_count, proof)) return false;
            next_cut += cut.group_count;
        }
        return true;
    };
    for(const auto id:timeline.event_ids_) {
        const auto& record=timeline.terminal_.find(id)->second;
        const auto& req=record.request;
        if (ordinal < seal->terminals) {
            ++ordinal;
            previous = req.key;
            continue;
        }
        const auto* proof = vital_prefixes[ordinal - seal->terminals];
        if (ordinal == seal->terminals && !admit(seal->tick, 0, nullptr)) return false;
        if (!admissions_at(ordinal++, proof)) return false;
        // The global frontier is checked before consuming any terminal key,
        // including rejected requests and keys scheduled before activation.
        // A later edit cannot retroactively make this prefix reachable.
        if (!development_allows_frontier(&dev, req.key.due, proof) ||
            (domain_vital() && !proof && dev.blocks_late_key(req.key))) return false;
        previous = req.key;
        if(record.receipt.state!=TimedState::accepted || id<=seal->migration.activation_id)continue;
        if (const auto origin = vital_origin(record)) {
            if (!development_origin_fits(dev, req.key.due, origin->subject, origin->cause == 1)) return false;
        }
        if(const auto* cross=std::get_if<AgendaTemporalCrossing>(&req.payload)) {
            const auto it=reconstructed.find(cross->slot);
            if(it==reconstructed.end())continue;
            auto& a=it->second;
            auto& t=transitions.at(a.definition.identity.owner);
            const auto expected=corerpg::detail::plan(a,cross->slot);
            const auto value=project(a.definition.value,a.definition.rule.rate,a.definition.rule.maximum,req.key.due-a.tick);
            if(t.first || req.actor!=a.definition.identity.owner || req.key.due<a.tick || !expected.key ||
                expected.key->due!=req.key.due || cross->subsystem!=a.definition.identity.subsystem ||
                cross->generation!=a.generation || !cross->rising || !value || *value!=cross->value ||
                a.definition.rule.thresholds[expected.threshold]!=cross->threshold)return false;
            a.sides^=static_cast<std::uint8_t>(1U<<expected.threshold);
            t.second=id;
        } else if(const auto* edit=std::get_if<AgendaTemporalChange>(&req.payload)) {
            const auto found=identities.find(edit->identity);
            if(found==identities.end())continue;
            auto& a=reconstructed.at(found->second);
            const auto& row=dev.rows.at(edit->identity.owner);
            if(transitions.at(edit->identity.owner).first || found->second==row.slots[0] || req.key.due<a.tick ||
                edit->dependency || edit->replace_dependencies || edit->dependencies!=TemporalDependencies{} ||
                edit->minimum!=0 || edit->maximum!=a.definition.rule.maximum || edit->rate<0 || a.generation==UINT64_MAX)return false;
            const auto next=corerpg::detail::plan(a,found->second);
            const auto value=project(a.definition.value,a.definition.rule.rate,a.definition.rule.maximum,req.key.due-a.tick);
            if(!value || (next.key && next.key->due<=req.key.due))return false;
            const auto control = development_control(edit->identity.owner);
            const auto last = safe_until(*value, edit->rate, edit->maximum, req.key.due);
            if (!rate_fits(dev,control,last,req.key.due)) return false;
            if(edit->rate!=a.definition.rule.rate) {
                if (!control && (!dev.deadlines.erase({deadline(a),found->second}) ||
                    !dev.deadlines.emplace(last,found->second).second)) return false;
                a.definition.value=*value;a.definition.rule.rate=edit->rate;a.tick=req.key.due;
                a.cause=id;++a.generation;a.sides=corerpg::detail::sides(a.definition);
            }
        } else if(const auto* ext=corerpg::detail::i6::extension(req)) {
            if(const auto* fact=std::get_if<corerpg::detail::i7::Fact>(&ext->act); fact && *fact && (*fact)->cause==1) {
                for(auto subject:(*fact)->subjects) {
                    const auto control = development_control(EntityId{subject});
                    if (!control) {
                        if (!dev.unclocked) return false;
                        --dev.unclocked;
                    } else if (req.key.due > *control) return false;
                    const auto it=transitions.find(EntityId{subject});
                    if(it==transitions.end())continue;
                    if(it->second.first)return false;
                    // The terminal control may suppress crossings at its own tick,
                    // never a crossing that was already due at an earlier tick.
                    for (auto slot:dev.rows.at(EntityId{subject}).slots) {
                        if (slot==UINT32_MAX) continue;
                        const auto& axis = reconstructed.at(slot);
                        const auto next=corerpg::detail::plan(axis,slot);
                        if (next.key && next.key->due<req.key.due) return false;
                        if (!control && !dev.deadlines.erase({deadline(axis),slot})) return false;
                    }
                    it->second={req.key.due,id};
                }
            }
        }
    }
    if (ordinal == seal->terminals && !admit(seal->tick, 0, nullptr)) return false;
    if (!admissions_at(ordinal, vital_prefixes.back()) || next_cut != admission_cuts.size()) return false;
    U verified = 0;
    ledger.lives.each([&](U id, typed::Lifecycle life) {
        if (life != typed::Lifecycle::deceased && !development_control(EntityId{id})) ++verified;
    });
    if (verified != dev.unclocked) return false;
    for(const auto& [owner,row]:dev.rows) {
        const auto& t=transitions.at(owner);
        if(t.first!=row.death_tick || t.second!=row.last_transition)return false;
        for(auto slot:row.slots) {
            if(slot==UINT32_MAX)continue;
            const auto& a=anchors[slot];
            if(a!=reconstructed.at(slot))return false;
            const auto tick=row.death_tick.value_or(timeline.now());
            if(tick<a.tick || tick>timeline.now() || !project(a.definition.value,a.definition.rule.rate,a.definition.rule.maximum,tick-a.tick))return false;
            if (!row.death_tick && !development_control(owner) && !dev.deadlines.contains({deadline(a),slot})) return false;
        }
    }
    std::size_t pending_count=0;
    for(const auto& [id,record]:timeline.pending_) {
        const auto* edit=std::get_if<AgendaTemporalChange>(&record.request.payload);
        if(!edit)continue;
        const auto row=dev.rows.find(edit->identity.owner);
        if(row==dev.rows.end() || !axis_for(*dev.profile(row->second.profile),edit->identity.subsystem))continue;
        const auto found=identities.find(edit->identity);
        const auto generation=dev.pending_generations.find(id);
        if(found==identities.end() || found->second==row->second.slots[0] || edit->dependency || edit->replace_dependencies ||
           edit->dependencies!=TemporalDependencies{} || edit->minimum!=0 || edit->rate<0 ||
           edit->maximum!=anchors[found->second].definition.rule.maximum || generation==dev.pending_generations.end() ||
           generation->second>anchors[found->second].generation)return false;
        ++pending_count;
    }
    return pending_count==dev.pending_generations.size();
}
} // namespace corerpg::psych::detail
