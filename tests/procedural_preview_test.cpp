#include <corerpg/campaign_persistence.hpp>
#include <corerpg/procedural.hpp>
#include <corerpg/random.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <map>
#include <stdexcept>

namespace {
using namespace corerpg;

struct DefinitionInput {
    RecipeId recipe;
    DefinitionId definition;
    std::string_view entity_class;
    std::string_view local_key;
};

struct Candidate {
    DefinitionId definition;
    std::optional<ProceduralKey> prerequisite;
    std::uint64_t profile;
    std::uint64_t skills;
    std::optional<std::uint64_t> prerequisite_profile;

    bool operator==(const Candidate&) const = default;
};

// Consumer-side fixture. Its only inputs are explicit immutable configuration.
std::map<ProceduralKey, Candidate> preview(std::uint64_t master, const CapabilityManifest& capabilities,
    const RecipeManifest& recipes, std::span<const DefinitionInput> definitions,
    std::span<const std::string_view> regions) {
    std::map<ProceduralKey, Candidate> candidates;
    const auto enabled = std::ranges::find_if(capabilities.descriptors(), [](const auto& capability) {
        return capability.id.definition().value() == "test.fixture:preview" &&
               capability.mode == CapabilityMode::enabled;
    });
    if (enabled == capabilities.descriptors().end()) {
        return candidates;
    }

    for (const auto region : regions) {
        std::map<RecipeId, ProceduralKey> generated;
        for (const auto index : recipes.topological_order()) {
            const auto& recipe = recipes.descriptors()[index];
            const auto input = std::ranges::find(definitions, recipe.ref.id(), &DefinitionInput::recipe);
            if (input == definitions.end()) {
                throw std::logic_error("fixture requires one definition per recipe");
            }
            const auto key = ProceduralKey::parse(recipe.ref.id().definition().pack_id().value(),
                region, input->entity_class, input->local_key).value();
            const auto sample = [&](std::string_view purpose) {
                const auto derived = SeedPolicy::derive_v1(master, key, recipe.ref.version(), purpose);
                DeterministicRandom random{derived.value().seed()};
                return random.next() >> 56;
            };
            Candidate candidate{input->definition, {}, sample("origin/profile"), sample("origin/skills"), {}};
            if (!recipe.dependencies.empty()) {
                candidate.prerequisite = generated.at(recipe.dependencies.front().id);
                candidate.prerequisite_profile = candidates.at(*candidate.prerequisite).profile;
            }
            generated.emplace(recipe.ref.id(), key);
            candidates.emplace(key, std::move(candidate));
        }
    }
    return candidates;
}

TEST(ProceduralPreview, InvertedVisitsPreserveEachCandidateAndNeverTouchTheLiveCampaign) {
    WorldState world;
    RandomStreams live_rng{7};
    Timeline timeline;
    ASSERT_TRUE(world.create_entity().is_valid());
    ASSERT_TRUE(world.create_entity().is_valid());
    ASSERT_EQ(timeline.advance(world, live_rng, 17).status, TimelineStatus::completed);
    static_cast<void>(live_rng.stream(9).next());
    const auto before = CampaignPersistence::capture(world, live_rng, timeline);
    const auto bytes_before = CampaignPersistence::serialize(before);
    ASSERT_EQ(bytes_before.status, CampaignArchiveStatus::success);

    const ProceduralFingerprint catalog{8};
    const auto site = RecipeId::parse("test.plan:site").value();
    const auto person = RecipeId::parse("test.people:person").value();
    const auto outpost = DefinitionId::parse("test.catalog:outpost").value();
    const auto resident = DefinitionId::parse("test.catalog:resident").value();

    std::array recipe_input{
        RecipeDescriptor{RecipeRef::make(site, 1, {1}, catalog).value(), {}},
        RecipeDescriptor{RecipeRef::make(person, 2, {2}, catalog).value(), {{site, 1}}},
    };
    const auto terrain = CapabilityId::parse("test.fixture:terrain").value();
    std::array capability_input{
        CapabilityDescriptor{terrain, 1, CapabilityMode::enabled, "simple", {3}, {}},
        CapabilityDescriptor{CapabilityId::parse("test.fixture:preview").value(), 1,
                             CapabilityMode::enabled, "simple", {4}, {{terrain, 1}}},
    };
    std::array definition_input{
        DefinitionInput{site, outpost, "site", "site/1"},
        DefinitionInput{person, resident, "person", "npc/1"},
    };
    std::array<std::string_view, 2> regions{"region/a", "region/b"};
    const auto recipes = RecipeManifest::build(catalog, recipe_input);
    const auto capabilities = CapabilityManifest::build(1, capability_input);
    ASSERT_TRUE(recipes.manifest && capabilities.manifest);
    const auto first = preview(42, *capabilities.manifest, *recipes.manifest, definition_input, regions);
    EXPECT_EQ(preview(42, *capabilities.manifest, *recipes.manifest, definition_input, regions), first);

    std::ranges::reverse(regions);
    std::ranges::reverse(definition_input);
    std::ranges::reverse(recipe_input);
    std::ranges::reverse(capability_input);
    const auto reversed_recipes = RecipeManifest::build(catalog, recipe_input);
    const auto reversed_capabilities = CapabilityManifest::build(1, capability_input);
    ASSERT_TRUE(reversed_recipes.manifest && reversed_capabilities.manifest);
    const auto reversed = preview(42, *reversed_capabilities.manifest, *reversed_recipes.manifest,
                                  definition_input, regions);

    const auto site_a = ProceduralKey::parse("test.plan", "region/a", "site", "site/1").value();
    const auto site_b = ProceduralKey::parse("test.plan", "region/b", "site", "site/1").value();
    const auto person_a = ProceduralKey::parse("test.people", "region/a", "person", "npc/1").value();
    const auto person_b = ProceduralKey::parse("test.people", "region/b", "person", "npc/1").value();
    // Independent Python SHA-256 + SplitMix64. The parent is scoped to the same region.
    const std::map<ProceduralKey, Candidate> expected{
        {site_a, {outpost, {}, 185, 228, {}}},
        {site_b, {outpost, {}, 33, 17, {}}},
        {person_a, {resident, site_a, 148, 160, 185}},
        {person_b, {resident, site_b, 150, 88, 33}},
    };
    EXPECT_EQ(first, expected);
    EXPECT_EQ(reversed, expected);

    const auto after = CampaignPersistence::capture(world, live_rng, timeline);
    EXPECT_EQ(after.campaign, before.campaign);
    EXPECT_EQ(after.timeline.now, before.timeline.now);
    EXPECT_EQ(world.revision(), before.campaign.revision);
    EXPECT_EQ(world.entity_count(), before.campaign.last_entity_id);
    const auto bytes_after = CampaignPersistence::serialize(after);
    ASSERT_EQ(bytes_after.status, CampaignArchiveStatus::success);
    EXPECT_EQ(bytes_after.bytes, bytes_before.bytes);
}
} // namespace
