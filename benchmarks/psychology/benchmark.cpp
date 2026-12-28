#include "../../src/psychology_internal.hpp"
#include "../../src/initiative_agenda.hpp"
#include "../../src/knowledge_internal.hpp"
#include "../../tests/fixtures/autonomy_fixture.hpp"
#include "../../tests/fixtures/memory_fixture.hpp"
#include "../../tests/fixtures/physiology/pack.hpp"
#include "../../tests/fixtures/production_fixture.hpp"
#include "metrics.hpp"
#include <chrono>
#include <source_location>
#include <cstdio>
#include <iostream>
#include <memory>

using namespace personal_fixture;
namespace corerpg::psych {
struct InitiativeEvidence {
    static const Timeline& timeline(const Campaign& campaign) { return campaign.root->timeline; }
};
}

namespace {
namespace metrics = psychology_bench;
U allocations{}, requested{};
void print_digest(const char* label, const Bytes& bytes) {
    constexpr char hex[] = "0123456789abcdef";
    std::cerr << label << " sha256 ";
    for (auto byte : HistoryPersistence::hash(bytes))
        std::cerr << hex[byte >> 4] << hex[byte & 15];
    std::cerr << " bytes " << bytes.size() << '\n';
}
void report_material(U checkpoint, const MaterialReceipt &event) {
    for (const auto &line : event.batch.movements) {
        if (line.when == production::Outcome::ordinary || static_cast<U>(line.when) == event.receipt.intervention)
            std::cerr << "I4 material " << checkpoint << ' ' << event.batch.recipe << ' ' << event.batch.version
                      << ' ' << event.receipt.intervention << ' ' << line.stock.value() << ' '
                      << line.quantity << ' ' << line.reservation << '\n';
    }
}
void check(bool b, std::source_location where = std::source_location::current()) {
    if (!b)
        throw std::runtime_error("benchmark invariant at " + std::to_string(where.line()));
}
constexpr auto ok = CampaignArchiveStatus::success;
using enum TimelineStatus;
using Clock = std::chrono::steady_clock;
EntityId resident(U i) { return EntityId{1 + i * 101}; }
namespace org = corerpg::organization;
constexpr EntityId enterprise{2}, operations{3}, reserve_holder{4};
constexpr RelationKind organizational_affiliation{61};
constexpr EntityId academy{5}, bulletin{6};
namespace product = production_fixture;
constexpr EntityId feed_stock{50}, energy_stock{51}, products{52}, byproducts{53};
constexpr std::array machines{EntityId{60}, EntityId{61}, EntityId{62}, EntityId{63}, EntityId{64}, EntityId{65}};
namespace freight = corerpg::logistics;
U freight_groups(U n) { return n / 100; }
EntityId freight_account(U n, U group, U offset) { return EntityId{resident(n).value() + 1 + 3 * group + offset}; }
constexpr U training_tick = 1'000'000, skill = 71, provisional_skill = 72;
U corrective_cases(U n) { return std::max<U>(3, n / 1000); }
EntityId corrective_seat(U i) { return EntityId{10 + i}; }
EntityId specialist(U i, U role) { return resident(101 + 4 * i + role); }

U activity_wave(U n) { return n == 30000 ? 7500 : n / 2; }
U professional_participants(U n) { return 20 * std::max<U>(1, (activity_wave(n) / 20) / 10); }
bool professional(U n, U i) { return (i - 1) % activity_wave(n) < professional_participants(n); }
EntityId seat(U i) { return EntityId{resident(i).value() - 1}; }

namespace initiatives = corerpg::psych::initiative;
constexpr EntityId initiative_tool{84}, initiative_input{83};
constexpr std::array initiative_meters{EntityId{80}, EntityId{81}, EntityId{82}};
U initiative_bank_groups(U n) { return std::min<U>(n / 100, 100); }
EntityId initiative_scope(U group) { return EntityId{70 + group % 10}; }
EntityId initiative_owner(U group) { return resident(100 * group + 50); }
EntityId initiative_peer(U group) { return resident(100 * group + 51); }

namespace bonds = corerpg::psych::detail::bonds;
using BondRoot = corerpg::psych::detail::Root;

#include "p42_scenarios.hpp"

class StorageProbeAuthority final : public bonds::Authority {
public:
    explicit StorageProbeAuthority(U population, bool expanded = false)
        : last_resident(resident(population)), expanded(expanded) {}

    bool available(Lineage lineage) const noexcept override { return lineage == branch; }
    bool member(EntityId actor, typed::TypeId) const noexcept override {
        return actor >= resident(1) && actor <= last_resident &&
            (actor.value() - 1) % 101 == 0;
    }
    bool permits(Lineage lineage, AgendaKey, EntityId actor, const bonds::Bond& act, bool) const noexcept override {
        if (!expanded || !available(lineage) || act.key.mode != 1 ||
            (actor.value() != act.key.low && actor.value() != act.key.high) ||
            act.verb == bonds::Verb::notice || act.verb == bonds::Verb::correct) return false;
        const auto ordinal = (act.key.low - 1) / 101;
        const auto scenario = (ordinal - 1) % 1000;
        return (scenario == 924 || scenario == 927) && act.key.high == act.key.low + 101;
    }
    bool organization_allowed(Lineage lineage, const AgendaRequest& request, bool) const noexcept override {
        return available(lineage) && std::holds_alternative<org::Payload>(request.payload);
    }
    bool verifies(Lineage, AgendaKey, EntityId, const bonds::Vital&, bool) const noexcept override {
        return false;
    }

private:
    EntityId last_resident;
    bool expanded;
};

initiatives::Catalog initiative_bank_catalog() {
    initiatives::Catalog rules{1, {'I', '6', 'R', '3', 1}};
    for (std::uint32_t g = 0; g < 10; ++g) {
        rules.rules.push_back({g + 1, 1, 20 + g, 1, initiative_scope(g), {}, initiatives::Trigger::memory,
            2, g < 2 ? 11U + g : g + 1, 160, 12, 9});
        rules.tasks.push_back({g + 1, 1, g < 7 ? initiatives::Domain::activity : initiatives::Domain::production,
            20 + g, 1, true});
    }
    for (std::uint32_t group = 0; group < 2; ++group) {
        const auto task = 11 + group;
        rules.tasks.push_back({task, 1, initiatives::Domain::compound});
        auto &sequence = rules.methods.emplace_back(initiatives::Method{1 + group, 1, task, 0, {}});
        const auto stages = group == 0 ? 12U : 6U;
        for (unsigned step = 0; step < stages; ++step)
            sequence.children.push_back({1 + group, step ? 1U << (step - 1) : 0U});
    }
    return rules;
}

void initiative_bank_procedures(Policy &p) {
    auto &catalog = *p.autonomy_rules;
    catalog.manifest.push_back('6');
    for (std::uint32_t g = 0; g < 10; ++g) {
        product::ai::Rule candidate;
        candidate.action = 20 + g;
        candidate.version = 1;
        candidate.begin = training_tick - 16;
        candidate.end = training_tick + 162;
        candidate.credential = FactKey{initiative_scope(g)};
        candidate.interest = 1;
        candidate.weights[static_cast<std::size_t>(product::ai::Signal::interest)] = 1;
        catalog.catalog.push_back(candidate);
        const bool shared = (g >= 2 && g <= 6) || g == 8;
        product::ai::Procedure method{candidate.action, 12, 7, 120 + g,
            shared ? product::ai::Contact::cooperation : product::ai::Contact::individual,
            static_cast<std::uint8_t>(shared ? 2 : 1), {}, {}, g == 1 ? initiative_tool : EntityId{}, 0, 1};
        product::ai::Stage stage;
        stage.kind = 2;
        stage.duration = g == 0 ? 1 : 12;
        if (g >= 7) {
            method.recipe_version = 1;
            stage.operation = production::Operation::sink;
            stage.trial = {initiative_meters[g - 7], 3, 7};
            stage.materials = {{initiative_input, 2, true}};
        }
        method.stages.push_back(std::move(stage));
        catalog.procedures.push_back(std::move(method));
    }
    catalog.consent = [](EntityId actor, EntityId initiator, product::ai::Contact,
                         const product::ai::Candidate &option) noexcept {
        if (option.key.action >= 20)
            return option.gates.allow() && (option.key.action != 24 || actor == initiator);
        return option.gates.allow() &&
            option.signals[static_cast<std::size_t>(product::ai::Signal::interest)] >= -100;
    };
}

Bytes base(U n, const typed::Profile &profile, admission_fixture::Fixture &f, bool organizations, bool corrective,
           bool productive, bool logistical, bool initiative, bool expanded, bool congested) {
    WorldState w;
    RandomStreams rng{3505};
    Timeline t;
    for (U i = 0; i < resident(n).value(); ++i)
        check(w.create_entity().is_valid());
    std::vector<typed::EntityEnrollment> people;
    const std::array props{typed::InitialProperty{stock, amount(200000)}};
    for (U i = 0; i <= n; ++i) {
        people.push_back({resident(i), person, typed::Lifecycle::active, props});
        if (i)
            check(w.place_entity(resident(i), donor) == ContainmentChange::applied);
    }
    const std::array feed{product::amount(500, product::mass)};
    const std::array energy{product::amount(500, product::energy)};
    const std::array goods{product::amount(0, product::pieces)};
    const std::array residue{product::amount(0, product::mass)};
    if (productive) {
        people.insert(people.end(), {{feed_stock, product::feed_type, typed::Lifecycle::active, feed},
            {energy_stock, product::energy_type, typed::Lifecycle::active, energy},
            {products, product::goods_type, typed::Lifecycle::active, goods},
            {byproducts, product::residue_type, typed::Lifecycle::active, residue}});
        for (const auto machine : machines)
            people.push_back({machine, person, typed::Lifecycle::active, props});
        for (const auto worker : {resident(n - 1), resident(n)})
            for (const auto known : {feed_stock, energy_stock, products, byproducts, resident(n - 1), resident(n)})
                if (known != worker) (void)w.learn_fact(worker, FactKey{known});
    }
    const std::array freight_source{product::amount(10, product::pieces)};
    const std::array freight_cargo{product::custodian(donor), product::amount(0, product::pieces)};
    if (logistical) {
        for (U group = 0; group < freight_groups(n); ++group) {
            for (U offset = 0; offset < 3; ++offset) check(w.create_entity() == freight_account(n, group, offset));
            check(w.place_entity(freight_account(n, group, 0), enterprise) == ContainmentChange::applied);
            check(w.place_entity(freight_account(n, group, 1), operations) == ContainmentChange::applied);
            people.insert(people.end(), {
                {freight_account(n, group, 0), product::goods_type, typed::Lifecycle::active, freight_source},
                {freight_account(n, group, 1), product::goods_type, typed::Lifecycle::active, goods},
                {freight_account(n, group, 2), product::goods_type, typed::Lifecycle::active, freight_cargo}});
        }
    }
    const std::array trial_inputs{product::amount(2 * initiative_bank_groups(n) + 10, product::pieces)};
    const std::array trial_low{product::amount(2, product::pieces)};
    const std::array trial_middle{product::amount(5, product::pieces)};
    const std::array trial_high{product::amount(7, product::pieces)};
    if (initiative) {
        people.insert(people.end(), {
            {initiative_input, product::goods_type, typed::Lifecycle::active, trial_inputs},
            {initiative_meters[0], product::goods_type, typed::Lifecycle::active, trial_low},
            {initiative_meters[1], product::goods_type, typed::Lifecycle::active, trial_middle},
            {initiative_meters[2], product::goods_type, typed::Lifecycle::active, trial_high},
            {initiative_tool, person, typed::Lifecycle::active, props}});
        for (U group = 0; group < initiative_bank_groups(n); ++group) {
            const auto owner = initiative_owner(group), peer = initiative_peer(group);
            for (const auto actor : {owner, peer}) {
                (void)w.learn_fact(actor, FactKey{actor == owner ? peer : owner});
                (void)w.learn_fact(actor, FactKey{initiative_scope(group)});
                if (group % 10 == 1) (void)w.learn_fact(actor, FactKey{initiative_tool});
                if (group % 10 >= 7) {
                    (void)w.learn_fact(actor, FactKey{initiative_input});
                    (void)w.learn_fact(actor, FactKey{initiative_meters[group % 10 - 7]});
                }
            }
        }
        for (U role = 0; role < 10; ++role)
            people.push_back({initiative_scope(role), person, typed::Lifecycle::active, props});
    }
    if (organizations) {
        for (auto entity : {enterprise, operations, reserve_holder})
            people.push_back({entity, person, typed::Lifecycle::active, props});
        check(w.add_relation({reserve_holder, organizational_affiliation, operations}) == RelationChange::applied);
        for (U i = 1; i <= n; ++i) {
            if (!professional(n, i)) continue;
            people.push_back({seat(i), person, typed::Lifecycle::active, props});
            check(w.add_relation({resident(i), organizational_affiliation, operations}) == RelationChange::applied);
        }
        if (corrective) {
            for (auto entity : {academy, bulletin})
                people.push_back({entity, person, typed::Lifecycle::active, props});
            for (U i = 0; i < corrective_cases(n); ++i) {
                people.push_back({corrective_seat(i), person, typed::Lifecycle::active, props});
                for (U a = 0; a < 4; ++a) {
                    const auto who = specialist(i, a);
                    if (!w.has_relation({who, organizational_affiliation, operations}))
                        check(w.add_relation({who, organizational_affiliation, operations}) == RelationChange::applied);
                    (void)w.learn_fact(who, FactKey{academy});
                    if (a == 1) (void)w.learn_fact(who, FactKey{bulletin});
                    for (U b = 0; b < 4; ++b)
                        if (a != b) (void)w.learn_fact(who, FactKey{specialist(i, b)});
                }
            }
        }
        if (expanded) p42::seed(w, people, props, n, congested);
        std::ranges::sort(people, {}, &typed::EntityEnrollment::entity);
    }
    for (U i = 0; i < 32; ++i)
        (void)rng.stream(i + 1).next();
    check(typed::TypedState::activate_procedural(w, t, profile, people, f.trusted()) ==
          typed::StateStatus::ok);
    std::vector<ProceduralKey> keys;
    for (U i = 0; i < 32; ++i)
        keys.push_back(*ProceduralKey::parse("test.pack", "valley", "person", "origin/" + std::to_string(i)));
    const std::array initial{typed::AdmissionProperty{stock, typed::AdmissionScalar{amount(200)}}};
    std::vector<typed::AdmissionCandidate> batch;
    for (const auto &key : keys)
        batch.push_back({key,
                         f.person_recipe,
                         typed::OriginKind::procedural,
                         f.resident,
                         person,
                         typed::Lifecycle::active,
                         initial,
                         {},
                         {}});
    const std::array actors{donor};
    auto req = f.request(batch, donor, actors);
    req.expected_revision = w.revision();
    check(typed::TypedState::admit(w, req, f.trusted()).status == typed::StateStatus::ok);
    auto a = CampaignPersistence::extended_copy(CampaignPersistence::capture(w, rng, t), {});
    auto b = CampaignPersistence::lifecycle_copy(a.snapshot.value());
    auto d = CampaignPersistence::temporal_copy(b.snapshot.value());
    auto v7 = CampaignPersistence::commitment_copy(d.snapshot.value());
    check(CampaignPersistence::restore_typed(v7.snapshot.value(), w, rng, t, profile, f.trusted()) == ok);
    check(t.enroll_temporal(w, {{donor, 1}, {1, 0, 1000000}, 0},
                            [](const WorldState &, const TemporalEnrollment &) noexcept { return true; }) ==
          completed);
    auto bytes = CampaignPersistence::serialize(CampaignPersistence::capture(w, rng, t));
    check(bytes.status == ok);
    return bytes.bytes;
}
} // namespace
void *operator new(std::size_t n) {
    ++allocations;
    requested += n;
    if (auto p = std::malloc(n ? n : 1))
        return p;
    throw std::bad_alloc{};
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }

