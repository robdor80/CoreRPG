#pragma once
#include "activity_fixture.hpp"

namespace organization_fixture {
using namespace activity_fixture;
namespace org = corerpg::organization;
using Act = org::Act;
using Op = org::Operation;
constexpr EntityId enterprise{6}, workshop_unit{7}, support_unit{8};
constexpr EntityId lead_post{9}, support_post{10}, senior_post{11};
constexpr auto on = TimedState::accepted;
constexpr auto denied = TimedState::rejected;

inline Policy cooperative() {
    auto p = workshop();
    auto &rules = p.organization_rules.emplace();
    rules.version = 1;
    rules.manifest = {'O', 'R', 'G', 1};
    rules.units = {{enterprise, {}, reporter}, {workshop_unit, enterprise, reporter},
                   {support_unit, enterprise, stranger}};
    rules.posts = {{lead_post, workshop_unit, 0, 0, 0, 1, {learner, stranger}, {support_post}},
                   {support_post, workshop_unit, 0, 0, 0, 0, {helper, stranger}},
                   {senior_post, workshop_unit, 61, 0, 2, 0, {helper, learner}}};
    rules.categories = 2;
    rules.relationship = RelationKind{51};
    rules.relationship_types = 1;
    rules.avoid_supervision = true;
    rules.policy = [](const WorldState &, EntityId, const Act &, U) noexcept { return true; };
    return p;
}

inline void coverage_pending(Campaign &world, const Policy &policy) {
    prepare(world, policy, 2, true, 2, true);
    for (const auto actor : {helper, stranger}) {
        if (world.organize(world.last_agenda_id() + 1, 4, reporter,
                {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1}) != completed)
            throw std::runtime_error("affiliate");
    }
    if (world.organize(world.last_agenda_id() + 1, 4, reporter,
            {Op::appoint, support_post, helper, {}, 0, 0, 0, {4, 17}}) != completed ||
        world.organize(world.last_agenda_id() + 1, 4, reporter,
            {Op::review, support_post, {}, {}, 0, 0, 0, {4, 17}}) != completed ||
        world.advance(4).status != completed ||
        world.organize(world.last_agenda_id() + 1, 6, helper,
            {Op::absence, workshop_unit, helper, {}, 0, 0, 9, {6, 12}}) != completed)
        throw std::runtime_error("initial staffing");
}
} // namespace organization_fixture
