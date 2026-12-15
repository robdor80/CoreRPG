#include "fixtures/continuity_fixture.hpp"
#include "fixtures/production_fixture.hpp"

#include <gtest/gtest.h>

namespace {
using namespace continuity_fixture;
namespace product = production_fixture;
namespace economy = corerpg::production;
using enum economy::Outcome;

constexpr EntityId feed{15}, energy_account{16}, goods{17}, residue{18}, machine{19}, output{20};
constexpr EntityId craft_lead{21}, craft_partner{22};
constexpr std::array accounts{feed, energy_account, goods, residue, output};
constexpr std::array<U, 5> opening{10, 9, 0, 0, 0};
bool fail_material_allocation = false;
bool allocation_probe(const typed::CompositeValidation &check) {
    if (fail_material_allocation && check.transaction && check.transaction->effects.size() >= 2)
        throw std::bad_alloc{};
    return true;
}

typed::Profile inventory_profile(U upper = 100) {
    auto schema = product::accounts(profile(), upper);
    schema.composite_validator = allocation_probe;
    return schema;
}

Policy mill(bool limited = false) {
    auto p = training();
    p.production_manifest = {'P', 'R', 'O', 'D', 1};
    auto &methods = p.autonomy_rules->procedures;
    methods.push_back(product::automatic(5, machine, 2, {{feed, 4, true}, {goods, 2, false}}));
    methods.push_back(product::automatic(6, machine, 2,
        {{feed, 2, true}, {energy_account, 3, true}, {goods, 1, false, favorable}, {residue, 1, false}}, 3,
        {energy_account, 8, 8}));
    methods.push_back(product::automatic(7, machine, 2,
        {{feed, 2, true}, {energy_account, 2, true}, {residue, 1, false}}, 2, {energy_account, 8, 8}));
    methods.push_back(product::automatic(8, machine, 2, {{goods, 1, true}, {output, 1, false}},
        1, {}, economy::Operation::move));
    methods.push_back(product::automatic(9, machine, 2, {{feed, 1, true}, {goods, 1, false}},
        1, {}, economy::Operation::move));
    if (limited) methods[2].reorder_below = 2;
    p.select = [](const AgendaRequest &request, EntityId) noexcept -> std::optional<Selection> {
        const auto *effect = transfer(request);
        return Selection{{1}, effect && effect->action_kind == 1, true};
    };
    p.memory_rules->partition = [](const AgendaRequest &request, EntityId) noexcept {
        return transfer(request) ? Access::personal : Access{};
    };
    p.body_rules->enroll = [](const AgendaRequest &request, EntityId) noexcept -> body::Key {
        const auto *effect = transfer(request);
        return effect && effect->action_kind == 1;
    };
    p.body_rules->apply = [](const AgendaRecord &event, EntityId, body::Key, body::Effects &effects) noexcept {
        if (const auto *step = std::get_if<AgendaCommitmentStep>(&event.request.payload); step && step->batch())
            effects.entries[effects.count++] = {1, -3};
        return true;
    };
    p.propose = [](const Input &input, Proposal &proposal) noexcept {
        if (const auto *step = std::get_if<AgendaCommitmentStep>(&input.terminal.request.payload);
            step && step->batch()) {
            proposal.values[proposal.count++] = {{6}, 1};
            return true;
        }
        return outlook<Applicants::one>(input, proposal);
    };
    p.visible = [](const WorldState &, EntityId principal, EntityId owner, Purpose purpose) noexcept {
        return purpose == Purpose::self ? principal == owner
            : principal == reporter || principal == witness || (principal == learner && owner == goods);
    };
    return p;
}

void create(Campaign &world, const Policy &policy, U upper = 100, U out = 0) {
    WorldState w;
    Timeline timeline;
    RandomStreams rng{42};
    const std::array person_props{typed::InitialProperty{stock, amount(1000)}};
    const std::array feed_props{product::amount(10, product::mass)};
    const std::array energy_props{product::amount(9, product::energy)};
    const std::array goods_props{product::amount(0, product::pieces)};
    const std::array residue_props{product::amount(0, product::mass)};
    const std::array output_props{product::amount(out, product::pieces)};
    std::vector<typed::EntityEnrollment> people;
    for (U i = 1; i < feed.value(); ++i)
        people.push_back({w.create_entity(), person, typed::Lifecycle::active, person_props});
    people.push_back({w.create_entity(), product::feed_type, typed::Lifecycle::active, feed_props});
    people.push_back({w.create_entity(), product::energy_type, typed::Lifecycle::active, energy_props});
    people.push_back({w.create_entity(), product::goods_type, typed::Lifecycle::active, goods_props});
    people.push_back({w.create_entity(), product::residue_type, typed::Lifecycle::active, residue_props});
    people.push_back({w.create_entity(), person, typed::Lifecycle::active, person_props});
    people.push_back({w.create_entity(), product::goods_type, typed::Lifecycle::active, output_props});
    for (const auto seat : {craft_lead, craft_partner}) {
        const auto id = w.create_entity();
        ASSERT_EQ(id, seat);
        people.push_back({id, person, typed::Lifecycle::active, person_props});
    }
    for (auto actor : {helper, learner, stranger}) {
        for (auto account : accounts) (void)w.learn_fact(actor, FactKey{account});
        for (auto other : {helper, learner, stranger, reporter, witness})
            if (actor != other) (void)w.learn_fact(actor, FactKey{other});
    }
    const auto schema = inventory_profile(upper);
    ASSERT_EQ(typed::TypedState::activate(w, timeline, schema, people), typed::StateStatus::ok);
    ASSERT_EQ(world.create(Persistence::capture(w, rng), config(), schema, policy, branch), ok);
    AgendaRequest capacity;
    capacity.key = {1, AgendaClass::autonomous, 1};
    capacity.actor = witness;
    auto &op = capacity.payload.emplace<AgendaCommitmentStep>().operation;
    op = {CommitmentOperation::register_resource};
    op.resource = machine;
    op.quantity = 1;
    op.principal = 12;
    op.authority = 7;
    op.provenance = 90;
    ASSERT_EQ(world.schedule(capacity), completed);
    until(world, 1);
}

U demand(Campaign &world, U tick, std::uint32_t action, EntityId product = goods, EntityId actor = witness) {
    return queue(world, tick, actor,
        {Op::request_production, workshop_unit, product, machine, 0, 0, action, {tick, tick + 10}});
}

void balance(const Campaign &world, std::array<U, 5> expected) {
    for (std::size_t n = 0; n < accounts.size(); ++n) {
        const auto actual = world.stock(witness, accounts[n]);
        ASSERT_TRUE(actual);
        EXPECT_EQ(actual->remaining, expected[n]);
        EXPECT_EQ(actual->reserved, 0u);
    }
}

TEST(Production, AnalyticalBalanceCapacityPrivacyAndDurableExactRetry) {
    const auto p = mill(true);
    Campaign world;
    create(world, p);
    const auto id = demand(world, 2, 5);
    until(world, 3);
    const auto position = world.organizational_work(witness, id);
    ASSERT_TRUE(position);
    EXPECT_EQ(position->state, CommitmentState::active);
    EXPECT_EQ(world.stock(witness, feed)->remaining, 10u);
    EXPECT_EQ(world.stock(witness, feed)->available(), 6u);
    EXPECT_EQ(world.stock(witness, feed)->reserved, 4u);
    EXPECT_EQ(world.availability(machine)->reserved, 1u);
    EXPECT_FALSE(world.stock(outsider, feed));
    const auto inventory = world.inventory(witness, feed);
    ASSERT_TRUE(inventory);
    EXPECT_EQ(inventory->resource, "feed");
    EXPECT_EQ(inventory->unit, "mass.raw");
    EXPECT_EQ(inventory->capacity, 100u);
    const auto image = save(world);
    EXPECT_EQ(world.serialize_once(), image);
    auto scratch = image;
    EXPECT_EQ(world.serialize_once(&scratch), image);
    ASSERT_EQ(image.at(8), 15u);
    ASSERT_EQ(image.at(232), 12u);
    const auto schema = inventory_profile();
    Campaign copy;
    ASSERT_EQ(copy.restore(image, schema, p, branch, config().limits), ok);
    EXPECT_EQ(save(copy), image);
    EXPECT_EQ(copy.stock(witness, feed)->reserved, 4u);
    until(world, 8);
    for (U tick = 4; tick <= 8; ++tick) until(copy, tick, 1);
    EXPECT_EQ(save(copy), save(world));
    balance(world, {6, 9, 2, 0, 0});
    const auto closed = world.organizational_work(witness, id);
    ASSERT_TRUE(closed);
    EXPECT_EQ(closed->state, CommitmentState::completed);
    EXPECT_EQ(closed->held, 0u);
    const auto event = world.material_receipt(witness, closed->checkpoint);
    ASSERT_TRUE(event);
    EXPECT_EQ(event->receipt.state, on);
    EXPECT_EQ(event->receipt.revision_after - event->receipt.revision_before, 1u);
    auto independent = opening;
    for (const auto &line : event->batch.movements) {
        auto slot = std::ranges::find(accounts, line.stock) - accounts.begin();
        if (line.reservation) independent.at(slot) -= line.quantity;
        else independent.at(slot) += line.quantity;
    }
    balance(world, independent);
    EXPECT_FALSE(world.material_receipt(outsider, closed->checkpoint));
    EXPECT_EQ(world.organize(id, 2, witness, {Op::request_production, workshop_unit, goods, machine,
        0, 0, 5, {2, 12}}), no_change);
    const auto unnecessary = demand(world, 9, 5);
    until(world, 9);
    EXPECT_EQ(world.organization_result(witness, unnecessary), denied);
    auto corrupt = image;
    corrupt[corrupt.size() / 2] ^= 0x80;
    const auto before = save(copy);
    EXPECT_NE(copy.restore(corrupt, schema, p, branch, config().limits), ok);
    auto wrong_order = image;
    U core_size{};
    for (unsigned i = 0; i < 8; ++i) core_size |= U{image.at(24 + i)} << (8 * i);
    const auto first_pending_id = 224 + core_size;
    for (unsigned i = 0; i < 8; ++i)
        wrong_order.at(first_pending_id + i) = image.at(56 + i);
    std::uint32_t crc = 0xffffffffu;
    for (const auto byte : std::span{wrong_order}.first(wrong_order.size() - 4)) {
        crc ^= byte;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0x82f63b78u : 0u);
    }
    for (unsigned i = 0; i < 4; ++i)
        wrong_order.at(wrong_order.size() - 4 + i) = static_cast<std::uint8_t>(~crc >> (8 * i));
    EXPECT_EQ(copy.restore(wrong_order, schema, p, branch, config().limits), CampaignArchiveStatus::invalid_timeline);
    auto wrong = p;
    wrong.production_manifest.back()++;
    EXPECT_NE(copy.restore(image, schema, wrong, branch, config().limits), ok);
    EXPECT_EQ(save(copy), before);
}

