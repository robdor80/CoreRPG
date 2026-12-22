// Additional Linux diagnostic. Build against the functional target's own
// library and use only files emitted by RecoveryProcess.write.
#include "fixtures/social_recovery.hpp"
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <new>
#include <sys/resource.h>

namespace {
std::size_t fail_after = SIZE_MAX, live{}, peak{}, requested{};
struct alignas(std::max_align_t) Header { std::size_t size; };
}

void* operator new(std::size_t bytes) {
    if (fail_after != SIZE_MAX && fail_after-- == 0) throw std::bad_alloc{};
    if (bytes > SIZE_MAX - sizeof(Header)) throw std::bad_alloc{};
    auto* p = static_cast<Header*>(std::malloc(sizeof(Header) + bytes));
    if (!p) throw std::bad_alloc{};
    p->size = bytes;
    live += bytes;
    peak = std::max(peak, live);
    requested += bytes;
    return p + 1;
}
void operator delete(void* p) noexcept {
    if (p) {
        auto* header = static_cast<Header*>(p) - 1;
        live -= header->size;
        std::free(header);
    }
}
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }

namespace {
using namespace social_recovery;
using Path = std::filesystem::path;
Bytes read_bytes(const Path& file) {
    std::ifstream input(file, std::ios::binary);
    if (!input) throw std::runtime_error(file.string());
    return Bytes(std::istreambuf_iterator<char>{input}, {});
}
void verify(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
void sweep(const Path& dir, unsigned run) {
    const auto policy = run <= 1 ? community() : run == 5 ? study_policy(true) : run == 6 ? project_policy() :
        workshop_policy(run == 2 ? Case::after : run == 3 ? Case::shift : Case::uncovered);
    const auto catalog = run <= 1 ? invitation() : run == 5 ? study_catalog() : two_sessions();
    const auto profile = inventory_profile();
    const auto limits = config().limits;
    const auto boundary = run <= 1 || run == 6 ? 0u : run == 3 || run == 4 ? 4u : 1u;
    const auto reopen = [&](Campaign& c, const Bytes& image) {
        verify(c.restore_adaptation(image, profile, policy, catalog, branch, pack, boundary, limits) == ok, "restore");
    };
    const auto final = read_bytes(dir / "control");
    unsigned n{}, deferred{};
    std::ifstream counts(dir / "counts");
    verify(bool(counts >> n >> deferred) && n > 0, "counts");
    for (unsigned k = 0; k < n + deferred; ++k) {
        const auto key = k < n ? std::to_string(k) : "ack" + std::to_string(k - n);
        const auto prefix = read_bytes(dir / key);
        for (std::size_t cut = 0;; ++cut) {
            Campaign c;
            reopen(c, prefix);
            const auto held = c.capture();
            peak = live;
            const auto before = live;
            requested = 0;
            fail_after = cut;
            const auto r = c.advance(51, {1, 64, 1, 1});
            const bool hit = fail_after == SIZE_MAX;
            fail_after = SIZE_MAX;
            const auto total = requested;
            const auto extra = peak - before;
            try {
                verify(r.status == completed || r.status == action_limit || r.status == event_limit ||
                    (hit && r.status == allocation_failure), "status");
                verify(held.serialize() == prefix, "retained image");
                const auto after = c.serialize_once();
                reopen(c, after);
                verify(c.serialize_once() == after, "reexport");
                until(c, 51, 7);
                verify(c.serialize_once() == final, "convergence");
            } catch (...) {
                std::cerr << "run=" << run << " prefix=" << key << " cut=" << cut << " status=" << int(r.status) << '\n';
                throw;
            }
            if (!hit) {
                std::cout << run << ',' << key << ',' << cut << ',' << total << ',' << extra << '\n';
                break;
            }
        }
    }
}

void registry() {
    auto p = cooperative();
    Campaign c;
    prepare(c, p, 2, true, 2, true);
    for (auto actor : {learner, helper})
        queue(c, 4, reporter, {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1});
    until(c, 4);
    for (U tick = 5; tick < 37; ++tick) {
        const auto claim = queue(c, tick, learner, {Op::declare_relationship, workshop_unit, helper, {}, 0, 0, 1});
        queue(c, tick, helper, {Op::consent, workshop_unit, {}, {}, claim, 0, 1});
        until(c, tick);
        const auto document = queue(c, tick, reporter, {Op::register_relationship, workshop_unit, {}, {}, claim});
        const auto before = live;
        peak = live;
        requested = 0;
        until(c, tick);
        const auto gross = requested;
        const auto high = peak - before;
        const auto delta = static_cast<long long>(live) - static_cast<long long>(before);
        verify(c.registration(learner, document).has_value(), "registration");
        std::cout << tick - 4 << ',' << gross << ',' << high << ',' << delta << '\n';
        queue(c, tick, helper, {Op::end_registration, workshop_unit, {}, {}, document});
        until(c, tick);
        verify(c.registration(learner, document)->ended == tick, "end");
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    try {
        if (std::string_view{argv[1]} == "registry") {
            std::cout << "registration,requested_bytes,peak_extra_bytes,live_delta_bytes\n";
            registry();
        } else {
            std::cout << "scenario,prefix,cuts,requested_bytes,peak_extra_bytes\n";
            for (unsigned run = 0; run < 7; ++run) sweep(Path{argv[1]} / std::to_string(run), run);
        }
        rusage stats{};
        if (!getrusage(RUSAGE_SELF, &stats)) std::cerr << "maxrss_kib=" << stats.ru_maxrss << '\n';
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
}
