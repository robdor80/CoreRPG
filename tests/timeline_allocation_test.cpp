#include <corerpg/campaign_persistence.hpp>
#include <corerpg/simulation.hpp>

#include <gtest/gtest.h>
#include "fixtures/agenda_i4_fixture.hpp"

#include <array>
#include <cstdlib>
#include <limits>
#include <new>

namespace {

thread_local std::size_t allocations_before_failure = std::numeric_limits<std::size_t>::max();
thread_local bool allocation_failed = false;

class AllocationFailure final {
  public:
    explicit AllocationFailure(std::size_t index) noexcept {
        allocation_failed = false;
        allocations_before_failure = index;
    }
    ~AllocationFailure() {
        allocations_before_failure = std::numeric_limits<std::size_t>::max();
    }
};

} // namespace

// Isolated executable, ordinary allocation only. Never armed during assertions.
void* operator new(std::size_t size) {
    if (allocations_before_failure != std::numeric_limits<std::size_t>::max()) {
        if (allocations_before_failure == 0) {
            allocations_before_failure = std::numeric_limits<std::size_t>::max();
            allocation_failed = true;
            throw std::bad_alloc{};
        }
        --allocations_before_failure;
    }
    if (auto* allocation = std::malloc(size == 0 ? 1 : size)) {
        return allocation;
    }
    throw std::bad_alloc{};
}
void* operator new[](std::size_t size) {
    return ::operator new(size);
}
void operator delete(void* allocation) noexcept {
    std::free(allocation);
}
void operator delete[](void* allocation) noexcept {
    std::free(allocation);
}
void operator delete(void* allocation, std::size_t) noexcept {
    std::free(allocation);
}
void operator delete[](void* allocation, std::size_t) noexcept {
    std::free(allocation);
}

// The runner may use nothrow temporary buffers. Route them through the same
// replacement so sanitizer allocation/deallocation families remain matched.
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(size);
    } catch (const std::bad_alloc&) {
        return nullptr;
    }
}
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    return ::operator new(size, std::nothrow);
}
void operator delete(void* allocation, const std::nothrow_t&) noexcept {
    std::free(allocation);
}
void operator delete[](void* allocation, const std::nothrow_t&) noexcept {
    std::free(allocation);
}

