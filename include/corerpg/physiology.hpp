#pragma once
#include <array>
#include <corerpg/timeline.hpp>
#include <string>
#include <string_view>

namespace corerpg::psych::body {
using Key = std::uint8_t;
using Tick = std::uint64_t;
inline constexpr unsigned width = 5;
struct Measure {
    std::string key, unit;
    Key scale{};
    std::int32_t minimum{}, maximum{}, initial{}, rate{}, max_rate{};
};
struct Task {
    std::string key;
    std::uint16_t aptitude{};
    std::int16_t offset{}, factor{};
    std::array<std::int16_t, width> weights{};
    std::int16_t temporal_weight{};
    std::uint16_t divisor{1};
};
struct Biology {
    std::string key;
    std::uint32_t version{};
    std::uint16_t profile{};
    std::vector<Measure> measures;
    std::vector<Task> tasks;
    // Optional read-only binding to the unique .04 anchor, in signed i32 subunits.
    std::uint32_t subsystem{};
    std::string temporal_key, temporal_unit;
    Key temporal_scale{};
};
struct Change {
    Key measure{};
    std::int64_t dose{};
    std::optional<std::int32_t> rate{};
};
struct Effects {
    std::array<Change, width> entries{};
    unsigned count{};
};
enum class Use : Key { self = 1, professional, inspection };
struct Rules {
    std::uint32_t version{};
    std::vector<std::uint8_t> manifest;
    std::vector<Biology> catalog;
    // A nonzero ordinal requests a single enrollment, never a reset.
    Key (*enroll)(const AgendaRequest&, EntityId) noexcept {};
    // Only on a confirmed material step for this participant. False is technical failure.
    bool (*apply)(const AgendaRecord&, EntityId, Key, Effects&) noexcept {};
    // Must authorize recognition, purpose and this exact key at the supplied tick.
    bool (*grant)(const WorldState&, EntityId, EntityId, Use, std::string_view, Tick) noexcept {};
};
struct Capacity {
    EntityId owner;
    Tick tick{};
    std::uint16_t score{};
    bool operator==(const Capacity&) const = default;
};
struct Reading {
    std::int32_t value{};
    Key scale{};
    std::string unit;
    Tick tick{};
    // Technical inspection only.
    std::optional<Tick> cause{};
    bool operator==(const Reading&) const = default;
};
} // namespace corerpg::psych::body
