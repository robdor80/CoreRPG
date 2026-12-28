#pragma once
#include "psychology_internal.hpp"
#include "social_recovery.hpp"

namespace bond_fixture {
using namespace adaptation_fixture;
namespace b = corerpg::psych::detail::bonds;
using Engine = corerpg::psych::detail::Root;
using Verb = b::Verb;
using Bond = b::Bond;
constexpr b::Key ab{1, 1, 2};
constexpr std::array modes{b::Mode{RelationKind{51}, 1, 6, 1}};

struct Source final : b::Authority {
    bool enabled = true, communicate = true, community = false;
    U denied_historical_act{};
    std::map<U, std::pair<U, b::Vital>> facts;
    b::Fact add(U tick, U serial, std::vector<U> people, std::uint8_t cause = 1) {
        b::Vital v{cause, 41, 900, serial, std::move(people)};
        facts.emplace(serial, std::pair{tick, v});
        return std::make_shared<const b::Vital>(v);
    }
    Source() {
        add(15, 101, {1});
        add(15, 102, {1, 2});
        add(6, 103, {1}, 2);
        add(7, 104, {1}, 3);
        add(16, 105, {1});
        add(15, 106, {4});
        add(15, 107, {1, 2, 4, 5});
    }
    bool reconsider(EntityId, EntityId, const ai::Candidate& option) const noexcept override {
        return option.signals[memory_signal] +
                   option.signals[static_cast<std::size_t>(ai::Signal::personality)] <
               0;
    }
    std::optional<b::Key> dependency(EntityId, const org::Act& act) const noexcept override {
        if (act.scope == market && act.subject == stranger &&
            act.value == static_cast<U>(org::Permission::registry))
            return ab;
        return {};
    }
    bool available(Lineage l) const noexcept override {
        return enabled && l == branch;
    }
    bool member(EntityId actor, typed::TypeId) const noexcept override {
        return actor == learner || actor == helper || actor == stranger || actor == buyer ||
               (community && actor == seller);
    }
    bool permits(Lineage l, AgendaKey, EntityId actor, const Bond& v,
                 bool historical) const noexcept override {
        if (!available(l))
            return false;
        if (v.verb != Verb::notice && v.verb != Verb::correct)
            return true;
        return (historical || communicate) && v.x == market.value() &&
               (v.reason != 5 || (actor == market && v.key == ab));
    }
    bool organization_allowed(Lineage l, const AgendaRequest& r, bool historical) const noexcept override {
        return available(l) && std::holds_alternative<org::Payload>(r.payload) &&
               (!historical || r.key.id != denied_historical_act);
    }
    bool verifies(Lineage l, AgendaKey k, EntityId actor, const b::Vital& v,
                  bool) const noexcept override {
        const auto i = facts.find(v.serial);
        return available(l) && actor == market && i != facts.end() && i->second.first == k.due &&
               i->second.second == v;
    }
};
// These are ordinary I6 projects in the test pack. A shared living
// arrangement needs an assessment of trust. A care visit uses a separate
// skill and the routine obligation is individual. Only action 6 has terms.
inline Policy household() {
    auto p = social_recovery::community();
    p.descriptor.kinds = {1, 2, 3, 4, 5, 6, 7};
    auto& ai = *p.autonomy_rules;
    ai.manifest.push_back('H');
    const auto shared = ai.procedures.back();
    const auto option = ai.catalog.back();
    for (unsigned action = 7; action <= 9; ++action) {
        auto procedure = shared;
        auto rule = option;
        rule.action = procedure.action = action;
        procedure.provenance += action - 6;
        if (action != 7)
            rule.remembered_kind = 1;
        if (action == 9) {
            procedure.contact = ai::Contact::individual;
            procedure.participants = 1;
        }
        ai.procedures.push_back(procedure);
        ai.catalog.push_back(rule);
    }
    return p;
}
inline initiative::Catalog obligations() {
    auto spec = social_recovery::invitation();
    spec.manifest.push_back('H');
    for (unsigned i = 2; i <= 4; ++i) {
        spec.rules.push_back(
            {i, 1, 5 + i, 4, market, seller, initiative::Trigger::memory, i + 3, i, 35, 6, 8});
        spec.tasks.push_back({i, 1, initiative::Domain::activity, 5 + i, 1, true});
    }
    return spec;
}
inline Policy unavailable() {
    auto p = social_recovery::community();
    p.autonomy_rules->manifest.push_back('U');
    p.autonomy_rules->permit = [](const WorldState&, EntityId person, const ai::Key&,
                                  U tick) noexcept { return person != seller || tick < 11; };
    return p;
}
inline auto incident(Campaign& c) {
    auto r = personal_fixture::gift(c.last_agenda_id() + 1, 10, 2, buyer, false);
    auto& t = std::get<AgendaTransfer>(r.payload);
    r.actor = t.source = seller;
    t.provenance = 97;
    r.lifecycle->expires_at.reset();
    r.lifecycle->recipients = {buyer};
    return c.schedule(r);
}
struct Fixture {
    typed::Profile profile = inventory_profile();
    U cut{};
    Policy p = project_policy();
    initiative::Catalog catalog = two_sessions();
    std::shared_ptr<Source> authority = std::make_shared<Source>();
    std::shared_ptr<const b::Seal> seal;
    b::Config settings() const {
        return {profile, p, catalog, branch, pack, cut, config().limits};
    }
    auto activate(Campaign& c, const Bytes& bytes) {
        return Engine::activate(c, bytes, settings(), modes, authority, 1, seal);
    }
    auto restore(Campaign& c, const Bytes& bytes) const {
        return Engine::restore_bonds(c, bytes, settings(), seal);
    }
};
inline auto issue(Campaign& c, U actor, const auto& command, U id = 0, U notice = 0) {
    return Engine::commit(c, {c.now(), AgendaClass::control, id}, EntityId{actor}, command, {},
                          nullptr, notice);
}
} // namespace bond_fixture