TEST(Production, ConcurrentRequestsAndUnauthorizedOrder) {
    const auto p = mill();
    Campaign world;
    create(world, p);
    const auto first = demand(world, 2, 5);
    const auto second = demand(world, 2, 5);
    const auto false_order = world.last_agenda_id() + 1;
    EXPECT_EQ(world.organize(false_order, 3, outsider,
        {Op::authorize_production, workshop_unit, {}, {}, first, 0, 0, {3, 10}}, first), completed);
    until(world, 5);
    EXPECT_EQ(world.organization_result(outsider, false_order), denied);
    ASSERT_TRUE(world.organizational_work(witness, second));
    EXPECT_EQ(world.organizational_work(witness, first)->state, CommitmentState::completed);
    EXPECT_EQ(world.organizational_work(witness, second)->state, CommitmentState::accepted);
    EXPECT_EQ(world.organization_result(witness, second), on);
    until(world, 14);
    EXPECT_EQ(world.organizational_work(witness, second)->state, CommitmentState::expired);
    balance(world, {6, 9, 2, 0, 0});
}

TEST(Production, MultiInputFailureLeavesNoPrefixAndOppositeTrialsAreReviewed) {
    auto p = mill();
    Campaign world;
    create(world, p, 10, 10);
    const auto first = demand(world, 2, 6);
    until(world, 8);
    const auto failed = demand(world, 9, 7, residue);
    until(world, 14);
    const auto a = world.organizational_work(witness, first)->checkpoint;
    const auto b = world.organizational_work(witness, failed)->checkpoint;
    const auto good = queue(world, 15, witness, {Op::review_experiment, workshop_unit, {}, {}, a});
    const auto bad = queue(world, 15, witness, {Op::review_experiment, workshop_unit, {}, {}, b});
    const auto duplicate = queue(world, 15, witness, {Op::review_experiment, workshop_unit, {}, {}, b});
    until(world, 15);
    EXPECT_EQ(world.experiment_result(witness, good), favorable);
    EXPECT_EQ(world.experiment_result(witness, bad), unfavorable);
    EXPECT_FALSE(world.experiment_result(witness, duplicate));
    EXPECT_FALSE(world.experiment_result(outsider, good));
    balance(world, {6, 4, 1, 2, 10});

    demand(world, 16, 8, output);
    until(world, 18);
    EXPECT_EQ(world.stock(witness, goods)->remaining, 1u);
    EXPECT_EQ(world.stock(witness, goods)->reserved, 1u);
    EXPECT_EQ(world.stock(witness, output)->remaining, 10u);
    until(world, 30);
    balance(world, {6, 4, 1, 2, 10});
    demand(world, 31, 9);
    until(world, 45);
    balance(world, {6, 4, 1, 2, 10});
    const auto saved = save(world);
    ASSERT_EQ(world.restore(saved, inventory_profile(10), p, branch, config().limits), ok);
    EXPECT_EQ(save(world), saved);
    EXPECT_EQ(world.experiment_result(witness, bad), unfavorable);
}
TEST(Production, PatternAndInstallationLossPreserveThePendingDemand) {
    auto p = mill();
    p.autonomy_rules->procedures[2].pattern = outsider;
    Campaign world;
    create(world, p);
    const auto set_lifecycle = [&](EntityId id, typed::Lifecycle value) {
        const std::array<typed::EntityTarget, 2> targets{witness, id};
        const std::array<typed::CompositeEffect, 1> effects{typed::EditEntity{id,
            typed::TransitionLifecycle{value}}};
        const auto revision = world.revision();
        EXPECT_EQ(world.apply({1, campaign, revision + 100, 12, witness, 7, 105, revision, 2,
            targets, {}, effects}).status, typed::StateStatus::ok);
    };
    set_lifecycle(outsider, typed::Lifecycle::inactive);
    const auto missing_pattern = demand(world, 2, 5);
    until(world, 3);
    EXPECT_EQ(world.organization_result(witness, missing_pattern), on);
    EXPECT_FALSE(world.organizational_work(witness, missing_pattern));
    set_lifecycle(outsider, typed::Lifecycle::active);
    const auto retry = world.last_agenda_id() + 1;
    ASSERT_EQ(world.organize(retry, 4, witness,
        {Op::authorize_production, workshop_unit, {}, {}, missing_pattern, 0, 0, {4, 12}},
        missing_pattern), completed);
    until(world, 5);
    EXPECT_EQ(world.stock(witness, feed)->reserved, 4u);
    set_lifecycle(machine, typed::Lifecycle::inactive);
    until(world, 8);
    EXPECT_EQ(world.organizational_work(witness, missing_pattern)->state, CommitmentState::expired);
    balance(world, opening);
    set_lifecycle(machine, typed::Lifecycle::active);
    const auto restored = world.last_agenda_id() + 1;
    ASSERT_EQ(world.organize(restored, 9, witness,
        {Op::authorize_production, workshop_unit, {}, {}, missing_pattern, 0, 0, {9, 12}},
        missing_pattern), completed);
    until(world, 12);
    // The contractual window still controls the retry. Its end is exclusive.
    balance(world, opening);
}

