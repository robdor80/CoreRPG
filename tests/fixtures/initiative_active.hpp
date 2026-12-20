#pragma once

#include "logistics_fixture.hpp"

namespace initiative_fixture {
using namespace logistics_fixture;
namespace initiative = corerpg::psych::initiative;

inline Policy project_policy() {
    auto policy = rules();
    auto& ai = *policy.autonomy_rules;
    auto candidate = ai.catalog.front();
    candidate.action = 6;
    ai.catalog.push_back(candidate);
    auto procedure = ai.procedures.front();
    procedure.action = 6;
    procedure.provenance = 25;
    procedure.contact = autonomy::Contact::individual;
    procedure.participants = 1;
    procedure.site = {};
    procedure.stages = {{1, 2}};
    ai.procedures.push_back(procedure);
    policy.authorize = [](const WorldState&, const AgendaRequest& r, const AgendaRecord*) noexcept {
        const auto* effect = personal_fixture::transfer(r);
        return !effect || effect->provenance == 97;
    };
    policy.select = [](const AgendaRequest& r, EntityId) noexcept -> std::optional<Selection> {
        const auto* effect = personal_fixture::transfer(r);
        return Selection{{1}, effect && effect->action_kind == 1, true};
    };
    policy.memory_rules->partition = [](const AgendaRequest&, EntityId) noexcept {
        return memory::Access::personal;
    };
    policy.memory_rules->observe = [](const Input& input, std::optional<memory::Observation>& out) noexcept {
        auto& observation = out.emplace();
        observation.kind = 2;
        observation.claim = {90, 2, 1, memory::Meaning::number, 1};
        observation.channel = memory::Channel::participation;
        observation.role = memory::Role::support;
        observation.observed = input.terminal.request.key.due;
        observation.confidence = 80;
        observation.relevance = 10;
        return true;
    };
    policy.body_rules->enroll = [](const AgendaRequest& r, EntityId) noexcept -> body::Key {
        const auto* effect = personal_fixture::transfer(r);
        return effect && effect->action_kind == 1;
    };
    policy.body_rules->apply = [](const AgendaRecord&, EntityId, body::Key, body::Effects&) noexcept {
        return true;
    };
    policy.social_rules->recognizes = [](const WorldState&, EntityId, EntityId, memory::Use, memory::Access) noexcept {
        return true;
    };
    policy.social_rules->reserve = [](const AgendaRequest&, EntityId) noexcept -> social::Plan { return {}; };
    policy.social_rules->evaluate = [](const social::Experience&, social::Effects&) noexcept { return true; };
    return policy;
}

inline initiative::Catalog two_sessions() {
    return {1, {'I', '6'}, {{1, 1, 3, 1, market, destination, initiative::Trigger::logistics,
        static_cast<U>(freight::Operation::need), 2, 40, 6, 8}},
        {{1, 1, initiative::Domain::activity, 6, 1}, {2, 1, initiative::Domain::compound}},
        {{1, 1, 2, 0, {{1, 0}, {1, 1}}}}};
}

inline bool pending_search(Campaign& campaign, const Policy& policy, const initiative::Catalog& spec) {
    Campaign original;
    if (!seed_inventory(original, policy)) return false;
    auto enrollment = personal_fixture::gift(1, 1, 1, buyer, false);
    std::get<AgendaTransfer>(enrollment.payload).provenance = 97;
    if (original.schedule(enrollment) != completed) return false;
    until(original, 1);
    Migration report{};
    if (campaign.enable_initiative(original.serialize_once(), inventory_profile(), policy,
            spec, branch, report, config().limits) != ok) return false;
    auto demand = operation(freight::Operation::need);
    demand.scope = market;
    demand.account = destination;
    demand.quantity = 8;
    demand.terms = 1;
    if (campaign.provision(campaign.last_agenda_id() + 1, 3, buyer, demand) != completed) return false;
    until(campaign, 5);
    return campaign.usage().active_states == 1;
}
} // namespace initiative_fixture
