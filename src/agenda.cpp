#include "agenda_internal.hpp"
#include "timeline_internal.hpp"
#include "typed_persistence_internal.hpp"
#include "persistence_internal.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace corerpg {
namespace {
bool success(TimedState state) noexcept {
    return state == TimedState::accepted || state == TimedState::no_change;
}

bool equal(const AgendaRequest& a, const AgendaRequest& b) noexcept {
    if (a.key != b.key || a.actor != b.actor || a.causes != b.causes ||
        a.payload.index() != b.payload.index()) return false;
    if (const auto* legacy = std::get_if<ActionOperation>(&a.payload))
        return detail::timed_operation(*legacy) == detail::timed_operation(std::get<ActionOperation>(b.payload));
    return std::get<AgendaTransfer>(a.payload) == std::get<AgendaTransfer>(b.payload);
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

bool receipt_valid(const AgendaRecord& record, std::uint64_t revision, bool typed, bool blocked) noexcept {
    const auto& r = record.receipt;
    if (r.state == TimedState::pending || r.state > TimedState::causal_rejected ||
        r.revision_before > r.revision_after || r.revision_after > revision ||
        r.rejection > ActionRejection::invalid_operation ||
        r.typed_status > typed::StateStatus::incompatible_catalog ||
        blocked != (r.state == TimedState::causal_rejected)) return false;
    const auto delta = r.revision_after - r.revision_before;
    if (blocked) return !delta && !r.roll && r.rejection == ActionRejection::none &&
        r.typed_status == typed::StateStatus::ok;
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
std::uint64_t request_size(const AgendaRequest& request) noexcept {
    const auto* payload = std::get_if<AgendaTransfer>(&request.payload);
    return request_header + 9 * request.causes.size() +
        (payload ? transfer_header + payload->debit.size() + payload->credit.size() : legacy_payload);
}

bool config_valid(const AgendaConfig& config) noexcept {
    return config.max_pending > 0 && config.max_pending <= AgendaConfig::max_pending_entries &&
        config.entry_bytes <= AgendaConfig::max_entry_bytes && config.reserved_streams <= config.limits.max_streams &&
        config.limits.max_bytes <= PersistenceLimits{}.max_bytes;
}

std::optional<PersistenceLimits> agenda_core_limits(const AgendaConfig& config) noexcept {
    if (!config_valid(config)) return {};
    auto limits = config.limits;
    if (limits.max_bytes < agenda_overhead || config.entry_bytes > limits.max_bytes - agenda_overhead) return {};
    limits.max_bytes -= agenda_overhead + config.entry_bytes;
    return limits;
}

std::optional<PersistenceLimits> agenda_world_limits(const AgendaConfig& config) noexcept {
    auto limits = agenda_core_limits(config);
    if (!limits || config.reserved_streams > limits->max_bytes / 16) return {};
    limits->max_bytes -= config.reserved_streams * 16;
    return limits;
}

bool request_valid(const AgendaRequest& request, std::uint64_t last, bool typed) noexcept {
    const auto entity = [last](EntityId id) { return id.is_valid() && id.value() <= last; };
    if (!request.key.id || !entity(request.actor) || request.causes.size() > max_causes ||
        request.payload.valueless_by_exception()) return false;
    if (const auto* legacy = std::get_if<ActionOperation>(&request.payload)) {
        if (typed || request.key.priority != AgendaClass::legacy || !timed_operation_valid(*legacy, last)) return false;
    } else {
        const auto& t = std::get<AgendaTransfer>(request.payload);
        const auto key = [](std::string_view value) {
            return !value.empty() && value.size() <= max_property_key &&
                std::ranges::all_of(value, [](unsigned char ch) { return ch >= 33 && ch <= 126; });
        };
        if (!typed || (request.key.priority != AgendaClass::legacy && request.key.priority != AgendaClass::autonomous) ||
            !entity(t.source) || !entity(t.target) || t.source == t.target ||
            (request.actor != t.source && request.actor != t.target) ||
            (t.read_dependency.is_valid() && (!entity(t.read_dependency) ||
                t.read_dependency == t.source || t.read_dependency == t.target)) ||
            !t.principal || !t.authority || !t.provenance || !t.action_kind || !t.magnitude ||
            !key(t.debit) || !key(t.credit)) return false;
    }
    std::uint64_t previous = 0;
    for (const auto& cause : request.causes) {
        if (cause.id <= previous || cause.id >= request.key.id ||
            (cause.kind != CauseKind::association && cause.kind != CauseKind::requires_success)) return false;
        previous = cause.id;
    }
    return true;
}

bool validate_agenda(const TimelineSnapshot& s, std::uint64_t last, std::uint64_t revision, bool typed) {
    if (!s.agenda || !config_valid(*s.agenda) || !s.records.empty() ||
        s.pending.size() > s.agenda->max_pending) return false;
    const auto max_records = s.agenda->entry_bytes / (min_request + receipt_bytes);
    if (s.pending.size() > max_records || s.terminal.size() > max_records - s.pending.size()) return false;
    const auto count = s.pending.size() + s.terminal.size();
    std::vector<const AgendaRecord*> by_id(count);
    std::vector<const AgendaRecord*> by_execution(0);
    by_execution.reserve(s.terminal.size());
    std::optional<AgendaKey> next;
    std::uint64_t charged = 0;
    const auto index = [&](const auto& records, bool pending) {
        std::uint64_t previous = 0;
        for (const auto& record : records) {
            const auto& request = record.request;
            const auto& key = request.key;
            if (key.id <= previous || key.id > count || by_id[key.id - 1] ||
                !request_valid(request, last, typed)) return false;
            previous = key.id;
            by_id[key.id - 1] = &record;
            const auto charge = request_size(request) + receipt_bytes;
            if (charge > s.agenda->entry_bytes - charged) return false;
            charged += charge;
            if (pending) {
                if (record.receipt != AgendaReceipt{} || key.due < s.now ||
                    (s.frontier && key <= *s.frontier)) return false;
                if (!next || key < *next) next = key;
            } else {
                if (record.receipt.state == TimedState::pending || key.due > s.now) return false;
                by_execution.push_back(&record);
            }
        }
        return true;
    };
    if (!index(s.pending, true) || !index(s.terminal, false)) return false;
    for (const auto* record : by_id) {
        const auto& request = record->request;
        const bool pending = record->receipt.state == TimedState::pending;
        bool blocked = false;
        for (const auto& cause : request.causes) {
            const auto& parent = *by_id[cause.id - 1];
            if (parent.request.key >= request.key || (!pending && parent.receipt.state == TimedState::pending))
                return false;
            blocked |= cause.kind == CauseKind::requires_success && !success(parent.receipt.state);
        }
        if (!pending && !receipt_valid(*record, revision, typed, blocked)) return false;
    }
    std::ranges::sort(by_execution, {}, [](const auto* record) { return record->request.key; });
    for (std::size_t i = 1; i < by_execution.size(); ++i)
        if (by_execution[i - 1]->receipt.revision_after > by_execution[i]->receipt.revision_before) return false;
    if (by_execution.empty() ? s.frontier.has_value() :
        s.frontier != by_execution.back()->request.key) return false;
    return !s.continuation || (next && *next == s.continuation->next &&
        next->due <= s.continuation->horizon);
}
} // namespace detail

void Timeline::swap_queue_entries(std::size_t first, std::size_t second) noexcept {
    std::swap(queue_[first], queue_[second]);
    heap_positions_[queue_[first].id - 1] = static_cast<std::uint32_t>(first);
    heap_positions_[queue_[second].id - 1] = static_cast<std::uint32_t>(second);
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
    for (auto index = queue_.size() - 1; index > 0;) {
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

void Timeline::remove_next() noexcept {
    swap_queue_entries(0, queue_.size() - 1);
    heap_positions_[queue_.back().id - 1] = no_position;
    queue_.pop_back();
    sift_down(0);
}

const AgendaRecord* Timeline::find(std::uint64_t id) const noexcept {
    if (!id || id > last_id_) return nullptr;
    if (heap_positions_[id - 1] != no_position) return &pending_.find(id)->second;
    if (const auto i = terminal_.find(id); i != terminal_.end()) return &i->second;
    return nullptr;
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
    swap(state_.frontier, other.state_.frontier);
    swap(state_.continuation, other.state_.continuation);
    state_.records.swap(other.state_.records);
    queue_.swap(other.queue_);
    heap_positions_.swap(other.heap_positions_);
    pending_.swap(other.pending_);
    terminal_.swap(other.terminal_);
    swap(last_id_, other.last_id_);
    swap(charged_bytes_, other.charged_bytes_);
}

void Timeline::rebuild(const TimelineSnapshot& snapshot) {
    state_.now = snapshot.now;
    state_.agenda = snapshot.agenda;
    state_.frontier = snapshot.frontier;
    state_.continuation = snapshot.continuation;
    if (!extended()) {
        state_.records = snapshot.records;
        for (const auto& record : state_.records)
            if (record.state == TimedState::pending)
                queue_.push_back({record.action.due, AgendaClass::legacy, record.action.id});
    } else {
        queue_.reserve(snapshot.pending.size());
        for (const auto& record : snapshot.pending) {
            pending_.emplace_hint(pending_.end(), record.request.key.id, record);
            queue_.push_back(record.request.key);
            charged_bytes_ += detail::request_size(record.request) + detail::receipt_bytes;
        }
        for (const auto& record : snapshot.terminal) {
            terminal_.emplace_hint(terminal_.end(), record.request.key.id, record);
            charged_bytes_ += detail::request_size(record.request) + detail::receipt_bytes;
        }
        last_id_ = pending_.size() + terminal_.size();
    }
    heap_positions_.resize(extended() ? last_id_ : state_.records.size(), no_position);
    for (std::size_t i = 0; i < queue_.size(); ++i)
        heap_positions_[queue_[i].id - 1] = static_cast<std::uint32_t>(i);
    for (auto i = queue_.size() / 2; i > 0; --i) sift_down(i - 1);
}

bool Timeline::bound_to(const WorldState& world) const noexcept {
    const auto& config = *state_.agenda;
    if (world.typed_profile_active()) {
        const auto& budget = world.typed_state_->profile.save_budget;
        return budget.limits == config.limits && budget.reserved_streams == config.reserved_streams &&
            budget.reserved_agenda_bytes == detail::agenda_overhead - detail::campaign_archive_overhead + config.entry_bytes;
    }
    return world.agenda_limits_ == detail::agenda_world_limits(config);
}

TimelineStatus Timeline::schedule(const WorldState& world, const AgendaRequest& request) {
    if (!extended() || advancing_ || !bound_to(world)) return TimelineStatus::invalid_request;
    const auto id = request.key.id;
    if (const auto* previous = find(id))
        return equal(previous->request, request) ? TimelineStatus::no_change : TimelineStatus::key_conflict;
    if (!detail::request_valid(request, world.entity_count(), world.typed_profile_active()))
        return TimelineStatus::invalid_request;
    if (const auto* transfer = std::get_if<AgendaTransfer>(&request.payload)) {
        if (typed::TypedState::campaign(world) != transfer->campaign)
            return TimelineStatus::invalid_request;
    }
    if (last_id_ == UINT64_MAX || id != last_id_ + 1 || request.key.due < now() ||
        (state_.frontier && request.key <= *state_.frontier)) return TimelineStatus::invalid_request;
    for (const auto& cause : request.causes) {
        const auto* previous = find(cause.id);
        if (!previous || previous->request.key >= request.key) return TimelineStatus::invalid_request;
    }
    const auto charge = detail::request_size(request) + detail::receipt_bytes;
    if (queue_.size() >= state_.agenda->max_pending || charge > state_.agenda->entry_bytes - charged_bytes_)
        return TimelineStatus::limit_exceeded;
    try {
        // Construct a detached node. Vector failure leaves live indexes untouched.
        decltype(pending_) staging{std::less<std::uint64_t>{}};
        staging.try_emplace(id, request, AgendaReceipt{});
        prepare_queue_entry(request.key);
        pending_.insert(staging.extract(staging.begin()));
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

TimelineResult Timeline::advance_extended(WorldState& world, RandomStreams& random,
                                           std::uint64_t horizon, std::size_t limit) noexcept {
    if (advancing_ || !bound_to(world) || random.stream_limit_ != state_.agenda->reserved_streams)
        return {TimelineStatus::invalid_request, 0, now(), false, {}};
    if (horizon < now()) return {TimelineStatus::backwards_time, 0, now(), state_.continuation.has_value(),
                                 state_.continuation};
    advancing_ = true;
    const struct ResetOnExit {
        bool& flag;
        ~ResetOnExit() { flag = false; }
    } reset{advancing_};
    std::size_t processed = 0;
    const auto pause = [&](TimelineStatus status) {
        const AgendaContinuation continuation{horizon, queue_.front()};
        if (processed || status == TimelineStatus::action_limit) state_.continuation = continuation;
        return TimelineResult{status, processed, now(), true, continuation};
    };
    while (!queue_.empty() && queue_.front().due <= horizon) {
        if (processed == limit) return pause(TimelineStatus::action_limit);
        const auto key = queue_.front();
        const auto position = pending_.find(key.id);
        const auto& request = position->second.request;
        if (world.typed_profile_active() != std::holds_alternative<AgendaTransfer>(request.payload))
            return pause(TimelineStatus::profile_requires_transaction);
        AgendaReceipt receipt{TimedState::causal_rejected, world.revision(), world.revision(),
                              ActionRejection::none, typed::StateStatus::ok, {}};
        const bool blocked = std::ranges::any_of(request.causes, [&](const auto& cause) {
            return cause.kind == CauseKind::requires_success && !success(terminal_.find(cause.id)->second.receipt.state);
        });
        if (!blocked) {
            if (const auto* typed = std::get_if<AgendaTransfer>(&request.payload)) {
                const auto result = transfer(world, request, *typed);
                if (result.status == typed::StateStatus::allocation_failure)
                    return pause(TimelineStatus::allocation_failure);
                if (result.status == typed::StateStatus::limit_exceeded)
                    return pause(TimelineStatus::capacity_failure);
                receipt.state = result.status == typed::StateStatus::ok ? TimedState::accepted : TimedState::rejected;
                receipt.revision_after = result.revision_after;
                receipt.typed_status = result.status;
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
        }
        // Transfer an already allocated node. Key comparison and publication cannot allocate.
        position->second.receipt = receipt;
        terminal_.insert(pending_.extract(position));
        remove_next();
        state_.frontier = key;
        state_.now = key.due;
        ++processed;
    }
    state_.continuation.reset();
    state_.now = horizon;
    return {TimelineStatus::completed, processed, now(), false, {}};
}
} // namespace corerpg
