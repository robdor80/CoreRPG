#include "fixtures/continuity_fixture.hpp"
#include "fixtures/production_fixture.hpp"

#include <gtest/gtest.h>

namespace {
using namespace continuity_fixture;
namespace freight = corerpg::logistics;
namespace products = production_fixture;
using enum freight::Operation;

constexpr EntityId origin{15}, destination{16}, cargo{17}, alternate_cargo{18},
                   seller_money{19}, buyer_money{20}, second_source{21};
constexpr EntityId seller = reporter, buyer = witness, carrier = helper, substitute = learner;
constexpr EntityId market = workshop_unit;
constexpr EntityId individual_item = reserve_supervisor;

bool fail_commit = false;
bool route_open = true;
bool buyer_permission = true;

typed::Profile inventory_profile() {
    auto result = products::accounts(profile(), 100, true);
    result.composite_validator = [](const typed::CompositeValidation &) {
        if (fail_commit) throw std::bad_alloc{};
        return true;
    };
    return result;
}

Policy rules() {
    auto result = training();
    result.production_manifest = {'I', '4', 1};
    result.logistics_rules = freight::Rules{{'I', '5', 1},
        [](const WorldState &, EntityId principal, EntityId object, freight::Access access, U terms, U) noexcept {
            using enum freight::Access;
            if (principal != seller && principal != buyer && principal != carrier && principal != substitute) return false;
            if (principal == buyer && !buyer_permission && (access == debit || access == receive)) return false;
            if (access == inspect || access == dispatch || access == route) return true;
            if (access == loss) return principal == carrier && terms == 9;
            if (access == debit && (object == origin || object == second_source)) return principal == seller;
            if (access == debit && object == buyer_money) return principal == buyer;
            if (access == debit && object == seller_money) return principal == seller;
            return true;
        },
        [](const WorldState &, EntityId account) noexcept { return account == cargo || account == alternate_cargo; },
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

void setup(Campaign &campaign, const Policy &policy, U destination_stock = 0, U wallet = 8, U seller_wallet = 0,
           bool individual = false) {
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
        products::amount(10, products::pieces)};
    const std::array cargo_properties{products::custodian(carrier), initial[2]};
    const std::array alternate_properties{products::custodian(substitute), initial[3]};
    for (std::size_t i = 0; i < initial.size(); ++i) {
        const auto id = world.create_entity();
        std::span<const typed::InitialProperty> properties = std::span{initial}.subspan(i, 1);
        if (id == cargo) properties = cargo_properties;
        if (id == alternate_cargo) properties = alternate_properties;
        residents.push_back({id, id == seller_money || id == buyer_money ? products::energy_type : products::goods_type,
                             typed::Lifecycle::active, properties});
    }
    if (individual) ASSERT_EQ(world.place_entity(individual_item, origin), ContainmentChange::applied);
    const auto schema = inventory_profile();
    ASSERT_EQ(typed::TypedState::activate(world, timeline, schema, residents), typed::StateStatus::ok);
    ASSERT_EQ(campaign.create(Persistence::capture(world, rng), config(), schema, policy, branch), ok);
}

freight::Act operation(freight::Operation kind, U root = 0, U previous = 0) {
    freight::Act act;
    act.operation = kind;
    act.root = root;
    act.previous = previous;
    return act;
}

U plan(Campaign &campaign, U tick, EntityId actor, const freight::Act &act) {
    const auto id = campaign.last_agenda_id() + 1;
    EXPECT_EQ(campaign.provision(id, tick, actor, act), completed);
    return id;
}

U run(Campaign &campaign, U tick, EntityId actor, const freight::Act &act, TimedState expected = TimedState::accepted) {
    const auto id = plan(campaign, tick, actor, act);
    until(campaign, tick);
    EXPECT_EQ(campaign.logistics_result(actor, id), expected) << "act " << static_cast<int>(act.operation);
    return id;
}

freight::Act order(U root = 0) {
    auto act = operation(reserve, root);
    act.scope = market;
    act.terms = 1;
    act.peer = carrier;
    act.expires = 20;
    act.lines = {{origin, destination, cargo, 6}};
    act.route = {{enterprise, support_unit, 5}};
    return act;
}

TEST(Logistics, LinkedConsiderationIsAtomicPrivateAndIdempotent) {
    Campaign campaign;
    const auto policy = rules();
    setup(campaign, policy);
    auto terms = operation(offer);
    terms.scope = market;
    terms.peer = buyer;
    terms.expires = 17;
    terms.terms = 6;
    terms.lines = {{origin, destination, {}, 2}, {buyer_money, seller_money, {}, 3, true}};
    const auto sale = run(campaign, 1, seller, terms);
    EXPECT_EQ(campaign.supply_offers(buyer, market, destination).candidates, std::vector<U>{sale});
    EXPECT_TRUE(campaign.supply_offers(outsider, market, destination).candidates.empty());
    EXPECT_FALSE(campaign.logistics_progress(outsider, sale));
    auto approve = operation(accept, sale, sale);
    approve.terms = terms.terms;
    const auto approval = run(campaign, 2, buyer, approve);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 0u);
    auto finish = operation(settle, sale, approval);
    finish.terms = terms.terms;
    buyer_permission = false;
    run(campaign, 3, seller, finish, TimedState::rejected);
    buyer_permission = true;
    EXPECT_EQ(campaign.stock(seller, origin)->remaining, 10u);
    EXPECT_EQ(campaign.stock(buyer, buyer_money)->remaining, 8u);
    const auto id = plan(campaign, 4, seller, finish);
    const auto before = campaign.serialize_once();
    fail_commit = true;
    const auto limited = campaign.advance(4);
    fail_commit = false;
    EXPECT_EQ(limited.status, TimelineStatus::allocation_failure);
    EXPECT_EQ(campaign.serialize_once(), before);
    until(campaign, 4);
    EXPECT_EQ(campaign.logistics_result(buyer, id), TimedState::accepted);
    const auto receipt = campaign.logistics_receipt(buyer, id);
    ASSERT_TRUE(receipt);
    EXPECT_EQ(receipt->act.root, sale);
    EXPECT_EQ(receipt->receipt.revision_after - receipt->receipt.revision_before, 1u);
    EXPECT_FALSE(campaign.logistics_receipt(outsider, id));
    EXPECT_EQ(campaign.stock(seller, origin)->remaining, 8u);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 2u);
    EXPECT_EQ(campaign.stock(seller, seller_money)->remaining, 3u);
    EXPECT_EQ(campaign.stock(buyer, buyer_money)->remaining, 5u);
    EXPECT_EQ(campaign.provision(id, 4, seller, finish), no_change);
    run(campaign, 5, seller, finish, TimedState::rejected);
    const auto image = campaign.serialize_once();
    Campaign restored;
    EXPECT_EQ(restored.restore(image, inventory_profile(), policy, branch, config().limits), ok);
    EXPECT_EQ(restored.serialize_once(), image);
}

