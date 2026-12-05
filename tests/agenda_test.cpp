#include "fixtures/agenda_typed_fixture.hpp"
#include "fixtures/procedural_reserves_fixture.hpp"
#include "../src/agenda_internal.hpp"
#include "../src/persistence_internal.hpp"

#include <corerpg/history.hpp>
#include <gtest/gtest.h>
#include <algorithm>
#include <fstream>
#include <iterator>
#include <random>

namespace {
using namespace agenda_fixture;

TEST(AgendaI1, P01HeapMatchesIndependentSortedOracle) {
    WorldState world;
    RandomStreams rng{91};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    std::mt19937 index{179};
    std::vector<std::pair<std::uint64_t, std::uint64_t>> oracle;
    for (std::uint64_t id = 1; id <= 4096; ++id) {
        const auto due = index() % 73;
        oracle.emplace_back(due, id);
        ASSERT_EQ(time.schedule(world, legacy(id, due, actor, StreamRollAction{7, 0, UINT64_MAX})),
                  TimelineStatus::completed);
    }
    std::sort(oracle.begin(), oracle.end());
    RandomStreams independent{91};
    for (const auto& [due, id] : oracle) {
        const auto action = time.advance(world, rng, 73, 1);
        ASSERT_EQ(action.processed, 1U);
        EXPECT_EQ(action.reached_tick, action.more ? due : 73);
        ASSERT_TRUE(time.find(id)->receipt.roll);
        EXPECT_EQ(*time.find(id)->receipt.roll, independent.stream(7).next());
    }
    EXPECT_EQ(time.advance(world, rng, 73).processed, 0U);
}

TEST(AgendaI1, P02OrderedMultipleCausesAndExactRetry) {
    WorldState world;
    RandomStreams rng{8};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    const auto accepted = legacy(1, 1, actor, StreamRollAction{1, 0, UINT64_MAX});
    auto second = legacy(2, 1, actor, RemoveContainmentAction{actor});
    auto rejected = legacy(3, 1, actor, PlaceEntityAction{actor, actor});
    ASSERT_EQ(time.schedule(world, accepted), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, second), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, rejected), TimelineStatus::completed);
    auto successor = legacy(4, 2, actor, StreamRollAction{1, 0, UINT64_MAX});
    const auto before = save(world, rng, time).bytes;
    for (const auto id : {4U, 5U, 1U}) {
        successor.causes = {{id, CauseKind::association}, {1, CauseKind::requires_success}};
        EXPECT_EQ(time.schedule(world, successor), TimelineStatus::invalid_request);
        EXPECT_EQ(save(world, rng, time).bytes, before);
    }
    successor.causes = {{2, CauseKind::association}, {1, CauseKind::requires_success}};
    EXPECT_EQ(time.schedule(world, successor), TimelineStatus::invalid_request);
    successor.causes = {{3, CauseKind::association}};
    successor.key.due = 0;
    EXPECT_EQ(time.schedule(world, successor), TimelineStatus::invalid_request);
    EXPECT_EQ(save(world, rng, time).bytes, before);
    successor.key.due = 2;
    successor.causes = {{1, CauseKind::requires_success}, {2, CauseKind::requires_success}, {3, CauseKind::association}};
    ASSERT_EQ(time.schedule(world, successor), TimelineStatus::completed);
    auto blocked = legacy(5, 2, actor, StreamRollAction{999, 0, UINT64_MAX});
    blocked.causes = {{1, CauseKind::requires_success}, {3, CauseKind::requires_success}};
    ASSERT_EQ(time.schedule(world, blocked), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 2).processed, 5U);
    EXPECT_EQ(time.find(2)->receipt.state, TimedState::no_change);
    EXPECT_EQ(time.find(3)->receipt.state, TimedState::rejected);
    EXPECT_EQ(time.find(4)->receipt.state, TimedState::accepted);
    EXPECT_EQ(time.find(5)->receipt.state, TimedState::causal_rejected);
    EXPECT_FALSE(rng.contains_stream(999));
    EXPECT_EQ(time.schedule(world, successor), TimelineStatus::no_change);
    successor.causes.pop_back();
    EXPECT_EQ(time.schedule(world, successor), TimelineStatus::key_conflict);
}

