#pragma once

#include <corerpg/typed_state.hpp>

#include <map>
#include <set>
#include <vector>

namespace corerpg::psych::detail {struct Block;}
namespace corerpg::typed::detail {

struct OriginRegistry;

struct EntityRecord {
    EntityId id;
    TypeId type;
    Lifecycle lifecycle;
    bool operator==(const EntityRecord&) const = default;
};

using Collection = std::vector<ScalarValue>;
using StoredValue = std::variant<ScalarValue, std::shared_ptr<const Collection>>;
using RecordKey = std::pair<EntityId, PropertyId>;
using ReverseDependencies = std::map<EntityId, std::set<EntityId>>;

struct PropertyRecord {
    RecordKey key;
    StoredValue value;
    bool operator==(const PropertyRecord&) const noexcept;
};

// Transaction-local replacements of existing numeric records. The committed
// table stays untouched until all effects and validators have succeeded.
struct PropertyEdits final {
    [[nodiscard]] std::span<const PropertyRecord> records() const noexcept;
    [[nodiscard]] const PropertyRecord* find(RecordKey) const noexcept;
    [[nodiscard]] StateStatus adjust(const State&, EntityId, const AdjustProperty&) noexcept;
    void publish(State&) const noexcept;

private:
    std::array<PropertyRecord, 2 * StateLimits::max_effects> records_;
    std::size_t count_{};
};

struct State final {
    explicit State(const Profile& config);

    Profile profile;
    std::shared_ptr<const std::vector<std::uint8_t>> descriptor;
    std::vector<EntityRecord> entities = std::vector<EntityRecord>(0);
    std::vector<PropertyRecord> properties = std::vector<PropertyRecord>(0);
    std::size_t collection_items{};
    std::shared_ptr<const OriginRegistry> origins;
    std::shared_ptr<const psych::detail::Block> psychology;
    // Derived runtime accounting, never serialized or compared as wire state.
    std::size_t property_bytes{};
    std::uint64_t save_base_bytes{};
    std::uint64_t accounted_streams{};
    std::shared_ptr<ReverseDependencies> reverse_dependencies;

    [[nodiscard]] const EntityRecord* entity(EntityId) const noexcept;
    [[nodiscard]] const PropertyRecord* property(RecordKey, const PropertyEdits* = nullptr) const noexcept;
    [[nodiscard]] PropertyRead read(EntityId, PropertyId, const PropertyEdits* = nullptr) const noexcept;
    [[nodiscard]] StateStatus domain(ValidationPhase, const State*, const Transaction*,
                                     std::span<const EntityId>) const noexcept;
    [[nodiscard]] StateStatus domain_bootstrap(ValidationPhase, const WorldState&) const noexcept;
    [[nodiscard]] StateStatus domain_snapshot(ValidationPhase, const WorldState&,
                                               std::span<const EntityId> participants = {},
                                               std::span<const EntityId> scope = {},
                                               std::optional<AdmissionPhase> admission = {},
                                               const PropertyEdits* = nullptr,
                                               const ReverseDependencies* = nullptr) const noexcept;
    [[nodiscard]] std::span<EntityId> project_dependencies(const EntityRecord&, std::span<EntityId>,
                                                            const PropertyEdits* = nullptr,
                                                            SnapshotAnchor* = nullptr) const noexcept;
    void rebuild_dependency_index(const PropertyEdits* = nullptr) noexcept;
    void update_dependency_index(const State& before, std::span<const EntityId> participants,
                                 const PropertyEdits*) noexcept;
    [[nodiscard]] StateStatus domain_composite(const CompositeValidation&) const noexcept;
    [[nodiscard]] StateStatus domain_admission(const AdmissionValidation&) const noexcept;
    [[nodiscard]] StateStatus domain_admission_snapshot(AdmissionPhase, const WorldState&) const noexcept;
    [[nodiscard]] bool same_wire_state(const State&) const noexcept;
};

[[nodiscard]] bool valid_campaign(const CampaignId&) noexcept;
[[nodiscard]] bool valid_profile(const Profile&) noexcept;
[[nodiscard]] bool same_dependency_projection(const Profile&, const Profile&) noexcept;
[[nodiscard]] bool valid_lifecycle(Lifecycle) noexcept;
// The legacy API accepts same-state writes for a living entity. A protected
// vital fact must instead represent a new transition (replay is deduplicated
// by the campaign before this check). Both share the terminal invariant.
enum class LifecycleTransitionMode { legacy, protected_fact };
[[nodiscard]] bool valid_lifecycle_transition(Lifecycle from, Lifecycle to,
                                              LifecycleTransitionMode) noexcept;
[[nodiscard]] ValueView view(const StoredValue&) noexcept;
[[nodiscard]] std::shared_ptr<const std::vector<std::uint8_t>> canonical_descriptor(const SchemaRegistry&);
// Admission may supply a prefix copied from the committed state without edits.
// Activation, persistence and restore validate the complete enrollment table.
[[nodiscard]] StateStatus validate_complete(const State&, std::uint64_t issued,
                                             std::size_t validated_prefix = 0) noexcept;
[[nodiscard]] ValueStatus validate_initial_value(const State&, PropertyKey, const PropertySpec&,
                                                const ValueView&) noexcept;
[[nodiscard]] StateStatus mutable_enrollment(const State&, EntityId) noexcept;
[[nodiscard]] StateStatus set_property(State&, EntityId, const PropertySpec&, const ValueView&);
[[nodiscard]] StateStatus edit(State&, const Effect&);
[[nodiscard]] bool numeric_record(const PropertyRecord*) noexcept;

// Signed values are biased into the unsigned interval. When comparing sums
// over identical property keys, the biases cancel.
struct ExactSum {
    std::uint64_t low{};
    std::uint32_t carry{};
    void append(std::uint64_t value) noexcept {
        const auto previous = low;
        low += value;
        carry += low < previous ? 1U : 0U;
    }
    bool operator==(const ExactSum&) const = default;
};

[[nodiscard]] std::uint64_t conserved_amount(const ScalarValue&) noexcept;
[[nodiscard]] std::uint64_t conserved_amount(const State&, RecordKey, const PropertyEdits* = nullptr) noexcept;

} // namespace corerpg::typed::detail
