// Linux-only diagnostic. The same allocation probe as the I7-B sweep.
#include "campaign_publication.hpp"
#include "fixtures/bonds.hpp"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <new>
#include <sys/resource.h>

namespace {
std::size_t fail_after = SIZE_MAX, live{}, peak{};
struct alignas(std::max_align_t) Header {
    std::size_t size;
};
} // namespace
void* operator new(std::size_t bytes) {
    if (fail_after != SIZE_MAX && fail_after-- == 0)
        throw std::bad_alloc{};
    if (bytes > SIZE_MAX - sizeof(Header))
        throw std::bad_alloc{};
    auto* p = static_cast<Header*>(std::malloc(sizeof(Header) + bytes));
    if (!p)
        throw std::bad_alloc{};
    p->size = bytes;
    live += bytes;
    peak = std::max(peak, live);
    return p + 1;
}
void operator delete(void* p) noexcept {
    if (p) {
        auto* header = static_cast<Header*>(p) - 1;
        live -= header->size;
        std::free(header);
    }
}
void operator delete(void* p, std::size_t) noexcept {
    ::operator delete(p);
}
void* operator new[](std::size_t n) {
    return ::operator new(n);
}
void operator delete[](void* p) noexcept {
    ::operator delete(p);
}
void operator delete[](void* p, std::size_t) noexcept {
    ::operator delete(p);
}

