#pragma once
#include <corerpg/action.hpp>
#include <corerpg/world_state.hpp>
#include <corerpg/random_streams.hpp>
#include <corerpg/persistence.hpp>
#include <corerpg/typed_state.hpp>
#include <corerpg/temporal.hpp>
#include <corerpg/commitment.hpp>
#include <corerpg/organization.hpp>
#include <corerpg/logistics.hpp>
#include <set>
#include <map>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace corerpg {
/// Generic integer campaign ticks. Epoch and tick duration belong to content.
/// Privileged API: the host authorizes requests before enqueueing; no render/FPS input.
struct TimedAction final {
    std::uint64_t id{}; // Contiguous, caller-owned idempotency key, starting at 1.
    std::uint64_t due{};
    std::uint64_t parent{}; // Optional earlier action; only successful parents permit execution.
    EntityId actor;
    ActionOperation operation;
};
enum class TimedState : std::uint8_t { pending, accepted, no_change, rejected, causal_rejected, cancelled, expired };
struct TimedRecord final {
    TimedAction action;
    TimedState state{TimedState::pending};
    std::uint64_t revision_before{}, revision_after{}, roll{};
    ActionRejection rejection{ActionRejection::none};
    bool has_roll{};
};
enum class AgendaClass : std::uint8_t { control = 0, legacy = 1, autonomous = 2, temporal_crossing = 3, temporal_change = 4, decision = 5 };
enum class CauseKind : std::uint8_t { requires_success = 1, association = 2 };

struct AgendaKey {
    std::uint64_t due{};
    AgendaClass priority{AgendaClass::legacy};
    std::uint64_t id{};
    auto operator<=>(const AgendaKey&) const = default;
};

struct AgendaCause {
    std::uint64_t id{};
    CauseKind kind{CauseKind::requires_success};
    bool operator==(const AgendaCause&) const = default;
};

/// Closed version-1 typed payload: transfer between two distinct participants.
/// The actor is one of them. A nonzero dependency is a distinct, read-only entity.
struct AgendaTransfer {
    typed::CampaignId campaign{};
    std::uint64_t principal{}, authority{}, provenance{}, action_kind{};
    std::optional<std::uint64_t> expected_revision;
    EntityId source, target, read_dependency;
    std::string debit{"", 0}, credit{"", 0};
    std::uint64_t magnitude{};
    bool operator==(const AgendaTransfer&) const = default;
};

enum class AgendaControlKind : std::uint8_t { cancel = 1, revoke, interrupt_before, interrupt_after };

struct AgendaControl {
    AgendaControlKind kind{};
    std::uint64_t target{}, checkpoint{};
    std::uint64_t principal{}, authority{}, provenance{};
    bool operator==(const AgendaControl&) const = default;
};

struct AgendaAttempt {
    std::uint64_t predecessor{}; // Zero on the first attempt.
    std::uint32_t generation{};   // One on the first attempt.
    std::uint64_t root{};         // Agenda ID of the first attempt.
    bool operator==(const AgendaAttempt&) const = default;
};

struct AgendaLifecycle {
    std::optional<std::uint64_t> expires_at; // Exclusive.
    std::optional<AgendaAttempt> attempt;
    // Explicit, sorted, unique audience. Authority is still checked at projection.
    std::vector<EntityId> recipients = std::vector<EntityId>(0);
    bool operator==(const AgendaLifecycle&) const = default;
};

namespace detail {
// MSVC checked iterators allocate a proxy even in vector's noexcept move
// constructor. Use the throwing copy path at both by-value boundaries.
inline decltype(auto) batch_source(production::Batch& batch) noexcept {
#if defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL != 0
    return std::as_const(batch);
#else
    return std::move(batch);
#endif
}
} // namespace detail

class AgendaCommitmentStep final {
public:
    AgendaCommitment operation;

