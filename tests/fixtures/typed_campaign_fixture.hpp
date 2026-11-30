#pragma once

#include <corerpg/campaign_persistence.hpp>
#include <corerpg/typed_state.hpp>

#include <array>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace typed_fixture {
using namespace corerpg;
using namespace corerpg::typed;

inline constexpr TypeId equipment{"equipment"};
inline constexpr EntityId actor{1};
inline constexpr EntityId second{2};
inline constexpr EntityId unregistered{3};
inline constexpr PropertyId charge{"charge"};
inline constexpr PropertyId control{"control"};
inline constexpr PropertyId fixed{"fixed"};
inline constexpr PropertyId links{"links"};
inline constexpr PropertyId reserve{"reserve"};
inline constexpr PropertyId status{"status"};
inline constexpr UnitId energy{"energy.mj"};
inline constexpr UnitId temperature{"temperature.celsius"};
inline constexpr auto u64_max = std::numeric_limits<std::uint64_t>::max();
inline constexpr auto i64_min = std::numeric_limits<std::int64_t>::min();
inline constexpr auto i64_max = std::numeric_limits<std::int64_t>::max();

inline ValueView scalar(auto value) { return ScalarValue{value}; }
inline ValueView amount(std::uint64_t value) { return scalar(UnsignedValue{UnsignedInteger{value}, energy}); }
inline ValueView thermal(std::int64_t raw) {
    return scalar(FixedValue{SignedInteger{raw}, DecimalScale{2}, temperature});
}

inline std::uint64_t read_amount(PropertyRead read) {
    return std::get<UnsignedValue>(std::get<ScalarValue>(*read.value)).amount.value();
}

inline bool allow(const DomainValidation&) { return true; }

// Fixture rules model limited equipment charge changes and check staged scope/authority.
inline bool trek_validator(const DomainValidation& view) {
    if (view.phase != ValidationPhase::apply) return true;
    if (view.transaction->authority == 99) throw std::domain_error("fixture validator exception");
    if (view.transaction->authority != 7 || view.after.entity(unregistered)) return false;
    return read_amount(view.after.property(actor, charge)) <=
           read_amount(view.before.property(actor, charge)) + 10;
}

inline Profile trek_profile(DomainValidator validator = trek_validator) {
    constexpr auto required = Presence::required;
    constexpr auto writable = Mutability::effect_mutable;
    const std::array symbols{EnumId{"damaged"}, EnumId{"nominal"}};
    const auto quantity = ScalarSpec{UnsignedSpec{UnsignedInteger{0U}, UnsignedInteger{u64_max}, energy}};
    const std::array properties{
        PropertySpec{charge, quantity, required, writable},
        PropertySpec{control, ScalarSpec{BooleanSpec{}}, required},
        PropertySpec{fixed, ScalarSpec{FixedSpec{SignedInteger{i64_min}, SignedInteger{i64_max},
                    DecimalScale{2}, temperature}}, Presence::optional, writable},
        PropertySpec{links, CollectionSpec{ReferenceSpec{equipment}, 0, 4}, Presence::optional, writable},
        PropertySpec{reserve, quantity, required, writable},
        PropertySpec{status, ScalarSpec{EnumSpec{symbols}}, Presence::optional, writable},
    };
    const std::array types{TypeSpec{equipment, properties}};
    const std::array members{PropertyKey{equipment, charge}, PropertyKey{equipment, reserve}};
    const std::array rules{ConservationSpec{ConservationId{"energy_transfer"}, members}};
    const auto built = SchemaRegistry::build({NamespaceId{"test.trek_i2"}, 1, types, rules});
    if (!built.registry) throw std::runtime_error("invalid fixture schema");
    return {{1, 2}, *built.registry, 42, 1, validator};
}

inline StateStatus enroll_trek(WorldState& world, const Timeline& time, const Profile& profile) {
    const std::array<ScalarValue, 2> references{ReferenceValue{second, equipment}, ReferenceValue{second, equipment}};
    const std::array first_values{
        InitialProperty{charge, amount(100)}, InitialProperty{control, scalar(BooleanValue{true})},
        InitialProperty{fixed, thermal(0)}, InitialProperty{links, std::span<const ScalarValue>{references}},
        InitialProperty{reserve, amount(u64_max - 10)},
    };
    const std::array next_values{
        InitialProperty{charge, amount(5)}, InitialProperty{control, scalar(BooleanValue{false})},
        InitialProperty{reserve, amount(50)},
    };
    const std::array entities{EntityEnrollment{actor, equipment, Lifecycle::active, first_values},
                              EntityEnrollment{second, equipment, Lifecycle::inactive, next_values}};
    return TypedState::activate(world, time, profile, entities);
}

inline Transaction transaction(const WorldState& world, const Profile& profile, std::span<const Effect> effects,
                               std::uint64_t authority = 7) {
    return {1, profile.campaign, 1, 6, actor, authority, 9, world.revision(), effects};
}

inline Profile golden_profile(std::uint32_t schema_version = 1, DomainValidator validator = allow) {
    const std::array fields{
        PropertySpec{PropertyId{"powered"}, ScalarSpec{BooleanSpec{}},
                     Presence::required, Mutability::effect_mutable},
    };
    const std::array types{TypeSpec{TypeId{"device"}, fields}};
    const auto built = SchemaRegistry::build({NamespaceId{"test.golden"}, schema_version, types, {}});
    if (!built.registry) throw std::runtime_error("invalid golden schema");
    return {{0x42}, *built.registry, 7, 1, validator};
}

inline bool build_golden(WorldState& world, RandomStreams& random, Timeline& time, const Profile& profile) {
    if (world.create_entity() != actor || world.create_entity() != second ||
        time.advance(world, random, 42).status != TimelineStatus::completed) return false;
    const std::array properties{InitialProperty{PropertyId{"powered"}, scalar(BooleanValue{true})}};
    const std::array entities{EntityEnrollment{actor, TypeId{"device"}, Lifecycle::active, properties}};
    return TypedState::activate(world, time, profile, entities) == StateStatus::ok;
}

} // namespace typed_fixture
