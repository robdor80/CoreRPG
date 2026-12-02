#pragma once

#include "procedural_admission_fixture.hpp"

#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>

namespace composition_fixture {

using namespace admission_fixture;

inline constexpr std::size_t missing = std::numeric_limits<std::size_t>::max();
inline constexpr std::size_t population = 120;
inline constexpr std::uint64_t master_seed = 42;
inline constexpr unsigned source_stock = 100;
inline constexpr EntityId root_id{1};
inline constexpr TypeId infrastructure{"infrastructure"};
inline constexpr TypeId organization{"organization"};
inline constexpr TypeId household{"household"};
inline constexpr TypeId workplace{"workplace"};
inline constexpr PropertyId capacity{"capacity"};
inline constexpr PropertyId stock{"stock"};
inline constexpr PropertyId storage{"storage"};
inline constexpr PropertyId skill{"skill"};
inline constexpr PropertyId aptitude{"aptitude"};
inline constexpr PropertyId job{"job"};
inline constexpr PropertyId membership{"membership"};
inline constexpr UnitId goods{"test.pack.goods"};

struct Vacancy {
    unsigned places;
    unsigned qualification;
};

inline bool eligible(unsigned grade, const Vacancy& site) {
    return site.qualification < 2 && (grade == 0 || grade == site.qualification + 1);
}

struct Assignment {
    std::vector<std::size_t> site;
    std::size_t greedy{};
};

// Greedy by stable input order, then one bounded augmenting search per
// unmatched person. A search visits each site at most once.
inline Assignment assign(std::span<const unsigned> grades, std::span<const Vacancy> sites) {
    Assignment result{std::vector<std::size_t>(grades.size(), missing)};
    std::vector<std::vector<std::size_t>> occupants(sites.size());
    for (std::size_t p = 0; p < grades.size(); ++p) {
        for (std::size_t s = 0; s < sites.size(); ++s) {
            if (!eligible(grades[p], sites[s]) || occupants[s].size() == sites[s].places) continue;
            occupants[s].push_back(p);
            result.site[p] = s;
            ++result.greedy;
            break;
        }
    }
    for (std::size_t p = 0; p < grades.size(); ++p) {
        if (result.site[p] != missing) continue;
        std::vector<bool> visited(sites.size());
        const auto find_place = [&](auto&& recurse, std::size_t person) -> bool {
            for (std::size_t s = 0; s < sites.size(); ++s) {
                if (visited[s] || !eligible(grades[person], sites[s])) continue;
                visited[s] = true;
                if (occupants[s].size() < sites[s].places) {
                    occupants[s].push_back(person);
                    result.site[person] = s;
                    return true;
                }
                for (auto& previous : occupants[s]) {
                    if (!recurse(recurse, previous)) continue;
                    previous = person;
                    result.site[person] = s;
                    return true;
                }
            }
            return false;
        };
        static_cast<void>(find_place(find_place, p));
    }
    return result;
}

// Offline exact flow on equivalence classes of people and sites. Its
// residual network shares neither assignments nor the greedy state.
inline unsigned flow_oracle(std::span<const unsigned> grades, std::span<const Vacancy> sites) {
    constexpr unsigned source = 0, sink = 6;
    std::array<std::array<unsigned, 7>, 7> residual{};
    for (const auto grade : grades) ++residual[source][1 + grade];
    for (const auto site : sites) {
        if (site.qualification > 1) continue;
        residual[4 + site.qualification][sink] += site.places;
    }
    for (unsigned grade = 0; grade < 3; ++grade) {
        for (unsigned category = 0; category < 2; ++category) {
            if (grade == 0 || grade == category + 1)
                residual[1 + grade][4 + category] = static_cast<unsigned>(grades.size());
        }
    }
    unsigned flow = 0;
    for (;;) {
        std::array<unsigned, 7> parent{};
        parent.fill(7);
        parent[source] = source;
        std::array<unsigned, 7> queue{source};
        std::size_t queued = 1;
        for (std::size_t read = 0; read < queued && parent[sink] == 7; ++read) {
            const auto v = queue[read];
            for (unsigned next = 0; next < 7; ++next) {
                if (!residual[v][next] || parent[next] != 7) continue;
                parent[next] = v;
                queue[queued++] = next;
            }
        }
        if (parent[sink] == 7) return flow;
        auto delta = static_cast<unsigned>(grades.size());
        for (auto v = sink; v != source; v = parent[v]) delta = std::min(delta, residual[parent[v]][v]);
        for (auto v = sink; v != source; v = parent[v]) {
            residual[parent[v]][v] -= delta;
            residual[v][parent[v]] += delta;
        }
        flow += delta;
    }
}

struct Node {
    ProceduralKey key;
    TypeId type;
    unsigned places{};
    unsigned stock_units{};
    unsigned stock_limit{};
    unsigned grade{};
    unsigned score{};
    std::array<std::size_t, 3> refs{missing, missing, missing}; // home, job, organization
    bool operator==(const Node&) const = default;
};

struct Unit {
    std::string key;
    std::vector<std::size_t> members;
    std::vector<std::size_t> dependencies;
};

struct Plan {
    std::vector<Node> nodes;
    std::vector<Unit> units;
    std::vector<unsigned> grades;
    std::vector<Vacancy> homes;
    std::vector<Vacancy> jobs;
    Assignment housing;
    Assignment employment;

