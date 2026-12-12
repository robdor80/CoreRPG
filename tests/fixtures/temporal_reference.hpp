#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace temporal_reference {

// The reference performs every tick, including ticks without input or output.
// It uses signed checked addition and compares sides after each individual step.
struct Crossing {
    std::uint64_t tick{};
    std::size_t instance{}, threshold{};
    std::int64_t value{};
    bool up{};
    bool operator==(const Crossing&) const = default;
};

struct Instance {
    std::int64_t value{}, rate{}, minimum{}, maximum{};
    bool enabled{true};
    std::vector<std::int64_t> thresholds;
};

class Clock {
public:
    std::vector<Instance> instances;
    std::vector<Crossing> crossings;
    std::uint64_t tick{};

    void advance(std::uint64_t horizon) {
        while (tick < horizon) {
            ++tick;
            for (std::size_t i = 0; i < instances.size(); ++i) {
                auto& row = instances[i];
                if (!row.enabled) continue;
                const auto before = row.value;
                using Integer = std::numeric_limits<std::int64_t>;
                if (row.rate > 0 && before > Integer::max() - row.rate) row.value = row.maximum;
                else if (row.rate < 0 && before < Integer::min() - row.rate) row.value = row.minimum;
                else row.value = std::clamp(before + row.rate, row.minimum, row.maximum);
                for (std::size_t j = 0; j < row.thresholds.size(); ++j) {
                    const bool was_above = before >= row.thresholds[j];
                    const bool is_above = row.value >= row.thresholds[j];
                    if (was_above != is_above) crossings.push_back({tick, i, j, row.value, is_above});
                }
            }
        }
    }

    void change(std::size_t i, std::int64_t rate, std::int64_t minimum, std::int64_t maximum) {
        auto& row = instances.at(i);
        row.value = std::clamp(row.value, minimum, maximum);
        row.rate = rate;
        row.minimum = minimum;
        row.maximum = maximum;
    }
};

} // namespace temporal_reference