TEST(Logistics, ReceptionReservationAndPartialDeliverySurviveRestore) {
    const auto policy = rules();
    Campaign campaign;
    setup(campaign, policy, 94);
    auto request = operation(need);
    request.scope = market;
    request.account = destination;
    request.quantity = 8;
    request.terms = 1;
    const auto demand = run(campaign, 1, buyer, request);
    const auto shipment = run(campaign, 2, seller, order(demand));
    EXPECT_EQ(campaign.stock(seller, origin)->available(), 4u);
    auto competing = order();
    competing.lines = {{second_source, destination, alternate_cargo, 1}};
    run(campaign, 3, seller, competing, TimedState::rejected);
    auto terms = operation(offer);
    terms.scope = market;
    terms.peer = buyer;
    terms.expires = 20;
    terms.terms = 1;
    terms.lines = {{second_source, destination, {}, 1}};
    const auto quote = run(campaign, 3, seller, terms);
    auto agreement = operation(accept, quote, quote);
    agreement.terms = 1;
    const auto accepted = run(campaign, 3, buyer, agreement);
    auto liquidate = operation(settle, quote, accepted);
    liquidate.terms = 1;
    run(campaign, 3, buyer, liquidate, TimedState::rejected);
    const auto loaded = run(campaign, 4, carrier, operation(load, shipment, shipment));
    EXPECT_EQ(campaign.stock(seller, origin)->remaining, 4u);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 94u);
    EXPECT_FALSE(campaign.stock(buyer, cargo));
    EXPECT_TRUE(campaign.logistics_progress(buyer, demand));
    EXPECT_EQ(campaign.logistics_progress(carrier, shipment)->cargo, std::vector<U>{6});
    const auto image = campaign.serialize_once();
    EXPECT_EQ(image, campaign.capture().serialize());
    ASSERT_EQ(image.at(8), 16);
    Campaign reloaded;
    ASSERT_EQ(reloaded.restore(image, inventory_profile(), policy, branch, config().limits), ok);
    auto corrupted = image;
    U core_size{};
    for (unsigned i = 0; i < 8; ++i) core_size |= U{image.at(24 + i)} << (8 * i);
    const auto first_pending = 224 + core_size;
    ASSERT_EQ(corrupted.at(first_pending + 25), 9u);
    corrupted.at(first_pending + 28 + 78) = 255; // Route count in the tag-9 payload.
    std::uint32_t crc = 0xffffffffu;
    for (const auto byte : std::span{corrupted}.first(corrupted.size() - 4)) {
        crc ^= byte;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0x82f63b78u : 0u);
    }
    for (unsigned i = 0; i < 4; ++i)
        corrupted.at(corrupted.size() - 4 + i) = static_cast<std::uint8_t>(~crc >> (8 * i));
    EXPECT_EQ(reloaded.restore(corrupted, inventory_profile(), policy, branch, config().limits),
              CampaignArchiveStatus::invalid_timeline);
    EXPECT_EQ(reloaded.serialize_once(), image);
    until(campaign, 9);
    until(reloaded, 9, 1);
    EXPECT_EQ(campaign.serialize_once(), reloaded.serialize_once());
    const auto arrived = campaign.logistics_progress(carrier, shipment);
    ASSERT_TRUE(arrived);
    ASSERT_NE(arrived->latest, loaded);
    EXPECT_EQ(arrived->location, support_unit);
    auto delivery = operation(receive, shipment, arrived->latest);
    delivery.lines = {{cargo, destination, {}, 2}};
    const auto receipt = run(campaign, 10, carrier, delivery);
    const auto partial = campaign.serialize_once();
    ASSERT_EQ(reloaded.restore(partial, inventory_profile(), policy, branch, config().limits), ok);
    EXPECT_EQ(reloaded.stock(buyer, destination)->remaining, 96u);
    EXPECT_EQ(reloaded.logistics_progress(buyer, demand)->outstanding, 6u);
    EXPECT_EQ(reloaded.logistics_progress(carrier, shipment)->cargo, std::vector<U>{4});
    EXPECT_EQ(reloaded.provision(receipt, 10, carrier, delivery), no_change);
    delivery.previous = receipt;
    delivery.lines.front().quantity = 4;
    run(reloaded, 11, carrier, delivery);
    EXPECT_EQ(reloaded.stock(buyer, destination)->remaining, 100u);
    EXPECT_EQ(reloaded.logistics_progress(buyer, demand)->outstanding, 2u);
}

