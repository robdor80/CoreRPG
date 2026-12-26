#pragma once
#include "adaptation.hpp"

namespace social_recovery {
using namespace adaptation_fixture;

// Each participant evaluates the same rule on their own signals. The caller
// supplies the incident and the population, never a response or an action.
inline Policy community(bool resilient = false, char setting = 'S') {
    auto p = project_policy();
    auto& ai = *p.autonomy_rules;
    ai.manifest.insert(ai.manifest.end(), {'B', static_cast<unsigned char>(setting)});
    auto& contact = ai.procedures.back();
    contact.contact = ai::Contact::cooperation;
    contact.participants = 2;
    contact.stages = {{setting == 'S' ? 2u : 3u, 3}, {2, 3}};
    auto& option = ai.catalog.back();
    option.personality = 1;
    option.interest = 1;
    option.remembered_kind = 2;
    option.destination = buyer;
    option.weights[memory_signal] = 1;
    option.weights[static_cast<std::size_t>(ai::Signal::interest)] = 1;
    ai.consent = [](EntityId, EntityId, ai::Contact, const ai::Candidate& candidate) noexcept {
        const auto& s = candidate.signals;
        return s[static_cast<std::size_t>(ai::Signal::interest)] > 0 &&
            s[static_cast<std::size_t>(ai::Signal::personality)] + s[memory_signal] >= 0;
    };
    p.descriptor.rules_manifest.push_back(resilient ? 'G' : 'O');
    const auto enroll = [](const Input& in, Proposal& q, int disposition) noexcept {
        const auto* t = personal_fixture::transfer(in.terminal.request);
        if (!t || t->action_kind != 1) return true;
        if (!personal_fixture::propose(in, q)) return false;
        q.values[0].amount = disposition;
        q.interests[0].amount = 32;
        return true;
    };
    p.propose = resilient ?
        +[](const Input& in, Proposal& q) noexcept { return decltype(enroll){}(in, q, 50); } :
        +[](const Input& in, Proposal& q) noexcept { return decltype(enroll){}(in, q, 5); };
    p.memory_rules->manifest.push_back('B');
    p.memory_rules->observe = [](const Input& in, std::optional<memory::Observation>& out) noexcept {
        const auto& request = in.terminal.request;
        const auto* t = personal_fixture::transfer(request);
        auto& o = out.emplace();
        o.occurred = o.observed = request.key.due;
        o.channel = memory::Channel::participation;
        o.role = memory::Role::support;
        o.confidence = 80;
        o.relevance = 10;
        o.kind = 1;
        if (t && (t->action_kind == 2 || t->action_kind == 4)) {
            o.kind = 2;
            o.participant = t->source;
            o.interpretation = t->action_kind == 2 ? -30 : 30;
        }
        o.claim = {90, o.kind, 1, memory::Meaning::number, o.interpretation};
        return true;
    };
    auto& social = *p.social_rules;
    social.manifest.push_back('B');
    social.reserve = [](const AgendaRequest& r, EntityId) noexcept {
        const auto* t = personal_fixture::transfer(r);
        return social::Plan{t && (t->action_kind == 2 || t->action_kind == 4) ? 2u : 0u};
    };
    social.evaluate = [](const social::Experience& x, social::Effects& effects) noexcept {
        if (x.observation.kind == 2) {
            effects.edits[effects.count++] = {1, social::Operation::set, 60};
            effects.edits[effects.count++] = {2, social::Operation::add, x.observation.interpretation};
        }
        return true;
    };
    return p;
}

inline initiative::Catalog invitation() {
    return {1, {'I', '7', 'B'},
        {{1, 1, 6, 4, market, seller, initiative::Trigger::memory, 3, 1, 35, 6, 8}},
        {{1, 1, initiative::Domain::activity, 6, 1, true}}, {}};
}

inline bool begin(Campaign& c, const Policy& p, bool conflict, const initiative::Catalog& spec) {
    Campaign original, legacy;
    const std::array known{std::pair{buyer, seller}, std::pair{seller, buyer}, std::pair{buyer, market}};
    if (!seed_inventory(original, p, 0, 8, 0, false, {}, 10, known)) return false;
    Migration report{};
    if (legacy.enable_initiative(original.serialize_once(), inventory_profile(), p, spec, branch,
            report, config().limits) != ok ||
        c.enable_adaptation(legacy.serialize_once(), inventory_profile(), p, spec, branch,
            pack, report, config().limits) != ok) return false;
    const auto fact = [&](U tick, U kind, EntityId source, EntityId target, EntityId witness_id) {
        auto r = personal_fixture::gift(c.last_agenda_id() + 1, tick, kind, target, false);
        auto& t = std::get<AgendaTransfer>(r.payload);
        r.actor = t.source = source;
        t.provenance = 97;
        r.lifecycle->recipients = {witness_id};
        return c.schedule(r) == completed;
    };
    return fact(1, 1, helper, buyer, buyer) && fact(1, 1, helper, seller, seller) &&
        fact(2, conflict ? 2 : 4, buyer, seller, seller) && fact(3, 3, buyer, seller, buyer);
}
} // namespace social_recovery
