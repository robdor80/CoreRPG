#include <corerpg/persistence.hpp>
#include "../examples/external_content_restore.hpp"
#include "fixtures/composite_campaign_fixture.hpp"

#include <gtest/gtest.h>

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

using corerpg::EntityId;
using corerpg::Persistence;
using corerpg::PersistenceStatus;

class PersistenceAllocationTest : public ::testing::Test {
  protected:
    corerpg::WorldState source;
    corerpg::RandomStreams source_random{123};
    corerpg::WorldState target;
    corerpg::RandomStreams target_random{987};
    corerpg::CampaignSnapshot snapshot;
    corerpg::CampaignSnapshot original_target;
    std::vector<std::uint8_t> bytes;

    void SetUp() override {
        for (int i = 0; i < 6; ++i) {
            static_cast<void>(source.create_entity());
        }
        ASSERT_EQ(source.place_entity(EntityId{1}, EntityId{3}),
                  corerpg::ContainmentChange::applied);
        ASSERT_EQ(source.place_entity(EntityId{3}, EntityId{6}),
                  corerpg::ContainmentChange::applied);
        for (std::uint64_t id = 0; id < 7; ++id) {
            static_cast<void>(source_random.stream(id).next());
        }
        static_cast<void>(target.create_entity());
        static_cast<void>(target.create_entity());
        ASSERT_EQ(target.place_entity(EntityId{2}, EntityId{1}),
                  corerpg::ContainmentChange::applied);
        static_cast<void>(target_random.stream(45).next());
        snapshot = Persistence::capture(source, source_random);
        original_target = Persistence::capture(target, target_random);
        bytes = Persistence::serialize(snapshot).bytes;
    }

    template <typename Operation>
    void fail_each_allocation(Operation operation, bool replaces_target = false) {
        const auto* old_reference = target_random.find_stream(45);
        std::size_t failures = 0;
        bool completed = false;
        for (std::size_t index = 0; index < 512; ++index) {
            bool threw = false;
            PersistenceStatus status{};
            {
                AllocationFailure failure{index};
                try {
                    status = operation();
                } catch (const std::bad_alloc&) {
                    threw = true;
                }
            }
            ASSERT_EQ(threw, allocation_failed) << index;
            EXPECT_EQ(Persistence::capture(source, source_random), snapshot);
            EXPECT_EQ(Persistence::serialize(snapshot).bytes, bytes);
            if (threw) {
                ++failures;
                EXPECT_EQ(Persistence::capture(target, target_random), original_target) << index;
                EXPECT_EQ(target_random.find_stream(45), old_reference) << index;
                continue;
            }
            EXPECT_EQ(status, PersistenceStatus::success);
            EXPECT_EQ(Persistence::capture(target, target_random),
                      replaces_target ? snapshot : original_target);
            completed = true;
            break;
        }
        EXPECT_TRUE(completed);
        EXPECT_GT(failures, 0U);
        RecordProperty("injected_allocation_failures", static_cast<int>(failures));
    }
};

TEST_F(PersistenceAllocationTest, CapturePreservesSourceAtEveryAllocationFailure) {
    fail_each_allocation([&] {
        const auto captured = Persistence::capture(source, source_random);
        return captured == snapshot ? PersistenceStatus::success : PersistenceStatus::invalid_world;
    });
}

TEST_F(PersistenceAllocationTest, SerializePreservesInputsAtEveryAllocationFailure) {
    fail_each_allocation([&] { return Persistence::serialize(snapshot).status; });
}

TEST_F(PersistenceAllocationTest, DeserializePublishesNothingAtEveryAllocationFailure) {
    fail_each_allocation([&] { return Persistence::deserialize(bytes).status; });
}

TEST_F(PersistenceAllocationTest, RestorePreservesBothDestinationsAtEveryAllocationFailure) {
    fail_each_allocation([&] { return Persistence::restore(snapshot, target, target_random); },
                         true);
}

TEST_F(PersistenceAllocationTest, LoadPreservesBothDestinationsAtEveryAllocationFailure) {
    fail_each_allocation([&] { return Persistence::load(bytes, target, target_random); }, true);
}

