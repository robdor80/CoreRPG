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

inline Policy coexistence_policy(bool remember = true) {
    auto policy = project_policy();
    auto& ai = *policy.autonomy_rules;
    auto& shared = ai.procedures.back();
    shared.contact = autonomy::Contact::cooperation;
    shared.participants = 2;
    shared.equipment = candidate;
    shared.stages = {{1, 3}, {2, 3}};
    const auto baseline = ai.catalog.back();
    const auto encounter = shared;
    for (unsigned action = 7; action <= 9; ++action) {
        auto option = baseline;
        auto procedure = encounter;
        option.action = procedure.action = action;
        procedure.provenance += action - 6;
        if (action != 9) {
            procedure.contact = autonomy::Contact::individual;
            procedure.participants = 1;
            procedure.equipment = {};
            procedure.stages = {{1, 1}};
        }
        if (action == 8) {
            option.remembered_kind = 2;
            option.weights = {};
            option.weights[static_cast<std::size_t>(autonomy::Signal::memory)] = 1;
        }
        ai.catalog.push_back(option);
        ai.procedures.push_back(procedure);
    }
    ai.consent = [](EntityId actor, EntityId initiator, autonomy::Contact,
                    const autonomy::Candidate& option) noexcept {
        return option.key.action != 6 || actor != seller || initiator == seller;
    };
    const auto observe = [](const Input& input, std::optional<memory::Observation>& result, bool credit) noexcept {
        auto& evidence = result.emplace();
        const auto* step = std::get_if<AgendaCommitmentStep>(&input.terminal.request.payload);
        evidence.kind = 2;
        evidence.claim = {90, 2, 1, memory::Meaning::number, 1};
        evidence.channel = memory::Channel::participation;
        evidence.role = memory::Role::support;
        evidence.observed = input.terminal.request.key.due;
        evidence.confidence = 80;
        evidence.relevance = 10;
        evidence.interpretation = credit && step && step->operation.provenance == 25 ? 30 : 0;
        return true;
    };
    policy.memory_rules->observe = remember ?
        +[](const Input& input, std::optional<memory::Observation>& result) noexcept {
            return decltype(observe){}(input, result, true);
        } :
        +[](const Input& input, std::optional<memory::Observation>& result) noexcept {
            return decltype(observe){}(input, result, false);
        };
    policy.memory_rules->manifest.push_back(static_cast<std::uint8_t>(remember));
    return policy;
}

inline initiative::Catalog coexistence_catalog() {
    using initiative::Domain;
    using initiative::Trigger;
    return {1, {'U', 'D', 'A', '0', '8'},
        {{1, 2, 6, 4, market, seller, Trigger::memory, 3, 1, 55, 6, 8, false, 1, {{{substitute, 2}}}},
         {2, 1, 9, 4, market, stranger, Trigger::memory, 2, 4, 55, 6, 8},
         {3, 1, 7, 1, market, seller, Trigger::activity, 25, 2, 25, 6, 8},
         {4, 1, 8, 1, market, seller, Trigger::activity, 25, 5, 25, 6, 8}},
        {{1, 1, Domain::activity, 6, 1, true}, {2, 1, Domain::activity, 7, 1, true},
         {3, 1, Domain::activity, 8, 1, true}, {4, 1, Domain::activity, 9, 1, true}, {5, 1, Domain::compound}},
        {{1, 1, 5, 0, {{3, 0}, {3, 1}}}}};
}

inline bool coexistence_start(Campaign& campaign, const Policy& policy, const initiative::Catalog& spec) {
    Campaign initial;
    const std::array known{std::pair{buyer, seller}, std::pair{seller, buyer}, std::pair{buyer, substitute},
        std::pair{substitute, buyer}, std::pair{carrier, stranger}, std::pair{stranger, carrier},
        std::pair{buyer, market}, std::pair{carrier, market}, std::pair{buyer, candidate},
        std::pair{seller, candidate}, std::pair{substitute, candidate}, std::pair{carrier, candidate},
        std::pair{stranger, candidate}};
    if (!seed_inventory(initial, policy, 0, 8, 0, false, {}, 10, known)) return false;
    for (const auto actor : {buyer, seller, substitute, carrier, stranger}) {
        auto enrollment = personal_fixture::gift(initial.last_agenda_id() + 1, 1, 1, actor, false);
        auto& effect = std::get<AgendaTransfer>(enrollment.payload);
        effect.provenance = 97;
        if (actor == effect.source) enrollment.actor = effect.source = buyer;
        if (initial.schedule(enrollment) != completed) return false;
    }
    AgendaRequest equipment;
    equipment.key = {2, AgendaClass::autonomous, initial.last_agenda_id() + 1};
    equipment.actor = buyer;
    equipment.payload.emplace<AgendaCommitmentStep>().operation = {
        .operation = CommitmentOperation::register_resource, .resource = candidate, .quantity = 1,
        .principal = 12, .authority = 7, .provenance = 90};
    if (initial.schedule(equipment) != completed) return false;
    until(initial, 2);
    Migration migration{};
    if (campaign.enable_initiative(initial.serialize_once(), inventory_profile(), policy,
        spec, branch, migration, config().limits) != ok) return false;
    for (const auto [actor, peer, tick, kind] :
            {std::tuple{buyer, seller, 3u, 3u}, std::tuple{carrier, stranger, 7u, 2u}}) {
        auto encounter = personal_fixture::gift(campaign.last_agenda_id() + 1, tick, kind, peer, false);
        auto& effect = std::get<AgendaTransfer>(encounter.payload);
        effect.source = actor;
        effect.provenance = 97;
        encounter.actor = actor;
        encounter.lifecycle->recipients = {actor};
        if (campaign.schedule(encounter) != completed) return false;
    }
    return true;
}
} // namespace initiative_fixture
