#pragma once

#include <corerpg/entity_id.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

namespace corerpg::psych::initiative {

inline constexpr std::size_t max_rules = 32;
inline constexpr std::size_t max_declarations = 64;
inline constexpr std::size_t max_methods = 4;
inline constexpr std::size_t max_depth = 8;
inline constexpr std::size_t max_nodes = 32;
inline constexpr std::size_t max_edges = 64;
inline constexpr std::size_t page_expansions = 8;
inline constexpr std::size_t max_expansions = 64;
inline constexpr std::size_t max_participants = 8;
inline constexpr std::size_t max_evidence = 4;
inline constexpr std::size_t max_open_actor = 2;
inline constexpr std::size_t max_open_scope = 16;
inline constexpr std::size_t max_attempts = 3;
inline constexpr std::size_t max_reactivations = 2;

enum class Domain : std::uint8_t { compound, activity, organization, production, logistics };
enum class Trigger : std::uint8_t { crossing = 1, activity, organization, logistics, memory, opportunity, experiment };

struct ParticipantOption {
    EntityId person;
    std::uint16_t role{};
};

struct Rule {
    std::uint32_t id{}, version{}, action{};
    std::uint64_t goal{};
    EntityId scope, object;
    Trigger trigger{};
    std::uint64_t kind{};
    std::uint32_t root{}, window{}, cooldown{};
    std::int16_t priority{};
    bool review_required{};
    std::uint8_t alternative_count{};
    std::array<ParticipantOption, max_participants - 2> alternatives{};
};

struct Replenishment {
    std::uint64_t target_level{}, terms{};
    bool require_delivery{}; // Available from task version 2.
};

struct ProductionOrder {
    EntityId site;
    std::uint32_t recipe{};
};

struct Task {
    std::uint32_t id{}, version{};
    Domain domain{};
    std::uint32_t operation{}, operation_version{};
    bool initiative_only{};
    std::variant<std::monostate, Replenishment, ProductionOrder, ParticipantOption> parameters{};
};

struct Child {
    std::uint32_t task{}, predecessors{};
};

struct Method {
    std::uint32_t id{}, version{}, task{};
    std::uint8_t order{};
    std::vector<Child> children;
    std::uint32_t eligible_action{}; // Optional I1 eligibility predicate, encoded from method version 2.
};

struct Catalog {
    std::uint32_t version{};
    std::vector<std::uint8_t> manifest;
    std::vector<Rule> rules;
    std::vector<Task> tasks;
    std::vector<Method> methods;
    // Optional Core principal controlled by the caller. Bound to the save descriptor.
    EntityId player{};
};

enum class ProjectState : std::uint8_t {
    planning, waiting_for_response, activity, review, achieved, expired, abandoned, rejected
};

struct ProjectView {
    std::uint64_t id{}, goal{}, end{};
    EntityId owner, scope, object;
    ProjectState state{};
    std::uint8_t stages{}, completed{};
};

struct Contribution {
    std::uint64_t project{}, checkpoint{};
    std::uint32_t generation{};
    std::uint16_t role{};
    std::uint8_t node{};
};

struct SocialProposal {
    std::uint64_t id{}, project{}, begin{}, end{};
    std::uint32_t terms{};
    EntityId initiator, recipient;
    bool awaiting_player{};
    bool operator==(const SocialProposal&) const = default;
};

struct SocialProposals {
    std::vector<SocialProposal> items;
    std::uint64_t total{}, next{};
};

enum class SocialResponse : std::uint8_t { accept = 1, decline };

} // namespace corerpg::psych::initiative
