#pragma once

#include "procedural_composition_fixture.hpp"

namespace universes_fixture {

using namespace admission_fixture;
using composition_fixture::Vacancy;
using composition_fixture::missing;

inline constexpr PropertyId capacity{"capacity"};
inline constexpr PropertyId stock{"stock"};
inline constexpr PropertyId aptitude{"aptitude"};
inline constexpr PropertyId training{"training"};
inline constexpr PropertyId profession{"profession"};
inline constexpr PropertyId position{"position"};
inline constexpr PropertyId membership{"membership"};
inline constexpr PropertyId regional_authority{"regional_authority"};

struct Pack {
    std::string_view name;
    std::uint32_t version;
    std::array<std::string_view, 2> regions;
    TypeId root, housing, workplace, organization, person;
    std::size_t population;
    std::array<Vacancy, 2> housing_capacity, jobs;
    unsigned initial_stock;
    bool use_reserve;
    std::string_view category_purpose, training_purpose;
};

inline constexpr std::array packs{
    Pack{"fixture.station", 2, {"sector/orbit", "sector/surface"},
         TypeId{"installation"}, TypeId{"quarters"}, TypeId{"shift"}, TypeId{"fleet"}, TypeId{"crew"},
         18, {{{3, 0}, {8, 1}}}, {{{6, 0}, {4, 1}}}, 60, false, "origin/systems", "origin/safety"},
    Pack{"fixture.village", 3, {"vale/market", "vale/upland"},
         TypeId{"common"}, TypeId{"household"}, TypeId{"workshop"}, TypeId{"guild"}, TypeId{"villager"},
         14, {{{5, 1}, {2, 0}}}, {{{3, 1}, {4, 0}}}, 0, true, "origin/craft", "origin/apprenticeship"},
    Pack{"fixture.industry", 4, {"ward/foundry", "ward/rail"},
         TypeId{"depot"}, TypeId{"apartment"}, TypeId{"plant"}, TypeId{"cooperative"}, TypeId{"worker"},
         21, {{{6, 0}, {7, 1}}}, {{{2, 0}, {9, 1}}}, 144, false, "origin/trade", "origin/machinery"},
};

inline void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string{message});
}

inline std::string qualified(const Pack& pack, std::string_view name) {
    return std::string{pack.name} + ':' + std::string{name};
}

inline ProceduralKey key(const Pack& pack, std::string_view region, TypeId type, std::string_view ordinal) {
    return ProceduralKey::parse(pack.name, region, type.value(), ordinal).value();
}

inline unsigned category(const Pack& pack, const ProceduralKey& identity, std::string_view purpose) {
    const auto seed = SeedPolicy::derive_v1(42, identity, pack.version, purpose).value();
    return static_cast<unsigned>(DeterministicRandom{seed.seed()}.next() >> 62);
}

inline unsigned eligibility(const Pack& pack, unsigned origin, unsigned independent) {
    if (pack.use_reserve) return independent == 3 ? 0U : 1 + (origin >= 2);
    if (pack.initial_stock > 100) return origin == 0 ? 0U : 1 + (independent % 2);
    return origin < 2 ? 0U : origin - 1;
}

inline ScalarValue number(unsigned value) {
    return UnsignedValue{UnsignedInteger{value}, {}};
}

