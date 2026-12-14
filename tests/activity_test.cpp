#include "fixtures/activity_fixture.hpp"
#include <gtest/gtest.h>

namespace {
using namespace activity_fixture;

TEST(Activity, UDA08Workshop) {
    const auto p = workshop();
    Campaign c;
    prepare(c, p);
    for (auto actor : pair) {
        ASSERT_TRUE(c.intention(actor, actor));
        EXPECT_EQ(c.intention(actor, actor)->key.action, 1u);
    }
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
    ASSERT_FALSE(pending.empty());
    Campaign copy;
    ASSERT_EQ(copy.restore(pending, profile(), p, branch, config().limits), ok);
    ASSERT_EQ(copy.advance(6).status, completed);
    EXPECT_EQ(copy.location(learner, learner), witness);
    EXPECT_FALSE(copy.location(helper, learner));
    ASSERT_EQ(copy.advance(8).status, completed);
    EXPECT_EQ(copy.availability(helper)->remaining, 1u);
    EXPECT_EQ(copy.activity(helper, helper)->cursor, 2u);
    ASSERT_EQ(copy.advance(12).status, completed);
    ASSERT_EQ(c.advance(12).status, completed);
    EXPECT_EQ(save(copy), save(c));
    EXPECT_EQ(c.availability(witness)->available(), 2u);
    EXPECT_EQ(c.availability(stranger)->available(), 1u);
    EXPECT_EQ(c.activity(learner, learner)->confirmed_ticks, 7u);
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
} // namespace
