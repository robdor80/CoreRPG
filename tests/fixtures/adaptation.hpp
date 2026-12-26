#pragma once
#include "initiative_active.hpp"

namespace adaptation_fixture {
using namespace initiative_fixture;
inline constexpr std::array<std::uint8_t, 3> pack{40, 'A', 1};
enum class Case { before, after, revoked, temporary, facility, fatigue, shift, uncovered, absent, late, denied, ignorant, dismissal };

inline Policy workshop_policy(Case scenario, char setting = 'S') {
    auto p = project_policy();
    auto& ai = *p.autonomy_rules;
    ai.manifest.push_back(static_cast<unsigned char>(setting));
    ai.manifest.push_back(static_cast<unsigned char>(scenario));
    ai.catalog.back().cost = 10;
    ai.catalog.back().weights[static_cast<std::size_t>(ai::Signal::cost)] = 10;
    auto& repair = ai.procedures.back();
    repair.recipe_version = 1;
    repair.stages = {{setting == 'G' ? 2u : 3u, 2}, {7, 2}};
    repair.stages[0].operation = production::Operation::sink;
    repair.stages[0].materials = {{destination, 2, true}};
    repair.stages[1].materials = {{destination, 1, true}, {second_source, 1, false}};
    if (scenario >= Case::shift) {
        auto& seat = p.organization_rules->posts[1];
        seat.action = 6;
        seat.automatic_work = true;
        seat.qualification = 88;
        seat.candidates = {helper, learner, stranger};
        if (scenario == Case::denied)
            ai.permit = [](const WorldState&, EntityId actor, const ai::Key&, U) noexcept {
                return actor != learner;
            };
        std::ranges::sort(seat.candidates);
        repair.stages.push_back({7, 2});
        std::swap(repair.stages[1], repair.stages[2]);
        auto suffix = repair;
        auto rule = ai.catalog.back();
        for (auto action : {7U, 8U}) {
            suffix.stages.erase(suffix.stages.begin());
            suffix.action = rule.action = action;
            ++suffix.provenance;
            ai.procedures.push_back(suffix);
            ai.catalog.push_back(rule);
        }
    } else if (scenario <= Case::after) {
        auto urgent = repair;
        urgent.recipe_version = 0;
        urgent.stages = {{2, 2}};
        auto rule = ai.catalog.back();
        rule.begin = scenario == Case::before ? 4 : 7;
        rule.end = rule.begin + 6;
        rule.cost = 20;
        for (auto action : {7U, 8U}) {
            urgent.action = rule.action = action;
            ++urgent.provenance;
            ai.procedures.push_back(urgent);
            ai.catalog.push_back(rule);
        }
    } else if (scenario == Case::facility) {
        repair.site = reporter;
        auto service = repair;
        service.stages = {{7, 2}};
        service.recipe_version = 0;
        auto rule = ai.catalog.back();
        rule.action = service.action = 7;
        service.provenance = 26;
        rule.begin = 8;
        rule.end = 18;
        ai.procedures.push_back(service);
        ai.catalog.push_back(rule);
        ai.permit = [](const WorldState&, EntityId actor, const ai::Key& k, U t) noexcept {
            return k.action == 7 ? actor == learner : actor == buyer && k.action == 6 && (t < 7 || t >= 12);
        };
    } else if (scenario == Case::fatigue) {
        ai.catalog.back().capacity = physiology_fixture::attention;
        ai.catalog.back().minimum_capacity = 548;
    } else if (scenario == Case::revoked)
        ai.permit = [](const WorldState&, EntityId, const ai::Key& k, U t) noexcept {
            return k.action != 6 || t < 7;
        };
    else
        ai.permit = [](const WorldState&, EntityId, const ai::Key& k, U t) noexcept {
            return k.action != 6 || t < 7 || t >= 12;
        };
    return p;
}

inline bool start(Campaign& c, const Policy& p, Case scenario) {
    Campaign base, legacy;
    std::vector<std::pair<EntityId, EntityId>> known;
    for (auto person : {buyer, helper, learner, stranger})
        for (auto item : {destination, second_source, reporter})
            if (!(scenario == Case::ignorant && person == learner && item == second_source))
                known.emplace_back(person, item);
    if (!seed_inventory(base, p, 6, 8, 0, false, {}, 0, known)) return false;
    const bool shift = scenario >= Case::shift;
    if (scenario == Case::fatigue &&
        base.enroll_temporal(physiology_fixture::anchor(buyer, 3), physiology_fixture::consent) != completed)
        return false;
    for (auto actor : {buyer, helper, learner, stranger}) {
        if (!shift && actor != buyer && !(scenario == Case::facility && actor == learner)) continue;
        auto gift = personal_fixture::gift(base.last_agenda_id() + 1, 1, 1, actor, false);
        if (actor == helper) {
            gift.actor = seller;
            std::get<AgendaTransfer>(gift.payload).source = seller;
        }
        std::get<AgendaTransfer>(gift.payload).provenance = 97;
        if (base.schedule(gift) != completed) return false;
    }
    until(base, 1);
    Migration report{};
    if (legacy.enable_initiative(base.serialize_once(), inventory_profile(), p, two_sessions(), branch,
            report, config().limits) != ok ||
        c.enable_adaptation(legacy.serialize_once(), inventory_profile(), p, two_sessions(), branch,
            pack, report, config().limits) != ok) return false;
    if (shift) {
        U enrollment = 1;
        for (auto actor : {helper, learner, stranger}) {
            ++enrollment;
            queue(c, 2, buyer, {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1});
            if ((actor == stranger && scenario != Case::denied && scenario != Case::ignorant) ||
                (actor == learner && scenario == Case::uncovered)) continue;
            const auto evaluation = queue(c, 2, buyer, {Op::assess, workshop_unit, actor, {}, enrollment, 0, 1});
            const U when = actor == learner && scenario == Case::late ? 12 : 2;
            queue(c, when, buyer, {Op::certify, workshop_unit, actor, {}, evaluation, 0, 88});
        }
        const auto appointment = queue(c, 3, buyer, {Op::appoint, support_post, helper, {}, 0, 0, 0, {3, 80}});
        queue(c, 3, buyer, {Op::review, support_post, {}, {}, 0, 0, 0, {3, 80}});
        if (scenario == Case::dismissal) {
            queue(c, 8, buyer, {Op::affiliate, workshop_unit, helper, {}, 0, 0, 2});
            queue(c, 8, buyer, {Op::release, support_post, {}, {}, appointment});
            return true;
        }
        const U back = scenario == Case::shift ? 19 : 80;
        queue(c, 8, helper, {Op::absence, workshop_unit, helper, {}, 0, 0, 9, {8, back}});
        if (scenario == Case::late) queue(c, 12, buyer, {Op::review, support_post, {}, {}, 0, 0, 0, {12, 80}});
        return true;
    }
    if (scenario == Case::facility) {
        AgendaRequest r;
        r.key = {2, AgendaClass::autonomous, c.last_agenda_id() + 1};
        r.actor = buyer;
        auto& op = r.payload.emplace<AgendaCommitmentStep>().operation;
        op.operation = CommitmentOperation::register_resource;
        op.resource = reporter;
        op.quantity = 1;
        op.principal = 12;
        op.authority = 7;
        op.provenance = 97;
        if (c.schedule(r) != completed ||
            c.wake(learner, c.last_agenda_id() + 1, 8, DecisionTrigger::opportunity) != completed) return false;
    }
    if (scenario == Case::fatigue &&
        c.schedule(physiology_fixture::effort(buyer, c.last_agenda_id() + 1, 8, -4)) != completed) return false;
    const U due = scenario == Case::before ? 4 : 7;
    return c.wake(buyer, c.last_agenda_id() + 1, 2, DecisionTrigger::opportunity) == completed &&
        c.wake(buyer, c.last_agenda_id() + 1, due, DecisionTrigger::need) == completed &&
        c.wake(buyer, c.last_agenda_id() + 1, due, DecisionTrigger::permission) == completed &&
        c.wake(buyer, c.last_agenda_id() + 1, due, DecisionTrigger::need) == completed;
}
} // namespace adaptation_fixture

