#include "fixtures/memory_fixture.hpp"
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <new>
namespace {
thread_local std::size_t remaining = SIZE_MAX;
thread_local bool failed = false;
const char *current_operation = "setup";
std::size_t cut{};
} // namespace
void *operator new(std::size_t bytes) {
    if (remaining != SIZE_MAX && remaining-- == 0) {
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
int main(int argc, char **) {
    std::set_terminate([] {
        std::fprintf(stderr, "terminate in %s at allocation %zu\n", current_operation, cut);
        std::abort();
    });
    const auto s = schema();
    const auto p = argc == 2 ? memory_fixture::remembered() : policy();
    auto golden = [&](const char *name) {
        return p.memory_rules ? memory_fixture::image(name) : personal_fixture::golden(name);
    };
    const auto destination = golden("rich");
    const auto request = gift(1, 5);
    for (auto operation : {"reserve", "receive", "defer", "restore", "capture", "edit"}) {
        std::string_view mode = operation;
        const auto initial = golden(mode == "reserve" ? "empty" : mode == "restore" ? "enrolled" : "before");
        for (std::size_t i = 0;; ++i) {
            Campaign c;
            if (c.restore(initial, s, p, branch) != CampaignArchiveStatus::success)
                return 1;
            if (mode == "edit" &&
                (c.advance(5).more || c.schedule(gift(2, 6, 2)) != TimelineStatus::completed ||
                 !c.advance(6, {1, 64, 64}).more))
                return 2;
            auto held = c.capture();
            const auto prior = held.serialize();
            auto e = c.pending();
            bool accepted = false;
            failed = false;
            current_operation = operation;
            cut = i;
            remaining = i;
            try {
                if (mode == "restore")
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
