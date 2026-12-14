#pragma once

#include <corerpg/entity_id.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>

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
    complete, cancel, fail, expire, register_resource, reserve, release, revoke_reservation, compensate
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
    std::map<EntityId, std::size_t> active_participants{std::less<EntityId>{}};
    bool apply(const AgendaCommitment&, std::uint64_t id, std::uint64_t tick, EntityId actor,
               bool publish_effect = true);
    void swap(CommitmentLedger&) noexcept;
};
}

} // namespace corerpg
