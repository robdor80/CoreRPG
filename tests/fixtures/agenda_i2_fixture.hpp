#pragma once

#include "agenda_typed_fixture.hpp"

namespace agenda_fixture {
inline bool enable_lifecycle(WorldState& world, RandomStreams& rng, Timeline& time,
                             const typed::Profile* profile = nullptr) {
    const auto copy = CampaignPersistence::lifecycle_copy(CampaignPersistence::capture(world, rng, time));
    if (!copy.snapshot) return false;
    return (profile ? CampaignPersistence::restore_typed(*copy.snapshot, world, rng, time, *profile)
                    : CampaignPersistence::restore(*copy.snapshot, world, rng, time))
        == CampaignArchiveStatus::success;
}

inline bool allow(const WorldState&, const AgendaRequest&, const AgendaRecord*) noexcept { return true; }

inline AgendaRequest control(std::uint64_t id, std::uint64_t due, EntityId actor, AgendaControlKind kind,
                             std::uint64_t target, std::uint64_t checkpoint = 0) {
    AgendaRequest request;
    request.key = {due, AgendaClass::control, id};
    request.actor = actor;
    request.payload = AgendaControl{kind, target, checkpoint, 12, 7, 15};
    return request;
}
} // namespace agenda_fixture
