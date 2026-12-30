#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include "knowledge_internal.hpp"
#include "psychology_internal.hpp"
#include <corerpg/history.hpp>
#include <stdexcept>

namespace corerpg::psych {
using namespace detail;
using enum TimelineStatus;
namespace i6 = corerpg::detail::i6;
namespace detail {
const AgendaRecord *Root::current() const noexcept {
    const auto c = cursor();
    return c.event < timeline.event_ids_.size() ? timeline.find(timeline.event_ids_[c.event]) : nullptr;
}
bool Root::blocked() const noexcept {
    if (development_pending || !preparing.expired() || (seal && !seal->authority->available(seal->lineage))) return true;
    const auto &ids = timeline.event_ids_;
    if (cursor().event == ids.size())
        return false;
    const auto &r = timeline.find(ids.back())->request;
    return std::holds_alternative<AgendaDecisionWake>(r.payload) ||
           std::holds_alternative<organization::Payload>(r.payload) || i6::extension(r) ||
           (block().selected(r) && !audience(r).empty());
}
bool Root::partial() const noexcept {
    return blocked() || vital_due() ||
           (!timeline.queue_.empty() && timeline.queue_.front().due == timeline.now());
}
bool Root::matches(const Evidence &input) const noexcept {
    const auto c = input.cursor;
    if (input.campaign != state().profile.campaign || input.lineage != block().lineage ||
        c.event >= timeline.event_ids_.size() ||
        timeline.event_ids_[c.event] != input.terminal.request.key.id)
        return false;
    const auto &stored = *timeline.find(timeline.event_ids_[c.event]);
    const auto targets = audience(stored.request);
    return c.recipient < targets.size() && targets[c.recipient] == input.recipient &&
           corerpg::detail::same_request(stored.request, input.terminal.request) &&
           stored.receipt == input.terminal.receipt;
}
bool Root::live(const Evidence &input) const noexcept {
    const auto &d = input.credential;
    return d && d->cursor == input.cursor && d->recipient == input.recipient &&
           d->event == input.terminal.request.key.id && timeline.live_delivery(*d);
}
void Root::ack() noexcept {
    // Same cursor transition as Timeline::ack_propagation. All validation
    // including the credential and pair precedes non-allocating publication.
    const auto n = audience(current()->request).size();
    auto &c = timeline.state_.evolution->propagation;
    if (++c.recipient == n)
        c = {c.event + 1, 0};
}
} // namespace detail
Campaign::Campaign() = default;
Campaign::~Campaign() = default;
void Campaign::attach(Root &r, std::shared_ptr<const Block> b) {
    auto &slot = r.world.typed_state_;
    if (slot.share().use_count() == 1) {
        const_cast<State &>(*slot).psychology = std::move(b);
    } else {
        auto state = std::make_shared<State>(*slot);
        state->psychology = std::move(b);
        slot.publish(std::move(state));
    }
}
U Campaign::revision() const { return root ? root->world.revision() : 0; }
U Campaign::now() const { return root ? root->timeline.now() : 0; }
Usage Campaign::usage() const {
    if (!root)
        return {};
    const auto &s = root->state();
    const auto &b = root->block();
    const auto t = typed::detail::encoded_state_size(s);
    const auto o = typed::detail::procedural_size(s);
    return {t,
            o,
            b.bytes,
            b.reserved_bytes(),
            s.save_base_bytes + (!s.profile.admission ? 8 : 0) + t + o + b.charge(),
            root->timeline.charged_bytes_ + root->timeline.reserved_crossings_,
            root->rng.stream_count(),
            b.owners,
            b.pairs,
            b.slots,
            b.pending,
            b.memories.count,
            b.memories.owners,
            b.memories.beliefs,
            b.memories.roots,
            b.memories.pending,
            b.society.edges,
            b.society.goals,
            b.society.active,
            b.society.destinations,
            b.society.reserved_bytes, b.bodies.reserved, b.bodies.owners, b.bodies.measures,
            root->timeline.state_.anchors.size(), root->timeline.reserved_crossings_};
}
TimelineStatus Campaign::enroll_temporal(const TemporalEnrollment &row,
                                         TemporalEnrollmentAuthorization auth) {
    if (!root || root->partial() || (root->vital_reserved(row.identity) || root->development_reserved(row.identity)))
        return invalid_request;
    return root->timeline.enroll_temporal(root->world, row, auth);
}
TimelineStatus Campaign::open_stream(U id) {
    if (!root || root->partial())
        return invalid_request;
    if (root->rng.contains_stream(id))
        return no_change;
    try {
        // All S positions, including unmaterialized ones, are charged at opt-in.
        (void)root->rng.stream(id);
        return completed;
    } catch (const std::length_error &) {
        return limit_exceeded;
    } catch (const std::bad_alloc &) {
        return allocation_failure;
    }
}
std::optional<Pressure> Campaign::pressure(const AgendaRequest &r) const {
    if (!root || root->timeline.find(r.key.id) ||
        (root->block().selected(r) && !transfer(r)) ||
        !corerpg::detail::request_valid(r, root->world.entity_count(), true, true, true, true))
        return {};
    const auto &t = root->timeline;
    const auto &cfg = *t.state_.agenda;
    const auto &b = root->block();
    const auto u = usage();
    if (t.queue_.size() >= cfg.max_pending)
        return Pressure{Quota::pending_entries, t.queue_.size(), 0, 1, cfg.max_pending};
    const auto cost = corerpg::detail::request_size(r) + corerpg::detail::agenda_receipt_size(true);
    if (u.agenda_charge + cost > cfg.entry_bytes)
        return Pressure{Quota::agenda_bytes, t.charged_bytes_, t.reserved_crossings_, cost, cfg.entry_bytes};
    if (!b.selected(r))
        return {};
    U extra = 0, episodic = 0, social_bytes = 0;
    unsigned goals = 0;
    for (auto id : audience(r)) {
        const auto plan = root->policy().select(r, id);
        if (!plan || !plan->valid())
            return {};
        const auto s = b.shelf(r, id);
        if (s.second != memory::Access{}) {
            const auto *j = b.memories.find(s);
            const auto used = j ? j->size() : 0;
            const auto waiting = b.memories.waiting(s);
            if (used + waiting >= depth)
                return Pressure{Quota::episodes, used, waiting, 1, depth};
            ++episodic;
        }
        const auto social_plan = b.plan(r, id);
        if (auto q = b.society.pressure(id, social_plan, goals))
            return q;
        social_bytes += growth(social_plan);
        if (b.policy->body_rules) {
            try {
                social_bytes += b.body_charge(r, id);
            } catch (const Invalid &) {
                return {};
            }
        }
        goals += social_plan.create;
        if (plan->permits_enrollment && !b.row(id) && !b.reserved.get(id))
            ++extra;
    }
    if (u.owners + u.reserved_owners + extra > 65536)
        return Pressure{Quota::owners, u.owners, u.reserved_owners, extra, 65536};
    const auto pairs = audience(r).size();
    if (u.receipts + u.pending + pairs > max_pairs)
        return Pressure{Quota::receipts, u.receipts, u.pending, pairs, max_pairs};
    const auto requested = reservation * pairs + episode_bytes * episodic + social_bytes;
    const auto used = u.typed_core + 8 + u.block;
    const auto ceiling = archive_ceilings(cfg.storage).typed_bytes;
    if (used + u.reserved + requested > ceiling)
        return Pressure{Quota::typed_bytes, used, u.reserved, requested, ceiling};
    if (u.root_charge + requested > cfg.limits.max_bytes) {
        const auto reserved =
            u.reserved + cfg.entry_bytes - t.charged_bytes_ + 16 * (cfg.reserved_streams - u.streams);
        return Pressure{Quota::archive_bytes, u.root_charge - reserved, reserved, requested,
                        cfg.limits.max_bytes};
    }
    return {};
}
TimelineStatus Campaign::schedule(const AgendaRequest &r) {
    if (!root || root->blocked() || (root->seal && !root->capable(r.actor) && !root->timeline.find(r.key.id)))
        return invalid_request;
    auto &t = root->timeline;
    if (!root->development_edit_allowed(r)) return authorization_required;
    if (!t.find(r.key.id)) {
        if (root->vital_due())
            return authorization_required;
        if (const auto* edit = std::get_if<AgendaTemporalChange>(&r.payload);
            edit && root->vital_reserved(edit->identity))
            return authorization_required;
    }
    if (const auto* edit = std::get_if<AgendaTemporalChange>(&r.payload);
        edit && root->development_reserved(edit->identity))
        return root->schedule_development(r);
    // A reserved domain kind cannot be disguised as an embedded checkpoint.
    if (!t.find(r.key.id) && !std::holds_alternative<AgendaTransfer>(r.payload))
        if (const auto* op = transfer(r); op && root->vital_kind(op->action_kind))
            return authorization_required;
    if (root->vital_action(r) && !t.find(r.key.id)) {
        if (!corerpg::detail::request_valid(r, root->world.entity_count(), true, true, true, true,
                true, t.state_.organizations, t.state_.production, t.state_.logistics) ||
            std::get<AgendaTransfer>(r.payload).campaign != root->state().profile.campaign)
            return invalid_request;
        const auto origin = root->vital_intent(r);
        if (!origin || !root->vital_eligible(*origin) ||
            root->ledger.vital_operations.get(origin->subject.value()) ||
            !root->policy().authorize(root->world, r, nullptr))
            return authorization_required;
        // A scheduled source is checked again at execution: rates and other
        // live subjects can alter the representable frontier in the interim.
        if (!root->development_allows_origin(r.key.due, origin->subject, origin->cause == 1))
            return limit_exceeded;
        try {
            auto staged = root->ledger;
            staged.start_vital(origin->subject.value(), r.key.id, origin->cause);
            const auto used = t.charged_bytes_ - root->ledger.bytes;
            const auto cost = corerpg::detail::request_size(r) + 36;
            // Keep space for the source transaction's own revision, too.
            if (root->world.revision() == UINT64_MAX ||
                !root->fits_bonds(staged, used + cost + t.reserved_crossings_, r.key.id, root->world.revision() + 1))
                return limit_exceeded;
            const auto charge = t.charged_bytes_;
            t.charged_bytes_ = used + staged.bytes;
            try {
                const auto status = t.schedule(root->world, r);
                if (status == completed)
                    root->ledger = std::move(staged);
                else
                    t.charged_bytes_ = charge;
                return status;
            } catch (...) {
                t.charged_bytes_ = charge;
                throw;
            }
        } catch (const std::bad_alloc&) {
            return allocation_failure;
        }
    }
    if (std::holds_alternative<organization::Payload>(r.payload) || std::holds_alternative<logistics::Payload>(r.payload))
        return invalid_request;
    if (std::holds_alternative<AgendaDecisionWake>(r.payload) && !root->policy().autonomy_rules)
        return invalid_request;
    if (root->block().expanded) {
        if (const auto *step = std::get_if<AgendaCommitmentStep>(&r.payload)) {
            if (step->batch() || step->operation.operation == CommitmentOperation::reserve_stock)
                return invalid_request;
            const auto *parent = t.find(step->operation.commitment);
            const auto *source = parent ? std::get_if<AgendaCommitmentStep>(&parent->request.payload) : nullptr;
            if (method(root->policy(), step->operation.provenance) ||
                (source && method(root->policy(), source->operation.provenance))) return invalid_request;
        }
    }
    if (t.find(r.key.id) || !root->block().selected(r))
        return t.schedule(root->world, r);
    if (!corerpg::detail::request_valid(r, root->world.entity_count(), true, true, true, true) ||
        transfer(r)->campaign != root->state().profile.campaign ||
        (r.lifecycle && r.lifecycle->expires_at && r.key.due >= *r.lifecycle->expires_at))
        return invalid_request;
    const auto *step = std::get_if<AgendaCommitmentStep>(&r.payload);
    if (!root->policy().authorize(root->world, r, step ? t.find(step->operation.commitment) : nullptr))
        return authorization_required;
    try {
        auto staged = std::make_shared<Block>(root->block());
        for (auto id : audience(r)) {
            const auto profile = root->policy().select(r, id);
            if (!profile || !profile->valid() || !profile->profile.ordinal ||
                profile->profile.ordinal > root->policy().descriptor.profiles.size())
                return authorization_required;
            if (!staged->memories.reserve(staged->shelf(r, id)) ||
                !staged->society.reserve(id, staged->plan(r, id)))
                return limit_exceeded;
            if (staged->policy->body_rules)
                staged->reserve_body(r, id);
            staged->reserve(id, profile->permits_enrollment);
        }
        if (!staged->fits(root->state()))
            return limit_exceeded;
        // A trusted validator may have retained a copy. Detach before the
        // agenda can publish. No further callbacks occur inside schedule.
        auto &slot = root->world.typed_state_;
        std::shared_ptr<State> detached;
        if (slot.share().use_count() > 1)
            detached = std::make_shared<State>(*slot);
        auto status = t.schedule(root->world, r);
        if (status == completed) {
            if (detached)
                slot.publish(std::move(detached));
            const_cast<State &>(*slot).psychology = std::move(staged);
        }
        return status;
    } catch (const Invalid &) {
        return invalid_request;
    } catch (const std::bad_alloc &) {
        return allocation_failure;
    }
}
std::optional<Evidence> Campaign::pending() const {
    if (!root)
        return {};
    const auto *record = root->current();
    if (!record)
        return {};
    auto c = root->cursor();
    auto a = audience(record->request);
    if (c.recipient >= a.size())
        return {};
    return Evidence{root->state().profile.campaign,
                    root->block().lineage,
                    *record,
                    a[c.recipient],
                    c,
                    root->timeline.poll_propagation(1).delivery};
}
TimelineStatus Campaign::acknowledge(const Evidence &e) {
    if (!root || root->development_pending || !root->matches(e) || !root->live(e) || root->block().selected(e.terminal.request))
        return invalid_request;
    if (e.cursor < root->cursor())
        return no_change;
    if (e.cursor != root->cursor())
        return invalid_request;
    root->ack();
    return completed;
}
Result Campaign::receive(const Evidence &e, U expected, bool defer, std::size_t budget) {
    if (!root || root->development_pending || !root->matches(e) || !root->block().selected(e.terminal.request))
        return {key_conflict};
    const auto &b = root->block();
    // A selected delivery can be consumed explicitly or by advance(). Both
    // paths must publish the same downstream work before moving the cursor.
    // On failure the receipt is durable and a retry owes just the notice + ACK.
    const auto finish_delivery = [&](Result result) {
        if (defer || e.cursor != root->cursor()) return result;
        if (root->initiative_rules) {
            const auto status = initiative_notice(*root->current(), e.recipient);
            if (status != completed && status != no_change) {
                result.status = status;
                return result;
            }
        }
        root->ack();
        ++result.effects;
        return result;
    };
    Pair key{e.terminal.request.key.id, e.recipient};
    if (const auto *prior = b.receipts.get(key)) {
        if (e.cursor > root->cursor())
            return {invalid_request};
        const bool ack = e.cursor == root->cursor() && !defer;
        if (ack && !budget)
            return {effect_limit};
        return finish_delivery({no_change, *prior});
    }
    if (!root->live(e) || e.cursor != root->cursor() || !root->blocked() || expected != revision() ||
        e.terminal.request.key.due != now())
        return {invalid_request};
    try {
        const auto decision = root->decide(b, *root->current(), e.recipient, false);
        const auto cost = decision.edits + 1 + (!defer ? 1 : 0);
        if (budget < cost)
            return {effect_limit};
        if (decision.changed() && revision() >= UINT64_MAX-root->ledger.revisions)
            return {capacity_failure};
        Receipt receipt{expected, decision.outcome};
        auto staged = std::make_shared<Block>(b);
        auto plan = b.policy->select(e.terminal.request, e.recipient);
        require(plan && plan->valid());
        staged->record(key, receipt, decision.row, plan->permits_enrollment);
        staged->finish(e.terminal.request, e.recipient, decision);
        if (!staged->fits(root->state()))
            return {capacity_failure};
        const auto &rules = root->policy().autonomy_rules;
        const auto* step = std::get_if<AgendaCommitmentStep>(&e.terminal.request.payload);
        const auto* progress = step ? root->timeline.commitment(step->operation.commitment) : nullptr;
        const bool measured = root->adaptation && key.first > root->adaptation_cut &&
            e.terminal.receipt.state == TimedState::accepted && progress && progress->cursor < progress->stages &&
            step->batch() && step->batch()->trial.measurement.is_valid();
        if (staged->expanded && rules && (measured || (decision.changed() && transfer(e.terminal.request) &&
            std::ranges::binary_search(rules->wake_kinds, transfer(e.terminal.request)->action_kind)))) {
            auto &slot = root->world.typed_state_;
            std::shared_ptr<State> detached;
            if (slot.share().use_count() > 1)
                detached = std::make_shared<State>(*slot);
            const auto notice = wake_after(e.recipient, *root->current(), DecisionTrigger::opportunity);
            if (notice != completed) return {notice};
            if (detached) slot.publish(std::move(detached));
            const_cast<State &>(*slot).psychology = std::move(staged);
        } else {
            attach(*root, std::move(staged));
        }
        if (decision.changed())
            ++root->world.revision_;
        return finish_delivery({completed, receipt, decision.edits + 1U});
    } catch (const Invalid &) {
        return {authorization_required};
    } catch (const std::bad_alloc &) {
        return {allocation_failure};
    }
}
TimelineStatus Root::dispatch_vital(Campaign& c, const AgendaRecord& proof, AgendaWorkBudget budget,
                                    TimelineResult& out) {
    if (out.processed >= budget.actions)
        return action_limit;
    const auto due = proof.request.key.due + 1;
    if (due < c.now())
        return invalid_request;
    const auto origin = vital_origin(proof);
    if (!origin) return invalid_request;
    if (!development_allows_origin(proof.request.key.due, origin->subject, origin->cause == 1))
        return limit_exceeded;
    const auto prior = c.now(), charge = timeline.charged_bytes_;
    const auto before = ledger;
    try {
        auto fact = std::make_shared<const bonds::Vital>(bonds::Vital{
            origin->cause, origin->ordinal, proof.request.key.id, proof.request.key.id,
            {origin->subject.value()}});
        expire_bonds(due);
        timeline.state_.now = due;
        bonds::Preparation work;
        const auto result = commit(c, {due, AgendaClass::control, 0}, seal->vital->service, fact,
            {budget.actions - out.processed, budget.effects - out.effects,
             budget.events - out.events, budget.decisions - out.decisions}, &work);
        out.processed += result.charged.actions;
        out.effects += result.charged.effects;
        out.events += result.charged.events;
        if ((result.status == effect_limit || result.status == event_limit) && work.held)
            pending_choice.emplace(std::move(work));
        if (result.status == completed || pending_choice)
            return result.status;
        ledger = before;
        timeline.charged_bytes_ = charge;
        timeline.state_.now = prior;
        return result.status;
    } catch (const std::bad_alloc&) {
        ledger = before;
        timeline.charged_bytes_ = charge;
        timeline.state_.now = prior;
        return allocation_failure;
    }
}
TimelineResult Campaign::advance(U horizon, AgendaWorkBudget budget) {
    TimelineResult out{};
    if (!root) {
        out.status = invalid_request;
        return out;
    }
    budget.effects = std::min<std::size_t>(64, budget.effects);
    budget.decisions = std::min<std::size_t>(64, budget.decisions);
    auto &t = root->timeline;
    // A silent opportunity can move the clock across several response keys
    // before an ordinary agenda action is attempted. Keep that whole time
    // projection reversible until an action or a budget boundary commits it.
    struct Projection {
        U tick, charge;
        bonds::Ledger ledger;
    };
    std::optional<Projection> projection;
    auto finish = [&](TimelineStatus status) {
        if (projection && status == allocation_failure) {
            t.state_.now = projection->tick;
            t.charged_bytes_ = projection->charge;
            root->ledger = std::move(projection->ledger);
        }
        out.reached_tick = now();
        out.status = status;
        out.continuation = t.continuation();
        const auto boundary = root->social_boundary();
        const auto* proof = root->vital_pending();
        out.more = root->pending_choice ||
                   (proof && proof->request.key.due + 1 <= horizon) ||
                   (boundary && boundary->due <= horizon && status != completed) ||
                   root->current() || (!t.queue_.empty() && t.queue_.front().due <= horizon);
        return out;
    };
    if (root->development_pending || (!root->pending_choice && !root->preparing.expired()) ||
        (root->seal && !root->seal->authority->available(root->seal->lineage)))
        return finish(authorization_required);
    if (root->domain_vital() && horizon == UINT64_MAX && !root->last_tick_safe())
        return finish(limit_exceeded);
    if (root->seal && horizon == UINT64_MAX && root->ledger.slots &&
        std::ranges::any_of(t.queue_, [](const auto& key) {
            return key.due == UINT64_MAX && key.priority != AgendaClass::control;
        }))
        return finish(limit_exceeded);
    if (horizon < now())
        return finish(backwards_time);
    if (root->pending_choice) {
        // Work was reserved at the last control frontier. No second choice
        // or action. Restoring a capture instead recomputes from that prefix.
        auto& work = *root->pending_choice;
        const auto& request = work.held->request;
        const auto& act = i6::extension(request)->act;
        const auto step = std::holds_alternative<bonds::Fact>(act)
            ? Root::commit(*this, request.key, request.actor, std::get<bonds::Fact>(act), budget, &work)
            : Root::commit(*this, request.key, request.actor, std::get<bonds::Bond>(act), budget, &work);
        out.effects = step.charged.effects;
        out.events = step.charged.events;
        if (step.status == effect_limit || step.status == event_limit)
            return finish(step.status);
        root->pending_choice.reset();
        if (step.status != completed)
            return finish(step.status);
    }
    while (true) {
        if (const auto *event = root->current(); event && i6::extension(event->request)) {
            // The final actor-local ranking is metered too, even though its
            // agenda key must precede the new physical proposal.
            if (t.state_.independent_vital) {
                if (out.processed == budget.actions) return finish(action_limit);
                if (!i6::get<bonds::Fact>(event)) return finish(invalid_request);
                out.processed += t.poll_propagation(1).examined;
                continue;
            }
            const auto* recovery = i6::get<corerpg::detail::i7::Link>(event);
            const bool decision = event->request.key.priority == AgendaClass::decision ||
                (recovery && recovery->kind == corerpg::detail::i7::Kind::resume);
            if (out.processed == budget.actions || (decision && out.decisions == budget.decisions))
                return finish(action_limit);
            try {
                const auto status = dispatch_initiative(*event);
                if (status != completed && status != no_change) return finish(status);
                out.processed += t.poll_propagation(1).examined;
                out.decisions += decision;
            } catch (const std::bad_alloc &) {
                return finish(allocation_failure);
            } catch (const Invalid &) {
                return finish(invalid_request);
            }
            continue;
        }
        if (const auto *event = root->current(); event && std::holds_alternative<AgendaDecisionWake>(event->request.payload)) {
            if (out.processed == budget.actions || out.decisions == budget.decisions)
                return finish(action_limit);
            if (!root->capable(event->request.actor)) {
                out.processed += t.poll_propagation(1).examined;
                continue;
            }
            try {
                const auto first = t.last_agenda_id() + 1;
                const auto resume = t.continuation();
                auto index = root->initiatives;
                auto status = initiative_notice(*event, event->request.actor);
                if (status == completed || status == no_change) {
                    try {
                        status = resolve_decision(*event);
                    } catch (const std::bad_alloc &) {
                        status = allocation_failure;
                    }
                }
                if (status != completed && status != no_change) {
                    if (first) t.discard_appended(first, resume);
                    root->initiatives = std::move(index);
                    return finish(status);
                }
                (void)t.poll_propagation(1);
                ++out.processed;
                ++out.decisions;
            } catch (const std::bad_alloc &) {
                return finish(allocation_failure);
            }
            continue;
        }
        if (const auto *event = root->current(); event && std::holds_alternative<organization::Payload>(event->request.payload)) {
            const auto decision = std::get<organization::Payload>(event->request.payload).act().operation ==
                organization::Operation::consider_course && event->receipt.state == TimedState::accepted;
            if (out.processed == budget.actions || (decision && out.decisions == budget.decisions))
                return finish(action_limit);
            const auto first = t.last_agenda_id() + 1;
            const auto previous = t.state_.continuation;
            try {
                auto status = staffing_changes(*event);
                if (status == completed) status = dispatch_organization(*event);
                if (status == completed || status == no_change)
                    status = initiative_notice(*event, event->request.actor);
                if (status != completed && status != no_change) {
                    t.discard_appended(first, previous);
                    return finish(status);
                }
                out.processed += t.poll_propagation(1).examined;
                out.decisions += decision;
            } catch (const std::bad_alloc &) {
                t.discard_appended(first, previous);
                return finish(allocation_failure);
            }
            continue;
        }
        // Empty audiences are traversed with the existing bounded .04 poll.
        // Nonempty historical deliveries require an explicit consumer ACK.
        if (const auto *event = root->current(); event && audience(event->request).empty()) {
            if (out.processed == budget.actions) {
                auto paused = finish(action_limit);
                paused.more = true;
                return paused;
            } else {
                // A sealed mortality-clock crossing is evidence, not an
                // ordinary need event. Never spend the terminal reserve on
                // a new autonomous wake or initiative before confirmation.
                if (root->vital_crossing(*event) || root->vital_action(event->request)) {
                    out.processed += t.poll_propagation(1).examined;
                    continue;
                }
                const auto &rules = root->policy().autonomy_rules;
                if (i6::logistics_payload(event->request)) {
                    try {
                        const auto status = dispatch_logistics(*event);
                        if (status != completed && status != no_change) return finish(status);
                    } catch (const std::bad_alloc &) {
                        return finish(allocation_failure);
                    }
                }
                if (root->block().expanded && rules && event->receipt.state == TimedState::accepted) {
                    const auto *step = std::get_if<AgendaCommitmentStep>(&event->request.payload);
                    const auto *crossing = std::get_if<AgendaTemporalCrossing>(&event->request.payload);
                    EntityId target;
                    DecisionTrigger trigger{};
                    if (rules->wake_crossings && crossing) {
                        target = event->request.actor;
                        trigger = DecisionTrigger::need;
                    }
                    if (rules->wake_commitments && step && step->operation.commitment) {
                        const auto *progress = t.commitment(step->operation.commitment);
                        if (progress && progress->state >= CommitmentState::completed &&
                            !root->block().selected(event->request)) {
                            target = progress->participant;
                            trigger = DecisionTrigger::commitment;
                        }
                    }
                    if (target.is_valid() && root->block().row(target)) {
                        try {
                            const auto status = wake_after(target, *event, trigger);
                            if (status != completed) return finish(status);
                        } catch (const std::bad_alloc &) {
                            return finish(allocation_failure);
                        }
                    }
                }
                const auto initiative = initiative_notice(*event, event->request.actor);
                if (initiative != completed && initiative != no_change)
                    return finish(initiative);
                out.processed += t.poll_propagation(1).examined;
                continue;
            }
        }
        if (root->blocked()) {
            if (out.processed == budget.actions)
                return finish(action_limit);
            if (!root->block().selected(root->current()->request))
                return finish(authorization_required);
            try {
                const auto delivery = pending();
                if (!delivery)
                    return finish(invalid_request);
                if (root->initiative_rules && budget.effects == out.effects) return finish(effect_limit);
                const auto result = receive(*delivery, revision(), false, budget.effects - out.effects);
                ++out.processed;
                out.effects += result.effects;
                if (result.status != completed && result.status != no_change) return finish(result.status);
            } catch (const std::bad_alloc &) {
                return finish(allocation_failure);
            }
            continue;
        }
        // Stop at the next actual key, even if it is the last in the heap.
        U until = t.queue_.empty() ? horizon : std::min(horizon, t.queue_.front().due);
        const auto* proof = root->vital_pending();
        const auto boundary = root->social_boundary();
        const auto allows_frontier = [&](U tick) {
            if (root->development_allows_tick(tick)) return true;
            // P01 control IDs retain their existing priority order. Earlier
            // control keys at the already authenticated H1 due tick may run
            // without spending the survivor margin or stepping past H1.
            if (!proof || proof->request.key.due + 1 != tick) return false;
            const auto origin = root->vital_origin(*proof);
            return origin && root->development_allows_origin(proof->request.key.due, origin->subject, origin->cause == 1);
        };
        if (proof && proof->request.key.due + 1 <= horizon) {
            const AgendaKey vital_key{proof->request.key.due + 1, AgendaClass::control, t.last_id_ + 1};
            until = std::min(until, vital_key.due);
            if ((!boundary || vital_key <= *boundary) &&
                (t.queue_.empty() || vital_key < t.queue_.front())) {
                auto status = allocation_failure;
                try {
                    status = root->dispatch_vital(*this, *proof, budget, out);
                } catch (const std::bad_alloc&) {
                }
                if (status == completed) {
                    projection.reset();
                    continue;
                }
                if (root->pending_choice)
                    projection.reset();
                return finish(status);
            }
        }
        if (root->domain_vital() && horizon >= UINT64_MAX - 1 && !root->last_tick_safe()) {
            auto next = t.queue_.empty() ? std::optional<AgendaKey>{} : std::optional<AgendaKey>{t.queue_.front()};
            if (boundary && (!next || *boundary < *next)) next = boundary;
            if (next && next->due == UINT64_MAX - 1 && next->priority > AgendaClass::autonomous) {
                if (!allows_frontier(next->due)) return finish(limit_exceeded);
                try {
                    root->expire_bonds(next->due);
                } catch (const std::bad_alloc&) {
                    return finish(allocation_failure);
                }
                // Reach the last useful instant, without crossing the later
                // key. Preserve the continuation and the already processed prefix.
                t.state_.now = next->due;
                if (!t.queue_.empty() && t.queue_.front().due <= horizon)
                    t.state_.continuation = AgendaContinuation{horizon, t.queue_.front()};
                else
                    t.state_.continuation.reset();
                projection.reset();
                return finish(limit_exceeded);
            }
        }
        if (root->domain_vital() && !proof && root->development_state &&
            !t.queue_.empty() && t.queue_.front().due <= horizon &&
            (!boundary || t.queue_.front() <= *boundary)) {
            const auto next = t.queue_.front();
            if (next.priority > AgendaClass::autonomous && next.due != UINT64_MAX &&
                root->development_allows_tick(next.due) &&
                !root->development_allows_tick(next.due + 1)) {
                // Preserve the last legal key for the direct terminal source.
                // Later priority keys wait until an authenticated death frees
                // the appropriate temporal headroom.
                try { root->expire_bonds(next.due); }
                catch (const std::bad_alloc&) { return finish(allocation_failure); }
                t.state_.now = next.due;
                t.state_.continuation = AgendaContinuation{horizon, next};
                projection.reset();
                return finish(limit_exceeded);
            }
        }
        if (boundary && boundary->due <= horizon &&
            (t.queue_.empty() || *boundary < t.queue_.front())) {
            if (!allows_frontier(boundary->due)) return finish(limit_exceeded);
            if (!projection)
                projection.emplace(now(), t.charged_bytes_, root->ledger);
            const auto prior = now();
            const auto ledger = root->ledger;
            const auto charge = t.charged_bytes_;
            if (boundary->due > now()) {
                try {
                    root->expire_bonds(boundary->due);
                } catch (const std::bad_alloc&) {
                    return finish(allocation_failure);
                }
                t.state_.now = boundary->due;
            }
            auto status = allocation_failure;
            try {
                status = root->deliberate(*this, budget, out);
            } catch (const std::bad_alloc&) {
            }
            if (status == completed) {
                projection.reset();
                continue;
            }
            if (root->pending_choice)
                return finish(status);
            if (status != no_change) {
                t.state_.now = prior;
                root->ledger = ledger;
                t.charged_bytes_ = charge;
                return finish(status);
            }
            // A consumed opportunity from the preceding tick can coincide
            // with a fresh one. Do not jump past the latter's response key.
            if (now() < until && t.state_.frontier && t.state_.frontier->due == now()) {
                if (!allows_frontier(now() + 1)) return finish(limit_exceeded);
                try {
                    root->expire_bonds(now() + 1);
                } catch (const std::bad_alloc&) {
                    return finish(allocation_failure);
                }
                ++t.state_.now;
                continue;
            }
        }
        if (!allows_frontier(until)) return finish(limit_exceeded);
        const auto before_expiry = root->ledger.bytes;
        std::optional<bonds::Ledger> expired;
        if (root->seal) {
            try {
                expired.emplace(root->ledger);
                expired->expire(until);
            } catch (const std::bad_alloc&) {
                return finish(allocation_failure);
            }
        }
        auto authorize = root->policy().authorize;
        if (!t.queue_.empty() && t.queue_.front().due <= horizon && out.processed < budget.actions &&
            t.queue_.front().priority != AgendaClass::temporal_crossing &&
            (t.state_.production || !root->occupations.empty())) {
            const auto &next = t.find(t.queue_.front().id)->request;
            // Pure policy projection at the proposed key. Do not advance the
            // watermark if the transaction or its work budget later fails.
            const auto previous = t.state_.now;
            t.state_.now = until;
            try {
                if (!stage_allowed(next) || !professional_stage(next))
                    authorize = [](const WorldState &, const AgendaRequest &, const AgendaRecord *) noexcept {
                        return false;
                    };
            } catch (const std::bad_alloc &) {
                t.state_.now = previous;
                return finish(allocation_failure);
            }
            t.state_.now = previous;
        }
        auto result = t.advance_extended(root->world, root->rng, until,
                                {std::min<std::size_t>(1, budget.actions - out.processed),
                                 budget.effects - out.effects, budget.events - out.events},
                                authorize, this);
        if (result.processed || result.status == completed)
            projection.reset();
        if (expired && now() == until && expired->bytes != before_expiry) {
            // I3 can simultaneously move a document reservation. Only expiry
            // directories and offer holds belong to the time transition.
            auto& l = root->ledger;
            const auto released = before_expiry - expired->bytes;
            l.offers = expired->offers;
            l.invitations = expired->invitations;
            l.proposals = expired->proposals;
            l.expiry = expired->expiry;
            l.bytes -= released;
            l.slots -= released / 149;
            t.charged_bytes_ -= released;
        }
        if (result.events && !root->occupations.empty())
            index_activity(*t.find(t.event_ids_.back()));
        out.processed += result.processed;
        out.effects += result.effects;
        out.events += result.events;
        if (!result.processed && result.status == completed && proof &&
            proof->request.key.due + 1 <= horizon)
            continue;
        if (!result.processed || (result.status != completed && result.status != action_limit))
            return finish(result.status);
    }
}
namespace {
bool protected_inventory_field(typed::PropertyId key) noexcept {
    return key == typed::PropertyId{production::stock_property} ||
           key == typed::PropertyId{production::owner_property} ||
           key == typed::PropertyId{production::custodian_property};
}

bool initial_stock(typed::PropertyId key, const typed::ScalarValue *value) noexcept {
    if (key != typed::PropertyId{production::stock_property}) return true;
    if (!value) return false;
    if (const auto *units = std::get_if<typed::UnsignedValue>(value)) return units->amount.value() == 0;
    const auto *units = std::get_if<typed::FixedValue>(value);
    return units && units->raw.value() == 0;
}

bool writes_inventory(const typed::CompositeEffect &effect) noexcept {
    if (const auto *edit = std::get_if<typed::EditEntity>(&effect))
        return std::visit([](const auto &operation) {
            if constexpr (requires { operation.id; }) return protected_inventory_field(operation.id);
            return false;
        }, edit->operation);
    if (const auto *move = std::get_if<typed::TransferProperty>(&effect))
        return protected_inventory_field(move->debit) || protected_inventory_field(move->credit);
    if (const auto *create = std::get_if<typed::CreateEntity>(&effect))
        return std::ranges::any_of(create->properties, [](const auto &property) {
            const auto *atom = std::get_if<typed::CompositeScalar>(&property.value);
            return !initial_stock(property.id, atom ? std::get_if<typed::ScalarValue>(atom) : nullptr);
        });
    return false;
}
} // namespace

template <class Result> Result Root::enroll(auto&& apply, const auto& request) {
    const auto before = world.revision();
    try {
        WorldState candidate(world);
        auto result = apply(candidate);
        if (result.status != typed::StateStatus::ok)
            return result;
        auto l = ledger;
        std::vector<bonds::AdmissionCut> cuts(0);
        const auto source = source_reserve();
        const auto anchor_bytes = timeline.state_.anchors.size() * corerpg::detail::temporal_anchor_bytes;
        const auto ordinary = timeline.charged_bytes_ - ledger.bytes - anchor_bytes;
        for (const auto& e : candidate.typed_state_->entities) {
            if (e.id.value() <= world.entity_count() || !seal->authority->member(e.id, e.type))
                continue;
            if ((seal->vital && (seal->vital->rules.empty() ||
                                 !bonds::supports_member(*seal->vital, *candidate.typed_state_, e.id))) ||
                e.lifecycle != typed::Lifecycle::active)
                return {{typed::StateStatus::read_only, before, before}};
            l.lives.put(e.id.value(), e.lifecycle);
            l.reserve(108, 1);
            if (source) {
                if (timeline.now() == UINT64_MAX ||
                    (timeline.now() == UINT64_MAX - 1 && timeline.state_.frontier &&
                     timeline.state_.frontier->due == timeline.now() &&
                     timeline.state_.frontier->priority > AgendaClass::autonomous))
                    return {{typed::StateStatus::read_only, before, before}};
                l.reserve_source(e.id.value(), source);
                cuts.push_back({e.id.value(), timeline.now(), timeline.last_id_,
                    timeline.event_ids_.size(), before, candidate.revision(), request.actor.value(),
                    request.request_id, request.principal, request.authority, request.provenance, request.action_kind,
                    timeline.charged_bytes_ - ledger.bytes + timeline.reserved_crossings_,
                    l.bytes, l.slots, l.revisions, ordinary, timeline.state_.anchors.size(),
                    timeline.reserved_crossings_, cuts.size(), 0, timeline.state_.development_charge});
            }
        }
        // Each post-seal member is a V2 domain admission without a sealed
        // mortality clock. Validate the entire batch before publishing IDs.
        if (development_state && !cuts.empty() &&
            !development_allows_admission(*development_state, cuts.size()))
            return {{typed::StateStatus::limit_exceeded, before, before}};
        const auto used = timeline.charged_bytes_ - ledger.bytes;
        if (!fits_bonds(l, used + timeline.reserved_crossings_, timeline.last_id_,
                        candidate.revision()))
            return {{typed::StateStatus::limit_exceeded, before, before}};
        for (auto& cut : cuts) cut.group_count = cuts.size();
        if (admission_cuts.size() + cuts.size() > admission_cuts.capacity())
            admission_cuts.reserve(std::max(admission_cuts.size() + cuts.size(), admission_cuts.capacity() * 2 + 1));
        world.swap_state(candidate);
        timeline.charged_bytes_ = used + l.bytes;
        ledger = std::move(l);
        if (development_state) development_state->unclocked += cuts.size();
        for (const auto& cut : cuts) admission_cuts.push_back(cut);
        return result;
    } catch (const std::bad_alloc&) {
        return {{typed::StateStatus::allocation_failure, before, before}};
    }
}
bool Root::protected_admission(const typed::AdmissionRequest& request) const noexcept {
    for (const auto& candidate : request.candidates)
        for (auto relation : candidate.relations)
            if (protected_type(relation.kind))
                return true;
    return !capable(request.actor) || vital_kind(request.action_kind);
}
bool Root::protected_edit(const typed::CompositeTransaction& tx) const noexcept {
    if (!capable(tx.actor) || vital_kind(tx.action_kind))
        return true;
    for (const auto& effect : tx.effects) {
        if (const auto* edge = std::get_if<typed::ChangeRelation>(&effect);
            edge && protected_type(edge->kind))
            return true;
        if (const auto* fact = std::get_if<typed::ChangeObservation>(&effect);
            fact && protected_type(fact->relation_kind))
            return true;
        if (const auto* edit = std::get_if<typed::EditEntity>(&effect);
            edit && std::holds_alternative<typed::TransitionLifecycle>(edit->operation)) {
            const auto* id = std::get_if<EntityId>(&edit->entity);
            if (!id || ledger.lives.get(id->value()) || (seal->vital && *id == seal->vital->service))
                return true;
            // A missing projection is not permission to change a member.
            // Use the trusted membership predicate for this exact operand;
            // a nonmember retains the historical route.
            const auto* row = state().entity(*id);
            if (row && seal->authority->member(*id, row->type))
                return true;
        }
    }
    return false;
}
typed::AdmissionResult Campaign::admit(const typed::AdmissionRequest &request,
                                       const typed::AdmissionCatalog &catalog) {
    if (!root || root->partial())
        return {{typed::StateStatus::invalid_transaction, revision(), revision()}};
    if (!root->development_action_allowed(request.actor, request.action_kind))
        return {{typed::StateStatus::read_only, revision(), revision()}};
    if (root->timeline.state_.production)
        for (const auto &candidate : request.candidates)
            for (const auto &property : candidate.properties) {
                const auto *atom = std::get_if<typed::AdmissionScalar>(&property.value);
                if (!initial_stock(property.id, atom ? std::get_if<typed::ScalarValue>(atom) : nullptr))
                    return {{typed::StateStatus::read_only, revision(), revision()}};
            }
    if (root->seal) {
        if (root->protected_admission(request))
            return {{typed::StateStatus::read_only, revision(), revision()}};
        return root->enroll<typed::AdmissionResult>(
            [&](auto& w) { return typed::TypedState::admit(w, request, catalog); }, request);
    }
    return typed::TypedState::admit(root->world, request, catalog);
}

typed::CompositeResult Campaign::apply(const typed::CompositeTransaction &tx) {
    if (!root || root->partial())
        return {{typed::StateStatus::invalid_transaction, revision(), revision()}};
    if (!root->development_action_allowed(tx.actor, tx.action_kind))
        return {{typed::StateStatus::read_only, revision(), revision()}};
    if (root->timeline.state_.production && std::ranges::any_of(tx.effects, writes_inventory))
        return {{typed::StateStatus::read_only, revision(), revision()}};
    if (const auto &rules = root->policy().logistics_rules; rules) {
        for (const auto &effect : tx.effects) {
            const auto *move = std::get_if<typed::SetContainment>(&effect);
            const auto *edit = std::get_if<typed::EditEntity>(&effect);
            const auto *entity = move ? std::get_if<EntityId>(&move->entity) :
                edit && std::holds_alternative<typed::TransitionLifecycle>(edit->operation) ?
                    std::get_if<EntityId>(&edit->entity) : nullptr;
            if (entity && ((rules->individual && rules->individual(root->world, *entity)) ||
                rules->transit_account(root->world, *entity) || root->timeline.commitments_.held_stock.contains(*entity) ||
                root->timeline.commitments_.held_receiving.contains(*entity)))
                return {{typed::StateStatus::read_only, revision(), revision()}};
        }
    }
    if (root->seal) {
        if (root->protected_edit(tx))
            return {{typed::StateStatus::read_only, revision(), revision()}};
        return root->enroll<typed::CompositeResult>(
            [&](auto& w) { return typed::TypedState::apply(w, tx); }, tx);
    }
    return typed::TypedState::apply(root->world, tx);
}

std::optional<ReservationCapacity> Campaign::stock(EntityId principal, EntityId account) const {
    if (!root || !principal.is_valid() || root->partial() ||
        !root->policy().visible(root->world, principal, account, Purpose::inspection)) return {};
    if (const auto &rules = root->policy().logistics_rules; rules && rules->transit_account(root->world, account))
        return {};
    return root->timeline.stock(root->world, account);
}
std::optional<Inventory> Campaign::inventory(EntityId principal, EntityId account) const {
    const auto balance = stock(principal, account);
    if (!balance) return {};
    const auto type = typed::TypedState::entity(root->world, account)->type;
    const auto *property = root->state().profile.schema.find_property({type, typed::PropertyId{production::stock_property}});
    const auto &spec = std::get<typed::ScalarSpec>(property->value);
    Inventory result;
    result.account = account;
    result.resource = type.value();
    result.quantities = *balance;
    if (const auto *units = std::get_if<typed::UnsignedSpec>(&spec)) {
        result.unit = units->unit.value();
        result.capacity = units->max.value();
    } else {
        const auto &fixed = std::get<typed::FixedSpec>(spec);
        result.unit = fixed.unit.value();
        result.scale = static_cast<std::uint8_t>(fixed.scale);
        result.capacity = static_cast<U>(fixed.max.value());
    }
    const auto visible_reference = [&](typed::PropertyId key) {
        const auto row = typed::TypedState::property(root->world, account, key);
        const auto *scalar = row.value ? std::get_if<typed::ScalarValue>(&*row.value) : nullptr;
        const auto *ref = scalar ? std::get_if<typed::ReferenceValue>(scalar) : nullptr;
        return ref && root->policy().visible(root->world, principal, ref->entity, Purpose::inspection)
            ? ref->entity : EntityId{};
    };
    result.owner = visible_reference(typed::PropertyId{production::owner_property});
    result.custodian = visible_reference(typed::PropertyId{production::custodian_property});
    return result;
}

std::optional<MaterialReceipt> Campaign::material_receipt(EntityId principal, U stage) const {
    if (!root || !principal.is_valid() || root->partial()) return {};
    const auto *event = root->timeline.find(stage);
    const auto *step = event ? std::get_if<AgendaCommitmentStep>(&event->request.payload) : nullptr;
    if (!step || !step->batch() || event->receipt.state == TimedState::pending) return {};
    const auto measurement = step->batch()->trial.measurement;
    if (measurement.is_valid() && root->initiative_rules) {
        const auto* activity = root->timeline.find(step->operation.commitment);
        const bool initiative_trial = activity && std::ranges::any_of(activity->request.causes, [&](const auto& edge) {
            return i6::work(root->timeline, root->timeline.find(edge.id)).hypothesis != nullptr;
        });
        if (initiative_trial) {
            if (event->receipt.state != TimedState::accepted ||
                !root->policy().visible(root->world, principal, principal, Purpose::self) ||
                !std::ranges::binary_search(audience(event->request), principal)) return {};
            const auto knowledge = root->world.knowledge_of(principal);
            const auto known = [&](EntityId account) {
                return account == principal || corerpg::detail::known_entity(knowledge, account);
            };
            if (!known(measurement) || std::ranges::any_of(step->batch()->movements, [&](const auto& line) {
                    return !known(line.stock);
                })) return {};
            return MaterialReceipt{*step->batch(), event->receipt};
        }
    }
    if (measurement.is_valid() &&
        !root->policy().visible(root->world, principal, measurement, Purpose::inspection)) return {};
    for (const auto &line : step->batch()->movements)
        if (!root->policy().visible(root->world, principal, line.stock, Purpose::inspection)) return {};
    return MaterialReceipt{*step->batch(), event->receipt};
}
std::optional<Row> Campaign::inspect(EntityId principal, EntityId owner) const {
    if (!root || !principal.is_valid() || root->partial() ||
        !root->policy().visible(root->world, principal, owner, Purpose::inspection))
        return {};
    if (const auto *row = root->block().row(owner))
        return *row;
    return {};
}
std::optional<Page> Campaign::query(EntityId principal, EntityId owner, Purpose purpose, const Token *token,
                                    std::size_t limit) const {
    if (!root || !principal.is_valid() || !limit || limit > 64 ||
        (purpose != Purpose::inspection && (purpose != Purpose::self || owner != principal)) ||
        root->partial() || !root->policy().visible(root->world, principal, owner, purpose))
        return {};
    const auto *row = root->block().row(owner);
    if (!row)
        return {};
    std::array<Visible, 128> fields{};
    std::size_t count = 0;
    for (const auto &v : row->values)
        if (!v.until || now() < v.until)
            fields[count++] = {v.id, static_cast<std::int16_t>(v.effective())};
    for (const auto &i : row->interests)
        fields[count++] = {i.id, i.value};
    const auto start = token ? token->offset : 0;
    if (start > count)
        return {};
    const auto end = std::min(count, start + limit);
    Page page{row->profile,
              {fields.begin() + static_cast<std::ptrdiff_t>(start),
               fields.begin() + static_cast<std::ptrdiff_t>(end)},
              {}};
    if (token || end < count) {
        Bytes visible(0);
        put(visible, row->profile.ordinal, 2);
        for (const auto &f : std::span{fields}.first(count)) {
            put(visible, f.field.index(), 1);
            put(visible, std::visit([](auto id) { return id.ordinal; }, f.field), 2);
            put(visible, static_cast<U>(f.value), 2);
        }
        Token next;
        next.session = root->session;
        next.owner = owner;
        next.principal = principal;
        next.purpose = purpose;
        next.offset = start;
        next.digest = HistoryPersistence::hash(visible);
        if (token && *token != next)
            return {};
        next.offset = end;
        if (end < count)
            page.next = next;
    }
    return page;
}
} // namespace corerpg::psych
