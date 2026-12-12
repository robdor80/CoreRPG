#include "fixtures/agenda_i3_fixture.hpp"
#include "fixtures/temporal_reference.hpp"
#include "../src/agenda_internal.hpp"
#include "../src/persistence_internal.hpp"

#include <gtest/gtest.h>
#include <algorithm>
#include <fstream>

namespace {
using namespace agenda_fixture;

TEST(AgendaI3, RateChangeRetimesMandatoryCrossingAndQueriesArePure) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_temporal(world, rng, time));
    const auto row = temporal_row(actor, 1, 100, 10, 0, 1000, {150});
    EXPECT_EQ(time.enroll_temporal(world, row, nullptr), TimelineStatus::authorization_required);
    EXPECT_EQ(time.enroll_temporal(world, row, +[](const WorldState&, const TemporalEnrollment&) noexcept {
        return false;
    }), TimelineStatus::invalid_request);
    ASSERT_EQ(time.enroll_temporal(world, row, allow_enrollment), TimelineStatus::completed);
    EXPECT_EQ(time.temporal_frontier(row.identity), 5U);
    const auto change = temporal_change(1, 3, actor, row.identity, 0, 5, 0, 1000);
    ASSERT_EQ(time.schedule(world, change), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 4, AgendaWorkBudget{}, allow).processed, 1U);
    EXPECT_EQ(time.snapshot().anchors.front().definition.value, 130);
    EXPECT_EQ(time.temporal_frontier(row.identity), 7U);
    const auto before = save(world, rng, time);
    ASSERT_EQ(before.status, CampaignArchiveStatus::success);
    for (int i = 0; i < 32; ++i) {
        EXPECT_EQ(time.temporal_value(row.identity, 4), 135);
        EXPECT_FALSE(time.temporal_value(row.identity, 5));
    }
    EXPECT_EQ(save(world, rng, time).bytes, before.bytes);
    EXPECT_EQ(rng.stream_count(), 0U);
    ASSERT_EQ(CampaignPersistence::load(before.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(save(world, rng, time).bytes, before.bytes);
    const auto result = time.advance(world, rng, 100, AgendaWorkBudget{}, allow);
    ASSERT_EQ(result.processed, 1U);
    EXPECT_EQ(result.effects, 0U);
    EXPECT_EQ(result.events, 1U);
    ASSERT_TRUE(time.event(2));
    EXPECT_EQ(time.event(2)->tick(), 7U);
    EXPECT_FALSE(time.event(2)->transaction());
    EXPECT_EQ(time.find(2)->request.causes, (std::vector{AgendaCause{1, CauseKind::association}}));
    EXPECT_FALSE(time.temporal_frontier(row.identity));
}

TEST(AgendaI3, ThresholdTiesStayOrderedAcrossRestoreAndRevocation) {
    WorldState world;
    RandomStreams rng{19};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_temporal(world, rng, time));
    const auto first = temporal_row(actor, 2, 0, 10, 0, 100, {11, 13});
    const auto second = temporal_row(actor, 1, 20, -10, 0, 100, {1, 3});
    ASSERT_EQ(time.enroll_temporal(world, first, allow_enrollment), TimelineStatus::completed);
    ASSERT_EQ(time.enroll_temporal(world, second, allow_enrollment), TimelineStatus::completed);
    const auto revocable = temporal_change(1, 2, actor, first.identity, 0, 5, 0, 100);
    ASSERT_EQ(time.schedule(world, revocable), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, control(2, 2, actor, AgendaControlKind::revoke, 1)), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, control(3, 2, actor, AgendaControlKind::revoke, 1)), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, legacy(4, 2, actor, StreamRollAction{7, 0, UINT64_MAX})), TimelineStatus::completed);
    const auto initial = save(world, rng, time);
    ASSERT_EQ(initial.status, CampaignArchiveStatus::success);
    EXPECT_EQ(time.advance(world, rng, 4, AgendaWorkBudget{0, 0, 0}, allow).status, TimelineStatus::action_limit);
    EXPECT_EQ(time.advance(world, rng, 4, AgendaWorkBudget{4, 4, 4}, allow).processed, 4U);
    ASSERT_TRUE(time.continuation());
    EXPECT_EQ(time.continuation()->next.priority, AgendaClass::temporal_crossing);
    EXPECT_EQ(time.find(2)->receipt.state, TimedState::accepted);
    EXPECT_EQ(time.find(3)->receipt.state, TimedState::no_change);
    EXPECT_FALSE(time.temporal_value(first.identity, 2));
    const auto checkpoint = save(world, rng, time);
    ASSERT_EQ(checkpoint.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load(checkpoint.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(save(world, rng, time).bytes, checkpoint.bytes);
    for (int i = 0; i < 4; ++i)
        ASSERT_EQ(time.advance(world, rng, 4, AgendaWorkBudget{1, 0, 1}, allow).processed, 1U);
    const auto paused = time.advance(world, rng, 4, AgendaWorkBudget{7, 7, 7}, allow);
    EXPECT_EQ(paused.processed, 0U);
    EXPECT_EQ(time.find(1)->receipt.state, TimedState::cancelled);
    EXPECT_EQ(time.find(1)->receipt.intervention, 2U);
    RandomStreams expected_rng{19};
    EXPECT_EQ(time.find(4)->receipt.roll, expected_rng.stream(7).next());
    EXPECT_EQ(std::get<AgendaTemporalCrossing>(time.find(5)->request.payload).subsystem, 2U);
    EXPECT_EQ(std::get<AgendaTemporalCrossing>(time.find(6)->request.payload).threshold, 13);
    EXPECT_EQ(std::get<AgendaTemporalCrossing>(time.find(7)->request.payload).subsystem, 1U);
    EXPECT_EQ(std::get<AgendaTemporalCrossing>(time.find(8)->request.payload).threshold, 3);
    const auto final = save(world, rng, time);
    ASSERT_EQ(final.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load(initial.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(time.advance(world, rng, 4, AgendaWorkBudget{}, allow).processed, 8U);
    EXPECT_EQ(save(world, rng, time).bytes, final.bytes);
}

TEST(AgendaI3, SharedDependenciesRespectReplacementAndDisabledProfiles) {
    WorldState world;
    RandomStreams rng{5};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_temporal(world, rng, time));
    const auto first = temporal_row(actor, 1, 9, 2, 0, 10, {}, {5, 7});
    const auto second = temporal_row(actor, 2, 9, 2, 0, 10, {}, {5});
    auto disabled = temporal_row(actor, 3, 9, 2, 0, 10, {}, {5});
    disabled.rule.enabled = false;
    for (const auto& row : {first, second, disabled})
        ASSERT_EQ(time.enroll_temporal(world, row, allow_enrollment), TimelineStatus::completed);
    EXPECT_EQ(time.temporal_subscription_count(), 3U);
    auto rebind = temporal_change(1, 2, actor, first.identity, 0, -3, 0, 10);
    auto& payload = std::get<AgendaTemporalChange>(rebind.payload);
    payload.replace_dependencies = true;
    payload.dependencies = {7, 9};
    ASSERT_EQ(time.schedule(world, rebind), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, temporal_change(2, 2, actor, {}, 5, 0, 0, 8)), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, temporal_change(3, 4, actor, {}, 9, 1, 0, 10)), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 3, AgendaWorkBudget{}, allow).processed, 2U);
    EXPECT_EQ(time.temporal_value(first.identity, 3), 7);
    EXPECT_EQ(time.temporal_value(second.identity, 3), 8);
    EXPECT_EQ(time.temporal_value(disabled.identity, 3), 9);
    EXPECT_EQ(time.temporal_subscription_count(), 3U);
    const auto checkpoint = save(world, rng, time);
    ASSERT_EQ(checkpoint.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load(checkpoint.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(time.temporal_subscription_count(), 3U);
    ASSERT_EQ(time.advance(world, rng, 5, AgendaWorkBudget{}, allow).processed, 1U);
    EXPECT_EQ(time.temporal_value(first.identity, 5), 5);
    EXPECT_EQ(time.temporal_value(second.identity, 5), 8);
    EXPECT_EQ(time.temporal_value(disabled.identity, 5), 9);
}

TEST(AgendaI3, IndependentDifferentialAcrossHorizonsPartitionsAndRestore) {
    WorldState world;
    RandomStreams rng{2026};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_temporal(world, rng, time));
    const std::array rows{
        temporal_row(actor, 1, 0, 2, -100, 200, {-3, 10, 11, 130}),
        temporal_row(actor, 2, 99, -3, -120, 200, {-10, 0, 7, 50}),
        temporal_row(actor, 3, INT64_MIN, INT64_MAX, INT64_MIN, INT64_MAX, {-1, 0, 1, INT64_MAX}),
        temporal_row(actor, 4, INT64_MAX, INT64_MIN, INT64_MIN, INT64_MAX, {INT64_MIN, -2, -1, 0}),
        temporal_row(actor, 5, 55, 0, -100, 200, {100})};
    temporal_reference::Clock oracle;
    for (const auto& row : rows) {
        ASSERT_EQ(time.enroll_temporal(world, row, allow_enrollment), TimelineStatus::completed);
        const auto& rule = row.rule;
        oracle.instances.push_back({row.value, rule.rate, rule.minimum, rule.maximum, true,
            {rule.thresholds.begin(), rule.thresholds.begin() + rule.threshold_count}});
    }
    ASSERT_EQ(time.schedule(world, temporal_change(1, 5, actor, rows[0].identity, 0, -7, -100, 100)),
              TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, temporal_change(2, 20, actor, rows[1].identity, 0, 3, -90, 90)),
              TimelineStatus::completed);
    auto expiry = temporal_change(3, 31, actor, rows[0].identity, 0, 1, -100, 100);
    expiry.causes = {{1, CauseKind::requires_success}};
    ASSERT_EQ(time.schedule(world, expiry), TimelineStatus::completed);
    const auto initial = save(world, rng, time);
    ASSERT_EQ(initial.status, CampaignArchiveStatus::success);
    oracle.advance(5);
    oracle.change(0, -7, -100, 100);
    oracle.advance(20);
    oracle.change(1, 3, -90, 90);
    oracle.advance(31);
    oracle.change(0, 1, -100, 100);
    for (const auto day : {1U, 30U, 365U}) {
        const auto horizon = day * 1440U;
        oracle.advance(horizon);
        ASSERT_EQ(CampaignPersistence::load(initial.bytes, world, rng, time), CampaignArchiveStatus::success);
        EXPECT_EQ(time.advance(world, rng, horizon, AgendaWorkBudget{1024, 1024, 1024}, allow).status,
                  TimelineStatus::completed);
        const auto monolithic = save(world, rng, time);
        ASSERT_EQ(monolithic.status, CampaignArchiveStatus::success);
        std::vector<temporal_reference::Crossing> actual;
        for (const auto& terminal : time.snapshot().terminal) {
            if (const auto* crossing = std::get_if<AgendaTemporalCrossing>(&terminal.request.payload)) {
                const auto& thresholds = oracle.instances[crossing->slot].thresholds;
                const auto index = std::ranges::find(thresholds, crossing->threshold) - thresholds.begin();
                actual.push_back({terminal.request.key.due, crossing->slot, static_cast<std::size_t>(index),
                                  crossing->value, crossing->rising});
            }
        }
        EXPECT_EQ(actual, oracle.crossings);
        for (std::size_t i = 0; i < rows.size(); ++i) {
            EXPECT_EQ(time.temporal_value(rows[i].identity, horizon), oracle.instances[i].value);
            EXPECT_FALSE(time.temporal_frontier(rows[i].identity));
        }
        for (const auto budget : {1U, 7U, 64U, 0U}) {
            ASSERT_EQ(CampaignPersistence::load(initial.bytes, world, rng, time), CampaignArchiveStatus::success);
            unsigned batch{};
            for (const auto target : {2U, 5U, 16U, 31U, horizon / 2, horizon}) {
                while (true) {
                    const auto work = budget ? budget : (batch++ * 7U) % 13U;
                    const auto result = time.advance(world, rng, target, AgendaWorkBudget{work, work, work}, allow);
                    const auto partial = save(world, rng, time);
                    ASSERT_EQ(partial.status, CampaignArchiveStatus::success);
                    ASSERT_EQ(CampaignPersistence::load(partial.bytes, world, rng, time), CampaignArchiveStatus::success);
                    if (result.status == TimelineStatus::completed) break;
                    ASSERT_TRUE(result.more);
                    ASSERT_TRUE(result.status == TimelineStatus::action_limit);
                }
            }
            EXPECT_EQ(save(world, rng, time).bytes, monolithic.bytes);
        }
    }
}

