#include "fixtures/agenda_i2_fixture.hpp"
#include "../src/persistence_internal.hpp"

#include <gtest/gtest.h>
#include <algorithm>
#include <array>
#include <fstream>

namespace {
using namespace agenda_fixture;

TEST(AgendaI2, SameTickPreemptionAndIndependentLegacyOrder) {
    namespace fixture = composite_fixture;
    WorldState world;
    RandomStreams rng{91};
    Timeline time;
    const auto profile = fixture::profile();
    ASSERT_TRUE(enable_typed(world, rng, time, profile));
    ASSERT_TRUE(enable_lifecycle(world, rng, time, &profile));
    auto autonomous = transfer(1, AgendaClass::autonomous, profile);
    auto revoked = transfer(2, AgendaClass::autonomous, profile);
    auto independent = transfer(3, AgendaClass::legacy, profile);
    auto later = transfer(4, AgendaClass::autonomous, profile);
    std::get<AgendaTransfer>(independent.payload).principal = 51;
    std::get<AgendaTransfer>(later.payload).principal = 52;
    const auto revoke = control(5, 5, fixture::actor, AgendaControlKind::revoke, 2);
    const auto cancel = control(6, 5, fixture::actor, AgendaControlKind::cancel, 1);
    const auto repeat = control(7, 5, fixture::actor, AgendaControlKind::revoke, 2);
    for (const auto* request : std::array<const AgendaRequest*, 7>{
            &autonomous, &revoked, &independent, &later, &revoke, &cancel, &repeat}) {
        ASSERT_EQ(time.schedule(world, *request), TimelineStatus::completed);
    }
    const auto before = save(world, rng, time);
    EXPECT_EQ(time.advance(world, rng, 8).status, TimelineStatus::authorization_required);
    EXPECT_EQ(save(world, rng, time).bytes, before.bytes);
    const std::array<std::uint64_t, 7> order{5, 6, 7, 3, 1, 2, 4};
    const std::array states{TimedState::accepted, TimedState::accepted, TimedState::no_change,
                            TimedState::accepted, TimedState::cancelled, TimedState::cancelled,
                            TimedState::accepted};
    for (std::size_t i = 0; i < order.size(); ++i) {
        const auto result = time.advance(world, rng, 8, AgendaWorkBudget{1, 1, 1}, allow);
        ASSERT_EQ(result.processed, 1U);
        EXPECT_EQ(result.events, 1U);
        EXPECT_EQ(time.snapshot().frontier->id, order[i]);
        EXPECT_EQ(time.find(order[i])->receipt.state, states[i]);
        EXPECT_EQ(time.now(), result.more ? 5U : 8U);
    }
    EXPECT_EQ(time.find(1)->receipt.intervention, 5U);
    EXPECT_EQ(time.find(2)->receipt.intervention, 5U);
    EXPECT_EQ(fixture::number(typed::TypedState::property(world, fixture::actor, fixture::balance)), 90U);
    EXPECT_EQ(rng.stream_count(), 0U);
    const auto after = save(world, rng, time);
    ASSERT_EQ(after.status, CampaignArchiveStatus::success);
    EXPECT_EQ(CampaignPersistence::load_typed(after.bytes, world, rng, time, profile), CampaignArchiveStatus::success);
    EXPECT_EQ(save(world, rng, time).bytes, after.bytes);
}

TEST(AgendaI2, ExpirationAuthorityRetryAndConsolidatedCause) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_lifecycle(world, rng, time));
    auto initial = legacy(1, 2, actor, StreamRollAction{7, 0, UINT64_MAX});
    initial.lifecycle.emplace();
    initial.lifecycle->expires_at = 2;
    initial.lifecycle->attempt = AgendaAttempt{0, 1, 1};
    ASSERT_EQ(time.schedule(world, initial), TimelineStatus::completed);
    auto blocked = legacy(2, 2, actor, StreamRollAction{7, 0, UINT64_MAX});
    blocked.causes = {{1, CauseKind::requires_success}};
    ASSERT_EQ(time.schedule(world, blocked), TimelineStatus::completed);
    const auto first = time.advance(world, rng, 2, AgendaWorkBudget{64, 0, 64}, allow);
    ASSERT_EQ(first.status, TimelineStatus::completed);
    EXPECT_EQ(first.effects, 0U);
    EXPECT_EQ(time.find(1)->receipt.state, TimedState::expired);
    EXPECT_EQ(time.find(2)->receipt.state, TimedState::causal_rejected);
    EXPECT_EQ(rng.stream_count(), 0U);

    auto retry = legacy(3, 3, actor, StreamRollAction{7, 0, UINT64_MAX});
    retry.lifecycle.emplace();
    retry.lifecycle->attempt = AgendaAttempt{1, 2, 1};
    retry.causes = {{1, CauseKind::association}, {2, CauseKind::association}};
    ASSERT_EQ(time.schedule(world, retry), TimelineStatus::completed);
    const auto deny = +[](const WorldState&, const AgendaRequest&, const AgendaRecord*) noexcept { return false; };
    ASSERT_EQ(time.advance(world, rng, 3, AgendaWorkBudget{64, 0, 64}, deny).processed, 1U);
    EXPECT_EQ(time.find(3)->receipt.state, TimedState::rejected);
    EXPECT_EQ(rng.stream_count(), 0U);
    const auto checkpoint = save(world, rng, time);
    ASSERT_EQ(CampaignPersistence::load(checkpoint.bytes, world, rng, time), CampaignArchiveStatus::success);

    auto final = retry;
    final.key = {4, AgendaClass::legacy, 4};
    EXPECT_EQ(time.schedule(world, final), TimelineStatus::invalid_request); // Reject sibling after restore.
    final.lifecycle->attempt = AgendaAttempt{3, 3, 2};
    final.causes = {{3, CauseKind::association}};
    EXPECT_EQ(time.schedule(world, final), TimelineStatus::invalid_request); // Root is durable.
    final.lifecycle->attempt->root = 1;
    ASSERT_EQ(time.schedule(world, final), TimelineStatus::completed);
    EXPECT_EQ(time.advance(world, rng, 9, AgendaWorkBudget{64, 0, 64}, allow).status, TimelineStatus::effect_limit);
    EXPECT_EQ(time.now(), 3U);
    EXPECT_EQ(time.advance(world, rng, 9, AgendaWorkBudget{64, 64, 0}, allow).status, TimelineStatus::event_limit);
    EXPECT_EQ(time.now(), 3U);
    ASSERT_EQ(time.advance(world, rng, 9, AgendaWorkBudget{}, allow).processed, 1U);
    ASSERT_TRUE(time.event(4));
    EXPECT_EQ(time.event(4)->transaction(), 4U);
    RandomStreams oracle{42};
    EXPECT_EQ(time.find(4)->receipt.roll, oracle.stream(7).next());
    const auto completed = save(world, rng, time);
    ASSERT_EQ(CampaignPersistence::load(completed.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(time.schedule(world, final), TimelineStatus::no_change);
    final.key.id = 5;
    final.key.due = 10;
    final.lifecycle->attempt = AgendaAttempt{4, 4, 1};
    final.causes = {{4, CauseKind::association}};
    EXPECT_EQ(time.schedule(world, final), TimelineStatus::invalid_request);
    EXPECT_EQ(save(world, rng, time).bytes, completed.bytes);
}

TEST(AgendaI2, InterruptBeforeAndAfterCommitAndResumeFromCheckpoint) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    const auto destination = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_lifecycle(world, rng, time));
    const auto before = legacy(1, 2, actor, StreamRollAction{27, 0, UINT64_MAX});
    ASSERT_EQ(time.schedule(world, before), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, control(2, 1, actor, AgendaControlKind::interrupt_before, 1)),
              TimelineStatus::completed);
    EXPECT_EQ(time.advance(world, rng, 1, AgendaWorkBudget{1, 0, 1}, allow).processed, 1U);
    EXPECT_EQ(time.find(1)->receipt.state, TimedState::pending);
    EXPECT_EQ(time.effective_state(1), TimedState::cancelled);
    auto checkpoint = legacy(3, 2, actor, PlaceEntityAction{actor, destination});
    ASSERT_EQ(time.schedule(world, checkpoint), TimelineStatus::completed);
    EXPECT_EQ(time.advance(world, rng, 2).processed, 2U);
    EXPECT_EQ(time.find(1)->receipt.state, TimedState::cancelled);
    EXPECT_FALSE(rng.contains_stream(27));
    EXPECT_EQ(world.container_of(actor).container, destination);

    auto next = legacy(4, 5, actor, RemoveContainmentAction{actor});
    next.causes = {{3, CauseKind::requires_success}};
    ASSERT_EQ(time.schedule(world, next), TimelineStatus::completed);
    EXPECT_EQ(time.schedule(world, control(5, 2, actor, AgendaControlKind::interrupt_after, 4, 3)),
              TimelineStatus::invalid_request); // Urgency cannot insert before a confirmed checkpoint.
    const auto interrupt = control(5, 3, actor, AgendaControlKind::interrupt_after, 4, 3);
    const auto previous = time.find(3)->receipt;
    ASSERT_EQ(time.schedule(world, interrupt), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 3, AgendaWorkBudget{}, allow).processed, 1U);
    auto recovery = legacy(6, 4, actor, StreamRollAction{28, 0, UINT64_MAX});
    recovery.causes = {{3, CauseKind::requires_success}, {5, CauseKind::requires_success}};
    ASSERT_EQ(time.schedule(world, recovery), TimelineStatus::completed);
    EXPECT_EQ(time.advance(world, rng, 5).processed, 2U);
    EXPECT_EQ(time.find(4)->receipt.state, TimedState::cancelled);
    EXPECT_EQ(time.find(4)->receipt.intervention, 5U);
    EXPECT_EQ(time.find(3)->receipt, previous);
    EXPECT_EQ(world.container_of(actor).container, destination);
    EXPECT_TRUE(rng.contains_stream(28));
    EXPECT_EQ(time.schedule(world, interrupt), TimelineStatus::no_change);
    EXPECT_EQ(time.schedule(world, control(7, 4, actor, AgendaControlKind::interrupt_before, 6)),
              TimelineStatus::invalid_request);
}

