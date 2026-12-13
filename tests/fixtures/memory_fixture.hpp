#pragma once
#include "psychology_fixture.hpp"

namespace memory_fixture {
using namespace personal_fixture;
using namespace corerpg::psych::memory;

inline Policy remembered(bool books = false) {
    auto p = policy(books);
    p.memory_rules = Rules{1,
                           {'M'},
                           1,
                           [](const AgendaRequest &, EntityId) noexcept { return Access::personal; },
                           [](const Input &in, std::optional<Observation> &out) noexcept {
                               const auto &r = in.terminal.request;
                               auto &o = out.emplace();
                               o.claim = {90, 1, 1};
                               o.source = in.recipient;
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
                           },
                           [](const WorldState &, EntityId reader, EntityId owner, Use use, Access) noexcept {
                               return (use == Use::owner && reader == owner) ||
                                      (use == Use::inspection && reader == donor);
                           }};
    return p;
}
inline Bytes image(std::string name) { return personal_fixture::golden(name, "memory"); }
} // namespace memory_fixture
