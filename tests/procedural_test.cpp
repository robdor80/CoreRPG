#include <corerpg/history.hpp>
#include <corerpg/procedural.hpp>
#include <corerpg/random.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <limits>
#include <string>

namespace {
using namespace corerpg;

std::string hex(std::span<const std::uint8_t> bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string text;
    text.reserve(bytes.size() * 2);
    for (const auto byte : bytes) {
        text.push_back(digits[byte >> 4]);
        text.push_back(digits[byte & 0x0f]);
    }
    return text;
}

auto key(std::string_view region = "region/a", std::string_view local = "npc/0001") {
    return ProceduralKey::parse("test.pack", region, "person", local).value();
}

CapabilityDescriptor capability(std::string_view id, std::uint32_t version = 1) {
    return {CapabilityId::parse(id).value(), version, CapabilityMode::enabled, "standard", {}, {}};
}

RecipeDescriptor recipe(std::string_view id, std::uint32_t version = 1,
                        ProceduralFingerprint catalog = {}) {
    return {RecipeRef::make(RecipeId::parse(id).value(), version, {}, catalog).value(), {}};
}

TEST(ProceduralIdentity, AppliesOnlyTheApprovedI1GrammarsAndLengths) {
    const std::string pack = "a." + std::string(62, 'b');
    EXPECT_TRUE(ProceduralKey::parse(pack, std::string(128, 'r'), std::string(64, 'c'),
                                    std::string(128, 'k')));
    EXPECT_FALSE(ProceduralKey::parse(pack + 'b', "region/a", "person", "npc/1"));
    EXPECT_FALSE(ProceduralKey::parse(pack, std::string(129, 'r'), "person", "npc/1"));
    EXPECT_FALSE(ProceduralKey::parse(pack, "region/a", std::string(65, 'c'), "npc/1"));
    EXPECT_FALSE(ProceduralKey::parse(pack, "region/a", "person", std::string(129, 'k')));
    for (const auto invalid : {"test", "Test.pack", "test..pack", "test.pack.", "test.0pack",
                                "test_pack.a", "test.pack/a"}) {
        EXPECT_FALSE(ProceduralKey::parse(invalid, "region/a", "person", "npc/1")) << invalid;
    }
    for (const std::string_view invalid : {std::string_view{"a\0b", 3}, std::string_view{"\xff"},
             std::string_view{""}, std::string_view{"A"}, std::string_view{"/a"},
             std::string_view{"a/"}, std::string_view{"a//b"}, std::string_view{"a/../b"},
             std::string_view{"a/./b"}, std::string_view{"a b"}, std::string_view{"a\\b"},
             std::string_view{"_a"}, std::string_view{"a:b"}}) {
        EXPECT_FALSE(ProceduralKey::parse(pack, invalid, "person", "npc/1"));
        EXPECT_FALSE(ProceduralKey::parse(pack, "region/a", invalid, "npc/1"));
        EXPECT_FALSE(ProceduralKey::parse(pack, "region/a", "person", invalid));
        EXPECT_FALSE(SeedPolicy::derive_v1(42, key(), 1, invalid));
    }
    EXPECT_FALSE(ProceduralKey::parse(pack, "region/a", "person/adult", "npc/1"));
    EXPECT_TRUE(ProceduralKey::parse("test-1.pack", "0.a/1", "3_.-", "4-_."));
    EXPECT_TRUE(CapabilityId::parse(pack + ':' + std::string(191, 'x')));
    EXPECT_TRUE(RecipeId::parse(pack + ':' + std::string(191, 'x')));
    EXPECT_FALSE(CapabilityId::parse(pack + ':' + std::string(192, 'x')));
    EXPECT_FALSE(RecipeId::parse(pack + 'b' + ":a"));
    EXPECT_TRUE(DefinitionId::parse(pack + 'b' + ":a"));
    EXPECT_FALSE(CapabilityId::parse("test.pack:a/../b"));
}

TEST(ProceduralIdentity, OrdersKeysByTheTupleAndKeepsRecipeIdentitySeparate) {
    EXPECT_LT(key("a/z"), key("b"));
    EXPECT_LT(key("a"), key("a/z"));
    EXPECT_LT(key("a", "a.z"), key("a", "a/z"));
    const auto first = ProceduralKey::parse("a.pack", "z", "z", "z").value();
    const auto second = ProceduralKey::parse("z.pack", "a", "a", "a").value();
    EXPECT_LT(first, second);
    EXPECT_LT(ProceduralKey::parse("a.pack", "z", "x", "z").value(), first);

    const auto id = RecipeId::parse("test.pack:person").value();
    const ProceduralFingerprint other{1};
    EXPECT_FALSE(RecipeRef::make(id, 0, {}, {}));
    EXPECT_EQ(RecipeRef::make(id, 1, {}, {})->id(), RecipeRef::make(id, 2, {}, {})->id());
    EXPECT_NE(RecipeRef::make(id, 1, {}, {}), RecipeRef::make(id, 2, {}, {}));
    EXPECT_NE(RecipeRef::make(id, 1, {}, {}), RecipeRef::make(id, 1, other, {}));
    EXPECT_NE(RecipeRef::make(id, 1, {}, {}), RecipeRef::make(id, 1, {}, other));
    EXPECT_EQ(id.definition(), DefinitionId::parse("test.pack:person").value());
}

TEST(ProceduralSeed, Sha256MatchesStandardAndIndependentPaddingVectors) {
    EXPECT_EQ(hex(HistoryPersistence::hash({})),
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    const std::array<std::uint8_t, 3> abc{'a', 'b', 'c'};
    EXPECT_EQ(hex(HistoryPersistence::hash(abc)),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    struct Vector { std::size_t length; const char* sha256; };
    // hashlib.sha256(b"a" * length); the million-'a' case is also a NIST vector.
    constexpr Vector vectors[]{
        {55, "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318"},
        {56, "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a"},
        {63, "7d3e74a05d7db15bce4ad9ec0658ea98e3f06eeecf16b4c6fff2da457ddc2f34"},
        {64, "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb"},
        {65, "635361c48bb9eab14198e76ea8ab7f1a41685d6ad62aa9146d301d4f17eb0ae0"},
        {1000000, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"}
    };
    for (const auto& vector : vectors) {
        SCOPED_TRACE(vector.length);
        EXPECT_EQ(hex(HistoryPersistence::hash(std::vector<std::uint8_t>(vector.length, 'a'))),
                  vector.sha256);
    }
}

TEST(ProceduralSeed, MatchesApprovedBytesDigestsSeedsAndSplitMix64) {
    const auto first = SeedPolicy::derive_v1(42, key(), 1, "origin/profile");
    const auto version = SeedPolicy::derive_v1(42, key(), 2, "origin/profile");
    const auto purpose = SeedPolicy::derive_v1(42, key(), 1, "origin/skills");
    ASSERT_TRUE(first && version && purpose);
    EXPECT_EQ(first->encoding().size(), 95U);
    EXPECT_EQ(hex(first->encoding()),
        "435250472d50524f432d534545442d5631002a0000000000000009000000746573742e7061636b080000007265"
        "67696f6e2f6106000000706572736f6e080000006e70632f30303031010000000e0000006f726967696e2f7072"
        "6f66696c65");
    EXPECT_EQ(hex(first->digest()), "f6a978d0f4cf685abee28bff5f09a8ab6de1250064b2ee62282fd2e706c2536f");
    EXPECT_EQ(hex(version->digest()), "583591cc6e813ae3322539a4cb7e32ea7b587fa40ad5de696b47da7000b686c2");
    EXPECT_EQ(hex(purpose->digest()), "f7a3dadaccb89a7cca5a1db4f5d65e28911e134f8c4257ca964ba0c6fef81265");
    EXPECT_EQ(first->seed(), 6514685511367961078ULL);
    EXPECT_EQ(version->seed(), 16373541708137313624ULL);
    EXPECT_EQ(purpose->seed(), 8978691997101106167ULL);
    DeterministicRandom random{first->seed()};
    EXPECT_EQ(random.next(), 7010147603977768588ULL);
    EXPECT_EQ(random.next(), 191354784105934036ULL);
    EXPECT_EQ(random.next(), 10109098717709888513ULL);
}

TEST(ProceduralSeed, AcceptsMaximumFieldsAndUnambiguouslyFramesAdjacentFields) {
    const auto largest = ProceduralKey::parse("a." + std::string(62, 'b'), std::string(128, 'r'),
                                              std::string(64, 'c'), std::string(128, 'k')).value();
    const auto boundary = SeedPolicy::derive_v1(std::numeric_limits<std::uint64_t>::max(), largest,
        std::numeric_limits<std::uint32_t>::max(), std::string(128, 'p'));
    ASSERT_TRUE(boundary);
    EXPECT_EQ(boundary->encoding().size(), 562U);
    EXPECT_EQ(hex(boundary->digest()), "b4b4c601364911967084a85f31ea20af50c56d7f5783e2acaf2a6e3ebf6173e9");
    EXPECT_EQ(boundary->seed(), 10813504676600132788ULL);
    EXPECT_FALSE(SeedPolicy::derive_v1(42, largest, 1, std::string(129, 'p')));
    EXPECT_FALSE(SeedPolicy::derive_v1(42, largest, 0, "p"));
    const auto first = SeedPolicy::derive_v1(0,
        ProceduralKey::parse("test.pack", "a", "bc", "d").value(), 1, "p");
    const auto second = SeedPolicy::derive_v1(0,
        ProceduralKey::parse("test.pack", "ab", "c", "d").value(), 1, "p");
    ASSERT_TRUE(first && second);
    EXPECT_FALSE(std::ranges::equal(first->encoding(), second->encoding()));
}

TEST(ProceduralCapabilities, MatchesExternalGoldenAndRetainsDisabledPolicy) {
    auto base = capability("test.pack:base");
    for (std::size_t i = 0; i < base.policy_fingerprint.size(); ++i) {
        base.policy_fingerprint[i] = static_cast<std::uint8_t>(i);
    }
    auto trade = capability("test.pack:trade", 2);
    trade.mode = CapabilityMode::disabled;
    trade.depth.clear();
    trade.policy_fingerprint.fill(0x55);
    trade.dependencies.push_back({base.id, 1});

    for (const auto& input : {std::array{base, trade}, std::array{trade, base}}) {
        const auto report = CapabilityManifest::build(1, input);
        ASSERT_EQ(report.status, ProceduralStatus::success);
        const auto& manifest = *report.manifest;
        EXPECT_EQ(manifest.encoding().size(), 182U);
        EXPECT_EQ(hex(manifest.encoding()),
            "435250472d50524f432d4341502d56310001000000020000000e000000746573742e7061636b3a626173650100"
            "000001080000007374616e64617264000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c"
            "1d1e1f000000000f000000746573742e7061636b3a747261646502000000000000000055555555555555555555"
            "55555555555555555555555555555555555555555555010000000e000000746573742e7061636b3a6261736501000000");
        EXPECT_EQ(hex(manifest.fingerprint()), "86386d6fcb2a35b83e7ce1493b4939f0765237cedc91c8ed4e202ffb3dcc41c8");
        EXPECT_TRUE(std::ranges::equal(manifest.descriptors(), std::array{base, trade}));
        EXPECT_TRUE(std::ranges::equal(manifest.topological_order(), std::array<std::size_t, 2>{0, 1}));
    }
}

TEST(ProceduralCapabilities, SeparatesCanonicalAndTopologicalOrderAcrossThreePacks) {
    auto a = capability("a.pack:combined");
    auto b = capability("b.pack:optional");
    auto c = capability("c.pack:base");
    a.dependencies = {{c.id, 1}, {b.id, 1}};
    const auto canonical = CapabilityManifest::build(1, std::array{a, b, c});
    ASSERT_TRUE(canonical.manifest);
    const auto& manifest = *canonical.manifest;
    EXPECT_TRUE(std::ranges::equal(manifest.topological_order(), std::array<std::size_t, 3>{1, 2, 0}));
    std::ranges::reverse(a.dependencies);
    std::array input{a, b, c};
    do {
        const auto result = CapabilityManifest::build(1, input);
        ASSERT_TRUE(result.manifest);
        EXPECT_TRUE(std::ranges::equal(result.manifest->encoding(), manifest.encoding()));
        EXPECT_EQ(result.manifest->fingerprint(), manifest.fingerprint());
        EXPECT_TRUE(std::ranges::equal(result.manifest->topological_order(), manifest.topological_order()));
    } while (std::ranges::next_permutation(input, {}, &CapabilityDescriptor::id).found);

    a.dependencies.pop_back();
    const auto fewer_edges = CapabilityManifest::build(1, std::array{a, b, c});
    ASSERT_TRUE(fewer_edges.manifest);
    EXPECT_FALSE(std::ranges::equal(fewer_edges.manifest->encoding(), manifest.encoding()));
    EXPECT_NE(fewer_edges.manifest->fingerprint(), manifest.fingerprint());

    // Independent depth/policy/version/mode/ID changes affect the encoded profile of each pack.
    const std::array independent{a.id, b.id, c.id};
    for (const auto& id : independent) {
        auto descriptor = capability(id.definition().value());
        const auto original = CapabilityManifest::build(1, std::span{&descriptor, 1});
        ASSERT_TRUE(original.manifest);
        const auto check = [&](const CapabilityDescriptor& altered) {
            const auto update = CapabilityManifest::build(1, std::span{&altered, 1});
            ASSERT_TRUE(update.manifest);
            EXPECT_FALSE(std::ranges::equal(update.manifest->encoding(), original.manifest->encoding()));
            EXPECT_NE(update.manifest->fingerprint(), original.manifest->fingerprint());
        };
        auto altered = descriptor;
        altered.depth = "compact";
        check(altered);
        altered = descriptor;
        altered.policy_fingerprint.front() = 1;
        check(altered);
        altered = descriptor;
        altered.version = 2;
        check(altered);
        altered = descriptor;
        altered.mode = CapabilityMode::disabled;
        altered.depth.clear();
        check(altered);
        altered = descriptor;
        altered.id = CapabilityId::parse("other.pack:capability").value();
        check(altered);
    }
}

TEST(ProceduralCapabilities, RejectsInvalidConfigurationEvenForDisabledDescriptors) {
    auto a = capability("test.pack:a");
    auto b = capability("test.pack:b", 2);
    const auto check = [](const auto& input, ProceduralStatus status) {
        const auto result = CapabilityManifest::build(1, input);
        EXPECT_EQ(result.status, status);
        EXPECT_FALSE(result.manifest);
    };
    EXPECT_EQ(CapabilityManifest::build(2, {}).status, ProceduralStatus::unsupported_version);
    const auto empty = CapabilityManifest::build(1, {});
    ASSERT_TRUE(empty.manifest);
    EXPECT_TRUE(empty.manifest->descriptors().empty());
    EXPECT_TRUE(empty.manifest->topological_order().empty());
    EXPECT_EQ(empty.manifest->encoding().size(), 25U);

    auto invalid = a;
    invalid.version = 0;
    check(std::array{invalid}, ProceduralStatus::invalid_version);
    invalid = a;
    invalid.mode = static_cast<CapabilityMode>(2);
    check(std::array{invalid}, ProceduralStatus::invalid_mode);
    invalid.mode = CapabilityMode::disabled;
    check(std::array{invalid}, ProceduralStatus::invalid_depth);
    for (const auto depth : {"", "a/b", "A", "."}) {
        invalid.mode = CapabilityMode::enabled;
        invalid.depth = depth;
        check(std::array{invalid}, ProceduralStatus::invalid_depth);
    }
    invalid.depth = std::string(64, 'a');
    EXPECT_TRUE(CapabilityManifest::build(1, std::array{invalid}).manifest);
    invalid.depth += 'a';
    check(std::array{invalid}, ProceduralStatus::invalid_depth);
    invalid = a;
    invalid.version = 2;
    check(std::array{a, invalid}, ProceduralStatus::duplicate_id);

    b.mode = CapabilityMode::disabled;
    b.depth.clear();
    a.dependencies = {{b.id, 2}};
    check(std::array{a, b}, ProceduralStatus::disabled_dependency);
    a.mode = CapabilityMode::disabled;
    a.depth.clear();
    check(std::array{a}, ProceduralStatus::missing_dependency);
    a.dependencies = {{b.id, 1}};
    check(std::array{a, b}, ProceduralStatus::incompatible_version);
    a.dependencies = {{b.id, 0}};
    check(std::array{a, b}, ProceduralStatus::invalid_version);
    a.dependencies = {{b.id, 1}, {b.id, 2}};
    check(std::array{a, b}, ProceduralStatus::duplicate_dependency);
    a.dependencies = {{b.id, 2}};
    b.dependencies = {{a.id, 1}};
    check(std::array{a, b}, ProceduralStatus::cycle);
    a.dependencies = {{a.id, 1}};
    check(std::array{a}, ProceduralStatus::cycle);
}

TEST(ProceduralRecipes, TraversesReadyRecipesByIdAndPinsOneCatalogPublication) {
    const ProceduralFingerprint catalog{8};
    auto a = recipe("test.alpha:a", 1, catalog);
    auto b = recipe("test.beta:b", 2, catalog);
    auto c = recipe("test.charlie:c", 3, catalog);
    auto d = recipe("test.delta:d", 4, catalog);
    a.dependencies = {{c.ref.id(), 3}, {b.ref.id(), 2}};
    b.dependencies = {{c.ref.id(), 3}};
    const std::array<std::size_t, 4> expected{2, 1, 0, 3};
    std::array input{a, b, c, d};
    const auto reference = RecipeManifest::build(catalog, input);
    ASSERT_TRUE(reference.manifest);
    std::ranges::reverse(input[0].dependencies);
    do {
        const auto result = RecipeManifest::build(catalog, input);
        ASSERT_EQ(result.status, ProceduralStatus::success);
        ASSERT_TRUE(result.manifest);
        EXPECT_EQ(result.manifest->catalog_fingerprint(), catalog);
        EXPECT_TRUE(std::ranges::equal(result.manifest->topological_order(), expected));
        EXPECT_TRUE(std::ranges::equal(result.manifest->descriptors(), reference.manifest->descriptors()));
    } while (std::ranges::next_permutation(input, {}, [](const auto& r) -> const auto& {
        return r.ref.id();
    }).found);
}

TEST(ProceduralRecipes, RejectsInvalidDependenciesAndMixedPublications) {
    auto a = recipe("test.pack:a");
    auto b = recipe("test.pack:b", 2);
    const auto check = [](const auto& input, ProceduralStatus status) {
        const auto result = RecipeManifest::build({}, input);
        EXPECT_EQ(result.status, status);
        EXPECT_FALSE(result.manifest);
    };
    EXPECT_TRUE(RecipeManifest::build({}, {}).manifest);
    check(std::array{a, recipe("test.pack:c", 1, {1})}, ProceduralStatus::incompatible_catalog);
    check(std::array{a, recipe("test.pack:a", 2)}, ProceduralStatus::duplicate_id);
    a.dependencies = {{b.ref.id(), 2}};
    check(std::array{a}, ProceduralStatus::missing_dependency);
    a.dependencies = {{b.ref.id(), 1}};
    check(std::array{a, b}, ProceduralStatus::incompatible_version);
    a.dependencies = {{b.ref.id(), 0}};
    check(std::array{a, b}, ProceduralStatus::invalid_version);
    a.dependencies = {{b.ref.id(), 1}, {b.ref.id(), 2}};
    check(std::array{a, b}, ProceduralStatus::duplicate_dependency);
    a.dependencies = {{b.ref.id(), 2}};
    b.dependencies = {{a.ref.id(), 1}};
    check(std::array{a, b}, ProceduralStatus::cycle);
    a.dependencies = {{a.ref.id(), 1}};
    check(std::array{a}, ProceduralStatus::cycle);
}

template<class Descriptor, class Make, class IdOf>
std::vector<Descriptor> graph_at_limits(std::size_t nodes, std::size_t degree,
                                      std::size_t edges, Make make, IdOf id_of) {
    std::vector<Descriptor> input;
    input.reserve(nodes);
    for (std::size_t i = 0; i < nodes; ++i) {
        const auto number = std::to_string(i);
        input.push_back(make("test.pack:" + std::string(246 - number.size(), 'a') + number));
    }
    for (std::size_t i = 0; i < edges; ++i) {
        input[degree + i / degree].dependencies.push_back({id_of(input[i % degree]), 1});
    }
    return input;
}

TEST(ProceduralCapabilities, EnforcesAllCardinalityBoundsBeforeCopying) {
    const auto degree = CapabilityManifest::max_dependencies_per_capability;
    auto input = graph_at_limits<CapabilityDescriptor>(CapabilityManifest::max_capabilities,
        degree, CapabilityManifest::max_edges, [](auto id) {
            auto result = capability(id);
            result.depth.assign(64, 's');
            return result;
        },
        [](const auto& d) -> const auto& { return d.id; });
    const auto valid = CapabilityManifest::build(1, input);
    ASSERT_TRUE(valid.manifest);
    EXPECT_EQ(valid.manifest->descriptors().size(), 256U);
    EXPECT_EQ(valid.manifest->encoding().size(), 1175833U);
    EXPECT_LT(valid.manifest->encoding().size(), CapabilityManifest::max_encoded_bytes);

    input.push_back(capability("test.pack:extra"));
    EXPECT_EQ(CapabilityManifest::build(1, input).status, ProceduralStatus::limit_exceeded);
    input.pop_back();
    auto& dependencies = input[degree].dependencies;
    dependencies.push_back({input.front().id, 1});
    EXPECT_EQ(CapabilityManifest::build(1, input).status, ProceduralStatus::limit_exceeded);
    dependencies.pop_back();
    input.back().dependencies.push_back({input.front().id, 1});
    EXPECT_EQ(CapabilityManifest::build(1, input).status, ProceduralStatus::limit_exceeded);
}

TEST(ProceduralRecipes, EnforcesAllCardinalityBoundsBeforeCopying) {
    const auto degree = RecipeManifest::max_dependencies_per_recipe;
    auto input = graph_at_limits<RecipeDescriptor>(RecipeManifest::max_recipes,
        degree, RecipeManifest::max_edges, [](auto id) { return recipe(id); },
        [](const auto& d) -> const auto& { return d.ref.id(); });
    const auto valid = RecipeManifest::build({}, input);
    ASSERT_TRUE(valid.manifest);
    EXPECT_EQ(valid.manifest->descriptors().size(), 4096U);

    input.push_back(recipe("test.pack:extra"));
    EXPECT_EQ(RecipeManifest::build({}, input).status, ProceduralStatus::limit_exceeded);
    input.pop_back();
    auto& dependencies = input[degree].dependencies;
    dependencies.push_back({input.front().ref.id(), 1});
    EXPECT_EQ(RecipeManifest::build({}, input).status, ProceduralStatus::limit_exceeded);
    dependencies.pop_back();
    input.back().dependencies.push_back({input.front().ref.id(), 1});
    EXPECT_EQ(RecipeManifest::build({}, input).status, ProceduralStatus::limit_exceeded);
}

TEST(ProceduralRecipes, HandlesMaximumDependencyChainWithoutRecursion) {
    std::vector<RecipeDescriptor> input;
    input.reserve(RecipeManifest::max_recipes);
    for (std::size_t index = 0; index < RecipeManifest::max_recipes; ++index) {
        auto& current = input.emplace_back(recipe("test.pack:" + std::to_string(index)));
        if (index != 0) {
            current.dependencies.push_back({input[index - 1].ref.id(), 1});
        }
    }
    const auto result = RecipeManifest::build({}, input);
    ASSERT_TRUE(result.manifest);
    const auto& manifest = *result.manifest;
    for (std::size_t index = 0; index < input.size(); ++index) {
        EXPECT_EQ(manifest.descriptors()[manifest.topological_order()[index]], input[index]);
    }
    input.front().dependencies.push_back({input.back().ref.id(), 1});
    EXPECT_EQ(RecipeManifest::build({}, input).status, ProceduralStatus::cycle);
}
} // namespace
