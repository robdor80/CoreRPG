#include <corerpg/procedural.hpp>

#include <gtest/gtest.h>

#include <array>
#include <cstdlib>
#include <limits>
#include <new>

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
