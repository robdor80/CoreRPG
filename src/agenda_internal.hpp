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
inline constexpr std::size_t evolution_header = 24;
inline constexpr std::size_t control_payload = 41;
inline constexpr std::size_t lifecycle_header = 31;
inline constexpr std::size_t max_recipients = 64;
inline constexpr std::size_t max_causes = 64;
inline constexpr std::size_t max_property_key = 64;

constexpr std::size_t archive_overhead(bool evolved) noexcept {
    return agenda_overhead + (evolved ? evolution_header : 0);
}
constexpr std::size_t agenda_receipt_size(bool evolved) noexcept {
    return receipt_bytes + (evolved ? 8 : 0);
}
std::uint64_t request_size(const AgendaRequest&) noexcept;
bool request_valid(const AgendaRequest&, std::uint64_t last_entity, bool typed, bool evolved) noexcept;
bool config_valid(const AgendaConfig&) noexcept;
std::optional<PersistenceLimits> agenda_core_limits(const AgendaConfig&, bool evolved) noexcept;
std::optional<PersistenceLimits> agenda_world_limits(const AgendaConfig&, bool evolved) noexcept;
bool validate_agenda(const TimelineSnapshot&, std::uint64_t last_entity, std::uint64_t revision, bool typed);


void append_agenda(std::vector<std::uint8_t>&, const TimelineSnapshot&, std::span<const std::uint8_t> core);
enum class AgendaDecode { ok, size, version, limit, invalid };
AgendaDecode read_agenda(std::span<const std::uint8_t>, TimelineSnapshot&, std::span<const std::uint8_t>& core, bool evolved);
} // namespace corerpg::detail