namespace {
using namespace corerpg;
TEST(TimelineAllocation, ReverseIndexAllocationFailureKeepsTheReferenceSemantics) {
    using namespace composite_fixture;
    auto config = profile();
    config.bootstrap_dependencies = nullptr;
    config.dependency_projection = DependencyProjection{1, {{item, policy}, {item, condition}}, true};
    const std::array writers{EntityTarget{first}};
    const std::array reads{actor, policy};
    const std::array link{CompositeEffect{EditEntity{first, AdjustProperty{condition, actor.value(), false}}}};
    const std::array unlink{CompositeEffect{EditEntity{first, AdjustProperty{condition, actor.value(), true}}}};
    const std::array actor_only{EntityTarget{actor}};
    const std::array edit_actor{CompositeEffect{EditEntity{actor, AdjustProperty{condition, 0, false}}}};
    for (const bool retain : {false, true}) {
        std::size_t cache_failures = 0;
        bool reached_end = false;
        for (std::size_t fault = 0; fault < 256; ++fault) {
            WorldState world;
            RandomStreams rng{42};
            Timeline time;
            ASSERT_TRUE(agenda_fixture::enable_typed(world, rng, time, config, {}, 10));
            const auto before = bytes(world, rng, time);
            std::optional<WorldState> retained;
            if (retain) retained.emplace(world);
            auto tx = request(world, config, link, writers, reads);
            tx.actor = first;
            CompositeResult result{};
            { AllocationFailure fail{fault}; result = TypedState::apply(world, tx); }
            const bool injected = allocation_failed;
            if (retained) EXPECT_EQ(bytes(*retained, rng, time), before);
            if (result.status == StateStatus::allocation_failure) {
                ASSERT_TRUE(injected);
                EXPECT_EQ(bytes(world, rng, time), before);
                ASSERT_EQ(TypedState::apply(world, tx).status, StateStatus::ok);
            } else {
                ASSERT_EQ(result.status, StateStatus::ok);
                if (injected) ++cache_failures;
            }
            EXPECT_EQ(TypedState::apply(world, request(world, config, edit_actor, actor_only)).status,
                StateStatus::invalid_scope);
            auto remove = request(world, config, unlink, writers, reads);
            remove.actor = first;
            ASSERT_EQ(TypedState::apply(world, remove).status, StateStatus::ok);
            EXPECT_EQ(TypedState::apply(world, request(world, config, edit_actor, actor_only)).status, StateStatus::ok);
            if (!injected) {
                reached_end = true;
                break;
            }
        }
        EXPECT_TRUE(reached_end);
        EXPECT_GT(cache_failures, 0U);
    }
}

TEST(TimelineAllocation, RestoreCanRecoverWhenOnlyTheDerivedIndexRunsOutOfMemory) {
    using namespace composite_fixture;
    auto config = profile();
    config.bootstrap_dependencies = nullptr;
    config.dependency_projection = DependencyProjection{1, {{item, policy}, {item, condition}}, true};
    WorldState source;
    RandomStreams source_rng{42};
    Timeline source_time;
    ASSERT_TRUE(agenda_fixture::enable_typed(source, source_rng, source_time, config, {}, 10));
    const std::array writers{EntityTarget{first}};
    const std::array reads{actor, policy};
    const std::array link{CompositeEffect{EditEntity{first, AdjustProperty{condition, actor.value(), false}}}};
    auto tx = request(source, config, link, writers, reads);
    tx.actor = first;
    ASSERT_EQ(TypedState::apply(source, tx).status, StateStatus::ok);
    (void)source_rng.stream(5).next();
    ASSERT_EQ(source_time.schedule(source, agenda_fixture::transfer(1, AgendaClass::autonomous, config)),
        TimelineStatus::completed);
    const auto saved = bytes(source, source_rng, source_time);
    ASSERT_FALSE(saved.empty());

    std::size_t cache_failures = 0;
    bool reached_end = false;
    for (std::size_t fault = 0; fault < 256; ++fault) {
        WorldState world;
        RandomStreams rng{99};
        Timeline time;
        ASSERT_EQ(world.create_entity(), actor);
        const auto before = bytes(world, rng, time);
        CampaignArchiveStatus status;
        {
            AllocationFailure fail{fault};
            status = CampaignPersistence::load_typed(saved, world, rng, time, config);
        }
        if (status == CampaignArchiveStatus::allocation_failure) {
            ASSERT_TRUE(allocation_failed);
            EXPECT_EQ(bytes(world, rng, time), before);
            continue;
        }
        ASSERT_EQ(status, CampaignArchiveStatus::success);
        EXPECT_EQ(bytes(world, rng, time), saved);
        const std::array actors{EntityTarget{actor}};
        const std::array edit_actor{CompositeEffect{EditEntity{actor, AdjustProperty{condition, 0, false}}}};
        EXPECT_EQ(TypedState::apply(world, request(world, config, edit_actor, actors)).status, StateStatus::invalid_scope);
        if (!allocation_failed) {
            reached_end = true;
            break;
        }
        ++cache_failures;
    }
    EXPECT_TRUE(reached_end);
    EXPECT_GT(cache_failures, 0U);
}

TEST(TimelineAllocation, AdvanceFailureLeavesPendingActionAndRngUntouched) {
    WorldState world; RandomStreams rng{42}; Timeline time;
    const auto actor=world.create_entity();
    ASSERT_EQ(time.schedule(world,{1,10,0,actor,StreamRollAction{17,0,UINT64_MAX}}),TimelineStatus::completed);
    const auto before=CampaignPersistence::serialize(CampaignPersistence::capture(world,rng,time)).bytes;
    TimelineResult result;
    { AllocationFailure failure{0}; result=time.advance(world,rng,100); }
    EXPECT_EQ(result.status,TimelineStatus::allocation_failure);
    EXPECT_EQ(result.processed,0U);
    EXPECT_EQ(before,CampaignPersistence::serialize(CampaignPersistence::capture(world,rng,time)).bytes);
    EXPECT_EQ(time.advance(world,rng,100).processed,1U);
    EXPECT_EQ(time.advance(world,rng,100).processed,0U);
}
TEST(TimelineAllocation, RestoreIsAtomicAtEveryAllocationFailure) {
    WorldState source; RandomStreams random{42}; Timeline original;
    const auto actor=source.create_entity(); const auto room=source.create_entity();
    ASSERT_EQ(source.learn_fact(actor,{room}),KnowledgeChange::applied);
    ASSERT_EQ(original.schedule(source,{1,10,0,actor,StreamRollAction{7,0,100}}),TimelineStatus::completed);
    ASSERT_EQ(original.advance(source,random,10).processed,1U);
    ASSERT_EQ(original.schedule(source,{2,20,1,actor,PlaceEntityAction{actor,room}}),TimelineStatus::completed);
    const auto snapshot=CampaignPersistence::capture(source,random,original);
    const auto bytes=CampaignPersistence::serialize(snapshot).bytes;
    WorldState target; RandomStreams rng{99}; Timeline time;
    ASSERT_TRUE(target.create_entity().is_valid());
    const auto before=CampaignPersistence::serialize(CampaignPersistence::capture(target,rng,time)).bytes;
    std::size_t failures=0; bool completed=false;
    for(std::size_t i=0;i<256;++i) {
        bool threw=false; CampaignArchiveStatus result{};
        { AllocationFailure failure{i};
          try { result=CampaignPersistence::load(bytes,target,rng,time); }
          catch(const std::bad_alloc&) { threw=true; }
        }
        if(threw) {
            ++failures;
            EXPECT_EQ(before,CampaignPersistence::serialize(CampaignPersistence::capture(target,rng,time)).bytes) << i;
        } else {
            ASSERT_EQ(result,CampaignArchiveStatus::success);
            EXPECT_EQ(bytes,CampaignPersistence::serialize(CampaignPersistence::capture(target,rng,time)).bytes);
            completed=true; break;
        }
    }
    EXPECT_TRUE(completed); EXPECT_GT(failures,0U);
    RecordProperty("injected_allocation_failures",static_cast<int>(failures));
}
TEST(TimelineAllocation, ScheduleFailurePreservesIdempotencyLedger) {
    WorldState world; RandomStreams rng{1}; Timeline time;
    const auto actor=world.create_entity();
    const auto before=CampaignPersistence::serialize(CampaignPersistence::capture(world,rng,time)).bytes;
    bool threw=false;
    { AllocationFailure failure{0};
      try { static_cast<void>(time.schedule(world,{1,1,0,actor,StreamRollAction{0,0,10}})); }
      catch(const std::bad_alloc&) { threw=true; }
    }
    EXPECT_TRUE(threw);
    EXPECT_EQ(before,CampaignPersistence::serialize(CampaignPersistence::capture(world,rng,time)).bytes);
    EXPECT_EQ(time.schedule(world,{1,1,0,actor,StreamRollAction{0,0,10}}),TimelineStatus::completed);
}
TEST(TimelineAllocation, CompletedPrefixSurvivesFailureAndResumesWithoutReplay) {
    WorldState world; RandomStreams rng{42}; Timeline time; const auto actor=world.create_entity();
    ASSERT_EQ(time.schedule(world,{1,10,0,actor,RemoveContainmentAction{actor}}),TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world,{2,20,1,actor,StreamRollAction{17,0,100}}),TimelineStatus::completed);
    TimelineResult result;
    { AllocationFailure failure{0}; result=time.advance(world,rng,100); }
    EXPECT_EQ(result.status,TimelineStatus::allocation_failure); EXPECT_EQ(result.processed,1U);
    EXPECT_EQ(time.now(),10U); EXPECT_EQ(time.records()[0].state,TimedState::no_change);
    EXPECT_EQ(time.records()[1].state,TimedState::pending); EXPECT_EQ(rng.stream_count(),0U);
    const auto archive=CampaignPersistence::serialize(CampaignPersistence::capture(world,rng,time));
    WorldState restored; RandomStreams random{0}; Timeline recovered;
    ASSERT_EQ(CampaignPersistence::load(archive.bytes,restored,random,recovered),CampaignArchiveStatus::success);
    EXPECT_EQ(recovered.advance(restored,random,100).processed,1U);
    EXPECT_EQ(recovered.advance(restored,random,100).processed,0U);
}
} // namespace


