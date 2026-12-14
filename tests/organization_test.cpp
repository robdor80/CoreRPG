#include "fixtures/organization_fixture.hpp"
#include <gtest/gtest.h>

namespace {
using namespace activity_fixture;
using namespace organization_fixture;

U enqueue(Campaign &world, U tick, EntityId actor, const Act &act, U cause = 0) {
    const auto id = world.last_agenda_id() + 1;
    EXPECT_EQ(world.organize(id, tick, actor, act, cause), completed);
    return id;
}
void drain(Campaign &c, U tick, std::size_t batch = 64) {
    for (unsigned i = 0; i < 128; ++i) {
        const auto result = c.advance(tick, {batch, 64, 64, 64});
        if (!result.more) {
            EXPECT_EQ(result.status, completed);
            return;
        }
        ASSERT_EQ(result.status, TimelineStatus::action_limit);
    }
    FAIL() << "campaign failed to drain the requested horizon";
}
U act(Campaign &c, U tick, EntityId actor, const Act &operation, TimedState expected = on) {
    const auto id = enqueue(c, tick, actor, operation);
    drain(c, tick);
    EXPECT_EQ(c.organization_result(actor, id), expected);
    return id;
}
void crew(Campaign &world, bool substitute = true) {
    for (const auto actor : substitute ? std::vector{helper, learner, stranger} : std::vector{helper, learner})
        enqueue(world, 4, reporter, {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1});
    enqueue(world, 4, reporter, {Op::appoint, lead_post, learner, {}, 0, 0, 0, {4, 17}});
    enqueue(world, 4, reporter, {Op::appoint, support_post, helper, {}, 0, 0, 0, {4, 17}});
    enqueue(world, 4, reporter, {Op::review, lead_post, {}, {}, 0, 0, 0, {4, 17}});
    enqueue(world, 4, reporter, {Op::review, support_post, {}, {}, 0, 0, 0, {4, 17}});
    drain(world, 4);
}

TEST(Organization, VerticalWorkDelegationHandoffCareerAndRestoration) {
    auto p = cooperative();
    Campaign c;
    prepare(c, p, 2, true, 2, true);
    crew(c);
    EXPECT_EQ(c.coverage(reporter, lead_post)->on_duty, learner);
    EXPECT_EQ(c.coverage(reporter, support_post)->on_duty, helper);
    act(c, 4, stranger, {Op::order, lead_post, learner, {}, 0, 0, 1, {4, 17}}, denied);
    act(c, 4, reporter, {Op::appoint, senior_post, helper, {}, 0, 0, 0, {4, 20}}, denied);
    const auto command = static_cast<U>(org::Permission::command);
    const auto commission = act(c, 4, reporter, {Op::delegate, workshop_unit, stranger, learner, 0, 0, command, {4, 17}});
    const Act order{Op::order, lead_post, learner, {}, 0, commission, 1, {4, 17}};
    const auto instruction = act(c, 4, stranger, order);
    EXPECT_EQ(c.organize(instruction, 4, stranger, order), no_change);
    EXPECT_EQ(c.organize(instruction, 4, stranger, {Op::order, lead_post, learner, {}, 0, 0, 1, {4, 17}}), key_conflict);
    drain(c, 5);
    ASSERT_TRUE(c.activity(learner, learner));
    EXPECT_EQ(c.activity(learner, learner)->state, CommitmentState::active);
    EXPECT_EQ(c.availability(witness)->reserved, 2u);
    enqueue(c, 14, helper, {Op::absence, workshop_unit, helper, {}, 0, 0,
                           static_cast<U>(org::Absence::unexpected), {14, 16}});
    const auto image = save(c);
    ASSERT_GT(image.size(), 12u);
    EXPECT_EQ(image[8], 13);
    EXPECT_EQ(image[232], 11);
    Campaign restored;
    ASSERT_EQ(restored.restore(image, profile(), p, branch, config().limits), ok);
    drain(c, 12);
    for (U tick = 6; tick <= 12; ++tick) drain(restored, tick, 1);
    EXPECT_EQ(save(c), save(restored));
    ASSERT_EQ(c.activity(learner, learner)->state, CommitmentState::completed);
    const auto checkpoint = c.activity(learner, learner)->checkpoint;
    EXPECT_EQ(c.inspect(helper, helper)->values[5].effective(), 7);
    EXPECT_EQ(c.inspect(helper, learner)->values[5].effective(), 10);
    EXPECT_FALSE(c.activity(stranger, stranger));
    EXPECT_FALSE(c.career(stranger, helper, workshop_unit));
    drain(c, 14);
    auto coverage = c.coverage(reporter, support_post);
    ASSERT_TRUE(coverage);
    EXPECT_EQ(coverage->titular, helper);
    EXPECT_EQ(coverage->on_duty, stranger);
    drain(c, 16);
    EXPECT_EQ(c.coverage(reporter, support_post)->on_duty, helper);
    const auto evaluation = act(c, 18, reporter, {Op::assess, workshop_unit, learner, {}, checkpoint, 0, 7});
    act(c, 19, reporter, {Op::assess, workshop_unit, learner, {}, checkpoint, 0, 7}, denied);
    const auto certificate = act(c, 20, reporter, {Op::certify, workshop_unit, learner, {}, evaluation, 0, 61});
    const auto application = act(c, 21, learner, {Op::seek_promotion, senior_post, {}, {}, 0, 0, 2});
    const auto refused = enqueue(c, 22, stranger, {Op::decide_promotion, senior_post, {}, {}, application, 0, 1, {22, 30}});
    const auto promoted = enqueue(c, 22, reporter, {Op::decide_promotion, senior_post, {}, {}, application, 0, 1, {22, 30}});
    drain(c, 22);
    EXPECT_EQ(c.organization_result(stranger, refused), denied);
    EXPECT_EQ(c.organization_result(reporter, promoted), on);
    ASSERT_TRUE(c.career(learner, learner, workshop_unit));
    EXPECT_EQ(c.career(learner, learner, workshop_unit)->experience, 1u);
    EXPECT_EQ(c.career(learner, learner, workshop_unit)->category, 2u);
    act(c, 23, reporter, {Op::appoint, lead_post, helper, {}, 0, 0, 0, {23, 30}});
    act(c, 23, reporter, {Op::review, lead_post, {}, {}, 0, 0, 0, {23, 30}});
    EXPECT_EQ(c.coverage(reporter, lead_post)->on_duty, helper);
    act(c, 23, learner, {Op::order, lead_post, helper, {}, 0, 0, 1, {23, 30}}, denied);
    act(c, 23, reporter, {Op::review, senior_post, {}, {}, 0, 0, 0, {23, 30}});
    EXPECT_EQ(c.coverage(reporter, senior_post)->on_duty, learner);
    act(c, 24, reporter, {Op::revoke_certificate, workshop_unit, learner, {}, certificate, 0, 61});
    EXPECT_FALSE(c.coverage(reporter, senior_post)->on_duty.is_valid());
    EXPECT_EQ(c.coverage(reporter, senior_post)->titular, learner);
}

TEST(Organization, CoverageDeficitRevocationAndReturn) {
    const auto p = cooperative();
    Campaign c;
    prepare(c, p, 2, true, 2, true);
    crew(c, false);
    const auto grant = act(c, 4, reporter, {Op::delegate, workshop_unit, stranger, {}, 0, 0, 2, {4, UINT64_MAX}});
    act(c, 4, stranger, {Op::delegate, workshop_unit, reporter, {}, 0, grant, 2, {4, 17}}, denied);
    act(c, 5, reporter, {Op::revoke, workshop_unit, {}, {}, grant});
    act(c, 5, stranger, {Op::order, lead_post, learner, {}, 0, grant, 1, {5, 17}}, denied);
    const auto absence = act(c, 6, helper, {Op::absence, workshop_unit, helper, {}, 0, 0, 9, {6, 12}});
    EXPECT_TRUE(c.coverage(reporter, support_post)->required);
    EXPECT_FALSE(c.coverage(reporter, support_post)->on_duty.is_valid());
    const auto request = act(c, 6, learner, {Op::request, lead_post, learner, {}, 0, 0, 1, {6, 17}});
    act(c, 6, stranger, {Op::authorize, lead_post, {}, {}, request}, denied);
    act(c, 6, reporter, {Op::authorize, lead_post, {}, {}, request});
    EXPECT_FALSE(c.activity(learner, learner));
    act(c, 6, reporter, {Op::order, lead_post, learner, {}, 0, 0, 1, {6, 17}}, denied);
    act(c, 7, helper, {Op::return_to_duty, workshop_unit, helper, {}, absence});
    EXPECT_EQ(c.coverage(reporter, support_post)->on_duty, helper);
    const auto snapshot = save(c);
    auto corrupt = snapshot;
    corrupt[corrupt.size() / 2] ^= 0x80;
    EXPECT_NE(c.restore(corrupt, profile(), p, branch, config().limits), ok);
    EXPECT_EQ(save(c), snapshot);
}

TEST(Organization, PrivateRegistryIndependentConsentAndConflict) {
    auto p = cooperative();
    p.organization_rules->posts[0].powers = 2;
    Campaign c;
    prepare(c, p, 2, true, 2, true);
    crew(c);
    act(c, 4, stranger, {Op::declare_relationship, workshop_unit, helper, {}, 0, 0, 1}, denied);
    const auto required = act(c, 4, reporter, {Op::require_declaration, workshop_unit, learner, {}, 0, 0, 0, {4, 9}});
    const auto declaration = act(c, 4, learner, {Op::declare_relationship, workshop_unit, helper, {}, required, 0, 1});
    act(c, 4, reporter, {Op::register_relationship, workshop_unit, {}, {}, declaration}, denied);
    act(c, 4, stranger, {Op::consent, workshop_unit, {}, {}, declaration, 0, 1}, denied);
    act(c, 4, helper, {Op::consent, workshop_unit, {}, {}, declaration, 0, 1});
    const auto id = act(c, 4, reporter, {Op::register_relationship, workshop_unit, {}, {}, declaration});
    ASSERT_TRUE(c.registration(helper, id));
    EXPECT_EQ(c.registration(helper, id), c.registration(reporter, id));
    EXPECT_FALSE(c.registration(stranger, id));
    EXPECT_EQ(c.registration(stranger, id), c.registration(stranger, id + 1));
    const auto registry = act(c, 4, reporter, {Op::delegate, workshop_unit, stranger, {}, 0, 0,
        static_cast<U>(org::Permission::registry), {4, 10}});
    EXPECT_EQ(c.registration(stranger, id, registry), c.registration(helper, id));
    act(c, 5, reporter, {Op::revoke, workshop_unit, {}, {}, registry});
    EXPECT_FALSE(c.registration(stranger, id, registry));
    act(c, 5, reporter, {Op::resolve_conflict, lead_post, learner, {}, id});
    EXPECT_FALSE(c.coverage(reporter, lead_post)->titular.is_valid());
    act(c, 5, helper, {Op::end_registration, workshop_unit, {}, {}, id});
    EXPECT_EQ(c.registration(learner, id)->ended, 5u);
    const auto image = save(c);
    EXPECT_EQ(c.restore(image, profile(), p, branch, config().limits), ok);
    EXPECT_EQ(save(c), image);
}

TEST(Organization, HierarchiesAndExplicitMigration) {
    auto p = cooperative();
    Campaign c;
    prepare(c, workshop(), 2, true, 2, true);
    const auto previous = save(c);
    ASSERT_EQ(previous[8], 12);
    EXPECT_NE(c.restore(previous, profile(), p, branch, config().limits), ok);
    Migration receipt;
    auto bad = p;
    bad.organization_rules->units[0].parent = workshop_unit;
    EXPECT_NE(c.enable_organizations(previous, profile(), bad, branch, receipt, config().limits), ok);
    EXPECT_EQ(save(c), previous);
    ASSERT_EQ(c.enable_organizations(previous, profile(), p, branch, receipt, config().limits), ok);
    auto next = save(c);
    EXPECT_EQ(next[8], 13);
    EXPECT_EQ(receipt.source, HistoryPersistence::hash(previous));
    EXPECT_EQ(receipt.target, HistoryPersistence::hash(next));
    EXPECT_NE(c.restore(next, profile(), workshop(), branch, config().limits), ok);
    EXPECT_EQ(save(c), next);
}
} // namespace

