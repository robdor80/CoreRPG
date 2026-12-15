#pragma once
#include "psychology_internal.hpp"

namespace corerpg::psych::detail::organizational {
using namespace corerpg::organization;
const Unit *unit(const Rules &, EntityId) noexcept;
const Post *post(const Rules &, EntityId) noexcept;
bool inside(const Rules &, EntityId child, EntityId ancestor) noexcept;
bool during(CommitmentWindow, U tick) noexcept;
bool active(const WorldState &, EntityId) noexcept;
const Act *act_of(const AgendaRecord *) noexcept;
const Act *accepted(const Timeline &, U id, Operation) noexcept;
struct Duty {
    EntityId person;
    U event{};
    CommitmentWindow window;
};
Duty duty(const Timeline &, U id) noexcept;
bool qualified(const Timeline &, const Organization &, EntityId, const Post &, U) noexcept;
bool affiliated(const WorldState &, const Rules &, const Organization &, EntityId, EntityId) noexcept;
template<class Index, class Key>
U get(const Index &index, const Key &key) noexcept {
    const auto *v = index.get(key);
    return v ? *v : 0;
}
const Continuity *continuity_for(const Rules &, EntityId) noexcept;
void describe_continuity(Bytes &, const Policy &);
bool absent_during(const Timeline &, const Organization &, EntityId, CommitmentWindow);
bool conflicting_duty(const Timeline &, const Organization &, EntityId, EntityId, CommitmentWindow);
std::int32_t candidate_score(const Root &, EntityId assessor, const Post &, const Continuity &, EntityId, U);
CandidateEvidence candidate_evidence(const Root &, const Post &, const Continuity &, EntityId, U) noexcept;
bool course_operational(const Root &, const Act &, U tick, bool check_busy);
bool supervised_available(const Root &, U assignment, const Post &, U tick);
} // namespace corerpg::psych::detail::organizational