namespace {
using namespace agenda_fixture;

TEST(TimelineAllocation, I1ScheduleAllAllocationFailuresPreserveIdentityAndBytes) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_EQ(time.schedule(world, legacy(1, 1, actor, RemoveContainmentAction{actor})), TimelineStatus::completed);
    const auto before = save(world, rng, time).bytes;
    auto request = legacy(2, 1, actor, StreamRollAction{7, 0, UINT64_MAX});
    request.causes = {{1, CauseKind::requires_success}};
    std::size_t injected = 0;
    for (; injected < 256; ++injected) {
        TimelineStatus status;
        { AllocationFailure failure{injected}; status = time.schedule(world, request); }
        if (status == TimelineStatus::completed) break;
        ASSERT_EQ(status, TimelineStatus::allocation_failure);
        EXPECT_EQ(save(world, rng, time).bytes, before);
    }
    EXPECT_GT(injected, 0U);
    EXPECT_LT(injected, 256U);
    EXPECT_EQ(time.schedule(world, request), TimelineStatus::no_change);
    RecordProperty("injected_schedule_allocations", static_cast<int>(injected));
}

TEST(TimelineAllocation, I1LegacyRngFailureLeavesConfirmedPrefixAndNoOrphan) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_EQ(time.schedule(world, legacy(1, 1, actor, RemoveContainmentAction{actor})), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, legacy(2, 1, actor, StreamRollAction{7, 0, UINT64_MAX})), TimelineStatus::completed);
    TimelineResult result;
    { AllocationFailure failure{0}; result = time.advance(world, rng, 2); }
    EXPECT_EQ(result.status, TimelineStatus::allocation_failure);
    EXPECT_EQ(result.processed, 1U);
    EXPECT_EQ(time.find(1)->receipt.state, TimedState::no_change);
    EXPECT_EQ(time.find(2)->receipt.state, TimedState::pending);
    EXPECT_FALSE(rng.contains_stream(7));
    ASSERT_TRUE(time.continuation());
    const auto checkpoint = save(world, rng, time);
    ASSERT_EQ(checkpoint.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load(checkpoint.bytes, world, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(time.advance(world, rng, 2).processed, 1U);
    EXPECT_EQ(time.advance(world, rng, 2).processed, 0U);
    EXPECT_TRUE(time.find(2)->receipt.roll);
}

TEST(TimelineAllocation, I1AllocationFailureDuringExplicitMigrationPreservesLegacy) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    for (std::uint64_t id = 1; id <= 4; ++id) {
        ASSERT_EQ(time.schedule(world, {id, id, id - 1, actor, RemoveContainmentAction{actor}}),
                  TimelineStatus::completed);
    }
    ASSERT_EQ(time.advance(world, rng, 2).processed, 2U);
    const auto original = CampaignPersistence::capture(world, rng, time);
    const auto before = save(world, rng, time).bytes;
    std::size_t injected = 0;
    for (; injected < 256; ++injected) {
        const auto candidate = [&] {
            AllocationFailure failure{injected};
            return CampaignPersistence::extended_copy(original, {});
        }();
        if (candidate.status == CampaignArchiveStatus::success) {
            ASSERT_TRUE(candidate.snapshot);
            EXPECT_EQ(candidate.snapshot->timeline.pending.size(), 2U);
            EXPECT_EQ(candidate.snapshot->timeline.terminal.size(), 2U);
            break;
        }
        EXPECT_EQ(candidate.status, CampaignArchiveStatus::allocation_failure);
        EXPECT_FALSE(candidate.snapshot);
        EXPECT_EQ(save(world, rng, time).bytes, before);
    }
    EXPECT_GT(injected, 0U);
    EXPECT_LT(injected, 256U);
    RecordProperty("injected_migration_allocations", static_cast<int>(injected));
}