TEST(Production, AllocationFailurePreservesStockAndResumesExactly) {
    const auto p = mill();
    Campaign world;
    create(world, p);
    const auto need = demand(world, 2, 5);
    until(world, 3);
    const auto initial = save(world);
    const auto revision = world.revision();
    fail_material_allocation = true;
    const auto failure = world.advance(5);
    fail_material_allocation = false;
    EXPECT_EQ(failure.status, allocation_failure);
    EXPECT_EQ(world.revision(), revision);
    EXPECT_EQ(world.stock(witness, feed)->remaining, 10u);
    EXPECT_EQ(world.stock(witness, feed)->reserved, 4u);
    const auto checkpoint = save(world);
    EXPECT_EQ(checkpoint, initial);
    Campaign copy;
    ASSERT_EQ(copy.restore(checkpoint, inventory_profile(), p, branch, config().limits), ok);
    until(copy, 8);
    until(world, 8);
    EXPECT_EQ(save(copy), save(world));
    EXPECT_EQ(world.organizational_work(witness, need)->state, CommitmentState::completed);
    balance(world, {6, 9, 2, 0, 0});
}

TEST(Production, ExplicitFormatMigrationAndUnauthorizedDirectEdits) {
    auto next = mill();
    auto old = next;
    old.production_manifest.clear();
    auto &procedures = old.autonomy_rules->procedures;
    std::erase_if(procedures, [](const auto &method) { return method.automated; });
    Campaign world;
    create(world, old);
    const auto image = save(world);
    ASSERT_EQ(image.at(8), 14u);
    Migration proof;
    ASSERT_EQ(world.enable_production(image, inventory_profile(), next, branch, proof, config().limits,
        nullptr, nullptr, &old), ok);
    EXPECT_EQ(proof.source, HistoryPersistence::hash(image));
    EXPECT_EQ(proof.target, HistoryPersistence::hash(save(world)));
    EXPECT_EQ(save(world).at(8), 15u);
    const std::array<typed::EntityTarget, 2> targets{witness, feed};
    const std::array<typed::CompositeEffect, 1> effects{typed::EditEntity{feed,
        typed::AdjustProperty{product::quantity, 1, true}}};
    const auto revision = world.revision();
    const auto result = world.apply({1, campaign, 700, 12, witness, 7, 105, revision, 2, targets, {}, effects});
    EXPECT_EQ(result.status, typed::StateStatus::read_only);
    EXPECT_EQ(world.revision(), revision);
    balance(world, opening);
    demand(world, 2, 5);
    until(world, 8);
    balance(world, {6, 9, 2, 0, 0});
}

