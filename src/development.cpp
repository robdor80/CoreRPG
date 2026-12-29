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
U deadline(const TemporalAnchor& a) noexcept {
    return development::safe_until(a.definition.value, a.definition.rule.rate, a.definition.rule.maximum, a.tick);
}
bool approve_anchor(const WorldState&, const TemporalEnrollment&) noexcept { return true; }
}
TimelineStatus Root::activate_development(Campaign& campaign, std::span<const development::Profile> profiles,
                                          std::span<const development::Admission> rows) {
    auto* r = campaign.root.get();
    if (!r || !r->seal || !r->seal->vital || r->development_state || r->partial() ||
        r->current() || r->timeline.advancing_ || r->timeline.state_.continuation ||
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
        auto state = std::make_unique<development::State>();
        state->profiles.assign(profiles.begin(), profiles.end());
        auto staged = r->timeline;
        const auto& config = *staged.state_.agenda;
        // Count configuration once, plus bounded owner rows. The packed
        // profile binding is also held by the sealed manifest.
        if (rows.size() > config.entry_bytes / development::row_charge)
            return limit_exceeded;
        const U overhead = bound.size() + rows.size() * development::row_charge;
        if (overhead > config.entry_bytes - staged.charged_bytes_ - staged.reserved_crossings_)
            return limit_exceeded;
        staged.charged_bytes_ += overhead;
        std::set<TemporalIdentity> pending_edits;
        for (const auto& [id, record] : staged.pending_)
            if (const auto* edit = std::get_if<AgendaTemporalChange>(&record.request.payload); edit && !edit->dependency)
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
            development::Row row;
            row.profile = a.profile; row.origin = a.origin; row.source = a.source; row.precision = a.precision;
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
                state->deadlines.emplace(deadline(staged.state_.anchors[slot]), slot);
            }
            state->rows.emplace(a.owner, row);
        }
        // Keep the entire terminal and exit envelope, including global IDs.
        const U crossings = staged.reserved_crossings_ / corerpg::detail::crossing_charge;
        if (crossings > UINT64_MAX - staged.last_id_ ||
            !r->fits_bonds(r->ledger, staged.charged_bytes_ - r->ledger.bytes + staged.reserved_crossings_,
                staged.last_id_ + crossings, r->world.revision())) return limit_exceeded;
        r->timeline.swap(staged);
        r->development_state.swap(state);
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
        const auto expected = development_state->pending_generations.find(req.key.id);
        const auto slot = timeline.temporal_slots_.find(edit->identity);
        if (expected == development_state->pending_generations.end() ||
            slot == timeline.temporal_slots_.end() ||
            expected->second != timeline.state_.anchors[slot->second].generation ||
            !development_state->deadlines.contains({deadline(timeline.state_.anchors[slot->second]), slot->second}))
            return false;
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
    if (development_state && development_state->pending_generations.erase(id))
        timeline.charged_bytes_ -= development::request_charge;
}
std::optional<U> Root::development_deadline(TemporalIdentity identity) const noexcept {
    if (!development_reserved(identity)) return {};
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
    auto i = development_state->rows.find(actor);
    if (i == development_state->rows.end() || i->second.death_tick) return;
    auto& row = i->second;
    for (const auto slot : row.slots) {
        if (slot == UINT32_MAX) continue;
        const auto& a = timeline.state_.anchors[slot];
        development_state->deadlines.erase({deadline(a), slot});
        timeline.reserved_crossings_ -= corerpg::detail::plan(a, slot).crossings * corerpg::detail::crossing_charge;
        timeline.update_wake(slot, {});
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
    return !development_state || development_state->deadlines.empty() ||
        tick <= development_state->deadlines.begin()->first;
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
    return !development_state || !development_state->rows.contains(owner) ||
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
