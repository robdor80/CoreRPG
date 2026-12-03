#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace p19_profile {
using Clock = std::chrono::steady_clock;
struct Interval {
    const char* phase;
    std::int64_t nanoseconds;
    ULONG64 cycles;
};

inline thread_local bool active{};
inline thread_local std::array<Interval, 160> intervals{};
inline thread_local std::size_t count{};
inline thread_local Clock::time_point previous_time;
inline thread_local ULONG64 previous_cycles{};

inline ULONG64 cycles() {
    ULONG64 value;
    if (!QueryThreadCycleTime(GetCurrentThread(), &value)) std::abort();
    return value;
}

inline void begin(std::string_view operation, std::size_t sample) {
    active = sample != 0 && (operation == "admit" || operation == "reject" || operation == "retry");
    count = 0;
    if (!active) return;
    previous_cycles = cycles();
    previous_time = Clock::now();
}

inline void mark(const char* phase) {
    if (!active) return;
    const auto now = Clock::now();
    const auto cpu = cycles();
    if (count == intervals.size()) std::abort();
    intervals[count++] = {phase, std::chrono::duration_cast<std::chrono::nanoseconds>(now - previous_time).count(),
                          cpu - previous_cycles};
    previous_time = Clock::now();
    previous_cycles = cycles();
}

inline void finish(const char* operation, std::size_t sample) {
    if (!active) return;
    mark("return_and_cleanup");
    active = false;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& row = intervals[i];
        std::fprintf(stderr, "%s,%zu,%s,%lld,%llu\n", operation, sample, row.phase,
                     static_cast<long long>(row.nanoseconds), static_cast<unsigned long long>(row.cycles));
    }
}
}