// Practical study develops acquired competence independently of the
// immutable aptitude. The previous enrollment and history stay unchanged.
bool practice_credit(const Input &in, Proposal &q) noexcept {
    if (!std::holds_alternative<AgendaCommitmentStep>(in.terminal.request.payload))
        return propose(in, q);
    q.values[q.count++] = {{1}, 3};
    q.values[q.count++] = {{6}, 2};
    q.values[q.count++] = {{8}, 12};
    q.values[q.count++] = {{10}, 20};
    q.interests[q.scores++] = {{1}, -6};
    return true;
}

// A separate registry per scale. The observer cohorts are fixed by the signed
// request sequence, not by mutable benchmark counters during prefix replay.
template <U N> void social_policy(Policy &p) {
    using namespace psych::social;
    using namespace psych::memory;
    auto &m = *p.memory_rules;
    m.manifest = {'S', static_cast<unsigned char>(N / 1000)};
    m.observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        const auto &r = in.terminal.request;
        auto &o = out.emplace();
        o.kind = static_cast<std::uint16_t>(transfer(r)->action_kind);
        o.claim = {90, 1, 1};
        o.observed = r.key.due;
        o.relevance = 50;
        o.precision = 7;
        o.confidence = 42;
        o.source = donor;
        o.participant = donor;
        o.channel = Channel::participation;
        o.role = Role::support;
        if (o.kind == 2)
            o.claim.predicate = 2;
        if (o.kind == p42::evidence_kind) {
            const auto& effect = *transfer(r);
            o.claim.predicate = 4;
            o.participant = effect.target == in.recipient ? effect.source : effect.target;
            o.source = effect.source;
            o.interpretation = effect.magnitude == 3 ? 100 : effect.magnitude == 2 ? -100 : 50;
        }
        if (o.kind == 3) {
            const auto round = (r.key.id - N - 2852) / ((N + 31) / 32) + 1;
            const auto i = (in.recipient.value() - 1) / 101;
            const U contacts = N == 1000 ? 11 : N == 30000 ? 1 : i % 10 == 0 ? 7 : i % 10 == 1 ? 1 : 3;
            o.participant = resident(1 + (i - 1 + (round - 1) % contacts + 1) % N);
            o.interpretation = static_cast<std::int16_t>(round);
            o.channel = Channel::observation;
            if (r.key.id % 4 == 0) {
                o.channel = Channel::rumor;
                o.reference = 1;
                o.source = resident(1);
            } else if (r.key.id % 4 == 1)
                o.role = Role::oppose;
            if (i % 10 == 0 && o.channel != Channel::rumor)
                o.decay = 10;
        }
        return true;
    };
    auto &r = p.social_rules.emplace();
    r.version = 1;
    r.manifest = m.manifest;
    r.axes = {{"test.pack:trust", "test.pack:work", "test.pack:points", Access::personal}};
    r.definitions = {{"test.pack:learn", 1, Access::personal}, {"test.pack:trade", 1, Access::personal}};
    r.reserve = [](const AgendaRequest &req, EntityId) noexcept {
        const auto k = transfer(req)->action_kind;
        if (k == p42::evidence_kind) return Plan{1, 0, false};
        return Plan{k == 2 ? 0U : 1U, 0,
                    k == 1 || (N != 30000 && k == 3 && req.key.id <= N + 2851 + (N + 31) / 32)};
    };
    r.evaluate = [](const Experience &x, Effects &q) noexcept {
        const auto &o = x.observation;
        q.edits[q.count++] = {1, Operation::add, o.role == Role::oppose ? -1 : 1};
        if (o.kind == 1)
            q.objective = Change{0, {1, 2}};
        if (N != 30000 && o.kind == 3 && o.interpretation == 1)
            q.objective = Change{0, {2, 5}};
        return true;
    };
    r.grant = [](const WorldState &, EntityId principal, EntityId owner, Use, Access) noexcept -> U {
        return principal == owner;
    };
    r.recognizes = [](const WorldState &, EntityId, EntityId, Use, Access) noexcept { return true; };
}