void exercise_ledger(std::uint64_t count) {
    WorldState world;
    RandomStreams rng{9};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    for (std::uint64_t id = 1; id <= count; ++id) {
        auto request = legacy(id, id, actor, RemoveContainmentAction{actor});
        if (id > 1) request.causes = {{1, CauseKind::requires_success}};
        ASSERT_EQ(time.schedule(world, request), TimelineStatus::completed);
        if (id % 64 == 0) {
            ASSERT_EQ(time.advance(world, rng, id).processed, 64U);
        }
    }
    ASSERT_EQ(time.advance(world, rng, count).processed, count % 64);
    ASSERT_EQ(time.terminal_count(), count);
    auto bytes = save(world, rng, time);
    ASSERT_EQ(bytes.status, CampaignArchiveStatus::success);
    WorldState new_world;
    RandomStreams new_rng{0};
    Timeline restored;
    ASSERT_EQ(CampaignPersistence::load(bytes.bytes, new_world, new_rng, restored), CampaignArchiveStatus::success);
    EXPECT_EQ(restored.terminal_count(), count);
    EXPECT_EQ(save(new_world, new_rng, restored).bytes, bytes.bytes);
    EXPECT_EQ(time.find(1)->fingerprint(), restored.find(1)->fingerprint());
    EXPECT_EQ(restored.schedule(new_world, legacy(1, 1, actor, RemoveContainmentAction{actor})),
              TimelineStatus::no_change);
    auto child = legacy(count + 1, count, actor, RemoveContainmentAction{actor});
    child.causes = {{1, CauseKind::requires_success}};
    ASSERT_EQ(restored.schedule(new_world, child), TimelineStatus::completed);
    ASSERT_EQ(restored.advance(new_world, new_rng, count).processed, 1U);
    EXPECT_EQ(restored.find(count + 1)->receipt.state, TimedState::no_change);
    ::testing::Test::RecordProperty("count", static_cast<int>(count));
    ::testing::Test::RecordProperty("archive_bytes", static_cast<int>(bytes.bytes.size()));
}

