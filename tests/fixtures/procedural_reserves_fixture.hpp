#pragma once

#include "procedural_admission_fixture.hpp"

namespace admission_fixture {

struct ReserveFixture {
    Fixture core;
    ProceduralKey group = *ProceduralKey::parse("test.pack", "region/a", "group", "reserve/1");
    ProceduralKey second = *ProceduralKey::parse("test.pack", "region/a", "person", "npc/0002");
    std::array<AdmissionProperty, 2> properties{
        core.properties[0],
        AdmissionProperty{home, AdmissionScalar{AdmissionReference{&group, site_type}}},
    };
    std::array<AdmissionCandidate, 3> batch{
        AdmissionCandidate{group, core.site_recipe, OriginKind::authored, core.outpost,
                           site_type, Lifecycle::active, {}, {}, {}, 50, {}},
        individual(core.person),
        individual(second),
    };

    AdmissionCandidate individual(const ProceduralKey& key) const {
        return {key, core.person_recipe, OriginKind::procedural, core.resident, person_type,
                Lifecycle::active, properties, AdmissionTarget{&group}, {}, {}, AdmissionTarget{&group}};
    }

    AdmissionResult bootstrap() {
        return TypedState::activate_and_admit(core.world, core.timeline, core.profile, core.request(batch),
                                             core.trusted());
    }

    CampaignArchiveStatus load(std::span<const std::uint8_t> bytes) {
        return CampaignPersistence::load_typed(bytes, core.world, core.rng, core.timeline, core.profile,
                                               core.trusted());
    }
};

inline constexpr EntityId reserve_group{1};
inline constexpr EntityId first_member{2};
inline constexpr EntityId second_member{3};

} // namespace admission_fixture
