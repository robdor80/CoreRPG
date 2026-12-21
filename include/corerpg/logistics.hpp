#pragma once

#include <corerpg/entity_id.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace corerpg {
class WorldState;
namespace detail::i6 { struct PayloadAccess; }

namespace logistics {
inline constexpr std::size_t max_lines = 12;
inline constexpr std::size_t max_route = 8;
inline constexpr std::size_t max_candidates = 32;
inline constexpr std::size_t max_chain = 32;
inline constexpr std::size_t max_depth = 8;

enum class Operation : std::uint8_t {
    offer = 1, need, accept, decline, revoke, expire, settle,
    reserve, load, arrive, interrupt, resume, reroute, receive,
    reject_cargo, loss, handoff, transfer_custody, deficit, dependency, consume, replenish
};

[[nodiscard]] constexpr bool control(Operation operation) noexcept {
    return operation == Operation::revoke || operation == Operation::interrupt ||
           operation == Operation::reject_cargo;
}

enum class Access : std::uint8_t { inspect, debit, receive, route, dispatch, loss };

struct Line {
    EntityId source, destination, cargo;
    std::uint64_t quantity{};
    bool consideration{}; // Controlled by the counterparty instead of the offeror.
    EntityId asset{}; // Optional individual, one unit with an existing containment link.
    bool operator==(const Line&) const = default;
};

struct Leg {
    EntityId from, to;
    std::uint64_t duration{};
    bool operator==(const Leg&) const = default;
};

struct Act {
    Operation operation{};
    EntityId scope, peer, account;
    std::uint64_t root{}, previous{}, prerequisite{}, expires{}, quantity{}, terms{};
    std::uint32_t priority{};
    std::vector<Line> lines;
    std::vector<Leg> route;
    bool operator==(const Act&) const = default;
};

class Payload {
public:
    explicit Payload(Act act) : data{std::make_shared<const Act>(std::move(act))} {}
    [[nodiscard]] const Act& act() const noexcept { return *data; }
    bool operator==(const Payload& other) const { return data == other.data || act() == other.act(); }
private:
    friend struct corerpg::detail::i6::PayloadAccess;
    explicit Payload(std::shared_ptr<const Act> act) : data{std::move(act)} {}
    std::shared_ptr<const Act> data;
};

struct Rules {
    std::vector<std::uint8_t> manifest;
    // The policy can enforce scope, effective delegation, route operating
    // conditions, and product rules for capacity and authorized loss.
    bool (*permit)(const WorldState&, EntityId principal, EntityId object, Access,
                   std::uint64_t terms, std::uint64_t tick) noexcept {};
    bool (*transit_account)(const WorldState&, EntityId account) noexcept {};
    bool (*traverse)(const WorldState&, EntityId executor, const Leg&, std::uint64_t terms,
                     std::uint64_t tick) noexcept {};
    bool (*individual)(const WorldState&, EntityId asset) noexcept {};
    bool (*deterioration)(const WorldState&, const Line& input, std::uint64_t output,
                          std::uint64_t terms) noexcept {};
};

enum class State : std::uint8_t { open, accepted, closed, reserved, moving, paused, arrived };

struct Progress {
    State state{State::open};
    EntityId executor, custodian, location;
    std::uint64_t latest{}, eta{}, outstanding{};
    std::size_t leg{};
    std::vector<std::uint64_t> cargo;
};

struct Offers {
    std::vector<std::uint64_t> candidates;
    std::uint64_t after{}; // Nonzero when an unexamined page remains.
};
} // namespace logistics
} // namespace corerpg