    explicit Plan(bool scarce, std::uint64_t seed = master_seed) {
        const auto add = [&](TypeId type, std::size_t ordinal) -> Node& {
            nodes.push_back({*ProceduralKey::parse("test.pack", "region/composition", type.value(),
                                                  "unit/" + std::to_string(1000 + ordinal)), type});
            return nodes.back();
        };
        add(infrastructure, 0).stock_limit = source_stock;
        units.push_back({"00-infrastructure", {0}, {}});
        units.push_back({"01-organizations", {}, {0}});
        constexpr unsigned org_count = 3;
        for (unsigned i = 0; i < org_count; ++i) {
            units.back().members.push_back(nodes.size());
            add(organization, i);
        }
        const auto home_start = nodes.size();
        units.push_back({"02-households", {}, {0}});
        for (unsigned i = 0; i < 30; ++i) {
            homes.push_back({(scarce ? 1U : 2U) + i % 3, i < 10 ? 0U : (scarce && i >= 27 ? 2U : 1U)});
            units.back().members.push_back(nodes.size());
            add(household, i).places = homes.back().places;
        }
        const auto job_start = nodes.size();
        units.push_back({"03-workplaces", {}, {0, 1}});
        unsigned issued_stock = 0;
        for (unsigned i = 0; i < (scarce ? 8U : 10U); ++i) {
            jobs.push_back({10, i < 3 ? 0U : (scarce && i == 7 ? 2U : 1U)});
            units.back().members.push_back(nodes.size());
            auto& node = add(workplace, i);
            node.places = jobs.back().places;
            node.refs[2] = 1 + i % org_count;
            node.stock_limit = 10;
            node.stock_units = 3;
            issued_stock += node.stock_units;
        }
        nodes.front().stock_units = source_stock - issued_stock;

        for (std::size_t p = 0; p < population; ++p) grades.push_back(p < 40 ? 0U : (p < 75 ? 1U : 2U));
        housing = assign(grades, homes);
        employment = assign(grades, jobs);
        for (std::size_t p = 0; p < population; ++p) {
            if (p % 20 == 0) units.push_back({"people/" + std::to_string(p), {}, {0, 1, 2, 3}});
            units.back().members.push_back(nodes.size());
            auto& node = add(person_type, p);
            node.grade = grades[p];
            const auto profile_seed = SeedPolicy::derive_v1(seed, node.key, 1, "origin/aptitude");
            DeterministicRandom random{profile_seed->seed()};
            node.score = static_cast<unsigned>(*random.uniform_closed(1, 100));
            if (housing.site[p] != missing) node.refs[0] = home_start + housing.site[p];
            if (employment.site[p] != missing) {
                node.refs[1] = job_start + employment.site[p];
                node.refs[2] = nodes[node.refs[1]].refs[2];
            }
        }
    }
};

inline std::optional<std::vector<std::size_t>> order(const Plan& plan, bool inverse_ties = false) {
    if (plan.nodes.empty() || plan.nodes.size() > 192 || plan.units.empty() || plan.units.size() > 32) return {};
    std::vector<std::size_t> owner(plan.nodes.size(), missing);
    std::vector<std::size_t> ids(plan.units.size());
    std::iota(ids.begin(), ids.end(), std::size_t{0});
    std::ranges::sort(ids, {}, [&](std::size_t id) -> const std::string& { return plan.units[id].key; });
    if (std::ranges::adjacent_find(ids, {}, [&](std::size_t id) -> const std::string& {
            return plan.units[id].key;
        }) != ids.end()) return {};
    std::vector<const ProceduralKey*> keys;
    for (const auto& node : plan.nodes) keys.push_back(&node.key);
    std::ranges::sort(keys, {}, [](const auto* key) -> const ProceduralKey& { return *key; });
    if (std::ranges::adjacent_find(keys, {}, [](const auto* key) -> const ProceduralKey& { return *key; })
        != keys.end()) return {};

    for (const auto id : ids) {
        const auto& unit = plan.units[id];
        if (unit.key.empty() || unit.members.empty() || unit.members.size() > AdmissionLimits::max_candidates ||
            unit.dependencies.size() > StateLimits::max_read_dependencies) return {};
        std::vector<bool> deps(plan.units.size());
        for (auto dep : unit.dependencies) {
            if (dep >= plan.units.size() || dep == id || deps[dep]) return {};
            deps[dep] = true;
        }
        std::size_t effects = 2 * unit.members.size();
        for (auto member : unit.members) {
            if (member >= plan.nodes.size() || owner[member] != missing) return {};
            owner[member] = id;
            effects += static_cast<std::size_t>(member == 0) +
                static_cast<std::size_t>(plan.nodes[member].refs[0] != missing);
        }
        if (effects > StateLimits::max_effects) return {};
    }
    if (std::ranges::find(owner, missing) != owner.end()) return {};
    for (std::size_t n = 0; n < plan.nodes.size(); ++n) {
        const auto unit = owner[n];
        const auto declared = [&](std::size_t ref) {
            return ref < owner.size() && (owner[ref] == unit ||
                std::ranges::find(plan.units[unit].dependencies, owner[ref]) != plan.units[unit].dependencies.end());
        };
        for (const auto ref : plan.nodes[n].refs) if (ref != missing && !declared(ref)) return {};
        if (plan.nodes[n].type == person_type && !declared(0)) return {};
    }
    if (inverse_ties) std::ranges::reverse(ids);
    std::vector<std::size_t> sorted;
    std::vector<bool> finished(plan.units.size());
    while (sorted.size() < ids.size()) {
        const auto ready = std::ranges::find_if(ids, [&](std::size_t id) {
            return !finished[id] && std::ranges::all_of(plan.units[id].dependencies, [&](std::size_t dep) {
                return finished[dep];
            });
        });
        if (ready == ids.end()) return {};
        sorted.push_back(*ready);
        finished[*ready] = true;
    }
    if (plan.units[sorted.front()].members != std::vector<std::size_t>{0}) return {};
    return sorted;
}

inline const Plan& canonical(bool scarce) {
    static const Plan normal{false};
    static const Plan reduced{true};
    return scarce ? reduced : normal;
}

inline SchemaRegistry schema() {
    const auto count = [](unsigned max, UnitId unit = {}) -> ScalarSpec {
        return UnsignedSpec{UnsignedInteger{0U}, UnsignedInteger{max}, unit};
    };
    const PropertySpec available{capacity, count(100), Presence::required};
    const PropertySpec limit{storage, count(source_stock, goods), Presence::required};
    const PropertySpec reserve{stock, count(source_stock, goods), Presence::required, Mutability::effect_mutable};
    const std::array infra{reserve, limit};
    const std::array house{available};
    const std::array work{available, PropertySpec{membership, ScalarSpec{ReferenceSpec{organization}},
                                                 Presence::required}, reserve, limit};
    const std::array person{
        PropertySpec{aptitude, count(100), Presence::required},
        PropertySpec{home, ScalarSpec{ReferenceSpec{household}}},
        PropertySpec{job, ScalarSpec{ReferenceSpec{workplace}}},
        PropertySpec{membership, ScalarSpec{ReferenceSpec{organization}}},
        PropertySpec{skill, count(2), Presence::required},
    };
    const std::array types{TypeSpec{infrastructure, infra}, TypeSpec{organization, {}}, TypeSpec{household, house},
                           TypeSpec{workplace, work}, TypeSpec{person_type, person}};
    const std::array stock_members{PropertyKey{infrastructure, stock}, PropertyKey{workplace, stock}};
    const std::array rules{ConservationSpec{ConservationId{"physical_stock"}, stock_members}};
    auto result = SchemaRegistry::build({NamespaceId{"test.pack"}, 1, types, rules});
    if (!result.registry) throw std::logic_error("composition schema");
    return *result.registry;
}

struct Properties {
    std::array<AdmissionProperty, 5> properties{};
    std::size_t count{};