namespace {
TEST(Organization, InterruptedTeamResumesOnlyTheUnconfirmedStages) {
    auto p = cooperative();
    p.organization_rules->posts[1].credit_stages = 1;
    auto suffix = p.autonomy_rules->procedures.front();
    suffix.action = 2;
    suffix.provenance = 16;
    suffix.transit = 0;
    suffix.origin = {};
    suffix.stages.erase(suffix.stages.begin());
    p.autonomy_rules->procedures.push_back(suffix);
    p.descriptor.rules_manifest.push_back('R');
    p.authorize = [](const WorldState &world, const AgendaRequest &request, const AgendaRecord *prior) noexcept {
        const auto *effect = transfer(request);
        if (effect && effect->provenance == 16)
            return effect->principal == 12 && effect->authority == 7 &&
                effect->debit == "stock" && effect->credit == "stock";
        return personal_fixture::authorize(world, request, prior);
    };

    Campaign c;
    prepare(c, p, 2, true, 2, true);
    for (const auto actor : {helper, learner})
        enqueue(c, 4, reporter, {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1});
    enqueue(c, 4, reporter, {Op::appoint, lead_post, learner, {}, 0, 0, 0, {4, 26}});
    enqueue(c, 4, reporter, {Op::appoint, support_post, helper, {}, 0, 0, 0, {4, 26}});
    enqueue(c, 4, reporter, {Op::review, lead_post, {}, {}, 0, 0, 0, {4, 26}});
    enqueue(c, 4, reporter, {Op::review, support_post, {}, {}, 0, 0, 0, {4, 26}});
    const auto first = enqueue(c, 4, reporter, {Op::order, lead_post, learner, {}, 0, 0, 1, {4, 26}});
    drain(c, 9);
    EXPECT_EQ(c.availability(helper)->remaining, 1u);
    ASSERT_EQ(c.withdraw(c.last_agenda_id() + 1, helper), completed);
    drain(c, 13);
    const auto prefix = c.organizational_work(helper, first);
    ASSERT_TRUE(prefix);
    EXPECT_EQ(prefix->state, CommitmentState::cancelled);
    EXPECT_EQ(prefix->cursor, 2u);
    for (const auto actor : {helper, learner}) {
        ASSERT_EQ(c.wake(actor, c.last_agenda_id() + 1, 14, DecisionTrigger::opportunity, 0, 2), completed);
    }
    drain(c, 14);
    act(c, 15, reporter, {Op::resume_work, lead_post, learner, {}, first, 0, 1, {15, 26}}, denied);
    const auto resume = enqueue(c, 15, reporter, {Op::resume_work, lead_post, learner, {}, first, 0, 2, {15, 26}});
    drain(c, 16);
    const auto old_experience = c.usage().episodes;
    const auto checkpoint = save(c);
    ASSERT_EQ(c.restore(checkpoint, profile(), p, branch, config().limits), ok);
    drain(c, 20);
    const auto result = c.organizational_work(learner, resume);
    ASSERT_TRUE(result);
    EXPECT_EQ(result->state, CommitmentState::completed);
    EXPECT_EQ(result->cursor, 1u);
    EXPECT_EQ(c.availability(helper)->remaining, 1u);
    EXPECT_EQ(c.usage().episodes, old_experience + 1);
}

TEST(Organization, AutonomousWorkAndConflictingAppointments) {
    auto p = cooperative();
    p.organization_rules->posts[0].automatic_work = true;
    Campaign c;
    prepare(c, p, 2, true, 2, true);
    crew(c);
    act(c, 5, reporter, {Op::appoint, support_post, learner, {}, 0, 0, 0, {5, 15}}, denied);
    drain(c, 13);
    const auto job = c.activity(learner, learner);
    ASSERT_TRUE(job);
    EXPECT_EQ(job->state, CommitmentState::completed);
    EXPECT_EQ(c.availability(helper)->remaining, 1u);
}
} // namespace