inline SchemaRegistry make_schema(const Pack& pack) {
    const auto bound = [](unsigned max) -> ScalarSpec {
        return UnsignedSpec{UnsignedInteger{0U}, UnsignedInteger{max}, {}};
    };
    const auto reference = [](TypeId target) -> ScalarSpec { return ReferenceSpec{target}; };
    const PropertySpec room{capacity, bound(64), Presence::required};
    const PropertySpec goods{stock, bound(pack.initial_stock), Presence::required, Mutability::effect_mutable};
    const std::array inventory{goods};
    const std::array housing{room};
    std::vector workplace{room, PropertySpec{membership, reference(pack.organization), Presence::required}};
    if (pack.initial_stock) workplace.push_back(goods);
    const std::array organization{
        PropertySpec{regional_authority, reference(pack.root), Presence::required},
    };
    const std::array person{
        PropertySpec{aptitude, bound(3), Presence::required},
        PropertySpec{training, bound(4), Presence::required, Mutability::effect_mutable},
        PropertySpec{profession, bound(2), Presence::required},
        PropertySpec{home, reference(pack.housing)},
        PropertySpec{position, reference(pack.workplace)},
        PropertySpec{membership, reference(pack.organization)},
    };
    const std::array types{
        TypeSpec{pack.root, pack.initial_stock ? std::span<const PropertySpec>{inventory} : std::span<const PropertySpec>{}},
        TypeSpec{pack.housing, housing}, TypeSpec{pack.workplace, workplace},
        TypeSpec{pack.organization, organization}, TypeSpec{pack.person, person},
    };
    const std::array conserved{PropertyKey{pack.root, stock}, PropertyKey{pack.workplace, stock}};
    const std::array rules{ConservationSpec{ConservationId{"initial_stock"}, conserved}};
    return SchemaRegistry::build({NamespaceId{pack.name}, pack.version, types,
        pack.initial_stock ? std::span<const ConservationSpec>{rules} : std::span<const ConservationSpec>{}}).registry.value();
}

inline bool validate_admission(const AdmissionValidation& validation) {
    if (!validation.request) return validation.anchor.is_valid() && validation.after.contains(validation.anchor);
    const auto& request = *validation.request;
    if (request.authority != 7) return false;
    return validation.phase == AdmissionPhase::bootstrap ? !request.actor.is_valid()
                                                        : validation.before.contains(request.actor);
}

inline bool validate_effect(const CompositeValidation& validation) {
    return !validation.transaction || validation.transaction->authority == 7;
}

inline CatalogBuildResult make_catalog(const Pack& pack) {
    const auto declared = SemanticVersion::parse(std::to_string(pack.version) + ".0.0").value();
    const auto contract = SemanticVersion::parse("0.1.0").value();
    const auto kind = ResourceKind::parse("entity").value();
    std::vector<ContentDefinitionInput> definitions;
    for (const auto type : {pack.root, pack.housing, pack.workplace, pack.organization, pack.person}) {
        definitions.emplace_back(ResourceDefinition{DefinitionId::parse(qualified(pack, type.value())).value(), kind});
    }
    return ContentCatalog::create({ContentPackInput{
        ContentManifest{PackId::parse(pack.name).value(), declared, contract, contract, {}}, std::move(definitions)}});
}

struct Node {
    ProceduralKey identity;
    TypeId type;
    DefinitionId definition;
    std::vector<AdmissionProperty> properties;
    std::optional<std::size_t> residence;
};

struct Universe {
    const Pack& pack;
    const std::uint64_t reserve_total;
    ProceduralFingerprint publication;
    CatalogBuildResult catalog;
    std::array<RecipeDescriptor, 3> recipes;
    std::array<CapabilityDescriptor, 3> capabilities;
    Profile profile;
    WorldState world;
    RandomStreams rng{42};
    Timeline timeline;
    std::vector<Node> nodes;
    std::array<std::vector<std::size_t>, 2> infrastructure, residents;

    explicit Universe(const Pack& config, std::size_t extra_nodes = 0)
        : pack{config}, reserve_total{4 * pack.population + extra_nodes}, publication{fingerprint(static_cast<std::uint8_t>(pack.version))},
          catalog{make_catalog(pack)}, recipes{make_recipes()}, capabilities{make_capabilities()},
          profile{make_profile()} {
        nodes.reserve(1 + 10 + 2 * pack.population + extra_nodes);
        build_plan();
    }

    std::array<RecipeDescriptor, 3> make_recipes() const {
        const auto make = [&](std::string_view name, std::uint8_t salt) {
            return RecipeRef::make(RecipeId::parse(qualified(pack, name)).value(), pack.version,
                                   fingerprint(salt), publication).value();
        };
        const auto hub = make("hub", 17);
        const auto region = make("region", 18);
        return {RecipeDescriptor{hub, {}}, RecipeDescriptor{region, {{hub.id(), hub.version()}}},
                RecipeDescriptor{make("resident", 19), {{region.id(), region.version()}}}};
    }

