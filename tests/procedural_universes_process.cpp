#include "fixtures/procedural_universes_fixture.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>

namespace {
using namespace universes_fixture;

void check_manifests(const Universe& run) {
    const auto& admission = *run.profile.admission;
    require(admission.capabilities && admission.recipes, "valid manifests");
    auto capabilities = run.capabilities;
    auto recipes = run.recipes;
    std::ranges::reverse(capabilities);
    std::ranges::reverse(recipes);
    const auto reordered = CapabilityManifest::build(1, capabilities);
    require(reordered.manifest && reordered.manifest->fingerprint() == admission.capabilities->fingerprint(),
            "canonical capabilities");
    const auto recipe_manifest = RecipeManifest::build(run.publication, recipes);
    require(recipe_manifest.manifest && std::ranges::equal(recipe_manifest.manifest->descriptors(),
            admission.recipes->descriptors(), [](const auto& a, const auto& b) {
                return a.ref == b.ref && a.dependencies == b.dependencies;
            }), "canonical recipes");
    auto bad_capabilities = run.capabilities;
    ++bad_capabilities[1].dependencies.front().version;
    require(CapabilityManifest::build(1, bad_capabilities).status == ProceduralStatus::incompatible_version,
            "capability version mismatch");
    bad_capabilities[1].dependencies.front().version = run.pack.version;
    bad_capabilities[0].dependencies = {{bad_capabilities[1].id, run.pack.version}};
    require(CapabilityManifest::build(1, bad_capabilities).status == ProceduralStatus::cycle, "capability cycle");
    auto bad_recipes = run.recipes;
    ++bad_recipes[1].dependencies.front().version;
    require(RecipeManifest::build(run.publication, bad_recipes).status == ProceduralStatus::incompatible_version,
            "regional recipe version mismatch");
}

void check_diversity(const Universe& run) {
    constexpr std::size_t sample_count = 4096;
    std::array<unsigned, 4> origin{}, training_counts{};
    std::array<std::pair<unsigned, unsigned>, sample_count> samples;
    const auto categories = [&](std::size_t i) {
        const auto identity = key(run.pack, run.pack.regions[i % 2], run.pack.person, std::to_string(10'000 + i));
        return std::pair{category(run.pack, identity, run.pack.category_purpose),
                         category(run.pack, identity, run.pack.training_purpose)};
    };
    const auto before = run.save();
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const auto [a, b] = samples[i] = categories(i);
        ++origin[a];
        ++training_counts[b];
    }
    for (std::size_t i = samples.size(); i-- > 0;) require(samples[i] == categories(i), "preview order");
    for (const auto& marginal : {origin, training_counts}) {
        for (const auto count : marginal)
            require(count * 100 >= 19 * sample_count && count * 100 <= 31 * sample_count, "category tolerance");
    }
    // The shared aptitude is the high bit of the origin category. Compare
    // both aptitudes conditioned on that same origin bit.
    const auto origin_high = origin[2] + origin[3];
    unsigned independent_high = 0;
    for (const auto& [a, b] : samples) if (a >= 2 && b >= 2) ++independent_high;
    require(independent_high * 100 >= 40 * origin_high && independent_high * 100 <= 60 * origin_high,
            "conditional independent aptitude");
    require(run.save() == before, "preview mutated campaign");
    std::cout << run.pack.name << " origin";
    for (const auto count : origin) std::cout << ' ' << count;
    std::cout << " independent";
    for (const auto count : training_counts) std::cout << ' ' << count;
    std::cout << " P(shared|origin-high)=" << origin_high << '/' << origin_high
              << " P(independent|origin-high)=" << independent_high << '/' << origin_high << '\n';
}

struct Counts { unsigned people{}, housed{}, employed{}, stock_total{}; };

Counts check_world(const Universe& run, std::optional<std::size_t> only_region = {},
                   std::optional<std::size_t> edited = {}) {
    Counts counts;
    std::map<EntityId, unsigned> occupations;
    std::size_t present = 0;
    for (std::size_t i = 0; i < run.nodes.size(); ++i) {
        const auto& node = run.nodes[i];
        const auto origin = TypedState::origin(run.world, node.identity);
        const auto expected = i == 0 || !only_region || node.identity.region() == run.pack.regions[*only_region];
        require(origin.has_value() == expected, "regional origin presence");
        if (!expected) continue;
        ++present;
        const auto id = origin->identity.entity;
        const auto reverse = TypedState::origin(run.world, id);
        require(reverse && reverse->identity.key == node.identity && !origin->payload.empty(), "origin index");
        const auto entity = TypedState::entity(run.world, id);
        require(entity && entity->type == node.type, "typed entity");
        require(run.world.container_of(id).container == (node.residence ? run.id(*node.residence) : EntityId{}),
                "typed housing matches containment");
        if (node.type == run.pack.person) {
            ++counts.people;
            if (node.residence) ++counts.housed;
            require(run.world.population_origin(id) == (run.pack.use_reserve ? std::optional{run.id(0)} : std::nullopt),
                    "population provenance");
        }
        for (const auto& property : node.properties) {
            const auto value = TypedState::property(run.world, id, property.id).value;
            require(value && std::holds_alternative<ScalarValue>(*value), "admitted scalar");
            const auto& scalar = std::get<ScalarValue>(*value);
            const auto& input = std::get<AdmissionScalar>(property.value);
            if (const auto* ref = std::get_if<AdmissionReference>(&input)) {
                const auto target = run.id(*std::get<const ProceduralKey*>(ref->target));
                require(target.is_valid() && scalar == ScalarValue{ReferenceValue{target, ref->type}}, "reference by key");
                if (property.id == home || property.id == position) {
                    const auto cap = TypedState::property(run.world, target, capacity).value;
                    require(cap && ++occupations[target] <=
                        std::get<UnsignedValue>(std::get<ScalarValue>(*cap)).amount.value(), "physical capacity");
                }
                if (property.id == position) ++counts.employed;
            } else {
                const auto desired = edited == i && property.id == training ? number(4) : std::get<ScalarValue>(input);
                require(scalar == desired, "origin or acquired value");
                if (property.id == stock)
                    counts.stock_total += static_cast<unsigned>(std::get<UnsignedValue>(scalar).amount.value());
            }
        }
        if (!run.pack.initial_stock)
            require(!TypedState::property(run.world, id, stock).value, "disabled stock capability");
    }
    require(present == run.world.entity_count(), "unexpected entities");
    if (run.pack.use_reserve) {
        const auto declared = 4 * run.pack.population;
        require(run.world.population_of(run.id(0)) == PopulationRecord{run.id(0), declared, declared - counts.people},
                "conservation of population reserve");
    }
    if (!only_region) require(counts.stock_total == run.pack.initial_stock, "conservation of initial stock");
    return counts;
}

void compare_origins(const Universe& first, const Universe& second) {
    for (const auto& node : first.nodes) {
        const auto a = TypedState::origin(first.world, node.identity);
        const auto b = TypedState::origin(second.world, node.identity);
        require(a && b && a->identity.recipe == b->identity.recipe && std::ranges::equal(a->payload, b->payload),
                "origin under inverse visits");
    }
    require(first.id(first.residents[0].front()) != second.id(second.residents[0].front()),
            "inverse visits actually allocate in a different order");
}

void write_checkpoint(Universe& run, const std::filesystem::path& path) {
    check_manifests(run);
    check_diversity(run);
    run.bootstrap();
    const auto at_hub = run.save();
    require(run.admit(run.residents[0]).status != StateStatus::ok && run.save() == at_hub,
            "unpublished regional dependency must fail atomically");
    run.publish_region(0);
    check_world(run, 0);
    const auto save = run.save();
    std::ofstream output{path, std::ios::binary | std::ios::trunc};
    output.write(reinterpret_cast<const char*>(save.data()), static_cast<std::streamsize>(save.size()));
    output.close();
    require(static_cast<bool>(output), "write checkpoint");
}

void read_checkpoint(Universe& run, const Pack& other, const std::filesystem::path& path) {
    std::ifstream input{path, std::ios::binary};
    require(static_cast<bool>(input), "open checkpoint");
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>{input}, {}};
    require(run.restore(bytes) == CampaignArchiveStatus::success && run.save() == bytes, "independent restore");
    require(run.restore(std::span{bytes}.first(bytes.size() - 1)) != CampaignArchiveStatus::success &&
            run.save() == bytes, "truncated restore rollback");

    Universe foreign{other};
    foreign.bootstrap();
    const auto foreign_before = foreign.save();
    require(foreign.restore(bytes) != CampaignArchiveStatus::success && foreign.save() == foreign_before,
            "cross-profile restore rollback");

    require(run.admit(run.infrastructure[1], 6).status == StateStatus::domain_rejected && run.save() == bytes,
            "late regional rejection rollback");
    run.publish_region(1);
    const auto totals = check_world(run);
    const auto full = run.save();

    Universe control{run.pack};
    control.bootstrap();
    control.publish_region(0);
    control.publish_region(1);
    require(control.save() == full, "recovered and uninterrupted bytes");

    Universe inverse{run.pack};
    inverse.bootstrap();
    inverse.publish_region(1);
    inverse.publish_region(0);
    check_world(inverse);
    compare_origins(run, inverse);

    const auto edited = run.residents[0].front();
    const std::array<CompositeEffect, 1> effects{EditEntity{run.id(edited), CompositeProperty{training, CompositeScalar{number(4)}}}};
    const std::array<EntityTarget, 2> scope{run.id(0), run.id(edited)};
    require(TypedState::apply(run.world, CompositeTransaction{1, campaign, 21, 15, run.id(0), 7, 9,
            run.world.revision(), 12, scope, {}, effects}).status == StateStatus::ok, "change acquired training");
    const auto changed = run.save();
    require(run.admit(run.residents[0]).status == StateStatus::ok && run.save() == changed,
            "retry resets acquired state or revision");
    require(control.restore(changed) == CampaignArchiveStatus::success && control.save() == changed,
            "acquired state survives restore");
    check_world(control, {}, edited);
    compare_origins(control, inverse);
    std::cout << run.pack.name << " residents=" << totals.people << " housing_deficit=" << totals.people - totals.housed
              << " employment_deficit=" << totals.people - totals.employed << " stock=" << totals.stock_total
              << " checkpoint_bytes=" << bytes.size() << " full_bytes=" << full.size() << '\n';
}
} // namespace

int main(int argc, char* argv[]) {
    if (argc != 4) return 1;
    try {
        const auto pack = std::ranges::find(packs, std::string_view{argv[2]}, &Pack::name);
        require(pack != packs.end(), "unknown fixture pack");
        const auto& other = pack == packs.begin() ? packs[1] : packs.front();
        Universe run{*pack};
        const std::filesystem::path path{argv[3]};
        const std::string_view operation{argv[1]};
        if (operation == "write") write_checkpoint(run, path);
        else if (operation == "read") read_checkpoint(run, other, path);
        else return 1;
    } catch (const std::exception& error) {
        std::cerr << argv[2] << ": " << error.what() << '\n';
        return 2;
    }
}
