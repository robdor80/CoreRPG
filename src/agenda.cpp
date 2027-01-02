#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include <ranges>
#include "psychology_internal.hpp"
#include "timeline_internal.hpp"
#include "typed_persistence_internal.hpp"
#include "persistence_internal.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <set>

namespace corerpg {
namespace {
bool success(TimedState state) noexcept {
    return state == TimedState::accepted || state == TimedState::no_change;
}

bool equal(const AgendaRequest& a, const AgendaRequest& b) noexcept {
    if (a.key != b.key || a.actor != b.actor || a.causes != b.causes ||
        a.lifecycle != b.lifecycle || a.payload.index() != b.payload.index()) return false;
    if (const auto* cut=detail::i6::demography_cut(a)) {
        const auto* other=detail::i6::demography_cut(b);return other&&*cut==*other;
    }
    if(detail::i6::demography_cut(b))return false;
    if (const auto* legacy = std::get_if<ActionOperation>(&a.payload))
        return detail::timed_operation(*legacy) == detail::timed_operation(std::get<ActionOperation>(b.payload));
    if (const auto* transfer = std::get_if<AgendaTransfer>(&a.payload))
        return *transfer == std::get<AgendaTransfer>(b.payload);
    if (const auto* control = std::get_if<AgendaControl>(&a.payload))
        return *control == std::get<AgendaControl>(b.payload);
    if (const auto* change = std::get_if<AgendaTemporalChange>(&a.payload))
        return *change == std::get<AgendaTemporalChange>(b.payload);
    if (const auto* step = std::get_if<AgendaCommitmentStep>(&a.payload))
        return *step == std::get<AgendaCommitmentStep>(b.payload);
    if (const auto* org = std::get_if<organization::Payload>(&a.payload))
        return *org == std::get<organization::Payload>(b.payload);
    if (const auto* initiative = detail::i6::extension(a)) {
        const auto* other = detail::i6::extension(b);
        return other && initiative->act.index() == other->act.index() && initiative->bytes == other->bytes;
    }
    if (detail::i6::extension(b)) return false;
    if (const auto* logistics = std::get_if<logistics::Payload>(&a.payload))
        return *logistics == std::get<logistics::Payload>(b.payload);
    if (const auto* wake = std::get_if<AgendaDecisionWake>(&a.payload))
        return *wake == std::get<AgendaDecisionWake>(b.payload);
    return std::get<AgendaTemporalCrossing>(a.payload) == std::get<AgendaTemporalCrossing>(b.payload);
}

std::optional<std::pair<std::uint64_t, std::uint64_t>> grant(const AgendaRequest& request) noexcept {
    if (const auto* transfer = std::get_if<AgendaTransfer>(&request.payload))
        return std::pair{transfer->principal, transfer->authority};
    if (const auto* change = std::get_if<AgendaTemporalChange>(&request.payload))
        return std::pair{change->principal, change->authority};
    if (const auto* step = std::get_if<AgendaCommitmentStep>(&request.payload);
        step && step->operation.operation != CommitmentOperation::expire)
        return std::pair{step->operation.principal, step->operation.authority};
    return {};
}

bool active_actor(const WorldState& world, EntityId actor) noexcept {
    if (!world.typed_profile_active()) return world.contains(actor);
    const auto enrolled = typed::TypedState::entity(world, actor);
    return enrolled && enrolled->lifecycle == typed::Lifecycle::active;
}

std::span<const EntityId> recipients(const AgendaRequest& request) noexcept {
    if (request.lifecycle) return request.lifecycle->recipients;
    return {};
}

const AgendaAttempt* attempt(const AgendaRequest& request) noexcept {
    return request.lifecycle && request.lifecycle->attempt ? &*request.lifecycle->attempt : nullptr;
}

bool expired(const AgendaRequest& request) noexcept {
    return request.lifecycle && request.lifecycle->expires_at &&
        request.key.due >= *request.lifecycle->expires_at;
}

template<class Lookup>
bool valid_attempt(const AgendaRequest& request, const AgendaAttempt& current, const Lookup& find) noexcept {
    if (!current.predecessor) return current.generation == 1 && current.root == request.key.id;
    const auto* previous = find(current.predecessor);
    if (!previous || previous->receipt.state == TimedState::pending || success(previous->receipt.state) ||
        previous->request.key.due >= request.key.due || previous->request.actor != request.actor ||
        previous->request.payload.index() != request.payload.index()) return false;
    if (const auto* step = std::get_if<AgendaCommitmentStep>(&request.payload)) {
        auto operation = step->operation;
        const auto& original = std::get<AgendaCommitmentStep>(previous->request.payload).operation;
        operation.principal = original.principal;
        operation.authority = original.authority;
        operation.provenance = original.provenance;
        if (operation != original) return false;
    }
    const auto* preceding = attempt(previous->request);
    return preceding && preceding->generation < UINT32_MAX &&
        current.generation == preceding->generation + 1 && current.root == preceding->root &&
        std::ranges::any_of(request.causes, [&](const auto& cause) {
            return cause.id == current.predecessor && cause.kind == CauseKind::association;
        });
}

const AgendaCommitmentStep* commitment_step(const AgendaRequest& request) noexcept {
    return std::get_if<AgendaCommitmentStep>(&request.payload);
}

bool is_expiration(const AgendaRequest& request) noexcept {
    const auto* step = commitment_step(request);
    return step && step->operation.operation == CommitmentOperation::expire;
}

bool has_cause(const AgendaRequest& request, std::uint64_t id) noexcept {
    return std::ranges::any_of(request.causes, [id](const auto& cause) { return cause.id == id; });
}

std::span<const production::Movement> movements(const AgendaCommitmentStep& step) noexcept {
    const auto* batch = step.batch();
    return batch ? std::span<const production::Movement>{batch->movements}
                 : std::span<const production::Movement>{};
}

std::optional<std::uint64_t> stock_amount(const WorldState& world, EntityId id) noexcept {
    const auto read = typed::TypedState::property(world, id, typed::PropertyId{production::stock_property});
    const auto* quantity = read.value ? std::get_if<typed::ScalarValue>(&*read.value) : nullptr;
    if (!quantity) return {};
    if (const auto* units = std::get_if<typed::UnsignedValue>(quantity)) return units->amount.value();
    if (const auto* units = std::get_if<typed::FixedValue>(quantity); units && units->raw.value() >= 0)
        return static_cast<std::uint64_t>(units->raw.value());
    return {};
}

template<class Lookup>
bool valid_commitment_references(const AgendaRequest& request, const AgendaCommitmentStep& step,
                                 const Lookup& find) noexcept {
    const auto& op = step.operation;
    if (!op.commitment) return true;
    const auto* root = find(op.commitment);
    if (!root || root->request.key >= request.key || !has_cause(request, op.commitment)) return false;
    const auto* proposed = commitment_step(root->request);
    if (!proposed || proposed->operation.operation != CommitmentOperation::propose) return false;
    if (op.operation == CommitmentOperation::expire)
        return request.key.due == proposed->operation.window.end && request.actor == root->request.actor &&
            request.causes.size() == 1 && request.causes.front().kind == CauseKind::association;
    const auto reservation = [&](std::uint64_t id) {
        const auto* receipt = find(id);
        if (!receipt || receipt->request.key >= request.key || !has_cause(request, id))
            return static_cast<const AgendaCommitment*>(nullptr);
        const auto* reserved = commitment_step(receipt->request);
        return reserved && (reserved->operation.operation == CommitmentOperation::reserve ||
             reserved->operation.operation == CommitmentOperation::reserve_stock) &&
            reserved->operation.commitment == op.commitment ? &reserved->operation : nullptr;
    };
    if (op.required_reservation && !reservation(op.required_reservation)) return false;
    for (const auto& movement : movements(step)) {
        if (!movement.reservation) continue;
        const auto* reserved = reservation(movement.reservation);
        if (!reserved || reserved->operation != CommitmentOperation::reserve_stock ||
            reserved->resource != movement.stock || reserved->quantity != movement.quantity) return false;
    }
    if (!op.reservation) return true;
    const auto* reserved = reservation(op.reservation);
    return reserved && (op.operation == CommitmentOperation::release ||
        op.operation == CommitmentOperation::revoke_reservation ||
        reserved->operation == CommitmentOperation::reserve) && (!step.effect() || op.operation == CommitmentOperation::compensate ||
        (step.effect()->source == reserved->resource && step.effect()->magnitude == reserved->quantity));
}

template<class Lookup>
bool valid_commitment_prefix(const AgendaRequest& request, const detail::CommitmentLedger& ledger,
                             const AgendaCommitmentStep& step, const Lookup& find) noexcept {
    const auto& op = step.operation;
    if (op.operation == CommitmentOperation::checkpoint) {
        const auto found = ledger.commitments.find(op.commitment);
        return found != ledger.commitments.end() && has_cause(request, found->second.generation_cause) &&
            (!op.cursor || has_cause(request, found->second.checkpoint));
    }
    if (op.operation != CommitmentOperation::compensate) return true;
    const auto found = ledger.reservations.find(op.reservation);
    if (found == ledger.reservations.end() || !has_cause(request, found->second.consumption)) return false;
    const auto* original = find(found->second.consumption);
    const auto* committed = original ? commitment_step(original->request) : nullptr;
    if (!committed) return false;
    const auto* debit = committed->effect();
    const auto* credit = step.effect();
    if (!credit) return !debit;
    return debit && credit->source == debit->target && credit->target == debit->source &&
        credit->debit == debit->credit && credit->credit == debit->debit && credit->magnitude == debit->magnitude;
}

template<class Lookup>
bool valid_control(const AgendaRequest& request, const AgendaControl& control, const Lookup& find) noexcept {
    const auto* target = find(control.target);
    if (!target || target->request.key <= request.key || is_expiration(target->request) ||
        (std::holds_alternative<AgendaControl>(target->request.payload) ||
         std::holds_alternative<AgendaTemporalCrossing>(target->request.payload))) return false;
    if (control.kind == AgendaControlKind::revoke)
        return grant(target->request).has_value();
    if (control.kind != AgendaControlKind::interrupt_after) return true;
    const auto* checkpoint = find(control.checkpoint);
    return checkpoint && checkpoint->receipt.state == TimedState::accepted &&
        !std::holds_alternative<AgendaControl>(checkpoint->request.payload) && checkpoint->request.key < request.key &&
        std::ranges::any_of(target->request.causes, [&](const auto& cause) {
            return cause.id == control.checkpoint && cause.kind == CauseKind::requires_success;
        });
}

template<class Cancellations, class Revocations, class Lookup>
std::uint64_t preventing_control(const AgendaRequest& request, const Cancellations& cancellations,
        const Revocations& revocations, const Lookup& find) noexcept {
    std::uint64_t control{};
    if (const auto found = cancellations.find(request.key.id); found != cancellations.end())
        control = found->second;
    if (const auto scope = grant(request)) {
        if (const auto found = revocations.find(*scope); found != revocations.end() &&
            (!control || find(found->second)->request.key < find(control)->request.key))
            control = found->second;
    }
    return control;
}

typed::CompositeResult transfer(WorldState& world, const AgendaRequest& request, const AgendaTransfer& payload) noexcept {
    const auto revision = world.revision();
    if (payload.expected_revision && *payload.expected_revision != revision)
        return {{typed::StateStatus::stale_revision, revision, revision}};
    const std::array<typed::EntityTarget, 2> participants{payload.source, payload.target};
    const std::array<typed::CompositeEffect, 1> effects{typed::TransferProperty{
        payload.source, typed::PropertyId{payload.debit}, payload.target,
        typed::PropertyId{payload.credit}, payload.magnitude}};
    const std::span reads = payload.read_dependency.is_valid()
        ? std::span<const EntityId>{&payload.read_dependency, 1} : std::span<const EntityId>{};
    return typed::TypedState::apply(world, typed::CompositeTransaction{
        1, payload.campaign, request.key.id, payload.principal, request.actor, payload.authority,
        payload.provenance, revision, payload.action_kind, participants, reads, effects});
}

production::Outcome trial_outcome(const WorldState& world, const production::Batch& batch) noexcept {
    const auto& trial = batch.trial;
    if (!trial.measurement.is_valid()) return production::Outcome::ordinary;
    const auto measured = stock_amount(world, trial.measurement);
    if (!measured || !active_actor(world, trial.measurement)) return production::Outcome::inconclusive;
    if (*measured < trial.unfavorable_below) return production::Outcome::unfavorable;
    return *measured >= trial.favorable_from ? production::Outcome::favorable : production::Outcome::inconclusive;
}

typed::CompositeResult transform(WorldState& world, const AgendaRequest& request,
                                 const AgendaCommitmentStep& step, production::Outcome outcome) noexcept {
    const auto revision = world.revision();
    std::array<typed::EntityTarget, production::max_movements + 1> participants;
    std::array<typed::CompositeEffect, production::max_movements> effects;
    std::size_t count = 0, selected = 1;
    participants[0] = request.actor;
    for (const auto& line : movements(step)) {
        if (line.when != production::Outcome::ordinary && line.when != outcome) continue;
        const auto entity = typed::TypedState::entity(world, line.stock);
        if (!entity || entity->lifecycle != typed::Lifecycle::active || !stock_amount(world, line.stock))
            return {{typed::StateStatus::invalid_property, revision, revision}};
        if (line.stock != request.actor) participants[selected++] = line.stock;
        effects[count++] = typed::EditEntity{line.stock, typed::AdjustProperty{
            typed::PropertyId{production::stock_property}, line.quantity, line.reservation != 0}};
    }
    if (step.batch()->operation == production::Operation::move) {
        const auto& lines = step.batch()->movements;
        const auto& debit = lines[lines[0].reservation ? 0 : 1];
        const auto& credit = lines[lines[0].reservation ? 1 : 0];
        const auto source = typed::TypedState::entity(world, debit.stock);
        const auto destination = typed::TypedState::entity(world, credit.stock);
        if (source->type != destination->type)
            return {{typed::StateStatus::invalid_property, revision, revision}};
        effects[0] = typed::TransferProperty{debit.stock, typed::PropertyId{production::stock_property},
            credit.stock, typed::PropertyId{production::stock_property}, debit.quantity};
        count = 1;
    }
    const auto& op = step.operation;
    return typed::TypedState::apply(world, typed::CompositeTransaction{
        1, *typed::TypedState::campaign(world), request.key.id, op.principal, request.actor, op.authority,
        op.provenance, revision, step.batch()->recipe, std::span{participants}.first(selected), {},
        std::span{effects}.first(count)});
}

bool transfer_valid(const AgendaRequest& request, const AgendaTransfer& t, std::uint64_t last) noexcept {
    const auto entity = [last](EntityId id) { return id.is_valid() && id.value() <= last; };
    const auto key = [](std::string_view value) {
        return !value.empty() && value.size() <= detail::max_property_key &&
            std::ranges::all_of(value, [](unsigned char ch) { return ch >= 33 && ch <= 126; });
    };
    return entity(t.source) && entity(t.target) && t.source != t.target &&
        (request.actor == t.source || request.actor == t.target) &&
        (!t.read_dependency.is_valid() || (entity(t.read_dependency) &&
            t.read_dependency != t.source && t.read_dependency != t.target)) &&
        t.principal && t.authority && t.provenance && t.action_kind && t.magnitude &&
        key(t.debit) && key(t.credit);
}

bool commitment_valid(const AgendaRequest& request, const AgendaCommitmentStep& step,
                      std::uint64_t last, bool typed, bool production_enabled) noexcept {
    using enum CommitmentOperation;
    const auto& op = step.operation;
    const auto kind = op.operation;
    if (kind < propose || kind > reserve_stock || (kind == reserve_stock && !production_enabled) ||
        op.commitment >= request.key.id ||
        op.reservation >= request.key.id || op.required_reservation >= request.key.id || op.participant.value() > last || op.resource.value() > last)
        return false;
    const bool system = kind == expire;
    const auto priority = system || kind == interrupt || kind == cancel || kind == revoke_reservation
        ? AgendaClass::control : AgendaClass::autonomous;
    if (request.key.priority != priority || (system && request.lifecycle) ||
        (system ? (op.principal || op.authority || op.provenance) :
                  (!op.principal || !op.authority || !op.provenance))) return false;
    if ((kind == propose || kind == register_resource) ? op.commitment != 0 : op.commitment == 0) return false;
    if (kind == propose) {
        if (op.window.begin >= op.window.end || request.key.due >= op.window.end || !op.cursor) return false;
    } else if (op.window != CommitmentWindow{}) return false;
    if (op.participant.is_valid() != (kind == propose || kind == handoff) ||
        op.resource.is_valid() != (kind == register_resource || kind == reserve || kind == reserve_stock) ||
        (op.quantity != 0) != op.resource.is_valid()) return false;
    if (kind == release || kind == revoke_reservation || kind == compensate) {
        if (!op.reservation) return false;
    } else if (kind != checkpoint && op.reservation) return false;
    if (op.required_reservation && kind != checkpoint && kind != start && kind != recover && kind != handoff)
        return false;
    if (op.reservation && op.reservation == op.required_reservation) return false;
    const bool fenced = kind == checkpoint || kind == interrupt || kind == recover ||
        kind == handoff || kind == complete;
    if ((op.generation != 0) != fenced || (!fenced && kind != propose && op.cursor)) return false;
    if (typed && (kind == checkpoint || kind == compensate) && op.reservation && !step.effect()) return false;
    if (production_enabled && step.effect() && (step.effect()->debit == production::stock_property ||
        step.effect()->credit == production::stock_property)) return false;
    if (const auto* batch = step.batch()) {
        if (!typed || !production_enabled || kind != checkpoint || op.reservation || !batch->recipe ||
            !batch->version || batch->trial.measurement.value() > last ||
            (batch->trial.measurement.is_valid() ? batch->trial.unfavorable_below > batch->trial.favorable_from :
                batch->trial.unfavorable_below || batch->trial.favorable_from) ||
            batch->operation > production::Operation::sink ||
            batch->movements.empty() || batch->movements.size() > production::max_movements)
            return false;
        if (batch->operation == production::Operation::move &&
            (batch->movements.size() != 2 || batch->movements[0].quantity != batch->movements[1].quantity ||
             bool(batch->movements[0].reservation) == bool(batch->movements[1].reservation))) return false;
        EntityId previous;
        std::size_t debits = 0;
        for (const auto& movement : batch->movements) {
            if (movement.stock <= previous || movement.stock.value() > last || !movement.quantity ||
                movement.reservation >= request.key.id ||
                movement.when > production::Outcome::inconclusive ||
                (movement.when != production::Outcome::ordinary &&
                    (!batch->trial.measurement.is_valid() || movement.reservation ||
                     batch->operation == production::Operation::move ||
                     batch->operation == production::Operation::source)) ||
                (movement.reservation && movement.reservation == op.required_reservation)) return false;
            previous = movement.stock;
            debits += movement.reservation != 0;
        }
        const auto credits = batch->movements.size() - debits;
        if ((batch->operation == production::Operation::source && debits) ||
            (batch->operation == production::Operation::sink && credits) ||
            (batch->operation == production::Operation::transform && (!debits || !credits))) return false;
    }
    return !step.effect() || (typed && (kind == checkpoint || kind == compensate) &&
        step.effect()->principal == op.principal && step.effect()->authority == op.authority &&
        step.effect()->provenance == op.provenance && transfer_valid(request, *step.effect(), last));
}

bool receipt_valid(const AgendaRecord& record, std::uint64_t revision, bool typed, bool blocked,
                   std::uint64_t prevention) noexcept {
    const auto& r = record.receipt;
    const auto* material = commitment_step(record.request);
    const bool reviewed_trial = material && material->batch() && material->batch()->trial.measurement.is_valid() &&
        !prevention && !blocked && r.state == TimedState::accepted;
    const auto* logistics = detail::i6::logistics_payload(record.request);
    const auto* initiative = detail::i6::extension(record.request);
    const bool initiative_goal = initiative && std::holds_alternative<detail::i6::Open>(initiative->act) &&
        r.state == TimedState::accepted && !prevention && !blocked && r.intervention && r.intervention <= 16;
    const auto* response = initiative ? std::get_if<detail::i6::Response>(&initiative->act) : nullptr;
    const bool initiative_consent = response && r.state == TimedState::accepted && !prevention && !blocked &&
        r.intervention == static_cast<std::uint64_t>(response->result);
    const bool logistics_result = logistics && !prevention && !blocked && r.state == TimedState::accepted &&
        (logistics->act().operation == logistics::Operation::arrive ? r.intervention <= 2 :
         logistics->act().operation == logistics::Operation::replenish && r.intervention &&
            r.intervention <= logistics->act().quantity);
    if (r.state == TimedState::pending || r.state > TimedState::expired ||
        r.revision_before > r.revision_after || r.revision_after > revision ||
        r.rejection > ActionRejection::invalid_operation ||
        r.typed_status > typed::StateStatus::incompatible_catalog ||
        (r.intervention != prevention &&
         (!std::holds_alternative<organization::Payload>(record.request.payload) || prevention || blocked) &&
         !reviewed_trial && !logistics_result && !initiative_goal && !initiative_consent)) return false;
    if (reviewed_trial && (r.intervention < static_cast<unsigned>(production::Outcome::favorable) ||
        r.intervention > static_cast<unsigned>(production::Outcome::inconclusive))) return false;
    const auto delta = r.revision_after - r.revision_before;
    const auto neutral = !delta && !r.roll && r.rejection == ActionRejection::none &&
        r.typed_status == typed::StateStatus::ok;
    if (std::holds_alternative<organization::Payload>(record.request.payload) && !prevention && !blocked) {
        const auto &act = std::get<organization::Payload>(record.request.payload).act();
        return !delta && !r.roll && r.typed_status == typed::StateStatus::ok &&
            (r.state == TimedState::rejected
                ? r.rejection == ActionRejection::precondition_failed && !r.intervention
                : r.state == TimedState::accepted && r.rejection == ActionRejection::none &&
                  (act.operation == organization::Operation::review ||
                   act.operation == organization::Operation::audit_staff ||
                   act.operation == organization::Operation::evaluate_course ||
                   act.operation == organization::Operation::review_experiment || !r.intervention));
    }
    if (initiative && (std::holds_alternative<detail::i7::Bond>(initiative->act) ||
                       std::holds_alternative<detail::i7::Fact>(initiative->act)))
        return !prevention && !blocked && r.state == TimedState::accepted && !r.roll &&
            r.typed_status == typed::StateStatus::ok && r.rejection == ActionRejection::none && !r.intervention;
    if (initiative && std::holds_alternative<detail::i7::Link>(initiative->act))
        return !prevention && !blocked && neutral && r.state == TimedState::accepted;
    if (prevention) return neutral && r.state == TimedState::cancelled;
    if (expired(record.request)) return neutral && r.state == TimedState::expired;
    if (blocked) return neutral && r.state == TimedState::causal_rejected;
    if (r.state >= TimedState::causal_rejected) return false;
    if (initiative) {
        if (response && r.state == TimedState::accepted)
            return initiative_consent && !delta && !r.roll && r.rejection == ActionRejection::none &&
                r.typed_status == typed::StateStatus::ok;
        const auto* opening = std::get_if<detail::i6::Open>(&initiative->act);
        if (opening && r.state == TimedState::accepted)
            return initiative_goal && (!opening->goal || r.intervention == opening->goal) &&
                delta == unsigned(!opening->goal) && !r.roll && r.rejection == ActionRejection::none &&
                r.typed_status == typed::StateStatus::ok;
        const auto personal = std::holds_alternative<detail::i6::Close>(initiative->act);
        return (personal ? delta <= 1 : delta == 0) && !r.roll &&
            r.typed_status == typed::StateStatus::ok &&
            (r.state == TimedState::rejected ?
                !delta && r.rejection == ActionRejection::precondition_failed :
                r.rejection == ActionRejection::none &&
                (r.state == TimedState::accepted || r.state == TimedState::no_change));
    }
    if (logistics) {
        if (r.roll || r.typed_status != typed::StateStatus::ok || (r.intervention && !logistics_result)) return false;
        if (r.state == TimedState::rejected)
            return !delta && r.rejection == ActionRejection::precondition_failed;
        return r.state == TimedState::accepted && delta <= 1 && r.rejection == ActionRejection::none;
    }
    if (std::holds_alternative<AgendaTemporalCrossing>(record.request.payload))
        return neutral && r.state == TimedState::accepted;
    if (std::holds_alternative<AgendaDecisionWake>(record.request.payload))
        return neutral && r.state == TimedState::no_change;
    if (const auto* step = commitment_step(record.request)) {
        if (r.roll || r.state == TimedState::no_change) return false;
        if (r.state == TimedState::accepted) {
            if (!step->effect() && !step->batch()) return neutral;
            const auto* effect = step->effect();
            return delta == 1 && r.rejection == ActionRejection::none && r.typed_status == typed::StateStatus::ok &&
                (!effect || !effect->expected_revision || *effect->expected_revision == r.revision_before);
        }
        if (delta) return false;
        if (r.rejection == ActionRejection::precondition_failed) return r.typed_status == typed::StateStatus::ok;
        return (step->effect() || step->batch()) && r.rejection == ActionRejection::none &&
            r.typed_status != typed::StateStatus::ok && r.typed_status != typed::StateStatus::allocation_failure &&
            r.typed_status != typed::StateStatus::limit_exceeded;
    }
    if (std::holds_alternative<AgendaControl>(record.request.payload) ||
        std::holds_alternative<AgendaTemporalChange>(record.request.payload))
        return !delta && !r.roll && r.typed_status == typed::StateStatus::ok &&
            (r.state == TimedState::rejected ? r.rejection == ActionRejection::precondition_failed : neutral);
    if (typed) {
        if (r.roll || r.rejection != ActionRejection::none) return false;
        if (r.state == TimedState::accepted) {
            const auto expected = std::get<AgendaTransfer>(record.request.payload).expected_revision;
            return delta == 1 && r.typed_status == typed::StateStatus::ok &&
                (!expected || *expected == r.revision_before);
        }
        return r.state == TimedState::rejected && !delta && r.typed_status != typed::StateStatus::ok &&
            r.typed_status != typed::StateStatus::allocation_failure &&
            r.typed_status != typed::StateStatus::limit_exceeded;
    }
    if (r.typed_status != typed::StateStatus::ok) return false;
    if (r.state == TimedState::rejected) return !delta && !r.roll && r.rejection != ActionRejection::none;
    if (r.rejection != ActionRejection::none) return false;
    if (r.state == TimedState::no_change) return !delta && !r.roll;
    const auto op = detail::timed_operation(std::get<ActionOperation>(record.request.payload));
    return op[0] == 5 ? !delta && r.roll && *r.roll >= op[2] && *r.roll <= op[3] : delta == 1 && !r.roll;
}
} // namespace

namespace detail {
bool same_request(const AgendaRequest& a, const AgendaRequest& b) noexcept { return equal(a,b); }
std::uint64_t request_size(const AgendaRequest& request) noexcept {
    auto bytes = request_header + 9 * request.causes.size();
    if (const auto* payload = std::get_if<AgendaTransfer>(&request.payload))
        bytes += transfer_header + payload->debit.size() + payload->credit.size();
    else if (std::holds_alternative<AgendaControl>(request.payload))
        bytes += control_payload;
    else if (std::holds_alternative<AgendaTemporalChange>(request.payload))
        bytes += temporal_change_bytes;
    else if (std::holds_alternative<AgendaTemporalCrossing>(request.payload))
        bytes += temporal_crossing_bytes;
    else if (const auto* step = commitment_step(request)) {
        bytes += commitment_payload;
        if (step->effect()) bytes += transfer_header + step->effect()->debit.size() + step->effect()->credit.size();
        if (step->batch()) {
            bytes += batch_header + movement_bytes * step->batch()->movements.size();
            if (step->batch()->trial.measurement.is_valid()) bytes += trial_bytes;
        }
    } else if (std::holds_alternative<organization::Payload>(request.payload))
        bytes += organization_payload;
    else if (const auto* initiative = i6::extension(request))
        bytes += 4 + initiative->bytes.size();
    else if (const auto* payload = std::get_if<logistics::Payload>(&request.payload))
        bytes += logistics_payload + logistics_line_bytes * payload->act().lines.size() +
                 logistics_leg_bytes * payload->act().route.size();
    else bytes += legacy_payload;
    if (request.lifecycle) bytes += lifecycle_header + 8 * request.lifecycle->recipients.size();
    return bytes;
}

// Each limit is a resource cap. A loader may impose a tighter policy, but
// cannot silently bind a campaign whose persisted allocation policy exceeds it.
bool within_limits(PersistenceLimits a, PersistenceLimits b) noexcept {
    return a.max_bytes <= b.max_bytes && a.max_links <= b.max_links && a.max_streams <= b.max_streams &&
        a.max_definitions <= b.max_definitions && a.max_relations <= b.max_relations &&
        a.max_populations <= b.max_populations && a.max_memberships <= b.max_memberships &&
        a.max_definition_bytes <= b.max_definition_bytes && a.max_knowledge <= b.max_knowledge;
}

bool config_valid(const AgendaConfig& config) noexcept {
    const auto ceiling = archive_ceilings(config.storage);
    return (config.storage == ArchiveStorage::historical || config.storage == ArchiveStorage::autonomy) &&
        config.max_pending > 0 && config.max_pending <= AgendaConfig::max_pending_entries &&
        config.entry_bytes <= ceiling.agenda_bytes && config.reserved_streams <= config.limits.max_streams &&
        config.limits.max_bytes <= ceiling.root_bytes;
}

std::optional<PersistenceLimits> agenda_core_limits(const AgendaConfig& config, bool evolved, bool temporal) noexcept {
    if (!config_valid(config)) return {};
    auto limits = config.limits;
    const auto overhead = archive_overhead(evolved, temporal);
    if (limits.max_bytes < overhead || config.entry_bytes > limits.max_bytes - overhead) return {};
    limits.max_bytes -= overhead + config.entry_bytes;
    return limits;
}

std::optional<PersistenceLimits> agenda_world_limits(const AgendaConfig& config, bool evolved, bool temporal) noexcept {
    auto limits = agenda_core_limits(config, evolved, temporal);
    if (!limits || config.reserved_streams > limits->max_bytes / 16) return {};
    limits->max_bytes -= config.reserved_streams * 16;
    return limits;
}

bool request_valid(const AgendaRequest& request, std::uint64_t last, bool typed, bool evolved, bool temporal, bool commitments, bool autonomy, std::uint8_t organizations, bool production_enabled, bool logistics_enabled, bool initiative_enabled, bool independent_vital) noexcept {
    if(i6::demography_cut(request))return false;
    const auto entity = [last](EntityId id) { return id.is_valid() && id.value() <= last; };
    if (!request.key.id || !entity(request.actor) || request.causes.size() > max_causes ||
        request.payload.valueless_by_exception() || (!evolved && request.lifecycle)) return false;
    if (request.lifecycle) {
        const auto& lifecycle = *request.lifecycle;
        if ((!lifecycle.attempt && !lifecycle.expires_at && lifecycle.recipients.empty()) ||
            lifecycle.recipients.size() > max_recipients ||
            !std::ranges::all_of(lifecycle.recipients, entity) ||
            !std::ranges::is_sorted(lifecycle.recipients) ||
            std::ranges::adjacent_find(lifecycle.recipients) != lifecycle.recipients.end()) return false;
    }
    if (const auto* legacy = std::get_if<ActionOperation>(&request.payload)) {
        if (typed || request.key.priority != AgendaClass::legacy || !timed_operation_valid(*legacy, last)) return false;
    } else if (const auto* transfer = std::get_if<AgendaTransfer>(&request.payload)) {
        if (production_enabled && (transfer->debit == production::stock_property ||
            transfer->credit == production::stock_property)) return false;
        if (!typed || (request.key.priority != AgendaClass::legacy && request.key.priority != AgendaClass::autonomous) ||
            !transfer_valid(request, *transfer, last)) return false;
    } else if (const auto* step = commitment_step(request)) {
        if (!commitments || !commitment_valid(request, *step, last, typed, production_enabled)) return false;
    } else if (const auto* change = std::get_if<AgendaTemporalChange>(&request.payload)) {
        if (!temporal || request.key.priority != AgendaClass::temporal_change || !change_valid(*change, last))
            return false;
    } else if (const auto* crossing = std::get_if<AgendaTemporalCrossing>(&request.payload)) {
        if (!temporal || request.key.priority != AgendaClass::temporal_crossing || !crossing->subsystem ||
            !crossing->generation || request.lifecycle || request.causes.size() > 1 ||
            (!request.causes.empty() && request.causes.front().kind != CauseKind::association)) return false;
    } else if (const auto* wake = std::get_if<AgendaDecisionWake>(&request.payload)) {
        if (!autonomy || !typed || request.key.priority != AgendaClass::decision || request.lifecycle ||
            wake->trigger < DecisionTrigger::enrollment || wake->trigger > DecisionTrigger::boundary ||
            request.causes.size() > 1 ||
            (wake->trigger == DecisionTrigger::boundary && request.causes.empty()))
            return false;
    } else if (const auto* org = std::get_if<organization::Payload>(&request.payload)) {
        const auto &act = org->act();
        if (!organizations || !typed || request.key.priority != AgendaClass::control || request.lifecycle ||
            !entity(act.scope) || (act.subject.is_valid() && !entity(act.subject)) ||
            (act.target.is_valid() && !entity(act.target)) || act.basis >= request.key.id ||
            act.grant >= request.key.id || request.causes.size() > 2 ||
            act.operation < organization::Operation::affiliate ||
            act.operation > (production_enabled ? organization::Operation::review_experiment :
                                                  organization::Operation::defer_secondary) ||
            (organizations < 2 && act.operation > organization::Operation::require_declaration))
            return false;
    } else if (const auto* initiative = i6::extension(request)) {
        const bool vital = independent_vital && std::holds_alternative<i7::Fact>(initiative->act);
        if ((!vital && (!initiative_enabled || !logistics_enabled)) || !typed ||
            !i6::request_valid(request, initiative->act, last)) return false;
    } else if (const auto* payload = std::get_if<logistics::Payload>(&request.payload)) {
        const auto &act = payload->act();
        const auto priority = logistics::control(act.operation) ? AgendaClass::control : AgendaClass::autonomous;
        const auto optional_entity = [&](EntityId id) { return !id.is_valid() || entity(id); };
        if (!logistics_enabled || !typed || request.lifecycle || request.key.priority != priority ||
            act.operation < logistics::Operation::offer || act.operation > logistics::Operation::replenish ||
            !optional_entity(act.scope) || !optional_entity(act.peer) || !optional_entity(act.account) ||
            act.lines.size() > logistics::max_lines || act.route.size() > logistics::max_route ||
            request.causes.size() > 3) return false;
        for (auto id : {act.root, act.previous, act.prerequisite})
            if (id && (id >= request.key.id || !has_cause(request, id))) return false;
        for (const auto &line : act.lines)
            if (!entity(line.source) || !optional_entity(line.destination) || !optional_entity(line.cargo) ||
                !line.quantity || line.source == line.destination || line.cargo == line.source ||
                (line.cargo.is_valid() && line.cargo == line.destination) ||
                (line.asset.is_valid() && (!entity(line.asset) || line.quantity != 1 ||
                    line.asset == line.source || line.asset == line.destination || line.asset == line.cargo))) return false;
        EntityId last_site;
        for (const auto &leg : act.route) {
            if (!entity(leg.from) || !entity(leg.to) || leg.from == leg.to || !leg.duration ||
                (last_site.is_valid() && last_site != leg.from)) return false;
            last_site = leg.to;
        }
    } else {
        const auto& control = std::get<AgendaControl>(request.payload);
        if (!evolved || request.key.priority != AgendaClass::control || !control.target ||
            control.target >= request.key.id || !control.principal || !control.authority || !control.provenance ||
            control.kind < AgendaControlKind::cancel ||
            control.kind > AgendaControlKind::interrupt_after || attempt(request) ||
            (control.kind == AgendaControlKind::interrupt_after
                ? !control.checkpoint || control.checkpoint >= control.target : control.checkpoint != 0)) return false;
    }
    std::uint64_t previous = 0;
    for (const auto& cause : request.causes) {
        if (cause.id <= previous || cause.id >= request.key.id ||
            (cause.kind != CauseKind::association && cause.kind != CauseKind::requires_success)) return false;
        previous = cause.id;
    }
    return true;
}

template<class Pending, class Terminal>
bool validate_agenda_records(const TimelineSnapshot& s, std::uint64_t last, std::uint64_t revision, bool typed,
                             const Pending& pending, const Terminal& terminal, bool initiative) {
    if (!s.agenda || !config_valid(*s.agenda) || !s.records.empty() ||
        pending.size() > s.agenda->max_pending) return false;
    const bool evolved = s.evolution.has_value();
    if ((s.production && (!s.commitments || s.organizations != 2)) || (s.logistics && !s.production)) return false;
    if (initiative && !s.logistics) return false;
    if (s.independent_vital && (initiative || s.organizations || s.production || s.logistics ||
        !typed || s.agenda->storage != ArchiveStorage::autonomy)) return false;
    if (s.organizations > 2 || (s.organizations && s.agenda->storage != ArchiveStorage::autonomy)) return false;
    if (s.commitments && (!evolved || s.temporal_version != 1)) return false;
    if (s.agenda->storage == ArchiveStorage::autonomy && (!s.commitments || !typed)) return false;
    const auto receipt_size = agenda_receipt_size(evolved);
    const auto max_records = s.agenda->entry_bytes /
        (((initiative || s.independent_vital) ? i6::min_record_bytes : min_request) + receipt_size);
    if (pending.size() > max_records || terminal.size() > max_records - pending.size()) return false;
    const auto count = pending.size() + terminal.size();
    std::vector<const AgendaRecord*> by_id(count);
    std::vector<const AgendaRecord*> by_execution(0);
    by_execution.reserve(terminal.size());
    std::optional<AgendaKey> next;
    if (s.development_charge > s.agenda->entry_bytes) return false;
    std::uint64_t charged = s.development_charge;
    const auto index = [&](const auto& records, bool is_pending) {
        std::uint64_t previous = 0;
        for (const auto& record : records) {
            const auto& request = record.request;
            const auto& key = request.key;
            if (key.id <= previous || key.id > count || by_id[key.id - 1] ||
                !request_valid(request, last, typed, evolved, s.temporal_version != 0, s.commitments,
                               s.agenda->storage == ArchiveStorage::autonomy, s.organizations, s.production, s.logistics, initiative, s.independent_vital)) return false;
            previous = key.id;
            by_id[key.id - 1] = &record;
            const auto charge = request_size(request) + receipt_size;
            if (charge > s.agenda->entry_bytes - charged) return false;
            charged += charge;
            if (is_pending) {
                if ((s.independent_vital && i6::extension(request)) || record.receipt != AgendaReceipt{} || key.due < s.now ||
                    std::holds_alternative<AgendaTemporalCrossing>(request.payload) ||
                    (s.frontier && key <= *s.frontier)) return false;
                if (!next || key < *next) next = key;
            } else {
                if (record.receipt.state == TimedState::pending || key.due > s.now) return false;
                by_execution.push_back(&record);
            }
        }
        return true;
    };
    if (!index(pending, true) || !index(terminal, false)) return false;
    const auto lookup = [&](std::uint64_t id) -> const AgendaRecord* {
        return id && id <= count ? by_id[id - 1] : nullptr;
    };
    std::set<std::uint64_t> retried;
    std::set<std::uint64_t> expiration_roots;
    for (const auto* record : by_id) {
        const auto& request = record->request;
        const bool is_pending = record->receipt.state == TimedState::pending;
        for (const auto& cause : request.causes) {
            const auto& parent = *lookup(cause.id);
            if (parent.request.key >= request.key || (!is_pending && parent.receipt.state == TimedState::pending) ||
                (cause.kind == CauseKind::requires_success && (std::holds_alternative<AgendaDecisionWake>(parent.request.payload) ||
                    i6::extension(parent.request))))
                return false;
        }
        if (const auto* step = commitment_step(request);
            step && (!valid_commitment_references(request, *step, lookup) ||
                (is_expiration(request) && !expiration_roots.insert(step->operation.commitment).second)))
            return false;
        if (const auto* current = attempt(request); current &&
            (!valid_attempt(request, *current, lookup) ||
             (current->predecessor && !retried.insert(current->predecessor).second))) return false;
        if (const auto* control = std::get_if<AgendaControl>(&request.payload);
            control && !valid_control(request, *control, lookup)) return false;
    }
    std::ranges::sort(by_execution, {}, [](const auto* record) { return record->request.key; });
    const auto inherited = evolved ? s.evolution->inherited_terminals : by_execution.size();
    if (inherited > by_execution.size()) return false;
    std::map<std::uint64_t, std::uint64_t> cancellations;
    std::map<std::pair<std::uint64_t, std::uint64_t>, std::uint64_t> revocations;
    CommitmentLedger commitments;
    for (std::size_t i = 0; i < by_execution.size(); ++i) {
        const auto& record = *by_execution[i];
        const auto& request = record.request;
        const auto* control = std::get_if<AgendaControl>(&request.payload);
        const auto* step = commitment_step(request);
        if (i < inherited && (request.lifecycle || control || step || request.key.priority >= AgendaClass::temporal_crossing))
            return false;
        const bool blocked = std::ranges::any_of(request.causes, [&](const auto& cause) {
            return cause.kind == CauseKind::requires_success && !success(lookup(cause.id)->receipt.state);
        });
        const auto prevention = preventing_control(request, cancellations, revocations, lookup);
        if (!receipt_valid(record, revision, typed, blocked, prevention) ||
            (i && by_execution[i - 1]->receipt.revision_after > record.receipt.revision_before)) return false;
        if (step && success(record.receipt.state)) {
            const auto& op = step->operation;
            if ((op.operation == CommitmentOperation::propose && !expiration_roots.contains(request.key.id)) ||
                !valid_commitment_prefix(request, commitments, *step, lookup) ||
                !commitments.apply(op, request.key.id, request.key.due, request.actor, true, movements(*step))) return false;
        }
        if (step && is_expiration(request) && record.receipt.state == TimedState::rejected) {
            const auto commitment = commitments.commitments.find(step->operation.commitment);
            if (commitment != commitments.commitments.end() &&
                commitment->second.state < CommitmentState::completed) return false;
        }
        if (control && success(record.receipt.state)) {
            const auto id = request.key.id;
            const bool inserted = control->kind == AgendaControlKind::revoke
                ? revocations.emplace(*grant(lookup(control->target)->request), id).second
                : cancellations.emplace(control->target, id).second;
            if (inserted != (record.receipt.state == TimedState::accepted)) return false;
        }
    }
    if (by_execution.empty() ? s.frontier.has_value() :
        s.frontier != by_execution.back()->request.key) return false;
    if (evolved) {
        const auto cursor = s.evolution->propagation;
        const auto events = by_execution.size() - inherited;
        if (cursor.event > events || (cursor.recipient && (cursor.event == events ||
            cursor.recipient >= recipients(by_execution[inherited + cursor.event]->request).size()))) return false;
    }
    if (!validate_temporal(s, last, charged, by_id, by_execution, next)) return false;
    return !s.continuation || (next && *next == s.continuation->next &&
        next->due <= s.continuation->horizon);
}
bool validate_agenda(const TimelineSnapshot& snapshot, std::uint64_t last, std::uint64_t revision, bool typed,
                     const AgendaRecordMap* pending, const AgendaRecordMap* terminal, bool initiative) {
    if ((!pending || !terminal) && (snapshot.development_charge || !snapshot.development_frozen.empty())) return false;
    if (pending && terminal)
        return validate_agenda_records(snapshot, last, revision, typed,
            std::views::values(*pending), std::views::values(*terminal), initiative);
    return validate_agenda_records(snapshot, last, revision, typed, snapshot.pending, snapshot.terminal, initiative);
}

} // namespace detail

std::uint32_t& Timeline::queue_position(AgendaKey key) noexcept {
    return key.priority == AgendaClass::temporal_crossing ? wake_positions_[key.id - 1] : heap_positions_[key.id - 1];
}

void Timeline::swap_queue_entries(std::size_t first, std::size_t second) noexcept {
    std::swap(queue_[first], queue_[second]);
    queue_position(queue_[first]) = static_cast<std::uint32_t>(first);
    queue_position(queue_[second]) = static_cast<std::uint32_t>(second);
}

void Timeline::prepare_queue_entry(AgendaKey key) {
    heap_positions_.push_back(static_cast<std::uint32_t>(queue_.size()));
    try {
        queue_.push_back(key);
    } catch (...) {
        heap_positions_.pop_back();
        throw;
    }
}

void Timeline::promote_last() noexcept {
    sift_up(queue_.size() - 1);
}

void Timeline::sift_up(std::size_t index) noexcept {
    while (index > 0) {
        const auto parent = (index - 1) / 2;
        if (queue_[parent] <= queue_[index]) break;
        swap_queue_entries(index, parent);
        index = parent;
    }
}

void Timeline::sift_down(std::size_t parent) noexcept {
    while (parent < queue_.size() / 2) {
        auto child = parent * 2 + 1;
        if (child + 1 < queue_.size() && queue_[child + 1] < queue_[child]) ++child;
        if (queue_[parent] <= queue_[child]) break;
        swap_queue_entries(parent, child);
        parent = child;
    }
}

void Timeline::remove_queue_entry(std::size_t index) noexcept {
    swap_queue_entries(index, queue_.size() - 1);
    queue_position(queue_.back()) = no_position;
    queue_.pop_back();
    if (index >= queue_.size()) return;
    if (index && queue_[index] < queue_[(index - 1) / 2]) sift_up(index);
    else sift_down(index);
}

void Timeline::remove_next() noexcept {
    remove_queue_entry(0);
}

const AgendaRecord* Timeline::find(std::uint64_t id) const noexcept {
    if (!id || id > last_id_) return nullptr;
    if (heap_positions_[id - 1] != no_position) return &pending_.find(id)->second;
    if (const auto i = terminal_.find(id); i != terminal_.end()) return &i->second;
    return nullptr;
}

std::optional<TimedState> Timeline::effective_state(std::uint64_t id) const noexcept {
    const auto* record = find(id);
    if (!record) return {};
    if (state_.evolution && record->receipt.state == TimedState::pending &&
        preventing_control(record->request, cancellations_, revocations_, [&](auto cause) { return find(cause); }))
        return TimedState::cancelled;
    return record->receipt.state;
}

const CommitmentProgress* Timeline::commitment(std::uint64_t id) const noexcept {
    const auto found = commitments_.commitments.find(id);
    return found == commitments_.commitments.end() ? nullptr : &found->second;
}

const ReservationProgress* Timeline::reservation(std::uint64_t id) const noexcept {
    const auto found = commitments_.reservations.find(id);
    return found == commitments_.reservations.end() ? nullptr : &found->second;
}

const ReservationCapacity* Timeline::reservation_capacity(EntityId resource) const noexcept {
    const auto found = commitments_.resources.find(resource);
    return found == commitments_.resources.end() ? nullptr : &found->second;
}

std::optional<ReservationCapacity> Timeline::stock(const WorldState& world, EntityId id) const noexcept {
    if (!state_.production || !bound_to(world)) return {};
    const auto amount = stock_amount(world, id);
    if (!amount) return {};
    const auto held = commitments_.held_stock.find(id);
    const auto reserved = held == commitments_.held_stock.end() ? 0 : held->second;
    if (reserved > *amount) return {};
    return ReservationCapacity{*amount, reserved};
}

TimelineSnapshot Timeline::snapshot() const {
    if (advancing_) throw std::logic_error("campaign snapshot during agenda execution");
    auto snapshot = state_;
    snapshot.pending.reserve(pending_.size());
    snapshot.terminal.reserve(terminal_.size());
    for (const auto& entry : pending_) snapshot.pending.push_back(entry.second);
    for (const auto& entry : terminal_) snapshot.terminal.push_back(entry.second);
    return snapshot;
}

void Timeline::swap(Timeline& other) noexcept {
    using std::swap;
    swap(state_.now, other.state_.now);
    swap(state_.agenda, other.state_.agenda);
    swap(state_.evolution, other.state_.evolution);
    swap(state_.frontier, other.state_.frontier);
    swap(state_.continuation, other.state_.continuation);
    state_.records.swap(other.state_.records);
    swap(state_.temporal_version, other.state_.temporal_version);
    swap(state_.commitments, other.state_.commitments);
    swap(state_.organizations, other.state_.organizations);
    swap(state_.production, other.state_.production);
    swap(state_.logistics, other.state_.logistics);
    swap(state_.independent_vital, other.state_.independent_vital);
    swap(state_.development_charge, other.state_.development_charge);
    state_.development_frozen.swap(other.state_.development_frozen);
    commitments_.swap(other.commitments_);
    expirations_.swap(other.expirations_);
    state_.anchors.swap(other.state_.anchors);
    wake_positions_.swap(other.wake_positions_);
    temporal_slots_.swap(other.temporal_slots_);
    subscriptions_.swap(other.subscriptions_);
    swap(reserved_crossings_, other.reserved_crossings_);
    queue_.swap(other.queue_);
    heap_positions_.swap(other.heap_positions_);
    pending_.swap(other.pending_);
    terminal_.swap(other.terminal_);
    cancellations_.swap(other.cancellations_);
    revocations_.swap(other.revocations_);
    retries_.swap(other.retries_);
    event_ids_.swap(other.event_ids_);
    delivery_epoch_.swap(other.delivery_epoch_);
    swap(inherited_frontier_, other.inherited_frontier_);
    swap(last_id_, other.last_id_);
    swap(charged_bytes_, other.charged_bytes_);
}

void Timeline::rebuild(const TimelineSnapshot& snapshot, bool records_decoded) {
    state_.now = snapshot.now;
    state_.agenda = snapshot.agenda;
    state_.evolution = snapshot.evolution;
    state_.commitments = snapshot.commitments;
    state_.organizations = snapshot.organizations;
    state_.production = snapshot.production;
    state_.logistics = snapshot.logistics;
    state_.independent_vital = snapshot.independent_vital;
    state_.frontier = snapshot.frontier;
    state_.continuation = snapshot.continuation;
    if (!extended()) {
        state_.records = snapshot.records;
        for (const auto& record : state_.records)
            if (record.state == TimedState::pending)
                queue_.push_back({record.action.due, AgendaClass::legacy, record.action.id});
    } else {
        if (!records_decoded) {
            for (const auto& record : snapshot.pending)
                pending_.emplace_hint(pending_.end(), record.request.key.id, record);
            for (const auto& record : snapshot.terminal)
                terminal_.emplace_hint(terminal_.end(), record.request.key.id, record);
        }
        const auto receipt_size = detail::agenda_receipt_size(state_.evolution.has_value());
        queue_.reserve(pending_.size());
        for (const auto& [id, record] : pending_) {
            queue_.push_back(record.request.key);
            charged_bytes_ += detail::request_size(record.request) + receipt_size;
        }
        for (const auto& [id, record] : terminal_)
            charged_bytes_ += detail::request_size(record.request) + receipt_size;
        last_id_ = pending_.size() + terminal_.size();
        state_.development_charge = snapshot.development_charge;
        state_.development_frozen = snapshot.development_frozen;
        charged_bytes_ += state_.development_charge;
        rebuild_temporal(snapshot);
        if (state_.evolution) {
            delivery_epoch_ = std::make_shared<const int>(0);
            const auto register_retry = [&](const auto& entry) {
                if (is_expiration(entry.second.request))
                    expirations_.emplace(commitment_step(entry.second.request)->operation.commitment, entry.first);
                if (const auto* current = attempt(entry.second.request); current && current->predecessor)
                    retries_.emplace(current->predecessor, entry.first);
            };
            for (const auto& entry : pending_) register_retry(entry);
            std::vector<AgendaKey> ordered(0);
            ordered.reserve(terminal_.size());
            for (const auto& entry : terminal_) {
                register_retry(entry);
                ordered.push_back(entry.second.request.key);
            }
            std::ranges::sort(ordered);
            const auto inherited = static_cast<std::size_t>(state_.evolution->inherited_terminals);
            if (inherited) inherited_frontier_ = ordered[inherited - 1];
            // Account for every pending receipt before permitting any effects after restore.
            event_ids_.reserve(ordered.size() - inherited + required_event_ordinals(reserved_crossings_));
            for (const auto& key : std::span{ordered}.subspan(inherited)) {
                event_ids_.push_back(key.id);
                const auto& record = terminal_.find(key.id)->second;
                if (const auto* step = commitment_step(record.request);
                    step && record.receipt.state == TimedState::accepted)
                    commitments_.apply(step->operation, key.id, key.due, record.request.actor, true, movements(*step));
                const auto* control = std::get_if<AgendaControl>(&record.request.payload);
                if (!control || record.receipt.state != TimedState::accepted) continue;
                if (control->kind == AgendaControlKind::revoke) {
                    const auto& target = control->target;
                    const auto found = pending_.find(target);
                    const auto& request = found != pending_.end() ? found->second.request :
                        terminal_.find(target)->second.request;
                    revocations_.emplace(*grant(request), key.id);
                } else cancellations_.emplace(control->target, key.id);
            }
        }
    }
    heap_positions_.resize(extended() ? last_id_ : state_.records.size(), no_position);
    for (std::size_t i = 0; i < queue_.size(); ++i)
        queue_position(queue_[i]) = static_cast<std::uint32_t>(i);
    for (auto i = queue_.size() / 2; i > 0; --i) sift_down(i - 1);
}

bool Timeline::bound_to(const WorldState& world) const noexcept {
    const auto& config = *state_.agenda;
    const bool temporal = state_.temporal_version != 0;
    const bool evolved = state_.evolution.has_value();
    if (world.typed_profile_active()) {
        const auto& budget = world.typed_state_->profile.save_budget;
        return budget.storage == config.storage && budget.limits == config.limits &&
            budget.reserved_streams == config.reserved_streams &&
            budget.reserved_agenda_bytes == detail::archive_overhead(evolved, temporal) - detail::campaign_archive_overhead + config.entry_bytes;
    }
    return world.agenda_limits_ == detail::agenda_world_limits(config, evolved, temporal);
}

// A terminal domain transaction may spend its own precharged slot without
// entering the ordinary queue. Its publication is the same accepted typed
// transfer record; the independent checkpoint retains the spending identity.
psych::detail::bonds::Result psych::detail::Root::confirm_terminal(
        Campaign& c, const AgendaRequest& r, AgendaWorkBudget budget) {
    using enum TimelineStatus;
    if (!c.root || !c.root->domain_vital()) return {invalid_request};
    auto& root = *c.root;
    auto& t = root.timeline;
    if (!root.seal->authority->available(root.seal->lineage) || !root.capable(r.actor))
        return {authorization_required};
    if (const auto* existing = t.find(r.key.id)) {
        // Consult the permission for the original request, not caller-provided
        // substitutions. No conflict or receipt information after revocation.
        if (r.actor != existing->request.actor ||
            !root.seal->authority->read_vital_receipt(root.seal->lineage, existing->request))
            return {authorization_required};
        if (!corerpg::detail::same_request(existing->request, r)) return {key_conflict};
        if (!std::binary_search(root.direct_origins.begin(), root.direct_origins.end(), r.key.id))
            return {invalid_request};
        return {no_change, r.key.id, existing->receipt};
    }
    if (root.blocked() || root.vital_due() || !root.capable(r.actor) ||
        !corerpg::detail::request_valid(r, root.world.entity_count(), true, true, true, true,
            true, t.state_.organizations, t.state_.production, t.state_.logistics) ||
        !std::holds_alternative<AgendaTransfer>(r.payload) ||
        std::get<AgendaTransfer>(r.payload).campaign != root.state().profile.campaign)
        return {invalid_request};
    if (!budget.actions) return {action_limit};
    if (!budget.effects) return {effect_limit};
    if (!budget.events) return {event_limit};
    try {
        const auto boundary = root.social_boundary();
        if (boundary && *boundary < r.key) {
            if (boundary->due != t.now()) return {authorization_required};
            TimelineResult inspected{};
            // Resolve a genuinely inapplicable opportunity without skipping
            // an earlier viable social action or publishing a side effect.
            const auto prior = root.deliberate(c, budget, inspected, true);
            if (prior != no_change) return {prior};
        }
        if (!c.stage_allowed(r) || !c.professional_stage(r))
            return {authorization_required};
        const auto status = root.confirm_terminal(r);
        if (status != completed) return {status};
        if (!root.occupations.empty()) c.index_activity(*t.find(r.key.id));
        return {status, r.key.id, t.find(r.key.id)->receipt, {1,1,1,0}};
    } catch (const std::bad_alloc&) {
        return {allocation_failure};
    }
}
TimelineStatus psych::detail::Root::confirm_terminal(const AgendaRequest& r) {
    using enum TimelineStatus;
    auto& t = timeline;
    const auto origin = vital_intent(r);
    if (!origin || origin->cause != 1 || !vital_eligible(*origin) ||
        !ledger.source_reserves.get(origin->subject.value()) ||
        r.lifecycle || !r.causes.empty() || current() || t.advancing_ ||
        t.last_id_ == UINT64_MAX || r.key.id != t.last_id_ + 1 ||
        r.key.due != t.now() || (t.state_.frontier && r.key <= *t.state_.frontier) ||
        (!t.queue_.empty() && r.key >= t.queue_.front()) ||
        !seal->authority->available(seal->lineage) || !policy().authorize(world, r, nullptr))
        return authorization_required;
    if (!development_allows_origin(r.key.due, origin->subject, true)) return limit_exceeded;
    // Supersede only a later, unconfirmed obligation (reversible or terminal).
    // Preserve its queued request and receipt charge; finish_vital releases
    // only a reversible hold. A confirmed or earlier action must run first.
    const auto subject = origin->subject.value();
    const auto* previous = ledger.vital_operations.get(subject);
    if (previous) {
        const auto* pending = t.find(previous->id);
        if (!pending || pending->receipt.state != TimedState::pending ||
            pending->request.key <= r.key)
            return authorization_required;
    }
    try {
        auto l = ledger;
        if (previous) l.finish_vital(subject, previous->id);
        l.start_vital(subject, r.key.id, 1);
        l.spend_source(origin->subject.value());
        const auto used = t.charged_bytes_ - ledger.bytes + corerpg::detail::request_size(r) + 36;
        if (world.revision() == UINT64_MAX ||
            !fits_bonds(l, used + t.reserved_crossings_, r.key.id, world.revision() + 1))
            return limit_exceeded;
        WorldState candidate(world);
        const auto result = ::corerpg::transfer(candidate, r, std::get<AgendaTransfer>(r.payload));
        if (result.status == typed::StateStatus::allocation_failure) return allocation_failure;
        if (result.status == typed::StateStatus::limit_exceeded) return capacity_failure;
        if (result.status != typed::StateStatus::ok || result.revision_after != world.revision() + 1)
            return authorization_required;
        AgendaRecord record{r, {TimedState::accepted, world.revision(), candidate.revision(),
            ActionRejection::none, typed::StateStatus::ok, {}, 0}};
        const auto witness = extend_origin(committed_origins, record);
        decltype(t.terminal_) staged{std::less<U>{}};
        staged.try_emplace(r.key.id, record);
        const auto grow = [&](auto& storage, U need) {
            if (need <= storage.capacity()) return;
            const auto max = t.state_.agenda->entry_bytes / (corerpg::detail::i6::min_record_bytes + 36);
            storage.reserve(std::max<U>(need, std::min<U>(max, storage.capacity()*2 + 1)));
        };
        grow(t.heap_positions_, r.key.id);
        grow(t.event_ids_, t.required_event_ordinals(t.reserved_crossings_) + 1);
        grow(direct_origins, direct_origins.size() + 1);
        if (!seal->authority->available(seal->lineage) || !policy().authorize(world, r, nullptr))
            return authorization_required;
        t.terminal_.insert(staged.extract(staged.begin()));
        t.heap_positions_.push_back(Timeline::no_position);
        t.event_ids_.push_back(r.key.id);
        t.state_.frontier = r.key;
        ++t.state_.evolution->propagation.event;
        t.last_id_ = r.key.id;
        t.charged_bytes_ = used + l.bytes;
        direct_origins.push_back(r.key.id);
        committed_origins = witness;
        world.swap_state(candidate);
        ledger = std::move(l);
        return completed;
    } catch (const std::bad_alloc&) {
        return allocation_failure;
    } catch (const std::length_error&) {
        return capacity_failure;
    }
}

TimelineStatus Timeline::schedule(const WorldState& world, const AgendaRequest& request) {
    return schedule_internal(world, request, false);
}

TimelineStatus Timeline::schedule_internal(const WorldState& world, const AgendaRequest& request, bool initiative) {
    if (!extended() || advancing_ || !bound_to(world) ||
        std::holds_alternative<AgendaTemporalCrossing>(request.payload)) return TimelineStatus::invalid_request;
    const auto id = request.key.id;
    if (const auto* previous = find(id))
        return equal(previous->request, request) ? TimelineStatus::no_change : TimelineStatus::key_conflict;
    const bool evolved = state_.evolution.has_value();
    if (!detail::request_valid(request, world.entity_count(), world.typed_profile_active(), evolved,
                               state_.temporal_version != 0, state_.commitments,
                               state_.agenda->storage == ArchiveStorage::autonomy, state_.organizations, state_.production, state_.logistics, initiative))
        return TimelineStatus::invalid_request;
    const auto* step = commitment_step(request);
    const auto* transfer = std::get_if<AgendaTransfer>(&request.payload);
    if (step && step->effect()) transfer = step->effect();
    if (transfer && typed::TypedState::campaign(world) != transfer->campaign)
        return TimelineStatus::invalid_request;
    if (last_id_ == UINT64_MAX || id != last_id_ + 1 || request.key.due < now() ||
        (state_.frontier && request.key <= *state_.frontier)) return TimelineStatus::invalid_request;
    for (const auto& cause : request.causes) {
        const auto* previous = find(cause.id);
        if (!previous || previous->request.key >= request.key ||
            (cause.kind == CauseKind::requires_success && (std::holds_alternative<AgendaDecisionWake>(previous->request.payload) ||
                detail::i6::extension(previous->request))))
            return TimelineStatus::invalid_request;
    }
    const auto lookup = [&](std::uint64_t id) { return find(id); };
    if (const auto* control = std::get_if<AgendaControl>(&request.payload);
        control && !valid_control(request, *control, lookup)) return TimelineStatus::invalid_request;
    const bool expiration = is_expiration(request);
    if (step && (!valid_commitment_references(request, *step, lookup) ||
        (expiration && expirations_.contains(step->operation.commitment))))
        return TimelineStatus::invalid_request;
    const auto* retry = attempt(request);
    if (retry && (!valid_attempt(request, *retry, lookup) || retries_.contains(retry->predecessor)))
        return TimelineStatus::invalid_request;
    const auto charge = detail::request_size(request) + detail::agenda_receipt_size(evolved);
    if (queue_.size() >= state_.agenda->max_pending || charge > state_.agenda->entry_bytes - charged_bytes_ - reserved_crossings_)
        return TimelineStatus::limit_exceeded;
    try {
        // Construct a detached node. Vector failure leaves live indexes untouched.
        decltype(pending_) staging{std::less<std::uint64_t>{}};
        staging.try_emplace(id, request, AgendaReceipt{});
        const auto ordinals = required_event_ordinals(reserved_crossings_) + 1;
        if (evolved && ordinals > event_ids_.capacity()) {
            // Reserve the terminal's ordinal at admission, outside the advancing path.
            const auto maximum = state_.agenda->entry_bytes /
                (detail::min_request + detail::agenda_receipt_size(true));
            const auto growth = std::min<std::uint64_t>(maximum, event_ids_.capacity() * 2 + 1);
            event_ids_.reserve(std::max<std::uint64_t>(ordinals, growth));
        }
        // Dependency indexes are allocated before queue insertion and published together.
        decltype(expirations_)::node_type expiration_node;
        if (expiration) {
            decltype(expirations_) staging_index{std::less<std::uint64_t>{}};
            expiration_node = staging_index.extract(staging_index.emplace(step->operation.commitment, id).first);
        }
        if (retry && retry->predecessor) {
            const auto position = retries_.emplace(retry->predecessor, id).first;
            try {
                prepare_queue_entry(request.key);
            } catch (...) {
                retries_.erase(position);
                throw;
            }
        } else prepare_queue_entry(request.key);
        pending_.insert(staging.extract(staging.begin()));
        if (expiration) expirations_.insert(std::move(expiration_node));
    } catch (const std::bad_alloc&) {
        return TimelineStatus::allocation_failure;
    } catch (const std::length_error&) {
        return TimelineStatus::capacity_failure;
    }
    promote_last();
    last_id_ = id;
    charged_bytes_ += charge;
    if (state_.continuation) state_.continuation->next = queue_.front();
    return TimelineStatus::completed;
}

void Timeline::discard_appended(std::uint64_t first, std::optional<AgendaContinuation> previous) noexcept {
    while (last_id_ >= first) {
        const auto pos = pending_.find(last_id_);
        const auto &r = pos->second.request;
        if (is_expiration(r)) expirations_.erase(commitment_step(r)->operation.commitment);
        if (const auto *retry = attempt(r); retry && retry->predecessor) retries_.erase(retry->predecessor);
        charged_bytes_ -= detail::request_size(r) + detail::agenda_receipt_size(state_.evolution.has_value());
        remove_queue_entry(heap_positions_.back());
        heap_positions_.pop_back();
        pending_.erase(pos);
        --last_id_;
    }
    state_.continuation = previous;
}

TimelineResult Timeline::advance_extended(WorldState& world, RandomStreams& random,
                                           std::uint64_t horizon, AgendaWorkBudget budget,
                                           AgendaAuthorization authorize, psych::Campaign* campaign) noexcept {
    if (advancing_ || !bound_to(world) || random.stream_limit_ != state_.agenda->reserved_streams)
        return {TimelineStatus::invalid_request, 0, now(), false, {}};
    if (horizon < now()) return {TimelineStatus::backwards_time, 0, now(), state_.continuation.has_value(),
                                 state_.continuation};
    advancing_ = true;
    const struct ResetOnExit {
        bool& flag;
        ~ResetOnExit() { flag = false; }
    } reset{advancing_};
    const bool evolved = state_.evolution.has_value();
    std::size_t processed = 0, effects = 0, events = 0;
    const auto pause = [&](TimelineStatus status) {
        const AgendaContinuation continuation{horizon, queue_.front()};
        if (processed || status == TimelineStatus::action_limit || status == TimelineStatus::effect_limit ||
            status == TimelineStatus::event_limit) state_.continuation = continuation;
        return TimelineResult{status, processed, now(), true, continuation, effects, events};
    };
    // A standard container copy can drop spare capacity. Repair it before any action.
    const auto ordinals = required_event_ordinals(reserved_crossings_);
    if (evolved && ordinals > event_ids_.capacity() && budget.actions && budget.events &&
        !queue_.empty() && queue_.front().due <= horizon) {
        try {
            event_ids_.reserve(ordinals);
        } catch (const std::bad_alloc&) {
            return pause(TimelineStatus::allocation_failure);
        } catch (const std::length_error&) {
            return pause(TimelineStatus::capacity_failure);
        }
    }
    while (!queue_.empty() && queue_.front().due <= horizon) {
        if (processed == budget.actions) return pause(TimelineStatus::action_limit);
        if (evolved && events == budget.events) return pause(TimelineStatus::event_limit);
        const auto key = queue_.front();
        if (key.priority == AgendaClass::temporal_crossing) {
            if (campaign) {
                const auto& root = *campaign->root;
                const auto& anchor = state_.anchors[static_cast<std::uint32_t>(key.id - 1)];
                if (root.vital_reserved(anchor.definition.identity) &&
                    !root.development_allows_origin(key.due, anchor.definition.identity.owner, true))
                    return pause(TimelineStatus::limit_exceeded);
            }
            try {
                const auto status = execute_crossing(world, key);
                if (status != TimelineStatus::completed) return pause(status);
                if (campaign) campaign->root->development_crossing(*find(last_id_));
            } catch (const std::bad_alloc&) {
                return pause(TimelineStatus::allocation_failure);
            } catch (const std::length_error&) {
                return pause(TimelineStatus::capacity_failure);
            }
            ++processed;
            ++events;
            continue;
        }
        const auto position = pending_.find(key.id);
        const auto& request = position->second.request;
        const auto* control = std::get_if<AgendaControl>(&request.payload);
        const auto* change = std::get_if<AgendaTemporalChange>(&request.payload);
        const auto* step = commitment_step(request);
        const bool expiration = is_expiration(request);
        const bool wake = std::holds_alternative<AgendaDecisionWake>(request.payload);
        const bool org = std::holds_alternative<organization::Payload>(request.payload);
        const auto* initiative = detail::i6::extension(request);
        const auto* logistics = detail::i6::logistics_payload(request);
        if ((org || logistics || initiative) && !campaign) return pause(TimelineStatus::authorization_required);
        if (!control && !change && !step && !wake && !org && !logistics && !initiative && world.typed_profile_active() != std::holds_alternative<AgendaTransfer>(request.payload))
            return pause(TimelineStatus::profile_requires_transaction);
        AgendaReceipt receipt{TimedState::causal_rejected, world.revision(), world.revision(),
                              ActionRejection::none, typed::StateStatus::ok, {}};
        const bool blocked = std::ranges::any_of(request.causes, [&](const auto& cause) {
            return cause.kind == CauseKind::requires_success && !success(terminal_.find(cause.id)->second.receipt.state);
        });
        const auto lookup = [&](std::uint64_t id) { return find(id); };
        const auto prevention = evolved ? preventing_control(request, cancellations_, revocations_, lookup) : 0;
        const bool timeout = evolved && expired(request);
        const bool eligible = !prevention && !timeout && !blocked;
        const bool vital = campaign && campaign->root->vital_action(request);
        const auto origin = vital ? campaign->root->vital_intent(request) : std::nullopt;
        const auto* operation = origin ? campaign->root->ledger.vital_operations.get(origin->subject.value()) : nullptr;
        const bool valid_origin = !vital || (origin && operation && operation->id == key.id &&
            campaign->root->vital_eligible(*origin) &&
            campaign->root->development_allows_origin(key.due, origin->subject, origin->cause == 1));
        const bool needs_authorization = !expiration && (control || change || step || request.lifecycle || vital);
        if (eligible && needs_authorization && !authorize)
            return pause(TimelineStatus::authorization_required);
        const auto target = control ? control->target : step ? step->operation.commitment : 0;
        const bool is_transfer = std::holds_alternative<AgendaTransfer>(request.payload);
        const bool stage = !campaign || !is_transfer || vital ||
            campaign->root->development_action_allowed(request.actor, std::get<AgendaTransfer>(request.payload).action_kind, key.due);
        const bool permitted = eligible && valid_origin && stage && (!campaign || campaign->root->development_edit_allowed(request, true)) && (!is_transfer || !campaign || campaign->root->capable(request.actor)) && (!(control || change || logistics || (step && !expiration)) ||
                active_actor(world, request.actor)) &&
            (!needs_authorization || authorize(world, request, lookup(target)));
        auto step_cost = step && step->batch() ? movements(*step).size() : std::size_t{1};
        if (logistics) {
            const auto &act = logistics->act();
            auto lines = act.lines.size();
            if (act.operation == logistics::Operation::settle || act.operation == logistics::Operation::load) {
                const auto *parent = lookup(act.root);
                const auto *definition = parent ? std::get_if<logistics::Payload>(&parent->request.payload) : nullptr;
                if (definition) lines = definition->act().lines.size();
            }
            step_cost = std::max<std::size_t>(1, 3 * lines);
        }
        const bool personal_initiative = initiative &&
            (std::holds_alternative<detail::i6::Open>(initiative->act) ||
             std::holds_alternative<detail::i6::Close>(initiative->act));
        if (permitted && !control && !wake && (!initiative || personal_initiative) &&
            step_cost > budget.effects - effects)
            return pause(TimelineStatus::effect_limit);
        // A non-bonded transaction cannot spend the revisions retained for
        // unilateral exits and the vital domain.
        if (permitted && campaign && campaign->root->ledger.revisions &&
            (is_transfer || logistics || (step && (step->batch() || step->effect()))) &&
            world.revision() >= UINT64_MAX-campaign->root->ledger.revisions)
            return pause(TimelineStatus::capacity_failure);
        // Reserve the rejected path before applying any domain operation;
        // success retains the hold until the independently sourced control.
        std::optional<psych::detail::bonds::Ledger> released;
        if (origin && operation && operation->id == key.id) {
            try {
                released.emplace(campaign->root->ledger);
                released->finish_vital(origin->subject.value(), key.id);
            } catch (const std::bad_alloc&) {
                return pause(TimelineStatus::allocation_failure);
            }
        }
        if (prevention) {
            receipt.state = TimedState::cancelled;
            receipt.intervention = prevention;
        } else if (timeout) receipt.state = TimedState::expired;
        else if (eligible && !permitted) {
            receipt.state = TimedState::rejected;
            if (!control && !change && !step && !logistics && world.typed_profile_active())
                receipt.typed_status = typed::StateStatus::domain_rejected;
            else receipt.rejection = ActionRejection::precondition_failed;
        } else if (permitted && control) {
            try {
                const bool inserted = control->kind == AgendaControlKind::revoke
                    ? revocations_.try_emplace(*grant(lookup(control->target)->request),
                                               key.id).second
                    : cancellations_.try_emplace(control->target, key.id).second;
                receipt.state = inserted ? TimedState::accepted : TimedState::no_change;
            } catch (const std::bad_alloc&) {
                return pause(TimelineStatus::allocation_failure);
            } catch (const std::length_error&) {
                return pause(TimelineStatus::capacity_failure);
            }
        } else if (permitted && change) {
            try {
                const auto prior = campaign ? campaign->root->development_deadline(change->identity) : std::nullopt;
                const auto status = apply_temporal_change(request, *change);
                if (prior && status == TimelineStatus::completed)
                    campaign->root->development_rekey(change->identity, *prior);
                receipt.state = status == TimelineStatus::completed ? TimedState::accepted :
                    status == TimelineStatus::no_change ? TimedState::no_change : TimedState::rejected;
                if (receipt.state == TimedState::rejected) receipt.rejection = ActionRejection::precondition_failed;
            } catch (const std::bad_alloc&) {
                return pause(TimelineStatus::allocation_failure);
            } catch (const std::length_error&) {
                return pause(TimelineStatus::capacity_failure);
            }
            ++effects;
        } else if (permitted && step) {
            try {
                const auto& op = step->operation;
                bool valid = (op.operation != CommitmentOperation::propose || expirations_.contains(key.id)) &&
                    (!op.participant.is_valid() || active_actor(world, op.participant)) &&
                    (!op.resource.is_valid() || active_actor(world, op.resource)) &&
                    valid_commitment_prefix(request, commitments_, *step, lookup);
                if (valid && op.required_reservation) {
                    const auto* required = reservation(op.required_reservation);
                    valid = required && active_actor(world, required->resource);
                }
                const auto lines = movements(*step);
                if (valid && (step->effect() || step->batch())) {
                    valid = commitments_.apply(op, key.id, key.due, request.actor, false, lines);
                    if (valid) {
                        const auto outcome = step->batch() ? trial_outcome(world, *step->batch()) :
                            production::Outcome::ordinary;
                        const auto result = step->batch() ?
                            (campaign && state_.logistics && !campaign->production_capacity(*step, outcome)
                                ? typed::CompositeResult{{typed::StateStatus::domain_rejected, world.revision(), world.revision()}}
                                : transform(world, request, *step, outcome)) : transfer(world, request, *step->effect());
                        if (result.status == typed::StateStatus::allocation_failure)
                            return pause(TimelineStatus::allocation_failure);
                        if (result.status == typed::StateStatus::limit_exceeded)
                            return pause(TimelineStatus::capacity_failure);
                        receipt.typed_status = result.status;
                        receipt.revision_after = result.revision_after;
                        valid = result.status == typed::StateStatus::ok;
                        if (valid) receipt.intervention = static_cast<unsigned>(outcome);
                    }
                }
                const auto amount = op.operation == CommitmentOperation::reserve_stock
                    ? stock_amount(world, op.resource) : std::optional<std::uint64_t>{UINT64_MAX};
                if (valid && amount && commitments_.apply(op, key.id, key.due, request.actor, true, lines, *amount))
                    receipt.state = TimedState::accepted;
                else {
                    receipt.state = TimedState::rejected;
                    if (receipt.typed_status == typed::StateStatus::ok)
                        receipt.rejection = ActionRejection::precondition_failed;
                }
            } catch (const std::bad_alloc&) {
                return pause(TimelineStatus::allocation_failure);
            } catch (const std::length_error&) {
                return pause(TimelineStatus::capacity_failure);
            }
            effects += step_cost;
        } else if (permitted && initiative) {
            try {
                const auto status = campaign->execute_initiative(request, receipt);
                if (status != TimelineStatus::completed) return pause(status);
                effects += personal_initiative;
            } catch (const std::bad_alloc&) {
                return pause(TimelineStatus::allocation_failure);
            }
        } else if (permitted && logistics) {
            try {
                const auto status = campaign->execute_logistics(request, receipt);
                if (status != TimelineStatus::completed) return pause(status);
            } catch (const std::bad_alloc&) {
                return pause(TimelineStatus::allocation_failure);
            } catch (const std::length_error&) {
                return pause(TimelineStatus::capacity_failure);
            }
            effects += step_cost;
        } else if (permitted && org) {
            try {
                const auto status = campaign->execute_organization(request, receipt);
                if (status != TimelineStatus::completed) return pause(status);
            } catch (const std::bad_alloc&) {
                return pause(TimelineStatus::allocation_failure);
            } catch (const std::length_error&) {
                return pause(TimelineStatus::capacity_failure);
            }
            ++effects;
        } else if (permitted && wake) {
            receipt.state = TimedState::no_change;
        } else if (permitted) {
            if (const auto* typed = std::get_if<AgendaTransfer>(&request.payload)) {
                std::optional<HistoryHash> witness;
                if (vital && origin && campaign->root->domain_vital()) {
                    try {
                        // Prepare proof BEFORE the typed mutation. Only a
                        // successfully committed exact receipt publishes it.
                        const AgendaRecord expected{request, {TimedState::accepted,
                            world.revision(), world.revision() + 1, ActionRejection::none,
                            typed::StateStatus::ok, {}, 0}};
                        witness = psych::detail::Root::extend_origin(campaign->root->committed_origins, expected);
                    } catch (const std::bad_alloc&) {
                        return pause(TimelineStatus::allocation_failure);
                    }
                }
                const auto result = transfer(world, request, *typed);
                if (result.status == typed::StateStatus::allocation_failure)
                    return pause(TimelineStatus::allocation_failure);
                if (result.status == typed::StateStatus::limit_exceeded)
                    return pause(TimelineStatus::capacity_failure);
                receipt.state = result.status == typed::StateStatus::ok ? TimedState::accepted : TimedState::rejected;
                receipt.revision_after = result.revision_after;
                receipt.typed_status = result.status;
                if (witness && result.status == typed::StateStatus::ok)
                    campaign->root->committed_origins = *witness;
            } else {
                try {
                    const auto result = ActionEngine::process(world, random,
                        {request.actor, std::get<ActionOperation>(request.payload)});
                    receipt.state = result.outcome == ActionOutcome::accepted ? TimedState::accepted :
                        result.outcome == ActionOutcome::no_change ? TimedState::no_change : TimedState::rejected;
                    receipt.revision_after = result.revision_after;
                    receipt.rejection = result.rejection;
                    if (const auto* roll = std::get_if<RollConsequence>(&result.consequence)) receipt.roll = roll->value;
                } catch (const std::bad_alloc&) {
                    return pause(TimelineStatus::allocation_failure);
                } catch (const std::length_error&) {
                    return pause(TimelineStatus::capacity_failure);
                }
            }
            ++effects;
        }
        if (released && receipt.state != TimedState::accepted) {
            auto& ledger = campaign->root->ledger;
            charged_bytes_ -= ledger.bytes - released->bytes;
            ledger = std::move(*released);
        }
        if (evolved) {
            event_ids_.push_back(key.id);
            ++events;
        }
        // Transfer an already allocated node. Key comparison and publication cannot allocate.
        position->second.receipt = receipt;
        terminal_.insert(pending_.extract(position));
        if (campaign && change) campaign->root->development_rate_finished(key.id);
        remove_queue_entry(heap_positions_[key.id - 1]);
        state_.frontier = key;
        state_.now = key.due;
        ++processed;
    }
    state_.continuation.reset();
    state_.now = horizon;
    return {TimelineStatus::completed, processed, now(), false, {}, effects, events};
}

std::optional<std::uint64_t> AgendaEvent::transaction() const noexcept {
    if (record.receipt.state != TimedState::accepted ||
        (std::holds_alternative<AgendaControl>(record.request.payload) ||

         std::holds_alternative<AgendaTemporalCrossing>(record.request.payload) ||
         std::holds_alternative<AgendaDecisionWake>(record.request.payload) ||
         std::holds_alternative<organization::Payload>(record.request.payload) ||
         detail::i6::extension(record.request))) return {};
    return id();
}

std::optional<AgendaEvent> Timeline::event(std::uint64_t id) const noexcept {
    if (!state_.evolution) return {};
    const auto found = terminal_.find(id);
    if (found == terminal_.end() || (inherited_frontier_ && found->second.request.key <= *inherited_frontier_))
        return {};
    return AgendaEvent{found->second};
}

AgendaPropagation Timeline::poll_propagation(std::size_t max_work) noexcept {
    if (!state_.evolution || advancing_) return {};
    auto& cursor = state_.evolution->propagation;
    std::size_t examined = 0;
    while (examined < max_work && cursor.event < event_ids_.size()) {
        const auto id = event_ids_[cursor.event];
        const auto audience = recipients(terminal_.find(id)->second.request);
        ++examined;
        if (cursor.recipient < audience.size())
            return {AgendaDelivery{cursor, id, audience[cursor.recipient], this, delivery_epoch_}, examined, true};
        cursor = {cursor.event + 1, 0};
    }
    return {{}, examined, cursor.event < event_ids_.size()};
}

bool Timeline::live_delivery(const AgendaDelivery& delivery) const noexcept {
    if (!state_.evolution || delivery.owner_ != this || delivery.epoch_ != delivery_epoch_ ||
        delivery.cursor.event >= event_ids_.size() || event_ids_[delivery.cursor.event] != delivery.event)
        return false;
    const auto audience = recipients(terminal_.find(delivery.event)->second.request);
    return delivery.cursor.recipient < audience.size() && audience[delivery.cursor.recipient] == delivery.recipient;
}

TimelineStatus Timeline::ack_propagation(const AgendaDelivery& delivery) noexcept {
    if (advancing_ || !live_delivery(delivery)) return TimelineStatus::invalid_request;
    const auto audience = recipients(terminal_.find(delivery.event)->second.request);
    auto& cursor = state_.evolution->propagation;
    if (delivery.cursor < cursor) return TimelineStatus::no_change;
    if (delivery.cursor != cursor) return TimelineStatus::invalid_request;
    if (++cursor.recipient == audience.size()) cursor = {cursor.event + 1, 0};
    return TimelineStatus::completed;
}

std::optional<AgendaSession> Timeline::open_observation_session(EntityId observer) {
    if (advancing_ || !state_.evolution || !observer.is_valid()) return {};
    return AgendaSession{this, observer, delivery_epoch_, std::make_shared<const int>(0)};
}

bool Timeline::live_session(const AgendaSession& session) const noexcept {
    return session.owner_ == this && session.identity_ && session.epoch_ == delivery_epoch_;
}

std::optional<AgendaObservationReceipt> Timeline::observe(const WorldState& world, AgendaSession& session,
        const AgendaDelivery& delivery, AgendaObservationPolicy authorize) noexcept {
    if (advancing_ || !live_session(session) || !authorize || !bound_to(world) ||
        session.observer_ != delivery.recipient || !world.contains(session.observer_) ||
        !live_delivery(delivery) || delivery.cursor != state_.evolution->propagation)
        return {};
    // The policy can inspect the stable world and event, with campaign writes blocked here.
    advancing_ = true;
    const bool authorized = authorize(world, session.observer_, AgendaEvent{terminal_.find(delivery.event)->second});
    advancing_ = false;
    if (!authorized) return {};
    if (session.delivered_ == delivery.cursor) {
        if (!session.awaiting_ack_) return {};
    } else {
        if (session.awaiting_ack_ || session.ordinal_ == UINT64_MAX) return {};
        session.delivered_ = delivery.cursor;
        ++session.ordinal_;
        session.awaiting_ack_ = true;
    }
    return AgendaObservationReceipt{session.identity_, session.ordinal_};
}

bool Timeline::ack_observation(AgendaSession& session, const AgendaObservationReceipt& receipt) const noexcept {
    if (advancing_ || !live_session(session) || receipt.session_ != session.identity_ ||
        receipt.ordinal_ != session.ordinal_) return false;
    session.awaiting_ack_ = false;
    return true;
}

void Timeline::close_observation_session(AgendaSession& session) const noexcept {
    if (session.owner_ == this && !advancing_) session.identity_.reset();
}
} // namespace corerpg