TEST(Logistics, RouteFailurePreservesCargoAndMigratesFromTime15) {
    const auto policy = rules();
    auto historical = policy;
    historical.logistics_rules.reset();
    Campaign campaign;
    setup(campaign, historical);
    const auto before = campaign.serialize_once();
    ASSERT_EQ(before.at(8), 15);
    Migration migration;
    ASSERT_EQ(campaign.enable_logistics(before, inventory_profile(), policy, branch, migration, config().limits), ok);
    const auto shipment = run(campaign, 1, seller, order());
    run(campaign, 2, carrier, operation(load, shipment, shipment));
    route_open = false;
    until(campaign, 7);
    route_open = true;
    auto image = campaign.serialize_once();
    Campaign restored;
    ASSERT_EQ(restored.restore(image, inventory_profile(), policy, branch, config().limits), ok);
    auto state = restored.logistics_progress(carrier, shipment);
    ASSERT_TRUE(state);
    EXPECT_EQ(state->state, freight::State::paused);
    EXPECT_EQ(state->cargo, std::vector<U>{6});
    auto relay = operation(handoff, shipment, state->latest);
    relay.peer = substitute;
    const auto handoff = run(restored, 8, seller, relay);
    EXPECT_EQ(restored.logistics_progress(carrier, shipment)->custodian, carrier);
    run(restored, 9, substitute, operation(resume, shipment, handoff));
    until(restored, 10);
    state = restored.logistics_progress(substitute, shipment);
    ASSERT_TRUE(state);
    auto custody = operation(transfer_custody, shipment, state->latest);
    custody.peer = substitute;
    custody.lines = {{cargo, alternate_cargo, {}, 6}};
    const auto transfer = run(restored, 11, substitute, custody);
    EXPECT_EQ(restored.logistics_progress(substitute, shipment)->custodian, substitute);
    const auto loaded = restored.logistics_progress(substitute, shipment);
    ASSERT_TRUE(loaded);
    EXPECT_EQ(loaded->latest, transfer);
    image = restored.serialize_once();
    ASSERT_EQ(campaign.restore(image, inventory_profile(), policy, branch, config().limits), ok);
    EXPECT_EQ(campaign.serialize_once(), image);
    EXPECT_EQ(campaign.restore(image, inventory_profile(), historical, branch, config().limits), CampaignArchiveStatus::profile_incompatible);
    EXPECT_EQ(campaign.serialize_once(), image);
}