TEST_F(PersistenceAllocationTest, ExternalMetadataAndLoadPreserveDestinationsAtEveryAllocationFailure) {
    const auto catalog = corerpg::ContentCatalog::create({});
    ASSERT_TRUE(catalog.succeeded());
    // Metadata from preflight is borrowed: comparison must not rebuild owned IDs.
    const corerpg_example::ExternalSaveMetadata metadata{
        1, {{"example.external-content-allocation", "1.0.0", std::string(64, 'a'), std::string(64, 'b')}},
        std::string(64, 'c')};
    bool metadata_valid = false;
    {
        AllocationFailure failure{0};
        metadata_valid = corerpg_example::valid_metadata(metadata);
    }
    EXPECT_TRUE(metadata_valid);
    EXPECT_FALSE(allocation_failed);
    fail_each_allocation([&] {
        const auto result = corerpg_example::restore_external_save(
            bytes, metadata, metadata, *catalog.catalog(), target, target_random);
        return result.persistence_status.value_or(PersistenceStatus::invalid_world);
    }, true);
}

TEST(CompositeAllocation, EveryStagingFailurePreservesWorldAndTheNextId) {
    using namespace composite_fixture;
    const auto config = profile();
    WorldState world;
    RandomStreams rng{123};
    Timeline time;
    ASSERT_TRUE(activate(world, rng, time, config));
    const auto previous = composite_fixture::bytes(world, rng, time);
    ASSERT_FALSE(previous.empty());
    const Mixed mixed;
    const auto tx = request(world, config, mixed.effects, creation_scope);
    for (std::size_t index = 0; index < 200; ++index) {
        CompositeResult applied{};
        {
            AllocationFailure fault{index};
            applied = TypedState::apply(world, tx);
        }
        if (!allocation_failed) {
            ASSERT_EQ(applied.status, StateStatus::ok) << index;
            ASSERT_EQ(applied.created().size(), 2U);
            EXPECT_EQ(applied.created().front().entity, first);
            EXPECT_GT(index, 6U);
            RecordProperty("injected_allocation_failures", static_cast<int>(index));
            return;
        }
        EXPECT_EQ(applied.status, StateStatus::allocation_failure) << index;
        EXPECT_TRUE(applied.created().empty());
        EXPECT_EQ(applied.revision_before, applied.revision_after);
        EXPECT_EQ(composite_fixture::bytes(world, rng, time), previous) << index;
    }
    FAIL() << "No successful transaction after exhausting the fault injection points";
}

TEST(CompositeAllocation, EveryRestoreFailurePreservesThePublishedCampaign) {
    using namespace composite_fixture;
    const auto config = profile();
    WorldState source;
    RandomStreams source_rng{123};
    Timeline source_time;
    ASSERT_TRUE(activate(source, source_rng, source_time, config));
    ASSERT_EQ(build(source, config, false).status, StateStatus::ok);
    const auto input = composite_fixture::bytes(source, source_rng, source_time);
    ASSERT_FALSE(input.empty());
    WorldState target;
    RandomStreams rng{321};
    Timeline time;
    ASSERT_TRUE(activate(target, rng, time, config));
    const auto previous = composite_fixture::bytes(target, rng, time);
    for (std::size_t index = 0; index < 300; ++index) {
        CampaignArchiveStatus restored{};
        {
            AllocationFailure fault{index};
            restored = CampaignPersistence::load_typed(input, target, rng, time, config);
        }
        if (!allocation_failed) {
            ASSERT_EQ(restored, CampaignArchiveStatus::success) << index;
            EXPECT_EQ(composite_fixture::bytes(target, rng, time), input);
            EXPECT_GT(index, 10U);
            RecordProperty("injected_allocation_failures", static_cast<int>(index));
            return;
        }
        EXPECT_EQ(restored, CampaignArchiveStatus::allocation_failure) << index;
        EXPECT_EQ(composite_fixture::bytes(target, rng, time), previous) << index;
    }
    FAIL() << "No successful restore after exhausting the fault injection points";
}

} // namespace
