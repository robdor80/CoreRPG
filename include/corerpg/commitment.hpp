#pragma once

#include <corerpg/entity_id.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace corerpg {

struct CommitmentWindow {
    std::uint64_t begin{}, end{};
    bool operator==(const CommitmentWindow&) const = default;
};

enum class CommitmentState : std::uint8_t {
    proposed, accepted, scheduled, active, interrupted, completed, cancelled, failed, expired
};

enum class CommitmentOperation : std::uint8_t {
    propose = 1, accept, schedule, start, interrupt, recover, handoff, checkpoint,
    complete, cancel, fail, expire, register_resource, reserve, release, revoke_reservation, compensate, reserve_stock
};

/// Privileged payload. The stable commitment and reservation IDs are the
/// agenda IDs of propose and reserve. An ordinal identifies a stage within
/// the commitment. Cursor and generation fence writes to a continuation.
struct AgendaCommitment {
    CommitmentOperation operation{};
    std::uint64_t commitment{}, reservation{}, required_reservation{};
    EntityId participant{}, resource{};
    CommitmentWindow window{};
    std::uint64_t quantity{};
    std::uint32_t cursor{}, generation{};
    std::uint64_t principal{}, authority{}, provenance{};
    bool operator==(const AgendaCommitment&) const = default;
};

namespace production {
/// Schema key for the nonnegative, scaled quantity of one inventory account.
inline constexpr auto stock_property = "economy_stock";
inline constexpr auto owner_property = "economy_owner";
inline constexpr auto custodian_property = "economy_custodian";
inline constexpr std::size_t max_movements = 24;

enum class Outcome : std::uint8_t { ordinary, favorable, unfavorable, inconclusive };
enum class Operation : std::uint8_t { transform, move, source, sink };

/// A nonzero measurement account activates a deterministic trial. Both
/// thresholds are in the raw units of that account.
struct Trial {
    EntityId measurement;
    std::uint64_t unfavorable_below{}, favorable_from{};
    bool operator==(const Trial&) const = default;
};

/// Reservation is zero on a credit and names a held stock reservation on a debit.
/// A conditional credit takes effect only for the indicated trial outcome.
struct Movement {
    EntityId stock;
    std::uint64_t quantity{}, reservation{};
    Outcome when{};
    bool operator==(const Movement&) const = default;
};

struct Batch {
    std::uint64_t recipe{};
    std::uint32_t version{};
    std::vector<Movement> movements;
    Trial trial{};
    Operation operation{};
    bool operator==(const Batch&) const = default;
};
} // namespace production

struct CommitmentProgress {
    static constexpr std::size_t max_live_reservations = 64;
    EntityId participant;
    CommitmentWindow window;
    CommitmentState state{CommitmentState::proposed};
    std::uint32_t stages{}, cursor{}, generation{};
    std::uint64_t checkpoint{}, active_since{}, uncredited{}, confirmed_ticks{};
    std::uint64_t continuation{}, generation_cause{}, active_reservation{};
    std::array<std::uint64_t, max_live_reservations> reservations{};
    std::size_t held{};
};

enum class ReservationState : std::uint8_t { held, consumed, released, expired, revoked, compensated };

struct ReservationProgress {
    std::uint64_t commitment{};
    EntityId resource;
    std::uint64_t quantity{};
    ReservationState state{ReservationState::held};
    bool material{};
    std::uint64_t consumption{};
};

struct ReservationCapacity {
    std::uint64_t remaining{}, reserved{};
    [[nodiscard]] std::uint64_t available() const noexcept { return remaining - reserved; }
};

namespace detail {
/// Derived from Timeline receipts. Only Timeline publishes operations.
struct CommitmentLedger {
    std::map<std::uint64_t, CommitmentProgress> commitments{std::less<std::uint64_t>{}};
    std::map<std::uint64_t, ReservationProgress> reservations{std::less<std::uint64_t>{}};
    std::map<EntityId, ReservationCapacity> resources{std::less<EntityId>{}};
    // Held material only. The stock itself is a typed property of WorldState.
    std::map<EntityId, std::uint64_t> held_stock{std::less<EntityId>{}};
    std::map<EntityId, std::uint64_t> held_receiving{std::less<EntityId>{}};
    std::map<EntityId, std::size_t> active_participants{std::less<EntityId>{}};
    bool apply(const AgendaCommitment&, std::uint64_t id, std::uint64_t tick, EntityId actor,
               bool publish_effect = true, std::span<const production::Movement> = {},
               std::uint64_t stock = UINT64_MAX);
    void swap(CommitmentLedger&) noexcept;
};
}

} // namespace corerpg
