#pragma once

#include <corerpg/timeline.hpp>

namespace corerpg::detail {

inline constexpr std::size_t agenda_header = 192;
inline constexpr std::size_t agenda_overhead = agenda_header + 4;
inline constexpr std::size_t receipt_bytes = 28;
inline constexpr std::size_t request_header = 28;
inline constexpr std::size_t legacy_payload = 32;
inline constexpr std::size_t transfer_header = 91;
inline constexpr std::size_t min_request = request_header + legacy_payload;
inline constexpr std::size_t max_causes = 64;
inline constexpr std::size_t max_property_key = 64;

std::uint64_t request_size(const AgendaRequest&) noexcept;
bool request_valid(const AgendaRequest&, std::uint64_t last_entity, bool typed) noexcept;
bool config_valid(const AgendaConfig&) noexcept;
std::optional<PersistenceLimits> agenda_core_limits(const AgendaConfig&) noexcept;
std::optional<PersistenceLimits> agenda_world_limits(const AgendaConfig&) noexcept;
bool validate_agenda(const TimelineSnapshot&, std::uint64_t last_entity, std::uint64_t revision, bool typed);


void append_agenda(std::vector<std::uint8_t>&, const TimelineSnapshot&, std::span<const std::uint8_t> core);
enum class AgendaDecode { ok, size, version, limit, invalid };
AgendaDecode read_agenda(std::span<const std::uint8_t>, TimelineSnapshot&, std::span<const std::uint8_t>& core);
} // namespace corerpg::detail