TEST(Logistics, LocalPagesAreOrderedAndRestockDoesNotDuplicateOpenDemand) {
    Campaign campaign;
    const auto policy = rules();
    setup(campaign, policy);
    auto terms = operation(offer);
    terms.scope = market;
    terms.peer = buyer;
    terms.expires = 50;
    terms.terms = 1;
    terms.lines = {{origin, destination, {}, 1}};
    for (U index = 0; index < 35; ++index) {
        terms.priority = static_cast<std::uint32_t>(index / 2);
        terms.quantity = index % 2;
        (void)plan(campaign, 1, seller, terms);
    }
    until(campaign, 1);
    const auto page = campaign.supply_offers(buyer, market, destination);
    ASSERT_EQ(page.candidates.size(), 32u);
    EXPECT_EQ(page.candidates.front(), 35u);
    ASSERT_NE(page.after, 0u);
    const auto remainder = campaign.supply_offers(buyer, market, destination, page.after);
    EXPECT_EQ(remainder.candidates, (std::vector<U>{4, 1, 2}));
    EXPECT_EQ(remainder.after, 0u);
    EXPECT_TRUE(campaign.supply_offers(outsider, market, destination, page.after).candidates.empty());

    auto stock_goal = operation(replenish);
    stock_goal.scope = market;
    stock_goal.account = destination;
    stock_goal.terms = 1;
    stock_goal.quantity = 8;
    const auto shortage = plan(campaign, 2, buyer, stock_goal);
    const auto repeat = plan(campaign, 2, buyer, stock_goal);
    until(campaign, 2);
    EXPECT_EQ(campaign.logistics_result(buyer, shortage), TimedState::accepted);
    EXPECT_EQ(campaign.logistics_result(buyer, repeat), TimedState::rejected);
    EXPECT_EQ(campaign.logistics_progress(buyer, shortage)->outstanding, 8u);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 0u);
    const auto image = campaign.serialize_once();
    ASSERT_EQ(campaign.restore(image, inventory_profile(), policy, branch, config().limits), ok);
    EXPECT_EQ(campaign.logistics_progress(buyer, shortage)->outstanding, 8u);
    auto acceptance = operation(accept, page.candidates.front(), page.candidates.front());
    acceptance.terms = 1;
    const auto accepted = run(campaign, 3, buyer, acceptance);
    auto fulfil = operation(settle, acceptance.root, accepted);
    fulfil.terms = 1;
    fulfil.prerequisite = shortage;
    run(campaign, 4, buyer, fulfil);
    EXPECT_EQ(campaign.logistics_progress(buyer, shortage)->outstanding, 7u);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 1u);
}

TEST(Logistics, IncompatibleResourcesAndCyclicAgendaEdgesAreRejected) {
    Campaign campaign;
    setup(campaign, rules());
    auto terms = operation(offer);
    terms.scope = market;
    terms.peer = buyer;
    terms.expires = 10;
    terms.terms = 1;
    terms.lines = {{origin, buyer_money, {}, 1}};
    run(campaign, 1, seller, terms, TimedState::rejected);
    const auto id = campaign.last_agenda_id() + 1;
    auto cycle = operation(dependency);
    cycle.prerequisite = id;
    cycle.scope = market;
    cycle.terms = 1;
    EXPECT_EQ(campaign.provision(id, 2, seller, cycle), TimelineStatus::invalid_request);
    EXPECT_EQ(campaign.last_agenda_id(), id - 1);
}

