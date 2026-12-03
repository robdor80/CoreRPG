#pragma once

#include "typed_state_internal.hpp"

namespace corerpg::typed::detail {

using OriginKey = std::array<std::string_view, 4>;
using OriginBytes = std::span<const std::uint8_t>;

struct AdmissionFailure { StateStatus status; };
inline void require_admission(bool condition, StateStatus status = StateStatus::noncanonical) {
    if (!condition) throw AdmissionFailure{status};
}

struct OriginRecord {
    OriginRecord(const ProceduralKey& key, EntityId entity, std::shared_ptr<const RecipeRef> recipe,
                 OriginBytes bytes)
        : key{key}, entity{entity}, recipe{std::move(recipe)}, payload(bytes.begin(), bytes.end()) {}

    ProceduralKey key;
    EntityId entity;
    // Aliases the immutable manifest owner. The ordinal is computed for wire only.
    std::shared_ptr<const RecipeRef> recipe;
    std::vector<std::uint8_t> payload;
};

struct OriginRegistry {
    std::vector<std::shared_ptr<const OriginRecord>> records =
        std::vector<std::shared_ptr<const OriginRecord>>(0);
    std::vector<const OriginRecord*> by_entity = std::vector<const OriginRecord*>(0);
    std::size_t section_bytes{};

    [[nodiscard]] const OriginRecord* find(OriginKey) const noexcept;
    [[nodiscard]] const OriginRecord* find(EntityId) const noexcept;
    // May allocate. Call only while preparing an unpublished registry.
    void prepare(const AdmissionProfile&);
    // The existing registry was prepared under the same manifest. Admission
    // has already ruled out existing keys and assigned increasing new IDs.
    void prepare_append(const OriginRegistry& existing,
                        std::span<const std::shared_ptr<const OriginRecord>> additions);
};

struct OriginStructure {
    std::string_view definition;
    TypeId type;
    EntityId container;
    std::array<EntityRelation, StateLimits::max_effects> relations{};
    std::size_t relation_count{};
    std::optional<std::uint64_t> declared_population_total;
    EntityId population_origin;
};

[[nodiscard]] OriginKey key_parts(const ProceduralKey&) noexcept;
[[nodiscard]] bool valid_key(OriginKey) noexcept;
[[nodiscard]] bool valid_definition(const DefinitionId&) noexcept;
[[nodiscard]] bool same_admission(const std::optional<AdmissionProfile>&,
                                  const std::optional<AdmissionProfile>&) noexcept;
[[nodiscard]] bool same_admission_callbacks(const std::optional<AdmissionProfile>&,
                                            const std::optional<AdmissionProfile>&) noexcept;
[[nodiscard]] bool same_origins(const State&, const State&) noexcept;
[[nodiscard]] std::span<const RecipeDescriptor>::iterator find_recipe(const RecipeManifest&, const RecipeId&) noexcept;
[[nodiscard]] bool catalog_matches(const AdmissionProfile&, const AdmissionCatalog&) noexcept;
[[nodiscard]] bool definition_allowed(const AdmissionProfile&, const AdmissionCatalog&,
                                     const PackId&, const DefinitionId&);
[[nodiscard]] bool population_group_allowed(const AdmissionProfile&, const AdmissionCatalog&,
                                            const PackId& owner, const PackId* group_pack,
                                            const DefinitionId* group_definition);

[[nodiscard]] OriginBytes encode_origin(const AdmissionCandidate&, PersistenceLimits,
    std::span<std::uint8_t, AdmissionLimits::max_origin_bytes>);
[[nodiscard]] OriginStructure parse_origin(const OriginRecord&, const State&, std::uint64_t definition_limit,
    std::span<const EntityId> scope = {}, bool scoped = false, State* initial_state = nullptr);

[[nodiscard]] std::size_t procedural_size(const State&) noexcept;
void append_origins(std::vector<std::uint8_t>&, const State&);
[[nodiscard]] PersistenceStatus decode_origins(OriginBytes, State&, PersistenceLimits);
using OriginBindingLookup = std::string_view (*)(const void*, EntityId);
[[nodiscard]] PersistenceStatus validate_origins(const State&, std::uint64_t definition_limit,
    std::span<const PopulationRecord>, std::span<const PopulationMembership>,
    const void* bindings, OriginBindingLookup);

} // namespace corerpg::typed::detail
