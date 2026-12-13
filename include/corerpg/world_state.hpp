#pragma once

#include <corerpg/entity_id.hpp>
#include <corerpg/entity_structure.hpp>
#include <corerpg/knowledge.hpp>
#include <corerpg/persistence_limits.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace corerpg {

namespace psych {class Campaign; namespace detail {struct Root;}}
namespace typed { class TypedState; namespace detail { struct State; } }
struct CampaignSnapshot;
class ContentCatalog;
class DefinitionId;

enum class ContainmentStatus : std::uint8_t {
    entity_not_found,
    uncontained,
    contained,
};

struct ContainmentResult final {
    ContainmentStatus status{ContainmentStatus::entity_not_found};
    EntityId container{};
};

enum class ContainmentChange : std::uint8_t {
    applied,
    no_change,
    entity_not_found,
    container_not_found,
    self_containment,
    cycle_detected,
    revision_exhausted,
    profile_requires_transaction,
};

/// Owns the identities and mutation revision of the live campaign state.
class WorldState final {
  public:
    using size_type = EntityId::value_type;
    using revision_type = std::uint64_t;

    constexpr WorldState() noexcept = default;
    constexpr WorldState(const WorldState&) = default;
    WorldState(WorldState&&);
    WorldState& operator=(WorldState&&) noexcept;

    /// Replaces the whole value; allocation failure preserves the previous world.
    /// A bound typed world is replaced through an opt-in campaign restore.
    WorldState& operator=(const WorldState& other);
    [[nodiscard]] constexpr bool typed_profile_active() const noexcept { return static_cast<bool>(typed_state_); }

    /// Creates an entity, or returns an invalid ID if IDs or revisions are exhausted.
    /// Rejection leaves the world unchanged.
    [[nodiscard]] EntityId create_entity() noexcept;

    [[nodiscard]] constexpr bool contains(EntityId entity_id) const noexcept {
        return entity_id.is_valid() && entity_id.value() <= last_entity_id_;
    }

    [[nodiscard]] constexpr size_type entity_count() const noexcept {
        return last_entity_id_;
    }

    /// Returns the least existing ID greater than after, or nullopt at the end.
    /// Zero starts traversal; the cursor need not belong to this world.
    /// Successive queries are not a snapshot if mutations occur between them.
    [[nodiscard]] constexpr std::optional<EntityId> next_entity_id(EntityId after) const noexcept {
        if (after.value() >= last_entity_id_) {
            return std::nullopt;
        }
        return EntityId{after.value() + 1U};
    }

    [[nodiscard]] constexpr revision_type revision() const noexcept {
        return revision_;
    }

    /// Distinguishes a missing entity, no registered link, and a direct container.
    /// The container is invalid unless status is contained.
    [[nodiscard]] ContainmentResult container_of(EntityId entity) const noexcept;

    /// Validates entity, container, self-link, cycle, no-op, then revision, in that order.
    /// Allocation failures propagate and preserve the entire previous world.
    [[nodiscard]] ContainmentChange place_entity(EntityId entity, EntityId container);

    /// Removes only this entity's direct link; preserves entities and descendants.
    [[nodiscard]] ContainmentChange remove_containment(EntityId entity) noexcept;

    /// Optional immutable association to an existing declarative definition, not payload
    /// generation.
    [[nodiscard]] DefinitionBindingChange
    bind_definition(EntityId entity, const ContentCatalog& catalog, const DefinitionId& definition);
    [[nodiscard]] const DefinitionId* definition_of(EntityId entity) const noexcept;

    [[nodiscard]] RelationChange add_relation(EntityRelation relation);
    [[nodiscard]] RelationChange remove_relation(EntityRelation relation) noexcept;
    [[nodiscard]] bool has_relation(EntityRelation relation) const noexcept;
    /// Borrowed canonical views; a relation mutation may invalidate them.
    [[nodiscard]] std::span<const EntityRelation> relations() const noexcept {
        return relations_;
    }
    [[nodiscard]] std::span<const EntityRelation> relations_from(EntityId source) const noexcept;

    [[nodiscard]] PopulationChange declare_population(EntityId group, std::uint64_t total);
    [[nodiscard]] std::optional<PopulationRecord> population_of(EntityId group) const noexcept;
    [[nodiscard]] std::optional<EntityId> population_origin(EntityId entity) const noexcept;
    [[nodiscard]] std::span<const PopulationRecord> populations() const noexcept {
        return populations_;
    }
    [[nodiscard]] std::span<const PopulationMembership> population_memberships() const noexcept {
        return population_memberships_;
    }
    /// N elementary creations published atomically; revision increases by N.
    /// No RNG draws or visual materialization. The batch is never silently shortened.
    [[nodiscard]] MaterializationResult materialize_population(EntityId group, std::uint64_t count,
                                                               std::uint64_t max_batch = 256);

