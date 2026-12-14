#pragma once

#include <corerpg/typed_schema.hpp>
#include <corerpg/knowledge.hpp>
#include <corerpg/persistence.hpp>
#include <corerpg/procedural.hpp>

#include <array>
#include <vector>

namespace corerpg {
class WorldState;
class Timeline;
}

namespace corerpg::typed {

namespace detail { struct State; struct SnapshotAnchor; struct PropertyEdits; }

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
    ok = 0, profile_required = 1, profile_conflict = 2, ineligible_world = 3, invalid_campaign = 4,
    missing_validator = 5, limit_exceeded = 6, invalid_entity = 7, unregistered_entity = 8,
    unknown_type = 9, invalid_lifecycle = 10, noncanonical = 11, invalid_property = 12,
    missing_property = 13, read_only = 14, arithmetic_overflow = 15, conservation_violation = 16,
    invalid_transaction = 17, stale_revision = 18, revision_exhausted = 19, domain_rejected = 20,
    domain_exception = 21, allocation_failure = 22, invalid_scope = 23, invalid_structure = 24,
    invalid_observation = 25, origin_conflict = 26, incompatible_catalog = 27,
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

struct OriginIdentity {
    const ProceduralKey& key;
    const RecipeRef& recipe;
    EntityId entity;
};

class ValidationView final {
public:
    // Only the supplied scope can be queried. The view is valid during the call.
    [[nodiscard]] std::optional<EntityProfile> entity(EntityId id) const noexcept;
    [[nodiscard]] PropertyRead property(EntityId id, PropertyId key) const noexcept;
    [[nodiscard]] bool contains(EntityId id) const noexcept;
    [[nodiscard]] bool contained_in(EntityId entity, EntityId container) const noexcept;
    [[nodiscard]] bool has_relation(EntityRelation relation) const noexcept;
    [[nodiscard]] const KnownFact* observation(EntityId observer, FactKey key) const noexcept;
    [[nodiscard]] const DefinitionId* definition(EntityId id) const noexcept;
    [[nodiscard]] std::optional<OriginIdentity> origin(EntityId id) const noexcept;
    [[nodiscard]] std::optional<PopulationRecord> population_of(EntityId group) const noexcept;
    [[nodiscard]] std::optional<EntityId> population_origin(EntityId member) const noexcept;

private:
    friend struct detail::State;
    friend class TypedState;
    ValidationView(const detail::State* state, std::span<const EntityId> scope,
                   const WorldState* world = nullptr, detail::SnapshotAnchor* anchor = nullptr,
                   const detail::PropertyEdits* edits = nullptr) noexcept
        : state_{state}, scope_{scope}, world_{world}, anchor_{anchor}, edits_{edits} {}

    [[nodiscard]] bool permits(EntityId id) const noexcept;