    AgendaCommitmentStep() = default;
    explicit AgendaCommitmentStep(const AgendaCommitment& operation) : operation{operation} {}
    AgendaCommitmentStep(const AgendaCommitmentStep& other) : operation{other.operation} {
        if (other.effect_) effect_ = std::make_unique<const Effect>(*other.effect_);
    }
    AgendaCommitmentStep(AgendaCommitmentStep&&) noexcept = default;
    AgendaCommitmentStep& operator=(AgendaCommitmentStep&&) noexcept = default;
    AgendaCommitmentStep& operator=(const AgendaCommitmentStep& other) {
        if (this != &other) *this = AgendaCommitmentStep{other};
        return *this;
    }
    void set_effect(const AgendaTransfer& effect) { effect_ = std::make_unique<const Effect>(effect); }
    void set_batch(production::Batch batch) { effect_ = std::make_unique<const Effect>(detail::batch_source(batch)); }
    [[nodiscard]] const AgendaTransfer* effect() const noexcept {
        return effect_ ? std::get_if<AgendaTransfer>(effect_.get()) : nullptr;
    }
    [[nodiscard]] const production::Batch* batch() const noexcept {
        return effect_ ? std::get_if<production::Batch>(effect_.get()) : nullptr;
    }
    bool operator==(const AgendaCommitmentStep& other) const noexcept {
        return operation == other.operation && (effect_ && other.effect_
            ? *effect_ == *other.effect_ : effect_.get() == other.effect_.get());
    }
private:
    using Effect = std::variant<AgendaTransfer, production::Batch>;
    std::unique_ptr<const Effect> effect_;
};

enum class DecisionTrigger : std::uint8_t { enrollment = 1, need, opportunity, commitment, permission, boundary };
struct AgendaDecisionWake {
    DecisionTrigger trigger{};
    std::uint32_t requested_action{}; // Explicit player request, zero for autonomous ranking.
    bool operator==(const AgendaDecisionWake &) const = default;
};

struct AgendaRequest {
    AgendaKey key;
    EntityId actor;
    std::variant<ActionOperation, AgendaTransfer, AgendaControl, AgendaTemporalChange, AgendaTemporalCrossing, AgendaCommitmentStep, AgendaDecisionWake, organization::Payload, logistics::Payload> payload;
    std::vector<AgendaCause> causes = std::vector<AgendaCause>(0);

    std::optional<AgendaLifecycle> lifecycle;

    AgendaRequest() = default;
    AgendaRequest(const AgendaRequest&) = default;
    AgendaRequest& operator=(const AgendaRequest&) = default;
    // Checked-iterator containers can allocate when moving despite noexcept
    // declarations. Allocate any proxy and copy the payload before swapping.
    AgendaRequest(AgendaRequest&& other)
        : key{other.key}, actor{other.actor}, payload{other.payload}, lifecycle{other.lifecycle} {
        causes.swap(other.causes);
    }
};

struct AgendaReceipt {
    TimedState state{TimedState::pending};
    std::uint64_t revision_before{}, revision_after{};
    ActionRejection rejection{ActionRejection::none};
    typed::StateStatus typed_status{typed::StateStatus::ok};
    std::optional<std::uint64_t> roll;
    std::uint64_t intervention{};
    bool operator==(const AgendaReceipt&) const = default;
};

struct AgendaRecord {
    AgendaRequest request;
    AgendaReceipt receipt;
    /// FNV-1a-64 of the canonical request bytes. Historical fingerprints retain their v4 encoding.
    [[nodiscard]] std::uint64_t fingerprint() const noexcept;
};

namespace detail {
using AgendaRecordMap = std::map<std::uint64_t, AgendaRecord, std::less<std::uint64_t>>;
}

struct AgendaConfig {
    // Includes each record's eventual receipt. Actual bytes only are written.
    static constexpr std::uint64_t max_entry_bytes = 16 * 1024 * 1024;
    static constexpr std::uint32_t max_pending_entries = 65'536;
    std::uint64_t entry_bytes{max_entry_bytes};
    std::uint64_t reserved_streams{4096};
    std::uint32_t max_pending{max_pending_entries};
    PersistenceLimits limits{};
    ArchiveStorage storage{ArchiveStorage::historical};
    bool operator==(const AgendaConfig&) const = default;
};

struct AgendaContinuation {
    std::uint64_t horizon{};
    AgendaKey next;
    bool operator==(const AgendaContinuation&) const = default;
};

struct AgendaPropagationCursor {
    std::uint64_t event{}; // Zero-based ordinal after the inherited prefix.
    std::uint64_t recipient{};
    auto operator<=>(const AgendaPropagationCursor&) const = default;
};

struct AgendaEvolution {
    std::uint64_t inherited_terminals{};
    AgendaPropagationCursor propagation;
    bool operator==(const AgendaEvolution&) const = default;
};