TEST(TimelineAllocation, I1TypedAdvanceAndJointRestoreInjectEveryAllocation) {
    using namespace composite_fixture;
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto config = profile();
    ASSERT_TRUE(enable_typed(world, rng, time, config));
    ASSERT_EQ(time.schedule(world, transfer(1, AgendaClass::autonomous, config)), TimelineStatus::completed);
    // Keep an older snapshot alive to exercise publication while the typed
    // table is shared, even when staging by itself needs no allocation.
    const auto retained = CampaignPersistence::capture(world, rng, time);
    const auto before = CampaignPersistence::serialize(retained);
    ASSERT_EQ(before.status, CampaignArchiveStatus::success);
    std::size_t advance_failures = 0;
    for (; advance_failures < 256; ++advance_failures) {
        TimelineResult result;
        { AllocationFailure failure{advance_failures}; result = time.advance(world, rng, 5); }
        if (result.status == TimelineStatus::completed) break;
        ASSERT_EQ(result.status, TimelineStatus::allocation_failure);
        EXPECT_EQ(result.processed, 0U);
        EXPECT_EQ(save(world, rng, time).bytes, before.bytes);
        EXPECT_EQ(time.find(1)->receipt.state, TimedState::pending);
        EXPECT_EQ(number(TypedState::property(world, actor, balance)), 100U);
    }
    EXPECT_GT(advance_failures, 0U);
    EXPECT_LT(advance_failures, 256U);
    EXPECT_EQ(number(TypedState::property(world, actor, balance)), 95U);
    EXPECT_EQ(time.find(1)->receipt.state, TimedState::accepted);
    EXPECT_EQ(CampaignPersistence::serialize(retained).bytes, before.bytes);
    const auto after = save(world, rng, time);
    std::size_t restore_failures = 0;
    for (; restore_failures < 256; ++restore_failures) {
        CampaignArchiveStatus result;
        { AllocationFailure failure{restore_failures};
          result = CampaignPersistence::load_typed(before.bytes, world, rng, time, config); }
        if (result == CampaignArchiveStatus::success) break;
        EXPECT_EQ(result, CampaignArchiveStatus::allocation_failure);
        EXPECT_EQ(save(world, rng, time).bytes, after.bytes);
    }
    EXPECT_GT(restore_failures, 0U);
    EXPECT_LT(restore_failures, 256U);
    EXPECT_EQ(save(world, rng, time).bytes, before.bytes);
    RecordProperty("injected_advance_allocations", static_cast<int>(advance_failures));
    RecordProperty("injected_restore_allocations", static_cast<int>(restore_failures));
}