TEST(AgendaI1, P03Ledger4096) { exercise_ledger(4096); }
TEST(AgendaI1, P03Ledger4097) { exercise_ledger(4097); }
TEST(AgendaI1, P03Ledger10000) { exercise_ledger(10'000); }
TEST(AgendaI1Stress, P03Ledger100000) { exercise_ledger(100'000); }

TEST(AgendaI1, P04PartitionsContinuationAndMonotonicFrontier) {
    const auto run = [](std::span<const std::size_t> budgets, bool split, bool resume) {
        WorldState world;
        RandomStreams rng{321};
        Timeline time;
        const auto actor = world.create_entity();
        EXPECT_TRUE(enable(world, rng, time));
        for (std::uint64_t id = 1; id <= 111; ++id) {
            auto request = legacy(id, (id % 3) * 2 + 1, actor, StreamRollAction{4, 0, UINT64_MAX});
            EXPECT_EQ(time.schedule(world, request), TimelineStatus::completed);
        }
        const auto paused = time.advance(world, rng, 99, 0);
        EXPECT_EQ(paused.status, TimelineStatus::action_limit);
        EXPECT_EQ(time.now(), 0U);
        EXPECT_TRUE(paused.more);
        if (resume) {
            const auto part = time.advance(world, rng, 1, 3);
            EXPECT_EQ(part.reached_tick, 1U);
            EXPECT_EQ(part.continuation, time.continuation());
            const auto bytes = save(world, rng, time).bytes;
            EXPECT_EQ(CampaignPersistence::load(bytes, world, rng, time), CampaignArchiveStatus::success);
            EXPECT_EQ(part.continuation, time.continuation());
            const auto invalid = legacy(112, 0, actor, RemoveContainmentAction{actor});
            EXPECT_EQ(time.schedule(world, invalid), TimelineStatus::invalid_request);
            EXPECT_EQ(time.advance(world, rng, 0).status, TimelineStatus::backwards_time);
        }
        const auto drain = [&](std::uint64_t horizon) {
            std::size_t step = 0;
            while (time.advance(world, rng, horizon, budgets[step++ % budgets.size()]).more) {}
        };
        if (split) {
            drain(1);
            drain(4);
            drain(5);
        }
        drain(UINT64_MAX);
        EXPECT_EQ(time.now(), UINT64_MAX);
        EXPECT_EQ(time.terminal_count(), 111U);
        EXPECT_EQ(time.advance(world, rng, UINT64_MAX).processed, 0U);
        return save(world, rng, time).bytes;
    };
    constexpr std::array one{std::size_t{1}}, seven{std::size_t{7}}, full{std::size_t{64}};
    constexpr std::array<std::size_t, 4> uneven{3, 1, 64, 7};
    const auto baseline = run(full, false, false);
    ASSERT_FALSE(baseline.empty());
    EXPECT_EQ(run(one, true, false), baseline);
    EXPECT_EQ(run(seven, false, true), baseline);
    EXPECT_EQ(run(uneven, true, true), baseline);
}

TEST(AgendaI1, P05TypedCompositeRevalidatesAuthorityReadsetAndRevision) {
    using namespace composite_fixture;
    WorldState world;
    RandomStreams rng{31};
    Timeline time;
    auto config = profile();
    config.composite_validator = +[](const CompositeValidation& validation) {
        if (!energy_domain(validation)) return false;
        // A trusted policy that reads the currently available stock as a grant condition.
        return !validation.transaction || validation.transaction->principal != 99 ||
            number(validation.before.property(actor, balance)) >= 95;
    };
    ASSERT_TRUE(enable_typed(world, rng, time, config));
    auto autonomous = transfer(1, AgendaClass::autonomous, config);
    auto privileged = transfer(2, AgendaClass::legacy, config);
    auto denied = transfer(3, AgendaClass::autonomous, config);
    std::get<AgendaTransfer>(denied.payload).authority = 8;
    auto stale = transfer(4, AgendaClass::autonomous, config);
    std::get<AgendaTransfer>(stale.payload).expected_revision = world.revision();
    auto missing_read = transfer(5, AgendaClass::autonomous, config);
    std::get<AgendaTransfer>(missing_read.payload).read_dependency = {};
    auto conditional = transfer(6, AgendaClass::autonomous, config);
    std::get<AgendaTransfer>(conditional.payload).principal = 99;
    auto other = transfer(7, AgendaClass::autonomous, profile(true));
    for (const auto* item : {&autonomous, &privileged, &denied, &stale, &missing_read, &conditional})
        ASSERT_EQ(time.schedule(world, *item), TimelineStatus::completed);
    EXPECT_EQ(time.schedule(world, other), TimelineStatus::invalid_request);
    const auto original_revision = world.revision();
    ASSERT_EQ(time.advance(world, rng, 5, 1).processed, 1U);
    EXPECT_EQ(time.find(1)->receipt.state, TimedState::pending);
    EXPECT_EQ(time.find(2)->receipt.state, TimedState::accepted);
    EXPECT_EQ(time.find(2)->receipt.revision_before, original_revision);
    auto retroactive = transfer(7, AgendaClass::legacy, config);
    const auto paused = save(world, rng, time);
    ASSERT_EQ(paused.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load_typed(paused.bytes, world, rng, time, config), CampaignArchiveStatus::success);
    ASSERT_EQ(time.advance(world, rng, 5).processed, 5U);
    EXPECT_EQ(time.schedule(world, retroactive), TimelineStatus::invalid_request);
    EXPECT_EQ(time.find(1)->receipt.revision_before, original_revision + 1);
    EXPECT_EQ(time.find(3)->receipt.typed_status, StateStatus::domain_rejected);
    EXPECT_EQ(time.find(4)->receipt.typed_status, StateStatus::stale_revision);
    EXPECT_EQ(time.find(5)->receipt.typed_status, StateStatus::invalid_scope);
    EXPECT_EQ(time.find(6)->receipt.typed_status, StateStatus::domain_rejected);
    EXPECT_EQ(number(TypedState::property(world, actor, balance)), 90U);
    EXPECT_EQ(number(TypedState::property(world, first, reserve)), 10U);
    EXPECT_EQ(rng.stream_count(), 0U);
    const auto saved = save(world, rng, time);
    ASSERT_EQ(saved.status, CampaignArchiveStatus::success);
    EXPECT_EQ(CampaignPersistence::deserialize(saved.bytes).status, CampaignArchiveStatus::profile_incompatible);
    EXPECT_EQ(CampaignPersistence::deserialize_typed(saved.bytes, profile(true)).status,
              CampaignArchiveStatus::profile_incompatible);
}

TEST(AgendaI1, P05ReentrantAgendaMutationAndSnapshotAreDenied) {
    using namespace composite_fixture;
    WorldState world;
    RandomStreams rng{31};
    Timeline time;
    struct Attempt {
        WorldState& world;
        RandomStreams& rng;
        Timeline& time;
    } attempt{world, rng, time};
    static thread_local Attempt* caller = nullptr;
    auto config = profile();
    config.composite_validator = [](const CompositeValidation& validation) {
        if (validation.transaction) {
            const auto& c = *caller;
            EXPECT_EQ(c.time.advance(c.world, c.rng, 6).status, TimelineStatus::invalid_request);
            EXPECT_EQ(c.time.schedule(c.world, transfer(2, AgendaClass::autonomous, profile())),
                      TimelineStatus::invalid_request);
            EXPECT_THROW((void)CampaignPersistence::capture(c.world, c.rng, c.time), std::logic_error);
        }
        return energy_domain(validation);
    };
    ASSERT_TRUE(enable_typed(world, rng, time, config));
    ASSERT_EQ(time.schedule(world, transfer(1, AgendaClass::autonomous, config)), TimelineStatus::completed);
    caller = &attempt;
    const auto result = time.advance(world, rng, 5);
    caller = nullptr;
    ASSERT_EQ(result.processed, 1U);
    EXPECT_EQ(time.find(1)->receipt.state, TimedState::accepted);
    EXPECT_EQ(time.pending_count(), 0U);
    EXPECT_EQ(time.terminal_count(), 1U);
    EXPECT_EQ(save(world, rng, time).status, CampaignArchiveStatus::success);
}

TEST(AgendaI1, P05ExactReservationAndRuntimeGrowth) {
    WorldState world;
    RandomStreams rng{33};
    Timeline time;
    const auto actor = world.create_entity(), target = world.create_entity();
    AgendaConfig config;
    config.entry_bytes = 88;
    config.reserved_streams = 1;
    config.limits.max_bytes = 196 + 88 + 16 + 76;
    auto under = config;
    --under.limits.max_bytes;
    ASSERT_TRUE(enable(world, rng, time, under));
    auto request = legacy(1, 2, actor, PlaceEntityAction{actor, target});
    auto reduced_agenda = under;
    reduced_agenda.entry_bytes = 87;
    WorldState temporary;
    RandomStreams random{0};
    Timeline small;
    ASSERT_EQ(temporary.create_entity(), actor);
    ASSERT_EQ(temporary.create_entity(), target);
    ASSERT_TRUE(enable(temporary, random, small, reduced_agenda));
    EXPECT_EQ(small.schedule(temporary, request), TimelineStatus::limit_exceeded);
    ASSERT_EQ(time.schedule(world, request), TimelineStatus::completed);
    const auto before = save(world, rng, time).bytes;
    EXPECT_EQ(time.advance(world, rng, 2).status, TimelineStatus::capacity_failure);
    EXPECT_EQ(save(world, rng, time).bytes, before);
    EXPECT_EQ(world.container_of(actor).status, ContainmentStatus::uncontained);

    WorldState fitting;
    RandomStreams exact_rng{33};
    Timeline exact;
    ASSERT_EQ(fitting.create_entity(), actor);
    ASSERT_EQ(fitting.create_entity(), target);
    ASSERT_TRUE(enable(fitting, exact_rng, exact, config));
    ASSERT_EQ(exact.schedule(fitting, request), TimelineStatus::completed);
    EXPECT_EQ(exact.advance(fitting, exact_rng, 2).processed, 1U);
    (void)exact_rng.stream(12).next();
    EXPECT_THROW((void)exact_rng.stream(13), std::length_error);
    EXPECT_THROW((void)fitting.add_relation({actor, RelationKind{1}, target}), std::length_error);
    EXPECT_EQ(save(fitting, exact_rng, exact).bytes.size(), config.limits.max_bytes);
    request.key.id = 2;
    EXPECT_EQ(exact.schedule(fitting, request), TimelineStatus::limit_exceeded);
}

TEST(AgendaI1, TypedTransferFitsExactAgendaAndRngReservations) {
    using namespace composite_fixture;
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto profile_config = profile();
    ASSERT_TRUE(enable_typed(world, rng, time, profile_config));
    const auto request = transfer(1, AgendaClass::autonomous, profile_config);
    const auto original = CampaignPersistence::capture(world, rng, time);
    ASSERT_TRUE(original.timeline.agenda);
    const auto core = Persistence::serialize(original.campaign);
    ASSERT_EQ(core.status, PersistenceStatus::success);
    auto exact = original;
    auto& config = *exact.timeline.agenda;
    config.reserved_streams = 1;
    config.entry_bytes = corerpg::detail::request_size(request) + corerpg::detail::receipt_bytes;
    config.limits.max_bytes = core.bytes.size() + corerpg::detail::agenda_overhead + config.entry_bytes + 16;
    auto short_by_one = exact;
    --short_by_one.timeline.agenda->limits.max_bytes;
    EXPECT_EQ(CampaignPersistence::restore_typed(short_by_one, world, rng, time, profile_config),
              CampaignArchiveStatus::limit_exceeded);
    ASSERT_EQ(CampaignPersistence::restore_typed(exact, world, rng, time, profile_config),
              CampaignArchiveStatus::success);
    ASSERT_EQ(time.schedule(world, request), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 5).processed, 1U);
    ASSERT_EQ(time.find(1)->receipt.state, TimedState::accepted);
    EXPECT_EQ(rng.stream_count(), 0U);
    (void)rng.stream(12).next();
    EXPECT_THROW((void)rng.stream(13), std::length_error);
    const auto saved = save(world, rng, time);
    EXPECT_EQ(saved.status, CampaignArchiveStatus::success);
    EXPECT_EQ(saved.bytes.size(), config.limits.max_bytes);
    ASSERT_EQ(CampaignPersistence::load_typed(saved.bytes, world, rng, time, profile_config),
              CampaignArchiveStatus::success);
    EXPECT_EQ(save(world, rng, time).bytes, saved.bytes);
}

TEST(AgendaI1, P05V5ReservationPreventsAdmissionAndPreservesPopulation) {
    using namespace admission_fixture;
    ReserveFixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    ASSERT_EQ(run.core.world.population_of(reserve_group)->latent, 48U);
    const auto core = Persistence::serialize(Persistence::capture(run.core.world, run.core.rng));
    ASSERT_EQ(core.status, PersistenceStatus::success);
    AgendaConfig config;
    config.entry_bytes = 256;
    config.reserved_streams = run.core.rng.stream_count();
    config.limits.max_bytes = 196 + config.entry_bytes + core.bytes.size();
    const auto detached = opt_in(run.core.world, run.core.rng, run.core.timeline, config);
    ASSERT_TRUE(detached.snapshot);
    ASSERT_EQ(CampaignPersistence::restore_typed(*detached.snapshot, run.core.world, run.core.rng,
        run.core.timeline, run.core.profile, run.core.trusted()), CampaignArchiveStatus::success);
    const auto before = run.core.save().bytes;
    ASSERT_FALSE(before.empty());
    EXPECT_EQ(before[8], 4U);
    EXPECT_EQ(before[192 + 8], 5U);

    const auto key = *ProceduralKey::parse("test.pack", "region/a", "person", "npc/z");
    const auto addition = run.individual(key);
    const std::array scope{reserve_group};
    const auto input = std::span{&addition, 1};
    EXPECT_EQ(TypedState::admit(run.core.world, run.core.request(input, reserve_group, scope), run.core.trusted()).status,
              StateStatus::limit_exceeded);
    EXPECT_EQ(run.core.world.population_of(reserve_group)->latent, 48U);
    EXPECT_EQ(run.core.save().bytes, before);
    ReserveFixture restored;
    ASSERT_EQ(restored.load(before), CampaignArchiveStatus::success);
    EXPECT_EQ(restored.core.save().bytes, before);
    EXPECT_EQ(restored.core.world.population_of(reserve_group)->latent, 48U);
    EXPECT_EQ(TypedState::admit(restored.core.world, restored.core.request(input, reserve_group, scope),
        restored.core.trusted()).status, StateStatus::limit_exceeded);
    EXPECT_EQ(restored.core.save().bytes, before);

    // The same admission fits before selecting a campaign policy with an agenda reservation.
    ReserveFixture control;
    ASSERT_EQ(control.bootstrap().status, StateStatus::ok);
    EXPECT_EQ(TypedState::admit(control.core.world, control.core.request(input, reserve_group, scope),
        control.core.trusted()).status, StateStatus::ok);
    EXPECT_EQ(control.core.world.population_of(reserve_group)->latent, 47U);
}

TEST(AgendaI1, P05PendingAndCauseCountBounds) {
    WorldState world;
    RandomStreams rng{5};
    Timeline time;
    const auto actor = world.create_entity();
    AgendaConfig config;
    config.max_pending = 2;
    ASSERT_TRUE(enable(world, rng, time, config));
    for (std::uint64_t id = 1; id <= 65; ++id) {
        ASSERT_EQ(time.schedule(world, legacy(id, id, actor, RemoveContainmentAction{actor})),
                  TimelineStatus::completed);
        if (time.pending_count() == 2) {
            EXPECT_EQ(time.schedule(world, legacy(id + 1, id + 1, actor, RemoveContainmentAction{actor})),
                TimelineStatus::limit_exceeded);
            ASSERT_EQ(time.advance(world, rng, id).processed, 2U);
        }
    }
    auto request = legacy(66, 66, actor, RemoveContainmentAction{actor});
    for (std::uint64_t id = 1; id <= 65; ++id) request.causes.push_back({id, CauseKind::association});
    EXPECT_EQ(time.schedule(world, request), TimelineStatus::invalid_request);
    request.causes.pop_back();
    ASSERT_EQ(time.schedule(world, request), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 66).processed, 2U);
    EXPECT_EQ(save(world, rng, time).status, CampaignArchiveStatus::success);
}

std::vector<std::uint8_t> read_golden() {
    std::ifstream file{CORERPG_SOURCE_DIR "/tests/fixtures/agenda-v4-golden.hex"};
    std::vector<std::uint8_t> bytes;
    unsigned byte;
    while (file >> std::hex >> byte) bytes.push_back(static_cast<std::uint8_t>(byte));
    return bytes;
}

TEST(AgendaI1, P06IndependentGoldenCorruptionAndHistory) {
    WorldState world;
    RandomStreams rng{0};
    Timeline time;
    const auto expected = read_golden();
    ASSERT_FALSE(expected.empty());
    ASSERT_EQ(CampaignPersistence::load(expected, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(time.now(), 7U);
    ASSERT_TRUE(time.find(1));
    EXPECT_EQ(time.find(1)->receipt.state, TimedState::no_change);
    EXPECT_EQ(time.find(1)->fingerprint(), 0x6be827152107a0abULL);
    ASSERT_TRUE(time.find(2));
    EXPECT_EQ(time.find(2)->request.causes, (std::vector<AgendaCause>{{1, CauseKind::association}}));
    EXPECT_EQ(save(world, rng, time).bytes, expected);
    for (std::size_t length = 0; length < expected.size(); ++length)
        EXPECT_NE(CampaignPersistence::deserialize(std::span{expected}.first(length)).status,
                  CampaignArchiveStatus::success) << length;
    for (const auto offset : {8, 12, 16, 20, 40, 56, 80, 196 + 56 + 8, 196 + 56 + 24, 196 + 56 + 60,
                              196 + 56 + 60 + 8}) {
        auto corrupt = expected;
        corrupt[static_cast<std::size_t>(offset)] ^= 0x80;
        corrupt.resize(corrupt.size() - 4);
        detail::append_integer(corrupt, detail::save_checksum(corrupt), 4);
        EXPECT_NE(CampaignPersistence::load(corrupt, world, rng, time), CampaignArchiveStatus::success) << offset;
        EXPECT_EQ(save(world, rng, time).bytes, expected);
    }
    auto crc = expected;
    crc.back() ^= 1;
    EXPECT_EQ(CampaignPersistence::load(crc, world, rng, time), CampaignArchiveStatus::checksum_mismatch);
    EXPECT_EQ(save(world, rng, time).bytes, expected);
    HistoryArchive history;
    EXPECT_EQ(HistoryPersistence::publish(history, world, rng, time), HistoryStatus::unsupported_version);
    EXPECT_EQ(HistoryPersistence::migrate({}, {1}, world, rng, time, history), HistoryStatus::unsupported_version);
}

TEST(AgendaI1, P06PendingReceiptCannotBeRestoredAsTerminal) {
    WorldState world;
    RandomStreams rng{14};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_EQ(time.schedule(world, legacy(1, 2, actor, RemoveContainmentAction{actor})), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 2).processed, 1U);

    using enum CampaignArchiveStatus;
    auto snapshot = CampaignPersistence::capture(world, rng, time);
    ASSERT_EQ(snapshot.timeline.terminal.size(), 1U);
    ASSERT_TRUE(snapshot.timeline.pending.empty());
    const auto valid = CampaignPersistence::serialize(snapshot);
    ASSERT_EQ(valid.status, success);
    snapshot.timeline.terminal.front().receipt = {};
    EXPECT_EQ(CampaignPersistence::validate(snapshot), invalid_timeline);
    const auto serialized = CampaignPersistence::serialize(snapshot);
    EXPECT_EQ(serialized.status, invalid_timeline);
    EXPECT_TRUE(serialized.bytes.empty());

    // CRC is recalculated so the reader must reject the receipt, even with a valid frontier and counts.
    auto corrupt = valid.bytes;
    constexpr std::size_t checksum_bytes = 4;
    constexpr std::size_t receipt_bytes = 28;
    corrupt.resize(corrupt.size() - checksum_bytes);
    std::ranges::fill(std::span{corrupt}.last(receipt_bytes), std::uint8_t{0});
    detail::append_integer(corrupt, detail::save_checksum(corrupt), checksum_bytes);
    const auto decoded = CampaignPersistence::deserialize(corrupt);
    EXPECT_EQ(decoded.status, invalid_timeline);
    EXPECT_FALSE(decoded.snapshot);

    // Make each destination observably different from the malformed input.
    (void)rng.stream(17).next();
    ASSERT_TRUE(world.create_entity().is_valid());
    ASSERT_EQ(time.schedule(world, legacy(2, 3, actor, RemoveContainmentAction{actor})), TimelineStatus::completed);
    const auto before = save(world, rng, time);
    ASSERT_EQ(before.status, success);
    EXPECT_EQ(CampaignPersistence::restore(snapshot, world, rng, time), invalid_timeline);
    EXPECT_EQ(save(world, rng, time).bytes, before.bytes);
    ASSERT_EQ(CampaignPersistence::load(before.bytes, world, rng, time), success);
    EXPECT_EQ(CampaignPersistence::load(corrupt, world, rng, time), invalid_timeline);
    EXPECT_EQ(save(world, rng, time).bytes, before.bytes);
}

TEST(AgendaI1, P06ChecksReceiptFrontierAndCauseAcrossPartitions) {
    WorldState world;
    RandomStreams rng{14};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_EQ(time.schedule(world, legacy(1, 2, actor, PlaceEntityAction{actor, actor})), TimelineStatus::completed);
    auto child = legacy(2, 2, actor, RemoveContainmentAction{actor});
    child.causes = {{1, CauseKind::requires_success}};
    ASSERT_EQ(time.schedule(world, child), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 2, 1).status, TimelineStatus::action_limit);

    using enum CampaignArchiveStatus;
    const auto paused = CampaignPersistence::capture(world, rng, time);
    ASSERT_EQ(CampaignPersistence::validate(paused), success);
    auto corrupt = paused;
    corrupt.timeline.pending.front().receipt = paused.timeline.terminal.front().receipt;
    EXPECT_EQ(CampaignPersistence::validate(corrupt), invalid_timeline);
    corrupt = paused;
    corrupt.timeline.frontier = child.key;
    EXPECT_EQ(CampaignPersistence::validate(corrupt), invalid_timeline);

    ASSERT_EQ(time.advance(world, rng, 2).processed, 1U);
    corrupt = CampaignPersistence::capture(world, rng, time);
    ASSERT_EQ(CampaignPersistence::validate(corrupt), success);
    ASSERT_EQ(corrupt.timeline.terminal.back().receipt.state, TimedState::causal_rejected);
    corrupt.timeline.terminal.back().request.causes.front().kind = CauseKind::association;
    EXPECT_EQ(CampaignPersistence::validate(corrupt), invalid_timeline);
}

TEST(AgendaI1, P06MigrationPreservesHistoricalBytesAndDoesNotReplay) {
    WorldState world;
    RandomStreams rng{88};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_EQ(time.schedule(world, {1, 2, 0, actor, StreamRollAction{9, 0, UINT64_MAX}}), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, {2, 3, 1, actor, StreamRollAction{9, 0, UINT64_MAX}}), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 2).processed, 1U);
    const auto old = save(world, rng, time).bytes;
    const auto detached = opt_in(world, rng, time);
    ASSERT_TRUE(detached.snapshot);
    EXPECT_EQ(save(world, rng, time).bytes, old);
    WorldState copy;
    RandomStreams copy_rng{0};
    Timeline extended;
    ASSERT_EQ(CampaignPersistence::restore(*detached.snapshot, copy, copy_rng, extended), CampaignArchiveStatus::success);
    EXPECT_EQ(extended.schedule(copy, {1, 2, 0, actor, StreamRollAction{9, 0, UINT64_MAX}}), TimelineStatus::no_change);
    EXPECT_EQ(extended.advance(copy, copy_rng, 3).processed, 1U);
    EXPECT_EQ(time.advance(world, rng, 3).processed, 1U);
    EXPECT_EQ(Persistence::capture(copy, copy_rng), Persistence::capture(world, rng));
    EXPECT_EQ(extended.find(2)->receipt.roll, time.records()[1].roll);
}
} // namespace