struct TimelineSnapshot final {
    std::uint64_t now{};
    std::vector<TimedRecord> records = std::vector<TimedRecord>(0);
    std::optional<AgendaConfig> agenda;
    std::optional<AgendaKey> frontier;
    std::optional<AgendaContinuation> continuation;
    std::vector<AgendaRecord> pending = std::vector<AgendaRecord>(0);
    std::vector<AgendaRecord> terminal = std::vector<AgendaRecord>(0);
    std::optional<AgendaEvolution> evolution;
    std::uint32_t temporal_version{};
    bool commitments{};
    std::uint8_t organizations{};
    bool production{};
    bool logistics{};
    bool independent_vital{};
    std::vector<TemporalAnchor> anchors = std::vector<TemporalAnchor>(0);
    // Private bonded-development decoding context; never encoded in historical frames.
    std::uint64_t development_charge{};
    std::vector<std::uint8_t> development_frozen = std::vector<std::uint8_t>(0);
    TimelineSnapshot() = default;
    TimelineSnapshot(const TimelineSnapshot&) = default;
    TimelineSnapshot& operator=(const TimelineSnapshot&) = default;
    TimelineSnapshot& operator=(TimelineSnapshot&&) = default;
    // MSVC checked-iterator vector moves may allocate in a noexcept constructor.
    // Use the throwing count constructor above, then a non-allocating swap.
    TimelineSnapshot(TimelineSnapshot&& other)
        : now{other.now}, agenda{other.agenda}, frontier{other.frontier},
          continuation{other.continuation}, evolution{other.evolution}, temporal_version{other.temporal_version},
          commitments{other.commitments}, organizations{other.organizations}, production{other.production},
          logistics{other.logistics}, independent_vital{other.independent_vital}, development_charge{other.development_charge} {
        records.swap(other.records);
        pending.swap(other.pending);
        terminal.swap(other.terminal);
        anchors.swap(other.anchors);
        development_frozen.swap(other.development_frozen);
    }
};
enum class TimelineStatus : std::uint8_t {
    completed, no_change, invalid_request, key_conflict, limit_exceeded,
    backwards_time, action_limit, allocation_failure, capacity_failure, profile_requires_transaction,
    effect_limit, event_limit, authorization_required
};
struct TimelineResult final {
    TimelineStatus status{TimelineStatus::completed};
    std::size_t processed{};
    std::uint64_t reached_tick{};
    bool more{};
    std::optional<AgendaContinuation> continuation;
    std::size_t effects{}, events{}, decisions{};
};

struct AgendaWorkBudget {
    std::size_t actions{64}, effects{64}, events{64}, decisions{64};
};

// Trusted, deterministic policy over current state. Called only on a stable prefix.
// A control also supplies the target record, as read-only context for scope validation.
using AgendaAuthorization = bool (*)(const WorldState&, const AgendaRequest&, const AgendaRecord* target) noexcept;
using TemporalEnrollmentAuthorization = bool (*)(const WorldState&, const TemporalEnrollment&) noexcept;

struct AgendaEvent {
    static constexpr unsigned version = 1;
    const AgendaRecord& record;
    [[nodiscard]] std::uint64_t id() const noexcept { return record.request.key.id; }
    [[nodiscard]] std::uint64_t tick() const noexcept { return record.request.key.due; }
    // The agenda ID also identifies a committed transaction, including an RNG roll.
    [[nodiscard]] std::optional<std::uint64_t> transaction() const noexcept;
};

class Timeline;

struct AgendaDelivery {
    AgendaPropagationCursor cursor;
    std::uint64_t event{};
    EntityId recipient;
private:
    friend class Timeline;
    AgendaDelivery(AgendaPropagationCursor cursor, std::uint64_t event, EntityId recipient,
                   const Timeline* owner, const std::shared_ptr<const int>& epoch)
        : cursor{cursor}, event{event}, recipient{recipient}, owner_{owner}, epoch_{epoch} {}
    const Timeline* owner_{};
    std::shared_ptr<const int> epoch_;
};

struct AgendaPropagation {
    std::optional<AgendaDelivery> delivery;
    std::size_t examined{};
    bool more{};
};

// Opaque receipt from a single authenticated session. It encodes no universe ID.
class AgendaObservationReceipt final {
public:
    bool operator==(const AgendaObservationReceipt&) const noexcept = default;
private:
    friend class Timeline;
    AgendaObservationReceipt(std::shared_ptr<const int> session, std::uint64_t ordinal)
        : session_{std::move(session)}, ordinal_{ordinal} {}
    std::shared_ptr<const int> session_;
    std::uint64_t ordinal_{};
};