    Properties(const Plan& plan, const Node& n) {
        const auto put = [&](PropertyId id, AdmissionScalar value) { properties[count++] = {id, value}; };
        const auto number = [&](PropertyId id, unsigned value, UnitId unit = {}) {
            put(id, ScalarValue{UnsignedValue{UnsignedInteger{value}, unit}});
        };
        if (n.type == infrastructure || n.type == workplace) {
            number(stock, n.stock_units, goods);
            number(storage, n.stock_limit, goods);
        }
        if (n.type == household || n.type == workplace) number(capacity, n.places);
        if (n.type == person_type) {
            number(skill, n.grade);
            number(aptitude, n.score);
        }
        constexpr std::array refs{std::pair{home, household}, std::pair{job, workplace},
                                  std::pair{membership, organization}};
        for (std::size_t i = 0; i < refs.size(); ++i) {
            if (n.refs[i] != missing) put(refs[i].first, AdmissionReference{&plan.nodes[n.refs[i]].key, refs[i].second});
        }
    }
    std::span<const AdmissionProperty> get() const { return std::span{properties}.first(count); }
};

inline bool same_target(const AdmissionTarget& actual, const ProceduralKey& expected) {
    const auto* key = std::get_if<const ProceduralKey*>(&actual);
    return key && *key && **key == expected;
}

inline bool same_property(const AdmissionProperty& actual, const AdmissionProperty& expected) {
    const auto* a = std::get_if<AdmissionScalar>(&actual.value);
    const auto& e = std::get<AdmissionScalar>(expected.value);
    if (!a || actual.id != expected.id) return false;
    if (const auto* ref = std::get_if<AdmissionReference>(&e)) {
        const auto* other = std::get_if<AdmissionReference>(a);
        return other && other->type == ref->type &&
            same_target(other->target, *std::get<const ProceduralKey*>(ref->target));
    }
    const auto* value = std::get_if<ScalarValue>(a);
    return value && *value == std::get<ScalarValue>(e);
}

template<bool scarce>
bool validate_admission(const AdmissionValidation& v) {
    const auto& plan = canonical(scarce);
    if (!v.request) {
        const auto origin = v.after.origin(v.anchor);
        return origin && std::ranges::find(plan.nodes, origin->key, &Node::key) != plan.nodes.end();
    }
    const auto& req = *v.request;
    if (req.authority != 7 || (v.phase == AdmissionPhase::admit &&
        (req.actor != root_id || !v.before.contains(root_id)))) return false;
    for (const auto& proposed : req.candidates) {
        const auto n = std::ranges::find(plan.nodes, proposed.key, &Node::key);
        if (n == plan.nodes.end() || n->type != proposed.type || proposed.lifecycle != Lifecycle::active ||
            !proposed.relations.empty()) return false;
        const bool person = n->type == person_type;
        const bool root = n->type == infrastructure;
        if (proposed.definition.value() != (person ? "test.pack:resident" : "test.pack:outpost") ||
            proposed.recipe.id().definition().value() != (person ? "test.pack:person" : "test.pack:site") ||
            proposed.kind != (root ? OriginKind::authored : OriginKind::procedural) ||
            proposed.declared_population_total != (root ? std::optional<std::uint64_t>{population} : std::nullopt) ||
            proposed.population_origin.has_value() != person ||
            (person && !same_target(*proposed.population_origin, plan.nodes.front().key))) return false;
        const auto housed = n->refs[0] != missing;
        if (proposed.container.has_value() != housed ||
            (housed && !same_target(*proposed.container, plan.nodes[n->refs[0]].key))) return false;
        const Properties expected{plan, *n};
        if (!std::ranges::equal(proposed.properties, expected.get(), same_property)) return false;
    }
    return true;
}

inline EntityId id_of(const WorldState& world, const Node& node) {
    const auto origin = TypedState::origin(world, node.key);
    return origin ? origin->identity.entity : EntityId{};
}

struct CompositionRun {
    Fixture core;
    const Plan& plan;