TEST(TimelineAllocation, NumericDirectPublicationIsAtomicWithAndWithoutASharedSnapshot) {
    using namespace composite_fixture;
    for (const bool shared : {false, true}) {
        SCOPED_TRACE(shared);
        WorldState world;
        RandomStreams rng{42};
        Timeline time;
        const auto config = profile();
        ASSERT_TRUE(enable_typed(world, rng, time, config));
        const auto before = save(world, rng, time).bytes;
        const auto retained = shared ? std::optional{CampaignPersistence::capture(world, rng, time)} : std::nullopt;
        const std::array<EntityTarget, 2> scope{actor, first};
        const std::array<CompositeEffect, 2> effects{TransferProperty{actor, balance, first, reserve, 5},
            EditEntity{first, AdjustProperty{condition, 2, false}}};
        const auto tx = request(world, config, effects, scope);
        std::size_t injected = 0;
        for (; injected < 256; ++injected) {
            CompositeResult result;
            { AllocationFailure failure{injected}; result = TypedState::apply(world, tx); }
            if (result.status == StateStatus::ok) break;
            ASSERT_EQ(result.status, StateStatus::allocation_failure);
            EXPECT_EQ(world.revision(), tx.expected_revision);
            EXPECT_TRUE(result.created().empty());
            EXPECT_EQ(save(world, rng, time).bytes, before);
        }
        EXPECT_LT(injected, 256U);
        EXPECT_EQ(world.revision(), tx.expected_revision + 1U);
        EXPECT_EQ(number(TypedState::property(world, actor, balance)), 95U);
        EXPECT_EQ(number(TypedState::property(world, first, reserve)), 5U);
        EXPECT_EQ(number(TypedState::property(world, first, condition)), 2U);
        if (retained) EXPECT_EQ(CampaignPersistence::serialize(*retained).bytes, before);
        RecordProperty(shared ? "shared_copy_allocations" : "exclusive_publication_allocations",
                       static_cast<int>(injected));
    }
}
} // namespace