class AgendaSession final {
public:
    AgendaSession(const AgendaSession&) = delete;
    AgendaSession& operator=(const AgendaSession&) = delete;
    AgendaSession(AgendaSession&&) noexcept = default;
    AgendaSession& operator=(AgendaSession&&) noexcept = default;
private:
    friend class Timeline;
    AgendaSession(const Timeline* owner, EntityId observer, std::shared_ptr<const int> epoch,
                  std::shared_ptr<const int> identity)
        : owner_{owner}, observer_{observer}, epoch_{std::move(epoch)}, identity_{std::move(identity)} {}
    const Timeline* owner_{};
    EntityId observer_;
    std::shared_ptr<const int> epoch_, identity_;
    std::optional<AgendaPropagationCursor> delivered_;
    std::uint64_t ordinal_{};
    bool awaiting_ack_{};
};

// Trusted projection policy. Only presence of an authorized notification is exported.
using AgendaObservationPolicy = bool (*)(const WorldState&, EntityId, AgendaEvent) noexcept;

class CampaignPersistence;
class Timeline final {
public:
    static constexpr std::size_t max_records = 4096;
    [[nodiscard]] std::uint64_t now() const noexcept { return state_.now; }
    [[nodiscard]] std::span<const TimedRecord> records() const noexcept { return state_.records; }
    [[nodiscard]] TimelineSnapshot snapshot() const;
    [[nodiscard]] bool extended() const noexcept { return state_.agenda.has_value(); }
    [[nodiscard]] std::optional<AgendaContinuation> continuation() const noexcept { return state_.continuation; }
    [[nodiscard]] const AgendaRecord* find(std::uint64_t id) const noexcept;
    /// A pending slot already prevented by a committed control reports cancelled.
    [[nodiscard]] std::optional<TimedState> effective_state(std::uint64_t id) const noexcept;
    /// Includes IDs emitted by confirmed temporal crossings.
    [[nodiscard]] std::uint64_t last_agenda_id() const noexcept { return last_id_; }
    /// Trusted objective queries over the confirmed agenda prefix.
    [[nodiscard]] const CommitmentProgress* commitment(std::uint64_t id) const noexcept;
    [[nodiscard]] const ReservationProgress* reservation(std::uint64_t id) const noexcept;
    [[nodiscard]] const ReservationCapacity* reservation_capacity(EntityId) const noexcept;
    [[nodiscard]] std::optional<ReservationCapacity> stock(const WorldState&, EntityId) const noexcept;
    [[nodiscard]] std::size_t pending_count() const noexcept { return queue_.size(); }
    [[nodiscard]] std::size_t terminal_count() const noexcept {
        return extended() ? terminal_.size() : state_.records.size() - queue_.size();
    }
    [[nodiscard]] TimelineStatus schedule(const WorldState&, const AgendaRequest&);
    /// Privileged enrollment at a completely confirmed campaign tick.
    [[nodiscard]] TimelineStatus enroll_temporal(const WorldState&, const TemporalEnrollment&, TemporalEnrollmentAuthorization);
    /// Objective read for a trusted caller. A partial tick can be unavailable.
    [[nodiscard]] std::optional<std::int64_t> temporal_value(TemporalIdentity, std::uint64_t tick) const noexcept;
    /// First crossing predicted by the current segment. The agenda separately orders future inputs.
    [[nodiscard]] std::optional<std::uint64_t> temporal_frontier(TemporalIdentity) const noexcept;
    [[nodiscard]] std::size_t temporal_subscription_count() const noexcept { return subscriptions_.size(); }
    /// Exact duplicate returns no_change even after completion. Collision fails safely.
    /// No borrowed preconditions/revision guards are retained. ActionEngine rechecks
    /// structural validity at execution. Domain authorization is a host responsibility.
    [[nodiscard]] TimelineStatus schedule(const WorldState&, const TimedAction&);
    /// Orders by (due, id), atomic per action, terminal rejection is never retried.
    /// Resume a bounded/failing call with the SAME horizon. Saves are valid at returns.
    [[nodiscard]] TimelineResult advance(WorldState&, RandomStreams&, std::uint64_t horizon,
                                         std::size_t max_actions = 64) noexcept;
    [[nodiscard]] TimelineResult advance(WorldState&, RandomStreams&, std::uint64_t horizon,
                                         AgendaWorkBudget, AgendaAuthorization = nullptr) noexcept;