int p42_reference(U n) {
    namespace ai = corerpg::psych::autonomy;
    if (n != 2 && n != 8 && n != 32)
        return 1;
    auto p = autonomy_fixture::policy();
    p.authorize = [](const WorldState& world, const AgendaRequest& request, const AgendaRecord* prior) noexcept {
        if (const auto* step = std::get_if<AgendaCommitmentStep>(&request.payload))
            return step->operation.principal == 12 && step->operation.authority == 7;
        return personal_fixture::authorize(world, request, prior);
    };
    auto& rules = *p.autonomy_rules;
    rules.version = 3;
    rules.manifest = {'P', '4', '2', 'R'};
    ai::Rule operate;
    operate.action = operate.version = 1;
    operate.begin = 3;
    operate.end = 7;
    operate.interest = 1;
    operate.weights[static_cast<std::size_t>(ai::Signal::interest)] = 1;
    ai::Rule alternative;
    alternative.action = 2;
    alternative.version = 1;
    alternative.begin = 3;
    alternative.end = 9;
    rules.catalog = {operate, alternative};
    rules.procedures = {{1, 12, 7, 15, ai::Contact::individual, 1, {}, {}, donor, {}, 1,
        {{2, 2, donor, 1, "stock", "stock"}}}};

    WorldState world;
    Timeline timeline;
    RandomStreams rng{3505};
    const std::array props{typed::InitialProperty{stock, amount(100)}};
    std::vector<typed::EntityEnrollment> people;
    people.push_back({world.create_entity(), person, typed::Lifecycle::active, props});
    for (U i = 0; i < n; ++i) {
        const auto actor = world.create_entity();
        people.push_back({actor, person, typed::Lifecycle::active, props});
        check(world.learn_fact(actor, FactKey{donor}) == KnowledgeChange::applied);
    }
    const auto typed_profile = autonomy_fixture::profile();
    const auto config = autonomy_fixture::config();
    const auto limits = config.limits;
    check(typed::TypedState::activate(world, timeline, typed_profile, people) == typed::StateStatus::ok);
    Campaign c;
    check(c.create(Persistence::capture(world, rng), config, typed_profile, p, branch) == ok);
    for (U i = 1; i <= n; ++i) {
        auto stimulus = gift(i, 1, 1, EntityId{i + 1}, false);
        check(c.schedule(stimulus) == completed);
    }
    AgendaRequest capacity;
    capacity.key = {2, AgendaClass::autonomous, n + 1};
    capacity.actor = donor;
    auto& operation = capacity.payload.emplace<AgendaCommitmentStep>().operation;
    operation.operation = CommitmentOperation::register_resource;
    operation.resource = donor;
    operation.quantity = 1;
    operation.principal = 12;
    operation.authority = 7;
    operation.provenance = 90;
    check(c.schedule(capacity) == completed);
    for (U i = 1; i <= n; ++i)
        check(c.wake(EntityId{i + 1}, n + 1 + i, 3, DecisionTrigger::opportunity) == completed);

    const auto quantity = [](const Campaign& state, EntityId actor) {
        const auto raw = typed::TypedState::property(BondRoot::inspect(state).world, actor, stock);
        return std::get<typed::UnsignedValue>(std::get<typed::ScalarValue>(*raw.value)).amount.value();
    };
    const auto drain_to = [n](Campaign& state, U tick, U batch) {
        std::cerr << "R0 advance " << tick << ' ' << batch << '\n';
        for (U calls = 0; calls < 64 * n; ++calls) {
            const auto result = state.advance(tick, {batch, 64, 64, batch});
            if (!result.more) {
                check(result.status == completed);
                return;
            }
            check(result.processed > 0);
        }
        throw std::runtime_error("R0 did not reach the requested frontier");
    };
    Campaign reopened;
    std::cout << "n,tick,actor,choice,state,checkpoint,reserved,available,source_stock,actor_stock,episodes\n";
    for (U tick = 2; tick <= 9; ++tick) {
        drain_to(c, tick, 64);
        const auto image = c.serialize_once();
        check(reopened.restore(image, typed_profile, p, branch, limits) == ok);
        check(reopened.serialize_once() == image);
        if (tick < 9) {
            drain_to(reopened, tick + 1, 7);
            Campaign direct;
            check(direct.restore(image, typed_profile, p, branch, limits) == ok);
            drain_to(direct, tick + 1, 64);
            check(direct.serialize_once() == reopened.serialize_once());
        }
        const auto availability = c.availability(donor);
        check(availability.has_value());
        const U before_stock = quantity(c, donor);
        for (U i = 1; i <= n; ++i) {
            const EntityId actor{i + 1};
            const auto view = c.intention(actor, actor);
            const auto work = c.activity(actor, actor);
            const auto episodes = c.recall(actor, actor);
            check(episodes.has_value() && !c.intention(donor, actor) && !c.activity(donor, actor));
            std::cout << n << ',' << tick << ',' << actor.value() << ',' << (view ? view->key.action : 0)
                      << ',' << (work ? 1 + static_cast<unsigned>(work->state) : 0)
                      << ',' << (work ? work->checkpoint : 0) << ',' << availability->reserved
                      << ',' << availability->available() << ',' << before_stock << ',' << quantity(c, actor)
                      << ',' << episodes->items.size() << '\n';
        }
        check(c.serialize_once() == image);
        print_digest("R0", image);
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && std::string_view(argv[2]) == "i7-reference")
        return p42_reference(std::stoull(argv[1]));
    const bool deep = argc == 3 && std::string_view(argv[2]) == "memory-deep";
    const bool pressure30 = argc == 3 && std::string_view(argv[2]) == "body-full";
    const bool preflight = argc == 3 && std::string_view(argv[2]) == "i1-storage";
    const bool observe = argc == 3 && std::string_view(argv[2]) == "p42-r4";
    const bool congested = argc == 3 && std::string_view(argv[2]) == "p42-r4-saturation";
    const bool partitions = observe || (argc == 3 && std::string_view(argv[2]) == "p42-partitions");
    const bool contractual = argc == 3 && std::string_view(argv[2]) == "p42-contract";
    const bool expanded = contractual || partitions || congested || (argc == 3 && std::string_view(argv[2]) == "p42-viability");
    const bool storage_probe = expanded || (argc == 3 && std::string_view(argv[2]) == "i7-storage-probe");
    const bool initiative = storage_probe || (argc == 3 && std::string_view(argv[2]) == "i6-active");
    const bool logistical = initiative || (argc == 3 && std::string_view(argv[2]) == "i5-active");
    const bool productive = logistical || (argc == 3 && std::string_view(argv[2]) == "i4-active");
    const bool corrective = productive || (argc == 3 && std::string_view(argv[2]) == "i3b-active");
    const bool organizations = corrective || (argc == 3 && std::string_view(argv[2]) == "i3-active");
    const bool activities = organizations || (argc == 3 && std::string_view(argv[2]) == "i2-active");
    const bool autonomous = activities || (argc == 3 && std::string_view(argv[2]) == "i1-active");
    const bool physical = autonomous || preflight || pressure30 || (argc == 3 && std::string_view(argv[2]) == "body");
    const bool integrated = physical || (argc == 3 && std::string_view(argv[2]) == "social");
    const bool episodic = integrated || deep || (argc == 3 && std::string_view(argv[2]) == "memory");
    if (argc != 2 && !episodic)
        return 1;
    auto n = std::stoull(argv[1]);
    if ((congested && n != 10000) || (expanded && n != 1000 && n != 10000) || (deep && n != 10000) || (pressure30 && n != 30000))
        return 1;
    const auto initial = metrics::memory();
    auto s = schema(true);
    if (productive) s = product::accounts(s, 100000, logistical);
    admission_fixture::Fixture f;
    auto trusted = f.trusted();
    const auto v7 = base(n, s, f, organizations, corrective, productive, logistical, initiative, expanded, congested);
    auto p = policy();
    // At depth scale alternate sparse and rich owners. Ten origins, six
    // current values and eight scores in the richer enrollment.
    if (n == 1000) {
        p.descriptor.rules_manifest.push_back('D');
        p.descriptor.catalog_manifest.push_back('D');
        auto &profile = p.descriptor.profiles.front();
        for (unsigned i = 12; i <= 17; ++i) {
            auto d = profile.dimensions[i <= 14 ? 4 : 8];
            d.key = dim(i);
            profile.dimensions.push_back(d);
        }
        for (unsigned i = 0; i < 5; ++i)
            profile.topics.push_back("test.pack:plot" + std::to_string(i));
        p.propose = [](const Input &in, Proposal &q) noexcept {
            if (const auto *effect = transfer(in.terminal.request); effect && effect->action_kind == 3)
                return true;
            if (!practice_credit(in, q))
                return false;
            if (q.enrollment && in.recipient.value() % 2 == 0) {
                for (std::uint16_t i = 11; i <= 17; ++i)
                    q.values[q.count++] = {{i}, i};
                for (std::uint16_t i = 3; i <= 8; ++i)
                    q.interests[q.scores++] = {{i}, -i};
            }
            return true;
        };
    }
    if (episodic) {
        using namespace psych::memory;
        if (n != 1000)
            p.propose = [](const Input &in, Proposal &q) noexcept {
                const auto *effect = transfer(in.terminal.request);
                return (effect && effect->action_kind == 3) || practice_credit(in, q);
            };
        p.memory_rules = memory_fixture::remembered().memory_rules;
        p.memory_rules->manifest = {'B'};
        p.descriptor.rules_manifest.push_back('B');
        p.descriptor.kinds.push_back(3);
        if (expanded) p.descriptor.kinds.push_back(p42::evidence_kind);
        p.select = [](const AgendaRequest &r, EntityId id) noexcept -> std::optional<Selection> {
            if (transfer(r)->action_kind == 3)
                return Selection{{1}, false, true, 0};
            return personal_fixture::select(r, id);
        };
        p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
            const auto &r = in.terminal.request;
            auto &o = out.emplace();
            o.kind = static_cast<std::uint16_t>(transfer(r)->action_kind);
            o.claim = {90, 1, 1};
            o.observed = r.key.due;
            o.relevance = 50;
            o.precision = 7;
            o.confidence = 42;
            o.channel = o.kind == 3 ? Channel::observation : Channel::participation;
            o.source = donor;
            o.role = Role::support;
            if (o.kind == 3 && r.key.id % 4 == 0) {
                o.channel = Channel::rumor;
                o.reference = 1;
                o.source = resident(1);
            } else if (o.kind == 3 && r.key.id % 4 == 1) {
                o.role = Role::oppose;
            } else if (o.kind == 2) {
                o.claim.predicate = 2;
            }
            return true;
        };
    }
    if (integrated) {
        if (n == 1000)
            social_policy<1000>(p);
        else if (n == 10000)
            social_policy<10000>(p);
        else if (n == 30000)
            social_policy<30000>(p);
        else
            return 1;
    }
    namespace pf = physiology_fixture;
    const U active = physical ? (n == 30000 && !pressure30 && !autonomous ? 5500 : n) : 0;
    if (physical) {
        p.authorize = pf::permit;
        auto &rules = p.body_rules.emplace(pf::rules());
        if (n == 30000 && !pressure30 && !autonomous) {
            rules.manifest.push_back(30);
            rules.enroll = [](const AgendaRequest &a, EntityId id) noexcept -> body::Key {
                return transfer(a)->action_kind == 1 && id <= resident(5500);
            };
        }
    }
    const U per_pair = episodic ? 2270 : 2159;
    Campaign c;
    Migration report;
    check(c.migrate(v7, s, p, branch, report, {}, &trusted) == ok);
    AgendaConfig autonomy_config;
    auto autonomy_profile = s;
    if (autonomous) {
        auto &rules = p.autonomy_rules.emplace();
        rules.version = 2;
        rules.manifest = {'R', '3', 2};
        rules.permit = [](const WorldState &, EntityId, const psych::autonomy::Key &, U) noexcept {
            return true;
        };
        rules.hysteresis = 20;
        using psych::autonomy::Rule;
        using psych::autonomy::Signal;
        Rule rest;
        rest.action = 1;
        rest.version = 1;
        rest.condition = pf::food;
        rest.weights[static_cast<std::size_t>(Signal::physiology)] = 20;
        Rule practice;
        practice.action = 2;
        practice.version = 1;
        practice.objective = 1;
        practice.capacity = pf::manual;
        practice.minimum_capacity = 300;
        practice.interest = 1;
        practice.remembered_kind = 2;
        practice.weights[static_cast<std::size_t>(Signal::interest)] = 40;
        practice.weights[static_cast<std::size_t>(Signal::memory)] = 80;
        practice.weights[static_cast<std::size_t>(Signal::experience)] = 20;
        Rule study = practice;
        study.action = 3;
        study.minimum_capacity = 450;
        study.cost = 50;
        study.weights[static_cast<std::size_t>(Signal::cost)] = 1;
        // Full G5 histories have fixed horizons. The diagnostic uses the same
        // engine with one history round and needs the wider profile from setup.
        rules.catalog = {rest, practice, study};
        if (activities) {
            namespace ai = psych::autonomy;
            rules.manifest.push_back(4);
            rules.initial_site = [](EntityId) noexcept { return donor; };
            rules.consent = [](EntityId, EntityId, ai::Contact, const ai::Candidate &option) noexcept {
                return option.gates.allow() && option.signals[static_cast<std::size_t>(Signal::interest)] >= -100;
            };
            for (const auto &action : rules.catalog) {
                rules.procedures.push_back({action.action, 12, 7, 100 + action.action,
                    ai::Contact::cooperation, 20, {}, donor, {}, 0, 1,
                    {{2, 2, donor, 1, "stock", "stock"}}});
            }
            if (corrective) {
                rules.manifest.push_back('C');
                Rule application;
                application.version = 1;
                application.action = 4;
                application.begin = training_tick;
                application.end = training_tick + 100;
                application.credential = FactKey{bulletin};
                application.aptitude = 5;
                application.weights[static_cast<std::size_t>(Signal::aptitude)] = 10;
                Rule lesson = application;
                lesson.action = 5;
                lesson.credential = FactKey{academy};
                lesson.weights = {};
                lesson.cost = 1;
                Rule supervised = lesson;
                supervised.action = 6;
                rules.catalog.insert(rules.catalog.end(), {application, lesson, supervised});
                rules.procedures.push_back({5, 12, 7, 105, ai::Contact::cooperation, 2, {}, donor, {}, 0, 1,
                    {{2, 2, donor, 1, "stock", "stock"}, {2, 2, donor, 1, "stock", "stock"}}});
                rules.procedures.push_back({6, 12, 7, 106, ai::Contact::cooperation, 2, {}, donor, {}, 0, 1,
                    {{2, 2, donor, 1, "stock", "stock"}}});
            }
            p.authorize = [](const WorldState &world, const AgendaRequest &r, const AgendaRecord *prior) noexcept {
                if (const auto *step = std::get_if<AgendaCommitmentStep>(&r.payload))
                    return step->operation.authority == 7 && step->operation.principal == 12;
                return pf::permit(world, r, prior);
            };
            p.select = [](const AgendaRequest &r, EntityId id) noexcept -> std::optional<Selection> {
                if (std::holds_alternative<AgendaCommitmentStep>(r.payload))
                    return Selection{{1}, false, true};
                if (transfer(r)->action_kind == 3) return Selection{{1}, false, true, 0};
                return personal_fixture::select(r, id);
            };
        }
        autonomy_config.storage = ArchiveStorage::autonomy;
        autonomy_config.entry_bytes = archive_ceilings(autonomy_config.storage).agenda_bytes;
        autonomy_config.limits.max_bytes = archive_ceilings(autonomy_config.storage).root_bytes;
        autonomy_profile.save_budget.storage = autonomy_config.storage;
        autonomy_profile.save_budget.limits = autonomy_config.limits;
        if (n == 30000) {
            check(c.expand_storage(save(c), autonomy_config, autonomy_profile, p, branch, report, &trusted) == ok);
        }
    }
    std::cout << "n,phase,sample,units,ns,cpu_ns,allocations,requested,retained,rss_kib,peak_kib,initial_kib,"
                 "owners,receipts,slots,pending,reserved,typed_core,origins,block,agenda_charge,root_charge,"
                 "streams,archive";
    if (episodic)
        std::cout << ",entities,profiled_with_memory,episodes,beliefs,independent_roots,memory_pending";
    if (integrated)
        std::cout << ",edges,destinations,objectives,active_states,social_reserved";
    if (physical)
        std::cout << ",bodies,measures,anchors,crossing_reserve,body_reserved";
    if (initiative) std::cout << ",processed";
#ifdef _WIN32
    std::cout << ",private_kib,initial_private_kib";
#endif
#ifndef _WIN32
    if (contractual) std::cout << ",private_kib";
