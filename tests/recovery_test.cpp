#include "fixtures/adaptation.hpp"
#include "fixtures/initiative_evidence.hpp"
#include <gtest/gtest.h>

namespace {
using namespace adaptation_fixture;

void change_pair(Campaign& c, RelationKind kind, typed::StructuralChange change) {
    const std::array<typed::EntityTarget, 2> people{helper, learner};
    const std::array<typed::CompositeEffect, 2> effects{
        typed::ChangeRelation{helper, kind, learner, change},
        typed::ChangeRelation{learner, kind, helper, change}};
    const auto rev = c.revision();
    ASSERT_EQ(c.apply({1, personal_fixture::campaign, 100 + rev, 12, learner, 7,
        15, rev, 8, people, {}, effects}).status, typed::StateStatus::ok);
    EXPECT_EQ(c.revision(), rev + effects.size());
}

auto restore_pair(Campaign& c, const Bytes& image, const Policy& p) {
    return c.restore_adaptation(image, inventory_profile(), p, two_sessions(), branch, pack, 0, config().limits);
}

U record(Campaign& c, U tick, EntityId actor, const Act& a, TimedState expected = on) {
    const auto id = queue(c, tick, actor, a);
    until(c, tick);
    EXPECT_EQ(c.organization_result(actor, id), expected);
    return id;
}

void pair_start(Campaign& c, const Policy& p) {
    Campaign original, legacy;
    Migration report{};
    ASSERT_TRUE(seed_inventory(original, p));
    ASSERT_EQ(legacy.enable_initiative(original.serialize_once(), inventory_profile(), p,
        two_sessions(), branch, report, config().limits), ok);
    ASSERT_EQ(c.enable_adaptation(legacy.serialize_once(), inventory_profile(), p, two_sessions(),
        branch, pack, report, config().limits), ok);
    ASSERT_EQ(report.activation_id, 0u);
    for (auto actor : {learner, helper, stranger})
        record(c, 1, buyer, {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1});
    change_pair(c, p.organization_rules->relationship, typed::StructuralChange::add);
}

// Protocol probe, not an NPC scenario. The two histories must be distinguishable
// before an implementation can use these inputs alone to certify fresh terms.
TEST(RecoveryBoundary, Time18StructuralRoundTripLosesTheInterval) {
    const auto p = project_policy();
    Campaign source;
    ASSERT_NO_FATAL_FAILURE(pair_start(source, p));
    const auto declaration = record(source, 2, learner,
        {Op::declare_relationship, workshop_unit, helper, {}, 0, 0, 1});
    record(source, 3, helper, {Op::consent, workshop_unit, {}, {}, declaration, 0, 1});
    const auto pending = source.serialize_once();
    Campaign interrupted, continuous;
    ASSERT_EQ(restore_pair(interrupted, pending, p), ok);
    ASSERT_EQ(restore_pair(continuous, pending, p), ok);
    const auto formal = p.organization_rules->relationship;
    const auto unrelated = RelationKind{52};
    using enum typed::StructuralChange;
    change_pair(interrupted, formal, remove);
    change_pair(continuous, unrelated, add);
    EXPECT_NE(interrupted.serialize_once(), continuous.serialize_once());
    until(interrupted, 4);
    until(continuous, 4);
    change_pair(interrupted, formal, add);
    change_pair(continuous, unrelated, remove);
    const auto image = interrupted.serialize_once();
    ASSERT_FALSE(image.empty());
    EXPECT_NE(image, pending);
    EXPECT_EQ(image, continuous.capture().serialize());
    ASSERT_EQ(restore_pair(source, image, p), ok);
    EXPECT_EQ(source.serialize_once(), image);
}
} // namespace