    /// Privileged delivery. Acknowledge only after the recipient has durably handled the
    /// identity (event, recipient). Until then the same delivery is returned again.
    /// Borrowed objective view, valid until the campaign Timeline is replaced.
    [[nodiscard]] std::optional<AgendaEvent> event(std::uint64_t id) const noexcept;
    [[nodiscard]] AgendaPropagation poll_propagation(std::size_t max_work) noexcept;
    [[nodiscard]] TimelineStatus ack_propagation(const AgendaDelivery&) noexcept;
    [[nodiscard]] std::optional<AgendaSession> open_observation_session(EntityId authenticated_observer);
    [[nodiscard]] std::optional<AgendaObservationReceipt> observe(const WorldState&, AgendaSession&,
        const AgendaDelivery&, AgendaObservationPolicy) noexcept;
    [[nodiscard]] bool ack_observation(AgendaSession&, const AgendaObservationReceipt&) const noexcept;
    void close_observation_session(AgendaSession&) const noexcept;

    [[nodiscard]] static bool validate(const TimelineSnapshot&, std::uint64_t last_entity,
                                        std::uint64_t revision) noexcept;
private:
    friend class CampaignPersistence;
    friend class psych::Campaign;
    friend struct psych::detail::Root;
    friend class HistoryPersistence;
    [[nodiscard]] bool bound_to(const WorldState&) const noexcept;
    [[nodiscard]] TimelineStatus schedule_internal(const WorldState&, const AgendaRequest&, bool initiative);
    void prepare_queue_entry(AgendaKey);
    void promote_last() noexcept;
    void remove_next() noexcept;
    void sift_down(std::size_t) noexcept;
    void sift_up(std::size_t) noexcept;
    void remove_queue_entry(std::size_t) noexcept;
    void discard_appended(std::uint64_t first, std::optional<AgendaContinuation>) noexcept;
    [[nodiscard]] std::uint32_t& queue_position(AgendaKey) noexcept;
    void update_wake(std::uint32_t, std::optional<AgendaKey>) noexcept;
    void rebuild_temporal(const TimelineSnapshot&);
    [[nodiscard]] std::size_t required_event_ordinals(std::uint64_t reserved_crossings) const noexcept;
    [[nodiscard]] TimelineStatus execute_crossing(WorldState&, AgendaKey);
    [[nodiscard]] TimelineStatus apply_temporal_change(const AgendaRequest&, const AgendaTemporalChange&);
    void swap_queue_entries(std::size_t, std::size_t) noexcept;
    void rebuild(const TimelineSnapshot&, bool records_decoded = false);
    void swap(Timeline&) noexcept;
    [[nodiscard]] TimelineResult advance_extended(WorldState&, RandomStreams&, std::uint64_t,
                                                  AgendaWorkBudget, AgendaAuthorization, psych::Campaign* = nullptr) noexcept;
    [[nodiscard]] bool live_session(const AgendaSession&) const noexcept;
    [[nodiscard]] bool live_delivery(const AgendaDelivery&) const noexcept;
    TimelineSnapshot state_;
    // Derived binary heap and dense ID-to-position index shared by both modes.
    static constexpr std::uint32_t no_position = UINT32_MAX;
    std::vector<AgendaKey> queue_ = std::vector<AgendaKey>(0);
    std::vector<std::uint32_t> heap_positions_ = std::vector<std::uint32_t>(0);
    detail::AgendaRecordMap pending_{std::less<std::uint64_t>{}};
    detail::AgendaRecordMap terminal_{std::less<std::uint64_t>{}};
    // Derived from terminal controls and admitted attempts.
    std::map<std::uint64_t, std::uint64_t> cancellations_{std::less<std::uint64_t>{}};
    using Grant = std::pair<std::uint64_t, std::uint64_t>;
    std::map<Grant, std::uint64_t> revocations_{std::less<Grant>{}};
    std::map<std::uint64_t, std::uint64_t> retries_{std::less<std::uint64_t>{}};
    std::vector<std::uint64_t> event_ids_ = std::vector<std::uint64_t>(0);
    std::shared_ptr<const int> delivery_epoch_;
    std::optional<AgendaKey> inherited_frontier_;
    std::uint64_t last_id_{};
    std::uint64_t charged_bytes_{};
    std::vector<std::uint32_t> wake_positions_ = std::vector<std::uint32_t>(0);
    std::map<TemporalIdentity, std::uint32_t> temporal_slots_{std::less<TemporalIdentity>{}};
    using Subscription = std::pair<std::uint64_t, std::uint32_t>;
    std::set<Subscription> subscriptions_{std::less<Subscription>{}};
    std::uint64_t reserved_crossings_{};
    detail::CommitmentLedger commitments_;
    std::map<std::uint64_t, std::uint64_t> expirations_{std::less<std::uint64_t>{}};
    bool advancing_{}; // Transient executing boundary, excluded from snapshots.
};
} // namespace corerpg
