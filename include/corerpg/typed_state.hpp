#pragma once

#include <corerpg/typed_schema.hpp>

#include <array>

namespace corerpg {
class WorldState;
class Timeline;
}

namespace corerpg::typed {

namespace detail { struct State; }

using CampaignId = std::array<std::uint8_t, 16>;

enum class Lifecycle : std::uint8_t { active = 1, inactive = 2, deceased = 3 };

struct InitialProperty {
    PropertyId id;
    ValueView value;
};

struct EntityEnrollment {
    EntityId entity;
    TypeId type;
    Lifecycle lifecycle{};
    std::span<const InitialProperty> properties;
};

struct SetProperty { PropertyId id; ValueView value; };
struct UnsetProperty { PropertyId id; };
// Magnitude is measured in the raw units of the current value.
struct AdjustProperty { PropertyId id; std::uint64_t magnitude{}; bool subtract{}; };
struct TransitionLifecycle { Lifecycle target{}; };
using EffectOperation = std::variant<SetProperty, UnsetProperty, AdjustProperty, TransitionLifecycle>;
struct Effect { EntityId entity; EffectOperation operation; };

// Privileged input: HOST resolves principal, capacity, actor and provenance.
struct Transaction {
    std::uint32_t contract_version{1};
    CampaignId campaign{};
    std::uint64_t request_id{};
    std::uint64_t principal{};
    EntityId actor;
    std::uint64_t authority{};
    std::uint64_t provenance{};
    std::uint64_t expected_revision{};
    std::span<const Effect> effects;
};

struct StateLimits final {
    static constexpr std::size_t max_entities = 65'536;
    static constexpr std::size_t max_properties = 262'144;
    static constexpr std::size_t max_collection_items = 262'144;
    static constexpr std::size_t max_effects = 64;
};

enum class StateStatus : std::uint8_t {
    ok, profile_required, profile_conflict, ineligible_world, invalid_campaign,
    missing_validator, limit_exceeded, invalid_entity, unregistered_entity, unknown_type,
    invalid_lifecycle, noncanonical, invalid_property, missing_property, read_only,
    arithmetic_overflow, conservation_violation, invalid_transaction, stale_revision,
    revision_exhausted, domain_rejected, domain_exception, allocation_failure,
};

enum class ReadStatus : std::uint8_t {
    profile_required, entity_not_found, unregistered_entity, unknown_property, absent, present,
};

struct PropertyRead {
    ReadStatus status;
    std::optional<ValueView> value;
};

struct EntityProfile {
    TypeId type;
    Lifecycle lifecycle;
};

enum class ValidationPhase : std::uint8_t { activate, apply, restore };

class ValidationView final {
public:
    // Only the supplied scope can be queried. The view is valid during the call.
    [[nodiscard]] std::optional<EntityProfile> entity(EntityId id) const noexcept;
    [[nodiscard]] PropertyRead property(EntityId id, PropertyId key) const noexcept;

private:
    friend struct detail::State;
    ValidationView(const detail::State* state, std::span<const EntityId> scope) noexcept
        : state_{state}, scope_{scope} {}

    const detail::State* state_;
    std::span<const EntityId> scope_;
};

struct DomainValidation {
    ValidationPhase phase;
    const Transaction* transaction; // Present only during apply.
    std::span<const EntityId> scope;
    ValidationView before;
    ValidationView after;
};

using DomainValidator = bool (*)(const DomainValidation&);

struct Profile final {
    CampaignId campaign;
    SchemaRegistry schema;
    std::uint64_t validator_id{};
    std::uint32_t validator_version{};
    DomainValidator validator{};
};

struct TransactionResult {
    StateStatus status;
    std::uint64_t revision_before;
    std::uint64_t revision_after;
};

class TypedState final {
public:
    // Configuration and enrollment are privileged. Entity and property inputs are
    // strictly sorted. Activation is a single publication, including its revision.
    [[nodiscard]] static StateStatus activate(
        WorldState&, const Timeline&, const Profile&, std::span<const EntityEnrollment>) noexcept;
    [[nodiscard]] static TransactionResult apply(WorldState&, const Transaction&) noexcept;

    [[nodiscard]] static std::optional<CampaignId> campaign(const WorldState&) noexcept;
    [[nodiscard]] static std::optional<EntityProfile> entity(const WorldState&, EntityId) noexcept;
    // Descriptors and views borrow immutable storage until the next publication.
    [[nodiscard]] static PropertyRead property(const WorldState&, EntityId, PropertyId) noexcept;
};

} // namespace corerpg::typed
