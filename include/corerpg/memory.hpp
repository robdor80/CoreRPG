#pragma once
#include <corerpg/entity_id.hpp>
#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace corerpg {
class WorldState;
struct AgendaRequest;
namespace psych {
struct Input;
class Campaign;

namespace memory {
using Tick = std::uint64_t;
using Grade = std::uint8_t;
enum class Access : Grade { personal = 1, shared, professional, historical, restricted };
enum class Use : Grade { owner = 1, disclosure, professional, history, inspection };
enum class Channel : Grade { participation = 1, observation, testimony, rumor, reasoning, certified };
enum class Role : Grade { support = 1, oppose, tentative, inconclusive, retract, reinforce, consolidate };
enum class Meaning : Grade { number = 1, symbol, absent, unknown };
enum class Stance : Grade { unresolved = 1, possible, believes, doubts, rejects, accredited };

// Pack-local semantic keys. Neither the subject nor a symbol is a WorldState handle.
struct Claim {
    std::uint64_t subject{};
    std::uint16_t predicate{}, scope{};
    Meaning meaning{Meaning::number};
    std::int32_t value{};
    Tick begin{}, end{};
    bool operator==(const Claim &) const = default;
};
struct Observation {
    Claim claim;
    EntityId source, participant; // Private immediate source and explicitly recognised co-participant.
    std::uint64_t reference{};    // Report parent, or owner's support/experience being revised.
    std::optional<Tick> occurred;
    Tick observed{}, valid_until{};
    std::uint16_t kind{};
    std::int16_t interpretation{};
    Channel channel{};
    Role role{};
    Grade relevance{}, precision{}, confidence{}, decay{};
    bool operator==(const Observation &) const = default;
};
struct Rules {
    std::uint32_t version{};
    std::vector<Grade> manifest;
    Grade corroboration{};
    Access (*partition)(const AgendaRequest &, EntityId) noexcept {};
    // Empty means that this receipt has no memory effect. The I1 permission
    // check covers this entire proposal, including its recognised references.
    bool (*observe)(const Input &, std::optional<Observation> &) noexcept {};
    bool (*grant)(const WorldState &, EntityId, EntityId, Use, Access) noexcept {};
};
struct Belief {
    Stance stance{Stance::unresolved};
    Grade confidence{};
    bool operator==(const Belief &) const = default;
};
enum class ClaimValidity { future, current, expired };
struct PropositionStatus {
    Belief belief;
    ClaimValidity validity{};
    bool operator==(const PropositionStatus &) const = default;
};
struct Recollection {
    Claim claim;
    EntityId participant;
    std::optional<Tick> occurred;
    Tick observed{}, learned{}, valid_until{};
    std::uint16_t kind{};
    std::int16_t interpretation{};
    Channel channel{};
    Role role{};
    Grade relevance{}, precision{}, accessibility{}, confidence{};
    bool withdrawn{}, consolidated{}, stale{};
    Belief then, current;
    bool operator==(const Recollection &) const = default;
};
struct Search {
    Access access{Access::personal};
    Use use{Use::owner};
    std::optional<Claim> claim;
    EntityId participant;
    std::uint16_t kind{};
    Tick since{}, through{UINT64_MAX};
    Grade min_relevance{}, min_confidence{};
    bool current_only{};
    bool operator==(const Search &) const = default;
};
class Continuation {
    friend class psych::Campaign;
    std::shared_ptr<const int> session;
    EntityId principal, owner;
    Search search;
    std::size_t offset{};
    std::array<Grade, 32> digest{};

  public:
    bool operator==(const Continuation &) const = default;
};
struct Results {
    std::vector<Recollection> items;
    std::optional<Continuation> next;
    bool operator==(const Results &) const = default;
};
} // namespace memory
} // namespace psych
} // namespace corerpg
