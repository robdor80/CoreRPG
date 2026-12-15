#include "fixtures/continuity_fixture.hpp"
#include <gtest/gtest.h>

namespace {
using namespace continuity_fixture;

TEST(OrganizationContinuity, AutonomousCorrectionAndContinuity) {
    const auto p = training();
    Campaign world;
    seed(world, p);
    const auto illegal = queue(world, 4, outsider, {Op::audit_unit, enterprise});
    queue(world, 4, reporter, {Op::audit_unit, enterprise});
    until(world, 5);
    EXPECT_EQ(world.organization_result(outsider, illegal), denied);
    const auto finding = world.staffing_report(reporter, lead_post);
    ASSERT_TRUE(finding);
    EXPECT_EQ(finding->qualified, 1);
    const auto call = finding->call;
    ASSERT_TRUE(call);
    EXPECT_FALSE(world.course_notice(outsider, call));
    EXPECT_TRUE(world.course_notices(outsider, enterprise).empty());
    const auto bulletin = world.course_notices(learner, enterprise);
    ASSERT_EQ(bulletin.size(), 1u);
    EXPECT_EQ(bulletin.front().id, call);
    EXPECT_TRUE(world.course_notices(learner, enterprise, call).empty());
    const auto notice = world.course_notice(learner, call);
    ASSERT_TRUE(notice);
    EXPECT_EQ(notice->places, 2);
    EXPECT_EQ(notice->applicants, 1);
    auto image = save(world);
    EXPECT_EQ(image.at(8), 14);
    EXPECT_EQ(image.at(232), 12);
    auto scratch = image;
    EXPECT_EQ(world.capture().serialize_once(&scratch), image);
    EXPECT_EQ(world.serialize_once(&scratch), image);
    Campaign restored;
    ASSERT_EQ(restored.restore(image, profile(), p, branch, config().limits), ok);
    until(world, 10);
    until(restored, 10, 1);
    EXPECT_EQ(save(world), save(restored));
    ASSERT_TRUE(world.training_record(learner, call, learner));
    EXPECT_EQ(world.training_record(learner, call, learner)->mode, org::SelectionMode::voluntary);
    ASSERT_TRUE(world.training_record(stranger, call, stranger));
    EXPECT_EQ(world.training_record(stranger, call, stranger)->mode, org::SelectionMode::mandatory);
    EXPECT_FALSE(world.training_record(learner, call, stranger));
    EXPECT_EQ(world.training_record(learner, call, learner)->outcome, org::CourseOutcome::pending);
    scratch = image;
    auto reused = world.serialize_once(&scratch);
    image = save(world);
    EXPECT_EQ(reused, image);
    ASSERT_EQ(restored.restore(image, profile(), p, branch, config().limits), ok);
    auto damaged = image;
    damaged[damaged.size() / 2] ^= 0x80;
    EXPECT_EQ(restored.restore(damaged, profile(), p, branch, config().limits),
              CampaignArchiveStatus::checksum_mismatch);
    EXPECT_EQ(save(restored), image);
    until(world, 25);
    for (U tick = 11; tick <= 25; ++tick) until(restored, tick, 1);
    EXPECT_EQ(save(world), save(restored));
    const auto closed = world.staffing_report(reporter, lead_post);
    ASSERT_TRUE(closed);
    EXPECT_EQ(closed->qualified, 3);
    EXPECT_NE(closed->closure, 0u);
    EXPECT_EQ(world.course_notice(reporter, call)->passed, 2);
    EXPECT_EQ(world.course_notice(reporter, call)->failed, 0);
    EXPECT_EQ(world.inspect(helper, learner)->interests[0].value, 3);
    EXPECT_EQ(world.inspect(helper, stranger)->interests[0].value, -3);
    const auto leave = queue(world, 26, helper, {Op::absence, workshop_unit, helper, {}, 0, 0, 9, {26, 34}});
    queue(world, 27, reporter, {Op::appoint, support_post, witness, {}, 0, 0, 0, {27, 38}});
    queue(world, 27, reporter, {Op::review, support_post, {}, {}, 0, 0, 0, {27, 38}});
    for (const auto actor : {learner, witness})
        ASSERT_EQ(world.wake(actor, world.last_agenda_id() + 1, 27, DecisionTrigger::opportunity, 0, 1), completed);
    const auto work = queue(world, 28, reporter, {Op::order, lead_post, learner, {}, 0, 0, 1, {28, 33}});
    until(world, 26);
    EXPECT_EQ(world.organization_result(helper, leave), on);
    ASSERT_TRUE(world.coverage(reporter, lead_post));
    EXPECT_EQ(world.coverage(reporter, lead_post)->on_duty, learner);
    EXPECT_EQ(world.coverage(reporter, lead_post)->titular, helper);
    EXPECT_EQ(world.coverage(reporter, lead_post)->expected_performance, 60);
    image = save(world);
    ASSERT_EQ(restored.restore(image, profile(), p, branch, config().limits), ok);
    until(world, 38);
    until(restored, 38, 1);
    EXPECT_EQ(save(world), save(restored));
    EXPECT_EQ(world.coverage(reporter, lead_post)->on_duty, helper);
    ASSERT_TRUE(world.organizational_work(reporter, work));
    EXPECT_EQ(world.organizational_work(reporter, work)->state, CommitmentState::completed);
}

TEST(OrganizationContinuity, RankingMandatoryFailureAndUnstaffedEscalation) {
    for (const auto mode : {Applicants::none, Applicants::many}) {
        const auto p = training(mode, true, false);
        Campaign world;
        seed(world, p);
        queue(world, 4, reporter, {Op::audit_staff, lead_post});
        until(world, 5);
        const auto call = world.staffing_report(reporter, lead_post)->call;
        ASSERT_TRUE(call);
        until(world, 24);
        const auto notice = world.course_notice(reporter, call);
        ASSERT_TRUE(notice);
        EXPECT_EQ(notice->applicants, mode == Applicants::many ? 3 : 0);
        EXPECT_EQ(notice->selected, 2);
        EXPECT_EQ(notice->passed, 1);
        EXPECT_EQ(notice->failed, 1);
        ASSERT_TRUE(world.training_record(learner, call, learner));
        EXPECT_EQ(world.training_record(learner, call, learner)->mode,
            mode == Applicants::none ? org::SelectionMode::mandatory : org::SelectionMode::voluntary);
        EXPECT_FALSE(world.training_record(reporter, call, candidate));
        EXPECT_EQ(world.staffing_report(reporter, lead_post)->closure, 0);
    }
    const auto p = training();
    Campaign world;
    seed(world, p, false);
    queue(world, 4, reporter, {Op::audit_staff, lead_post});
    until(world, 5);
    const auto call = world.staffing_report(reporter, lead_post)->call;
    queue(world, 21, helper, {Op::absence, workshop_unit, helper, {}, 0, 0, 9, {21, 33}});
    until(world, 22);
    ASSERT_TRUE(world.course_notice(reporter, call));
    EXPECT_EQ(world.course_notice(reporter, call)->passed, 0);
    EXPECT_EQ(world.course_notice(reporter, call)->failed, 2);
    ASSERT_TRUE(world.coverage(reporter, lead_post));
    EXPECT_FALSE(world.coverage(reporter, lead_post)->on_duty.is_valid());
    EXPECT_NE(world.staffing_report(reporter, lead_post)->contingency, 0u);
}

TEST(OrganizationContinuity, MigrationAndRestrictedSupervisedWork) {
    const auto p = training(Applicants::none, false, true);
    Campaign world;
    seed(world, p, true, true, true);
    const auto old = save(world);
    ASSERT_EQ(old.at(8), 13);
    Migration receipt;
    ASSERT_EQ(world.enable_organizations(old, profile(), p, branch, receipt, config().limits), ok);
    ASSERT_EQ(receipt.source, HistoryPersistence::hash(old));
    queue(world, 5, helper, {Op::absence, workshop_unit, helper, {}, 0, 0, 9, {5, 14}});
    until(world, 5);
    EXPECT_EQ(world.coverage(reporter, lead_post)->on_duty, learner);
    EXPECT_EQ(world.coverage(reporter, lead_post)->titular, helper);
    EXPECT_EQ(world.coverage(reporter, lead_post)->mode, org::CoverageMode::supervised);
    EXPECT_NE(world.coverage(reporter, lead_post)->authorized_qualification, qualification);
    EXPECT_EQ(world.coverage(reporter, lead_post)->required_qualification, qualification);
    auto image = save(world);
    Campaign restored;
    ASSERT_EQ(restored.restore(image, profile(), p, branch, config().limits), ok);
    until(world, 9);
    until(restored, 9, 1);
    EXPECT_EQ(save(world), save(restored));
    ASSERT_TRUE(world.activity(learner, learner));
    EXPECT_EQ(world.activity(learner, learner)->state, CommitmentState::completed);
    ASSERT_TRUE(world.staffing_report(reporter, lead_post));
    EXPECT_EQ(world.staffing_report(reporter, lead_post)->qualified, 1);
}

TEST(OrganizationContinuity, ProjectedAvailabilityAndRedeployment) {
    auto p = training();
    auto &config = p.organization_rules->continuity.front();
    config.automatic = false;
    config.secondary_post = support_post;
    config.competing_posts = {support_post};
    config.shifts = {{0, 3}, {4, 8}};
    p.organization_rules->posts[1].candidates.push_back(learner);
    std::ranges::sort(p.organization_rules->posts[1].candidates);

    Campaign world;
    seed(world, p);
    const auto evaluation = queue(world, 4, reporter, {Op::assess, workshop_unit, learner, {}, 1, 0, 6});
    queue(world, 4, reporter, {Op::certify, workshop_unit, learner, {}, evaluation, 0, qualification, {4, 52}});
    queue(world, 4, reporter, {Op::appoint, support_post, learner, {}, 0, 0, 0, {4, 44}});
    queue(world, 4, reporter, {Op::review, support_post, {}, {}, 0, 0, 0, {4, 44}});
    queue(world, 5, reporter, {Op::audit_staff, lead_post});
    until(world, 5);
    const auto projected = world.staffing_report(reporter, lead_post);
    ASSERT_TRUE(projected);
    EXPECT_EQ(projected->qualified, 2);
    EXPECT_EQ(projected->available, 1);
    EXPECT_NE(projected->issues & static_cast<unsigned>(org::StaffingIssue::conflicting_duty), 0);
    // Keep the remaining shift within the replacement's accreditation interval.
    queue(world, 6, reporter, {Op::review, lead_post, {}, {}, 0, 0, 1000, {6, 40}});
    queue(world, 7, helper, {Op::absence, workshop_unit, helper, {}, 0, 0, 5, {7, 12}});
    until(world, 8);
    const auto relief = world.coverage(reporter, lead_post);
    ASSERT_TRUE(relief);
    EXPECT_EQ(relief->on_duty, learner);
    EXPECT_EQ(relief->mode, org::CoverageMode::redeployed);
    EXPECT_FALSE(world.coverage(reporter, support_post)->on_duty.is_valid());
}

TEST(OrganizationContinuity, CredentialsForecastAndRevocationReopenTheCase) {
    auto p = training();
    Campaign world;
    seed(world, p);
    queue(world, 4, reporter, {Op::audit_staff, lead_post});
    until(world, 22);
    const auto certified = world.staffing_report(reporter, lead_post);
    ASSERT_TRUE(certified && certified->closure);
    const auto lesson = world.training_record(reporter, certified->call, learner);
    ASSERT_TRUE(lesson && lesson->result);
    queue(world, 23, reporter, {Op::revoke_certificate, workshop_unit, learner, {}, lesson->result, 0, qualification});
    until(world, 23);
    const auto reopened = world.staffing_report(reporter, lead_post);
    ASSERT_TRUE(reopened);
    EXPECT_EQ(reopened->qualified, 2);
    EXPECT_NE(reopened->issues & static_cast<unsigned>(org::StaffingIssue::revoked_credential), 0);
    EXPECT_NE(reopened->correction, certified->correction);
    EXPECT_EQ(reopened->closure, 0u);
    EXPECT_EQ(reopened->additional, 1u);
    EXPECT_EQ(world.course_notice(reporter, certified->call)->passed, 2);
}

} // namespace