namespace {
using namespace agenda_fixture;

TEST(TimelineAllocation, I2WorldRngAndEventPublicationAreAtomicAtEveryFailure) {
    for (const bool roll : {false, true}) {
        bool completed = false;
        std::size_t failures = 0;
        for (std::size_t fault = 0; fault < 256; ++fault) {
            WorldState world;
            RandomStreams rng{42};
            Timeline time;
            const auto actor = world.create_entity();
            const auto destination = world.create_entity();
            ASSERT_TRUE(enable(world, rng, time));
            ASSERT_TRUE(enable_lifecycle(world, rng, time));
            auto request = legacy(1, 1, actor, PlaceEntityAction{actor, destination});
            if (roll) request.payload = ActionOperation{StreamRollAction{7, 0, UINT64_MAX}};
            request.lifecycle.emplace().recipients = {actor};
            ASSERT_EQ(time.schedule(world, request), TimelineStatus::completed);
            const auto before = save(world, rng, time);
            TimelineResult result;
            { AllocationFailure fail{fault}; result = time.advance(world, rng, 1, AgendaWorkBudget{}, allow); }
            if (result.status == TimelineStatus::allocation_failure) {
                ++failures;
                ASSERT_TRUE(allocation_failed);
                EXPECT_EQ(result.processed, 0U);
                EXPECT_EQ(save(world, rng, time).bytes, before.bytes);
                EXPECT_FALSE(time.event(1));
                EXPECT_FALSE(time.poll_propagation(1).delivery);
                ASSERT_EQ(time.advance(world, rng, 1, AgendaWorkBudget{}, allow).processed, 1U);
            } else {
                ASSERT_EQ(result.status, TimelineStatus::completed);
                ASSERT_FALSE(allocation_failed);
                completed = true;
            }
            ASSERT_TRUE(time.event(1));
            EXPECT_EQ(time.event(1)->transaction(), 1U);
            ASSERT_TRUE(time.poll_propagation(1).delivery);
            EXPECT_EQ(time.schedule(world, request), TimelineStatus::no_change);
            if (roll) {
                RandomStreams independent{42};
                EXPECT_EQ(time.find(1)->receipt.roll, independent.stream(7).next());
            } else EXPECT_EQ(world.container_of(actor).container, destination);
            if (completed) break;
        }
        EXPECT_TRUE(completed);
        EXPECT_GT(failures, 0U);
    }
}

TEST(TimelineAllocation, I2RestoreOfControlAndPartiallyDeliveredEventIsAtomic) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity(), witness = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_lifecycle(world, rng, time));
    auto request = legacy(1, 2, actor, StreamRollAction{7, 0, UINT64_MAX});
    request.lifecycle.emplace().recipients = {actor, witness};
    ASSERT_EQ(time.schedule(world, request), TimelineStatus::completed);
    ASSERT_EQ(time.schedule(world, control(2, 1, actor, AgendaControlKind::cancel, 1)),
              TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 2, AgendaWorkBudget{}, allow).processed, 2U);
    const auto delivery = time.poll_propagation(2).delivery;
    ASSERT_TRUE(delivery);
    ASSERT_EQ(time.ack_propagation(*delivery), TimelineStatus::completed);
    const auto checkpoint = save(world, rng, time);
    ASSERT_EQ(checkpoint.status, CampaignArchiveStatus::success);

    WorldState target;
    RandomStreams target_rng{99};
    Timeline target_time;
    ASSERT_TRUE(target.create_entity().is_valid());
    const auto unchanged = save(target, target_rng, target_time);
    bool completed = false;
    for (std::size_t fault = 0; fault < 256; ++fault) {
        CampaignArchiveStatus status;
        { AllocationFailure fail{fault};
          status = CampaignPersistence::load(checkpoint.bytes, target, target_rng, target_time); }
        if (status == CampaignArchiveStatus::allocation_failure) {
            ASSERT_TRUE(allocation_failed);
            EXPECT_EQ(save(target, target_rng, target_time).bytes, unchanged.bytes);
            continue;
        }
        ASSERT_EQ(status, CampaignArchiveStatus::success);
        EXPECT_EQ(save(target, target_rng, target_time).bytes, checkpoint.bytes);
        completed = true;
        break;
    }
    EXPECT_TRUE(completed);
    const auto remaining = target_time.poll_propagation(1).delivery;
    ASSERT_TRUE(remaining);
    EXPECT_EQ(remaining->recipient, witness);
    EXPECT_EQ(target_time.find(1)->receipt.intervention, 2U);
}
TEST(TimelineAllocation, I2ControlAllocationDoesNotStopTheTargetUntilCommit) {
    bool completed = false;
    std::size_t injected = 0;
    for (std::size_t fault = 0; fault < 256; ++fault) {
        WorldState world;
        RandomStreams rng{42};
        Timeline time;
        const auto actor = world.create_entity();
        ASSERT_TRUE(enable(world, rng, time));
        ASSERT_TRUE(enable_lifecycle(world, rng, time));
        ASSERT_EQ(time.schedule(world, legacy(1, 2, actor, StreamRollAction{7, 0, UINT64_MAX})),
                  TimelineStatus::completed);
        ASSERT_EQ(time.schedule(world, control(2, 1, actor, AgendaControlKind::cancel, 1)),
                  TimelineStatus::completed);
        const auto before = save(world, rng, time);
        TimelineResult result;
        { AllocationFailure fail{fault}; result = time.advance(world, rng, 1, AgendaWorkBudget{}, allow); }
        if (result.status == TimelineStatus::allocation_failure) {
            ++injected;
            EXPECT_TRUE(allocation_failed);
            EXPECT_EQ(time.effective_state(1), TimedState::pending);
            EXPECT_EQ(save(world, rng, time).bytes, before.bytes);
            continue;
        }
        ASSERT_EQ(result.status, TimelineStatus::completed);
        EXPECT_FALSE(allocation_failed);
        EXPECT_EQ(time.effective_state(1), TimedState::cancelled);
        EXPECT_EQ(time.advance(world, rng, 2).processed, 1U);
        EXPECT_EQ(time.find(1)->receipt.intervention, 2U);
        EXPECT_EQ(rng.stream_count(), 0U);
        completed = true;
        break;
    }
    EXPECT_TRUE(completed);
    EXPECT_GT(injected, 0U);
}
TEST(TimelineAllocation, I2AdmissionReservesTheFutureEventBeforeIssuingIdentity) {
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_lifecycle(world, rng, time));
    auto request = legacy(1, 1, actor, RemoveContainmentAction{actor});
    request.lifecycle.emplace().recipients = {actor};
    const auto original = save(world, rng, time);
    bool scheduled = false;
    std::size_t injected = 0;
    for (std::size_t fault = 0; fault < 256; ++fault) {
        TimelineStatus status;
        { AllocationFailure fail{fault}; status = time.schedule(world, request); }
        if (status == TimelineStatus::allocation_failure) {
            ++injected;
            EXPECT_TRUE(allocation_failed);
            EXPECT_EQ(save(world, rng, time).bytes, original.bytes);
            continue;
        }
        ASSERT_EQ(status, TimelineStatus::completed);
        EXPECT_FALSE(allocation_failed);
        scheduled = true;
        break;
    }
    ASSERT_TRUE(scheduled);
    EXPECT_GT(injected, 1U);
    TimelineResult result;
    { AllocationFailure fail{0}; result = time.advance(world, rng, 1, AgendaWorkBudget{}, allow); }
    EXPECT_FALSE(allocation_failed);
    ASSERT_EQ(result.status, TimelineStatus::completed);
    EXPECT_EQ(result.events, 1U);
    EXPECT_EQ(time.schedule(world, request), TimelineStatus::no_change);
}
TEST(TimelineAllocation, CommitmentReservationKeepsPrefixOnAllocationFailure) {
    using namespace agenda_fixture;
    using enum CommitmentOperation;
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity(), resource = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_commitments(world, rng, time));
    const std::array opening{
        commitment_request(1, 0, actor, {.operation = propose, .participant = actor, .window = {0, 9}, .cursor = 1}),
        commitment_request(2, 9, actor, {.operation = expire, .commitment = 1}),
        commitment_request(3, 0, actor, {.operation = register_resource, .resource = resource, .quantity = 1}),
        commitment_request(4, 0, actor, {.operation = accept, .commitment = 1}),
        commitment_request(5, 1, actor, {.operation = reserve, .commitment = 1, .resource = resource, .quantity = 1}, {3, 4})};
    for (const auto& request : opening) ASSERT_EQ(time.schedule(world, request), TimelineStatus::completed);
    ASSERT_EQ(time.advance(world, rng, 0, AgendaWorkBudget{}, allow).processed, 3U);
    const auto prefix = save(world, rng, time).bytes;
    TimelineResult result;
    { AllocationFailure fail{0}; result = time.advance(world, rng, 1, AgendaWorkBudget{}, allow); }
    EXPECT_TRUE(allocation_failed);
    EXPECT_EQ(result.status, TimelineStatus::allocation_failure);
    EXPECT_EQ(result.processed, 0U);
    EXPECT_EQ(save(world, rng, time).bytes, prefix);
    EXPECT_EQ(time.reservation(5), nullptr);
    EXPECT_EQ(time.reservation_capacity(resource)->available(), 1U);
    ASSERT_EQ(time.advance(world, rng, 1, AgendaWorkBudget{}, allow).processed, 1U);
    EXPECT_EQ(time.reservation(5)->state, ReservationState::held);
    EXPECT_EQ(time.reservation_capacity(resource)->available(), 0U);

    const auto archive = save(world, rng, time).bytes;
    ASSERT_NE(archive, prefix);
    bool reached_end = false;
    for (std::size_t fault = 0; fault < 256; ++fault) {
        CampaignArchiveStatus status;
        { AllocationFailure fail{fault}; status = CampaignPersistence::load(prefix, world, rng, time); }
        if (status == CampaignArchiveStatus::success) {
            reached_end = true;
            EXPECT_EQ(save(world, rng, time).bytes, prefix);
            break;
        }
        EXPECT_EQ(status, CampaignArchiveStatus::allocation_failure);
        EXPECT_EQ(save(world, rng, time).bytes, archive);
    }
    EXPECT_TRUE(reached_end);
}

} // namespace

