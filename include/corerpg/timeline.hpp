#pragma once
#include <corerpg/action.hpp>
#include <corerpg/world_state.hpp>
#include <corerpg/random_streams.hpp>
#include <corerpg/persistence.hpp>
#include <corerpg/typed_state.hpp>
#include <map>
#include <span>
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
enum class TimedState : std::uint8_t { pending, accepted, no_change, rejected, causal_rejected };
struct TimedRecord final {
    TimedAction action;
    TimedState state{TimedState::pending};
    std::uint64_t revision_before{}, revision_after{}, roll{};
    ActionRejection rejection{ActionRejection::none};
    bool has_roll{};
};
enum class AgendaClass : std::uint8_t { legacy = 1, autonomous = 2 };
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

struct AgendaRequest {
    AgendaKey key;
    EntityId actor;
    std::variant<ActionOperation, AgendaTransfer> payload;
    std::vector<AgendaCause> causes = std::vector<AgendaCause>(0);

    AgendaRequest() = default;
    AgendaRequest(const AgendaRequest&) = default;
    AgendaRequest& operator=(const AgendaRequest&) = default;
    // Checked-iterator containers can allocate when moving despite noexcept
    // declarations. Allocate any proxy and copy the payload before swapping.
    AgendaRequest(AgendaRequest&& other)
        : key{other.key}, actor{other.actor}, payload{other.payload} {
        causes.swap(other.causes);
    }
};

struct AgendaReceipt {
    TimedState state{TimedState::pending};
    std::uint64_t revision_before{}, revision_after{};
    ActionRejection rejection{ActionRejection::none};
    typed::StateStatus typed_status{typed::StateStatus::ok};
    std::optional<std::uint64_t> roll;
    bool operator==(const AgendaReceipt&) const = default;
};

struct AgendaRecord {
    AgendaRequest request;
    AgendaReceipt receipt;
    /// FNV-1a-64 of the canonical v4 request bytes. Exact equality still governs retries.
    [[nodiscard]] std::uint64_t fingerprint() const noexcept;
};

struct AgendaConfig {
    // Includes each record's eventual receipt. Actual bytes only are written.
    static constexpr std::uint64_t max_entry_bytes = 16 * 1024 * 1024;
    static constexpr std::uint32_t max_pending_entries = 65'536;
    std::uint64_t entry_bytes{max_entry_bytes};
    std::uint64_t reserved_streams{4096};
    std::uint32_t max_pending{max_pending_entries};
    PersistenceLimits limits{};
    bool operator==(const AgendaConfig&) const = default;
};

struct AgendaContinuation {
    std::uint64_t horizon{};
    AgendaKey next;
    bool operator==(const AgendaContinuation&) const = default;
};

struct TimelineSnapshot final {
    std::uint64_t now{};
    std::vector<TimedRecord> records = std::vector<TimedRecord>(0);
    std::optional<AgendaConfig> agenda;
    std::optional<AgendaKey> frontier;
    std::optional<AgendaContinuation> continuation;
    std::vector<AgendaRecord> pending = std::vector<AgendaRecord>(0);
    std::vector<AgendaRecord> terminal = std::vector<AgendaRecord>(0);
    TimelineSnapshot() = default;
    TimelineSnapshot(const TimelineSnapshot&) = default;
    TimelineSnapshot& operator=(const TimelineSnapshot&) = default;
    TimelineSnapshot& operator=(TimelineSnapshot&&) = default;
    // MSVC checked-iterator vector moves may allocate in a noexcept constructor.
    // Use the throwing count constructor above, then a non-allocating swap.
    TimelineSnapshot(TimelineSnapshot&& other)
        : now{other.now}, agenda{other.agenda}, frontier{other.frontier}, continuation{other.continuation} {
        records.swap(other.records);
        pending.swap(other.pending);
        terminal.swap(other.terminal);
    }
};
enum class TimelineStatus : std::uint8_t {
    completed, no_change, invalid_request, key_conflict, limit_exceeded,
    backwards_time, action_limit, allocation_failure, capacity_failure, profile_requires_transaction
};
struct TimelineResult final {
    TimelineStatus status{TimelineStatus::completed};
    std::size_t processed{};
    std::uint64_t reached_tick{};
    bool more{};
    std::optional<AgendaContinuation> continuation;
};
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
    [[nodiscard]] std::size_t pending_count() const noexcept { return queue_.size(); }
    [[nodiscard]] std::size_t terminal_count() const noexcept {
        return extended() ? terminal_.size() : state_.records.size() - queue_.size();
    }
    [[nodiscard]] TimelineStatus schedule(const WorldState&, const AgendaRequest&);
    /// Exact duplicate returns no_change even after completion. Collision fails safely.
    /// No borrowed preconditions/revision guards are retained. ActionEngine rechecks
    /// structural validity at execution. Domain authorization is a host responsibility.
    [[nodiscard]] TimelineStatus schedule(const WorldState&, const TimedAction&);
    /// Orders by (due, id), atomic per action, terminal rejection is never retried.
    /// Resume a bounded/failing call with the SAME horizon. Saves are valid at returns.
    [[nodiscard]] TimelineResult advance(WorldState&, RandomStreams&, std::uint64_t horizon,
                                         std::size_t max_actions = 64) noexcept;
    [[nodiscard]] static bool validate(const TimelineSnapshot&, std::uint64_t last_entity,
                                        std::uint64_t revision) noexcept;
private:
    friend class CampaignPersistence;
    friend class HistoryPersistence;
    [[nodiscard]] bool bound_to(const WorldState&) const noexcept;
    void prepare_queue_entry(AgendaKey);
    void promote_last() noexcept;
    void remove_next() noexcept;
    void sift_down(std::size_t) noexcept;
    void swap_queue_entries(std::size_t, std::size_t) noexcept;
    void rebuild(const TimelineSnapshot&);
    void swap(Timeline&) noexcept;
    [[nodiscard]] TimelineResult advance_extended(WorldState&, RandomStreams&, std::uint64_t, std::size_t) noexcept;
    TimelineSnapshot state_;
    // Derived binary heap and dense ID-to-position index shared by both modes.
    static constexpr std::uint32_t no_position = UINT32_MAX;
    std::vector<AgendaKey> queue_ = std::vector<AgendaKey>(0);
    std::vector<std::uint32_t> heap_positions_ = std::vector<std::uint32_t>(0);
    std::map<std::uint64_t, AgendaRecord> pending_{std::less<std::uint64_t>{}};
    std::map<std::uint64_t, AgendaRecord> terminal_{std::less<std::uint64_t>{}};
    std::uint64_t last_id_{};
    std::uint64_t charged_bytes_{};
    bool advancing_{};
};
} // namespace corerpg
