#pragma once

#include <corerpg/campaign_persistence.hpp>

namespace agenda_fixture {
using namespace corerpg;

inline DecodedCampaignArchive opt_in(const WorldState& world, const RandomStreams& rng,
                                     const Timeline& time, const AgendaConfig& config = {}) {
    return CampaignPersistence::extended_copy(CampaignPersistence::capture(world, rng, time), config);
}

inline bool enable(WorldState& world, RandomStreams& rng, Timeline& time, const AgendaConfig& config = {}) {
    const auto candidate = opt_in(world, rng, time, config);
    return candidate.snapshot &&
        CampaignPersistence::restore(*candidate.snapshot, world, rng, time) == CampaignArchiveStatus::success;
}

inline auto save(const WorldState& world, const RandomStreams& rng, const Timeline& time) {
    return CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time));
}

inline AgendaRequest legacy(std::uint64_t id, std::uint64_t due, EntityId actor, ActionOperation op) {
    AgendaRequest request;
    request.key = {due, AgendaClass::legacy, id};
    request.actor = actor;
    request.payload = op;
    return request;
}
} // namespace agenda_fixture
