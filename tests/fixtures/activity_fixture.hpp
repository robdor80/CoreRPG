#pragma once
#include "autonomy_fixture.hpp"

namespace activity_fixture {
using namespace autonomy_fixture;
inline constexpr std::array pair{helper, learner};
inline constexpr auto experience = static_cast<std::size_t>(ai::Signal::experience);
inline constexpr auto memory_signal = static_cast<std::size_t>(ai::Signal::memory);
inline Policy workshop(bool accepts = true, U revoke = UINT64_MAX) {
    auto p = autonomy_fixture::policy();
    auto &rules = *p.autonomy_rules;
    rules.version = 3;
    rules.manifest = {'W', static_cast<unsigned char>(accepts), static_cast<unsigned char>(revoke)};
    ai::Rule practice;
    practice.version = practice.action = 1;
    practice.objective = 2;
    practice.personality = 1;
    practice.aptitude = 5;
    practice.competence = 6;
    practice.interest = 1;
    practice.need = 8;
    practice.end = 40;
    auto follow = practice;
    follow.action = 2;
    follow.remembered_kind = 4;
    follow.weights[experience] = 100;
    follow.weights[memory_signal] = 1;
    rules.catalog = {practice, follow};
    rules.initial_site = [](EntityId) noexcept { return reporter; };
    rules.consent = [](EntityId, EntityId, ai::Contact, const ai::Candidate &c) noexcept {
        return c.signals[static_cast<std::size_t>(ai::Signal::interest)] > 0 &&
               c.signals[static_cast<std::size_t>(ai::Signal::personality)] >= 0;
    };
    if (!accepts)
        rules.consent = [](EntityId actor, EntityId, ai::Contact, const ai::Candidate &) noexcept {
            return actor != helper;
        };
    if (revoke != UINT64_MAX)
        rules.permit = [](const WorldState &, EntityId actor, const ai::Key &, U tick) noexcept {
            return actor != helper || tick < 6;
        };
    ai::Procedure method{1, 12, 7, 15, ai::Contact::cooperation, 2, reporter, witness, stranger, 2, 1,
        {{2, 2, helper, 1, "stock", "stock", false, true},
         {3, 4, stranger, 1, "stock", "stock", true}}};
    rules.procedures = {method};
    p.propose = [](const Input &in, Proposal &q) noexcept {
        const auto *t = transfer(in.terminal.request);
        if (!t) {
            q.values[q.count++] = {{8}, 25};
            return true;
        }
        if (t->action_kind == 1) {
            if (!personal_fixture::propose(in, q)) return false;
            q.values[0].amount = in.recipient == helper ? 2 : 1;
            q.interests[0].amount = in.recipient == helper ? 20 : 32;
        } else if (t->action_kind == 2) {
            q.values[q.count++] = {{1}, 3};
            q.values[q.count++] = {{6}, in.recipient == helper ? 1 : 4};
            q.values[q.count++] = {{8}, 12};
        }
        return true;
    };
    return p;
}

inline void prepare(Campaign &c, const Policy &p, U seats = 2, bool knows = true, U supplies = 2, bool organizations = false) {
    WorldState world;
    Timeline timeline;
    RandomStreams rng{42};
    std::vector<typed::EntityEnrollment> people;
    const std::array props{typed::InitialProperty{stock, amount(1000)}};
    for (int i = 0; i < (organizations ? 11 : 5); ++i)
        people.push_back({world.create_entity(), person, typed::Lifecycle::active, props});
    for (auto actor : pair)
        for (auto other : {helper, learner, reporter, stranger, witness})
            if (other != actor && (knows || other != witness))
                (void)world.learn_fact(actor, FactKey{other});
    if (organizations) {
        (void)world.add_relation({helper, RelationKind{51}, learner});
        (void)world.add_relation({learner, RelationKind{51}, helper});
    }
    if (typed::TypedState::activate(world, timeline, schema(), people) != typed::StateStatus::ok)
        throw std::runtime_error("activate");
    auto source = Persistence::capture(world, rng);
    const auto created = c.create(source, config(), profile(), p, branch);
    if (created != ok) throw std::runtime_error("create activity " + std::to_string(int(created)));
    send(c, 1, 1, {helper, learner});
    for (auto resource : {helper, stranger, witness}) {
        AgendaRequest r;
        r.key = {2, AgendaClass::autonomous, c.last_agenda_id() + 1};
        r.actor = helper;
        auto &op = r.payload.emplace<AgendaCommitmentStep>().operation;
        op.operation = CommitmentOperation::register_resource;
        op.resource = resource;
        op.quantity = resource == witness ? seats : resource == helper ? supplies : 1;
        op.principal = 12;
        op.authority = 7;
        op.provenance = 90;
        if (c.schedule(r) != completed) throw std::runtime_error("register");
    }
    for (auto actor : pair)
        if (c.wake(actor, c.last_agenda_id() + 1, 3, DecisionTrigger::opportunity) != completed)
            throw std::runtime_error("wake");
    if (c.advance(3).status != completed) throw std::runtime_error("prepare");
}

inline void start(Campaign &c) {
    const auto status = c.undertake(c.last_agenda_id() + 1, learner, pair);
    if (status != completed) throw std::runtime_error("admission " + std::to_string(int(status)));
}
} // namespace activity_fixture