    explicit CompositionRun(bool scarce) : plan{canonical(scarce)} {
        core.profile.schema = composition_fixture::schema();
        core.profile.admission->validator = scarce ? validate_admission<true> : validate_admission<false>;
        core.profile.admission->validator_id = scarce ? 21 : 20;
    }

    AdmissionResult admit(const Unit& unit, bool reject = false) {
        std::vector<Properties> props;
        std::vector<AdmissionCandidate> batch;
        std::vector<EntityId> scope;
        props.reserve(unit.members.size());
        batch.reserve(unit.members.size());
        const bool initial = !core.world.typed_profile_active();
        if (!initial) scope.push_back(root_id);
        for (auto i : unit.members) {
            const auto& n = plan.nodes[i];
            const bool person = n.type == person_type;
            const bool root = i == 0;
            props.emplace_back(plan, n);
            batch.push_back({n.key, person ? core.person_recipe : core.site_recipe,
                root ? OriginKind::authored : OriginKind::procedural, person ? core.resident : core.outpost,
                n.type, Lifecycle::active, props.back().get(),
                n.refs[0] == missing ? std::nullopt : std::optional<AdmissionTarget>{&plan.nodes[n.refs[0]].key},
                {}, root ? std::optional<std::uint64_t>{population} : std::nullopt,
                person ? std::optional<AdmissionTarget>{&plan.nodes[0].key} : std::nullopt});
            for (const auto ref : n.refs) {
                if (ref == missing) continue;
                const auto id = id_of(core.world, plan.nodes[ref]);
                if (id.is_valid()) scope.push_back(id);
            }
        }
        std::ranges::sort(scope);
        scope.erase(std::ranges::unique(scope).begin(), scope.end());
        auto req = core.request(batch, initial ? EntityId{} : root_id, scope);
        if (reject) req.authority = 6;
        return initial ? TypedState::activate_and_admit(core.world, core.timeline, core.profile, req, core.trusted())
                       : TypedState::admit(core.world, req, core.trusted());
    }

