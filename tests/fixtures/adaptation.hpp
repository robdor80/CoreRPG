#pragma once
#include "initiative_active.hpp"

namespace adaptation_fixture {
using namespace initiative_fixture;
inline constexpr std::array<std::uint8_t, 3> pack{40, 'A', 1};
enum class Case { before, after, revoked, temporary, shift, uncovered, absent, late };

inline Policy workshop_policy(Case scenario, char setting = 'S') {
    auto p = project_policy();
    auto& ai = *p.autonomy_rules;
    ai.manifest.push_back(static_cast<unsigned char>(setting));
    ai.manifest.push_back(static_cast<unsigned char>(scenario));
    ai.catalog.back().cost = 10;
    ai.catalog.back().weights[static_cast<std::size_t>(ai::Signal::cost)] = 10;
    auto& repair = ai.procedures.back();
    repair.recipe_version = 1;
    repair.stages = {{3, 2}, {7, 2}};
    repair.stages[0].operation = production::Operation::sink;
    repair.stages[0].materials = {{destination, 2, true}};
    repair.stages[1].materials = {{destination, 1, true}, {second_source, 1, false}};
    if (scenario >= Case::shift) {
        auto& seat = p.organization_rules->posts[1];
        seat.action = 6;
        seat.automatic_work = true;
        seat.qualification = 88;
        seat.candidates = {helper, learner, stranger};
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
        for (auto item : {destination, second_source}) known.emplace_back(person, item);
    if (!seed_inventory(base, p, 6, 8, 0, false, {}, 0, known)) return false;
    const bool shift = scenario >= Case::shift;
    for (auto actor : {buyer, helper, learner, stranger}) {
        if (!shift && actor != buyer) continue;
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
            if (actor == stranger || (actor == learner && scenario == Case::uncovered)) continue;
            const auto evaluation = queue(c, 2, buyer, {Op::assess, workshop_unit, actor, {}, enrollment, 0, 1});
            const U when = actor == learner && scenario == Case::late ? 12 : 2;
            queue(c, when, buyer, {Op::certify, workshop_unit, actor, {}, evaluation, 0, 88});
        }
        queue(c, 3, buyer, {Op::appoint, support_post, helper, {}, 0, 0, 0, {3, 80}});
        queue(c, 3, buyer, {Op::review, support_post, {}, {}, 0, 0, 0, {3, 80}});
        const U back = scenario == Case::shift ? 19 : 80;
        queue(c, 8, helper, {Op::absence, workshop_unit, helper, {}, 0, 0, 9, {8, back}});
        if (scenario == Case::late) queue(c, 12, buyer, {Op::review, support_post, {}, {}, 0, 0, 0, {12, 80}});
        return true;
    }
    const U due = scenario == Case::before ? 4 : 7;
    return c.wake(buyer, c.last_agenda_id() + 1, 2, DecisionTrigger::opportunity) == completed &&
        c.wake(buyer, c.last_agenda_id() + 1, due, DecisionTrigger::need) == completed &&
        c.wake(buyer, c.last_agenda_id() + 1, due, DecisionTrigger::permission) == completed &&
        c.wake(buyer, c.last_agenda_id() + 1, due, DecisionTrigger::need) == completed;
}
} // namespace adaptation_fixture
