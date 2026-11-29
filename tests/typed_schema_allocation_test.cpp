#include <corerpg/typed_schema.hpp>

#include <gtest/gtest.h>

#include <array>
#include <cstdlib>
#include <limits>
#include <new>

namespace {
constexpr auto disabled = std::numeric_limits<std::size_t>::max();
thread_local std::size_t before_failure = disabled;
thread_local bool injected = false;

class FailAllocation final {
public:
    explicit FailAllocation(std::size_t index) noexcept {
        before_failure = index;
        injected = false;
    }

    ~FailAllocation() { before_failure = disabled; }
};
} // namespace

// The overrides are local to this executable. Assertions run after disarming them.
void* operator new(std::size_t size) {
    if (before_failure != disabled) {
        if (before_failure == 0) {
            injected = true;
            before_failure = disabled;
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

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(size);
    } catch (const std::bad_alloc&) {
        return nullptr;
    }
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return ::operator new(size, std::nothrow); }
void operator delete(void* memory, const std::nothrow_t&) noexcept { std::free(memory); }
void operator delete[](void* memory, const std::nothrow_t&) noexcept { std::free(memory); }

namespace {
using namespace corerpg::typed;
using corerpg::EntityId;

constexpr TypeId device{"device"};
constexpr PropertyKey charge{device, PropertyId{"charge"}};
constexpr PropertyKey mode{device, PropertyId{"mode"}};
constexpr PropertyKey peer{device, PropertyId{"peer"}};
constexpr std::array modes{EnumId{"idle"}, EnumId{"running"}};
constexpr std::array fields{
    PropertySpec{charge.property, ScalarSpec{SignedSpec{SignedInteger{0}, SignedInteger{20}, {}}},
                 Presence::required, Mutability::effect_mutable},
    PropertySpec{mode.property, ScalarSpec{EnumSpec{modes}}},
    PropertySpec{peer.property, CollectionSpec{ReferenceSpec{device}, 1, 2}},
};
constexpr std::array types{TypeSpec{device, fields}};
constexpr std::array members{charge};
constexpr std::array limits{ConservationSpec{ConservationId{"charge_transfer"}, members}};
constexpr SchemaSpec input{NamespaceId{"test.allocation"}, 1, types, limits};

TEST(TypedSchemaAllocation, EveryFailedBuildLeavesExistingRegistryUsableAndReturnsNoRegistry) {
    const auto reference = SchemaRegistry::build(input);
    ASSERT_EQ(reference.status, SchemaStatus::ok);
    ASSERT_TRUE(reference.registry);
    const auto& registry = *reference.registry;
    const auto fingerprint = registry.fingerprint();
    const auto* property = registry.find_property(mode);
    const ValueView value = ScalarValue{modes.front()};

    auto updated = input;
    updated.version = 2;
    for (std::size_t index = 0; index < 64; ++index) {
        auto candidate = [&] {
            const FailAllocation failure{index};
            return SchemaRegistry::build(updated);
        }();
        EXPECT_EQ(registry.fingerprint(), fingerprint) << index;
        EXPECT_EQ(registry.find_property(mode), property) << index;
        EXPECT_EQ(registry.validate(mode, value), ValueStatus::ok) << index;
        if (!injected) {
            ASSERT_EQ(candidate.status, SchemaStatus::ok);
            ASSERT_TRUE(candidate.registry);
            EXPECT_EQ(candidate.registry->schema().version, 2U);
            EXPECT_NE(candidate.registry->fingerprint(), fingerprint);
            EXPECT_GT(index, 0U);
            RecordProperty("injected_allocation_failures", static_cast<int>(index));
            return;
        }
        EXPECT_EQ(candidate.status, SchemaStatus::allocation_failure) << index;
        EXPECT_FALSE(candidate.registry) << index;
    }
    FAIL() << "Build never completed after injecting each allocation failure";
}

TEST(TypedSchemaAllocation, PreflightAndRegistryReadsDoNotAllocate) {
    const auto result = SchemaRegistry::build(input);
    ASSERT_EQ(result.status, SchemaStatus::ok);
    const auto& registry = *result.registry;
    const std::array bindings{EntityTypeBinding{EntityId{7}, device}};
    const std::array<ScalarValue, 1> items{ReferenceValue{EntityId{7}, device}};
    const ValueView value = std::span<const ScalarValue>{items};
    const auto fingerprint = registry.fingerprint();
    auto malformed = input;
    malformed.name_space = NamespaceId{"invalid..namespace"};

    const auto error = [&] {
        const FailAllocation failure{0};
        return SchemaRegistry::build(malformed);
    }();
    EXPECT_EQ(error.status, SchemaStatus::invalid_key);
    EXPECT_FALSE(injected);

    const PropertySpec* property;
    ValueStatus valid;
    ValueStatus invalid;
    std::uint64_t copy_fingerprint;
    {
        const FailAllocation failure{0};
        const auto copy = registry;
        copy_fingerprint = copy.fingerprint();
        property = copy.find_property(peer);
        valid = copy.validate(peer, value, bindings);
        invalid = copy.validate(peer, value);
    }
    EXPECT_FALSE(injected);
    EXPECT_EQ(copy_fingerprint, fingerprint);
    EXPECT_NE(property, nullptr);
    EXPECT_EQ(valid, ValueStatus::ok);
    EXPECT_EQ(invalid, ValueStatus::unresolved_reference);
}
} // namespace
