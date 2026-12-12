#pragma once

#include "agenda_fixture.hpp"
#include "composite_campaign_fixture.hpp"

namespace agenda_fixture {

inline bool enable_typed(WorldState& world, RandomStreams& rng, Timeline& time,
                         const typed::Profile& profile, const AgendaConfig& config = {},
                         std::size_t enrolled = 3) {
    using namespace composite_fixture;
    if (world.create_entity() != actor || world.create_entity() != policy || world.create_entity() != outsider ||
        world.create_entity() != first) return false;
    const std::array stock{InitialProperty{balance, amount(100)},
                           InitialProperty{condition, amount(0, other_units)},
                           InitialProperty{reserve, amount(0)}};
    const std::array settings{InitialProperty{limit, amount(50, other_units)}};
    std::vector enroll{EntityEnrollment{actor, item, Lifecycle::active, stock},
                       EntityEnrollment{policy, rules, Lifecycle::active, settings},
                       EntityEnrollment{first, item, Lifecycle::active, stock}};
    enroll.reserve(enrolled);
    while (enroll.size() < enrolled) {
        const auto id = world.create_entity();
        if (!id.is_valid()) return false;
        enroll.push_back({id, item, Lifecycle::active, stock});
    }
    if (TypedState::activate(world, time, profile, enroll) != StateStatus::ok) return false;
    const auto detached = opt_in(world, rng, time, config);
    return detached.snapshot && CampaignPersistence::restore_typed(*detached.snapshot, world, rng, time, profile)
        == CampaignArchiveStatus::success;
}

inline AgendaRequest transfer(std::uint64_t id, AgendaClass priority, const typed::Profile& profile) {
    using namespace composite_fixture;
    AgendaRequest request;
    request.key = {5, priority, id};
    request.actor = actor;
    request.payload = AgendaTransfer{profile.campaign, 12, 7, 15, 3, {}, actor, first, policy,
                                     "balance", "reserve", 5};
    return request;
}
} // namespace agenda_fixture
