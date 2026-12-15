#pragma once

#include <corerpg/random_streams.hpp>
#include <corerpg/world_state.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace corerpg {

namespace typed { struct Profile; struct AdmissionCatalog; }

inline constexpr std::uint32_t save_format_version = 1;
inline constexpr std::uint32_t save_rng_policy = 1;
inline constexpr std::uint32_t save_format_version_v2 = 2;
inline constexpr std::uint32_t save_format_version_v3 = 3;
inline constexpr std::uint32_t save_format_version_v4 = 4;
inline constexpr std::uint32_t save_format_version_v5 = 5;
inline constexpr std::uint32_t save_format_version_v6 = 6; // Private to TIME v8.

/// Owned canonical text, resolved to a strong DefinitionId against the supplied catalog at load.
struct DefinitionBindingSnapshot final {
    EntityId entity;
    std::string definition_id;
    DefinitionBindingSnapshot() : definition_id{"", 0} {}
    DefinitionBindingSnapshot(EntityId id, std::string_view definition)
        : entity{id}, definition_id{definition.data(), definition.size()} {}
    DefinitionBindingSnapshot(const DefinitionBindingSnapshot&) = default;
    DefinitionBindingSnapshot& operator=(const DefinitionBindingSnapshot&) = default;
    DefinitionBindingSnapshot& operator=(DefinitionBindingSnapshot&&) = default;
    // Copy string construction propagates MSVC debug-proxy failures, unlike string move.
    DefinitionBindingSnapshot(DefinitionBindingSnapshot&& other)
        : entity{other.entity}, definition_id{other.definition_id} {}
    bool operator==(const DefinitionBindingSnapshot&) const = default;
};

struct ContainmentSnapshot final {
    EntityId entity;
    EntityId container;
    bool operator==(const ContainmentSnapshot&) const = default;
};

struct RandomStreamSnapshot final {
    RandomStreams::stream_id_type id{};
    DeterministicRandom::state_type state{};
    bool operator==(const RandomStreamSnapshot&) const = default;
};

/// Detached candidate data, never a second authoritative world.
/// Version 1 represents exactly the issued IDs [1, last_entity_id], without gaps.
struct CampaignSnapshot final {
    std::uint32_t format_version{save_format_version};
    std::uint32_t rng_policy{save_rng_policy};
    EntityId::value_type last_entity_id{};
    WorldState::revision_type revision{};
    RandomStreams::seed_type master_seed{};
    // Count constructors can propagate MSVC debug-proxy allocation failures;
    // default vector construction and vector moves are noexcept on that STL.
    std::vector<ContainmentSnapshot> containment = std::vector<ContainmentSnapshot>(0);
    std::vector<RandomStreamSnapshot> streams = std::vector<RandomStreamSnapshot>(0);
    std::vector<DefinitionBindingSnapshot> definitions = std::vector<DefinitionBindingSnapshot>(0);
    std::vector<EntityRelation> relations = std::vector<EntityRelation>(0);
    std::vector<PopulationRecord> populations = std::vector<PopulationRecord>(0);
    std::vector<PopulationMembership> population_memberships = std::vector<PopulationMembership>(0);
    std::vector<KnowledgeRecord> knowledge = std::vector<KnowledgeRecord>(0);

    CampaignSnapshot() = default;
    CampaignSnapshot(const CampaignSnapshot&) = default;
    CampaignSnapshot& operator=(const CampaignSnapshot&) = default;
    CampaignSnapshot& operator=(CampaignSnapshot&&) = default;
    CampaignSnapshot(CampaignSnapshot&& other)
        : format_version{other.format_version}, rng_policy{other.rng_policy},
          last_entity_id{other.last_entity_id}, revision{other.revision},
          master_seed{other.master_seed} {
        containment.swap(other.containment);
        streams.swap(other.streams);
        definitions.swap(other.definitions);
        relations.swap(other.relations);
        populations.swap(other.populations);
        population_memberships.swap(other.population_memberships);
        knowledge.swap(other.knowledge);
        typed_.swap(other.typed_);
    }
    bool operator==(const CampaignSnapshot&) const;
    [[nodiscard]] bool has_typed_profile() const noexcept { return static_cast<bool>(typed_); }

private:
    friend class Persistence;
    friend class WorldState;
    friend class Inspector;
    friend class CampaignPersistence;
    friend class psych::Campaign;
    std::shared_ptr<const typed::detail::State> typed_;
};