TEST(AgendaI3, FullIntegerRangeAndClockLimit) {
    auto row = temporal_row(EntityId{1}, 1, INT64_MIN, 1, INT64_MIN, INT64_MAX, {INT64_MAX});
    auto anchor = TemporalAnchor{row, 0};
    EXPECT_EQ(detail::plan(anchor, 0).key->due, UINT64_MAX);
    EXPECT_EQ(detail::project(anchor, UINT64_MAX), INT64_MAX);
    EXPECT_EQ(detail::project(anchor, UINT64_MAX - 1), INT64_MAX - 1);
    anchor.tick = 1;
    EXPECT_FALSE(detail::plan(anchor, 0).key);
    EXPECT_EQ(detail::project(anchor, UINT64_MAX), INT64_MAX - 1);
    row.rule.rate = INT64_MIN;
    row.value = INT64_MAX;
    anchor = {row, 0, 1, 0, detail::sides(row)};
    EXPECT_EQ(detail::plan(anchor, 0).key->due, 1U);
    EXPECT_EQ(detail::project(anchor, 1), -1);
    EXPECT_EQ(detail::project(anchor, 2), INT64_MIN);
    EXPECT_EQ(detail::project(anchor, UINT64_MAX), INT64_MIN);
}

TEST(AgendaI3, TypedEffectsAndTemporalCrossingsShareTheSameAgenda) {
    WorldState world;
    RandomStreams rng{12};
    Timeline time;
    const auto profile = composite_fixture::profile();
    ASSERT_TRUE(enable_typed(world, rng, time, profile));
    ASSERT_TRUE(enable_temporal(world, rng, time, &profile));
    const auto actor = composite_fixture::actor;
    const auto row = temporal_row(actor, 1, 50, 10, 0, 200, {100});
    ASSERT_EQ(time.enroll_temporal(world, row, allow_enrollment), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, transfer(1, AgendaClass::autonomous, profile)), TimelineStatus::completed);
    auto change = temporal_change(2, 5, actor, row.identity, 0, -1, 0, 200);
    change.causes = {{1, CauseKind::requires_success}};
    ASSERT_EQ(time.schedule(world, change), TimelineStatus::completed);
    const auto first = time.advance(world, rng, 5, AgendaWorkBudget{2, 2, 2}, allow);
    ASSERT_EQ(first.processed, 2U);
    ASSERT_TRUE(first.more);
    ASSERT_TRUE(time.event(1));
    ASSERT_TRUE(time.event(3));
    EXPECT_EQ(time.event(1)->transaction(), 1U);
    EXPECT_FALSE(time.event(3)->transaction());
    const auto mid = save(world, rng, time);
    ASSERT_EQ(mid.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load_typed(mid.bytes, world, rng, time, profile), CampaignArchiveStatus::success);
    ASSERT_EQ(time.advance(world, rng, 6, AgendaWorkBudget{}, allow).processed, 2U);
    EXPECT_EQ(time.find(4)->request.causes, (std::vector{AgendaCause{2, CauseKind::association}}));
    EXPECT_EQ(time.temporal_value(row.identity, 6), 99);
    EXPECT_EQ(composite_fixture::number(typed::TypedState::property(world, actor, composite_fixture::balance)), 95U);
}
TEST(AgendaI3, IndependentGoldenRejectsCorruptAnchorsAndRestoresAtomically) {
    std::ifstream input{CORERPG_SOURCE_DIR "/tests/fixtures/agenda-v6-golden.hex"};
    std::vector<std::uint8_t> bytes;
    unsigned byte{};
    while (input >> std::hex >> byte) bytes.push_back(static_cast<std::uint8_t>(byte));
    ASSERT_FALSE(bytes.empty());
    WorldState world;
    RandomStreams rng{999};
    Timeline time;
    ASSERT_EQ(CampaignPersistence::load(bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(save(world, rng, time).bytes, bytes);
    ASSERT_TRUE(time.continuation());
    EXPECT_EQ(time.continuation()->next, (AgendaKey{2, AgendaClass::temporal_crossing, 1}));
    for (const std::size_t offset : {24U, 56U, 60U, 104U, 120U, 128U}) {
        auto wrong = bytes;
        const auto anchor = detail::archive_overhead(true, true) - 4 + 60;
        wrong[anchor + offset] ^= 0xFF;
        wrong.resize(wrong.size() - 4);
        detail::append_integer(wrong, detail::save_checksum(wrong), 4);
        EXPECT_NE(CampaignPersistence::load(wrong, world, rng, time), CampaignArchiveStatus::success) << offset;
        EXPECT_EQ(save(world, rng, time).bytes, bytes);
    }
    ASSERT_EQ(time.advance(world, rng, 4, AgendaWorkBudget{1, 1, 1}, allow).processed, 1U);
    EXPECT_EQ(std::get<AgendaTemporalCrossing>(time.find(2)->request.payload).threshold, 13);
    EXPECT_EQ(time.temporal_value({EntityId{1}, 1}, 4), 40);
    EXPECT_EQ(rng.stream_count(), 0U);
}
TEST(AgendaI3, CrossingSpaceIsReservedBeforeEnrollmentAndCannotBeTakenByOtherWork) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    AgendaConfig config;
    config.entry_bytes = detail::temporal_anchor_bytes + detail::crossing_charge;
    ASSERT_TRUE(enable(world, rng, time, config));
    ASSERT_TRUE(enable_temporal(world, rng, time));
    const auto too_many = temporal_row(actor, 1, 0, 10, 0, 100, {10, 20});
    const auto before = save(world, rng, time);
    ASSERT_EQ(before.status, CampaignArchiveStatus::success);
    EXPECT_EQ(time.enroll_temporal(world, too_many, allow_enrollment), TimelineStatus::limit_exceeded);
    EXPECT_EQ(save(world, rng, time).bytes, before.bytes);
    const auto row = temporal_row(actor, 1, 0, 10, 0, 100, {10});
    ASSERT_EQ(time.enroll_temporal(world, row, allow_enrollment), TimelineStatus::completed);
    EXPECT_EQ(time.schedule(world, legacy(1, 1, actor, StreamRollAction{7, 0, UINT64_MAX})),
              TimelineStatus::limit_exceeded);
    EXPECT_EQ(time.advance(world, rng, UINT64_MAX, AgendaWorkBudget{}, allow).processed, 1U);
    EXPECT_EQ(time.temporal_value(row.identity, UINT64_MAX), 100);
    const auto end = save(world, rng, time);
    ASSERT_EQ(end.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load(end.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(save(world, rng, time).bytes, end.bytes);
}
TEST(AgendaI3, TenThousandSimultaneousCrossingsKeepOrderAndResolveOldCause) {
    constexpr std::size_t count = 10'000;
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    for (std::size_t id = 1; id <= count; ++id) ASSERT_EQ(world.create_entity(), EntityId{id});
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_temporal(world, rng, time));
    for (std::size_t id = count; id > 0; --id) {
        const auto row = temporal_row(EntityId{id}, 1, 0, 1, 0, 1, {1});
        ASSERT_EQ(time.enroll_temporal(world, row, allow_enrollment), TimelineStatus::completed);
    }
    const auto initial = save(world, rng, time);
    ASSERT_EQ(initial.status, CampaignArchiveStatus::success);
    const auto all = time.advance(world, rng, 1, AgendaWorkBudget{count, 0, count}, allow);
    ASSERT_EQ(all.processed, count);
    const auto expected = save(world, rng, time);
    ASSERT_EQ(expected.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load(initial.bytes, world, rng, time), CampaignArchiveStatus::success);
    auto partial = time.advance(world, rng, 1, AgendaWorkBudget{5001, 0, 5001}, allow);
    ASSERT_EQ(partial.processed, 5001U);
    ASSERT_TRUE(partial.more);
    const auto middle = save(world, rng, time);
    ASSERT_EQ(middle.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load(middle.bytes, world, rng, time), CampaignArchiveStatus::success);
    do {
        partial = time.advance(world, rng, 1, AgendaWorkBudget{64, 0, 64}, allow);
        ASSERT_GT(partial.processed, 0U);
    } while (partial.more);
    EXPECT_EQ(save(world, rng, time).bytes, expected.bytes);
    EXPECT_EQ(time.find(1)->request.actor, EntityId{count});
    EXPECT_EQ(time.find(count)->request.actor, EntityId{1});
    auto child = legacy(count + 1, 2, EntityId{1}, StreamRollAction{7, 0, UINT64_MAX});
    child.causes = {{1, CauseKind::requires_success}};
    ASSERT_EQ(time.schedule(world, child), TimelineStatus::completed);
    EXPECT_EQ(time.advance(world, rng, 2, AgendaWorkBudget{}, allow).processed, 1U);
    EXPECT_EQ(time.find(count + 1)->receipt.state, TimedState::accepted);
    RandomStreams oracle{42};
    EXPECT_EQ(time.find(count + 1)->receipt.roll, oracle.stream(7).next());
}
TEST(AgendaI3, HistoricalCrossingCannotFollowTheChangeThatClosedItsGeneration) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_temporal(world, rng, time));
    const auto row = temporal_row(actor, 1, 0, 1, 0, 100, {1});
    ASSERT_EQ(time.enroll_temporal(world, row, allow_enrollment), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, temporal_change(1, 2, actor, row.identity, 0, 0, 0, 100)),
              TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 4, AgendaWorkBudget{}, allow).processed, 2U);
    const auto original = save(world, rng, time);
    ASSERT_EQ(original.status, CampaignArchiveStatus::success);
    auto damaged = CampaignPersistence::capture(world, rng, time);
    ASSERT_EQ(damaged.timeline.anchors[0].generation, 2U);
    ASSERT_EQ(damaged.timeline.anchors[0].tick, 2U);
    auto& crossing = damaged.timeline.terminal[1].request;
    ASSERT_EQ(crossing.key.due, 1U);
    ASSERT_EQ(std::get<AgendaTemporalCrossing>(crossing.payload).generation, 1U);
    crossing.key.due = 3;
    damaged.timeline.frontier = crossing.key;

    auto bytes = original.bytes;
    const auto core = Persistence::serialize(damaged.campaign);
    ASSERT_EQ(core.status, PersistenceStatus::success);
    const auto crossing_due = detail::archive_overhead(true, true) - 4 + core.bytes.size() +
        detail::temporal_anchor_bytes + detail::request_size(damaged.timeline.terminal[0].request) +
        detail::agenda_receipt_size(true) + 8;
    ASSERT_EQ(bytes.at(crossing_due), 1U);
    ASSERT_EQ(bytes.at(64), 2U); // Frontier due
    ASSERT_EQ(bytes.at(72), 1U); // Frontier ID
    ASSERT_EQ(bytes.at(80), 4U); // Frontier class
    bytes[crossing_due] = 3;
    bytes[64] = 3;
    bytes[72] = 2;
    bytes[80] = 3;
    bytes.resize(bytes.size() - 4);
    detail::append_integer(bytes, detail::save_checksum(bytes), 4);

    constexpr auto invalid = CampaignArchiveStatus::invalid_timeline;
    EXPECT_EQ(CampaignPersistence::validate(damaged), invalid);
    EXPECT_EQ(CampaignPersistence::serialize(damaged).status, invalid);
    EXPECT_EQ(CampaignPersistence::deserialize(bytes).status, invalid);
    EXPECT_EQ(CampaignPersistence::restore(damaged, world, rng, time), invalid);
    EXPECT_EQ(save(world, rng, time).bytes, original.bytes);
    ASSERT_EQ(CampaignPersistence::load(original.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(CampaignPersistence::load(bytes, world, rng, time), invalid);
    EXPECT_EQ(save(world, rng, time).bytes, original.bytes);
}
TEST(AgendaI3, HistoricalCrossingsRetainTheirOwnChangeAndSubscriptionEpoch) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_temporal(world, rng, time));
    const auto a = temporal_row(actor, 1, 0, 1, 0, 100, {1}, {7});
    const auto b = temporal_row(actor, 2, 0, 0, 0, 100, {1}, {7});
    ASSERT_EQ(time.enroll_temporal(world, a, allow_enrollment), TimelineStatus::completed);
    ASSERT_EQ(time.enroll_temporal(world, b, allow_enrollment), TimelineStatus::completed);
    auto replacement = temporal_change(3, 3, actor, a.identity, 0, 1, 0, 100);
    auto& edit = std::get<AgendaTemporalChange>(replacement.payload);
    edit.replace_dependencies = true;
    edit.dependencies = {9};
    for (const auto& order : {temporal_change(1, 2, actor, {}, 7, -3, 0, 100),
                              temporal_change(2, 2, actor, b.identity, 0, -4, 0, 100),
                              replacement,
                              temporal_change(4, 3, actor, {}, 7, 1, 0, 100),
                              temporal_change(5, 4, actor, {}, 9, 0, 0, 100)})
        ASSERT_EQ(time.schedule(world, order), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 5, AgendaWorkBudget{}, allow).processed, 9U);
    const auto archive = save(world, rng, time);
    ASSERT_EQ(archive.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load(archive.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(save(world, rng, time).bytes, archive.bytes);

    const auto snapshot = CampaignPersistence::capture(world, rng, time);
    ASSERT_EQ(snapshot.timeline.anchors[0].generation, 4U);
    ASSERT_EQ(snapshot.timeline.anchors[1].generation, 4U);
    ASSERT_EQ(snapshot.timeline.terminal[6].request.key.due, 3U);
    ASSERT_EQ(snapshot.timeline.terminal[7].request.key.due, 4U);
    ASSERT_EQ(snapshot.timeline.terminal[6].request.causes.front().id, 1U);
    ASSERT_EQ(snapshot.timeline.terminal[7].request.causes.front().id, 3U);

    constexpr auto invalid = CampaignArchiveStatus::invalid_timeline;
    auto wrong_actor = snapshot;
    wrong_actor.timeline.terminal[6].request.causes.front().id = 2;
    EXPECT_EQ(CampaignPersistence::validate(wrong_actor), invalid);

    auto removed_subscription = snapshot;
    removed_subscription.timeline.terminal[7].request.causes.front().id = 4;
    EXPECT_EQ(CampaignPersistence::validate(removed_subscription), invalid);

    auto inconsistent_origin = snapshot;
    std::get<AgendaTemporalCrossing>(inconsistent_origin.timeline.terminal[7].request.payload).generation = 2;
    EXPECT_EQ(CampaignPersistence::validate(inconsistent_origin), invalid);

    auto impossible_generation = snapshot;
    std::get<AgendaTemporalCrossing>(impossible_generation.timeline.terminal[6].request.payload).generation = 3;
    EXPECT_EQ(CampaignPersistence::validate(impossible_generation), invalid);

    auto impossible_anchor = snapshot;
    impossible_anchor.timeline.anchors[0].generation = 6;
    EXPECT_EQ(CampaignPersistence::validate(impossible_anchor), invalid);
    EXPECT_EQ(save(world, rng, time).bytes, archive.bytes);
}
} // namespace
