#pragma once

#include <corerpg/commitment.hpp>
#include <corerpg/entity_structure.hpp>

namespace corerpg { class WorldState; }
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace corerpg::organization {

enum class Operation : std::uint8_t {
    affiliate = 1, delegate, revoke, order, request, authorize, appoint, release,
    review, absence, return_to_duty, assess, certify, revoke_certificate,
    seek_promotion, decide_promotion, declare_relationship, consent,
    register_relationship, end_registration, resolve_conflict, resume_work, require_declaration
};

// All IDs of acts refer to the one campaign agenda. A window is half-open.
// Each operation has a closed set of operands. Unused operands must be zero.
struct Act {
    Operation operation{};
    EntityId scope, subject, target;
    std::uint64_t basis{}, grant{}, value{};
    CommitmentWindow window;
    bool operator==(const Act &) const = default;
};

// Only organization events pay for an Act in memory.
class Payload {
    std::shared_ptr<const Act> act_;
public:
    explicit Payload(Act act) : act_{std::make_shared<const Act>(act)} {}
    Payload(const Payload &) noexcept = default;
    Payload &operator=(const Payload &) noexcept = default;
    [[nodiscard]] const Act &act() const noexcept { return *act_; }
    bool operator==(const Payload &other) const noexcept { return act() == other.act(); }
};

enum class Permission : std::uint64_t {
    staffing = 1, command = 2, credentials = 4, career = 8, registry = 16
};
enum class Absence : std::uint64_t {
    rest = 1, leave, holiday, illness, injury, incapacity, personal, family, unexpected
};

struct Unit {
    EntityId id, parent, steward;
};
struct Post {
    EntityId id, unit;
    std::uint64_t qualification{}, powers{};
    std::uint32_t category{}, action{};
    // Each post is a seat. A product can configure multiple seats per unit,
    // with identical or distinct requirements and simultaneous shifts.
    std::vector<EntityId> candidates;
    std::vector<EntityId> team_posts;
    std::string capacity;
    std::uint16_t minimum_capacity{};
    std::uint8_t credit_stages{0xff};
    bool automatic_work{};
    bool automatic_promotion{};
};

struct Rules {
    std::uint32_t version{};
    std::vector<std::uint8_t> manifest;
    std::vector<Unit> units;
    std::vector<Post> posts;
    RelationKind affiliation, relationship;
    std::uint64_t categories{};
    std::uint64_t relationship_types{};
    bool mutual_declaration{true};
    bool avoid_supervision{};
    // Only the product defines what counts as a valid qualified assessment,
    // promotion opportunity or recognition. These checks are writer-only.
    bool (*policy)(const WorldState &, EntityId actor, const Act &, std::uint64_t tick) noexcept {};
};

struct Coverage {
    EntityId titular, on_duty;
    std::uint64_t appointment{}, substitution{};
    bool required{};
    bool operator==(const Coverage &) const = default;
};
struct Career {
    std::uint64_t since{}, experience{}, evaluation{};
    std::uint32_t category{};
    bool operator==(const Career &) const = default;
};
struct Registration {
    EntityId first, second;
    std::uint64_t type{}, recorded{}, ended{};
    bool operator==(const Registration &) const = default;
};

} // namespace corerpg::organization