    const detail::State* state_;
    std::span<const EntityId> scope_;
    const WorldState* world_;
    detail::SnapshotAnchor* anchor_;
    const detail::PropertyEdits* edits_;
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

// Version 1 accepts a constant ID or a scalar reference/unsigned property of
// the anchor. Rules are ordered by type. The engine owns and interns the rules
// when binding a profile. Zero and absent properties contribute no dependency.
struct DependencyRule final {
    TypeId type;
    std::variant<EntityId, PropertyId> source;
    std::optional<Lifecycle> lifecycle{};
    bool operator==(const DependencyRule&) const = default;
};

struct DependencyProjection final {
    std::uint32_t contract_version{1};
    std::vector<DependencyRule> rules;
    bool use_reverse_index{};
};

enum class OriginKind : std::uint8_t { authored = 1, procedural = 2 };
// Logical references borrow keys for the duration of the request. An EntityId
// in this variant can only designate an enrolled legacy entity.
using AdmissionTarget = std::variant<const ProceduralKey*, EntityId>;
struct AdmissionReference { AdmissionTarget target; TypeId type; };
using AdmissionScalar = std::variant<ScalarValue, AdmissionReference>;
using AdmissionValue = std::variant<AdmissionScalar, std::span<const AdmissionScalar>>;
struct AdmissionProperty { PropertyId id; AdmissionValue value; };
struct AdmissionRelation { RelationKind kind; AdmissionTarget target; };
struct AdmissionCandidate {
    const ProceduralKey& key;
    const RecipeRef& recipe;
    OriginKind kind;
    const DefinitionId& definition;
    TypeId type;
    Lifecycle lifecycle;
    std::span<const AdmissionProperty> properties;
    std::optional<AdmissionTarget> container;
    std::span<const AdmissionRelation> relations;
    // Presence is part of the immutable origin, including an explicit zero total.
    std::optional<std::uint64_t> declared_population_total{};
    std::optional<AdmissionTarget> population_origin{};
};

struct AdmissionRequest {
    std::uint32_t contract_version{1};
    CampaignId campaign{};
    std::uint64_t request_id{};
    std::uint64_t principal{};
    EntityId actor; // Empty exclusively for the bootstrap entry point.
    std::uint64_t authority{};
    std::uint64_t provenance{};
    std::uint64_t expected_revision{};
    std::uint64_t action_kind{};
    // Candidate IDs participate implicitly. Existing structural targets must
    // participate, while other existing references may be read dependencies.
    std::span<const EntityId> participants;
    std::span<const EntityId> read_dependencies;
    std::span<const AdmissionCandidate> candidates;
};

enum class AdmissionPhase : std::uint8_t { activate, bootstrap, admit, restore };
struct AdmissionValidation {
    AdmissionPhase phase;
    const AdmissionRequest* request;
    EntityId anchor;
    std::span<const EntityId> scope;
    ValidationView before;
    ValidationView after;
};
// Trusted, pure policy functions. Views are valid only during the call.
// Callbacks must not reenter, perform I/O or draw randomness.
using AdmissionValidator = bool (*)(const AdmissionValidation&);
using CrossPackAuthorization = bool (*)(const PackId&, const DefinitionId&);

struct AdmissionProfile {
    std::shared_ptr<const CapabilityManifest> capabilities;
    std::shared_ptr<const RecipeManifest> recipes;
    std::uint64_t validator_id{};
    std::uint32_t validator_version{};
    AdmissionValidator validator{};
    CrossPackAuthorization cross_pack{};
};

struct AdmissionCatalog {
    const ContentCatalog& catalog;
    ProceduralFingerprint fingerprint;
};

struct AdmissionLimits final {
    static constexpr std::size_t max_candidates = StateLimits::max_effects / 2;
    static constexpr std::size_t max_origin_bytes = 16 * 1024;
    static constexpr std::size_t max_batch_bytes = 512 * 1024;
    static constexpr std::size_t max_section_bytes = 32 * 1024 * 1024;
};

// Runtime storage policy supplied by the campaign owner, not part of SAVE
// identity. The owner uses the same limits for saving and reserves enough space
// for RNG streams; independently created streams are outside TypedState's API.
struct SaveBudget final {
    PersistenceLimits limits{};
    std::uint64_t reserved_streams{};
    std::uint64_t reserved_agenda_bytes{}; // Extra over the historical CRPGTIME envelope.
    ArchiveStorage storage{ArchiveStorage::historical};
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
    std::optional<AdmissionProfile> admission{};
    // Alternative to bootstrap_dependencies for composite profiles.
    std::optional<DependencyProjection> dependency_projection{};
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

struct AdmissionMapping { std::size_t input_index{}; EntityId entity; };
struct AdmissionResult : TransactionResult {
    std::array<AdmissionMapping, AdmissionLimits::max_candidates> mappings{};
    std::size_t mapping_count{};
    [[nodiscard]] std::span<const AdmissionMapping> admitted() const noexcept {
        return std::span{mappings}.first(mapping_count);
    }
};

struct OriginRead {
    OriginIdentity identity;
    std::span<const std::uint8_t> payload;
};

class TypedState final {
public:
    // Configuration and enrollment are privileged. Entity and property inputs are
    // strictly sorted. Activation is a single publication, including its revision.
    [[nodiscard]] static StateStatus activate(
        WorldState&, const Timeline&, const Profile&, std::span<const EntityEnrollment>) noexcept;
    [[nodiscard]] static TransactionResult apply(WorldState&, const Transaction&) noexcept;
    [[nodiscard]] static CompositeResult apply(WorldState&, const CompositeTransaction&) noexcept;
    [[nodiscard]] static StateStatus activate_procedural(
        WorldState&, const Timeline&, const Profile&, std::span<const EntityEnrollment>,
        const AdmissionCatalog&) noexcept;
    [[nodiscard]] static AdmissionResult activate_and_admit(
        WorldState&, const Timeline&, const Profile&, const AdmissionRequest&, const AdmissionCatalog&) noexcept;
    [[nodiscard]] static AdmissionResult admit(
        WorldState&, const AdmissionRequest&, const AdmissionCatalog&) noexcept;
    // Privileged views borrow the published registry until the next publication.
    [[nodiscard]] static std::optional<OriginRead> origin(const WorldState&, EntityId) noexcept;
    [[nodiscard]] static std::optional<OriginRead> origin(const WorldState&, const ProceduralKey&) noexcept;

    [[nodiscard]] static std::optional<CampaignId> campaign(const WorldState&) noexcept;
    [[nodiscard]] static std::optional<EntityProfile> entity(const WorldState&, EntityId) noexcept;
    // Descriptors and views borrow immutable storage until the next publication.
    [[nodiscard]] static PropertyRead property(const WorldState&, EntityId, PropertyId) noexcept;

private:
    friend class corerpg::Persistence;
    static StateStatus activate_checked(WorldState&, const Timeline&, const Profile&,
        std::span<const EntityEnrollment>, const AdmissionCatalog*) noexcept;
    static AdmissionResult admit_checked(WorldState&, const Profile*, const AdmissionRequest&,
        const AdmissionCatalog&) noexcept;
    // Recompute only on activation, restore or structural mutations. Includes
    // reserved/observed streams and the empty CRPGTIME envelope.
    [[nodiscard]] static bool prepare_save_budget(
        const WorldState&, detail::State&, std::uint64_t observed_streams) noexcept;
};

} // namespace corerpg::typed
