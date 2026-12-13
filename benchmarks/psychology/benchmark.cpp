#include "../../src/psychology_internal.hpp"
#include "../../tests/fixtures/memory_fixture.hpp"
#include <chrono>
#include <cstdio>
#include <ctime>
#include <iostream>
#include <malloc.h>
#include <sys/resource.h>
#include <unistd.h>

using namespace personal_fixture;
namespace {
U allocations{}, requested{};
U rss() {
    rusage data{};
    getrusage(RUSAGE_SELF, &data);
    return static_cast<U>(data.ru_maxrss);
}
U retained() {
    auto m = mallinfo2();
    return m.uordblks + m.hblkhd;
}
U live() {
    std::ifstream in("/proc/self/statm");
    U pages, resident;
    in >> pages >> resident;
    return resident * static_cast<U>(sysconf(_SC_PAGESIZE)) / 1024;
}
void check(bool b) {
    if (!b)
        throw std::runtime_error("benchmark invariant");
}
constexpr auto ok = CampaignArchiveStatus::success;
using enum TimelineStatus;
using Clock = std::chrono::steady_clock;
EntityId resident(U i) { return EntityId{1 + i * 101}; }
Bytes base(U n, const typed::Profile &profile, admission_fixture::Fixture &f) {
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

int main(int argc, char **argv) {
    const bool deep = argc == 3 && std::string_view(argv[2]) == "memory-deep";
    const bool episodic = deep || (argc == 3 && std::string_view(argv[2]) == "memory");
    if (argc != 2 && !episodic)
        return 1;
    auto n = std::stoull(argv[1]);
    if (deep && n != 10000)
        return 1;
    const auto initial = live();
    auto s = schema(true);
    admission_fixture::Fixture f;
    auto trusted = f.trusted();
    const auto v7 = base(n, s, f);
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
            if (transfer(in.terminal.request)->action_kind == 3)
                return true;
            if (!propose(in, q))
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
                return transfer(in.terminal.request)->action_kind == 3 || propose(in, q);
            };
        p.memory_rules = memory_fixture::remembered().memory_rules;
        p.memory_rules->manifest = {'B'};
        p.descriptor.rules_manifest.push_back('B');
        p.descriptor.kinds.push_back(3);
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
    const U per_pair = episodic ? 2270 : 2159;
    Campaign c;
    Migration report;
    check(c.migrate(v7, s, p, branch, report, {}, &trusted) == ok);
    std::cout << "n,phase,sample,units,ns,cpu_ns,allocations,requested,retained,rss_kib,peak_kib,initial_kib,"
                 "owners,receipts,slots,pending,reserved,typed_core,origins,block,agenda_charge,root_charge,"
                 "streams,archive";
    if (episodic)
        std::cout << ",entities,profiled_with_memory,episodes,beliefs,independent_roots,memory_pending";
    std::cout << '\n';
    U archive = v7.size();
    auto measure = [&](const char *phase, int sample, U units, auto fn) {
        const auto start = Clock::now();
        const auto cpu = std::clock();
        const auto a = allocations, b = requested;
        fn();
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
        const auto proc = (std::clock() - cpu) * 1000000000ULL / CLOCKS_PER_SEC;
        const auto count = allocations - a, total = requested - b;
        auto u = c.usage();
        std::cout << n << ',' << phase << ',' << sample << ',' << units << ',' << elapsed << ',' << proc
                  << ',' << count << ',' << total << ',' << retained() << ',' << live() << ',' << rss() << ','
                  << initial << ',' << u.owners << ',' << u.receipts << ',' << u.reserved_owners << ','
                  << u.pending << ',' << u.reserved << ',' << u.typed_core << ',' << u.origins << ','
                  << u.block << ',' << u.agenda_charge << ',' << u.root_charge << ',' << u.streams << ','
                  << archive;
        if (episodic)
            std::cout << ',' << resident(n).value() + 32 << ',' << u.memory_owners << ',' << u.episodes
                      << ',' << u.beliefs << ',' << u.roots << ',' << u.memory_pending;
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
        check(c.usage().reserved == per_pair * size);
        measure("enroll", static_cast<int>(i / cohort) - 2, size, [&] { drain(size); });
    }
    check(c.usage().owners == n);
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
        const int warmup = n == 30000 && percent == 10 ? 54 : 4;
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
            auto data = candidate.decode(bytes, s, {}, &trusted, nullptr);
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
                check(c.schedule(r) == completed);
                measure("audience", round, 1 + r.lifecycle->recipients.size(), [&] { drain(1); });
            }
            if (round == 7 || round == rounds)
                growth(round);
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
        if (n == 1000) {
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
    Bytes image;
    measure("save", 0, 1, [&] {
        image = save(c);
        archive = image.size();
    });
    check(archive > 0);
    for (int j = -1; j < 30; ++j) {
        Snapshot held;
        measure("capture", j, 1, [&] { held = c.capture(); });
        measure("serialize", j, 1, [&] { image = held.serialize(); });
        auto file = std::tmpfile();
        check(file);
        measure("fsync", j, 1, [&] {
            check(std::fwrite(image.data(), 1, image.size(), file) == image.size());
            check(!std::fflush(file) && !fsync(fileno(file)));
        });
        Bytes loaded;
        measure("readback", j, 1, [&] {
            std::rewind(file);
            loaded.resize(image.size());
            check(std::fread(loaded.data(), 1, loaded.size(), file) == loaded.size());
        });
        std::fclose(file);
        measure("restore", j, c.usage().receipts,
                [&] { check(c.restore(loaded, s, p, branch, {}, &trusted) == ok); });
        check(save(c) == image);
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