namespace {
using namespace bond_fixture;
using File = std::filesystem::path;
using Pub = corerpg::psych::detail::CampaignPublication;
void check(bool valid, const char* message) {
    if (!valid)
        throw std::runtime_error(message);
}
Bytes load(const File& file) {
    std::ifstream in(file, std::ios::binary);
    check(in.good(), "read generation");
    return Bytes(std::istreambuf_iterator<char>{in}, {});
}
bool save(const File& file, const Bytes& bytes) {
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    out.close();
    return bool(out);
}
enum class Fault { full, corrupt, rename_error, interrupted, ack_lost, none };
struct Store {
    File root;
    Fault fault;
    Bytes current() const {
        return load(root / "CURRENT");
    }
    Bytes staged() const {
        return load(root / "candidate");
    }
    bool stage(Bytes image) {
        if (fault == Fault::full)
            return save("/dev/full", image);
        if (fault == Fault::corrupt)
            image.back() ^= 1;
        return save(root / "candidate", image);
    }
    bool replace(HistoryHash old, HistoryHash next) {
        check(HistoryPersistence::hash(current()) == old &&
                  HistoryPersistence::hash(staged()) == next,
              "identity");
        if (fault == Fault::interrupted)
            return false;
        std::error_code ec;
        std::filesystem::rename(
            root / "candidate",
            fault == Fault::rename_error ? root / "directory" : root / "CURRENT", ec);
        if (fault == Fault::rename_error)
            check(bool(ec), "replacement unexpectedly succeeded");
        if (fault == Fault::ack_lost)
            throw std::runtime_error("ack lost");
        return !ec;
    }
};
using Clock = std::chrono::steady_clock;
long long micros(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
}
struct Timing {
    long long recover{}, publish{};
};
Timing matrix(const File& dir, Fixture& f, const Bytes& old, const Bytes& next) {
    Timing timings;
    using enum Fault;
    const auto restore = [&](Campaign& c, const Bytes& bytes) {
        if (HistoryPersistence::hash(bytes) == f.seal->migration.source) {
            return c.restore_adaptation(bytes, f.profile, f.p, f.catalog, branch, pack, f.cut,
                                        config().limits);
        }
        return f.restore(c, bytes);
    };
    for (auto fault : {full, corrupt, rename_error, interrupted, ack_lost, none}) {
        Store storage{dir, fault};
        check(save(dir / "CURRENT", old), "stage previous");
        Pub publication{HistoryPersistence::hash(old)};
        auto start = Clock::now();
        check(publication.recover(storage, restore), "recover old");
        if (fault == none)
            timings.recover = micros(start);
        check(publication.dispatch(
                  [&](Campaign& c) { check(restore(c, next) == ok, "prepare next"); }),
              "dispatch");
        if (fault == none) {
            // Interrupt an actual writer allocation before it can touch CURRENT.
            bool failed = false;
            fail_after = 0;
            try {
                failed = publication.publish(storage, restore) == Pub::Result::preparation_failed;
            } catch (const std::bad_alloc&) {
                failed = true;
            }
            const auto hit = fail_after == SIZE_MAX;
            fail_after = SIZE_MAX;
            check(hit && failed && publication.writable() && storage.current() == old,
                  "publication allocation");
            auto limited = f.settings();
            limited.limits.max_bytes = next.size() - 1;
            const auto quota = [&](Campaign& c, const Bytes& bytes) {
                return Engine::restore_bonds(c, bytes, limited, f.seal);
            };
            check(publication.publish(storage, quota) == Pub::Result::preparation_failed &&
                      publication.writable() && storage.current() == old,
                  "verification quota");
        }
        try {
            start = Clock::now();
            const auto code = publication.publish(storage, restore);
            if (fault == none)
                timings.publish = micros(start);
            check(fault != ack_lost && code == (fault == none      ? Pub::Result::confirmed
                                                : fault <= corrupt ? Pub::Result::preparation_failed
                                                                   : Pub::Result::uncertain),
                  "publish");
        } catch (const std::runtime_error& e) {
            check(fault == ack_lost && std::string_view(e.what()) == "ack lost", "unrelated error");
        }
        check(storage.current() == (fault >= ack_lost ? next : old), "torn generation");
        if (fault >= rename_error && fault <= ack_lost) {
            check(!publication.dispatch([](Campaign&) {}) &&
                      publication.publish(storage, restore) == Pub::Result::blocked,
                  "fence");
            const auto expected = storage.current();
            check(save(dir / "CURRENT", Bytes{1, 2}) && !publication.recover(storage, restore),
                  "false generation");
            check(save(dir / "CURRENT", expected) && publication.recover(storage, restore),
                  "resolve");
            check(publication.dispatch(
                      [&](Campaign& c) { check(c.serialize_once() == expected, "wrong writer"); }),
                  "new writer");
        }
    }
    return timings;
}

void prefixes(const File& out, unsigned run) {
    const auto dir = out / "recovery" / std::to_string(run);
    using namespace social_recovery;
    const bool personal = run <= 1 || run >= 7;
    Fixture f;
    f.p = run == 9   ? bond_fixture::unavailable()
          : run == 8 ? household()
          : personal ? community()
          : run == 5 ? study_policy(true)
          : run == 6 ? project_policy()
                     : workshop_policy(run == 2   ? Case::after
                                       : run == 3 ? Case::shift
                                                  : Case::uncovered);
    f.catalog = run == 8   ? obligations()
                : personal ? invitation()
                : run == 5 ? study_catalog()
                           : two_sessions();
    f.cut = personal || run == 6 ? 0u : run == 3 || run == 4 ? 4u : 1u;
    f.authority->community = true;
    Campaign trusted;
    check(f.activate(trusted, load(dir / "source")) == ok &&
              trusted.serialize_once() == load(dir / "0"),
          "trusted prefix");
    unsigned n{}, deferred{};
    std::ifstream counts(dir / "counts");
    check(bool(counts >> n >> deferred) && n > 0, "counts");
    U horizon = run == 8 ? 182 : run == 7 ? 98 : 51;
    const auto final = load(dir / "control");
    unsigned ack{};
    for (unsigned k = 0; k < n; ++k) {
        auto image = load(dir / std::to_string(k));
        const auto next = k + 1 < n ? load(dir / std::to_string(k + 1)) : final;
        Campaign base;
        check(f.restore(base, image) == ok, "restore");
        const bool owed = bool(base.pending());
        for (unsigned phase = 0; phase <= unsigned(owed); ++phase) {
            const auto key = phase ? "ack" + std::to_string(ack - 1) : std::to_string(k);
            const auto expected =
                owed && !phase ? load(dir / ("ack" + std::to_string(ack++))) : next;
            const auto timing = matrix(out / "disk", f, image, expected);
            for (std::size_t cut = 0;; ++cut) {
                Campaign c;
                check(f.restore(c, image) == ok, "prefix");
                const auto retained = c.capture();
                auto delivery = c.pending();
                const auto before = live;
                peak = live;
                auto start = Clock::now();
                fail_after = cut;
                const auto status = owed && !phase ? c.receive(*delivery, c.revision(), true).status
                                                   : c.advance(horizon, {1, 64, 1, 1}).status;
                const bool hit = fail_after == SIZE_MAX;
                fail_after = SIZE_MAX;
                const auto duration = micros(start);
                const auto extra = peak - before;
                try {
                    check(status == completed || status == action_limit || status == event_limit ||
                              (hit && status == allocation_failure),
                          "status");
                    check(retained.serialize() == image, "retained");
                    const auto after = c.serialize_once();
                    check(after == expected || (status == allocation_failure && after == image),
                          "incorrect step");
                    check(f.restore(c, after) == ok && c.serialize_once() == after, "reopen");
                    until(c, horizon, 7);
                    check(c.serialize_once() == final, "convergence");
                } catch (...) {
                    std::cerr << "run=" << run << " prefix=" << key << " cut=" << cut
                              << " status=" << int(status) << '\n';
                    throw;
                }
                if (!hit) {
                    std::cout << "prefix," << run << ',' << key << ',' << cut << ',' << extra << ","
                              << duration << "," << timing.recover << "," << timing.publish
                              << ",8\n";
                    break;
                }
            }
            image = expected;
        }
    }
    check(ack == deferred, "deferred");
}
void sweep(const File& dir, bool include_prefixes) {
    Fixture f;
    Campaign trusted;
    check(f.activate(trusted, load(dir / "pending")) == ok, "activate");
    auto prior = load(dir / "frames" / "multi-0");
    auto next = load(dir / "frames" / "multi-1");
    Campaign base;
    check(f.restore(base, prior) == ok, "before");
    until(base, 15);
    prior = base.serialize_once();
    const auto fact = std::make_shared<const b::Vital>(f.authority->facts.at(102).second);
    for (auto mode : {0, 1}) {
        std::size_t high{};
        for (std::size_t n = 0;; ++n) {
            Campaign c;
            check(f.restore(c, prior) == ok, "setup");
            const auto retained = c.capture();
            const auto start = live;
            peak = live;
            bool success = false, hit = false;
            fail_after = n;
            if (mode == 0) {
                const auto status = issue(c, 7, fact).status;
                hit = fail_after == SIZE_MAX;
                fail_after = SIZE_MAX;
                check(status == completed || status == allocation_failure, "fact status");
                success = status == completed;
            } else {
                const auto status = f.restore(c, next);
                hit = fail_after == SIZE_MAX;
                fail_after = SIZE_MAX;
                check(status == ok || status == CampaignArchiveStatus::allocation_failure,
                      "restore status");
                success = status == ok;
            }
            high = std::max(high, peak - start);
            check(retained.serialize() == prior && c.serialize_once() == (success ? next : prior),
                  "partial edit");
            if (!hit) {
                check(success, "missing progress");
                std::cout << "alloc," << mode << ',' << n << ',' << high << "\n";
                break;
            }
            if (!success)
                check(issue(c, 7, fact).status == completed && c.serialize_once() == next, "retry");
        }
    }
    std::filesystem::create_directories(dir / "disk" / "directory");
    matrix(dir / "disk", f, load(dir / "pending"), trusted.serialize_once());
    std::cout << "C08,activation,8\n";
    matrix(dir / "disk", f, prior, next);
    std::cout << "C08,multi,8\n";
    for (auto item : {std::pair{"live", "legacy"}, std::pair{"unlinked", "unlinked"},
                      std::pair{"pending", "pending"}, std::pair{"pending", "reversible"},
                      std::pair{"pending", "inactive"}, std::pair{"live", "voluntary"},
                      std::pair{"registered", "historical"}, std::pair{"free", "registered"},
                      std::pair{"registered", "admin"}, std::pair{"pending", "single"},
                      std::pair{"pending", "all"}, std::pair{"live", "other"}}) {
        Fixture cases;
        Campaign root;
        check(cases.activate(root, load(dir / item.first)) == ok, "source");
        auto file = [&](unsigned i) {
            return dir / "frames" / (std::string(item.second) + "-" + std::to_string(i));
        };
        for (unsigned i = 1; std::filesystem::exists(file(i)); ++i) {
            matrix(dir / "disk", cases, load(file(i - 1)), load(file(i)));
            std::cout << "C08," << item.second << '-' << i << ",8\n";
        }
    }
    if (include_prefixes)
        for (unsigned run = 0; run < 11; ++run)
            prefixes(dir, run);
    rusage data{};
    getrusage(RUSAGE_SELF, &data);
    std::cout << "maxrss_KiB,process," << data.ru_maxrss << "\n";
}
} // namespace
int main(int argc, char** argv) {
    if (argc == 3 && std::string_view(argv[2]) == "--responses-only") {
        std::filesystem::create_directories(File{argv[1]} / "disk" / "directory");
        for (unsigned run : {9u, 10u})
            prefixes(argv[1], run);
        return 0;
    }
    if (argc != 2 && !(argc == 3 && std::string_view(argv[2]) == "--h1-only"))
        return 1;
    sweep(argv[1], argc == 2);
}