    std::array<CapabilityDescriptor, 3> make_capabilities() const {
        const auto id = [&](std::string_view name) { return CapabilityId::parse(qualified(pack, name)).value(); };
        return {CapabilityDescriptor{id("settlement"), pack.version, CapabilityMode::enabled, "regional", publication, {}},
                CapabilityDescriptor{id("population"), pack.version, CapabilityMode::enabled, "regional", publication,
                                     {{id("settlement"), pack.version}}},
                CapabilityDescriptor{id("stock"), pack.version,
                                     pack.initial_stock ? CapabilityMode::enabled : CapabilityMode::disabled,
                                     pack.initial_stock ? "conserved" : "", publication, {}}};
    }

    Profile make_profile() const {
        return {campaign, make_schema(pack), pack.version, 1, nullptr, validate_effect, nullptr, {},
            AdmissionProfile{CapabilityManifest::build(1, capabilities).manifest,
                RecipeManifest::build(publication, recipes).manifest, pack.version, 1, validate_admission}};
    }

    std::size_t add(std::string_view region, TypeId type, std::string_view ordinal) {
        nodes.push_back({key(pack, region, type, ordinal), type,
                        DefinitionId::parse(qualified(pack, type.value())).value(), {}, {}});
        return nodes.size() - 1;
    }

    void scalar(std::size_t index, PropertyId property, unsigned value) {
        nodes[index].properties.push_back({property, AdmissionScalar{number(value)}});
    }

    void refer(std::size_t index, PropertyId property, std::size_t target) {
        nodes[index].properties.push_back({property, AdmissionScalar{
            AdmissionReference{&nodes[target].identity, nodes[target].type}}});
    }

    void build_plan() {
        // A single reserve/authority precedes two independently visitable regions.
        // Reserve capacity remains a count. Only the residents explicitly admitted get an ID.
        const auto root = add("common", pack.root, "hub");
        const auto regional_stock = pack.initial_stock / 6;
        if (pack.initial_stock) scalar(root, stock, pack.initial_stock - 4 * regional_stock);

        for (std::size_t r = 0; r < pack.regions.size(); ++r) {
            const auto region = pack.regions[r];
            const auto org = add(region, pack.organization, "council");
            refer(org, regional_authority, root);
            infrastructure[r].push_back(org);
            auto houses = pack.housing_capacity;
            auto jobs = pack.jobs;
            if (r == 1) {
                ++houses[0].places;
                ++jobs[1].places;
            }
            std::array<std::size_t, 2> house_ids{}, job_ids{};
            for (std::size_t slot = 0; slot < houses.size(); ++slot) {
                const auto ordinal = std::to_string(slot);
                house_ids[slot] = add(region, pack.housing, ordinal);
                scalar(house_ids[slot], capacity, houses[slot].places);
                job_ids[slot] = add(region, pack.workplace, ordinal);
                scalar(job_ids[slot], capacity, jobs[slot].places);
                refer(job_ids[slot], membership, org);
                if (pack.initial_stock) scalar(job_ids[slot], stock, regional_stock);
                infrastructure[r].push_back(house_ids[slot]);
                infrastructure[r].push_back(job_ids[slot]);
            }
            std::vector<unsigned> grades;
            for (std::size_t p = 0; p < pack.population; ++p) {
                const auto person = add(region, pack.person, std::to_string(1000 + p));
                const auto origin = category(pack, nodes[person].identity, pack.category_purpose);
                const auto independent = category(pack, nodes[person].identity, pack.training_purpose);
                grades.push_back(eligibility(pack, origin, independent));
                scalar(person, aptitude, origin);
                scalar(person, training, independent);
                scalar(person, profession, grades.back());
                residents[r].push_back(person);
            }
            const auto housed = composition_fixture::assign(grades, houses);
            const auto employed = composition_fixture::assign(grades, jobs);
            const auto assigned = [](const auto& allocation) {
                return std::ranges::count_if(allocation.site, [](auto index) { return index != missing; });
            };
            require(assigned(housed) == composition_fixture::flow_oracle(grades, houses), "housing oracle");
            require(assigned(employed) == composition_fixture::flow_oracle(grades, jobs), "employment oracle");
            require(assigned(housed) < static_cast<std::ptrdiff_t>(pack.population) &&
                    assigned(employed) < static_cast<std::ptrdiff_t>(pack.population), "expected regional deficits");
            for (std::size_t p = 0; p < residents[r].size(); ++p) {
                const auto person = residents[r][p];
                if (housed.site[p] != missing) {
                    nodes[person].residence = house_ids[housed.site[p]];
                    refer(person, home, *nodes[person].residence);
                }
                if (employed.site[p] != missing) refer(person, position, job_ids[employed.site[p]]);
                // Association is independent of holding a paid position; the hub still owns authority.
                if (p % 2 == r) refer(person, membership, org);
            }
        }
    }

