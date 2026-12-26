#pragma once
#include "psychology_internal.hpp"

namespace corerpg::psych {
struct InitiativeEvidence {
    static const Timeline& timeline(const Campaign& campaign) { return campaign.root->timeline; }
    static EntityId custodian(const Campaign& campaign, EntityId account) {
        const auto row = typed::TypedState::property(campaign.root->world, account,
            typed::PropertyId{production::custodian_property});
        const auto* value = row.value ? std::get_if<typed::ScalarValue>(&*row.value) : nullptr;
        return value ? std::get<typed::ReferenceValue>(*value).entity : EntityId{};
    }
    static auto random(const Campaign& campaign) {
        const auto snapshot = Persistence::capture(campaign.root->world, campaign.root->rng);
        return std::pair{snapshot.master_seed, snapshot.streams};
    }
    static const AgendaRecord* record(const Campaign& campaign, std::uint64_t id) {
        return campaign.root->timeline.find(id);
    }
};
}
