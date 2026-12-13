#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lab {
struct Counters {
    std::size_t calls{}, requested{}, live_usable{}, peak_usable{};
};
extern Counters allocations;
void fail_after(long count);
std::int64_t cpu_ns();
void emit(std::string_view phase, int sample, std::size_t units, std::int64_t ns,
          std::int64_t cpu, Counters start, Counters end);
template<class F>
void measure(std::string_view phase, int sample, std::size_t units, F fn) {
    using Clock = std::chrono::steady_clock;
    const auto start = allocations;
    allocations.peak_usable = start.live_usable;
    const auto cpu = cpu_ns();
    const auto wall = Clock::now();
    fn();
    const auto elapsed = Clock::now() - wall;
    const auto used = cpu_ns() - cpu;
    const auto end = allocations;
    emit(phase, sample, units, std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count(),
         used, start, end);
}
}
