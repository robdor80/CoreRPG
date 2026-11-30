#pragma once

#include <corerpg/campaign_persistence.hpp>
#include <corerpg/typed_state.hpp>

#include <array>
#include <limits>

namespace composite_fixture {

using namespace corerpg;
using namespace corerpg::typed;

constexpr EntityId actor{1};
constexpr EntityId policy{2};
constexpr EntityId outsider{3};
constexpr EntityId first{4};
constexpr EntityId second{5};
constexpr LocalEntity left{32};
constexpr LocalEntity right{7};
constexpr TypeId item{"item"};
constexpr TypeId rules{"rules"};
constexpr PropertyId balance{"balance"};
constexpr PropertyId condition{"condition"};
constexpr PropertyId limit{"limit"};
constexpr PropertyId peer{"peer"};
constexpr PropertyId peers{"peers"};
constexpr PropertyId reserve{"reserve"};
constexpr UnitId units{"unit"};
constexpr UnitId other_units{"other"};
constexpr RelationKind edge{47};

inline ScalarValue amount(std::uint64_t value, UnitId unit = units) {
    return UnsignedValue{UnsignedInteger{value}, unit};
}

inline std::uint64_t number(PropertyRead read) {
    const auto* scalar = read.value ? std::get_if<ScalarValue>(&*read.value) : nullptr;
    const auto* value = scalar ? std::get_if<UnsignedValue>(scalar) : nullptr;
    return value ? value->amount.value() : std::numeric_limits<std::uint64_t>::max();
}

inline EntityId counterpart(const ValidationView& view, EntityId id) {
    const auto read = view.property(id, peer);
    const auto* scalar = read.value ? std::get_if<ScalarValue>(&*read.value) : nullptr;
    const auto* value = scalar ? std::get_if<ReferenceValue>(scalar) : nullptr;
    return value ? value->entity : EntityId{};
}

inline std::size_t dependencies(EntityId anchor, const ValidationView& view, std::span<EntityId> output) {
    if (anchor == policy) return 0;
    output[0] = policy;
    if (const auto other = counterpart(view, anchor); other.is_valid()) {
        output[1] = other;
        return 2;
    }
    return 1;
}

inline bool energy_rule(const CompositeValidation& validation, EntityId id) {
    const auto& view = validation.after;
    const auto other = counterpart(view, id);
    if (!other.is_valid()) return true;
    const auto ceiling = number(view.property(policy, limit));
    const auto own = number(view.property(id, condition));
    const auto paired = number(view.property(other, condition));
    return view.has_relation({id, edge, other}) && own <= ceiling && paired <= ceiling - own;
}

inline bool repair_rule(const CompositeValidation& validation, EntityId id) {
    const auto& view = validation.after;
    const auto other = counterpart(view, id);
    if (!other.is_valid()) return true;
    const auto repair = number(view.property(id, condition));
    const auto previous = number(validation.before.property(id, condition));
    if (!view.contained_in(id, other) || repair > number(view.property(id, balance))) return false;
    // Applied repairs above the initial state must draw stock from the containing entity.
    return previous == std::numeric_limits<std::uint64_t>::max() || repair <= previous ||
        number(view.property(other, balance)) < number(validation.before.property(other, balance));
}

inline bool check(const CompositeValidation& validation,
                  bool (*invariant)(const CompositeValidation&, EntityId)) {
    if (validation.after.contains(outsider)) return false;
    if (validation.transaction) {
        if (validation.transaction->authority == 98) throw 98;
        if (validation.transaction->authority == 99) throw std::bad_alloc{};
        if (validation.transaction->authority != 7 || !validation.after.contains(policy)) return false;
        for (const auto created : validation.created) {
            if (validation.before.contains(created.entity) || !validation.after.contains(created.entity)) return false;
        }
    }
    for (auto id : validation.participants) {
        if (!invariant(validation, id)) return false;
    }
    return true;
}

inline bool energy_domain(const CompositeValidation& validation) { return check(validation, energy_rule); }
inline bool repair_domain(const CompositeValidation& validation) { return check(validation, repair_rule); }

inline Profile profile(bool repair = false) {
    constexpr auto bounded = [](UnitId unit) { return ScalarSpec{UnsignedSpec{
        UnsignedInteger{0U}, UnsignedInteger{std::numeric_limits<std::uint64_t>::max()}, unit}}; };
    const std::array properties{
        PropertySpec{balance, bounded(units), Presence::required, Mutability::effect_mutable},
        PropertySpec{condition, bounded(other_units), Presence::required, Mutability::effect_mutable},
        PropertySpec{peer, ScalarSpec{ReferenceSpec{item}}, Presence::optional},
        PropertySpec{peers, CollectionSpec{ScalarSpec{ReferenceSpec{item}}, 0, 2}, Presence::optional,
                     Mutability::effect_mutable},
        PropertySpec{reserve, bounded(units), Presence::required, Mutability::effect_mutable},
    };
    const std::array policy_properties{PropertySpec{limit, bounded(other_units), Presence::required}};
    const std::array types{TypeSpec{item, properties}, TypeSpec{rules, policy_properties}};
    const std::array members{PropertyKey{item, balance}, PropertyKey{item, reserve}};
    const std::array conservation{ConservationSpec{ConservationId{"inventory"}, members}};
    const auto schema = SchemaRegistry::build(
        {NamespaceId{repair ? "fixture.repair" : "fixture.energy"}, 1, types, conservation});
    return {{static_cast<std::uint8_t>(repair ? 11 : 10)}, schema.registry.value(), 73, 1, nullptr,
            repair ? repair_domain : energy_domain, dependencies};
}

inline bool activate(WorldState& world, RandomStreams& rng, Timeline& time, const Profile& config,
                     std::uint64_t initial_amount = 100) {
    if (world.create_entity() != actor || world.create_entity() != policy || world.create_entity() != outsider ||
        time.advance(world, rng, 42).status != TimelineStatus::completed) return false;
    (void)rng.stream(71).next();
    const std::array stock{InitialProperty{balance, amount(initial_amount)},
                           InitialProperty{condition, amount(0, other_units)},
                           InitialProperty{reserve, amount(0)}};
    const std::array settings{InitialProperty{limit, amount(50, other_units)}};
    const std::array enroll{EntityEnrollment{actor, item, Lifecycle::active, stock},
                            EntityEnrollment{policy, rules, Lifecycle::active, settings}};
    return TypedState::activate(world, time, config, enroll) == StateStatus::ok;
}

inline constexpr std::array<EntityId, 1> read_policy{policy};
inline constexpr std::array<EntityTarget, 3> creation_scope{actor, left, right};
inline constexpr std::array<EntityTarget, 3> resident_scope{actor, first, second};

inline CompositeTransaction request(const WorldState& world, const Profile& config,
                                    std::span<const CompositeEffect> effects,
                                    std::span<const EntityTarget> participants,
                                    std::span<const EntityId> reads = read_policy) {
    return {1, config.campaign, world.revision() + 1, 12, actor, 7, 15, world.revision(), 3,
            participants, reads, effects};
}

struct Mixed {
    const std::array<CompositeScalar, 2> targets{LocalReference{right, item}, LocalReference{left, item}};
    const std::array<CompositeProperty, 5> a{{
        {balance, CompositeScalar{amount(0)}}, {condition, CompositeScalar{amount(3, other_units)}},
        {peer, CompositeScalar{LocalReference{right, item}}}, {peers, std::span{targets}},
        {reserve, CompositeScalar{amount(0)}}}};
    const std::array<CompositeProperty, 3> b{{
        {balance, CompositeScalar{amount(0)}}, {condition, CompositeScalar{amount(4, other_units)}},
        {reserve, CompositeScalar{amount(0)}}}};
    const std::array<CompositeEffect, 9> effects{
        CreateEntity{left, item, Lifecycle::active, a},
        CreateEntity{right, item, Lifecycle::active, b},
        SetContainment{left, EntityTarget{right}},
        ChangeRelation{left, edge, right, StructuralChange::add},
        TransferProperty{actor, balance, left, reserve, 7},
        TransferProperty{left, reserve, right, balance, 2},
        ChangeObservation{actor, left, FactKind::existence, {}, {}, StructuralChange::add},
        ChangeObservation{actor, right, FactKind::existence, {}, {}, StructuralChange::add},
        ChangeObservation{actor, left, FactKind::relation, edge, EntityTarget{right}, StructuralChange::add},
    };
};

inline CompositeResult build(WorldState& world, const Profile& config, bool repair) {
    const Mixed input;
    if (repair) {
        auto effects = input.effects;
        effects[4] = TransferProperty{actor, balance, left, balance, 7};
        effects[5] = TransferProperty{left, balance, right, balance, 2};
        return TypedState::apply(world, request(world, config, effects, creation_scope));
    }
    return TypedState::apply(world, request(world, config, input.effects, creation_scope));
}

inline bool continue_campaign(WorldState& world, const Profile& config, bool repair) {
    const std::array<CompositeEffect, 3> effects{
        TransferProperty{second, balance, first, balance, 1},
        EditEntity{first, CompositeProperty{condition, CompositeScalar{amount(4, other_units)}}},
        ChangeObservation{actor, first, FactKind::relation, edge, EntityTarget{second}, StructuralChange::remove},
    };
    const auto result = TypedState::apply(world, request(world, config, effects, resident_scope));
    return result.status == StateStatus::ok && result.created().empty() &&
        number(TypedState::property(world, first, balance)) == (repair ? 6U : 1U);
}

inline auto bytes(const WorldState& world, const RandomStreams& rng, const Timeline& time) {
    return CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time)).bytes;
}

} // namespace composite_fixture