TEST(Logistics, EscrowReleasesGoodsOnlyWhenTheCounterpartyPays) {
    Campaign campaign;
    const auto policy = rules();
    setup(campaign, policy, 90);
    auto terms = operation(offer);
    terms.scope = market;
    terms.peer = buyer;
    terms.expires = 24;
    terms.terms = 6;
    terms.lines = {{origin, destination, {}, 6}, {buyer_money, seller_money, {}, 3, true}};
    const auto sale = run(campaign, 1, seller, terms);
    auto agreement = operation(accept, sale, sale);
    agreement.terms = terms.terms;
    const auto approval = run(campaign, 2, buyer, agreement);
    auto ship = order();
    ship.prerequisite = approval;
    const auto shipment = run(campaign, 3, seller, ship);
    run(campaign, 4, carrier, operation(load, shipment, shipment));
    until(campaign, 9);
    const auto arrival = campaign.logistics_progress(carrier, shipment);
    ASSERT_TRUE(arrival);
    auto unload = operation(receive, shipment, arrival->latest);
    unload.lines = {{cargo, destination, {}, 6}};
    run(campaign, 10, carrier, unload, TimedState::rejected);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 90u);
    EXPECT_EQ(campaign.stock(buyer, buyer_money)->remaining, 8u);

    auto unlinked = operation(settle, sale, approval);
    unlinked.terms = terms.terms;
    run(campaign, 11, seller, unlinked, TimedState::rejected);
    auto settle_linked = unlinked;
    settle_linked.prerequisite = shipment;
    run(campaign, 12, seller, settle_linked);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 96u);
    EXPECT_EQ(campaign.stock(buyer, buyer_money)->remaining, 5u);
    EXPECT_EQ(campaign.logistics_progress(carrier, shipment)->state, freight::State::closed);
    const auto image = campaign.serialize_once();
    ASSERT_EQ(campaign.restore(image, inventory_profile(), policy, branch, config().limits), ok);
    EXPECT_EQ(campaign.serialize_once(), image);
}

TEST(Logistics, IndividualGoodsKeepTheirIdentityThroughTransitAndRestore) {
    Campaign campaign;
    const auto policy = rules();
    setup(campaign, policy, 0, 0, 0, true);
    auto ship = order();
    ship.lines.front().quantity = 1;
    ship.lines.front().asset = individual_item;
    const auto shipment = run(campaign, 1, seller, ship);
    auto duplicate = ship;
    duplicate.lines.front().cargo = alternate_cargo;
    run(campaign, 2, seller, duplicate, TimedState::rejected);
    run(campaign, 3, carrier, operation(load, shipment, shipment));
    auto image = campaign.serialize_once();
    ASSERT_EQ(campaign.restore(image, inventory_profile(), policy, branch, config().limits), ok);
    until(campaign, 8);
    const auto arrival = campaign.logistics_progress(carrier, shipment);
    ASSERT_TRUE(arrival);
    auto unload = operation(receive, shipment, arrival->latest);
    unload.lines = {{cargo, destination, {}, 1, false, individual_item}};
    run(campaign, 9, carrier, unload);
    image = campaign.serialize_once();
    ASSERT_EQ(campaign.restore(image, inventory_profile(), policy, branch, config().limits), ok);
    EXPECT_EQ(campaign.stock(seller, origin)->remaining, 9u);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 1u);
}

TEST(Logistics, I4CannotUseReceivingCapacityAndCanSupplyAnAutomatedChain) {
    Campaign campaign;
    auto policy = rules();
    const auto machine = candidate;
    auto &procedures = policy.autonomy_rules->procedures;
    procedures.push_back(products::automatic(5, machine, 2, {{destination, 1, false}}, 2, {}, production::Operation::source));
    procedures.push_back(products::automatic(6, machine, 2, {{origin, 4, true}, {second_source, 2, false}}));
    setup(campaign, policy, 94);
    AgendaRequest registration;
    registration.key = {1, AgendaClass::autonomous, campaign.last_agenda_id() + 1};
    registration.actor = buyer;
    auto &capacity = registration.payload.emplace<AgendaCommitmentStep>().operation;
    capacity.operation = CommitmentOperation::register_resource;
    capacity.resource = machine;
    capacity.quantity = 1;
    capacity.principal = 12;
    capacity.authority = 7;
    capacity.provenance = 90;
    ASSERT_EQ(campaign.schedule(registration), completed);
    const auto competing = run(campaign, 2, seller, order());
    const auto production = queue(campaign, 3, buyer,
        {Op::request_production, market, destination, machine, 0, 0, 5, {3, 10}});
    until(campaign, 9);
    const auto rejected_job = campaign.organizational_work(buyer, production);
    ASSERT_TRUE(rejected_job);
    EXPECT_NE(rejected_job->state, CommitmentState::completed);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 94u);
    run(campaign, 10, seller, operation(revoke, competing, competing));

    auto request = operation(need);
    request.scope = market;
    request.account = destination;
    request.quantity = 2;
    request.terms = 1;
    const auto missing = run(campaign, 11, buyer, request);
    const auto manufacture = queue(campaign, 12, buyer,
        {Op::request_production, market, second_source, machine, 0, 0, 6, {12, 19}});
    until(campaign, 19);
    const auto job = campaign.organizational_work(buyer, manufacture);
    ASSERT_TRUE(job);
    ASSERT_EQ(job->state, CommitmentState::completed);
    EXPECT_EQ(campaign.stock(seller, origin)->remaining, 6u);
    EXPECT_EQ(campaign.stock(seller, second_source)->remaining, 12u);
    auto ship = order(missing);
    ship.expires = 35;
    ship.prerequisite = job->checkpoint;
    ship.lines = {{second_source, destination, cargo, 2}};
    const auto shipment = run(campaign, 20, seller, ship);
    run(campaign, 21, carrier, operation(load, shipment, shipment));
    until(campaign, 26);
    const auto arrival = campaign.logistics_progress(carrier, shipment);
    ASSERT_TRUE(arrival);
    auto unload = operation(receive, shipment, arrival->latest);
    unload.lines = {{cargo, destination, {}, 2}};
    const auto receipt = run(campaign, 27, carrier, unload);
    auto use = operation(consume, missing, receipt);
    use.lines = {{destination, {}, {}, 2}};
    run(campaign, 28, buyer, use);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 94u);
    EXPECT_EQ(campaign.stock(seller, second_source)->remaining, 10u);
    const auto image = campaign.serialize_once();
    ASSERT_EQ(campaign.restore(image, inventory_profile(), policy, branch, config().limits), ok);
    EXPECT_EQ(campaign.serialize_once(), image);
}