namespace adaptation_fixture {
inline initiative::Catalog study_catalog() {
    auto spec = two_sessions();
    spec.tasks[0].domain = initiative::Domain::production;
    spec.tasks[0].initiative_only = true;
    spec.tasks.push_back({3, 1, initiative::Domain::production, 7, 1, true});
    spec.methods.front().children = {{1, 0}};
    spec.methods.push_back({2, 1, 2, 1, {{3, 0}}});
    return spec;
}

inline Policy study_policy(bool visible, bool compatible = true) {
    auto p = workshop_policy(Case::temporary);
    auto& ai = *p.autonomy_rules;
    ai.permit = [](const WorldState&, EntityId, const ai::Key&, U) noexcept { return true; };
    ai.procedures.back().stages.front().trial = {second_source, 3, 7};
    auto alternate = ai.procedures.back();
    auto option = ai.catalog.back();
    option.action = alternate.action = 7;
    alternate.provenance = 26;
    if (!compatible) alternate.stages.front().duration++;
    alternate.stages.back().duration = 4;
    option.remembered_kind = 2;
    option.weights[memory_signal] = 10;
    option.memory_access = visible ? memory::Access::personal : memory::Access::restricted;
    ai.catalog.push_back(option);
    ai.procedures.push_back(alternate);
    p.memory_rules->manifest.push_back('X');
    p.memory_rules->observe = [](const Input& input, std::optional<memory::Observation>& result) noexcept {
        auto& evidence = result.emplace();
        evidence.kind = 2;
        evidence.claim = {90, 2, 1, memory::Meaning::number, 1};
        evidence.channel = memory::Channel::participation;
        evidence.role = memory::Role::support;
        evidence.observed = input.terminal.request.key.due;
        evidence.confidence = 80;
        evidence.relevance = 10;
        if (input.terminal.receipt.intervention == static_cast<U>(production::Outcome::unfavorable))
            evidence.interpretation = 30;
        return true;
    };
    return p;
}

inline bool study_start(Campaign& c, const Policy& p, U meter) {
    Campaign base, legacy;
    const auto spec = study_catalog();
    const std::array known{std::pair{buyer, destination}, std::pair{buyer, second_source}, std::pair{buyer, market}};
    if (!seed_inventory(base, p, 6, 8, 0, false, {}, meter, known)) return false;
    auto gift = personal_fixture::gift(1, 1, 1, buyer, false);
    std::get<AgendaTransfer>(gift.payload).provenance = 97;
    if (base.schedule(gift) != completed) return false;
    until(base, 1);
    Migration report{};
    if (legacy.enable_initiative(base.serialize_once(), inventory_profile(), p, spec, branch,
            report, config().limits) != ok ||
        c.enable_adaptation(legacy.serialize_once(), inventory_profile(), p, spec, branch,
            pack, report, config().limits) != ok) return false;
    auto demand = operation(freight::Operation::need);
    demand.scope = market;
    demand.account = destination;
    demand.quantity = 8;
    demand.terms = 1;
    return c.provision(c.last_agenda_id() + 1, 3, buyer, demand) == completed;
}
} // namespace adaptation_fixture
