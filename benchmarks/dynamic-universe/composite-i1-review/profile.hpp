#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace composite_profile {

enum Phase {
    preflight, typed_copy, creation_setup, world_copy, staging, conservation, save_budget,
    snapshot_validator, transaction_validator, publication, cleanup, phase_count
};

inline constexpr std::array<std::string_view, phase_count> names{
    "preflight", "typed_copy", "creation_setup", "world_copy", "staging", "conservation", "save_budget",
    "snapshot_validator", "transaction_validator", "publication", "cleanup"
};

struct Measurement {
    std::uint64_t ns{};
    std::uint64_t allocations{};
    std::uint64_t requested_bytes{};
    std::uint64_t allocation_ns{};
};

using Measurements = std::array<Measurement, phase_count>;
using Clock = std::chrono::steady_clock;
inline thread_local Measurements* measurements = nullptr;
inline thread_local Measurement* current = nullptr;

inline std::uint64_t nanos(Clock::duration duration) noexcept {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count());
}

class Apply {
public:
    Apply() noexcept { mark(preflight); }
    ~Apply() { finish(); }

    void mark(Phase next) noexcept {
        if (!measurements) return;
        const auto now = Clock::now();
        if (current) current->ns += nanos(now - start_);
        current = &(*measurements)[next];
        start_ = now;
    }

private:
    void finish() noexcept {
        if (!current) return;
        current->ns += nanos(Clock::now() - start_);
        current = nullptr;
    }

    Clock::time_point start_;
};

} // namespace composite_profile
