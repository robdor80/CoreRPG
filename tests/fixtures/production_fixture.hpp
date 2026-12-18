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

inline typed::Profile accounts(typed::Profile profile, U upper = 100000, bool custody = false) {
    using namespace typed;
    const auto &old = profile.schema.schema();
    const auto spec = [upper](UnitId unit) {
        return PropertySpec{quantity, ScalarSpec{UnsignedSpec{UnsignedInteger{0U}, UnsignedInteger{upper}, unit}},
                            Presence::required, Mutability::effect_mutable};
    };
    std::array feed{spec(mass), PropertySpec{}, PropertySpec{}};
    auto power = feed, goods = feed, residue = feed;
    power[0] = spec(energy);
    goods[0] = spec(pieces);
    if (custody) {
        for (auto *fields : {&feed, &power, &goods, &residue}) {
            (*fields)[1] = {PropertyId{production::owner_property}, ScalarSpec{ReferenceSpec{TypeId{"person"}}},
                            Presence::optional, Mutability::effect_mutable};
            (*fields)[2] = {PropertyId{production::custodian_property}, ScalarSpec{ReferenceSpec{TypeId{"person"}}},
                            Presence::optional, Mutability::effect_mutable};
        }
    }
    const auto columns = custody ? 3U : 1U;
    std::vector<TypeSpec> types(old.types.begin(), old.types.end());
    types.insert(types.end(), {{feed_type, std::span{feed}.first(columns)}, {energy_type, std::span{power}.first(columns)},
        {goods_type, std::span{goods}.first(columns)}, {residue_type, std::span{residue}.first(columns)}});
    profile.schema = *SchemaRegistry::build({old.name_space, old.version + 1, types, old.conservation}).registry;
    return profile;
}

inline typed::InitialProperty amount(U number, typed::UnitId unit) {
    return {quantity, typed::ScalarValue{typed::UnsignedValue{typed::UnsignedInteger{number}, unit}}};
}

inline typed::InitialProperty custodian(EntityId entity) {
    return {typed::PropertyId{production::custodian_property},
            typed::ScalarValue{typed::ReferenceValue{entity, typed::TypeId{"person"}}}};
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