    StateStatus publish(const Plan& proposed, bool inverse_ties = false) {
        const auto sorted = order(proposed, inverse_ties);
        if (!sorted || proposed.nodes != plan.nodes) return StateStatus::noncanonical;
        for (const auto i : *sorted) {
            const auto& unit = proposed.units[i];
            for (const auto dep : unit.dependencies) {
                for (const auto member : proposed.units[dep].members) {
                    if (!id_of(core.world, plan.nodes[member]).is_valid()) return StateStatus::invalid_scope;
                }
            }
            const auto result = admit(unit);
            if (result.status != StateStatus::ok) return result.status;
        }
        return StateStatus::ok;
    }

    bool restore(std::span<const std::uint8_t> bytes) {
        return CampaignPersistence::load_typed(bytes, core.world, core.rng, core.timeline, core.profile,
            core.trusted()) == CampaignArchiveStatus::success;
    }
};

struct Totals {
    unsigned people{}, housed{}, employed{}, current_stock{}, present_capacity{}, open_jobs{};
};

inline std::optional<Totals> verify_prefix(const Plan& plan, const WorldState& world) {
    std::vector<unsigned> occupancy(plan.nodes.size());
    std::vector<EntityId> ids;
    for (const auto& n : plan.nodes) ids.push_back(id_of(world, n));
    if (static_cast<std::uint64_t>(std::ranges::count_if(ids, &EntityId::is_valid)) != world.entity_count()) return {};
    Totals result;
    unsigned reserved_stock = 0;
    for (std::size_t i = 0; i < plan.nodes.size(); ++i) {
        const auto id = ids[i];
        const auto& n = plan.nodes[i];
        if (!id.is_valid()) {
            reserved_stock += n.stock_units;
            continue;
        }
        const auto entity = TypedState::entity(world, id);
        if (!entity || entity->type != n.type || entity->lifecycle != Lifecycle::active) return {};
        const Properties expected{plan, n};
        for (const auto& property : expected.get()) {
            const auto actual = TypedState::property(world, id, property.id);
            if (!actual.value) return {};
            const auto* scalar = std::get_if<ScalarValue>(&*actual.value);
            if (!scalar) return {};
            const auto& value = std::get<AdmissionScalar>(property.value);
            if (const auto* ref = std::get_if<AdmissionReference>(&value)) {
                const auto target = TypedState::origin(world, *std::get<const ProceduralKey*>(ref->target));
                if (!target || *scalar != ScalarValue{ReferenceValue{target->identity.entity, ref->type}}) return {};
            } else if (*scalar != std::get<ScalarValue>(value)) return {};
        }
        if (n.stock_units > n.stock_limit) return {};
        result.current_stock += n.stock_units;
        if (n.type == household) result.present_capacity += n.places;
        if (n.type == workplace) result.open_jobs += n.places;
        if (n.type != person_type) continue;
        if (world.population_origin(id) != root_id) return {};
        const auto where = world.container_of(id).container;
        if (where != (n.refs[0] == missing ? EntityId{} : ids[n.refs[0]])) return {};
        ++result.people;
        for (std::size_t p = 0; p < 2; ++p) {
            const auto ref = n.refs[p];
            if (ref == missing) continue;
            if (++occupancy[ref] > plan.nodes[ref].places) return {};
            if (p == 0) ++result.housed;
            else ++result.employed;
        }
        if (n.refs[0] == missing && TypedState::property(world, id, home).value) return {};
        if (n.refs[1] == missing && (TypedState::property(world, id, job).value ||
                                     TypedState::property(world, id, membership).value)) return {};
    }
    if (world.population_of(root_id) != PopulationRecord{root_id, population, population - result.people} ||
        result.current_stock + reserved_stock != source_stock) return {};
    return result;
}

} // namespace composition_fixture