TEST(TimelineAllocation, I3EnrollmentChangeCrossingAndRestorePreserveAtomicity) {
    using namespace agenda_fixture;
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_temporal(world, rng, time));
    const auto pristine = save(world, rng, time);
    ASSERT_EQ(pristine.status, CampaignArchiveStatus::success);
    const auto row = temporal_row(actor, 1, 100, 10, 0, 1000, {150}, {5, 6});
    bool enrolled{};
    for (std::size_t fault = 0; fault < 256; ++fault) {
        ASSERT_EQ(CampaignPersistence::load(pristine.bytes, world, rng, time), CampaignArchiveStatus::success);
        TimelineStatus status;
        { AllocationFailure fail{fault}; status = time.enroll_temporal(world, row, allow_enrollment); }
        if (status == TimelineStatus::completed) {
            enrolled = true;
            break;
        }
        ASSERT_EQ(status, TimelineStatus::allocation_failure) << fault;
        EXPECT_EQ(save(world, rng, time).bytes, pristine.bytes);
    }
    ASSERT_TRUE(enrolled);
    auto change = temporal_change(1, 3, actor, row.identity, 0, 5, 0, 1000);
    auto& payload = std::get<AgendaTemporalChange>(change.payload);
    payload.replace_dependencies = true;
    payload.dependencies = {7, 9};
    ASSERT_EQ(time.schedule(world, change), TimelineStatus::completed);
    const auto pending = save(world, rng, time);
    ASSERT_EQ(pending.status, CampaignArchiveStatus::success);
    const auto exercise = [&](const auto& starting, std::uint64_t horizon) {
        for (std::size_t fault = 0; fault < 256; ++fault) {
            ASSERT_EQ(CampaignPersistence::load(starting.bytes, world, rng, time), CampaignArchiveStatus::success);
            TimelineResult result;
            { AllocationFailure fail{fault}; result = time.advance(world, rng, horizon, AgendaWorkBudget{}, allow); }
            if (result.status == TimelineStatus::completed) {
                EXPECT_EQ(result.processed, 1U);
                return;
            }
            ASSERT_EQ(result.status, TimelineStatus::allocation_failure) << fault;
            EXPECT_EQ(result.processed, 0U);
            EXPECT_EQ(save(world, rng, time).bytes, starting.bytes);
        }
        ADD_FAILURE() << "allocation sweep never reached a successful advance";
    };
    exercise(pending, 4);
    const auto changed = save(world, rng, time);
    ASSERT_EQ(changed.status, CampaignArchiveStatus::success);
    exercise(changed, 8);
    const auto crossed = save(world, rng, time);
    ASSERT_EQ(crossed.status, CampaignArchiveStatus::success);
    bool restored{};
    for (std::size_t fault = 0; fault < 512; ++fault) {
        CampaignArchiveStatus status;
        { AllocationFailure fail{fault}; status = CampaignPersistence::load(changed.bytes, world, rng, time); }
        if (status == CampaignArchiveStatus::success) {
            restored = true;
            break;
        }
        ASSERT_EQ(status, CampaignArchiveStatus::allocation_failure) << fault;
        EXPECT_EQ(save(world, rng, time).bytes, crossed.bytes);
    }
    ASSERT_TRUE(restored);
    EXPECT_EQ(save(world, rng, time).bytes, changed.bytes);
    EXPECT_EQ(time.temporal_frontier(row.identity), 7U);
    EXPECT_EQ(time.temporal_subscription_count(), 2U);
}

