#pragma once

#include <corerpg/typed_state.hpp>

#include <vector>

namespace corerpg::typed::detail {

struct EntityRecord {
    EntityId id;
    TypeId type;
    Lifecycle lifecycle;
    bool operator==(const EntityRecord&) const = default;
};

using Collection = std::vector<ScalarValue>;
using StoredValue = std::variant<ScalarValue, std::shared_ptr<const Collection>>;
using RecordKey = std::pair<EntityId, PropertyId>;

struct PropertyRecord {
    RecordKey key;
    StoredValue value;
    bool operator==(const PropertyRecord&) const noexcept;
};

struct State final {
    explicit State(const Profile& config);

    Profile profile;
    std::shared_ptr<const std::vector<std::uint8_t>> descriptor;
    std::vector<EntityRecord> entities = std::vector<EntityRecord>(0);
    std::vector<PropertyRecord> properties = std::vector<PropertyRecord>(0);
    std::size_t collection_items{};

    [[nodiscard]] const EntityRecord* entity(EntityId) const noexcept;
    [[nodiscard]] const PropertyRecord* property(RecordKey) const noexcept;
    [[nodiscard]] PropertyRead read(EntityId, PropertyId) const noexcept;
    [[nodiscard]] StateStatus domain(ValidationPhase, const State*, const Transaction*,
                                     std::span<const EntityId>) const noexcept;
    [[nodiscard]] StateStatus domain_bootstrap(ValidationPhase) const noexcept;
    [[nodiscard]] bool same_wire_state(const State&) const noexcept;
};

[[nodiscard]] bool valid_campaign(const CampaignId&) noexcept;
[[nodiscard]] bool valid_profile(const Profile&) noexcept;
[[nodiscard]] bool valid_lifecycle(Lifecycle) noexcept;
[[nodiscard]] ValueView view(const StoredValue&) noexcept;
[[nodiscard]] std::shared_ptr<const std::vector<std::uint8_t>> canonical_descriptor(const SchemaRegistry&);
[[nodiscard]] StateStatus validate_complete(const State&, std::uint64_t issued) noexcept;
[[nodiscard]] StateStatus set_property(State&, EntityId, const PropertySpec&, const ValueView&);

} // namespace corerpg::typed::detail
