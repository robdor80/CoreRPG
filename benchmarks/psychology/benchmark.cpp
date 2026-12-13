#include "../../src/psychology_internal.hpp"
#include "../../tests/fixtures/psychology_fixture.hpp"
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
    if (argc != 2)
        return 1;
    auto n = std::stoull(argv[1]);
    const auto initial = live();
    auto s = schema(true);
    admission_fixture::Fixture f;
    auto trusted = f.trusted();
    const auto v7 = base(n, s, f);
    auto p = policy();
    Campaign c;
    Migration report;
    check(c.migrate(v7, s, p, branch, report, {}, &trusted) == ok);
    std::cout << "n,phase,sample,units,ns,cpu_ns,allocations,requested,retained,rss_kib,peak_kib,initial_kib,"
                 "owners,receipts,slots,pending,reserved,typed_core,origins,block,agenda_charge,root_charge,"
                 "streams,archive\n";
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
                  << archive << '\n';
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
    for (U i = 0; i < n; i += 64) {
        ++tick;
        U size = std::min<U>(64, n - i);
        measure("schedule", static_cast<int>(i / 64) - 2, size, [&] {
            for (U j = 1; j <= size; ++j)
                check(c.schedule(order(i + j, 1)) == completed);
        });
        check(c.usage().reserved == 2159 * size);
        measure("enroll", static_cast<int>(i / 64) - 2, size, [&] { drain(size); });
    }
    check(c.usage().owners == n);
    for (int j = -4; j < 40; ++j) {
        ++tick;
        measure("idle", j, 1, [&] { drain(0); });
        measure("read", j, 64, [&] {
            for (U k = 1; k <= 64; ++k) {
                auto who = resident(1 + (k * 97) % n);
                check(c.query(who, who, Purpose::self).has_value());
            }
        });
    }
    for (unsigned percent : {1U, 10U}) {
        auto retained_snapshot = c.capture();
        for (int j = -4; j < 40; ++j) {
            ++tick;
            for (U i = 0; i < 32; ++i)
                check(c.schedule(order(1 + ((j + 4) * 32 + i) % (n * percent / 100), 2)) == completed);
            const auto prior = c.usage().receipts;
            measure(percent == 1 ? "advance1" : "advance10", j, 64, [&] { drain(32); });
            check(c.usage().receipts == prior + 32);
        }
        check(!retained_snapshot.serialize().empty());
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
    Bytes image;
    measure("save", 0, 1, [&] {
        image = save(c);
        archive = image.size();
    });
    check(archive > 0);
    for (int j = -1; j < (n == 10000 ? 30 : 3); ++j) {
        Snapshot held;
        measure("capture", j, 1, [&] { held = c.capture(); });
        measure("serialize", j, 1, [&] { image = held.serialize(); });
        auto file = std::tmpfile();
        check(file);
        measure("fsync", j, 1, [&] {
            check(std::fwrite(image.data(), 1, image.size(), file) == image.size());
            check(!std::fflush(file) && !fsync(fileno(file)));
        });
        std::fclose(file);
        measure("restore", j, c.usage().receipts,
                [&] { check(c.restore(image, s, p, branch, {}, &trusted) == ok); });
        check(save(c) == image);
    }
    {
        psych::detail::Root candidate;
        auto block = candidate.decode(image, s, {}, &trusted, nullptr);
        for (int j = -1; j < (n == 10000 ? 30 : 3); ++j) {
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
    check(c.usage().reserved == 2159 * c.usage().pending);
    Bytes full;
    measure("save_full", 0, 1, [&] {
        full = save(c);
        archive = full.size();
    });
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
