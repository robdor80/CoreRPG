#pragma once
#include <corerpg/temporal.hpp>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace corerpg { struct AgendaKey; }
namespace corerpg::psych::detail::development {
using U = std::uint64_t;
using I = std::int64_t;
enum class Origin : std::uint8_t { known = 1, estimated = 2, unknown = 3 };
enum class Axis : std::uint8_t { chronological, maturation, biology };
// All coordinates use a fixed denominator per axis: numerator / denominator.
// A prospective new rate must be expressible in these same subunits.
struct AxisRule {
    std::uint32_t subsystem{}, denominator{};
    I rate{}, maximum{};
    std::array<I, 4> thresholds{};
    std::uint8_t count{};
    std::string unit;
};
struct Gate {
    U action{};
    std::uint8_t first{}, last{};
};
struct Profile {
    U id{};
    std::uint32_t version{};
    std::string type;
    std::array<AxisRule, 3> axes;
    std::vector<Gate> gates;
};
struct Admission {
    EntityId owner;
    U profile{};
    Origin origin{};
    U source{}, precision{};
    std::array<I, 3> initial{};
};
struct Exact {
    I whole{};
    std::uint32_t remainder{}, denominator{};
    bool operator==(const Exact&) const = default;
};
struct Reading {
    Origin origin{};
    U source{}, precision{}, cause{}; // last confirmed stage crossing or terminal control, not a rate edit
    std::optional<Exact> chronology;
    Exact maturation, biology;
    std::uint8_t stage{};
    bool terminal{};
};
bool valid(const Profile&) noexcept;
bool valid(const Profile&, const Admission&) noexcept;
// Empty means unrepresentable or outside the declared domain; never clamps.
std::optional<I> project(I value, I rate, I maximum, U delta) noexcept;
U safe_until(I value, I rate, I maximum, U tick) noexcept;
Exact split(I numerator, std::uint32_t denominator) noexcept;
std::vector<std::uint8_t> binding(std::span<const Profile>);
struct Row {
    U profile{}, source{}, precision{}, last_transition{}; // stage/terminal only; rate cause belongs to anchor
    Origin origin{};
    std::array<std::uint32_t, 3> slots{UINT32_MAX, UINT32_MAX, UINT32_MAX};
    std::optional<U> death_tick;
    std::array<I, 3> initial{};
};
// Logical runtime charge, not a wire format or a RAM estimate. Anchor and
// crossing charges are accounted separately by Timeline.
inline constexpr U row_charge = 88;
inline constexpr U frame_charge = 36;
inline constexpr U request_charge = 16;
struct State {
    std::vector<Profile> profiles;
    std::map<EntityId, Row> rows;
    // Derived only. Sealed clocks have a fixed control, all other living
    // members (also those without a row) need independent headroom.
    std::set<std::pair<U, std::uint32_t>> deadlines; // axes without a sealed clock
    U unclocked{}, last_sealed_control{};
    bool covers(U tick, U additions = 0) const noexcept;
    // At this key, consuming a later priority would take the last
    // autonomous opportunity from an unclocked member.
    bool blocks_late_key(AgendaKey) const noexcept;
    std::map<U, U> pending_generations;
    const Profile* profile(U) const noexcept;
};
struct Image {
    State state;
    std::vector<std::uint8_t> inner, frozen;
    U charge{};
};
std::vector<std::uint8_t> admissions(const State&);
bool wrapped(std::span<const std::uint8_t>) noexcept;
// Decode the canonical CRPGDEV suffix before the mortality binding.
std::vector<Profile> bound_profiles(std::span<const std::uint8_t>, std::size_t mortality_size);
bool bound_manifest(std::span<const std::uint8_t>, std::size_t mortality_size);
std::vector<std::uint8_t> pack(std::vector<std::uint8_t>, const State&, U limit);
std::optional<Image> unpack(std::span<const std::uint8_t>, U limit);
} // namespace corerpg::psych::detail::development
