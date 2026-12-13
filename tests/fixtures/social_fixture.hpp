#pragma once
#include "memory_fixture.hpp"
namespace social_fixture {
using namespace memory_fixture;
namespace so = corerpg::psych::social;
inline Policy wire(bool upgrade = false) {
    auto p = remembered();
    if (!upgrade) {
        p.memory_rules->manifest = {'P'};
        p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
            const auto &r = in.terminal.request;
            auto &o = out.emplace();
            o.claim = {90, 1, 1};
            o.source = in.recipient;
            o.participant = in.recipient == donor ? recipient : donor;
            o.occurred = o.observed = r.key.due;
            o.kind = static_cast<std::uint16_t>(transfer(r)->action_kind);
            o.interpretation = -3;
            o.channel = Channel::participation;
            o.role = Role::support;
            o.relevance = 50;
            o.precision = 7;
            o.confidence = 42;
            o.decay = 1;
            return true;
        };
    }
    auto &s = p.social_rules.emplace();
    s.version = 1;
    s.manifest = {'S'};
    s.axes = {{"test.pack:trust", "test.pack:work", "test.pack:points", Access::personal}};
    s.definitions = {{"test.pack:learn", 1, Access::personal}};
    s.reserve = [](const AgendaRequest &r, EntityId) noexcept {
        return transfer(r)->action_kind == 1 ? so::Plan{1, 1, true} : so::Plan{};
    };
    s.evaluate = [](const so::Experience &x, so::Effects &q) noexcept {
        if (!x.observation.participant.is_valid())
            return true;
        q.edits[q.count++] = {1, so::Operation::add, 3};
        if (x.observation.kind == 1) {
            auto &g = q.objective.emplace().goal;
            g.definition = 1;
            g.priority = 8;
            g.links[g.count++] = {so::Link::entity, x.observation.participant.value()};
        } else
            q.objective = so::Change{1, {0, -2, so::State::suspended}};
        return true;
    };
    s.grant = [](const WorldState &, EntityId principal, EntityId owner, Use use, Access) noexcept -> U {
        return (principal == owner && use == Use::owner) || (principal == donor && use == Use::inspection);
    };
    s.recognizes = [](const WorldState &, EntityId, EntityId target, Use, Access) noexcept {
        return target == recipient || target == donor;
    };
    return p;
}
inline Bytes vector(std::string name) {
    return golden(name, "social");
}
} // namespace social_fixture