TEST(Production, ManualWorkKeepsItsPrefixAndResumesWithReplacement) {
    auto p = mill();
    auto &rules = *p.organization_rules;
    rules.posts.push_back({craft_lead, workshop_unit, 0, 0, 0, 10, {learner, stranger}, {craft_partner}});
    rules.posts.push_back({craft_partner, workshop_unit, 0, 0, 0, 0, {helper}});
    auto &autonomy = *p.autonomy_rules;
    auto craft = autonomy.catalog.front();
    craft.action = 10;
    auto finish = craft;
    finish.action = 11;
    autonomy.catalog.insert(autonomy.catalog.end(), {craft, finish});
    ai::Procedure shaping{10, 12, 7, 110, ai::Contact::cooperation, 2, {}, reporter, {}, 0, 1, {}, 1};
    ai::Stage preparation;
    preparation.duration = 2;
    preparation.kind = 2;
    preparation.materials = {{feed, 4, true}, {goods, 2, false}};
    shaping.stages.push_back(preparation);
    ai::Stage firing;
    firing.duration = 3;
    firing.kind = 2;
    firing.materials = {{energy_account, 1, true}, {output, 1, false}};
    shaping.stages.push_back(firing);
    auto suffix = shaping;
    suffix.action = 11;
    suffix.provenance = 111;
    suffix.stages.erase(suffix.stages.begin());
    autonomy.procedures.insert(autonomy.procedures.end(), {shaping, suffix});
    Campaign world;
    create(world, p);
    {
        auto setup = gift(world.last_agenda_id() + 1, 2, 1, learner);
        ASSERT_EQ(world.schedule(setup), completed);
        setup = gift(world.last_agenda_id() + 1, 2, 1, stranger, false);
        ASSERT_EQ(world.schedule(setup), completed);
        setup = gift(world.last_agenda_id() + 1, 2, 1, witness, false);
        ASSERT_EQ(world.schedule(setup), completed);
    }
    AgendaRequest capacity;
    capacity.key = {2, AgendaClass::autonomous, world.last_agenda_id() + 1};
    capacity.actor = witness;
    auto &op = capacity.payload.emplace<AgendaCommitmentStep>().operation;
    op = {CommitmentOperation::register_resource};
    op.resource = reporter;
    op.quantity = 2;
    op.principal = 12;
    op.authority = 7;
    op.provenance = 90;
    ASSERT_EQ(world.schedule(capacity), completed);
    for (auto actor : {helper, learner})
        ASSERT_EQ(world.wake(actor, world.last_agenda_id() + 1, 3, DecisionTrigger::opportunity, 0, 10), completed);
    until(world, 3);
    const auto limited = world.decision_view(witness, witness);
    ASSERT_TRUE(limited);
    EXPECT_EQ(std::ranges::find(limited->options(), 10u, [](const auto &candidate) { return candidate.key.action; }),
        limited->options().end());
    for (auto actor : {helper, learner, stranger})
        queue(world, 4, witness, {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1});
    const auto appointment = queue(world, 4, witness, {Op::appoint, craft_lead, learner, {}, 0, 0, 0, {4, 25}});
    queue(world, 4, witness, {Op::appoint, craft_partner, helper, {}, 0, 0, 0, {4, 25}});
    queue(world, 4, witness, {Op::review, craft_lead, {}, {}, 0, 0, 0, {4, 25}});
    queue(world, 4, witness, {Op::review, craft_partner, {}, {}, 0, 0, 0, {4, 25}});
    const auto order = queue(world, 4, witness, {Op::order, craft_lead, learner, {}, 0, 0, 10, {4, 25}});
    until(world, 7);
    const auto first = world.organizational_work(witness, order);
    ASSERT_TRUE(first);
    ASSERT_EQ(first->cursor, 1u);
    EXPECT_EQ(world.stock(witness, feed)->remaining, 6u);
    EXPECT_EQ(world.stock(witness, goods)->remaining, 2u);
    EXPECT_EQ(world.stock(witness, energy_account)->reserved, 1u);
    ASSERT_EQ(world.withdraw(world.last_agenda_id() + 1, learner), completed);
    until(world, 11);
    balance(world, {6, 9, 2, 0, 0});
    EXPECT_EQ(world.organizational_work(witness, order)->state, CommitmentState::cancelled);
    queue(world, 12, witness, {Op::release, craft_lead, {}, {}, appointment});
    queue(world, 12, witness, {Op::appoint, craft_lead, stranger, {}, 0, 0, 0, {12, 25}});
    queue(world, 12, witness, {Op::review, craft_lead, {}, {}, 0, 0, 0, {12, 25}});
    for (auto actor : {helper, stranger})
        ASSERT_EQ(world.wake(actor, world.last_agenda_id() + 1, 12, DecisionTrigger::opportunity, 0, 11), completed);
    until(world, 12);
    const auto continuation = queue(world, 13, witness,
        {Op::resume_work, craft_lead, stranger, {}, order, 0, 11, {13, 25}});
    until(world, 14);
    const auto pending = world.organizational_work(witness, continuation);
    ASSERT_TRUE(pending);
    EXPECT_EQ(pending->participant, stranger);
    EXPECT_EQ(world.stock(witness, energy_account)->reserved, 1u);
    const auto image = save(world);
    ASSERT_EQ(world.restore(image, inventory_profile(), p, branch, config().limits), ok);
    until(world, 23);
    balance(world, {6, 8, 2, 0, 1});
    ASSERT_EQ(world.organizational_work(witness, continuation)->state, CommitmentState::completed);
}

} // namespace
