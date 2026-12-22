#include "fixtures/continuity_fixture.hpp"
#include "fixtures/social_recovery.hpp"
#include "fixtures/physiology/pack.hpp"
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <new>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>
#endif
namespace {
thread_local std::size_t remaining = SIZE_MAX;
thread_local bool failed = false;
const char *current_operation = "setup";
std::size_t cut{};
#ifdef _WIN32
void* failure_frames[32];
unsigned failure_depth{};

void report_allocation_stack() noexcept {
    const auto process = GetCurrentProcess();
    SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
    if (!failure_depth || !SymInitialize(process, nullptr, TRUE)) return;
    for (unsigned i = 0; i < failure_depth; ++i) {
        const auto address = reinterpret_cast<DWORD64>(failure_frames[i]);
        alignas(SYMBOL_INFO) char storage[sizeof(SYMBOL_INFO) + 1024]{};
        auto* symbol = reinterpret_cast<SYMBOL_INFO*>(storage);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 1024;
        const auto named = SymFromAddr(process, address, nullptr, symbol);
        IMAGEHLP_LINE64 line{sizeof(IMAGEHLP_LINE64)};
        DWORD offset{};
        if (SymGetLineFromAddr64(process, address, &offset, &line))
            std::fprintf(stderr, "  %s at %s:%lu\n", named ? symbol->Name : "?", line.FileName, line.LineNumber);
        else
            std::fprintf(stderr, "  %s (%p)\n", named ? symbol->Name : "?", failure_frames[i]);
    }
    SymCleanup(process);
}
#endif
} // namespace
void *operator new(std::size_t bytes) {
    if (remaining != SIZE_MAX && remaining-- == 0) {
#ifdef _WIN32
        failure_depth = CaptureStackBackTrace(0, 32, failure_frames, nullptr);
#endif
        failed = true;
        throw std::bad_alloc{};
    }
    if (auto p = std::malloc(bytes ? bytes : 1))
        return p;
    throw std::bad_alloc{};
}
void *operator new[](std::size_t n) { return ::operator new(n); }
void *operator new(std::size_t n, const std::nothrow_t &) noexcept {
    try {
        return ::operator new(n);
    } catch (...) {
        return nullptr;
    }
}
void *operator new[](std::size_t n, const std::nothrow_t &) noexcept {
    return ::operator new(n, std::nothrow);
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { std::free(p); }
void operator delete(void *p, const std::nothrow_t &) noexcept { std::free(p); }
void operator delete[](void *p, const std::nothrow_t &) noexcept { std::free(p); }
using namespace personal_fixture;
int main(int argc, char **argv) {
    std::set_terminate([] {
        std::fprintf(stderr, "terminate in %s at allocation %zu\n", current_operation, cut);
#ifdef _WIN32
        report_allocation_stack();
#endif
        // Preserve the failing operation and fail the test without an interactive
        // Debug CRT abort dialog on unattended Windows runners.
        std::fflush(stderr);
        std::_Exit(EXIT_FAILURE);
    });
    if (argc == 2 && std::string_view(argv[1]) == "recovery") {
        namespace sr = social_recovery;
        const auto policy = sr::community();
        const auto spec = sr::invitation();
        const auto profile = sr::inventory_profile();
        const auto limits = sr::config().limits;
        const auto restore = [&](Campaign& c, const Bytes& image) {
            return c.restore_adaptation(image, profile, policy, spec, branch, sr::pack, 0, limits);
        };
        Campaign source;
        if (!sr::begin(source, policy, false, spec)) return 101;
        sr::until(source, 2);
        if (source.advance(3, {1, 64, 1, 0}).status != TimelineStatus::action_limit || !source.pending())
            return 102;
        const auto pending = source.serialize_once();
        if (!source.receive(*source.pending(), source.revision(), true).receipt) return 103;
        const auto owed = source.serialize_once();
        sr::until(source, 42);
        const auto expected = source.serialize_once();
        for (unsigned mode = 0; mode < 3; ++mode) {
            current_operation = mode == 0 ? "TIME18 restore" : mode == 1 ? "credit and ACK" : "pending ACK";
            for (std::size_t n = 0;; ++n) {
                Campaign c;
                const auto& initial = mode == 0 ? expected : mode == 1 ? pending : owed;
                if (restore(c, initial) != sr::ok) return 104;
                const auto held = c.capture();
                failed = false;
                cut = n;
                if (!mode) {
                    remaining = n;
                    const auto status = restore(c, owed);
                    remaining = SIZE_MAX;
                    if (status != sr::ok && status != CampaignArchiveStatus::allocation_failure) {
                        std::cerr << "restore cut " << n << " status " << int(status) << '\n';
                        return 105;
                    }
                    if (c.serialize_once() != (status == sr::ok ? owed : expected)) return 106;
                    if (!failed && status != sr::ok) return 107;
                } else {
                    const auto delivery = c.pending();
                    if (!delivery) return 108;
                    remaining = n;
                    const auto r = c.receive(*delivery, c.revision());
                    remaining = SIZE_MAX;
                    if (r.status != TimelineStatus::allocation_failure &&
                        r.status != (mode == 1 ? TimelineStatus::completed : TimelineStatus::no_change)) return 109;
                    const auto prefix = c.serialize_once();
                    if (r.status == TimelineStatus::allocation_failure &&
                        (!failed || !c.pending() || prefix != (r.receipt ? owed : initial))) return 110;
                    if (restore(c, prefix) != sr::ok) return 111;
                }
                if (held.serialize() != initial) return 112;
                sr::until(c, 42);
                if (c.serialize_once() != expected) {
                    std::cerr << current_operation << " divergence at cut " << n << '\n';
                    return 113;
                }
                if (!failed) {
                    std::cout << current_operation << " " << n << " allocation cuts\n";
                    break;
                }
            }
        }
        return 0;
    }
    if (argc == 2 && std::string_view(argv[1]) == "adaptation") {
        namespace fixture = adaptation_fixture;
        for (auto scenario : {fixture::Case::after, fixture::Case::shift}) {
            const bool shift = scenario == fixture::Case::shift;
            const auto policy = fixture::workshop_policy(scenario);
            const auto catalog = fixture::two_sessions();
            const auto profile = fixture::inventory_profile();
            const auto limits = fixture::config().limits;
            const auto restore = [&](Campaign& campaign, const Bytes& image) {
                return campaign.restore_adaptation(image, profile, policy, catalog, branch,
                    fixture::pack, shift ? 4 : 1, limits);
            };
            Campaign source;
            if (!fixture::start(source, policy, scenario)) return 91;
            fixture::until(source, shift ? 7 : 6);
            const auto snapshot = source.serialize_once();
            const auto horizon = shift ? 11u : 14u;
            fixture::until(source, horizon);
            const auto expected = source.serialize_once();
            for (std::size_t n = 0;; ++n) {
                Campaign world;
                if (restore(world, snapshot) != fixture::ok) return 92;
                const auto held = world.capture();
                failed = false;
                cut = n;
                current_operation = shift ? "I7 relief" : "I7 interruption";
                remaining = n;
                const auto result = world.advance(horizon);
                remaining = SIZE_MAX;
                if (held.serialize() != snapshot) return 93;
                if (result.status != TimelineStatus::completed && result.status != TimelineStatus::action_limit &&
                    result.status != TimelineStatus::allocation_failure) {
                    std::cerr << current_operation << " status " << int(result.status) << " cut " << n << "\n";
                    return 94;
                }
                const auto prefix = world.serialize_once();
                if (restore(world, prefix) != fixture::ok || world.serialize_once() != prefix) {
                    std::cerr << current_operation << " prefix cut " << n << "\n";
                    return 95;
                }
                fixture::until(world, horizon);
                if (world.serialize_once() != expected) {
                    std::cerr << current_operation << " divergence at cut " << n << "\n";
                    return 96;
                }
                if (!failed) {
                    std::cout << current_operation << " " << n << " allocation cuts\n";
                    break;
                }
            }
        }
        return 0;
    }
    if (argc == 2 && std::string_view(argv[1]) == "initiative") {
        namespace i6 = initiative_fixture;
        const auto policy = i6::project_policy();
        const auto catalog = i6::two_sessions();
        const auto profile = i6::inventory_profile();
        const auto limits = i6::config().limits;
        const auto restore = [&](Campaign& campaign, const Bytes& image) {
            return campaign.restore_initiative(image, profile, policy, catalog, branch, limits);
        };
        Campaign source;
        if (!i6::pending_search(source, policy, catalog)) return 80;
        const auto pending = source.serialize_once();
        i6::until(source, 25);
        const auto expected = source.serialize_once();
        if (pending.empty() || expected.empty()) return 81;
        for (std::size_t n = 0;; ++n) {
            Campaign world;
            if (restore(world, expected) != i6::ok) return 82;
            failed = false;
            cut = n;
            current_operation = "I6 restore";
            remaining = n;
            const auto outcome = restore(world, pending);
            remaining = SIZE_MAX;
            if (outcome == i6::ok) {
                if (world.serialize_once() != pending) return 83;
            } else if (outcome != CampaignArchiveStatus::allocation_failure || world.serialize_once() != expected) {
                std::cerr << "I6 restore cut " << n << " status " << static_cast<unsigned>(outcome) << "\n";
                return 84;
            }
            if (!failed) {
                if (outcome != i6::ok) return 83;
                std::cout << "I6 restore " << n << " allocation cuts\n";
                break;
            }
        }
        for (std::size_t n = 0;; ++n) {
            Campaign world;
            if (restore(world, pending) != i6::ok) return 85;
            const auto held = world.capture();
            failed = false;
            cut = n;
            current_operation = "I6 advance";
            remaining = n;
            const auto result = world.advance(25);
            remaining = SIZE_MAX;
            if (held.serialize() != pending) return 86;
            if (result.status == TimelineStatus::allocation_failure) {
                const auto prefix = world.serialize_once();
                if (restore(world, prefix) != i6::ok) {
                    std::cerr << "I6 advance cut " << n << " produced an unrestorable prefix\n";
                    return 88;
                }
            } else if (result.status != TimelineStatus::completed && result.status != TimelineStatus::action_limit) {
                std::cerr << "I6 advance cut " << n << " status " << static_cast<unsigned>(result.status) << "\n";
                return 87;
            }
            i6::until(world, 25);
            if (world.serialize_once() != expected) return 90;
            if (!failed) {
                std::cout << "I6 advance " << n << " allocation cuts\n";
                return 0;
            }
        }
    }
    if (argc == 2 && std::string_view(argv[1]) == "continuity") {
        namespace cf = continuity_fixture;
        using enum TimelineStatus;
        const auto policy = cf::training();
        Campaign source;
        cf::seed(source, policy);
        cf::queue(source, 4, cf::reporter, {cf::Op::audit_staff, cf::lead_post});
        cf::until(source, 6);
        const auto prefix = save(source);
        cf::until(source, 7);
        const auto reference = save(source);
        for (std::size_t i = 0;; ++i) {
            Campaign world;
            if (world.restore(prefix, cf::profile(), policy, branch, cf::config().limits) != cf::ok) return 70;
            const auto held = world.capture();
            failed = false;
            cut = i;
            current_operation = "training selection";
            remaining = i;
            const auto result = world.advance(7);
            remaining = SIZE_MAX;
            if (held.serialize() != prefix) return 71;
            if (failed) {
                if (result.status != allocation_failure) return 72;
                const auto retry = save(world);
                if (world.restore(retry, cf::profile(), policy, branch, cf::config().limits) != cf::ok) return 73;
                cf::until(world, 7, 1);
            } else if (result.status != completed) return 74;
            if (save(world) != reference) return 75;
            if (!failed) {
                std::cout << "Continuity " << i << " allocation cuts\n";
                return 0;
            }
        }
    }
    if (argc == 2 && std::string_view(argv[1]) == "organization") {
        namespace of = organization_fixture;
        using enum TimelineStatus;
        const auto policy = of::cooperative();
        Campaign source;
        of::coverage_pending(source, policy);
        const auto prefix = save(source);
        if (source.advance(6).status != completed) return 60;
        const auto completed_prefix = save(source);
        for (std::size_t i = 0;; ++i) {
            Campaign world;
            if (world.restore(prefix, of::profile(), policy, branch, of::config().limits) != of::ok) return 61;
            const auto held = world.capture();
            failed = false;
            cut = i;
            current_operation = "organizational coverage";
            remaining = i;
            const auto advanced = world.advance(6);
            remaining = SIZE_MAX;
            if (held.serialize() != prefix) return 62;
            if (failed) {
                if (advanced.status != allocation_failure) return 63;
                const auto retry = save(world);
                if (world.restore(retry, of::profile(), policy, branch, of::config().limits) != of::ok ||
                    world.advance(6).status != completed || save(world) != completed_prefix) return 64;
            } else {
                if (advanced.status != completed || save(world) != completed_prefix) return 65;
                std::cout << "Organization " << i << " allocation cuts\n";
                return 0;
            }
        }
    }
    if (argc == 2 && std::string_view(argv[1]) == "activity") {
        namespace af = activity_fixture;
        using enum TimelineStatus;
        const auto policy = af::workshop();
        const auto profile = af::profile();
        const auto config = af::config();
        Campaign source;
        af::prepare(source, policy);
        const auto prefix = save(source);
        const auto id = source.last_agenda_id() + 1;
        af::start(source);
        const auto result = save(source);
        for (std::size_t i = 0;; ++i) {
            Campaign world;
            if (world.restore(prefix, profile, policy, branch, config.limits) != af::ok) return 40;
            auto held = world.capture();
            failed = false;
            cut = i;
            current_operation = "activity admission";
            remaining = i;
            const auto admitted = world.undertake(id, af::learner, af::pair);
            remaining = SIZE_MAX;
            if (held.serialize() != prefix) return 41;
            if (failed) {
                if (admitted != allocation_failure || save(world) != prefix ||
                    world.undertake(id, af::learner, af::pair) != completed || save(world) != result)
                    return 42;
            } else {
                if (admitted != completed || save(world) != result) return 43;
                std::cout << "Activity " << i << " allocation cuts\n";
                return 0;
            }
        }
    }
    if (argc == 2 && std::string_view(argv[1]) == "autonomy") {
        namespace af = autonomy_fixture;
        using enum TimelineStatus;
        const auto profile = af::profile();
        const auto policy = af::policy();
        const auto config = af::config();
        Campaign source;
        if (source.create(af::initial(), config, profile, policy, branch) != af::ok) return 11;
        af::send(source, 1, 1);
        if (source.wake(af::learner, 2, 2, DecisionTrigger::opportunity) != completed ||
            source.advance(2, {64, 64, 64, 0}).status != action_limit)
            return 12;
        const auto prefix = save(source);
        if (source.advance(2).decisions != 1) return 13;
        const auto result = save(source);
        for (std::size_t i = 0;; ++i) {
            Campaign world;
            if (world.restore(prefix, profile, policy, branch, config.limits) != af::ok) return 14;
            auto held = world.capture();
            failed = false;
            cut = i;
            current_operation = "resolve decision";
            remaining = i;
            const auto advanced = world.advance(2);
            remaining = SIZE_MAX;
            if (held.serialize() != prefix) return 15;
            if (failed) {
                if (advanced.status != allocation_failure || save(world) != prefix ||
                    world.advance(2).decisions != 1 || save(world) != result)
                    return 16;
            } else {
                if (advanced.decisions != 1 || save(world) != result) return 17;
                std::cout << "Autonomy " << i << " allocation cuts\n";
                return 0;
            }
        }
    }
    const auto s = schema();
    const bool social_mode = argc == 2 && std::string_view(argv[1]) == "social";
    const bool body_mode = argc == 2 && std::string_view(argv[1]) == "body";
    const auto p = body_mode     ? physiology_fixture::pack()
                   : social_mode ? social_fixture::wire()
                   : argc == 2   ? memory_fixture::remembered()
                                 : policy();
    auto golden = [&](const char *name) {
        if (body_mode)
            return personal_fixture::golden(name, "physiology");
        if (social_mode)
            return social_fixture::vector(name);
        return p.memory_rules ? memory_fixture::image(name) : personal_fixture::golden(name);
    };
    const auto destination = golden("rich");
    const auto request = gift(1, 5);
    for (auto operation : {"reserve", "receive", "defer", "restore", "capture", "edit", "page", "temporal_page", "ack"}) {
        std::string_view mode = operation;
        const bool temporal = mode == "temporal_page";
        if (temporal && !body_mode)
            continue;
        if (!body_mode && !social_mode && (mode == "page" || mode == "ack"))
            continue;
        const auto initial = golden(mode == "reserve"                     ? "empty"
                                    : mode == "ack"                       ? "deferred"
                                    : mode == "restore" || mode == "page" || temporal ? "enrolled"
                                                                          : "before");
        for (std::size_t i = 0;; ++i) {
            Campaign c;
            if (c.restore(initial, s, p, branch) != CampaignArchiveStatus::success)
                return 1;
            if (mode == "edit" &&
                (c.advance(5).more || c.schedule(gift(2, 6, 2)) != TimelineStatus::completed ||
                 !c.advance(6, {1, 64, 64}).more))
                return 2;
            if (temporal && c.enroll_temporal(physiology_fixture::anchor(donor),
                                              physiology_fixture::consent) != TimelineStatus::completed)
                return 6;
            auto held = c.capture();
            const auto prior = held.serialize();
            auto e = c.pending();
            bool accepted = false;
            failed = false;
            current_operation = operation;
            cut = i;
            remaining = i;
            try {
                if (body_mode && (mode == "page" || temporal)) {
                    const auto key = temporal ? physiology_fixture::fatigue : physiology_fixture::food;
                    const auto view = c.condition(donor, donor, key);
                    accepted = view && view->unit == physiology_fixture::unit && !view->cause &&
                               view->value == (temporal ? 0 : 100);
                } else if (mode == "page")
                    accepted = c.social_view(donor, donor).has_value();
                else if (mode == "ack")
                    accepted = c.receive(*e, 0).status == TimelineStatus::no_change;
                else if (mode == "restore")
                    accepted = c.restore(destination, s, p, branch) == CampaignArchiveStatus::success;
                else if (mode == "capture")
                    accepted = c.capture().serialize() == prior;
                else if (mode == "reserve")
                    accepted = c.schedule(request) == TimelineStatus::completed;
                else
                    accepted =
                        c.receive(*e, c.revision(), mode == "defer").status == TimelineStatus::completed;
            } catch (const std::bad_alloc &) {
            }
            remaining = SIZE_MAX;
            if (held.serialize() != prior || (!accepted && save(c) != prior))
                return 3;
            if (accepted && mode == "restore" && save(c) != destination)
                return 4;
            if (!failed) {
                if (!accepted)
                    return 5;
                std::cout << mode << " " << i << " allocation cuts" << std::endl;
                break;
            }
        }
    }
}
