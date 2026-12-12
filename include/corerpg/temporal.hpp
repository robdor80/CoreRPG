#pragma once

#include <corerpg/entity_id.hpp>

#include <array>
#include <cstdint>

namespace corerpg {

struct TemporalIdentity {
    EntityId owner;
    std::uint32_t subsystem{};
    auto operator<=>(const TemporalIdentity&) const = default;
};

/// The pack assigns nonzero dependency keys. Zero fills the unused suffix.
using TemporalDependencies = std::array<std::uint64_t, 4>;

struct TemporalRule {
    std::int64_t rate{}, minimum{}, maximum{};
    std::uint8_t version{1};
    bool enabled{true};
    std::uint8_t threshold_count{};
    std::array<std::int64_t, 4> thresholds{};
    bool operator==(const TemporalRule&) const = default;
};

struct TemporalEnrollment {
    TemporalIdentity identity;
    TemporalRule rule;
    std::int64_t value{};
    TemporalDependencies dependencies{};
    bool operator==(const TemporalEnrollment&) const = default;
};

struct TemporalAnchor {
    TemporalEnrollment definition;
    std::uint64_t tick{}, generation{1}, cause{};
    std::uint8_t sides{};
    bool operator==(const TemporalAnchor&) const = default;
};

/// A dependency selector addresses every subscriber. An identity selector can
/// also replace its subscriptions. The change applies after this tick's steps.
struct AgendaTemporalChange {
    TemporalIdentity identity;
    std::uint64_t dependency{};
    std::int64_t rate{}, minimum{}, maximum{};
    bool replace_dependencies{};
    TemporalDependencies dependencies{};
    std::uint64_t principal{}, authority{}, provenance{};
    bool operator==(const AgendaTemporalChange&) const = default;
};

struct AgendaTemporalCrossing {
    std::uint32_t slot{}, subsystem{};
    std::uint64_t generation{};
    std::int64_t threshold{}, value{};
    bool rising{};
    bool operator==(const AgendaTemporalCrossing&) const = default;
};

} // namespace corerpg
