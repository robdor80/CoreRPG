#pragma once

#include <corerpg/typed_schema.hpp>
#include <corerpg/knowledge.hpp>
#include <corerpg/persistence.hpp>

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
    // A move can name the subject, previous container, and new container.
    static constexpr std::size_t max_participants = 3 * max_effects + 1;
    static constexpr std::size_t max_read_dependencies = max_effects;
};

enum class StateStatus : std::uint8_t {
    ok, profile_required, profile_conflict, ineligible_world, invalid_campaign,
    missing_validator, limit_exceeded, invalid_entity, unregistered_entity, unknown_type,
    invalid_lifecycle, noncanonical, invalid_property, missing_property, read_only,
    arithmetic_overflow, conservation_violation, invalid_transaction, stale_revision,
    revision_exhausted, domain_rejected, domain_exception, allocation_failure,
    invalid_scope, invalid_structure, invalid_observation,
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

enum class ValidationPhase : std::uint8_t { activate, apply, restore, candidate };

class ValidationView final {
public:
    // Only the supplied scope can be queried. The view is valid during the call.
    [[nodiscard]] std::optional<EntityProfile> entity(EntityId id) const noexcept;
    [[nodiscard]] PropertyRead property(EntityId id, PropertyId key) const noexcept;
    [[nodiscard]] bool contains(EntityId id) const noexcept;
    [[nodiscard]] bool contained_in(EntityId entity, EntityId container) const noexcept;
    [[nodiscard]] bool has_relation(EntityRelation relation) const noexcept;
    [[nodiscard]] const KnownFact* observation(EntityId observer, FactKey key) const noexcept;

private:
    friend struct detail::State;
    friend class TypedState;
    ValidationView(const detail::State* state, std::span<const EntityId> scope,
                   const WorldState* world = nullptr) noexcept
        : state_{state}, scope_{scope}, world_{world} {}

    [[nodiscard]] bool permits(EntityId id) const noexcept;

    const detail::State* state_;
    std::span<const EntityId> scope_;
    const WorldState* world_;
};

struct DomainValidation {
    ValidationPhase phase;
    const Transaction* transaction; // Present only during apply.
    std::span<const EntityId> scope;
    ValidationView before;
    ValidationView after;
};

using DomainValidator = bool (*)(const DomainValidation&);

struct LocalEntity {
    std::uint32_t key{};
    auto operator<=>(const LocalEntity&) const noexcept = default;
};
using EntityTarget = std::variant<EntityId, LocalEntity>;
struct LocalReference { LocalEntity entity; TypeId type; };
using CompositeScalar = std::variant<ScalarValue, LocalReference>;
using CompositeValue = std::variant<CompositeScalar, std::span<const CompositeScalar>>;

struct CompositeProperty { PropertyId id; CompositeValue value; };
struct CreateEntity {
    LocalEntity entity;
    TypeId type;
    Lifecycle lifecycle{};
    std::span<const CompositeProperty> properties;
};
using CompositeEdit = std::variant<CompositeProperty, UnsetProperty, AdjustProperty, TransitionLifecycle>;
struct EditEntity { EntityTarget entity; CompositeEdit operation; };
struct SetContainment { EntityTarget entity; std::optional<EntityTarget> container; };
enum class StructuralChange : std::uint8_t { add = 1, remove = 2 };
struct ChangeRelation {
    EntityTarget source;
    RelationKind kind;
    EntityTarget target;
    StructuralChange change{};
};
struct TransferProperty {
    EntityTarget source;
    PropertyId debit;
    EntityTarget target;
    PropertyId credit;
    std::uint64_t magnitude{};
};
struct ChangeObservation {
    EntityTarget observer;
    EntityTarget subject;
    FactKind kind{};
    RelationKind relation_kind;
    std::optional<EntityTarget> target;
    StructuralChange change{};
};

using CompositeEffect = std::variant<CreateEntity, EditEntity, SetContainment, ChangeRelation,
                                     TransferProperty, ChangeObservation>;

// Privileged input. Participants and dependencies are disjoint and unique.
// The actor and every creation must participate. Dependencies cannot be edited.
struct CompositeTransaction {
    std::uint32_t contract_version{1};
    CampaignId campaign{};
    std::uint64_t request_id{};
    std::uint64_t principal{};
    EntityId actor;
    std::uint64_t authority{};
    std::uint64_t provenance{};
    std::uint64_t expected_revision{};
    std::uint64_t action_kind{};
    std::span<const EntityTarget> participants;
    std::span<const EntityId> read_dependencies;
    std::span<const CompositeEffect> effects;
};

struct CreatedEntity { LocalEntity local; EntityId entity; };

struct CompositeValidation {
    ValidationPhase phase;
    const CompositeTransaction* transaction;
    EntityId anchor; // Enrollment being validated outside the apply phase.
    std::span<const EntityId> participants;
    std::span<const EntityId> read_dependencies;
    std::span<const CreatedEntity> created;
    ValidationView before;
    ValidationView after;
};

using CompositeValidator = bool (*)(const CompositeValidation&);
// Select snapshot-invariant dependencies of one enrollment from trusted rules
// and its anchor-only view. Return the number of IDs written.
using BootstrapDependencies = std::size_t (*)(EntityId, const ValidationView&, std::span<EntityId>);

// Runtime storage policy supplied by the campaign owner, not part of SAVE v4
// identity. The owner uses the same limits for saving and reserves enough space
// for RNG streams; independently created streams are outside TypedState's API.
struct SaveBudget final {
    PersistenceLimits limits{};
    std::uint64_t reserved_streams{};
    bool operator==(const SaveBudget&) const = default;
};

struct Profile final {
    CampaignId campaign;
    SchemaRegistry schema;
    std::uint64_t validator_id{};
    std::uint32_t validator_version{};
    DomainValidator validator{};
    CompositeValidator composite_validator{};
    BootstrapDependencies bootstrap_dependencies{};
    SaveBudget save_budget{};
};

struct TransactionResult {
    StateStatus status;
    std::uint64_t revision_before;
    std::uint64_t revision_after;
};

struct CompositeResult : TransactionResult {
    std::array<CreatedEntity, StateLimits::max_effects> creations{};
    std::size_t creation_count{};
    [[nodiscard]] std::span<const CreatedEntity> created() const noexcept {
        return std::span{creations}.first(creation_count);
    }
};

class TypedState final {
public:
    // Configuration and enrollment are privileged. Entity and property inputs are
    // strictly sorted. Activation is a single publication, including its revision.
    [[nodiscard]] static StateStatus activate(
        WorldState&, const Timeline&, const Profile&, std::span<const EntityEnrollment>) noexcept;
    [[nodiscard]] static TransactionResult apply(WorldState&, const Transaction&) noexcept;
    [[nodiscard]] static CompositeResult apply(WorldState&, const CompositeTransaction&) noexcept;

    [[nodiscard]] static std::optional<CampaignId> campaign(const WorldState&) noexcept;
    [[nodiscard]] static std::optional<EntityProfile> entity(const WorldState&, EntityId) noexcept;
    // Descriptors and views borrow immutable storage until the next publication.
    [[nodiscard]] static PropertyRead property(const WorldState&, EntityId, PropertyId) noexcept;

private:
    friend class corerpg::Persistence;
    // Recompute only on activation, restore or structural mutations. Includes
    // reserved/observed streams and the empty CRPGTIME v2 envelope.
    [[nodiscard]] static bool prepare_save_budget(
        const WorldState&, detail::State&, std::uint64_t observed_streams) noexcept;
};

} // namespace corerpg::typed
