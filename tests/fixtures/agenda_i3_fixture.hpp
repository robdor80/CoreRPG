#pragma once

#include "agenda_i2_fixture.hpp"
#include <algorithm>

namespace agenda_fixture {
inline bool allow_enrollment(const WorldState&, const TemporalEnrollment&) noexcept { return true; }

inline bool enable_temporal(WorldState& world, RandomStreams& rng, Timeline& time,
                            const typed::Profile* profile = nullptr) {
    if (!enable_lifecycle(world, rng, time, profile)) return false;
    const auto copy = CampaignPersistence::temporal_copy(CampaignPersistence::capture(world, rng, time));
    if (!copy.snapshot) return false;
    return (profile ? CampaignPersistence::restore_typed(*copy.snapshot, world, rng, time, *profile)
                    : CampaignPersistence::restore(*copy.snapshot, world, rng, time))
        == CampaignArchiveStatus::success;
}
inline TemporalEnrollment temporal_row(EntityId actor, std::uint32_t subsystem, std::int64_t value,
        std::int64_t rate, std::int64_t minimum, std::int64_t maximum,
        std::initializer_list<std::int64_t> thresholds, TemporalDependencies dependencies = {}) {
    TemporalEnrollment row{{actor, subsystem}, {rate, minimum, maximum}, value, dependencies};
    row.rule.threshold_count = static_cast<std::uint8_t>(thresholds.size());
    std::ranges::copy(thresholds, row.rule.thresholds.begin());
    return row;
}
inline AgendaRequest temporal_change(std::uint64_t id, std::uint64_t tick, EntityId actor,
        TemporalIdentity target, std::uint64_t selector, std::int64_t rate,
        std::int64_t minimum, std::int64_t maximum) {
    AgendaRequest request;
    request.key = {tick, AgendaClass::temporal_change, id};
    request.actor = actor;
    request.payload = AgendaTemporalChange{target, selector, rate, minimum, maximum, false, {}, 10, 11, 12};
    return request;
}
} // namespace agenda_fixture
