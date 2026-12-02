#include <corerpg/procedural.hpp>

#include "fixtures/procedural_reserves_fixture.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdlib>
#include <limits>
#include <new>
#include <type_traits>

namespace {
constexpr auto disarmed = std::numeric_limits<std::size_t>::max();
thread_local std::size_t before_failure = disarmed;
thread_local bool injected = false;

class FailAllocation final {
public:
    explicit FailAllocation(std::size_t index) noexcept {
        before_failure = index;
        injected = false;
    }

    ~FailAllocation() { before_failure = disarmed; }
};
} // namespace

// Kept in a separate executable, as in the other Core allocation tests.
void* operator new(std::size_t size) {
    if (before_failure != disarmed) {
        if (before_failure == 0) {
            injected = true;
            before_failure = disarmed;
            throw std::bad_alloc{};
        }
        --before_failure;
    }
    if (auto* memory = std::malloc(size == 0 ? 1 : size)) {
        return memory;
    }
    throw std::bad_alloc{};
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

// GoogleTest can use nothrow buffers. Keep allocation and deallocation
// in the same family when the sanitizer intercepts the runtime.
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
void operator delete(void* memory, const std::nothrow_t&) noexcept { std::free(memory); }
void operator delete[](void* memory, const std::nothrow_t&) noexcept { std::free(memory); }

namespace {
using namespace corerpg;

template<class Input, class Build>
void verify_manifest_allocation_failures(const Input& input, Build build) {
    const auto original = input;
    for (std::size_t index = 0; index < 128; ++index) {
        const auto result = [&] {
            const FailAllocation failure{index};
            return build(input);
        }();
        EXPECT_EQ(input, original);
        if (!injected) {
            EXPECT_EQ(result.status, ProceduralStatus::success);
            EXPECT_TRUE(result.manifest);
            EXPECT_GT(index, 0U);
            ::testing::Test::RecordProperty("injected_allocation_failures", static_cast<int>(index));
            return;
        }
        EXPECT_EQ(result.status, ProceduralStatus::allocation_failure) << index;
        EXPECT_FALSE(result.manifest) << index;
    }
    FAIL() << "Build did not complete after testing every allocation";
}

constexpr std::string_view short_id = "old.pack:a";
constexpr std::string_view long_pack = "new.long-pack-name-for-allocation";
constexpr std::string_view long_path = "new-local-path-for-allocation/long-segment";
constexpr std::string_view long_id =
    "new.long-pack-name-for-allocation:new-local-path-for-allocation/long-segment";

void verify_definition(const DefinitionId& actual, const DefinitionId& expected) {
    EXPECT_EQ(actual.value(), expected.value());
    EXPECT_EQ(actual.pack_id().value(), expected.pack_id().value());
    EXPECT_EQ(actual.local_path(), expected.local_path());
}

template<class Value, class Verify>
void verify_copy_assignment(const Value& original, const Value& source, Verify verify) {
    const auto source_before = source;
    for (std::size_t index = 0; index < 64; ++index) {
        SCOPED_TRACE(index);
        auto destination = original;
        bool threw = false;
        try {
            const FailAllocation failure{index};
            destination = source;
        } catch (const std::bad_alloc&) {
            threw = true;
        }

        EXPECT_EQ(threw, injected);
        verify(source, source_before);
        verify(destination, threw ? original : source_before);
        if (!threw) {
            EXPECT_GT(index, 0U);
            ::testing::Test::RecordProperty("copy_assignment_failures", static_cast<int>(index));
            return;
        }
    }
    FAIL() << "Copy assignment did not complete after testing every allocation";
}

TEST(ProceduralAllocation, CapabilityIdCopyAssignmentPreservesIdentityAndManifestInput) {
    const auto original = CapabilityId::parse(short_id).value();
    const auto source = CapabilityId::parse(long_id).value();
    verify_copy_assignment(original, source, [](const auto& actual, const auto& expected) {
        verify_definition(actual.definition(), expected.definition());
        const std::array input{
            CapabilityDescriptor{actual, 1, CapabilityMode::enabled, "standard", {}, {}},
        };
        const auto result = CapabilityManifest::build(1, input);
        ASSERT_TRUE(result.manifest);
        verify_definition(result.manifest->descriptors().front().id.definition(), expected.definition());
    });
}

TEST(ProceduralAllocation, RecipeIdCopyAssignmentPreservesIdentity) {
    const auto original = RecipeId::parse(short_id).value();
    const auto source = RecipeId::parse(long_id).value();
    verify_copy_assignment(original, source, [](const auto& actual, const auto& expected) {
        verify_definition(actual.definition(), expected.definition());
    });
}

TEST(ProceduralAllocation, RecipeRefCopyAssignmentPreservesAllFieldsAndManifestInput) {
    const auto original = RecipeRef::make(RecipeId::parse(short_id).value(), 1, {1}, {2}).value();
    const auto source = RecipeRef::make(RecipeId::parse(long_id).value(), 2, {3}, {4}).value();
    verify_copy_assignment(original, source, [](const auto& actual, const auto& expected) {
        EXPECT_EQ(actual, expected);
        verify_definition(actual.id().definition(), expected.id().definition());
        const std::array input{RecipeDescriptor{actual, {}}};
        const auto result = RecipeManifest::build(expected.catalog_fingerprint(), input);
        ASSERT_TRUE(result.manifest);
        const auto& ref = result.manifest->descriptors().front().ref;
        EXPECT_EQ(ref, expected);
        verify_definition(ref.id().definition(), expected.id().definition());
    });
}

TEST(ProceduralAllocation, KeyCopyAssignmentPreservesTupleAndSeed) {
    const auto original = ProceduralKey::parse("old.pack", "a", "site", "x").value();
    const auto source = ProceduralKey::parse(long_pack, long_path, "long-entity-class-for-allocation",
                                             "long-local-key-for-allocation").value();
    verify_copy_assignment(original, source, [](const auto& actual, const auto& expected) {
        EXPECT_EQ(actual, expected);
        const auto actual_seed = SeedPolicy::derive_v1(42, actual, 1, "origin/profile");
        const auto expected_seed = SeedPolicy::derive_v1(42, expected, 1, "origin/profile");
        ASSERT_TRUE(actual_seed && expected_seed);
        EXPECT_EQ(actual_seed->digest(), expected_seed->digest());
    });
}

template<class Manifest>
constexpr bool manifest_is_handle_only = !std::is_copy_constructible_v<Manifest> &&
    !std::is_copy_assignable_v<Manifest> && !std::is_move_constructible_v<Manifest> &&
    !std::is_move_assignable_v<Manifest>;

static_assert(manifest_is_handle_only<CapabilityManifest>);
static_assert(manifest_is_handle_only<RecipeManifest>);

TEST(ProceduralAllocation, ValidatedManifestOwnershipTransfersWithoutAllocation) {
    auto caps = CapabilityManifest::build(1, {});
    auto recipes = RecipeManifest::build({1}, {});
    ASSERT_TRUE(caps.manifest && recipes.manifest);
    const auto* original_caps = caps.manifest.get();
    const auto* original_recipes = recipes.manifest.get();
    const auto fingerprints = std::array{original_caps->fingerprint(),
                                         original_recipes->catalog_fingerprint()};
    auto cap_result = [&] {
        const FailAllocation failure{0};
        return std::move(caps);
    }();
    EXPECT_FALSE(injected);
    ASSERT_EQ(cap_result.manifest.get(), original_caps);
    EXPECT_EQ(cap_result.manifest->fingerprint(), fingerprints.front());
    EXPECT_FALSE(caps.manifest);

    auto recipe_result = RecipeManifest::build({}, {});
    {
        const FailAllocation failure{0};
        recipe_result = std::move(recipes);
    }
    EXPECT_FALSE(injected);
    ASSERT_EQ(recipe_result.manifest.get(), original_recipes);
    EXPECT_EQ(recipe_result.manifest->catalog_fingerprint(), fingerprints.back());
    EXPECT_FALSE(recipes.manifest);
}

TEST(ProceduralAllocation, CapabilityBuildReturnsNoPartialResultAtEveryAllocation) {
    const auto base = CapabilityId::parse("test.pack:long-base-definition-id").value();
    const auto child = CapabilityId::parse("test.pack:long-child-definition-id").value();
    const std::array input{
        CapabilityDescriptor{child, 1, CapabilityMode::enabled, "large-depth-identifier", {}, {{base, 1}}},
        CapabilityDescriptor{base, 1, CapabilityMode::enabled, "large-depth-identifier", {}, {}},
    };
    verify_manifest_allocation_failures(input, [](const auto& descriptors) {
        return CapabilityManifest::build(1, descriptors);
    });
}

TEST(ProceduralAllocation, RecipeBuildReturnsNoPartialResultAtEveryAllocation) {
    const auto base = RecipeId::parse("test.pack:long-base-definition-id").value();
    const auto child = RecipeId::parse("test.pack:long-child-definition-id").value();
    const std::array input{
        RecipeDescriptor{RecipeRef::make(child, 1, {}, {}).value(), {{base, 1}}},
        RecipeDescriptor{RecipeRef::make(base, 1, {}, {}).value(), {}},
    };
    verify_manifest_allocation_failures(input, [](const auto& descriptors) {
        return RecipeManifest::build({}, descriptors);
    });
}

TEST(ProceduralAllocation, LimitsAndInvalidCatalogAreRejectedBeforeAllocating) {
    const auto id = CapabilityId::parse("test.pack:base").value();
    const CapabilityDescriptor base{id, 1, CapabilityMode::enabled, "standard", {}, {}};
    std::vector input(CapabilityManifest::max_capabilities + 1, base);
    const auto caps = [&] {
        const FailAllocation failure{0};
        return CapabilityManifest::build(1, input);
    }();
    EXPECT_FALSE(injected);
    EXPECT_EQ(caps.status, ProceduralStatus::limit_exceeded);

    auto excess = base;
    excess.dependencies.assign(CapabilityManifest::max_dependencies_per_capability + 1, {id, 1});
    const auto degree = [&] {
        const FailAllocation failure{0};
        return CapabilityManifest::build(1, std::span{&excess, 1});
    }();
    EXPECT_FALSE(injected);
    EXPECT_EQ(degree.status, ProceduralStatus::limit_exceeded);

    const auto recipe = RecipeId::parse("test.pack:base").value();
    const RecipeDescriptor descriptor{RecipeRef::make(recipe, 1, {}, {1}).value(), {}};
    const auto recipes = [&] {
        const FailAllocation failure{0};
        return RecipeManifest::build({}, std::span{&descriptor, 1});
    }();
    EXPECT_FALSE(injected);
    EXPECT_EQ(recipes.status, ProceduralStatus::incompatible_catalog);
}

TEST(ProceduralAllocation, SeedDerivationAndOversizedIdentityUseNoAllocation) {
    const auto key = ProceduralKey::parse("test.pack", "region/a", "person", "npc/a").value();
    const std::string oversized = "test." + std::string(400, 'a');
    bool derived, rejected;
    {
        const FailAllocation failure{0};
        derived = SeedPolicy::derive_v1(42, key, 1, "origin/profile").has_value();
        rejected = !ProceduralKey::parse(oversized, "region/a", "person", "npc/a") &&
                   !CapabilityId::parse(oversized) && !RecipeId::parse(oversized);
    }
    EXPECT_FALSE(injected);
    EXPECT_TRUE(derived);
    EXPECT_TRUE(rejected);
}
} // namespace

namespace {
using namespace admission_fixture;

TEST(ProceduralAdmissionAllocation, BootstrapPreservesAllDestinationsAtEveryAllocation) {
    for (std::size_t index = 0; index < 256; ++index) {
        Fixture run;
        const auto before = run.save().bytes;
        const auto result = [&] {
            const FailAllocation failure{index};
            return run.bootstrap();
        }();
        if (!injected) {
            EXPECT_EQ(result.status, StateStatus::ok);
            EXPECT_GT(index, 0U);
            RecordProperty("bootstrap_allocation_points", static_cast<int>(index));
            return;
        }
        EXPECT_EQ(result.status, StateStatus::allocation_failure) << index;
        EXPECT_TRUE(result.admitted().empty());
        EXPECT_EQ(run.save().bytes, before);
        EXPECT_FALSE(run.world.typed_profile_active());
        EXPECT_EQ(run.world.revision(), 0U);
        EXPECT_EQ(run.world.entity_count(), 0U);
    }
    FAIL() << "Bootstrap did not reach a successful publication";
}

TEST(ProceduralAdmissionAllocation, RestorePreservesAllDestinationsAtEveryAllocation) {
    Fixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    static_cast<void>(run.rng.stream(3).next());
    const auto bytes = run.save().bytes;
    for (std::size_t index = 0; index < 512; ++index) {
        Fixture destination;
        ASSERT_EQ(destination.bootstrap().status, StateStatus::ok);
        const auto before = destination.save().bytes;
        const auto result = [&] {
            const FailAllocation failure{index};
            return CampaignPersistence::load_typed(bytes, destination.world, destination.rng, destination.timeline,
                destination.profile, destination.trusted());
        }();
        if (!injected) {
            EXPECT_EQ(result, CampaignArchiveStatus::success);
            EXPECT_GT(index, 0U);
            EXPECT_EQ(destination.save().bytes, bytes);
            RecordProperty("restore_allocation_points", static_cast<int>(index));
            return;
        }
        EXPECT_EQ(result, CampaignArchiveStatus::allocation_failure) << index;
        EXPECT_EQ(destination.save().bytes, before);
    }
    FAIL() << "Restore did not reach a successful publication";
}

TEST(ProceduralAdmissionAllocation, MixedAdmissionPreservesPublishedStateAtEveryAllocation) {
    const auto key = *ProceduralKey::parse("test.pack", "region/b", "site", "site/2");
    const std::array scope{site_id};
    for (std::size_t index = 0; index < 256; ++index) {
        Fixture run;
        ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
        static_cast<void>(run.rng.stream(3).next());
        const auto before = run.save().bytes;
        const std::array outgoing{AdmissionRelation{RelationKind{9}, &run.site}};
        const std::array batch{run.batch[1],
            AdmissionCandidate{key, run.site_recipe, OriginKind::procedural, run.outpost,
                               site_type, Lifecycle::active, {}, {}, outgoing}};
        const auto request = run.request(batch, site_id, scope);
        const auto result = [&] {
            const FailAllocation failure{index};
            return TypedState::admit(run.world, request, run.trusted());
        }();
        if (!injected) {
            EXPECT_EQ(result.status, StateStatus::ok);
            EXPECT_EQ(run.world.revision(), 9U);
            EXPECT_GT(index, 0U);
            RecordProperty("mixed_allocation_points", static_cast<int>(index));
            return;
        }
        EXPECT_EQ(result.status, StateStatus::allocation_failure) << index;
        EXPECT_TRUE(result.admitted().empty());
        EXPECT_FALSE(TypedState::origin(run.world, key));
        EXPECT_EQ(run.save().bytes, before);
    }
    FAIL() << "Mixed admission did not reach a successful publication";
}
} // namespace

namespace {
using namespace admission_fixture;

TEST(ProceduralReservesAllocation, DeclarationAndMaterializationAreTransactionalAtEveryAllocation) {
    for (const bool bootstrap : {true, false}) {
        bool published = false;
        for (std::size_t index = 0; index < 512; ++index) {
            ReserveFixture run;
            auto& core = run.core;
            const std::array scope{reserve_group};
            if (!bootstrap) {
                ASSERT_EQ(TypedState::activate_and_admit(core.world, core.timeline, core.profile,
                    core.request(std::span{run.batch}.first(1)), core.trusted()).status, StateStatus::ok);
                static_cast<void>(core.rng.stream(3).next());
            }
            const auto before = core.save().bytes;
            const auto result = [&] {
                const FailAllocation failure{index};
                if (bootstrap) return run.bootstrap();
                return TypedState::admit(core.world, core.request(run.batch, reserve_group, scope), core.trusted());
            }();
            if (!injected) {
                ASSERT_EQ(result.status, StateStatus::ok);
                ASSERT_EQ(result.admitted().size(), 3U);
                EXPECT_EQ(core.world.population_of(reserve_group)->latent, 48U);
                RecordProperty(bootstrap ? "reserve_bootstrap_points" : "reserve_materialization_points",
                               static_cast<int>(index));
                published = true;
                break;
            }
            EXPECT_EQ(result.status, StateStatus::allocation_failure) << index;
            EXPECT_TRUE(result.admitted().empty());
            EXPECT_EQ(core.save().bytes, before) << index;
        }
        EXPECT_TRUE(published);
    }
}

TEST(ProceduralReservesAllocation, RestorePreservesAllDestinationsAtEveryAllocation) {
    ReserveFixture source;
    ASSERT_EQ(source.bootstrap().status, StateStatus::ok);
    static_cast<void>(source.core.rng.stream(3).next());
    const auto archive = source.core.save().bytes;
    for (std::size_t index = 0; index < 512; ++index) {
        ReserveFixture target;
        ASSERT_EQ(target.core.bootstrap().status, StateStatus::ok);
        const auto before = target.core.save().bytes;
        const auto status = [&] {
            const FailAllocation failure{index};
            return target.load(archive);
        }();
        if (!injected) {
            ASSERT_EQ(status, CampaignArchiveStatus::success);
            EXPECT_EQ(target.core.save().bytes, archive);
            RecordProperty("reserve_restore_points", static_cast<int>(index));
            return;
        }
        EXPECT_EQ(status, CampaignArchiveStatus::allocation_failure) << index;
        EXPECT_EQ(target.core.save().bytes, before) << index;
    }
    FAIL() << "Restore did not complete after testing every allocation";
}
} // namespace
