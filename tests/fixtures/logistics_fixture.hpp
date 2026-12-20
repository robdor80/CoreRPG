#pragma once

#include "continuity_fixture.hpp"
#include "production_fixture.hpp"

namespace logistics_fixture {
using namespace continuity_fixture;
namespace freight = corerpg::logistics;
namespace products = production_fixture;

constexpr EntityId origin{15}, destination{16}, cargo{17}, alternate_cargo{18},
                   seller_money{19}, buyer_money{20}, second_source{21};
constexpr EntityId seller = reporter, buyer = witness, carrier = helper, substitute = learner;
constexpr EntityId market = workshop_unit;
constexpr EntityId individual_item = reserve_supervisor;
constexpr EntityId second_cargo{22}, second_alternate_cargo{23};

struct Placement {
    EntityId outgoing, incoming, outgoing_account, incoming_account, incoming_second_account;
};

inline bool custody_permission = true;

inline bool fail_commit = false;
inline bool route_open = true;
inline bool buyer_permission = true;

inline typed::Profile inventory_profile() {
    auto result = products::accounts(profile(), 100, true);
    result.composite_validator = [](const typed::CompositeValidation &) {
        if (fail_commit) throw std::bad_alloc{};
        return true;
    };
    return result;
}

inline Policy rules() {
    auto result = training();
    result.production_manifest = {'I', '4', 1};
    result.logistics_rules = freight::Rules{{'I', '5', 1},
        [](const WorldState &, EntityId principal, EntityId object, freight::Access access, U terms, U) noexcept {
            using enum freight::Access;
            if (principal != seller && principal != buyer && principal != carrier && principal != substitute) return false;
            if (principal == buyer && !buyer_permission && (access == debit || access == receive)) return false;
            if (access == inspect || access == dispatch || access == route) return true;
            if (principal == substitute && access == receive && !custody_permission) return false;
            if (access == loss) return principal == carrier && terms == 9;
            if (access == debit && (object == origin || object == second_source)) return principal == seller;
            if (access == debit && object == buyer_money) return principal == buyer;
            if (access == debit && object == seller_money) return principal == seller;
            return true;
        },
        [](const WorldState &, EntityId account) noexcept { return account == cargo || account == alternate_cargo || account == second_cargo || account == second_alternate_cargo; },
        [](const WorldState &, EntityId, const freight::Leg &, U, U) noexcept { return route_open; },
        [](const WorldState &, EntityId entity) noexcept { return entity == individual_item; },
        [](const WorldState &, const freight::Line &input, U output, U terms) noexcept {
            return terms == 9 && input.quantity == 2 && output == 1;
        }};
    result.visible = [](const WorldState &, EntityId actor, EntityId owner, Purpose purpose) noexcept {
        if (purpose == Purpose::self) return actor == owner;
        return actor == buyer || actor == seller || actor == carrier || actor == substitute;
    };
    return result;
}

inline bool seed_inventory(Campaign &campaign, const Policy &policy, U destination_stock = 0, U wallet = 8, U seller_wallet = 0,
           bool individual = false, Placement placement = {}, U second_source_stock = 10,
           std::span<const std::pair<EntityId, EntityId>> known = {}) {
    WorldState world;
    Timeline timeline;
    RandomStreams rng{3505};
    const std::array resident_properties{typed::InitialProperty{stock, amount(1000)}};
    std::vector<typed::EntityEnrollment> residents;
    for (U i = 1; i < origin.value(); ++i)
        residents.push_back({world.create_entity(), person, typed::Lifecycle::active, resident_properties});
    const std::array initial{products::amount(10, products::pieces), products::amount(destination_stock, products::pieces),
        products::amount(0, products::pieces), products::amount(0, products::pieces),
        products::amount(seller_wallet, products::energy), products::amount(wallet, products::energy),
        products::amount(second_source_stock, products::pieces), products::amount(0, products::pieces), products::amount(0, products::pieces)};
    const std::array cargo_properties{products::custodian(carrier), initial[2]};
    const std::array alternate_properties{products::custodian(substitute), initial[3]};
    for (std::size_t i = 0; i < initial.size(); ++i) {
        const auto id = world.create_entity();
        std::span<const typed::InitialProperty> properties = std::span{initial}.subspan(i, 1);
        if (id == cargo || id == second_cargo) properties = cargo_properties;
        if (id == alternate_cargo || id == second_alternate_cargo) properties = alternate_properties;
        residents.push_back({id, id == seller_money || id == buyer_money ? products::energy_type : products::goods_type,
                             typed::Lifecycle::active, properties});
    }
    if (individual && world.place_entity(individual_item, origin) != ContainmentChange::applied) return false;
    for (const auto &[entity, site] : std::array{
            std::pair{carrier, placement.outgoing}, std::pair{substitute, placement.incoming},
            std::pair{cargo, placement.outgoing_account}, std::pair{alternate_cargo, placement.incoming_account},
            std::pair{second_alternate_cargo, placement.incoming_second_account}})
        if (site.is_valid() && world.place_entity(entity, site) != ContainmentChange::applied) return false;
    for (const auto& [actor, subject] : known)
        (void)world.learn_fact(actor, FactKey{subject});
    const auto schema = inventory_profile();
    return typed::TypedState::activate(world, timeline, schema, residents) == typed::StateStatus::ok &&
        campaign.create(Persistence::capture(world, rng), config(), schema, policy, branch) == ok;
}

inline freight::Act operation(freight::Operation kind, U root = 0, U previous = 0) {
    freight::Act act;
    act.operation = kind;
    act.root = root;
    act.previous = previous;
    return act;
}

} // namespace logistics_fixture