TEST(AgendaI2, RestoreFanoutAndInvalidateSessionWithoutLeakingPrivateCauses) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto observer = world.create_entity();
    const auto witness = world.create_entity();
    const auto hidden = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_lifecycle(world, rng, time));
    const auto private_action = legacy(1, 1, hidden, StreamRollAction{1, 0, UINT64_MAX});
    auto notification = legacy(2, 1, hidden, StreamRollAction{1, 0, UINT64_MAX});
    notification.causes = {{1, CauseKind::association}};
    notification.lifecycle.emplace();
    notification.lifecycle->recipients = {observer, witness};
    ASSERT_EQ(time.schedule(world, private_action), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, notification), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 1, AgendaWorkBudget{}, allow).events, 2U);

    auto session = time.open_observation_session(observer);
    auto third_party = time.open_observation_session(hidden);
    ASSERT_TRUE(session && third_party);
    EXPECT_FALSE(time.poll_propagation(0).delivery);
    const auto skip = time.poll_propagation(1);
    EXPECT_EQ(skip.examined, 1U);
    EXPECT_TRUE(skip.more);
    EXPECT_FALSE(skip.delivery);
    const auto first = time.poll_propagation(1).delivery;
    ASSERT_TRUE(first);
    ASSERT_EQ(first->recipient, observer);
    const auto project = +[](const WorldState&, EntityId, AgendaEvent) noexcept { return true; };
    const auto deny = +[](const WorldState&, EntityId, AgendaEvent) noexcept { return false; };
    auto forged = *first;
    forged.event = private_action.key.id;
    EXPECT_FALSE(time.observe(world, *session, forged, project)); // Private and nonexistent behave alike.
    forged.event = 999;
    EXPECT_FALSE(time.observe(world, *session, forged, project));
    EXPECT_FALSE(time.observe(world, *third_party, *first, project));
    EXPECT_FALSE(time.observe(world, *session, *first, deny));
    const auto notice = time.observe(world, *session, *first, project);
    ASSERT_TRUE(notice);
    EXPECT_EQ(time.observe(world, *session, *first, project), notice);
    EXPECT_FALSE(time.observe(world, *session, *first, deny)); // Recheck even on redelivery.
    const auto before_ack = save(world, rng, time);
    EXPECT_TRUE(time.ack_observation(*session, *notice));
    EXPECT_FALSE(time.ack_observation(*third_party, *notice));
    EXPECT_FALSE(time.observe(world, *session, *first, project));
    EXPECT_EQ(save(world, rng, time).bytes, before_ack.bytes); // Session ACK is outside the root.
    EXPECT_EQ(time.ack_propagation(*first), TimelineStatus::completed);
    EXPECT_EQ(time.ack_propagation(*first), TimelineStatus::no_change);
    const auto checkpoint = save(world, rng, time);
    ASSERT_EQ(checkpoint.status, CampaignArchiveStatus::success);
    const auto second = time.poll_propagation(1).delivery;
    ASSERT_TRUE(second);
    EXPECT_EQ(second->recipient, witness);
    EXPECT_EQ(second->event, first->event);
    ASSERT_EQ(CampaignPersistence::load(checkpoint.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_FALSE(time.ack_observation(*session, *notice));
    EXPECT_FALSE(time.observe(world, *session, *first, project));
    EXPECT_EQ(time.ack_propagation(*second), TimelineStatus::invalid_request);
    const auto replay = time.poll_propagation(1).delivery;
    ASSERT_TRUE(replay);
    EXPECT_EQ(replay->cursor, second->cursor);
    EXPECT_EQ(replay->recipient, second->recipient);
    auto restored_session = time.open_observation_session(witness);
    ASSERT_TRUE(restored_session);
    const auto restored_notice = time.observe(world, *restored_session, *replay, project);
    ASSERT_TRUE(restored_notice);
    EXPECT_NE(restored_notice, notice);
    const auto objective = Persistence::serialize(Persistence::capture(world, rng)).bytes;
    const auto terminal = time.find(notification.key.id)->receipt;
    EXPECT_EQ(time.ack_propagation(*replay), TimelineStatus::completed);
    EXPECT_EQ(Persistence::serialize(Persistence::capture(world, rng)).bytes, objective);
    EXPECT_EQ(time.find(notification.key.id)->receipt, terminal);
    EXPECT_FALSE(time.poll_propagation(1).more);
    time.close_observation_session(*restored_session);
    EXPECT_FALSE(time.ack_observation(*restored_session, *restored_notice));
}

TEST(AgendaI2, DifferentBudgetsAndMidHorizonRestoreHaveIdenticalTraceAndRoot) {
    WorldState source;
    RandomStreams source_rng{42};
    Timeline source_time;
    const auto actor = source.create_entity();
    ASSERT_TRUE(enable(source, source_rng, source_time));
    ASSERT_TRUE(enable_lifecycle(source, source_rng, source_time));
    std::vector<AgendaKey> ordered;
    for (std::uint64_t id = 1; id <= 24; ++id) {
        auto action = legacy(id, id % 4 + 2, actor, StreamRollAction{11, 0, UINT64_MAX});
        if (id % 7 == 0) action.lifecycle.emplace().expires_at = action.key.due;
        ASSERT_EQ(source_time.schedule(source, action), TimelineStatus::completed);
        ordered.push_back(action.key);
    }
    for (std::uint64_t id = 25; id <= 30; ++id) {
        const auto action = control(id, id % 3 + 1, actor, AgendaControlKind::cancel, id - 24);
        ASSERT_EQ(source_time.schedule(source, action), TimelineStatus::completed);
        ordered.push_back(action.key);
    }
    std::ranges::sort(ordered);
    const auto checkpoint = save(source, source_rng, source_time);
    ASSERT_EQ(source_time.advance(source, source_rng, 30, AgendaWorkBudget{}, allow).processed, ordered.size());
    const auto expected = save(source, source_rng, source_time);
    ASSERT_EQ(expected.status, CampaignArchiveStatus::success);

    WorldState split;
    RandomStreams split_rng{0};
    Timeline split_time;
    ASSERT_EQ(CampaignPersistence::load(checkpoint.bytes, split, split_rng, split_time), CampaignArchiveStatus::success);
    RandomStreams oracle{42};
    for (const auto& key : ordered) {
        const auto step = split_time.advance(split, split_rng, 30, AgendaWorkBudget{9, 1, 1}, allow);
        ASSERT_EQ(step.processed, 1U);
        EXPECT_EQ(split_time.snapshot().frontier, key);
        const auto& receipt = split_time.find(key.id)->receipt;
        EXPECT_EQ(receipt, source_time.find(key.id)->receipt);
        if (receipt.roll) { EXPECT_EQ(receipt.roll, oracle.stream(11).next()); }
        const auto part = save(split, split_rng, split_time);
        ASSERT_EQ(CampaignPersistence::load(part.bytes, split, split_rng, split_time), CampaignArchiveStatus::success);
    }
    EXPECT_EQ(save(split, split_rng, split_time).bytes, expected.bytes);
}

TEST(AgendaI2, ExplicitMigrationPreservesHistoricalPrefixAndChecksNewWire) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_EQ(time.schedule(world, legacy(1, 1, actor, StreamRollAction{4, 0, UINT64_MAX})), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 1).processed, 1U);
    auto pending = legacy(2, 2, actor, StreamRollAction{4, 0, UINT64_MAX});
    pending.causes = {{1, CauseKind::requires_success}};
    ASSERT_EQ(time.schedule(world, pending), TimelineStatus::completed);
    const auto v4 = save(world, rng, time);
    ASSERT_EQ(v4.bytes[8], 4U);
    const auto previous = time.find(1)->receipt;
    ASSERT_TRUE(enable_lifecycle(world, rng, time));
    EXPECT_FALSE(time.event(1));
    EXPECT_EQ(time.find(1)->receipt, previous);
    EXPECT_EQ(time.advance(world, rng, 2).processed, 1U);
    ASSERT_TRUE(time.event(2));
    EXPECT_EQ(time.event(2)->transaction(), 2U);
    const auto v5 = save(world, rng, time);
    ASSERT_EQ(v5.status, CampaignArchiveStatus::success);
    ASSERT_EQ(v5.bytes[8], 5U);
    auto corrupt = v5.bytes;
    corrupt[200] = 2; // The cursor cannot overrun the one event emitted since migration.
    corrupt.resize(corrupt.size() - 4);
    corerpg::detail::append_integer(corrupt, corerpg::detail::save_checksum(corrupt), 4);
    EXPECT_EQ(CampaignPersistence::load(corrupt, world, rng, time), CampaignArchiveStatus::invalid_timeline);
    EXPECT_EQ(save(world, rng, time).bytes, v5.bytes);
    EXPECT_EQ(CampaignPersistence::load(v4.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(save(world, rng, time).bytes, v4.bytes);
    EXPECT_FALSE(time.event(1));
    EXPECT_FALSE(time.event(2));
    EXPECT_EQ(time.advance(world, rng, 2).processed, 1U);
    EXPECT_EQ(time.find(1)->receipt, previous);
}
TEST(AgendaI2, IndependentGoldenAndMalformedLifecycle) {
    std::ifstream file{CORERPG_SOURCE_DIR "/tests/fixtures/agenda-v5-golden.hex"};
    std::vector<std::uint8_t> expected;
    unsigned byte;
    while (file >> std::hex >> byte) expected.push_back(static_cast<std::uint8_t>(byte));
    ASSERT_FALSE(expected.empty());
    WorldState world;
    RandomStreams rng{0};
    Timeline time;
    ASSERT_EQ(CampaignPersistence::load(expected, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(save(world, rng, time).bytes, expected);
    ASSERT_TRUE(time.event(2));
    EXPECT_EQ(time.event(2)->record.receipt.state, TimedState::accepted);
    ASSERT_TRUE(time.event(1));
    EXPECT_EQ(time.event(1)->record.receipt.state, TimedState::cancelled);
    EXPECT_EQ(time.event(1)->record.receipt.intervention, 2U);
    EXPECT_FALSE(time.event(1)->transaction());
    const auto delivery = time.poll_propagation(1).delivery;
    ASSERT_TRUE(delivery);
    EXPECT_EQ(delivery->recipient, EntityId{2});
    for (std::size_t length = 0; length < expected.size(); ++length)
        EXPECT_NE(CampaignPersistence::deserialize(std::span{expected}.first(length)).status,
                  CampaignArchiveStatus::success) << length;
    for (const auto offset : {16U, 192U, 208U, 271U, 304U, 326U, 373U, 405U}) {
        auto wrong = expected;
        wrong[offset] ^= 0x80;
        wrong.resize(wrong.size() - 4);
        corerpg::detail::append_integer(wrong, corerpg::detail::save_checksum(wrong), 4);
        EXPECT_NE(CampaignPersistence::load(wrong, world, rng, time), CampaignArchiveStatus::success) << offset;
        EXPECT_EQ(save(world, rng, time).bytes, expected);
    }
}
TEST(AgendaI2, ReceiptSpaceIsReservedBeforeAdmissionAndMigration) {
    for (const std::uint64_t capacity : {95, 96, 97}) {
        WorldState world;
        RandomStreams rng{42};
        Timeline time;
        const auto actor = world.create_entity();
        AgendaConfig config;
        config.entry_bytes = capacity;
        ASSERT_TRUE(enable(world, rng, time, config));
        ASSERT_TRUE(enable_lifecycle(world, rng, time));
        const auto request = legacy(1, 1, actor, RemoveContainmentAction{actor});
        const auto added = time.schedule(world, request);
        if (capacity < 96) {
            EXPECT_EQ(added, TimelineStatus::limit_exceeded);
            EXPECT_EQ(time.pending_count(), 0U);
        } else {
            ASSERT_EQ(added, TimelineStatus::completed);
            EXPECT_EQ(time.advance(world, rng, 1).processed, 1U);
            EXPECT_EQ(time.schedule(world, legacy(2, 2, actor, RemoveContainmentAction{actor})),
                      TimelineStatus::limit_exceeded);
            EXPECT_EQ(time.schedule(world, request), TimelineStatus::no_change);
        }
        EXPECT_EQ(save(world, rng, time).status, CampaignArchiveStatus::success);
    }
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    AgendaConfig v4;
    v4.entry_bytes = 88;
    ASSERT_TRUE(enable(world, rng, time, v4));
    ASSERT_EQ(time.schedule(world, legacy(1, 1, actor, RemoveContainmentAction{actor})), TimelineStatus::completed);
    const auto source = save(world, rng, time);
    EXPECT_FALSE(enable_lifecycle(world, rng, time));
    EXPECT_EQ(save(world, rng, time).bytes, source.bytes);
}
TEST(AgendaI2, AncientTerminalAndRetrySurviveBeyondHistoricalRecordLimit) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_lifecycle(world, rng, time));
    const auto first = legacy(1, 1, actor, RemoveContainmentAction{actor});
    ASSERT_EQ(time.schedule(world, first), TimelineStatus::completed);
    for (std::uint64_t id = 2; id <= 4097; ++id) {
        auto action = legacy(id, 1, actor, RemoveContainmentAction{actor});
        action.causes = {{1, CauseKind::requires_success}};
        ASSERT_EQ(time.schedule(world, action), TimelineStatus::completed);
    }
    ASSERT_EQ(time.advance(world, rng, 1, 4097).processed, 4097U);
    EXPECT_EQ(time.poll_propagation(64).examined, 64U);
    const auto checkpoint = save(world, rng, time);
    ASSERT_EQ(checkpoint.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load(checkpoint.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(time.terminal_count(), 4097U);
    EXPECT_EQ(time.schedule(world, first), TimelineStatus::no_change);
    auto successor = legacy(4098, 2, actor, StreamRollAction{7, 0, UINT64_MAX});
    successor.causes = {{1, CauseKind::requires_success}, {4097, CauseKind::association}};
    ASSERT_EQ(time.schedule(world, successor), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 2).processed, 1U);
    ASSERT_TRUE(time.event(1));
    ASSERT_TRUE(time.event(4098));
    EXPECT_EQ(time.event(4098)->transaction(), 4098U);
}
TEST(AgendaI2, CopyOfPendingTimelinePublishesItsOwnPrefix) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_lifecycle(world, rng, time));
    ASSERT_EQ(time.schedule(world, legacy(1, 1, actor, StreamRollAction{7, 0, UINT64_MAX})),
              TimelineStatus::completed);
    auto copied_time = time;
    auto copied_world = world;
    auto copied_rng = rng;
    ASSERT_EQ(copied_time.advance(copied_world, copied_rng, 1).events, 1U);
    EXPECT_EQ(time.pending_count(), 1U);
    EXPECT_EQ(rng.stream_count(), 0U);
    ASSERT_EQ(time.advance(world, rng, 1).events, 1U);
    EXPECT_EQ(save(world, rng, time).bytes, save(copied_world, copied_rng, copied_time).bytes);
}
} // namespace
