// Focal UD-03.07 P01.3 regression. The inherited Source is a fixture only;
// it does not certify a production source or G1.
#include "fixtures/bonds.hpp"
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace {
using namespace bond_fixture;
using Life = typed::Lifecycle;
using enum TimelineStatus;

void check(bool good, std::source_location where = std::source_location::current()) {
    if (!good) throw std::runtime_error("lifecycle invariant, line " + std::to_string(where.line()));
}

void table() {
    using typed::detail::LifecycleTransitionMode;
    using typed::detail::valid_lifecycle_transition;
    // Explicit independent truth table: zero, active, inactive, deceased, 4.
    constexpr bool legacy[5][5] = {
        {}, {false, true, true, true, false}, {false, true, true, true, false}, {}, {} };
    constexpr bool protected_fact[5][5] = {
        {}, {false, false, true, true, false}, {false, true, false, true, false}, {}, {} };
    for (unsigned from = 0; from < 5; ++from)
        for (unsigned to = 0; to < 5; ++to) {
            check(valid_lifecycle_transition(Life(from), Life(to), LifecycleTransitionMode::legacy) == legacy[from][to]);
            check(valid_lifecycle_transition(Life(from), Life(to), LifecycleTransitionMode::protected_fact) == protected_fact[from][to]);
        }
}

void legacy_writers() {
    for (bool composite : {false, true}) {
        WorldState world;
        Timeline timeline;
        const auto actor = world.create_entity(), subject = world.create_entity();
        auto profile = personal_fixture::schema();
        if (!composite) {
            profile.validator = [](const typed::DomainValidation&) { return true; };
            profile.composite_validator = nullptr;
            profile.dependency_projection.reset();
        }
        const auto value = personal_fixture::amount(10);
        const std::array props{typed::InitialProperty{personal_fixture::stock, value}};
        const std::array enrollment{
            typed::EntityEnrollment{actor, personal_fixture::person, Life::active, props},
            typed::EntityEnrollment{subject, personal_fixture::person, Life::active, props}};
        check(typed::TypedState::activate(world, timeline, profile, enrollment) == typed::StateStatus::ok);
        U request = 1;
        const auto write = [&](Life target, typed::StateStatus expected, Life final_state) {
            const auto prior = world.revision();
            typed::StateStatus result;
            if (composite) {
                const std::array<typed::EntityTarget, 2> scope{actor, subject};
                const std::array<typed::CompositeEffect, 1> effects{
                    typed::EditEntity{subject, typed::TransitionLifecycle{target}}};
                result = typed::TypedState::apply(world, typed::CompositeTransaction{1,
                    profile.campaign, request++, 1, actor, 1, 1, prior, 1, scope, {}, effects}).status;
            } else {
                const std::array effects{typed::Effect{subject, typed::TransitionLifecycle{target}}};
                result = typed::TypedState::apply(world, typed::Transaction{1, profile.campaign,
                    request++, 1, actor, 1, 1, prior, effects}).status;
            }
            check(result == expected);
            check(world.revision() == prior + unsigned(expected == typed::StateStatus::ok));
            check(typed::TypedState::entity(world, subject)->lifecycle == final_state);
        };
        using enum typed::StateStatus;
        write(Life::active, ok, Life::active);
        write(Life::inactive, ok, Life::inactive);
        write(Life::inactive, ok, Life::inactive);
        write(Life::active, ok, Life::active);
        write(Life(4), invalid_lifecycle, Life::active);
        write(Life::deceased, ok, Life::deceased);
        write(Life::active, invalid_lifecycle, Life::deceased);
    }
}

void seed(Fixture& f, Campaign& c) {
    Campaign base, old, source;
    Migration m{};
    check(seed_inventory(base, f.p));
    check(old.enable_initiative(base.serialize_once(), f.profile, f.p, f.catalog, branch, m,
                                config().limits) == ok);
    check(source.enable_adaptation(old.serialize_once(), f.profile, f.p, f.catalog, branch, pack, m,
                                   config().limits) == ok);
    for (auto actor : {learner, helper, stranger})
        queue(source, 1, buyer, {Op::affiliate, market, actor, {}, 0, 0, 1});
    until(source, 1);
    check(f.activate(c, source.serialize_once()) == ok);
}

void fences_and_terminal() {
    Fixture f;
    Campaign c;
    seed(f, c);
    const auto old = c.serialize_once();
    const auto try_change = [&](typed::EntityTarget target) {
        const std::array<typed::EntityTarget, 2> scope{learner, target};
        const std::array<typed::CompositeEffect, 1> changes{
            typed::EditEntity{target, typed::TransitionLifecycle{Life::inactive}}};
        const typed::CompositeTransaction tx{1, personal_fixture::campaign, 103, 12, learner,
            7, 15, c.revision(), 8, scope, {}, changes};
        check(Engine::inspect(c).protected_edit(tx));
        check(c.apply(tx).status == typed::StateStatus::read_only);
        check(c.serialize_once() == old);
    };
    try_change(helper);
    // No alias through a local ID, including a creation in the same request.
    const typed::LocalEntity local{1};
    const std::array<typed::EntityTarget, 2> scope{learner, local};
    const std::array<typed::CompositeEffect, 2> local_changes{
        typed::CreateEntity{local, personal_fixture::person, Life::active, {}},
        typed::EditEntity{local, typed::TransitionLifecycle{Life::inactive}}};
    const typed::CompositeTransaction local_tx{1, personal_fixture::campaign, 104, 12, learner,
        7, 15, c.revision(), 8, scope, {}, local_changes};
    check(Engine::inspect(c).protected_edit(local_tx));
    check(c.apply(local_tx).status == typed::StateStatus::read_only);
    check(c.serialize_once() == old);

    // Negative control: an ordinary nonmember is not fenced by the vital rule.
    // Simulate inconsistent authority/projection in this isolated fixture only;
    // the transaction must not publish a lifecycle change to the new member.
    const std::array<typed::EntityTarget, 2> nonmember_scope{learner, seller};
    const std::array<typed::CompositeEffect, 1> nonmember_changes{
        typed::EditEntity{seller, typed::TransitionLifecycle{Life::inactive}}};
    const typed::CompositeTransaction nonmember_tx{1, personal_fixture::campaign, 105, 12,
        learner, 7, 15, c.revision(), 8, nonmember_scope, {}, nonmember_changes};
    check(!Engine::inspect(c).protected_edit(nonmember_tx));
    f.authority->community = true;
    try_change(seller);
    f.authority->community = false;

    const auto life = [&](U id, Life expected) {
        const auto& root = Engine::inspect(c);
        const auto* projected = root.ledger.lives.get(id);
        const auto* row = root.state().entity(EntityId{id});
        check(projected && row && *projected == expected && row->lifecycle == expected);
    };
    until(c, 6);
    const auto reserve = Engine::inspect(c).ledger.bytes;
    const auto absence = std::make_shared<const b::Vital>(f.authority->facts.at(103).second);
    const AgendaKey when{6, AgendaClass::control, 0};
    const auto inactive = Engine::commit(c, when, market, absence);
    check(inactive.status == completed);
    life(1, Life::inactive);
    life(2, Life::active);
    check(Engine::inspect(c).ledger.bytes == reserve);
    const auto absent = c.serialize_once();
    const auto another_absence = f.authority->add(6, 201, {1}, 2);
    check(Engine::commit(c, when, market, another_absence).status == invalid_request);
    const auto invalid = f.authority->add(6, 202, {2}, 4);
    check(Engine::commit(c, when, market, invalid).status == invalid_request);
    const auto replay = Engine::commit(c, when, market, absence);
    check(replay.status == no_change && replay.id == inactive.id && replay.receipt == inactive.receipt);
    check(c.serialize_once() == absent);

    // One fact, two subjects initially in different living states.
    const auto terminal_fact = f.authority->add(6, 203, {1, 2}, 1);
    const auto terminal = Engine::commit(c, when, market, terminal_fact);
    check(terminal.status == completed);
    life(1, Life::deceased);
    life(2, Life::deceased);
    check(Engine::inspect(c).ledger.bytes == reserve - 216);
    const auto confirmed = c.serialize_once();
    const auto returned = f.authority->add(6, 204, {1}, 3);
    const auto another_death = f.authority->add(6, 205, {2}, 1);
    check(Engine::commit(c, when, market, returned).status == invalid_request);
    check(Engine::commit(c, when, market, another_death).status == invalid_request);
    check(c.serialize_once() == confirmed);
    check(f.restore(c, confirmed) == ok);
    life(1, Life::deceased);
    life(2, Life::deceased);
    const auto terminal_replay = Engine::commit(c, when, market, terminal_fact);
    check(terminal_replay.status == no_change && terminal_replay.id == terminal.id &&
          terminal_replay.receipt == terminal.receipt && c.serialize_once() == confirmed);
}
} // namespace

int main() {
    try {
        table();
        std::cout << "transition truth table: 50 comparisons PASS\n";
        legacy_writers();
        std::cout << "legacy typed and composite writers: 14 transitions PASS\n";
        fences_and_terminal();
        std::cout << "protected fences, mixed terminal, exact replay and restore: PASS (controlled fixture)\n";
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