enum class PersistenceStatus : std::uint8_t {
    success,
    invalid_magic,
    unsupported_version,
    unsupported_rng_policy,
    invalid_size,
    checksum_mismatch,
    limit_exceeded,
    invalid_world,
    invalid_link,
    noncanonical_links,
    cycle_detected,
    noncanonical_streams,
    unexpected_fields,
    invalid_definition,
    noncanonical_definitions,
    invalid_relation,
    noncanonical_relations,
    invalid_population,
    noncanonical_populations,
    invalid_membership,
    noncanonical_memberships,
    catalog_required,
    definition_not_found,
    invalid_knowledge,
    noncanonical_knowledge,
    profile_required,
    profile_incompatible,
    invalid_typed_state,
    allocation_failure,
};

struct SerializedSnapshot final {
    PersistenceStatus status{PersistenceStatus::success};
    std::vector<std::uint8_t> bytes = std::vector<std::uint8_t>(0);

    SerializedSnapshot(PersistenceStatus result = PersistenceStatus::success) : status{result} {}
    SerializedSnapshot(PersistenceStatus result, std::vector<std::uint8_t>&& data)
        : status{result} {
        bytes.swap(data);
    }
    SerializedSnapshot(const SerializedSnapshot&) = default;
    SerializedSnapshot& operator=(const SerializedSnapshot&) = default;
    SerializedSnapshot& operator=(SerializedSnapshot&&) = default;
    SerializedSnapshot(SerializedSnapshot&& other) : status{other.status} {
        bytes.swap(other.bytes);
    }
};

struct DecodedSnapshot final {
    PersistenceStatus status{PersistenceStatus::success};
    std::optional<CampaignSnapshot> snapshot;
};

/// Core-owned persistence boundary. No filesystem, mutable storage access or RNG draws.
/// Allocation exceptions propagate, preserving all input and destination objects.
/// Callers must exclude concurrent mutations throughout capture/restore/load.
class Persistence final {
  public:
    /// Chooses the minimum lossless format: v1, v2 structural state, v3 knowledge.
    [[nodiscard]] static CampaignSnapshot capture(const WorldState& world,
                                                  const RandomStreams& random);
    /// SAVE v4/v5 decoding requires a matching opt-in campaign profile.
    [[nodiscard]] static DecodedSnapshot deserialize_typed(std::span<const std::uint8_t>,
                                                            const typed::Profile&, PersistenceLimits = {});
    [[nodiscard]] static PersistenceStatus validate(const CampaignSnapshot& snapshot,
                                                    PersistenceLimits limits = {});
    [[nodiscard]] static SerializedSnapshot serialize(const CampaignSnapshot& snapshot,
                                                      PersistenceLimits limits = {});
    [[nodiscard]] static DecodedSnapshot deserialize(std::span<const std::uint8_t> bytes,
                                                     PersistenceLimits limits = {});
    /// Replaces both destinations together; success invalidates old stream references.
    /// A catalog is required to resolve persisted definition bindings; it is never loaded here.
    [[nodiscard]] static PersistenceStatus restore(const CampaignSnapshot& snapshot,
                                                   WorldState& world, RandomStreams& random,
                                                   PersistenceLimits limits = {},
                                                   const ContentCatalog* catalog = nullptr);
    [[nodiscard]] static PersistenceStatus load(std::span<const std::uint8_t> bytes,
                                                WorldState& world, RandomStreams& random,
                                                PersistenceLimits limits = {},
                                                const ContentCatalog* catalog = nullptr);
private:
    friend class CampaignPersistence;
    template<bool typed_save>
    static DecodedSnapshot decode(std::span<const std::uint8_t>, PersistenceLimits, const typed::Profile*,
                                  ArchiveStorage = ArchiveStorage::historical,
                                  std::span<const std::uint8_t>* personal = nullptr);
    static DecodedSnapshot deserialize_profiled(std::span<const std::uint8_t>, const typed::Profile&,
                                                 PersistenceLimits, ArchiveStorage,
                                                 std::span<const std::uint8_t>* personal = nullptr);
    static PersistenceStatus validate_profiled(const CampaignSnapshot&, PersistenceLimits, ArchiveStorage);
    static void append_validated(std::vector<std::uint8_t>&, const CampaignSnapshot&);
    static SerializedSnapshot serialize_profiled(const CampaignSnapshot&, PersistenceLimits, ArchiveStorage);
    static PersistenceStatus restore_checked(const CampaignSnapshot&, WorldState&, RandomStreams&,
                                              PersistenceLimits, const ContentCatalog*, const typed::Profile*,
                                              const typed::AdmissionCatalog* = nullptr,
                                              ArchiveStorage = ArchiveStorage::historical);
    static std::optional<std::size_t> encoded_size(const CampaignSnapshot&, PersistenceLimits,
                                                   ArchiveStorage = ArchiveStorage::historical) noexcept;
};

} // namespace corerpg
