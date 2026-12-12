#pragma once

#include "agenda_i3_fixture.hpp"

namespace agenda_fixture {
inline bool enable_commitments(WorldState& world, RandomStreams& rng, Timeline& time,
                               const typed::Profile* profile = nullptr) {
    if (!enable_temporal(world, rng, time, profile)) return false;
    const auto copy = CampaignPersistence::commitment_copy(CampaignPersistence::capture(world, rng, time));
    return copy.snapshot &&
        (profile ? CampaignPersistence::restore_typed(*copy.snapshot, world, rng, time, *profile)
                 : CampaignPersistence::restore(*copy.snapshot, world, rng, time)) == CampaignArchiveStatus::success;
}

inline AgendaRequest commitment_request(std::uint64_t id, std::uint64_t tick, EntityId actor,
                                        AgendaCommitment op, std::initializer_list<std::uint64_t> parents = {}) {
    using enum CommitmentOperation;
    AgendaRequest request;
    const auto kind = op.operation;
    const bool control = kind == expire || kind == interrupt || kind == cancel || kind == revoke_reservation;
    if (kind != expire) {
        op.principal = 12;
        op.authority = 7;
        op.provenance = 15;
    }
    request.key = {tick, control ? AgendaClass::control : AgendaClass::autonomous, id};
    request.actor = actor;
    request.payload = AgendaCommitmentStep{op};
    if (op.commitment) request.causes.push_back({op.commitment, CauseKind::association});
    for (const auto parent : parents) request.causes.push_back({parent, CauseKind::requires_success});
    std::ranges::sort(request.causes, {}, &AgendaCause::id);
    return request;
}
} // namespace agenda_fixture