#endif
    std::cout << '\n';
    U archive = v7.size();
    auto measure = [&](const char *phase, int sample, U units, auto fn, const TimelineResult *advance = nullptr) {
        const auto start = Clock::now();
        const auto cpu = metrics::cpu_ns();
        const auto a = allocations, b = requested;
        fn();
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
        const auto proc = metrics::cpu_ns() - cpu;
        const auto count = allocations - a, total = requested - b;
        auto u = c.usage();
        const auto held_bytes = metrics::retained();
        const auto memory = metrics::memory();
        if (!contractual && advance && !advance->processed) phase = "i6_boundary";
        std::cout << n << ',' << phase << ',' << sample << ',' << units << ',' << elapsed << ',' << proc
                  << ',' << count << ',' << total << ',' << held_bytes << ',' << memory.rss << ',' << memory.peak << ','
                  << initial.rss << ',' << u.owners << ',' << u.receipts << ',' << u.reserved_owners << ','
                  << u.pending << ',' << u.reserved << ',' << u.typed_core << ',' << u.origins << ','
                  << u.block << ',' << u.agenda_charge << ',' << u.root_charge << ',' << u.streams << ','
                  << archive;
        if (episodic)
            std::cout << ',' << resident(n).value() + 32 << ',' << u.memory_owners << ',' << u.episodes
                      << ',' << u.beliefs << ',' << u.roots << ',' << u.memory_pending;
        if (integrated)
            std::cout << ',' << u.edges << ',' << u.destinations << ',' << u.objectives << ','
                      << u.active_states << ',' << u.social_reserved;
        if (physical)
            std::cout << ',' << u.bodies << ',' << u.measures << ',' << u.anchors << ','
                      << u.crossing_reserve << ',' << u.body_reserved;
        if (initiative) std::cout << ',' << (advance ? advance->processed : 0);
#ifdef _WIN32
        std::cout << ',' << memory.private_kib << ',' << initial.private_kib;
#else
        if (contractual) {
            // Account for private clean, dirty and huge pages outside the timed interval.
            std::uint64_t private_kib = 0;
            unsigned fields = 0;
            if (auto* stats = std::fopen("/proc/self/smaps_rollup", "r")) {
                char line[256];
                while (std::fgets(line, sizeof(line), stats)) {
                    unsigned long long kb = 0;
                    if (std::sscanf(line, "Private_Clean: %llu", &kb) == 1 ||
                        std::sscanf(line, "Private_Dirty: %llu", &kb) == 1 ||
                        std::sscanf(line, "Private_Hugetlb: %llu", &kb) == 1) {
                        private_kib += kb;
                        ++fields;
                    }
                }
                std::fclose(stats);
            }
            std::cout << ',';
            if (fields == 3) std::cout << private_kib;
        }
#endif
        std::cout << '\n';
    };
    U event = 0, tick = 0;
    auto order = [&](U i, U kind) {
        auto r = gift(++event, tick, kind, resident(i), false);
        r.lifecycle->expires_at = tick + 1;
        r.causes.clear();
        return r;
    };
    auto drain = [&](U expected) {
        U terminal = 0, effects = 0;
        for (;;) {
            auto result = c.advance(tick);
            terminal += result.events;
            effects += result.effects;
            if (!result.more) {
                check(result.status == completed);
                break;
            }
            check(result.processed && (result.status == action_limit || result.status == effect_limit));
        }
        check(terminal == expected && effects >= expected);
        return effects;
    };
    measure("empty", 0, 0, [&] { archive = save(c).size(); });
    const U cohort = n == 1000 ? 30 : 64;
    for (U i = 0; i < n; i += cohort) {
        ++tick;
        U size = std::min<U>(cohort, n - i);
        measure("schedule", static_cast<int>(i / cohort) - 2, size, [&] {
            for (U j = 1; j <= size; ++j)
                check(c.schedule(order(i + j, 1)) == completed);
        });
        const auto additions = i < active ? std::min(size, active - i) : 0;
        check(c.usage().reserved == (per_pair + (integrated ? 82 : 0)) * size + 89 * additions);
        measure("enroll", static_cast<int>(i / cohort) - 2, size, [&] { drain(size); });
    }
    check(c.usage().owners == n && c.usage().bodies == active);
    if (physical)
        measure("anchors", 0, active, [&] {
            for (U i = 1; i <= active; ++i) {
                auto a = pf::anchor(resident(i), 0, i <= 64 ? 81 : 82);
                a.rule = {0, 0, 1, 1, true, 1, {1}};
                check(c.enroll_temporal(a, pf::consent) == completed);
            }
        });
    for (int j = -4; j < 40; ++j) {
        ++tick;
        measure("idle", j, 1, [&] { drain(0); });
        measure("read", j, 64, [&] {
            for (U k = 1; k <= 64; ++k) {
                auto who = resident(1 + (k * 97) % n);
                if (episodic)
                    check(c.recall(who, who).has_value());
                else
                    check(c.query(who, who, Purpose::self).has_value());
            }
        });
    }
    for (unsigned percent : {1U, 10U}) {
        auto retained_snapshot = c.capture();
        auto prior_image = retained_snapshot.serialize();
        const int warmup = !integrated && n == 30000 && percent == 10 ? 54 : 4;
        for (int j = -warmup; j < 40; ++j) {
            ++tick;
            for (U i = 0; i < 32; ++i)
                check(c.schedule(order(1 + ((j + warmup) * 32 + i) % (n * percent / 100)
                          + (episodic && n == 1000 ? 100 * ((j + warmup) / 10) : 0), 2)) == completed);
            const auto prior = c.usage().receipts;
            measure(percent == 1 ? "advance1" : "advance10", j, 64, [&] { drain(32); });
            check(c.usage().receipts == prior + 32);
        }
        check(retained_snapshot.serialize() == prior_image);
    }
    for (int j = -3; j < 32; ++j) {
        ++tick;
        check(c.schedule(order(1 + j + 3, 2)) == completed);
        check(c.advance(tick, {1, 64, 64}).more);
        auto pair = c.pending().value();
        auto held = c.capture();
        measure("mutation_shared", j, 1,
                [&] { check(c.receive(pair, c.revision(), true).status == completed); });
        measure("ack", j, 1, [&] { check(c.receive(pair, 0).status == no_change); });
    }
    if (episodic) {
        auto growth = [&](int sample) {
            auto bytes = save(c);
            check(!bytes.empty());
            archive = bytes.size();
            psych::detail::Root candidate;
            auto data = autonomous && n == 30000
                ? candidate.decode(bytes, autonomy_profile, autonomy_config.limits, &trusted, nullptr)
                : candidate.decode(bytes, s, {}, &trusted, nullptr);
            measure("growth_prefix", sample, c.usage().receipts,
                    [&] { check(candidate.rebuild(p, branch, data)->memories.count == c.usage().episodes); });
        };
        growth(0);
        const int rounds = n == 1000 ? 31 : n == 10000 ? 7 : 1;
        // A shipment can also have a bounded audience of licensed observers.
        // Fixed cohorts alternate reports and independent checks.
        for (int round = 1; round <= rounds; ++round) {
            for (U i = 1; i <= n; i += 32) {
                ++tick;
                auto r = order(i, 3);
                for (U j = i + 1; j <= n && j < i + 32; ++j)
                    r.lifecycle->recipients.push_back(resident(j));
                if (pressure30) {
                    if (const auto why = c.pressure(r)) {
                        check(why->quota == Quota::typed_bytes &&
                              why->used + why->reserved + why->requested > why->limit);
                        const auto prior = save(c);
                        archive = prior.size();
                        measure("refused", round, r.lifecycle->recipients.size(),
                                [&] { check(c.schedule(r) == limit_exceeded); });
                        check(!prior.empty() && save(c) == prior);
                        check(c.restore(prior, s, p, branch, {}, &trusted) == ok && save(c) == prior);
                        std::cerr << "typed used " << why->used << " reserved " << why->reserved
                                  << " requested " << why->requested << " limit " << why->limit << '\n';
                        return 0;
                    }
                }
                check(c.schedule(r) == completed);
                measure("audience", round, 1 + r.lifecycle->recipients.size(), [&] { drain(1); });
            }
            if (round == 7 || round == rounds)
                growth(round);
        }
        if (integrated) {
            const auto prior = c.usage();
            check(prior.edges >= n && prior.objectives >= n && prior.episodes == n * (rounds + 1) + 2851);
            {
                auto held = c.capture();
                auto image = held.serialize();
                archive = image.size();
                check(archive > 0);
                measure("social_start", 0, 0, [] {});
                for (int sample = -4; sample < 40; ++sample) {
                    ++tick;
                    const auto before = c.usage();
                    measure("social_reserve", sample, 32, [&] {
                        for (U i = 0; i < 32; ++i) {
                            auto r = order(1 + ((sample + 4) * 32 + i) % (n / 10), 2);
                            check(c.schedule(r) == completed);
                        }
                    });
                    check(c.usage().pending == 32 && c.usage().reserved == 32 * per_pair);
                    measure("social_advance10", sample, 64, [&] { check(drain(32) == 32 * (physical ? 12 : 9)); });
                    auto after = c.usage();
                    check(after.receipts == before.receipts + 32 && after.episodes == before.episodes + 32 &&
                          after.pending == 0 && after.reserved == 0 &&
                          after.block == before.block + 32 * 136);
                    const auto who = resident(1 + ((sample + 4) * 32) % (n / 10));
                    if (physical) {
                        measure("capacity", sample, 1, [&] { check(c.capacity(who,who,pf::attention).has_value()); });
                        measure("private", sample, 1, [&] { check(!c.capacity(donor,who,pf::attention)); });
                        measure("absent", sample, 1, [&] { check(!c.capacity(donor,EntityId{UINT64_MAX},pf::attention)); });
                    }
                    measure("social_read", sample, 1, [&] { check(c.social_view(who, who).has_value()); });
                    measure("social_hidden", sample, 1, [&] { check(!c.social_view(donor, who)); });
                    measure("social_missing", sample, 1,
                            [&] { check(!c.social_view(donor, EntityId{UINT64_MAX})); });
                }
                check(held.serialize() == image);
            }
            measure("social_end", 0, 0, [] {});
            if (physical) {
                auto held = c.capture();
                for (int j = -4; j < 40; ++j) {
                    ++tick;
                    measure("schedule_rate", j, 1, [&] {
                        check(c.schedule(pf::effort(donor, ++event, tick, j % 2 ? -1 : 1, 81, 1)) == completed);
                    });
                    measure("change64", j, 1, [&] { check(drain(1) == 1); });
                    check(c.usage().crossing_reserve == 64 * 106);
                    ++tick;
                    measure("cross64", j, 64, [&] {
                        U count = 0;
                        for (;;) {
                            auto result = c.advance(tick);
                            count += result.events;
                            if (!result.more) {
                                check(result.status == completed);
                                break;
                            }
                            check(result.processed && result.status == action_limit);
                        }
                        check(count == 64);
                    });
                    event += 64;
                    check(!c.usage().crossing_reserve);
                    // Independent one-step control. Pure reads and terminal execution are timed apart.
                    measure("scan", j, active, [&] {
                        U sum = 0;
                        for (U i = 1; i <= active; ++i) {
                            auto id = resident(i);
                            auto value = c.condition(id, id, pf::fatigue).value().value;
                            check(value == (i <= 64 && !(j % 2)));
                            sum += value;
                        }
                        check(sum == (j % 2 ? 0 : 64));
                    });
                }
            }
        }
        if (deep) {
            // Preserve the full G2 state and hold the same kind of snapshot as
            // in the shallow series. Reserve each lot before timing its advance.
            const auto prior = c.usage();
            check(prior.owners == 10000 && prior.episodes == 82851 && prior.pending == 0);
            const auto held = c.capture();
            const auto image = held.serialize();
            archive = image.size();
            check(archive > 0);
            measure("deep_start", 0, 0, [] {});
            for (int sample = -4; sample < 40; ++sample) {
                ++tick;
                const auto before = c.usage();
                measure("deep_reserve", sample, 32, [&] {
                    for (U i = 0; i < 32; ++i) {
                        auto r = order(1 + ((sample + 4) * 32 + i) % (n / 10), 2);
                        check(c.schedule(r) == completed);
                    }
                });
                check(c.usage().pending == 32 && c.usage().reserved == 32 * per_pair);
                measure("advance_deep10", sample, 64, [&] { drain(32); });
                const auto after = c.usage();
                check(after.receipts == before.receipts + 32 && after.episodes == before.episodes + 32);
                check(after.pending == 0 && after.reserved == 0 && !c.pending());
            }
            check(c.usage().owners == n && c.usage().episodes == prior.episodes + 44 * 32);
            check(held.serialize() == image);
            archive = save(c).size();
            check(archive > 0);
            measure("deep_end", 0, 0, [] {});
            return 0;
        }
        if (!integrated && n == 1000) {
            for (int j = 0; j < 68; ++j) {
                ++tick;
                auto r = order(951, 3);
                for (U i = 952; i <= 980; ++i)
                    r.lifecycle->recipients.push_back(resident(i));
                check(c.schedule(r) == completed);
                measure("deep", j, 31, [&] { drain(1); });
            }
            growth(100);
        }
        for (int j = -2; j < 40; ++j) {
            auto who = resident(n == 1000 ? 951 : 1);
            measure("recall", j, 1, [&] { check(c.recall(who, who, {}, nullptr, 8).has_value()); });
            psych::memory::Search q;
            q.use = psych::memory::Use::disclosure;
            q.access = psych::memory::Access::shared;
            measure("hidden", j, 1, [&] { check(!c.recall(donor, who, q)); });
            measure("missing", j, 1, [&] { check(!c.recall(donor, EntityId{UINT64_MAX}, q)); });
        }
    }
    const auto write_image = [&](const Campaign &source) {
        return activities ? source.capture().serialize_once() : save(source);
    };
    Bytes image;
    measure("save", 0, 1, [&] {
        image = write_image(c);
        archive = image.size();
    });
    check(archive > 0);
    if (autonomous) {
        auto initiative_catalog = initiative ? initiative_bank_catalog() : initiatives::Catalog{};
        if (expanded) p42::configure(p, initiative_catalog);
        check(n == 1000 || n == 10000 || n == 30000);
        const auto first = tick + 1;
        const auto &cfg = autonomy_config;
        const auto &profile = autonomy_profile;
        if (n != 30000) {
            // Derive windows from the frozen baseline horizon, before sampling.
            auto &catalog = p.autonomy_rules->catalog;
            catalog[0].end = first + 12;
            catalog[1].begin = first + 1;
            catalog[1].end = first + 16;
            catalog[2].begin = first + 3;
            catalog[2].end = first + 20;
            measure("i1_expand", 0, n, [&] {
                check(c.expand_storage(image, cfg, profile, p, branch, report, &trusted) == ok);
            });
        }
        print_digest("source", image);
        Bytes(0).swap(image);

        auto audit_advance = [&](const char* series, int sample, U horizon, const TimelineResult& result) {
            if (contractual)
                std::cerr << "G7_ADV " << series << ' ' << sample << ' ' << horizon << ' ' << c.now() << ' '
                          << result.processed << ' ' << result.decisions << ' ' << result.effects << ' '
                          << result.events << ' ' << unsigned(result.status) << ' ' << result.more << ' '
                          << c.usage().pending << '\n';
        };
        std::array<U, 4> selected{};
        U decisions = 0, effects = 0, events = 0;
        int batch = 0;
        for (const int percent : {10, 25, 50, 100}) {
            ++tick;
            const auto group = n * static_cast<U>(percent) / 100;
            measure("i1_reserve", percent, group, [&] {
                for (U i = 1; i <= group; ++i)
                    check(c.wake(resident(i), c.last_agenda_id() + 1, tick, DecisionTrigger::opportunity) == completed);
            });
            U count = 0;
            for (;;) {
                TimelineResult result;
                measure("i1_advance64", batch, 64, [&] { result = c.advance(tick); },
                    contractual ? &result : nullptr);
                audit_advance("ordinary", batch++, tick, result);
                events += result.events;
                effects += result.effects;
                count += result.decisions;
                if (!result.more) {
                    check(result.status == completed);
                    break;
                }
                check(result.status == action_limit && result.processed == 64);
            }
            check(count >= group);
            decisions += count;
            selected.fill(0);
            for (U i = 1; i <= group; ++i) {
                const auto who = resident(i);
                const auto intent = c.intention(who, who);
                check(intent && intent->key.action > 0 && intent->key.action < selected.size());
                ++selected[intent->key.action];
            }
            std::cerr << "i1 wave " << percent << " actors " << group << " decisions " << count
                      << " selected " << selected[1] << ' ' << selected[2] << ' ' << selected[3] << '\n';
        }
        check(!effects && decisions == events);
        measure("i1_image", 0, n, [&] { image = write_image(c); archive = image.size(); });
        print_digest("intentions", image);
        Bytes(0).swap(image);
        const auto recycle = [&](Bytes& source) {
            if (expanded) {
                source.clear();
                image.swap(source);
            }
        };

        if (organizations) {
            auto &rules = p.organization_rules.emplace();
            rules.version = 1;
            rules.manifest = {'R', '3', 'O', 1};
            rules.affiliation = organizational_affiliation;
            rules.units = {{enterprise, {}, donor}, {operations, enterprise, donor}};
            rules.policy = [](const WorldState &, EntityId, const org::Act &, U) noexcept { return true; };
            for (U i = 1; i <= n; ++i) {
                if (!professional(n, i)) continue;
                auto &position = rules.posts.emplace_back();
                position.id = seat(i);
                position.unit = operations;
                position.candidates.push_back(resident(i));
                if ((i - 1) % activity_wave(n) % 20 == 0) {
                    const auto intent = c.intention(resident(i), resident(i));
                    check(intent.has_value());
                    position.action = intent->key.action;
                    for (U j = 1; j < 20; ++j) position.team_posts.push_back(seat(i + j));
                }
            }
            if (corrective) {
                rules.suitability = [](EntityId, EntityId, const org::CandidateEvidence &file) noexcept {
                    return static_cast<std::int32_t>(file.competence) + 1000;
                };
                rules.training_pass = [](EntityId, EntityId, std::uint32_t, const CommitmentProgress &) noexcept {
                    return true;
                };
                std::vector<org::Post> additional;
                for (U i = 0; i < corrective_cases(n); ++i) {
                    auto &p = additional.emplace_back();
                    p.id = corrective_seat(i);
                    p.unit = operations;
                    p.qualification = skill;
                    p.candidates = {specialist(i, 0), specialist(i, 1), specialist(i, 2)};
                    auto &casework = rules.continuity.emplace_back();
                    casework.post = p.id;
                    casework.supervisor = casework.responsible = donor;
                    casework.instructor = specialist(i, 3);
                    casework.application_action = 4;
                    casework.training_action = 5;
                    casework.minimum_qualified = 3;
                    casework.forecast = 12;
                    casework.application_ticks = 4;
                    casework.correction_ticks = 40;
                    casework.mandatory = casework.critical = true;
                    casework.automatic = i != 0;
                    casework.competence_dimension = 6;
                    if (i == 0) {
                        casework.provisional_qualification = provisional_skill;
                        casework.emergency_supervisor = specialist(i, 3);
                        casework.emergency_ticks = 8;
                        casework.supervised_action = 6;
                    }
                }
                rules.posts.insert(rules.posts.begin(), additional.begin(), additional.end());
            }
            if (expanded) p42::posts(rules, n);
            measure("i3_bind", 0, n, [&] {
                // Keep one caller-owned source buffer through the successive migrations.
                // Allow growth from the measured I1 image to the active agenda.
                if (expanded) image.reserve(archive + archive / 4);
                auto historical = c.capture().serialize_once(expanded ? &image : nullptr);
                check(c.enable_organizations(historical, profile, p, branch, report, cfg.limits, &trusted) == ok);
                recycle(historical);
            });
        }
        if (productive) {
            const auto prior = p;
            p.production_manifest = {'I', '4', 'R', '3', 1};
            auto &recipes = p.autonomy_rules->procedures;
            for (std::size_t i = 0; i < machines.size(); ++i) {
                const auto trial = i < 2 ? production::Trial{energy_stock, 500, 500} : production::Trial{};
                std::vector<product::ai::StageMaterial> lines{{feed_stock, 4, true}, {energy_stock, 3, true},
                    {byproducts, 1, false}};
                if (i != 1) lines.push_back({products, 2, false});
                recipes.push_back(product::automatic(static_cast<std::uint32_t>(7 + i), machines[i], 2,
                    std::move(lines), 8, trial));
            }
            auto &catalog = p.autonomy_rules->catalog;
            product::ai::Rule manual;
            manual.action = 13;
            manual.version = 1;
            manual.begin = training_tick + 30;
            manual.end = training_tick + 45;
            auto remaining = manual;
            remaining.action = 14;
            catalog.insert(catalog.end(), {manual, remaining});
            product::ai::Procedure craft{13, 12, 7, 113, product::ai::Contact::cooperation,
                2, {}, donor, {}, 0, 1, {}, 1};
            product::ai::Stage stage;
            stage.duration = 2;
            stage.kind = 2;
            stage.materials = {{feed_stock, 4, true}, {products, 2, false}};
            craft.stages.push_back(stage);
            stage.duration = 4;
            stage.materials = {{energy_stock, 3, true}, {byproducts, 1, false}};
            craft.stages.push_back(stage);
            auto suffix = craft;
            suffix.action = 14;
            suffix.provenance = 114;
            suffix.stages.erase(suffix.stages.begin());
            recipes.insert(recipes.end(), {craft, suffix});
            if (initiative) initiative_bank_procedures(p);
            if (expanded) {
                std::ranges::sort(p.autonomy_rules->catalog, {}, &product::ai::Rule::action);
                std::ranges::sort(recipes, {}, &product::ai::Procedure::action);
                std::ranges::find(p.autonomy_rules->catalog, p42::meeting, &product::ai::Rule::action)
                    ->remembered_kind = p42::evidence_kind;
                p.autonomy_rules->consent = p42::consent;
            }
            p.memory_rules->partition = [](const AgendaRequest &request, EntityId) noexcept {
                return transfer(request) ? memory::Access::personal : memory::Access{};
            };
            p.body_rules->enroll = [](const AgendaRequest &request, EntityId) noexcept -> body::Key {
                const auto *effect = transfer(request);
                return effect && effect->action_kind == 1;
            };
            p.body_rules->apply = [](const AgendaRecord &event, EntityId who, body::Key, body::Effects &change) noexcept {
                const auto *effect = transfer(event.request);
                if (effect && who == effect->target && effect->action_kind == 2 && effect->magnitude == 1) {
                    change.entries[change.count++] = {1, -40};
                    change.entries[change.count++] = {4, 10, -2};
                }
                return true;
            };
            measure("i4_bind", 0, n, [&] {
                auto historic = c.serialize_once(expanded ? &image : nullptr);
                check(c.enable_production(historic, profile, p, branch, report, cfg.limits,
                    &trusted, nullptr, &prior) == ok);
                recycle(historic);
            });
        }
        if (logistical) {
            p.logistics_rules = freight::Rules{{'I', '5', 'R', '3', 1},
                [](const WorldState &, EntityId actor, EntityId, freight::Access access, U terms, U) noexcept {
                    return actor == donor && (access != freight::Access::loss || terms == 9);
                },
                [](const WorldState &world, EntityId entity) noexcept {
                    const auto value = typed::TypedState::property(world, entity,
                        typed::PropertyId{production::custodian_property});
                    const auto *scalar = value.value ? std::get_if<typed::ScalarValue>(&*value.value) : nullptr;
                    const auto *reference = scalar ? std::get_if<typed::ReferenceValue>(scalar) : nullptr;
                    return reference && reference->entity == donor;
                },
                [](const WorldState &, EntityId actor, const freight::Leg &, U, U) noexcept { return actor == donor; }};
            measure("i5_bind", 0, n, [&] {
                auto historic = c.serialize_once(expanded ? &image : nullptr);
                check(c.enable_logistics(historic, profile, p, branch, report, cfg.limits, &trusted) == ok);
                recycle(historic);
            });
        }
        if (initiative) {
            measure("i6_bind", 0, n, [&] {
                auto historic = c.serialize_once(expanded ? &image : nullptr);
                check(c.enable_initiative(historic, profile, p, initiative_catalog, branch, report, cfg.limits,
                    &trusted) == ok);
                recycle(historic);
            });
        }
        const auto initial_receipts = c.usage().receipts;
        const auto initial_episodes = c.usage().episodes;
        bool initiative_window = false;
        auto run_to = [&](U horizon) {
            for (;;) {
                TimelineResult result;
                measure(initiative_window ? "i6_advance64" : "i2_advance64", batch, 64,
                    [&] { result = c.advance(horizon); }, contractual || initiative_window ? &result : nullptr);
                audit_advance("active", batch++, horizon, result);
                events += result.events;
                effects += result.effects;
                decisions += result.decisions;
                if (!result.more) {
                    check(result.status == completed);
                    break;
                }
                check((result.status == action_limit || result.status == effect_limit) && result.processed);
            }
        };
        if (activities) {
            if (n == 10000) check(initial_episodes == 84259 && c.usage().edges == 41250 &&
                                  c.usage().objectives == 19999 && c.usage().bodies == n);
            AgendaRequest r;
            r.actor = donor;
            r.key = {tick + 1, AgendaClass::autonomous, c.last_agenda_id() + 1};
            auto &op = r.payload.emplace<AgendaCommitmentStep>().operation;
            op.operation = CommitmentOperation::register_resource;
            op.principal = 12;
            op.authority = 7;
            op.provenance = 90;
            op.resource = donor;
            op.quantity = n;
            check(c.schedule(r) == completed);
            run_to(++tick);
            // Shared practical lessons. Each seat needs a current individual
            // choice, consent, a capacity unit and a personal receipt.
            const U wave = activity_wave(n);
            U professional_sessions = 0, fulfilled_seats = 0, replacement_count = 0;
            const auto org_act = [&](EntityId source, const org::Act &operative) {
                const auto id = c.last_agenda_id() + 1;
                const auto status = c.organize(id, tick, source, operative);
                if (status != completed)
                    std::cerr << "organization admission " << id << " tick " << tick << " scope "
                              << operative.scope.value() << " operation " << int(operative.operation)
                              << " status " << int(status) << '\n';
                check(status == completed);
                return id;
            };
            for (U begin = 1; begin <= n; begin += wave) {
                if (organizations) {
                    ++tick;
                    measure("i3_staff", static_cast<int>(begin), professional_participants(n), [&] {
                        for (U i = begin; i < begin + professional_participants(n); ++i) {
                            org_act(donor, {org::Operation::appoint, seat(i), i == 1 ? reserve_holder : resident(i),
                                            {}, 0, 0, 0, {tick, tick + 5}});
                            org_act(donor, {org::Operation::review, seat(i), {}, {}, 0, 0, 0, {tick, tick + 5}});
                        }
                    });
                    run_to(tick);
                    if (begin == 1) {
                        check(c.coverage(donor, seat(1))->on_duty == reserve_holder);
                        org_act(reserve_holder, {org::Operation::absence, operations, reserve_holder, {}, 0, 0,
                            static_cast<U>(org::Absence::unexpected), {tick, tick + 5}});
                        run_to(tick);
                        check(c.coverage(donor, seat(1))->on_duty == resident(1));
                        ++replacement_count;
                    }
                    for (U i = begin; i < begin + professional_participants(n); ++i) {
                        const auto covered = c.coverage(donor, seat(i));
                        check(covered && covered->on_duty == resident(i));
                        ++fulfilled_seats;
                    }
                    if (begin != 1) ++tick;
                    const auto delegation = org_act(donor, {org::Operation::delegate, operations, reserve_holder,
                        {}, 0, 0, static_cast<U>(org::Permission::command), {tick, tick + 4}});
                    for (U i = begin; i < begin + professional_participants(n); i += 20) {
                        const auto &posts = p.organization_rules->posts;
                        const auto position = std::ranges::lower_bound(posts, seat(i), {}, &org::Post::id);
                        check(position != posts.end() && position->id == seat(i));
                        const auto issuer = i == begin && begin != 1 ? reserve_holder : donor;
                        org_act(issuer, {org::Operation::order, seat(i), resident(i), {}, 0,
                            issuer == donor ? 0 : delegation, position->action, {tick, tick + 4}});
                        ++professional_sessions;
                    }
                    run_to(tick);
                }
                for (U i = begin; i < begin + wave; i += 20) {
                    if (organizations && professional(n, i)) continue;
                    std::array<EntityId, 20> group;
                    for (U j = 0; j < group.size(); ++j) group[j] = resident(i + j);
                    measure("i2_admit20", static_cast<int>(i), 20, [&] {
                        const auto status = c.undertake(c.last_agenda_id() + 1, group.front(), group);
                        if (status != completed)
                            std::cerr << "admission " << i << " status " << int(status) << '\n';
                        check(status == completed);
                    });
                }
                run_to(++tick);
                check(c.availability(donor)->reserved == wave);
                if (begin + wave <= n) {
                    tick += 2;
                    run_to(tick);
                    check(c.availability(donor)->reserved == 0);
                }
            }
            if (organizations)
                std::cerr << "I3 sessions " << professional_sessions << " covered seats " << fulfilled_seats
                          << " substitutions " << replacement_count << '\n';
            check(c.usage().pending == wave && c.usage().receipts == initial_receipts + n - wave);
            std::cerr << "I2 pending " << wave << " confirmed " << n - wave << " seats "
                      << c.availability(donor)->reserved << " episodes " << c.usage().episodes << '\n';
        }
        auto persistence_samples = [&](const char *save_phase, const char *restore_phase, const auto& audit) {
        for (int j = -1; j < 30; ++j) {
            if (j >= 0) audit(j, "before");
            const auto close = [](std::FILE *f) { std::fclose(f); };
            std::unique_ptr<std::FILE, decltype(close)> file(metrics::persistence_file(), close);
            check(static_cast<bool>(file));
            measure(save_phase, j, 1, [&] {
                image = corrective ? c.serialize_once(&image) :
                    activities ? c.capture().serialize_once(&image) : save(c);
                archive = image.size();
                check(std::fwrite(image.data(), 1, image.size(), file.get()) == image.size());
                check(!std::fflush(file.get()) && metrics::durable_flush(file.get()));
            });
            // The durable file owns the bytes. Do not retain a redundant
            // output image while independently reading and validating it.
            const auto digest = activities ? HistoryPersistence::hash(image) : ProceduralFingerprint{};
            if (activities) image.clear();
            measure(restore_phase, j, 1, [&] {
                check(!std::fseek(file.get(), 0, SEEK_SET));
                Bytes independent(0);
                auto &from_disk = activities ? image : independent;
                from_disk.resize(archive);
                check(std::fread(from_disk.data(), 1, from_disk.size(), file.get()) == from_disk.size());
                const auto restored = initiative ?
                    c.restore_initiative(from_disk, profile, p, initiative_catalog, branch, cfg.limits, &trusted) :
                    c.restore(from_disk, profile, p, branch, cfg.limits, &trusted);
                check(restored == ok);
            });
            if (activities) {
                image = corrective ? c.serialize_once(&image) : c.capture().serialize_once(&image);
                check(HistoryPersistence::hash(image) == digest);
            } else check(save(c) == image);
            if (j >= 0) audit(j, "after");
        }
        };
        if (!storage_probe)
            persistence_samples("i1_durable", "i1_restore", [](int, const char*) {});
        if (!activities) Bytes(0).swap(image);
        if (activities) {
            run_to(std::max(first + 20, tick + 4));
            check(c.usage().receipts == initial_receipts + n && c.usage().episodes == initial_episodes + n);
            check(c.availability(donor)->available() == n);
            for (U i = 1; i <= n; ++i) {
                const auto actor = resident(i);
                const auto result = c.activity(actor, actor);
                check(result && result->state == CommitmentState::completed && result->confirmed_ticks == 2);
                const auto row = c.inspect(donor, actor);
                check(row && row->values[0].event == result->checkpoint &&
                      row->values[5].event == result->checkpoint && row->values[5].effective() == 8);
            }
            if (corrective) {
                const auto baseline_decisions = decisions;
                const auto setup = c.now() + 1;
                const auto schedule = [&](U due, EntityId who, org::Act act) {
                    const auto id = c.last_agenda_id() + 1;
                    check(c.organize(id, due, who, act) == completed);
                    return id;
                };
                const auto certify = [&](EntityId person, U credential) {
                    const auto work = c.activity(person, person);
                    check(work && work->state == CommitmentState::completed);
                    const auto evaluated = schedule(setup, donor, {org::Operation::assess, operations, person,
                                                                   {}, work->checkpoint, 0, 6, {}});
                    schedule(setup, donor, {org::Operation::certify, operations, person,
                                           {}, evaluated, 0, credential, {}});
                };
                for (U i = 0; i < corrective_cases(n); ++i) {
                    certify(specialist(i, 0), skill);
                    if (i == 0) {
                        certify(specialist(i, 1), provisional_skill);
                        certify(specialist(i, 3), skill);
                    }
                    schedule(setup, donor, {org::Operation::appoint, corrective_seat(i), specialist(i, 0),
                        {}, 0, 0, 0, {setup, training_tick + 80}});
                    schedule(setup, donor, {org::Operation::review, corrective_seat(i), {}, {},
                        0, 0, 0, {setup, training_tick + 80}});
                    schedule(training_tick, donor, {org::Operation::audit_staff, corrective_seat(i)});
                }
                schedule(training_tick + 1, specialist(0, 0), {org::Operation::absence, operations,
                    specialist(0, 0), {}, 0, 0, static_cast<U>(org::Absence::unexpected),
                    {training_tick + 1, training_tick + 16}});
                std::array<U, machines.size() + 1> requests{};
                if (productive) {
                    for (std::size_t i = 0; i < machines.size(); ++i) {
                        AgendaRequest registration;
                        registration.key = {setup, AgendaClass::autonomous, c.last_agenda_id() + 1};
                        registration.actor = donor;
                        auto &op = registration.payload.emplace<AgendaCommitmentStep>().operation;
                        op.operation = CommitmentOperation::register_resource;
                        op.principal = 12;
                        op.authority = 7;
                        op.provenance = 90;
                        op.resource = machines[i];
                        op.quantity = 1;
                        check(c.schedule(registration) == completed);
                        requests[i] = schedule(training_tick + 5, donor,
                            {org::Operation::request_production, operations, i == 1 ? byproducts : products,
                             machines[i], 0, 0, 7 + i, {training_tick + 5, training_tick + 26}});
                    }
                    requests.back() = schedule(training_tick + 5, donor,
                        {org::Operation::request_production, operations, products, machines.front(),
                         0, 0, 7, {training_tick + 5, training_tick + 26}});
                }
                struct FreightSample { U demand{}, shipment{}, loaded{}, partial{}, lost{}, final{}; };
                std::vector<FreightSample> logistics_groups(logistical ? freight_groups(n) : 0);
                const auto freight_act = [&](U at, const freight::Act &act) {
                    const auto id = c.last_agenda_id() + 1;
                    check(c.provision(id, at, donor, act) == completed);
                    return id;
                };
                for (U i = 0; i < logistics_groups.size(); ++i) {
                    auto &group = logistics_groups[i];
                    freight::Act need;
                    need.operation = freight::Operation::need;
                    need.scope = enterprise;
                    need.account = freight_account(n, i, 1);
                    need.quantity = 8;
                    need.terms = 1;
                    group.demand = freight_act(training_tick + 2, need);
                    freight::Act ship;
                    ship.operation = freight::Operation::reserve;
                    ship.scope = enterprise;
                    ship.root = group.demand;
                    ship.peer = donor;
                    ship.terms = 1;
                    ship.expires = training_tick + 10;
                    ship.lines = {{freight_account(n, i, 0), need.account, freight_account(n, i, 2), 6}};
                    ship.route = {{enterprise, operations, 14}};
                    group.shipment = freight_act(training_tick + 3, ship);
                    freight::Act load;
                    load.operation = freight::Operation::load;
                    load.root = load.previous = group.shipment;
                    group.loaded = freight_act(training_tick + 5, load);
                }
                const U initiative_first = c.last_agenda_id() + 1;
                if (initiative) {
                    AgendaRequest tool;
                    tool.actor = donor;
                    tool.key = {setup, AgendaClass::autonomous, c.last_agenda_id() + 1};
                    auto &allocation = tool.payload.emplace<AgendaCommitmentStep>().operation;
                    allocation.operation = CommitmentOperation::register_resource;
                    allocation.principal = 12;
                    allocation.authority = 7;
                    allocation.provenance = 90;
                    allocation.resource = initiative_tool;
                    allocation.quantity = initiative_bank_groups(n);
                    check(c.schedule(tool) == completed);
                    for (U group = 0; group < initiative_bank_groups(n); ++group) {
                        const auto role = group % 10;
                        const auto owner = initiative_owner(group), peer = initiative_peer(group);
                        const auto at = role == 0 ? training_tick + 2 : role == 2 || role == 4 ?
                            training_tick : training_tick - 4;
                        auto stimulus = personal_fixture::gift(c.last_agenda_id() + 1, at, 2, peer, false);
                        stimulus.lifecycle.emplace().recipients = {owner};
                        stimulus.actor = owner;
                        auto &effect = std::get<AgendaTransfer>(stimulus.payload);
                        effect.source = owner;
                        effect.read_dependency = initiative_scope(group);
                        check(c.schedule(stimulus) == completed);
                    }
                }
                constexpr std::array<std::uint8_t, 4> historic_manifest{'P', '4', '2', 'S'};
                const auto manifest = expanded ? p42::manifest : historic_manifest;
                U cut{};
                const auto enable18 = [&] {
                    cut = c.last_agenda_id();
                    measure("i7_probe_enable18", 0, n, [&] {
                        auto source = c.serialize_once(&image);
                        const auto status = c.enable_adaptation(source, profile, p, initiative_catalog,
                            branch, manifest, report, cfg.limits, &trusted);
                        std::cerr << "I7_PROBE TIME18 " << static_cast<int>(status) << ' ' << cut << '\n';
                        recycle(source);
                        check(status == ok);
                    });
                };
                std::vector<p42::Scenario> cases;
                U case_start{};
                if (expanded) {
                    enable18();
                    case_start = c.last_agenda_id() + 1;
                    measure("p42_admit", 0, n / 100, [&] { cases = p42::populate(c, n, congested); });
                }
                std::vector<U> initiative_projects(initiative ? initiative_bank_groups(n) : 0);
                initiative_window = initiative;
                if (initiative) {
                    run_to(training_tick);
                    run_to(training_tick + 3);
                    run_to(training_tick + 4);
                    run_to(training_tick + 5);
                }
                run_to(training_tick + 6);
                for (U group = 0; group < initiative_projects.size(); ++group) {
                    const auto owner = initiative_owner(group);
                    for (auto id = initiative_first; id <= c.last_agenda_id(); ++id)
                        if (c.project(owner, id)) {
                            check(!initiative_projects[group]);
                            initiative_projects[group] = id;
                        }
                    const auto project = c.project(owner, initiative_projects[group]);
                    check(project && project->state < initiatives::ProjectState::achieved);
                    if (group % 10 == 0) check(project->state == initiatives::ProjectState::planning);
                    if (group % 10 == 2) check(project->state == initiatives::ProjectState::waiting_for_response);
                    const auto work = c.activity(owner, owner);
                    if (group % 10 >= 7 || group % 10 == 1)
                        check(work && work->state == CommitmentState::active);
                    std::cerr << "I6 active " << group << ' ' << project->id << ' '
                              << static_cast<unsigned>(project->state) << ' ' << (work ? work->checkpoint : 0) << '\n';
                }
                if (initiative) check(c.availability(initiative_tool)->reserved == initiative_bank_groups(n) / 10);
                if (productive) {
                    const auto feed = c.stock(donor, feed_stock);
                    check(feed && feed->remaining == 500 && feed->reserved == machines.size() * 4);
                }
                check(c.coverage(donor, corrective_seat(0))->on_duty == specialist(0, 1));
                const auto active_case = c.staffing_report(donor, corrective_seat(1));
                check(active_case && active_case->call);
                const auto coursework = c.training_record(donor, active_case->call, specialist(1, 1));
                check(coursework && coursework->procedure && coursework->outcome == org::CourseOutcome::pending);
                for (U i = 0; i < logistics_groups.size(); ++i) {
                    const auto &group = logistics_groups[i];
                    const auto status = c.logistics_progress(donor, group.shipment);
                    const auto demand = c.logistics_progress(donor, group.demand);
                    check(status && status->state == freight::State::moving && status->cargo == std::vector<U>{6} &&
                          status->latest == group.loaded && demand && demand->outstanding == 8);
                    check(c.stock(donor, freight_account(n, i, 0))->remaining == 4 &&
                          c.stock(donor, freight_account(n, i, 1))->remaining == 0);
                    std::cerr << "I5 active " << i << ' ' << group.demand << ' ' << group.shipment << ' ' << group.loaded
                              << " 10 4 6 0 8\n";
                }
                const auto audit_active = [&](int sample, const char* side) {
                    if (!initiative) return;
                    namespace wire = corerpg::detail::i6;
                    const auto& ledger = corerpg::psych::InitiativeEvidence::timeline(c);
                    struct Pending { U search{}, offer{}, response{}, hypothesis{}, trial{}; };
                    std::array<Pending, 100> pending{};
                    const auto end = c.last_agenda_id();
                    for (auto id = initiative_first; id <= end; ++id) {
                        const auto* record = ledger.find(id);
                        if (!record) continue;
                        U project{};
                        if (const auto* row = wire::get<wire::Search>(record)) project = row->project;
                        if (const auto* row = wire::get<wire::Proposal>(record)) project = row->project;
                        if (const auto* row = wire::get<wire::Response>(record)) project = row->project;
                        if (const auto* row = wire::get<wire::Hypothesis>(record)) project = row->project;
                        U trial{};
                        if (const auto* step = std::get_if<AgendaCommitmentStep>(&record->request.payload);
                            step && record->receipt.state == TimedState::pending && step->batch() &&
                            step->batch()->trial.measurement.is_valid()) {
                            const auto* commitment = ledger.find(step->operation.commitment);
                            check(commitment);
                            for (const auto& edge : commitment->request.causes) {
                                const auto work = wire::work(ledger, ledger.find(edge.id));
                                if (const auto* plan = wire::get<wire::Plan>(work.plan); plan && work.hypothesis) {
                                    project = plan->project;
                                    trial = id;
                                    break;
                                }
                            }
                        }
                        if (!project) continue;
                        const auto group = std::ranges::find(initiative_projects, project);
                        if (group == initiative_projects.end()) continue;
                        auto& row = pending[static_cast<std::size_t>(group - initiative_projects.begin())];
                        if (wire::get<wire::Search>(record) && record->receipt.state == TimedState::pending)
                            row.search = id;
                        if (wire::get<wire::Proposal>(record) && record->receipt.state != TimedState::rejected)
                            row.offer = id;
                        if (const auto* response = wire::get<wire::Response>(record);
                            response && response->proposal == row.offer && record->receipt.state == TimedState::accepted &&
                            record->request.actor != ledger.find(project)->request.actor) row.response = id;
                        if (wire::get<wire::Hypothesis>(record) && record->receipt.state == TimedState::accepted)
                            row.hypothesis = id;
                        if (trial) row.trial = trial;
                    }
                    for (U group = 0; group < initiative_projects.size(); ++group) {
                        const auto id = initiative_projects[group];
                        const auto actor = initiative_owner(group);
                        const auto project = c.project(actor, id);
                        const auto* opening = wire::get<wire::Open>(ledger.find(id));
                        check(project && project->state < initiatives::ProjectState::achieved && opening);
                        const auto* cause = ledger.find(opening->episode);
                        check(cause && cause->request.actor == actor && cause->receipt.state == TimedState::accepted);
                        const auto& waits = pending[group];
                        const auto activity = c.activity(actor, actor);
                        const bool committed = activity && activity->state == CommitmentState::active;
                        U held{};
                        if (committed) {
                            check(activity->continuation && ledger.find(activity->continuation));
                            for (const auto id : std::span{activity->reservations}.first(activity->held)) {
                                const auto* reservation = ledger.reservation(id);
                                if (reservation && reservation->state == ReservationState::held) held = id;
                            }
                        }
                        const auto awaiting = waits.response ? 0 : waits.offer;
                        check(waits.search || awaiting || committed);
                        if (group % 10 == 0) check(waits.search && !committed);
                        if (group % 10 == 2) check(awaiting && !committed);
                        if (group % 10 == 1) check(committed && held);
                        if (group % 10 >= 7) check(committed && waits.trial && waits.hypothesis);
                        std::cerr << "I6_PAIR " << sample << ' ' << side << ' ' << group << ' ' << id << ' '
                                  << opening->episode << ' ' << static_cast<unsigned>(project->state) << ' '
                                  << waits.search << ' ' << awaiting << ' ' << (committed ? activity->continuation : 0)
                                  << ' ' << held << ' ' << waits.hypothesis << ' ' << waits.trial << '\n';
                    }
                    const auto training = c.training_record(donor, active_case->call, specialist(1, 1));
                    check(training && training->procedure && training->outcome == org::CourseOutcome::pending);
                    const auto feed = c.stock(donor, feed_stock);
                    check(feed && feed->remaining == 500 && feed->reserved == machines.size() * 4);
                    U moving{};
                    for (const auto& group : logistics_groups) {
                        const auto shipment = c.logistics_progress(donor, group.shipment);
                        const auto demand = c.logistics_progress(donor, group.demand);
                        check(shipment && shipment->state == freight::State::moving && shipment->latest == group.loaded &&
                            shipment->cargo.size() == 1 && shipment->cargo.front() == 6 &&
                            demand && demand->outstanding == 8);
                        ++moving;
                    }
                    std::cerr << "I6_CONCURRENT " << sample << ' ' << side << ' ' << active_case->call << ' '
                              << training->procedure << ' ' << feed->reserved << ' ' << moving << ' '
                              << c.usage().pending << '\n';
                };
                std::shared_ptr<const bonds::Seal> seal;
                const auto bond_settings = [&] {
                    return bonds::Config{profile, p, initiative_catalog, branch, manifest, cut, cfg.limits, &trusted};
                };
                const auto bond_pairs = [&](const char* series, bool active) {
                    const auto settings = bond_settings();
                    const auto close = [](std::FILE* file) { std::fclose(file); };
                    for (int sample = -1; sample < 30; ++sample) {
                        if (active && sample >= 0) {
                            audit_active(sample, "before");
                            p42::trace(c, cases, case_start, "before", sample);
                        }
                        std::unique_ptr<std::FILE, decltype(close)> file(metrics::persistence_file(), close);
                        check(static_cast<bool>(file));
                        measure(active ? "g7_active_save" : "g7_ordinary_save", sample, 1, [&] {
                            image = c.serialize_once(&image);
                            archive = image.size();
                            check(archive && std::fwrite(image.data(), 1, archive, file.get()) == archive);
                            check(!std::fflush(file.get()) && metrics::durable_flush(file.get()));
                        });
                        if (sample == 0) print_digest(active ? "g7_active" : "g7_ordinary", image);
                        Snapshot snapshot;
                        if (active && sample == 1)
                            measure("g7_retained_capture", sample, n, [&] { snapshot = c.capture(); });
                        image.clear();
                        measure(active ? "g7_active_restore" : "g7_ordinary_restore", sample, 1, [&] {
                            check(!std::fseek(file.get(), 0, SEEK_SET));
                            image.resize(archive);
                            check(std::fread(image.data(), 1, archive, file.get()) == archive);
                            check(BondRoot::restore_bonds(c, image, settings, seal) == ok);
                        });
                        measure("g7_exact_comparison", sample, n, [&] {
                            if (active && sample == 1) {
                                image = Snapshot(snapshot).serialize_once(&image);
                                p42::compare_archive(file.get(), image, archive);
                            }
                            image = c.serialize_once(&image);
                            p42::compare_archive(file.get(), image, archive);
                        });
                        if (active && sample >= 0) {
                            audit_active(sample, "after");
                            p42::trace(c, cases, case_start, "after", sample);
                        }
                        std::cerr << "G7_PAIR " << series << ' ' << sample << ' ' << c.now() << ' ' << archive
                                  << ' ' << c.usage().pending << " exact\n";
                        if (active && sample == 1) {
                            snapshot = Snapshot{};
                            measure("p42_bad_restore", 0, 1, [&] {
                                const auto truncated = std::span{image}.first(image.size() - 1);
                                const auto status = BondRoot::restore_bonds(c, truncated, settings, seal);
                                std::cerr << "P42_C08 truncated " << static_cast<int>(status) << '\n';
                                check(status != ok);
                            });
                            measure("p42_verify_rollback", 0, 1, [&] {
                                image = c.serialize_once(&image);
                                p42::compare_archive(file.get(), image, archive);
                            });
                        }
                    }
                };
                if (storage_probe) {
                    const auto held = c.usage();
                    if (!contractual) audit_active(0, "before");
                    if (!expanded) enable18();
                    const std::array modes{bonds::Mode{RelationKind{51}, 1, expanded ? p42::meeting : 24, 1}};
                    const auto settings = bond_settings();
                    const auto authority = std::make_shared<StorageProbeAuthority>(n, expanded);
                    measure("i7_probe_enable19", 0, n, [&] {
                        auto source = c.serialize_once(&image);
                        const auto status = BondRoot::activate(c, source, settings, modes, authority, 1, seal);
                        std::cerr << "I7_PROBE TIME19 " << static_cast<int>(status) << '\n';
                        recycle(source);
                        check(status == ok);
                    });
                    check(seal && seal->members.size() == n);
                    if (congested) {
                        p42::verify_saturation(c, case_start);
                        return 0;
                    }
                    if (expanded) p42::trace(c, cases, case_start, "frontier", -1);
                    if (contractual) {
                        bond_pairs("active", true);
                        check(c.now() == training_tick + 6 && c.usage().pending == held.pending &&
                              c.usage().episodes == held.episodes);
                        Bytes{}.swap(image);
                    } else {
                        const auto close = [](std::FILE* file) { std::fclose(file); };
                        std::unique_ptr<std::FILE, decltype(close)> file(metrics::persistence_file(), close);
                        check(static_cast<bool>(file));
                        measure("i7_probe_durable19", 0, 1, [&] {
                            image = c.serialize_once(&image);
                            archive = image.size();
                            check(archive && std::fwrite(image.data(), 1, archive, file.get()) == archive);
                            check(!std::fflush(file.get()) && metrics::durable_flush(file.get()));
                        });
                        const auto digest = HistoryPersistence::hash(image);
                        Snapshot snapshot;
                        image.clear();
                        for (int sample = 0; sample < 2; ++sample) {
                            if (sample == 1)
                                measure("i7_probe_capture19", 0, n, [&] { snapshot = c.capture(); });
                            if (expanded) p42::trace(c, cases, case_start, "before", sample);
                            measure("i7_probe_restore19", sample, 1, [&] {
                                check(!std::fseek(file.get(), 0, SEEK_SET));
                                image.resize(archive);
                                check(std::fread(image.data(), 1, archive, file.get()) == archive);
                                const auto status = BondRoot::restore_bonds(c, image, settings, seal);
                                std::cerr << "I7_PROBE RESTORE19 " << sample << ' ' << static_cast<int>(status) << '\n';
                                check(status == ok);
                            });
                            if (expanded) p42::trace(c, cases, case_start, "after", sample);
                            image.clear();
                        }
                        measure("i7_probe_compare19", 0, n, [&] {
                            if (expanded) {
                                // Compare both complete encodings against the same immutable
                                // archive. Keep the live root and retained snapshot throughout.
                                image = Snapshot(snapshot).serialize_once(&image);
                                p42::compare_archive(file.get(), image, archive);
                            }
                            image = c.serialize_once(&image);
                            if (expanded) p42::compare_archive(file.get(), image, archive);
                            else check(HistoryPersistence::hash(snapshot.serialize()) == digest);
                            check(HistoryPersistence::hash(image) == digest);
                            print_digest("i7_probe_restored", image);
                        });
                        check(c.now() == training_tick + 6 && c.usage().pending == held.pending &&
                              c.usage().episodes == held.episodes);
                        audit_active(0, "after");
                        if (expanded) {
                            snapshot = Snapshot{};
                            measure("p42_bad_restore", 0, 1, [&] {
                                const auto truncated = std::span{image}.first(image.size() - 1);
                                const auto status = BondRoot::restore_bonds(c, truncated, settings, seal);
                                std::cerr << "P42_C08 truncated " << static_cast<int>(status) << '\n';
                                check(status != ok);
                            });
                            measure("p42_verify_rollback", 0, 1, [&] {
                                image = c.serialize_once(&image);
                                check(HistoryPersistence::hash(image) == digest);
                            });
                            if (partitions)
                                return p42::partitions(image, settings, seal, cases, case_start, observe) ? 0 : 1;
                            Bytes{}.swap(image);
                            for (U offset : {8, 10, 12, 16, 22, 38, 55, 120}) {
                                run_to(training_tick + offset);
                                p42::trace(c, cases, case_start, "drain", static_cast<int>(offset));
                            }
                        }
                        return 0;
                    }
                }
                if (!contractual) persistence_samples("i3b_durable", "i3b_restore", audit_active);
                constexpr std::array<U, 8> p42_cuts{8, 10, 12, 16, 22, 38, 55, 120};
                std::size_t next_cut = 0;
                const auto continue_to = [&](U at) {
                    if (contractual) {
                        while (next_cut < p42_cuts.size() && training_tick + p42_cuts[next_cut] <= at) {
                            const auto offset = p42_cuts[next_cut++];
                            run_to(training_tick + offset);
                            p42::trace(c, cases, case_start, "drain", static_cast<int>(offset));
                            if (training_tick + offset == at) return;
                        }
                    }
                    run_to(at);
                };
                if (initiative) {
                    continue_to(training_tick + 12);
                    continue_to(training_tick + 21);
                }
                continue_to(training_tick + 28);
                for (U i = 0; i < logistics_groups.size(); ++i) {
                    auto &group = logistics_groups[i];
                    const auto status = c.logistics_progress(donor, group.shipment);
                    check(status && status->state == freight::State::arrived);
                    freight::Act action;
                    action.operation = freight::Operation::receive;
                    action.root = group.shipment;
                    action.previous = status->latest;
                    action.lines = {{freight_account(n, i, 2), freight_account(n, i, 1), {}, 4}};
                    group.partial = freight_act(training_tick + 29, action);
                    action.operation = freight::Operation::loss;
                    action.previous = group.partial;
                    action.terms = 9;
                    action.lines.front() = {freight_account(n, i, 2), {}, {}, 1};
                    group.lost = freight_act(training_tick + 30, action);
                    action.operation = freight::Operation::receive;
                    action.previous = group.lost;
                    action.terms = 0;
                    action.lines.front().destination = freight_account(n, i, 1);
                    group.final = freight_act(training_tick + 31, action);
                }
                if (productive) {
                    const std::array stock_ids{feed_stock, energy_stock, products, byproducts};
                    std::array<U, 4> balance{500, 500, 0, 0};
                    std::array<U, 2> reviews{};
                    for (std::size_t i = 0; i < machines.size(); ++i) {
                        const auto job = c.organizational_work(donor, requests[i]);
                        check(job && job->state == CommitmentState::completed);
                        const auto receipt = c.material_receipt(donor, job->checkpoint);
                        check(receipt && receipt->receipt.state == TimedState::accepted);
                        report_material(job->checkpoint, *receipt);
                        for (const auto &line : receipt->batch.movements) {
                            if (line.when != production::Outcome::ordinary &&
                                static_cast<U>(line.when) != receipt->receipt.intervention) continue;
                            const auto index = std::ranges::find(stock_ids, line.stock) - stock_ids.begin();
                            if (line.reservation) balance.at(index) -= line.quantity;
                            else balance.at(index) += line.quantity;
                        }
                        if (i < reviews.size())
                            reviews[i] = schedule(training_tick + 29, donor,
                                {org::Operation::review_experiment, operations, {}, {}, job->checkpoint});
                    }
                    check(c.organizational_work(donor, requests.back())->state == CommitmentState::expired);
                    check(balance == std::array<U, 4>{476, 482, 10, 6});
                    for (std::size_t i = 0; i < stock_ids.size(); ++i) {
                        const auto stock = c.stock(donor, stock_ids[i]);
                        check(stock && stock->reserved == 0 && stock->remaining == balance[i]);
                    }
                    continue_to(training_tick + 29);
                    check(c.experiment_result(donor, reviews[0]) == production::Outcome::favorable);
                    check(c.experiment_result(donor, reviews[1]) == production::Outcome::unfavorable);
                    std::cerr << "I4 demand 7 completed 6 deferred 1 trials 2 balance 476 482 10 6\n";
                    const std::array crew{resident(n - 1), resident(n)};
                    const auto work = [&](U at, std::uint32_t method, U cause = 0) {
                        for (const auto person : crew)
                            check(c.wake(person, c.last_agenda_id() + 1, at, DecisionTrigger::opportunity,
                                cause, method) == completed);
                        continue_to(at);
                        check(c.undertake(c.last_agenda_id() + 1, crew.front(), crew) == completed);
                    };
                    work(training_tick + 30, 13);
                    continue_to(training_tick + 33);
                    const auto prefix = c.activity(crew.front(), crew.front());
                    check(prefix && prefix->cursor == 1 && c.stock(donor, feed_stock)->remaining == 472);
                    report_material(prefix->checkpoint, *c.material_receipt(donor, prefix->checkpoint));
                    check(c.withdraw(c.last_agenda_id() + 1, crew.front()) == completed);
                    continue_to(training_tick + 34);
                    check(c.activity(crew.front(), crew.front())->state == CommitmentState::cancelled &&
                        c.stock(donor, energy_stock)->reserved == 0);
                    work(training_tick + 37, 14, prefix->checkpoint);
                    continue_to(training_tick + 43);
                    const auto closed = c.activity(crew.front(), crew.front());
                    check(closed && closed->state == CommitmentState::completed &&
                        c.stock(donor, feed_stock)->remaining == 472 &&
                        c.stock(donor, energy_stock)->remaining == 479 && c.stock(donor, products)->remaining == 12 &&
                        c.stock(donor, byproducts)->remaining == 7);
                    report_material(closed->checkpoint, *c.material_receipt(donor, closed->checkpoint));
                    std::cerr << "I4 manual 2 workers, interrupted prefix and suffix, balance 472 479 12 7\n";
                }
                for (U i = 0; i < logistics_groups.size(); ++i) {
                    const auto &group = logistics_groups[i];
                    const auto shipment = c.logistics_progress(donor, group.shipment);
                    const auto demand = c.logistics_progress(donor, group.demand);
                    for (auto event : {group.partial, group.lost, group.final})
                        check(c.logistics_result(donor, event) == TimedState::accepted);
                    check(shipment && shipment->state == freight::State::closed && shipment->cargo == std::vector<U>{0} &&
                          demand && demand->outstanding == 3);
                    const auto source = c.stock(donor, freight_account(n, i, 0));
                    const auto destination = c.stock(donor, freight_account(n, i, 1));
                    check(source && source->remaining == 4 && destination && destination->remaining == 5);
                    std::cerr << "I5 closed " << i << ' ' << group.partial << ' ' << group.lost << ' ' << group.final
                              << ' ' << source->remaining << " 0 " << destination->remaining << " 1 " << demand->outstanding << '\n';
                }
                check(c.coverage(donor, corrective_seat(0))->on_duty == specialist(0, 0));
                U completed_courses = 0, volunteer = 0, mandatory = 0;
                for (U i = 1; i < corrective_cases(n); ++i) {
                    const auto result = c.staffing_report(donor, corrective_seat(i));
                    check(result && result->qualified == 3 && result->closure);
                    const auto notice = c.course_notice(donor, result->call);
                    check(notice && notice->passed == 2 && !notice->failed);
                    ++completed_courses;
                    const auto first_training = c.training_record(donor, result->call, specialist(i, 1));
                    const auto second_training = c.training_record(donor, result->call, specialist(i, 2));
                    const auto voluntary = first_training->mode == org::SelectionMode::voluntary;
                    const auto designated = second_training->mode == org::SelectionMode::mandatory;
                    volunteer += voluntary;
                    mandatory += designated;
                    if (n == 30000)
                        std::cerr << "R5 course " << i << ' ' << result->call << ' ' << notice->applicants
                                  << ' ' << notice->selected << ' ' << notice->passed << ' '
                                  << static_cast<unsigned>(first_training->mode) << ' '
                                  << static_cast<unsigned>(second_training->mode) << '\n';
                }
                check(volunteer == completed_courses && mandatory == completed_courses);
                std::cerr << "I3B audits " << corrective_cases(n) << " courses " << completed_courses
                          << " voluntary " << volunteer << " mandatory " << mandatory
                          << " extraordinary 1 baseline decisions " << baseline_decisions << '\n';
                if (initiative) {
                    for (U boundary : {55, 70, 85, 100, 120})
                        continue_to(training_tick + boundary);
                    for (U group = 0; group < initiative_projects.size(); ++group) {
                        const auto owner = initiative_owner(group);
                        const auto project = c.project(owner, initiative_projects[group]);
                        const auto role = group % 10;
                        check(project && project->state == (role == 4 ?
                            initiatives::ProjectState::rejected : initiatives::ProjectState::achieved));
                        if (role >= 7) {
                            const auto work = c.activity(owner, owner);
                            check(work && work->state == CommitmentState::completed);
                            const auto trial = c.material_receipt(owner, work->checkpoint);
                            const std::array outcomes{production::Outcome::unfavorable,
                                production::Outcome::inconclusive, production::Outcome::favorable};
                            check(trial && trial->receipt.intervention == static_cast<U>(outcomes[role - 7]));
                            std::cerr << "I6_TRIAL " << group << ' ' << work->checkpoint << ' '
                                      << trial->receipt.intervention << ' ' << trial->batch.movements.front().quantity << '\n';
                        }
                        std::cerr << "I6 closed " << group << ' ' << project->id << ' '
                                  << static_cast<unsigned>(project->state) << ' '
                                  << static_cast<unsigned>(project->completed) << '\n';
                    }
                    check(c.stock(donor, initiative_input)->remaining == 2 * initiative_bank_groups(n) + 10 - 6 * (initiative_bank_groups(n) / 10));
                }
                if (contractual) {
                    check(next_cut == p42_cuts.size() && !c.usage().pending);
                    bond_pairs("ordinary", false);
                }
            }
            measure("i2_final", 0, n, [&] {
                const auto final_image = corrective ? c.serialize_once(&image) : c.capture().serialize_once(&image);
                check(!final_image.empty());
                archive = final_image.size();
                print_digest("drained", final_image);
            });
            std::cerr << (organizations ? "I3 decisions " : "I2 decisions ") << decisions << " sessions " << n / 20
                      << " participants credited " << n << " effects " << effects << " events " << events << '\n';
            return 0;
        }
        const auto frontier = first + 20;
        for (;;) {
            TimelineResult result;
            measure("i1_boundary64", batch++, 64, [&] { result = c.advance(frontier); });
            decisions += result.decisions;
            check(!result.effects);
            if (!result.more) {
                check(result.status == completed);
                break;
            }
            check(result.status == action_limit && result.processed > 0);
        }
        for (U i = 1; i <= n; ++i)
            check(c.intention(resident(i), resident(i)).has_value() == (n == 30000));
        print_digest("drained", write_image(c));
        std::cerr << "i1 total decisions " << decisions << " last agenda " << c.last_agenda_id() << '\n';
        return 0;
    }
    if (preflight) {
        check(n == 1000 || n == 10000);
        Campaign expanded;
        AgendaConfig cfg;
        cfg.storage = ArchiveStorage::autonomy;
        cfg.entry_bytes = 64ULL * 1024 * 1024;
        cfg.limits.max_bytes = 256ULL * 1024 * 1024;
        auto profile = s;
        profile.save_budget.storage = cfg.storage;
        profile.save_budget.limits = cfg.limits;
        Migration migration;
        measure("preflight_expand", 0, n, [&] {
            check(expanded.expand_storage(image, cfg, profile, p, branch, migration, &trusted) == ok);
        });
        const auto prior = expanded.usage();
        check(prior.episodes == c.usage().episodes && prior.bodies == n);
        ++tick;
        for (U i = 1; i <= n; ++i)
            check(expanded.schedule(order(i, 2)) == completed);
        auto charged = expanded.usage();
        check(charged.pending == n && charged.reserved == n * per_pair);
        const auto reserved = save(expanded);
        Campaign reloaded;
        check(reloaded.restore(reserved, profile, p, branch, cfg.limits, &trusted) == ok);
        check(save(reloaded) == reserved);
        check(reloaded.usage().reserved == charged.reserved);
        print_digest("source", image);
        print_digest("preflight", reserved);
        std::cerr << "preflight owners " << prior.owners << " episodes " << prior.episodes
                  << " edges " << prior.edges << " objectives " << prior.objectives << " bodies " << prior.bodies
                  << " pending " << charged.pending << " typed_charge "
                  << charged.typed_core + 8 + charged.block + charged.reserved
                  << " agenda_charge " << charged.agenda_charge << " root_charge " << charged.root_charge << '\n';
        return 0;
    }
    for (int j = -1; j < 30; ++j) {
        Snapshot held;
        measure("capture", j, 1, [&] { held = c.capture(); });
        measure("serialize", j, 1, [&] { image = held.serialize(); });
        const auto close = [](std::FILE* file) { std::fclose(file); };
        std::unique_ptr<std::FILE, decltype(close)> handle(metrics::persistence_file(), close);
        auto* file = handle.get();
        check(file);
        if (integrated)
            measure("write", j, 1, [&] {
                check(std::fwrite(image.data(), 1, image.size(), file) == image.size());
                check(!std::fflush(file));
            });
        if (integrated)
            measure("fsync", j, 1, [&] { check(metrics::durable_flush(file)); });
        else
            measure("fsync", j, 1, [&] {
                check(std::fwrite(image.data(), 1, image.size(), file) == image.size());
                check(!std::fflush(file) && metrics::durable_flush(file));
            });
        Bytes loaded;
        measure("readback", j, 1, [&] {
            check(std::fseek(file, 0, SEEK_SET) == 0);
            loaded.resize(image.size());
            check(std::fread(loaded.data(), 1, loaded.size(), file) == loaded.size());
        });
        check(std::fclose(handle.release()) == 0);
        measure("restore", j, c.usage().receipts,
                [&] { check(c.restore(loaded, s, p, branch, {}, &trusted) == ok); });
        check(loaded == image && save(c) == image);
    }
    {
        psych::detail::Root candidate;
        auto block = candidate.decode(image, s, {}, &trusted, nullptr);
        for (int j = -1; j < 30; ++j) {
            measure("prefix", j, c.usage().receipts,
                    [&] { check(candidate.rebuild(p, branch, block)->owners == n); });
        }
    }
    ++tick;
    measure("pressure", 0, 1, [&] {
        while (true) {
            auto status = c.schedule(order(1 + event % n, 2));
            if (status == limit_exceeded)
                break;
            check(status == completed);
        }
    });
    check(c.usage().reserved == per_pair * c.usage().pending);
    Bytes full;
    measure("save_full", 0, 1, [&] {
        full = save(c);
        archive = full.size();
    });
    --event; // retry the first unadmitted ID
    const auto rejected = order(1, 2);
    auto pressure = c.pressure(rejected);
    check(pressure && pressure->quota == Quota::typed_bytes && pressure->requested == per_pair &&
          pressure->used + pressure->reserved + pressure->requested > pressure->limit);
    check(c.schedule(rejected) == limit_exceeded && save(c) == full);
    check(c.restore(full, s, p, branch, {}, &trusted) == ok && save(c) == full);
    if (integrated) {
        print_digest("persisted", image);
        print_digest("pressure", full);
        return 0;
    }
    WorldState w;
    RandomStreams rng{0};
    Timeline t;
    check(CampaignPersistence::load_typed(v7, w, rng, t, s, trusted) == ok);
    event = 0;
    archive = v7.size();
    for (int j = -4; j < 40; ++j) {
        ++tick;
        for (U i = 0; i < 64; ++i)
            check(t.schedule(w, order(1 + (i * 97) % n, 2)) == completed);
        measure("v7_64_origins", j, 64,
                [&] { check(t.advance(w, rng, tick, AgendaWorkBudget{}, authorize).processed == 64); });
    }
}
