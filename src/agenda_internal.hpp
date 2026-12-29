#pragma once

#include <corerpg/timeline.hpp>

namespace corerpg::detail {
bool same_request(const AgendaRequest&, const AgendaRequest&) noexcept;

inline constexpr std::size_t agenda_header = 192;
inline constexpr std::size_t agenda_overhead = agenda_header + 4;
inline constexpr std::size_t receipt_bytes = 28;
inline constexpr std::size_t request_header = 28;
inline constexpr std::size_t legacy_payload = 32;
inline constexpr std::size_t organization_payload = 65;
inline constexpr std::size_t logistics_payload = 79;
inline constexpr std::size_t logistics_line_bytes = 41;
inline constexpr std::size_t logistics_leg_bytes = 24;
inline constexpr std::size_t transfer_header = 91;
inline constexpr std::size_t min_request = request_header + legacy_payload;
inline constexpr std::size_t evolution_header = 24;
inline constexpr std::size_t control_payload = 41;
inline constexpr std::size_t temporal_header = 8;
inline constexpr std::size_t temporal_anchor_bytes = 136;
inline constexpr std::size_t temporal_change_bytes = 101;
inline constexpr std::size_t temporal_crossing_bytes = 33;
inline constexpr std::size_t commitment_payload = 98;
inline constexpr std::size_t batch_header = 15;
inline constexpr std::size_t movement_bytes = 25;
inline constexpr std::size_t trial_bytes = 24;
inline constexpr std::size_t lifecycle_header = 31;
inline constexpr std::size_t max_recipients = 64;
inline constexpr std::size_t max_causes = 64;
inline constexpr std::size_t max_property_key = 64;

constexpr std::size_t archive_overhead(bool evolved, bool temporal = false) noexcept {
    return agenda_overhead + (evolved ? evolution_header : 0) + (temporal ? temporal_header : 0);
}
constexpr std::size_t agenda_receipt_size(bool evolved) noexcept {
    return receipt_bytes + (evolved ? 8 : 0);
}
std::uint64_t request_size(const AgendaRequest&) noexcept;
bool request_valid(const AgendaRequest&, std::uint64_t last_entity, bool typed, bool evolved, bool temporal = false, bool commitments = false, bool autonomy = false, std::uint8_t organizations = 0, bool production = false, bool logistics = false, bool initiative = false, bool independent_vital = false) noexcept;
bool config_valid(const AgendaConfig&) noexcept;
bool within_limits(PersistenceLimits, PersistenceLimits) noexcept;
std::optional<PersistenceLimits> agenda_core_limits(const AgendaConfig&, bool evolved, bool temporal = false) noexcept;
std::optional<PersistenceLimits> agenda_world_limits(const AgendaConfig&, bool evolved, bool temporal = false) noexcept;
bool validate_agenda(const TimelineSnapshot&, std::uint64_t last_entity, std::uint64_t revision, bool typed,
                     const AgendaRecordMap* pending = nullptr, const AgendaRecordMap* terminal = nullptr, bool initiative = false);


inline constexpr std::uint64_t crossing_charge = request_header + temporal_crossing_bytes + 9 + agenda_receipt_size(true);
struct TemporalPlan {
    std::optional<AgendaKey> key;
    std::size_t threshold{};
    std::uint64_t crossings{};
};
bool dependencies_valid(const TemporalDependencies&) noexcept;
bool enrollment_valid(const TemporalEnrollment&, std::uint64_t last_entity) noexcept;
bool change_valid(const AgendaTemporalChange&, std::uint64_t last_entity) noexcept;
std::uint64_t ordered_value(std::int64_t) noexcept;
std::int64_t signed_value(std::uint64_t) noexcept;
std::int64_t project(const TemporalAnchor&, std::uint64_t) noexcept;
std::uint8_t sides(const TemporalEnrollment&) noexcept;
TemporalPlan plan(const TemporalAnchor&, std::uint32_t slot) noexcept;
bool validate_temporal(const TimelineSnapshot&, std::uint64_t last_entity, std::uint64_t charged,
                       std::span<const AgendaRecord* const> by_id, std::span<const AgendaRecord* const> by_execution,
                       std::optional<AgendaKey>& next);

void append_agenda_header(std::vector<std::uint8_t>&, const TimelineSnapshot&, std::size_t core_size,
                          std::size_t pending, std::size_t terminal, bool initiative = false, bool adaptation = false);
void append_identity(std::vector<std::uint8_t>&, const AgendaRecord&, bool);
void append_agenda_tail(std::vector<std::uint8_t>&, const TimelineSnapshot&,
                        const AgendaRecordMap* pending, const AgendaRecordMap* terminal);
bool matches_agenda_tail(std::span<const std::uint8_t>, const TimelineSnapshot&,
                         const AgendaRecordMap* pending, const AgendaRecordMap* terminal);
enum class AgendaDecode { ok, size, version, limit, invalid };
AgendaDecode read_agenda(std::span<const std::uint8_t>, TimelineSnapshot&, std::span<const std::uint8_t>& core, bool evolved, bool temporal, bool commitments,
                         ArchiveStorage storage, PersistenceLimits caller, std::uint8_t organizations = 0, bool production = false, bool logistics = false,
                         AgendaRecordMap* pending_nodes = nullptr, AgendaRecordMap* terminal_nodes = nullptr, bool initiative = false);
} // namespace corerpg::detail
