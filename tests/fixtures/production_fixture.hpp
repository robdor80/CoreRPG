#pragma once

#include <corerpg/psychology.hpp>
#include <algorithm>

namespace production_fixture {
using namespace corerpg;
using namespace corerpg::psych;
namespace ai = autonomy;
namespace org = corerpg::organization;
using U = std::uint64_t;

inline constexpr typed::PropertyId quantity{production::stock_property};
inline constexpr typed::TypeId feed_type{"feed"}, energy_type{"energy"}, goods_type{"goods"}, residue_type{"residue"};
inline constexpr typed::UnitId mass{"mass.raw"}, energy{"energy.raw"}, pieces{"pieces.raw"};

inline typed::Profile accounts(typed::Profile profile, U upper = 100000) {
    using namespace typed;
    const auto &old = profile.schema.schema();
    const auto spec = [upper](UnitId unit) {
        return PropertySpec{quantity, ScalarSpec{UnsignedSpec{UnsignedInteger{0U}, UnsignedInteger{upper}, unit}},
                            Presence::required, Mutability::effect_mutable};
    };
    const std::array feed{spec(mass)}, power{spec(energy)}, goods{spec(pieces)}, residue{spec(mass)};
    std::vector<TypeSpec> types(old.types.begin(), old.types.end());
    types.insert(types.end(), {{feed_type, feed}, {energy_type, power}, {goods_type, goods}, {residue_type, residue}});
    profile.schema = *SchemaRegistry::build({old.name_space, old.version + 1, types, old.conservation}).registry;
    return profile;
}

inline typed::InitialProperty amount(U number, typed::UnitId unit) {
    return {quantity, typed::ScalarValue{typed::UnsignedValue{typed::UnsignedInteger{number}, unit}}};
}

inline ai::Procedure automatic(std::uint32_t action, EntityId machine, U kind,
                               std::vector<ai::StageMaterial> lines, std::uint32_t duration = 2,
                               production::Trial trial = {},
                               production::Operation operation = production::Operation::transform) {
    ai::Stage stage;
    stage.duration = duration;
    stage.kind = kind;
    stage.materials = std::move(lines);
    stage.trial = trial;
    stage.operation = operation;
    std::ranges::sort(stage.materials, {}, &ai::StageMaterial::stock);
    return {action, 12, 7, 100 + U{action}, ai::Contact::individual, 1, {}, machine, {}, 0, 1,
            {std::move(stage)}, 1, true};
}
} // namespace production_fixture
