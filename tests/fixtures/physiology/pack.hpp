#pragma once
#include "../social_fixture.hpp"

namespace physiology_fixture {
using namespace personal_fixture;
namespace bio = corerpg::psych::body;
inline constexpr auto attention = "test.pack:attention";
inline constexpr auto manual = "test.pack:manual";
inline constexpr auto fatigue = "test.pack:fatigue";
inline constexpr auto food = "test.pack:deficit";
inline constexpr auto injury = "test.pack:impairment";
inline constexpr auto lasting = "test.pack:restriction";
inline constexpr auto stress = "test.pack:strain";
inline constexpr auto unit = "test.pack:points";
inline constexpr unsigned subsystem = 91;
inline bool permission = true;
inline bool technical = false;
inline bio::Rules rules() {
    bio::Rules r;
    r.version = 1;
    r.manifest = {'F'};
    r.catalog = {{"test.pack:field",
                  1,
                  1,
                  {{food, unit, 1, 0, 1000, 100, 1, 10},
                   {injury, unit, 1, 0, 500, 0, 0, 10},
                   {lasting, unit, 1, 0, 500, 0, 0, 0},
                   {stress, unit, 1, 0, 1000, 0, 0, 12}},
                  {{attention, 5, 5000, 100, {0, 0, 0, -1}, -1, 10},
                   {manual, 5, 5000, 100, {-1, -2, -4, 0}, 0, 10}},
                  subsystem,
                  fatigue,
                  unit,
                  1}};
    r.enroll = [](const AgendaRequest& a, EntityId) noexcept -> bio::Key {
        return transfer(a)->action_kind == 1;
    };
    r.apply = [](const AgendaRecord& e, EntityId who, bio::Key, bio::Effects& q) noexcept {
        const auto& t = *transfer(e.request);
        if (who == t.target && t.action_kind == 2 && t.magnitude == 1) {
            q.entries[q.count++] = {1, -40};
            q.entries[q.count++] = {4, 10, -2};
        }
        return true;
    };
    r.grant = [](const WorldState&, EntityId principal, EntityId owner, bio::Use use,
                 std::string_view key, U tick) noexcept {
        if (use == bio::Use::professional)
            return permission && principal == EntityId{3} && owner == EntityId{2} &&
                   key == attention && tick < 50;
        return use == bio::Use::inspection ? principal == donor : principal == owner;
    };
    return r;
}
inline Policy pack() {
    auto p = social_fixture::wire();
    p.body_rules = rules();
    return p;
}
inline TemporalEnrollment anchor(EntityId owner, std::int64_t rate = 3, U dependency = 81) {
    return {{owner, subsystem}, {rate, 0, 1000, 1, true, 2, {30, 31}}, 0, {dependency}};
}
inline bool consent(const WorldState&, const TemporalEnrollment& e) noexcept {
    return e.identity.subsystem == subsystem && e.rule.enabled && e.rule.minimum == 0 &&
           e.rule.maximum <= 1000 && e.rule.rate >= -10 && e.rule.rate <= 10;
}
inline AgendaRequest effort(EntityId actor, U id, U due, std::int64_t rate, U dep = 81,
                            std::int64_t maximum = 1000) {
    AgendaRequest r;
    r.actor = actor;
    r.key = {due, AgendaClass::temporal_change, id};
    r.payload = AgendaTemporalChange{dep ? TemporalIdentity{} : TemporalIdentity{actor, subsystem},
                                     dep,
                                     rate,
                                     0,
                                     maximum,
                                     false,
                                     {},
                                     12,
                                     7,
                                     15};
    return r;
}
inline bool permit(const WorldState& w, const AgendaRequest& r,
                   const AgendaRecord* prior) noexcept {
    if (const auto* c = std::get_if<AgendaTemporalChange>(&r.payload))
        return c->principal == 12 && c->authority == 7 && c->provenance == 15 && c->rate >= -10 &&
               c->rate <= 10 && c->minimum == 0 && c->maximum <= 1000;
    return authorize(w, r, prior);
}
} // namespace physiology_fixture
