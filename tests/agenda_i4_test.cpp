#include "fixtures/agenda_i4_fixture.hpp"
#include "../src/persistence_internal.hpp"

#include <gtest/gtest.h>
#include <fstream>

namespace {
using namespace agenda_fixture;
using enum CommitmentOperation;

struct Fixture {
    WorldState world;
    RandomStreams rng{17};
    Timeline time;
    const typed::Profile* profile{};

    void put(const AgendaRequest& request) {
        ASSERT_EQ(time.schedule(world, request), TimelineStatus::completed) << request.key.id;
    }
    void put(std::uint64_t id, std::uint64_t tick, EntityId actor, AgendaCommitment op,
             std::initializer_list<std::uint64_t> causes = {}) {
        put(commitment_request(id, tick, actor, op, causes));
    }
    void pair(std::uint64_t id, std::uint64_t tick, EntityId participant, CommitmentWindow window,
              std::uint32_t stages) {
        put(id, tick, participant, {.operation = propose, .participant = participant, .window = window, .cursor = stages});
        put(id + 1, window.end, participant, {.operation = expire, .commitment = id});
    }
    void run(std::uint64_t tick) {
        ASSERT_EQ(time.advance(world, rng, tick, AgendaWorkBudget{}, allow).status, TimelineStatus::completed);
    }
    void reload() {
        const auto checkpoint = save(world, rng, time);
        ASSERT_EQ(checkpoint.status, CampaignArchiveStatus::success);
        const auto status = profile ? CampaignPersistence::load_typed(checkpoint.bytes, world, rng, time, *profile)
                                    : CampaignPersistence::load(checkpoint.bytes, world, rng, time);
        ASSERT_EQ(status, CampaignArchiveStatus::success);
        EXPECT_EQ(save(world, rng, time).bytes, checkpoint.bytes);
    }
};

TEST(AgendaI4, TypedWorkInterruptionAndHandoffPreserveConsumedPieceAndContributions) {
    const auto profile = composite_fixture::profile();
    using composite_fixture::actor;
    using composite_fixture::first;
    using composite_fixture::policy;
    Fixture f;
    f.profile = &profile;
    ASSERT_TRUE(enable_typed(f.world, f.rng, f.time, profile));
    ASSERT_TRUE(enable_commitments(f.world, f.rng, f.time, &profile));
    f.pair(1, 0, actor, {1, 30}, 3);
    f.put(3, 0, actor, {.operation = register_resource, .resource = actor, .quantity = 5});
    f.put(4, 0, actor, {.operation = register_resource, .resource = policy, .quantity = 1});
    f.put(5, 0, actor, {.operation = accept, .commitment = 1});
    f.put(6, 0, actor, {.operation = schedule, .commitment = 1}, {5});
    f.put(7, 0, actor, {.operation = reserve, .commitment = 1, .resource = actor, .quantity = 5}, {3, 5});
    f.put(8, 0, actor, {.operation = reserve, .commitment = 1, .resource = policy, .quantity = 1}, {4, 5});
    f.put(9, 1, actor, {.operation = start, .commitment = 1, .required_reservation = 8}, {6, 8});
    f.put(10, 4, actor, {.operation = checkpoint, .commitment = 1, .required_reservation = 8, .generation = 1}, {8, 9});
    f.put(11, 5, actor, {.operation = interrupt, .commitment = 1, .cursor = 1, .generation = 1}, {10});
    f.put(12, 8, actor, {.operation = recover, .commitment = 1, .required_reservation = 8, .cursor = 1, .generation = 1}, {8, 11});
    auto consume = commitment_request(13, 9, actor, {.operation = checkpoint, .commitment = 1, .reservation = 7,
        .required_reservation = 8, .cursor = 1, .generation = 2}, {7, 8, 10, 12});
    std::get<AgendaCommitmentStep>(consume.payload).set_effect(
        std::get<AgendaTransfer>(transfer(13, AgendaClass::autonomous, profile).payload));
    consume.lifecycle.emplace().recipients = {actor};
    f.put(consume);
    f.put(14, 10, actor, {.operation = interrupt, .commitment = 1, .cursor = 2, .generation = 2}, {13});
    f.put(15, 11, first, {.operation = handoff, .commitment = 1, .required_reservation = 8, .participant = first, .cursor = 2, .generation = 2},
          {8, 14});
    f.put(16, 12, actor, {.operation = checkpoint, .commitment = 1, .cursor = 2, .generation = 2}, {12, 13});
    f.put(17, 15, first, {.operation = checkpoint, .commitment = 1, .required_reservation = 8, .cursor = 2, .generation = 3},
          {8, 13, 15});
    f.put(18, 15, first, {.operation = complete, .commitment = 1, .cursor = 3, .generation = 3}, {17});

    EXPECT_EQ(f.time.advance(f.world, f.rng, 0, AgendaWorkBudget{}, nullptr).status, TimelineStatus::authorization_required);
    f.run(5);
    ASSERT_EQ(f.time.commitment(1)->state, CommitmentState::interrupted);
    EXPECT_EQ(f.time.commitment(1)->cursor, 1U);
    EXPECT_EQ(f.time.reservation(7)->state, ReservationState::held);
    f.reload();
    f.run(10);
    ASSERT_EQ(f.time.find(13)->receipt.state, TimedState::accepted);
    EXPECT_EQ(f.time.find(13)->receipt.revision_after - f.time.find(13)->receipt.revision_before, 1U);
    EXPECT_EQ(f.time.reservation(7)->state, ReservationState::consumed);
    EXPECT_EQ(f.time.reservation_capacity(actor)->remaining, 0U);
    const auto after_consumption = f.world.revision();
    const auto delivery = f.time.poll_propagation(64).delivery;
    ASSERT_TRUE(delivery);
    EXPECT_EQ(delivery->event, 13U);
    EXPECT_EQ(delivery->recipient, actor);
    f.reload();
    EXPECT_EQ(f.time.ack_propagation(*delivery), TimelineStatus::invalid_request);
    const auto repeated = f.time.poll_propagation(64).delivery;
    ASSERT_TRUE(repeated);
    EXPECT_EQ(repeated->event, delivery->event);
    EXPECT_EQ(repeated->recipient, delivery->recipient);
    EXPECT_EQ(f.time.ack_propagation(*repeated), TimelineStatus::completed);
    EXPECT_EQ(f.time.schedule(f.world, consume), TimelineStatus::no_change);
    f.run(30);
    EXPECT_EQ(f.time.find(16)->receipt.state, TimedState::rejected);
    EXPECT_EQ(f.time.find(10)->request.actor, actor);
    EXPECT_EQ(f.time.find(17)->request.actor, first);
    EXPECT_EQ(f.time.commitment(1)->confirmed_ticks, 10U);
    EXPECT_EQ(f.time.commitment(1)->state, CommitmentState::completed);
    EXPECT_EQ(f.time.reservation(8)->state, ReservationState::released);
    EXPECT_EQ(f.time.reservation_capacity(policy)->available(), 1U);
    EXPECT_EQ(f.world.revision(), after_consumption);
    EXPECT_EQ(f.rng.stream_count(), 0U);
    f.reload();
}

TEST(AgendaI4, RetryOfRejectedTypedEffectKeepsTheStageAndReservation) {
    const auto profile = composite_fixture::profile();
    using composite_fixture::actor;
    Fixture f;
    f.profile = &profile;
    ASSERT_TRUE(enable_typed(f.world, f.rng, f.time, profile));
    ASSERT_TRUE(enable_commitments(f.world, f.rng, f.time, &profile));
    f.pair(1, 0, actor, {0, 20}, 1);
    f.put(3, 0, actor, {.operation = register_resource, .resource = actor, .quantity = 5});
    f.put(4, 0, actor, {.operation = accept, .commitment = 1});
    f.put(5, 0, actor, {.operation = schedule, .commitment = 1}, {4});
    f.put(6, 0, actor, {.operation = reserve, .commitment = 1, .resource = actor, .quantity = 5}, {3, 5});
    f.put(7, 0, actor, {.operation = start, .commitment = 1}, {5});
    const AgendaCommitment stage{.operation = checkpoint, .commitment = 1, .reservation = 6, .generation = 1};
    auto attempted = commitment_request(8, 1, actor, stage, {6, 7});
    auto effect = std::get<AgendaTransfer>(transfer(8, AgendaClass::autonomous, profile).payload);
    effect.expected_revision = 0;
    std::get<AgendaCommitmentStep>(attempted.payload).set_effect(effect);
    attempted.lifecycle.emplace().attempt = AgendaAttempt{0, 1, 8};
    f.put(attempted);
    f.run(1);
    EXPECT_EQ(f.time.find(8)->receipt.typed_status, typed::StateStatus::stale_revision);
    EXPECT_EQ(f.time.commitment(1)->cursor, 0U);
    EXPECT_EQ(f.time.reservation(6)->state, ReservationState::held);
    f.reload();
    auto retry = commitment_request(9, 2, actor, stage, {6, 7});
    retry.causes.push_back({8, CauseKind::association});
    retry.lifecycle.emplace().attempt = AgendaAttempt{8, 2, 8};
    effect.expected_revision.reset();
    std::get<AgendaCommitmentStep>(retry.payload).set_effect(effect);
    f.put(retry);
    f.run(2);
    EXPECT_EQ(f.time.find(9)->receipt.state, TimedState::accepted);
    EXPECT_EQ(f.time.commitment(1)->cursor, 1U);
    EXPECT_EQ(f.time.commitment(1)->generation, 1U);
    EXPECT_EQ(f.time.reservation(6)->state, ReservationState::consumed);
    f.reload();
}

TEST(AgendaI4, PracticeCoverageAndResourceCompetition) {
    Fixture f;
    const auto first = f.world.create_entity(), second = f.world.create_entity(), facility = f.world.create_entity();
    ASSERT_TRUE(enable(f.world, f.rng, f.time));
    ASSERT_TRUE(enable_commitments(f.world, f.rng, f.time));
    f.pair(1, 0, first, {1, 10}, 2);
    f.pair(3, 0, second, {5, 20}, 1);
    f.put(5, 0, first, {.operation = register_resource, .resource = facility, .quantity = 1});
    f.put(6, 0, first, {.operation = accept, .commitment = 1});
    f.put(7, 0, second, {.operation = accept, .commitment = 3});
    f.put(8, 0, first, {.operation = schedule, .commitment = 1}, {6});
    f.put(9, 0, second, {.operation = schedule, .commitment = 3}, {7});
    f.put(10, 0, first, {.operation = reserve, .commitment = 1, .resource = facility, .quantity = 1}, {5, 8});
    f.put(11, 0, second, {.operation = reserve, .commitment = 3, .resource = facility, .quantity = 1}, {5, 9});
    f.put(12, 1, first, {.operation = start, .commitment = 1, .required_reservation = 10}, {8, 10});
    f.put(13, 2, first, {.operation = checkpoint, .commitment = 1, .required_reservation = 10, .generation = 1}, {10, 12});
    f.put(14, 3, first, {.operation = interrupt, .commitment = 1, .cursor = 1, .generation = 1}, {13});
    f.put(15, 5, first, {.operation = revoke_reservation, .commitment = 1, .reservation = 10}, {10});
    f.put(16, 5, second, {.operation = reserve, .commitment = 3, .resource = facility, .quantity = 1}, {5, 9});
    f.put(17, 5, second, {.operation = start, .commitment = 3, .required_reservation = 16}, {9, 16});
    f.put(18, 6, first, {.operation = recover, .commitment = 1, .required_reservation = 10, .cursor = 1, .generation = 1}, {10, 14});
    f.put(19, 7, first, {.operation = release, .commitment = 1, .reservation = 10}, {10});
    f.put(20, 7, first, {.operation = checkpoint, .commitment = 1, .cursor = 1, .generation = 1}, {12, 13});
    f.run(6);
    EXPECT_EQ(f.time.find(11)->receipt.state, TimedState::rejected);
    EXPECT_EQ(f.time.find(18)->receipt.state, TimedState::rejected);
    EXPECT_EQ(f.time.reservation(10)->state, ReservationState::revoked);
    f.reload();
    f.run(20);
    EXPECT_EQ(f.time.find(19)->receipt.state, TimedState::rejected);
    EXPECT_EQ(f.time.find(20)->receipt.state, TimedState::rejected);
    EXPECT_EQ(f.time.commitment(1)->confirmed_ticks, 1U);
    EXPECT_EQ(f.time.commitment(1)->state, CommitmentState::expired);
    EXPECT_EQ(f.time.commitment(3)->state, CommitmentState::expired);
    EXPECT_EQ(f.time.reservation(16)->state, ReservationState::expired);
    EXPECT_EQ(f.time.reservation_capacity(facility)->available(), 1U);
    f.reload();
}

TEST(AgendaI4, AbandonmentAndCompensationHaveSeparateReceipts) {
    Fixture f;
    const auto actor = f.world.create_entity(), token = f.world.create_entity();
    ASSERT_TRUE(enable(f.world, f.rng, f.time));
    ASSERT_TRUE(enable_commitments(f.world, f.rng, f.time));
    f.pair(1, 0, actor, {0, 10}, 2);
    f.put(3, 0, actor, {.operation = register_resource, .resource = token, .quantity = 1});
    f.put(4, 0, actor, {.operation = accept, .commitment = 1});
    f.put(5, 0, actor, {.operation = schedule, .commitment = 1}, {4});
    f.put(6, 0, actor, {.operation = reserve, .commitment = 1, .resource = token, .quantity = 1}, {3, 5});
    f.put(7, 0, actor, {.operation = start, .commitment = 1}, {5});
    f.put(8, 1, actor, {.operation = checkpoint, .commitment = 1, .reservation = 6, .generation = 1}, {6, 7});
    f.put(9, 2, actor, {.operation = cancel, .commitment = 1}, {8});
    f.put(10, 3, actor, {.operation = compensate, .commitment = 1, .reservation = 6}, {6, 9});
    f.put(11, 4, actor, {.operation = compensate, .commitment = 1, .reservation = 6}, {6, 8, 9});
    f.put(12, 5, actor, {.operation = compensate, .commitment = 1, .reservation = 6}, {6, 8, 9});
    f.run(3);
    EXPECT_EQ(f.time.find(10)->receipt.state, TimedState::rejected);
    ASSERT_EQ(f.time.commitment(1)->state, CommitmentState::cancelled);
    EXPECT_EQ(f.time.reservation_capacity(token)->remaining, 0U);
    f.reload();
    f.run(10);
    EXPECT_EQ(f.time.find(11)->receipt.state, TimedState::accepted);
    EXPECT_EQ(f.time.find(12)->receipt.state, TimedState::rejected);
    EXPECT_EQ(f.time.reservation_capacity(token)->remaining, 1U);
    EXPECT_EQ(f.time.reservation(6)->state, ReservationState::compensated);
    EXPECT_EQ(f.time.reservation(6)->consumption, 8U);
    EXPECT_EQ(f.time.commitment(1)->cursor, 1U);
    f.reload();
}

TEST(AgendaI4, MixedLegacyTickAndRecoveryRestoreTheSamePrefix) {
    Fixture f;
    const auto actor = f.world.create_entity();
    ASSERT_EQ(f.time.schedule(f.world, TimedAction{1, 1, 0, actor, StreamRollAction{7, 0, UINT64_MAX}}), TimelineStatus::completed);
    ASSERT_EQ(f.time.advance(f.world, f.rng, 1).processed, 1U);
    const auto history_roll = f.time.records().front().roll;
    ASSERT_EQ(f.time.schedule(f.world, TimedAction{2, 4, 1, actor, StreamRollAction{7, 0, UINT64_MAX}}), TimelineStatus::completed);
    ASSERT_TRUE(enable(f.world, f.rng, f.time));
    ASSERT_TRUE(enable_commitments(f.world, f.rng, f.time));
    const auto row = temporal_row(actor, 1, 0, 4, 0, 100, {22}, {5});
    ASSERT_EQ(f.time.enroll_temporal(f.world, row, allow_enrollment), TimelineStatus::completed);
    f.pair(3, 2, actor, {2, 20}, 1);
    f.put(5, 2, actor, {.operation = accept, .commitment = 3});
    f.put(6, 2, actor, {.operation = schedule, .commitment = 3}, {5});
    f.put(7, 2, actor, {.operation = start, .commitment = 3}, {6});
    f.put(8, 4, actor, {.operation = interrupt, .commitment = 3, .generation = 1}, {7});
    auto change = temporal_change(9, 4, actor, row.identity, 0, 2, 0, 100);
    change.causes = {{8, CauseKind::requires_success}};
    f.put(change);
    f.run(2);
    const auto before = save(f.world, f.rng, f.time);
    ASSERT_EQ(before.status, CampaignArchiveStatus::success);
    const auto paused = f.time.advance(f.world, f.rng, 9, AgendaWorkBudget{1, 1, 1}, allow);
    ASSERT_TRUE(paused.more);
    EXPECT_EQ(paused.reached_tick, 4U);
    EXPECT_EQ(paused.continuation->next.id, 2U);
    EXPECT_EQ(f.time.find(1)->receipt.roll, history_roll);
    EXPECT_EQ(f.time.find(2)->receipt.state, TimedState::pending);
    f.reload();
    f.run(6);
    EXPECT_EQ(f.time.temporal_value(row.identity, 6), 16);
    EXPECT_EQ(f.time.temporal_frontier(row.identity), 9U);
    f.run(20);
    EXPECT_EQ(f.time.event(10)->tick(), 9U);
    EXPECT_EQ(f.time.find(2)->receipt.state, TimedState::accepted);
    const auto final = save(f.world, f.rng, f.time);
    ASSERT_EQ(CampaignPersistence::load(before.bytes, f.world, f.rng, f.time), CampaignArchiveStatus::success);
    f.run(20);
    EXPECT_EQ(save(f.world, f.rng, f.time).bytes, final.bytes);
}

TEST(AgendaI4, EmptyMigrationAndForgedAcceptedTransitions) {
    Fixture f;
    const auto actor = f.world.create_entity();
    ASSERT_TRUE(enable(f.world, f.rng, f.time));
    ASSERT_TRUE(enable_temporal(f.world, f.rng, f.time));
    const auto v6 = CampaignPersistence::capture(f.world, f.rng, f.time);
    const auto old = CampaignPersistence::serialize(v6);
    ASSERT_EQ(old.status, CampaignArchiveStatus::success);
    const auto migrated = CampaignPersistence::commitment_copy(v6);
    ASSERT_EQ(migrated.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::restore(*migrated.snapshot, f.world, f.rng, f.time), CampaignArchiveStatus::success);
    const auto empty = save(f.world, f.rng, f.time);
    EXPECT_EQ(empty.bytes[8], 7);
    EXPECT_EQ(CampaignPersistence::serialize(v6).bytes, old.bytes);
    f.reload();
    f.pair(1, 0, actor, {0, 20}, 1);
    f.put(3, 0, actor, {.operation = accept, .commitment = 1});
    const auto deny = +[](const WorldState&, const AgendaRequest& request, const AgendaRecord*) noexcept {
        return request.key.id != 3;
    };
    ASSERT_EQ(f.time.advance(f.world, f.rng, 0, AgendaWorkBudget{}, deny).processed, 2U);
    ASSERT_EQ(f.time.commitment(1)->state, CommitmentState::proposed);
    auto invalid = CampaignPersistence::capture(f.world, f.rng, f.time);
    invalid.timeline.pending.clear();
    const auto before = save(f.world, f.rng, f.time);
    EXPECT_EQ(CampaignPersistence::restore(invalid, f.world, f.rng, f.time), CampaignArchiveStatus::invalid_timeline);
    EXPECT_EQ(save(f.world, f.rng, f.time).bytes, before.bytes);
    auto bad_crc = before.bytes;
    bad_crc.back() ^= 1U;
    EXPECT_EQ(CampaignPersistence::load(bad_crc, f.world, f.rng, f.time), CampaignArchiveStatus::checksum_mismatch);
    EXPECT_EQ(save(f.world, f.rng, f.time).bytes, before.bytes);
    auto foreign_tag = before.bytes;
    foreign_tag[8] = 6;
    const auto crc = detail::save_checksum(std::span{foreign_tag}.first(foreign_tag.size() - 4));
    for (unsigned i = 0; i != 4; ++i)
        foreign_tag[foreign_tag.size() - 4 + i] = static_cast<std::uint8_t>(crc >> (8 * i));
    EXPECT_EQ(CampaignPersistence::load(foreign_tag, f.world, f.rng, f.time), CampaignArchiveStatus::invalid_timeline);
    EXPECT_EQ(save(f.world, f.rng, f.time).bytes, before.bytes);
}
TEST(AgendaI4, IndependentGoldenKeepsProposalAndDeadline) {
    std::ifstream input{CORERPG_SOURCE_DIR "/tests/fixtures/agenda-v7-golden.hex"};
    std::vector<std::uint8_t> bytes;
    for (unsigned byte; input >> std::hex >> byte;) bytes.push_back(static_cast<std::uint8_t>(byte));
    ASSERT_FALSE(bytes.empty());
    Fixture f;
    ASSERT_EQ(CampaignPersistence::load(bytes, f.world, f.rng, f.time), CampaignArchiveStatus::success);
    EXPECT_EQ(save(f.world, f.rng, f.time).bytes, bytes);
    ASSERT_EQ(f.time.commitment(1)->state, CommitmentState::proposed);
    EXPECT_EQ(f.time.commitment(1)->stages, 2U);
    EXPECT_EQ(f.time.find(2)->receipt.state, TimedState::pending);
    f.run(9);
    EXPECT_EQ(f.time.commitment(1)->state, CommitmentState::expired);
}

} // namespace
