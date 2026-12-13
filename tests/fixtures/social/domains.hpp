#pragma once
#include "../social_fixture.hpp"
#include <corerpg/context_builder.hpp>
namespace domains {
using namespace social_fixture;
inline constexpr EntityId helper{1}, learner{2}, reporter{3}, stranger{4}, witness{5};
inline constexpr auto ok = CampaignArchiveStatus::success;
inline U professional_epoch = 1;
inline bool known = true;
inline CampaignSnapshot initial() {
    WorldState w;
    Timeline timeline;
    RandomStreams rng{42};
    std::vector<typed::EntityEnrollment> people;
    const std::array props{typed::InitialProperty{stock, amount(1000)}};
    for (int i = 0; i < 5; ++i)
        people.push_back({w.create_entity(), person, typed::Lifecycle::active, props});
    if (typed::TypedState::activate(w, timeline, schema(), people) != typed::StateStatus::ok)
        throw std::runtime_error("domain");
    return Persistence::capture(w, rng);
}
inline AgendaRequest order(U id, U kind, std::initializer_list<EntityId> recipients = {learner}, U when = 0) {
    auto r = gift(id, when ? when : id, kind, learner);
    r.lifecycle->recipients = recipients;
    r.lifecycle->expires_at.reset();
    r.causes.clear();
    return r;
}
inline void send(Campaign &w, U id, U kind, std::initializer_list<EntityId> recipients = {learner}) {
    if (w.schedule(order(id, kind, recipients)) != TimelineStatus::completed ||
        w.advance(id).status != TimelineStatus::completed)
        throw std::runtime_error("delivery");
}
inline Policy domain(bool library = false) {
    auto p = remembered(library);
    p.descriptor.rules_manifest.push_back('S');
    for (unsigned i = 3; i <= 42; ++i)
        p.descriptor.kinds.push_back(i);
    p.select = [](const AgendaRequest &r, EntityId) noexcept -> std::optional<Selection> {
        return Selection{{1}, transfer(r)->action_kind == 1, true};
    };
    p.propose = [](const Input &in, Proposal &q) noexcept {
        const auto k = transfer(in.terminal.request)->action_kind;
        if (k == 1) {
            if (!propose(in, q))
                return false;
            q.values[0].amount = in.recipient == witness ? 5 : 1;
            q.interests[0].amount = 32;
        }
        if (k == 2 || k == 18) {
            if (!propose(in, q))
                return false;
            q.scores = 0;
        }
        return true;
    };
    auto &m = *p.memory_rules;
    m.manifest = {'D', static_cast<unsigned char>(library)};
    m.partition = [](const AgendaRequest &r, EntityId) noexcept {
        switch (transfer(r)->action_kind) {
        case 5:
        case 30:
            return Access::shared;
        case 31:
            return Access::restricted;
        case 21:
        case 22:
            return Access::professional;
        case 32:
            return Access{};
        default:
            return Access::personal;
        }
    };
    m.grant = [](const WorldState &, EntityId principal, EntityId owner, Use use, Access access) noexcept {
        return principal == owner ||
               (principal == reporter && access == Access::shared && use == Use::disclosure);
    };
    m.observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        const auto &r = in.terminal.request;
        auto k = static_cast<std::uint16_t>(transfer(r)->action_kind);
        o.kind = k == 31 ? 30 : k;
        o.claim = {90, o.kind, 1, Meaning::number, 1};
        o.channel = Channel::participation;
        o.participant = in.recipient == helper ? learner : helper;
        o.role = Role::support;
        o.observed = r.key.due;
        o.confidence = 80;
        o.relevance = 10;
        if (k == 2) {
            if (!in.previous || in.previous->values.empty())
                return false;
            o.channel = Channel::observation;
            o.relevance = static_cast<Grade>(10 + in.previous->values[0].effective());
            o.interpretation = in.previous->values[0].effective();
            o.decay = 10;
        }
        if (k == 3) {
            o.claim.predicate = 2;
            o.channel = Channel::testimony;
            o.reference = 2;
            o.source = learner;
            o.observed = 2;
        }
        if (k == 5 || k == 6 || k == 7) {
            o.channel = Channel::certified;
            o.source = helper;
            if (k == 5)
                o.claim.value = -1; // signed refusal attached to the consignment
            if (k == 7) {
                o.claim.predicate = 6;
                o.role = Role::oppose;
            }
        }
        if (k == 4)
            o.claim.value = 32; // communicated interest
        return true;
    };
    auto &s = p.social_rules.emplace();
    s.version = 1;
    s.manifest = {'V', static_cast<unsigned char>(library)};
    const std::string unit = library ? "test.pack:marks" : "test.pack:points";
    for (auto dim : {"affection", "affinity", "attraction", "conflict", "contact", "friendship", "reputation",
                     "respect", "rivalry", "romance", "trust", "trust", "trust", "trust"}) {
        std::string context = "test.pack:personal";
        const auto i = s.axes.size() + 1;
        if (i == 11)
            context = "test.pack:care";
        if (i == 12)
            context = "test.pack:delivery";
        if (i == 13)
            context = "test.pack:team";
        if (i == 14)
            context = "test.pack:work";
        s.axes.push_back({std::string{"test.pack:"} + dim, context, unit,
                          i >= 13 ? Access::professional : Access::personal, -100, 100, 0, true});
    }
    s.axes[3].duration = 3;
    s.axes[5].initial = -1;
    for (auto key : {"career", "learn", "play", "social", "work"})
        s.definitions.push_back({std::string{"test.pack:"} + key, 1,
                                 std::string_view(key) == "work" ? Access::professional : Access::personal});
    s.reserve = [](const AgendaRequest &r, EntityId) noexcept {
        const auto k = transfer(r)->action_kind;
        const bool create = k == 1 || (k >= 8 && k <= 11) || k == 18 || k == 21 || k == 23 || k == 24;
        return so::Plan{k == 2                                            ? 7U
                        : k == 21                                         ? 2U
                        : k == 1 || k == 3 || k == 4 || k == 6 || k == 18 ? 1U
                                                                          : 0U,
                        create ? 8U : 0U, create, k == 14};
    };
    s.evaluate = [](const so::Experience &x, so::Effects &q) noexcept {
        using enum so::Operation;
        const auto &o = x.observation;
        const auto k = o.kind;
        auto edit = [&](so::Key axis, std::int64_t n, so::Operation op = set) {
            q.edits[q.count++] = {axis, op, n};
        };
        auto goal = [&](so::Key key) -> so::Goal & {
            auto &g = q.objective.emplace().goal;
            g.definition = key;
            g.priority = 10;
            return g;
        };
        switch (k) {
        case 1:
            edit(5, 1);
            goal(2);
            break;
        case 2:
            edit(1, 7);
            edit(3, 0);
            edit(4, 3);
            edit(8, 20);
            edit(9, 8);
            edit(11, -5);
            edit(12, x.profile.values[0].effective() * 10, add);
            break;
        case 3:
            edit(7, 2, add);
            break;
        case 4:
            if (x.profile.interests[0].value == o.claim.value)
                edit(2, 8);
            break;
        case 6:
            edit(10, 0, unknown);
            break;
        case 7:
            if (x.belief.stance == Stance::doubts)
                edit(10, -5);
            break;
        case 8:
            goal(1);
            break;
        case 9:
            goal(3).end = x.now + 2;
            break;
        case 10:
            goal(4);
            break;
        case 11:
            goal(2);
            break;
        case 12:
            q.objective = so::Change{1, {0, 1000}};
            break;
        case 13:
            q.objective = so::Change{1, {0, 1000, so::State::suspended}};
            break;
        case 14:
            q.objective = so::Change{1, {0, 1000}};
            break;
        case 15:
            q.objective = so::Change{1, {0, 1000, so::State::achieved}};
            break;
        case 16:
            q.objective = so::Change{2, {0, -1000, so::State::retired}};
            break;
        case 17:
            edit(12, INT64_MAX, add);
            break;
        case 18:
        case 23: {
            edit(5, 1, add);
            auto &g = goal(2);
            g.links[g.count++] = {so::Link::entity, o.participant.value()};
            g.links[g.count++] = {so::Link::definition, 2};
            g.links[g.count++] = {so::Link::evidence, k == 18 ? 999U : 1U};
            break;
        }
        case 19:
            edit(12, 99, add);
            break;
        case 20:
            edit(12, -100, add);
            break;
        case 21:
            edit(13, 1);
            edit(14, 3);
            goal(5);
            break;
        case 22:
            edit(14, -2, add);
            break;
        case 24:
            goal(1).priority = 1001;
            break;
        case 25:
            q.objective = so::Change{UINT64_MAX, {0, 9}};
            break;
        default:
            break;
        }
        return true;
    };
    s.grant = [](const WorldState &, EntityId principal, EntityId owner, Use use, Access) noexcept -> U {
        if (use == Use::owner && principal == owner)
            return 1;
        if (use == Use::inspection && principal == helper)
            return 1;
        if (use == Use::professional && principal == reporter)
            return professional_epoch;
        return 0;
    };
    s.recognizes = [](const WorldState &, EntityId, EntityId id, Use, Access) noexcept {
        return known && (id == helper || id == learner);
    };
    return p;
}
inline so::Opinion opinion(const Campaign &w, EntityId owner, so::Key axis, EntityId target = helper) {
    auto page =
        w.social_view(owner, owner, {Access::personal, Use::owner, so::Kind::opinions, target, axis}).value();
    return std::get<so::Opinion>(page.items()[0]);
}
inline std::vector<so::Aim> aims(const Campaign &w, so::Kind kind = so::Kind::active) {
    auto page = w.social_view(learner, learner, {Access::personal, Use::owner, kind});
    std::vector<so::Aim> out;
    if (page)
        for (auto &v : page->items())
            out.push_back(std::get<so::Aim>(v));
    return out;
}
} // namespace domains
