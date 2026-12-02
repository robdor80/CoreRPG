#pragma once

#include <corerpg/campaign_persistence.hpp>
#include <corerpg/content_catalog.hpp>
#include <corerpg/typed_state.hpp>

#include <algorithm>
#include <array>

namespace admission_fixture {

using namespace corerpg;
using namespace corerpg::typed;

inline constexpr EntityId person_id{1};
inline constexpr EntityId site_id{2};
inline constexpr TypeId person_type{"person"};
inline constexpr TypeId site_type{"site"};
inline constexpr PropertyId enabled{"enabled"};
inline constexpr PropertyId home{"home"};
inline constexpr CampaignId campaign{1};

inline ProceduralFingerprint fingerprint(std::uint8_t value) {
    ProceduralFingerprint bytes{};
    bytes.fill(value);
    return bytes;
}

inline bool domain(const CompositeValidation&) { return true; }

inline bool authority(const AdmissionValidation& validation) {
    if (!validation.request) return validation.anchor.is_valid() && validation.after.contains(validation.anchor);
    const auto& request = *validation.request;
    if (request.authority == 98) throw 98;
    if (request.authority == 99) throw std::bad_alloc{};
    if (request.authority != 7 || validation.after.origin(EntityId{999}) || validation.after.definition(EntityId{999}))
        return false;
    if (validation.phase == AdmissionPhase::bootstrap) return !request.actor.is_valid();
    return validation.before.contains(request.actor);
}

inline SchemaRegistry schema() {
    const std::array properties{
        PropertySpec{enabled, ScalarSpec{BooleanSpec{}}, Presence::required},
        PropertySpec{home, ScalarSpec{ReferenceSpec{site_type}}, Presence::required},
    };
    const std::array types{TypeSpec{person_type, properties}, TypeSpec{site_type, {}}};
    return *SchemaRegistry::build({NamespaceId{"test.pack"}, 1, types, {}}).registry;
}

inline CatalogBuildResult make_catalog() {
    const auto version = *SemanticVersion::parse("1.0.0");
    const auto contract = *SemanticVersion::parse("0.1.0");
    const auto kind = *ResourceKind::parse("entity");
    return ContentCatalog::create({ContentPackInput{
        ContentManifest{*PackId::parse("test.pack"), version, contract, contract, {}},
        {ContentDefinitionInput{ResourceDefinition{*DefinitionId::parse("test.pack:resident"), kind}},
         ContentDefinitionInput{ResourceDefinition{*DefinitionId::parse("test.pack:outpost"), kind}}}}});
}

struct Fixture {
    ProceduralKey person = *ProceduralKey::parse("test.pack", "region/a", "person", "npc/0001");
    ProceduralKey site = *ProceduralKey::parse("test.pack", "region/a", "site", "site/1");
    DefinitionId resident = *DefinitionId::parse("test.pack:resident");
    DefinitionId outpost = *DefinitionId::parse("test.pack:outpost");
    ProceduralFingerprint publication = fingerprint(0x33);
    RecipeRef person_recipe = *RecipeRef::make(*RecipeId::parse("test.pack:person"), 1, fingerprint(0x11), publication);
    RecipeRef site_recipe = *RecipeRef::make(*RecipeId::parse("test.pack:site"), 1, fingerprint(0x22), publication);
    CatalogBuildResult catalog = make_catalog();
    Profile profile = make_profile();
    std::array<AdmissionProperty, 2> properties{
        AdmissionProperty{enabled, AdmissionScalar{ScalarValue{BooleanValue{true}}}},
        AdmissionProperty{home, AdmissionScalar{AdmissionReference{&site, site_type}}},
    };
    std::array<AdmissionCandidate, 2> batch{
        AdmissionCandidate{person, person_recipe, OriginKind::procedural, resident,
                           person_type, Lifecycle::active, properties, AdmissionTarget{&site}, {}},
        AdmissionCandidate{site, site_recipe, OriginKind::authored, outpost,
                           site_type, Lifecycle::active, {}, {}, {}},
    };
    WorldState world;
    RandomStreams rng{42};
    Timeline timeline;

    AdmissionCatalog trusted() const { return {*catalog.catalog(), publication}; }

    AdmissionRequest request(std::span<const AdmissionCandidate> candidates, EntityId actor = {},
                             std::span<const EntityId> participants = {},
                             std::span<const EntityId> dependencies = {}) const {
        return {1, campaign, 17, 15, actor, 7, 9, world.revision(), 12, participants, dependencies, candidates};
    }

    AdmissionResult bootstrap() {
        return TypedState::activate_and_admit(world, timeline, profile, request(batch), trusted());
    }

    CampaignArchiveBytes save(PersistenceLimits limits = {}) const {
        return CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, timeline), limits);
    }

private:
    Profile make_profile() const {
        const std::array recipes{
            RecipeDescriptor{site_recipe, {}},
            RecipeDescriptor{person_recipe, {{site_recipe.id(), 1}}},
        };
        return {campaign, schema(), 8, 1, nullptr, domain, nullptr, {},
            AdmissionProfile{CapabilityManifest::build(1, {}).manifest,
                RecipeManifest::build(publication, recipes).manifest, 7, 1, authority}};
    }
};

} // namespace admission_fixture