    /// Privileged observation: remembers exactly one current fact, including known absence.
    [[nodiscard]] KnowledgeChange learn_fact(EntityId observer, FactKey key);
    /// Revoking existence also removes this observer's dependent facts, in one mutation.
    [[nodiscard]] KnowledgeChange revoke_fact(EntityId observer, FactKey key) noexcept;
    [[nodiscard]] KnowledgeChange revoke_knowledge(EntityId observer) noexcept;
    /// Privileged borrowed table; use Visibility for untrusted consumers.
    [[nodiscard]] std::span<const KnowledgeRecord> knowledge_of(EntityId observer) const noexcept;

  private:
    // Preserve literal empty legacy worlds in C++20, where shared_ptr is not constexpr.
    // The owning slot is allocated only when a world has a typed profile.
    class TypedSlot {
      public:
        using Shared = std::shared_ptr<const typed::detail::State>;
        constexpr TypedSlot() noexcept = default;
        explicit TypedSlot(const Shared& source) : slot_{source ? new Shared(source) : nullptr} {}
        constexpr TypedSlot(const TypedSlot& source)
            : slot_{source.slot_ ? new Shared(*source.slot_) : nullptr} {}
        constexpr ~TypedSlot() { if (slot_) delete slot_; }
        TypedSlot& operator=(const TypedSlot&) = delete;

        constexpr explicit operator bool() const noexcept { return slot_ != nullptr; }
        const typed::detail::State* operator->() const noexcept { return slot_->get(); }
        const typed::detail::State& operator*() const noexcept { return **slot_; }
        const Shared& share() const noexcept { return *slot_; }
        void publish(Shared candidate) noexcept { slot_->swap(candidate); }
        constexpr void swap(TypedSlot& other) noexcept { std::swap(slot_, other.slot_); }

      private:
        Shared* slot_{};
    };

    friend class Persistence;
    friend class HistoryPersistence;
    friend class Inspector;
    friend class typed::TypedState;
    friend class CampaignPersistence;
    friend class psych::Campaign;
    friend struct psych::detail::Root;
    friend class Timeline;
    enum class SaveTable { links, definitions, relations, populations, memberships, knowledge };
    void require_save_growth(SaveTable, std::uint64_t count, std::size_t old_text = 0,
                             std::size_t new_text = 0) const;
    std::optional<PersistenceLimits> agenda_limits_;
    // Derived only for opted-in legacy worlds.
    std::uint64_t agenda_text_bytes_{};
    // A fresh detached destination, distinct from a legacy restore (which
    // permanently fences typed activation). Count constructors can throw
    // when the checked STL allocates container proxies.
    struct FreshCandidate {};
    explicit WorldState(FreshCandidate)
        : containment_(0), definitions_(0), relations_(0), populations_(0),
          population_memberships_(0), knowledge_(0) {}
    /// Private validated staging path; may throw without touching an existing world.
    explicit WorldState(const CampaignSnapshot& snapshot, const ContentCatalog* catalog);
    void swap_state(WorldState& other) noexcept {
        std::swap(last_entity_id_, other.last_entity_id_);
        std::swap(revision_, other.revision_);
        containment_.swap(other.containment_);
        definitions_.swap(other.definitions_);
        relations_.swap(other.relations_);
        populations_.swap(other.populations_);
        population_memberships_.swap(other.population_memberships_);
        knowledge_.swap(other.knowledge_);
        typed_state_.swap(other.typed_state_);
        std::swap(activation_blocked_, other.activation_blocked_);
        agenda_limits_.swap(other.agenda_limits_);
        std::swap(agenda_text_bytes_, other.agenda_text_bytes_);
    }
    EntityId::value_type last_entity_id_{0};
    revision_type revision_{0};
    std::vector<std::pair<EntityId, EntityId>> containment_;
    // Shared values are immutable; each world's binding table has independent value semantics.
    std::vector<std::pair<EntityId, std::shared_ptr<const DefinitionId>>> definitions_;
    std::vector<EntityRelation> relations_;
    std::vector<PopulationRecord> populations_;
    std::vector<PopulationMembership> population_memberships_;
    std::vector<KnowledgeRecord> knowledge_;
    TypedSlot typed_state_;
    // History v1 checkpoints and full legacy saves have indistinguishable payloads.
    mutable bool activation_blocked_{false};
};

} // namespace corerpg