TEST(TimelineAllocation, I3CrossingsCannotExhaustTheOrdinalsReservedForFollowingEffects) {
    using namespace agenda_fixture;
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    const auto actor = world.create_entity();
    const auto target = world.create_entity();
    ASSERT_TRUE(enable(world, rng, time));
    ASSERT_TRUE(enable_temporal(world, rng, time));
    const auto row = temporal_row(actor, 1, 0, 10, 0, 100, {1, 2, 3, 4});
    ASSERT_EQ(time.enroll_temporal(world, row, allow_enrollment), TimelineStatus::completed);
    const auto place = legacy(1, 2, actor, PlaceEntityAction{actor, target});
    ASSERT_EQ(time.schedule(world, place), TimelineStatus::completed);
    EXPECT_EQ(time.advance(world, rng, 2, AgendaWorkBudget{4, 0, 4}, allow).processed, 4U);
    const auto partial = save(world, rng, time);
    ASSERT_EQ(partial.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load(partial.bytes, world, rng, time), CampaignArchiveStatus::success);
    // Consolidation plus ordinal publication have been reserved. The world
    // effect may fail while staging, and no allocation can occur after it.
    bool completed{};
    for (std::size_t fault = 0; fault < 256; ++fault) {
        ASSERT_EQ(CampaignPersistence::load(partial.bytes, world, rng, time), CampaignArchiveStatus::success);
        TimelineResult result;
        { AllocationFailure fail{fault}; result = time.advance(world, rng, 2, AgendaWorkBudget{}, allow); }
        if (result.status == TimelineStatus::completed) {
            EXPECT_EQ(result.processed, 1U);
            EXPECT_EQ(world.container_of(actor).container, target);
            EXPECT_EQ(time.find(1)->receipt.state, TimedState::accepted);
            completed = true;
            break;
        }
        ASSERT_EQ(result.status, TimelineStatus::allocation_failure) << fault;
        EXPECT_EQ(save(world, rng, time).bytes, partial.bytes);
    }
    EXPECT_TRUE(completed);
}