    AdmissionCatalog trusted() const { return {*catalog.catalog(), publication}; }

    EntityId id(const ProceduralKey& identity) const {
        const auto origin = TypedState::origin(world, identity);
        return origin ? origin->identity.entity : EntityId{};
    }

    EntityId id(std::size_t index) const { return id(nodes[index].identity); }

    AdmissionResult admit(std::span<const std::size_t> members, std::uint64_t token = 7) {
        std::vector<AdmissionCandidate> batch;
        const auto actor = id(0);
        std::vector<EntityId> scope;
        if (actor.is_valid()) scope.push_back(actor);
        for (const auto i : members) {
            const auto& node = nodes[i];
            const auto person = node.type == pack.person;
            batch.push_back({node.identity, recipes[person ? 2 : i == 0 ? 0 : 1].ref,
                i == 0 ? OriginKind::authored : OriginKind::procedural, node.definition, node.type,
                Lifecycle::active, node.properties,
                node.residence ? std::optional<AdmissionTarget>{&nodes[*node.residence].identity} : std::nullopt, {},
                i == 0 && pack.use_reserve ? std::optional<std::uint64_t>{reserve_total} : std::nullopt,
                person && pack.use_reserve ? std::optional<AdmissionTarget>{&nodes[0].identity} : std::nullopt});
            for (const auto& property : node.properties) {
                const auto* ref = std::get_if<AdmissionReference>(&std::get<AdmissionScalar>(property.value));
                if (!ref) continue;
                const auto existing = id(*std::get<const ProceduralKey*>(ref->target));
                if (existing.is_valid()) scope.push_back(existing);
            }
        }
        std::ranges::sort(scope);
        scope.erase(std::ranges::unique(scope).begin(), scope.end());
        const AdmissionRequest request{1, campaign, 17, 15, actor, token, 9, world.revision(), 12, scope, {}, batch};
        return actor.is_valid() ? TypedState::admit(world, request, trusted())
                                : TypedState::activate_and_admit(world, timeline, profile, request, trusted());
    }

    void publish_region(std::size_t index) {
        require(admit(infrastructure[index]).status == StateStatus::ok, "regional infrastructure");
        require(admit(residents[index]).status == StateStatus::ok, "regional population");
    }

    void bootstrap() {
        constexpr std::array root{std::size_t{0}};
        require(admit(root).status == StateStatus::ok, "bootstrap hub");
        require(world.entity_count() == 1, "no precreated residents");
        if (pack.use_reserve)
            require(world.population_of(id(0)) == PopulationRecord{id(0), reserve_total, reserve_total},
                    "initial reserve");
    }

    std::vector<std::uint8_t> save() const {
        auto result = CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, timeline));
        require(result.status == CampaignArchiveStatus::success, "save");
        return std::move(result.bytes);
    }

    CampaignArchiveStatus restore(std::span<const std::uint8_t> bytes) {
        return CampaignPersistence::load_typed(bytes, world, rng, timeline, profile, trusted());
    }
};

} // namespace universes_fixture
