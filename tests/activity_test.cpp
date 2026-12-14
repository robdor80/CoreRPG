#include "fixtures/activity_fixture.hpp"
#include "../src/psychology_internal.hpp"
#include <gtest/gtest.h>

namespace {
using namespace activity_fixture;

// Independent material oracle reads the underlying typed archive, never
// the procedure status or its reservation ledger.
std::array<U, 3> balances(const Campaign &c) {
    psych::detail::Root decoded;
    const auto image = save(c);
    (void)decoded.decode(image, profile(), config().limits, nullptr, nullptr);
    const auto quantity = [&](EntityId actor) {
        const auto value = typed::TypedState::property(decoded.world, actor, stock);
        return std::get<typed::UnsignedValue>(std::get<typed::ScalarValue>(value.value.value())).amount.value();
    };
    return {quantity(helper), quantity(learner), quantity(stranger)};
}

TEST(Activity, UDA08Workshop) {
    const auto p = workshop();
    Campaign c;
    prepare(c, p);
    for (auto actor : pair) {
        ASSERT_TRUE(c.intention(actor, actor));
        EXPECT_EQ(c.intention(actor, actor)->key.action, 1u);
    }
    EXPECT_EQ(balances(c), (std::array<U, 3>{999, 1001, 1000}));
    const auto first = c.last_agenda_id() + 1;
    start(c);
    EXPECT_EQ(c.undertake(first, learner, pair), no_change);
    EXPECT_EQ(c.undertake(first + 20, learner, pair), authorization_required);
    ASSERT_EQ(c.advance(5).status, completed);
    ASSERT_TRUE(c.activity(learner, learner));
    EXPECT_EQ(c.activity(learner, learner)->state, CommitmentState::active);
    EXPECT_FALSE(c.location(learner, learner));
    EXPECT_EQ(c.availability(witness)->available(), 0u);
    const auto pending = save(c);
    auto shared = c.capture();
    auto once = shared;
    EXPECT_EQ(std::move(once).serialize_once(), pending);
    EXPECT_EQ(shared.serialize(), pending);
    EXPECT_EQ(c.capture().serialize_once(), pending);
    Bytes buffer(127, 0xee);
    buffer = c.capture().serialize_once(&buffer);
    EXPECT_EQ(buffer, pending);
    const auto capacity = buffer.capacity();
    buffer = c.capture().serialize_once(&buffer);
    EXPECT_EQ(buffer.capacity(), capacity);
    EXPECT_EQ(buffer, pending);
    ASSERT_FALSE(pending.empty());
    Campaign copy;
    ASSERT_EQ(copy.restore(pending, profile(), p, branch, config().limits), ok);
    ASSERT_EQ(copy.advance(6).status, completed);
    EXPECT_EQ(copy.location(learner, learner), witness);
    EXPECT_FALSE(copy.location(helper, learner));
    ASSERT_EQ(copy.advance(8).status, completed);
    EXPECT_EQ(copy.availability(helper)->remaining, 1u);
    EXPECT_EQ(copy.activity(helper, helper)->cursor, 2u);
    EXPECT_EQ(balances(copy), (std::array<U, 3>{998, 1002, 1000}));
    ASSERT_EQ(copy.advance(12).status, completed);
    ASSERT_EQ(c.advance(12).status, completed);
    EXPECT_EQ(save(copy), save(c));
    EXPECT_EQ(c.availability(witness)->available(), 2u);
    EXPECT_EQ(c.availability(stranger)->available(), 1u);
    EXPECT_EQ(c.activity(learner, learner)->confirmed_ticks, 7u);
    EXPECT_EQ(balances(c), (std::array<U, 3>{998, 1001, 1001}));
    EXPECT_EQ(c.activity(learner, learner)->state, CommitmentState::completed);
    for (auto actor : pair) {
        const auto next = c.intention(actor, actor);
        ASSERT_TRUE(next);
        EXPECT_EQ(next->key.action, 2u);
        EXPECT_EQ(c.decision_view(actor, actor)->candidates[1].signals[experience], 1);
    }
    EXPECT_FALSE(c.recall(stranger, learner));
    EXPECT_EQ(opinion(c, learner, 1).value, 7);
    EXPECT_EQ(c.inspect(helper, learner)->values[0].effective(), 4);
}

TEST(Activity, InvitationsNeedAnIndependentDecisionAndCanBeWithdrawn) {
    for (auto contact : {ai::Contact::invitation, ai::Contact::request, ai::Contact::conversation}) {
        for (auto mode : {0, 1, 2}) {
            auto policy = workshop(mode != 0);
            policy.autonomy_rules->procedures[0].contact = contact;
            Campaign c;
            prepare(c, policy);
            const auto id = c.last_agenda_id() + 1;
            ASSERT_EQ(c.invite(id, learner, helper), completed);
            EXPECT_EQ(c.invite(id, learner, helper), no_change);
            EXPECT_FALSE(c.activity(learner, learner));
            const auto offered = save(c);
            ASSERT_EQ(c.restore(offered, profile(), policy, branch, config().limits), ok);
            ASSERT_EQ(c.advance(4).status, completed);
            if (mode == 1) ASSERT_EQ(c.withdraw(c.last_agenda_id() + 1, helper), completed);
            ASSERT_EQ(c.advance(13).status, completed);
            const auto result = c.activity(learner, learner);
            if (mode == 2) {
                ASSERT_TRUE(result);
                EXPECT_EQ(result->state, CommitmentState::completed);
                ASSERT_TRUE(c.intention(learner, learner));
                EXPECT_EQ(c.intention(learner, learner)->key.action, 2u);
            } else {
                EXPECT_FALSE(result);
                EXPECT_EQ(c.usage().episodes, 2u);
            }
            EXPECT_EQ(c.availability(witness)->available(), 2u);
        }
    }
}

TEST(Activity, RejectionBeforeAdmissionIsInert) {
    for (int i = 0; i < 4; ++i) {
        Campaign c;
        prepare(c, workshop(i != 0), i == 1 ? 1 : 2, i != 2);
        if (i == 3) {
            ASSERT_EQ(c.wake(helper, c.last_agenda_id() + 1, 4, DecisionTrigger::opportunity, 0, 2), completed);
            ASSERT_EQ(c.advance(4).status, completed);
        }
        const auto prior = save(c);
        EXPECT_EQ(c.undertake(c.last_agenda_id() + 1, learner, pair), authorization_required);
        EXPECT_EQ(save(c), prior);
    }
}

TEST(Activity, InterruptionAndRevocationPreserveOnlyTheEarnedPrefix) {
    for (U cut : {5, 8, 0}) {
        Campaign c;
        prepare(c, workshop(true, cut ? UINT64_MAX : 6));
        start(c);
        if (cut) {
            ASSERT_EQ(c.advance(cut).status, completed);
            ASSERT_EQ(c.withdraw(c.last_agenda_id() + 1, helper), completed);
        }
        ASSERT_EQ(c.advance(12).status, completed);
        EXPECT_EQ(c.availability(helper)->remaining, cut == 8 ? 1u : 2u);
        EXPECT_EQ(c.availability(witness)->reserved, 0u);
        EXPECT_EQ(c.location(learner, learner), cut == 8 ? witness : reporter);
        EXPECT_EQ(c.inspect(helper, learner)->values[0].effective(), cut == 8 ? 4 : 1);
        ASSERT_TRUE(c.intention(learner, learner));
        EXPECT_EQ(c.intention(learner, learner)->key.action, 1u);
    }
}

TEST(Activity, SameWorkshopDifferentAccessChangesOnlyLaterRanking) {
    for (bool sees : {true, false, true}) {
        auto p = workshop();
        if (!sees) p.autonomy_rules->catalog[1].memory_access = Access::restricted;
        Campaign c;
        prepare(c, p);
        start(c);
        ASSERT_EQ(c.advance(12).status, completed);
        const auto activity = c.activity(learner, learner);
        ASSERT_TRUE(activity);
        EXPECT_EQ(activity->state, CommitmentState::completed);
        EXPECT_EQ(c.availability(helper)->remaining, 1u);
        auto learned = c.inspect(helper, learner);
        ASSERT_TRUE(learned);
        EXPECT_EQ(learned->values[4].effective(), 5);
        EXPECT_EQ(learned->values[5].effective(), 10);
        EXPECT_EQ(c.inspect(helper, helper)->values[5].effective(), 7);
        memory::Search observation;
        observation.kind = 4;
        const auto private_record = c.recall(learner, learner, observation);
        ASSERT_TRUE(private_record);
        EXPECT_EQ(private_record->items.size(), 1u);
        EXPECT_FALSE(c.recall(stranger, learner, observation));
        auto next = c.intention(learner, learner);
        ASSERT_TRUE(next);
        EXPECT_EQ(next->key.action, sees ? 2u : 1u);
    }
}

TEST(Activity, InsufficientStockCannotAccreditAStage) {
    auto p = workshop();
    p.autonomy_rules->procedures[0].stages[0].amount = 1001;
    Campaign c;
    prepare(c, p, 2, true, 2000);
    start(c);
    ASSERT_EQ(c.advance(12).status, completed);
    EXPECT_EQ(c.availability(helper)->remaining, 2000u);
    EXPECT_EQ(balances(c), (std::array<U, 3>{999, 1001, 1000}));
    EXPECT_EQ(c.availability(helper)->reserved, 0u);
    EXPECT_EQ(c.activity(learner, learner)->cursor, 1u);
    EXPECT_EQ(c.inspect(helper, learner)->values[5].effective(), 6);
    EXPECT_EQ(c.usage().episodes, 2u);
}

TEST(Activity, BoundedPollingDeferredAckAndCorruptRecovery) {
    Campaign c, reference;
    const auto p = workshop();
    for (auto *w : {&c, &reference}) {
        prepare(*w, p);
        start(*w);
    }
    ASSERT_EQ(reference.advance(12).status, completed);
    ASSERT_EQ(c.advance(7).status, completed);
    ASSERT_TRUE(c.advance(8, {1, 64, 64}).more);
    const auto delivery = c.pending();
    ASSERT_TRUE(delivery);
    ASSERT_EQ(c.receive(*delivery, c.revision(), true).status, completed);
    const auto prefix = save(c);
    ASSERT_FALSE(prefix.empty());
    auto broken = prefix;
    broken[broken.size() / 2] ^= 1;
    EXPECT_NE(c.restore(broken, profile(), p, branch, config().limits), ok);
    EXPECT_EQ(save(c), prefix);
    auto incompatible = p;
    ++incompatible.autonomy_rules->procedures.front().stages.front().duration;
    EXPECT_NE(c.restore(prefix, profile(), incompatible, branch, config().limits), ok);
    ASSERT_EQ(c.restore(prefix, profile(), p, branch, config().limits), ok);
    EXPECT_EQ(c.receive(*delivery, 0).status, no_change);
    EXPECT_EQ(c.receive(*delivery, 0).status, no_change);
    for (int i = 0; i < 80; ++i) {
        const auto result = c.advance(12, {1, 64, 64});
        if (!result.more) break;
        ASSERT_EQ(result.status, action_limit);
    }
    EXPECT_EQ(save(c), save(reference));
}

TEST(Activity, SoloRecoveryContendsForOnePlaceAndReplans) {
    auto p = workshop();
    auto &rules = *p.autonomy_rules;
    rules.initial_site = [](EntityId) noexcept { return witness; };
    rules.catalog.resize(1);
    rules.catalog[0].end = 12;
    rules.procedures = {{1, 12, 7, 15, ai::Contact::individual, 1, {}, witness, {}, 0, 1,
                         {{2, 2, {}, 0, {}, {}}}}};
    p.select = [](const AgendaRequest &r, EntityId) noexcept -> std::optional<Selection> {
        return Selection{{1}, transfer(r) != nullptr, true};
    };
    p.memory_rules->partition = [](const AgendaRequest &, EntityId) noexcept { return Access{}; };
    p.social_rules->reserve = [](const AgendaRequest &, EntityId) noexcept { return so::Plan{}; };
    p.body_rules->enroll = [](const AgendaRequest &r, EntityId) noexcept -> body::Key {
        return transfer(r) != nullptr;
    };
    p.body_rules->apply = [](const AgendaRecord &event, EntityId, body::Key, body::Effects &q) noexcept {
        if (!transfer(event.request)) q.entries[q.count++] = {1, -40};
        return true;
    };
    rules.catalog[0].objective = 0;
    Campaign c;
    prepare(c, p, 1);
    ASSERT_EQ(c.advance(4).status, completed);
    ASSERT_TRUE(c.activity(helper, helper));
    ASSERT_TRUE(c.activity(learner, learner));
    EXPECT_EQ(c.activity(helper, helper)->state, CommitmentState::active);
    EXPECT_NE(c.activity(learner, learner)->state, CommitmentState::active);
    EXPECT_EQ(c.availability(witness)->reserved, 1u);
    const auto before = c.condition(helper, helper, physiology_fixture::food);
    ASSERT_TRUE(before);
    ASSERT_EQ(c.advance(6).status, completed);
    EXPECT_EQ(c.availability(witness)->reserved, 0u);
    EXPECT_LT(c.condition(helper, helper, physiology_fixture::food)->value, before->value);
    EXPECT_EQ(c.inspect(helper, helper)->values[7].effective(), 25);
    EXPECT_EQ(c.inspect(helper, learner)->values[7].effective(), 8);
    ASSERT_EQ(c.advance(12).status, completed);
    EXPECT_EQ(c.availability(witness)->reserved, 0u);
    EXPECT_FALSE(c.intention(helper, helper));
    const auto image = save(c);
    EXPECT_EQ(c.restore(image, profile(), p, branch, config().limits), ok);
}
} // namespace