TEST(Logistics, RejectedRemainderCanReturnWithoutReversingTheDeliveredPrefix) {
    Campaign campaign;
    const auto policy = rules();
    setup(campaign, policy);
    const auto shipment = run(campaign, 1, seller, order());
    run(campaign, 2, carrier, operation(load, shipment, shipment));
    until(campaign, 7);
    const auto arrival = campaign.logistics_progress(carrier, shipment);
    ASSERT_TRUE(arrival);
    auto unload = operation(receive, shipment, arrival->latest);
    unload.lines = {{cargo, destination, {}, 2}};
    const auto partial = run(campaign, 8, carrier, unload);
    const auto denied = run(campaign, 9, buyer, operation(reject_cargo, shipment, partial));
    auto redirect = operation(reroute, shipment, denied);
    redirect.lines = {{cargo, origin, {}, 4}};
    redirect.route = {{support_unit, enterprise, 5}};
    run(campaign, 10, carrier, redirect);
    const auto underway = campaign.serialize_once();
    ASSERT_EQ(campaign.restore(underway, inventory_profile(), policy, branch, config().limits), ok);
    until(campaign, 15);
    const auto returned = campaign.logistics_progress(carrier, shipment);
    ASSERT_TRUE(returned);
    unload.previous = returned->latest;
    unload.lines = {{cargo, origin, {}, 4}};
    run(campaign, 16, carrier, unload);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 2u);
    EXPECT_EQ(campaign.stock(seller, origin)->remaining, 8u);
}

TEST(Logistics, DeteriorationCreditsOnlyTheAuthorizedByproductAtArrival) {
    Campaign campaign;
    const auto policy = rules();
    setup(campaign, policy);
    const auto shipment = run(campaign, 1, seller, order());
    run(campaign, 2, carrier, operation(load, shipment, shipment));
    until(campaign, 7);
    const auto arrival = campaign.logistics_progress(carrier, shipment);
    ASSERT_TRUE(arrival);
    auto damaged = operation(loss, shipment, arrival->latest);
    damaged.lines = {{cargo, seller_money, {}, 2}};
    damaged.quantity = 1;
    damaged.terms = 99;
    run(campaign, 8, carrier, damaged, TimedState::rejected);
    EXPECT_EQ(campaign.logistics_progress(carrier, shipment)->cargo, std::vector<U>{6});
    damaged.terms = 9;
    run(campaign, 9, carrier, damaged);
    EXPECT_EQ(campaign.logistics_progress(carrier, shipment)->cargo, std::vector<U>{4});
    EXPECT_EQ(campaign.stock(seller, seller_money)->remaining, 1u);
    const auto image = campaign.serialize_once();
    ASSERT_EQ(campaign.restore(image, inventory_profile(), policy, branch, config().limits), ok);
    EXPECT_EQ(campaign.serialize_once(), image);
}
} // namespace
