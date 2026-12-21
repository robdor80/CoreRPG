#include "psychology_internal.hpp"

namespace corerpg::psych::detail {
using namespace social;
namespace {
constexpr unsigned edge_bytes = 28, goal_bytes = 54, link_bytes = 9;
Slots slots(Plan p) {
    return {p.additions, p.create, p.create || p.resume};
}
bool valid(Plan p) {
    return p.additions <= 12 && p.references <= 8 && (!p.references || p.create) && !(p.create && p.resume);
}
bool linked(const Reference &ref, const Journal &j, const Rules &rules, Access access) {
    if (!ref.key)
        return false;
    switch (ref.kind) {
    case Link::entity:
        return std::ranges::any_of(j,
                                   [&](const Episode &e) { return e.fact.participant.value() == ref.key; });
    case Link::definition:
        return ref.key <= rules.definitions.size() && rules.definitions[ref.key - 1].access == access;
    case Link::evidence:
        return std::ranges::any_of(j, [&](const Episode &e) { return e.event == ref.key; });
    }
    return false;
}
bool change_goal(Portfolio &next, const Change &change, Plan plan, const Rules &rules, Access access,
                 U learned, U event, const auto &recognizes) {
    const auto &g = change.goal;
    if (g.priority < -1000 || g.priority > 1000 || g.state < social::State::active ||
        g.state > social::State::retired || g.count > plan.references)
        return false;
    for (unsigned i = g.count; i < g.links.size(); ++i)
        if (g.links[i] != Reference{})
            return false;
    if (!change.id) {
        if (!plan.create || !g.definition || g.definition > rules.definitions.size() ||
            rules.definitions[g.definition - 1].access != access || g.state != social::State::active ||
            (g.end && g.end <= learned) || next.goals.size() >= 16 || next.active >= 8)
            return false;
        for (unsigned i = 0; i < g.count; ++i)
            if ((i && g.links[i - 1] >= g.links[i]) || !recognizes(g.links[i]))
                return false;
        next.goals.push_back({g, next.goals.size() + 1, learned, event, event});
        ++next.active;
        return true;
    }
    if (change.id > next.goals.size() || g.count || g.definition || g.end || plan.create)
        return false;
    auto &row = next.goals[change.id - 1];
    auto &old = row.goal;
    if (old.state >= social::State::achieved || rules.definitions[old.definition - 1].access != access ||
        (old.state == g.state && old.priority == g.priority))
        return false;
    if (g.state == social::State::active && old.state != g.state) {
        if (!plan.resume || next.active >= 8 || (old.end && learned >= old.end))
            return false;
        ++next.active;
    } else if (old.state == social::State::active && old.state != g.state)
        --next.active;
    old.state = g.state;
    old.priority = g.priority;
    row.last = event;
    return true;
}
bool revise(Edge &edge, const Edit &edit, const Axis &axis, const Episode &cause) {
    auto amount = edit.amount;
    if (edit.operation == Operation::add) {
        if (axis.duration || edge.value == INT16_MIN)
            return false;
        const auto prior = edge.value;
        if ((prior > 0 && amount > INT64_MAX - prior) || (prior < 0 && amount < INT64_MIN - prior))
            return false;
        amount += prior;
    } else if (edit.operation == Operation::unknown) {
        if (amount)
            return false;
    } else if (edit.operation != Operation::set)
        return false;
    if (axis.duration > UINT64_MAX - cause.learned)
        return false;
    if (edit.operation == Operation::unknown)
        edge.value = INT16_MIN;
    else {
        if (!axis.saturate && (amount < axis.minimum || amount > axis.maximum))
            return false;
        edge.value = static_cast<std::int16_t>(std::clamp<std::int64_t>(amount, axis.minimum, axis.maximum));
    }
    edge.tick = cause.learned;
    edge.event = cause.event;
    return true;
}
} // namespace
U growth(Plan p) noexcept {
    return U(edge_bytes) * p.additions + goal_bytes * p.create + U(link_bytes) * p.references;
}
Plan Block::plan(const AgendaRequest &r, EntityId owner) const noexcept {
    if (!policy->social_rules || r.key.id <= society.activation || shelf(r, owner).second == Access{})
        return {};
    return policy->social_rules->reserve(r, owner);
}
const Portfolio *Society::find(EntityId owner) const noexcept {
    const auto *v = people.get(owner);
    return v ? v->get() : nullptr;
}
std::optional<Pressure> Society::pressure(EntityId owner, Plan plan, unsigned extra) const noexcept {
    const auto *p = find(owner);
    const auto *prior = reserved.get(owner);
    const auto held = prior ? *prior : Slots{};
    const auto cost = slots(plan);
    for (auto q : {Pressure{Quota::edges, p ? p->edges.size() : 0, held.edges, cost.edges, 64},
                   Pressure{Quota::objectives, p ? p->goals.size() : 0, held.goals, cost.goals, 16},
                   Pressure{Quota::active_states, p ? p->active : 0, held.active, cost.active, 8},
                   Pressure{Quota::objectives, goals, pending_goals, extra + cost.goals, 65536}})
        if (q.used + q.reserved + q.requested > q.limit)
            return q;
    return {};
}
bool Society::reserve(EntityId id, Plan p) {
    if (p == Plan{})
        return true;
    if (!valid(p) || pressure(id, p))
        return false;
    auto add = slots(p);
    if (auto *v = reserved.get(id)) {
        add.edges += v->edges;
        add.goals += v->goals;
        add.active += v->active;
    }
    reserved.put(id, add);
    pending_goals += p.create;
    reserved_bytes += growth(p);
    return true;
}
U Society::record(EntityId id, Plan p, PortfolioPtr next, bool replay) {
    if (p != Plan{}) {
        auto *v = reserved.get(id);
        auto n = slots(p);
        require(v && v->edges >= n.edges && v->goals >= n.goals && v->active >= n.active);
        Slots left{v->edges - n.edges, v->goals - n.goals, v->active - n.active};
        if (left.edges || left.goals || left.active)
            reserved.put(id, left);
        else
            reserved.erase(id);
        pending_goals -= p.create;
        reserved_bytes -= growth(p);
    }
    if (!next)
        return 0;
    const auto *old = find(id);
    const auto added = static_cast<unsigned>(next->edges.size() - (old ? old->edges.size() : 0));
    const bool created = next->goals.size() > (old ? old->goals.size() : 0);
    const auto bytes =
        added * edge_bytes + (created ? goal_bytes + link_bytes * next->goals.back().goal.count : 0);
    require(bytes <= growth(p));
    edges += added;
    goals += created;
    active = active - (old ? old->active : 0) + next->active;
    destinations = destinations - (old ? old->destinations : 0) + next->destinations;
    // Only the fresh replay index owns these mutable allocations. A failed
    // rebuild discards this entire tree before any snapshot can observe it.
    if (replay && old) {
        const auto &slot = *people.get(id);
        require(slot.use_count() == 1);
        *std::const_pointer_cast<Portfolio>(slot) = *next;
    } else {
        people.put(id, next);
    }
    return bytes;
}
bool Block::prepare_social(Decision &d, const AgendaRequest &r, EntityId owner) const {
    if (!policy->social_rules || r.key.id <= society.activation)
        return true;
    auto *profile = row(owner);
    if (!profile)
        profile = d.row.get();
    if (!profile)
        return true;
    const auto &rules = *policy->social_rules;
    const auto &journal = *d.journal;
    const auto &cause = journal.back();
    const auto &o = cause.fact;
    const auto access = shelf(r, owner).second;
    // Unverified and repeated transmissions remain I2 experiences, without another vote.
    if (o.channel == memory::Channel::rumor || o.channel == memory::Channel::testimony) {
        if (!cause.root.first || cause.withdrawn ||
            std::ranges::any_of(std::span{journal}.first(journal.size() - 1),
                                [&](const Episode &e) { return e.root == cause.root; }))
            return true;
    }
    Effects q;
    require(rules.evaluate({owner, *profile, access, o, cause.then, cause.learned}, q));
    if (!q.count && !q.objective)
        return true;
    if (q.count > q.edits.size())
        return false;
    auto cost = q.count;
    if (q.objective) {
        const auto &c = *q.objective;
        cost += 1 + c.goal.count;
        if (c.id) {
            const auto *prior = society.find(owner);
            if (prior && c.id <= prior->goals.size()) {
                const auto &g = prior->goals[c.id - 1].goal;
                cost += (g.state != c.goal.state && g.priority != c.goal.priority);
            }
        }
    }
    if (d.edits + cost > 62)
        return false;
    d.edits += cost;
    const auto p = plan(r, owner);
    const auto *old = society.find(owner);
    auto next = old ? std::make_shared<Portfolio>(*old) : std::make_shared<Portfolio>();
    unsigned additions = 0;
    for (unsigned i = 0; i < q.count; ++i) {
        auto e = q.edits[i];
        if (!o.participant.is_valid() || owner == o.participant || !e.axis || e.axis > rules.axes.size() ||
            (i && e.axis <= q.edits[i - 1].axis))
            return false;
        const auto &axis = rules.axes[e.axis - 1];
        if (axis.access != access)
            return false;
        auto &edges = next->edges;
        auto it = std::ranges::lower_bound(edges, std::pair{o.participant, e.axis}, {},
                                           [](const Edge &v) { return std::pair{v.target, v.axis}; });
        if (it == edges.end() || it->target != o.participant || it->axis != e.axis) {
            if (++additions > p.additions)
                return false;
            if ((it == edges.end() || it->target != o.participant) &&
                (it == edges.begin() || (it - 1)->target != o.participant))
                ++next->destinations;
            it = edges.insert(it, Edge{o.participant, e.axis, axis.initial.value_or(0)});
        }
        if (!revise(*it, e, axis, cause))
            return false;
    }
    if (q.objective && !change_goal(*next, *q.objective, p, rules, access,
            cause.learned, cause.event, [&](const auto &ref) { return linked(ref, journal, rules, access); }))
        return false;
    d.portfolio = next;
    return true;
}
U Block::initiative_goal(EntityId owner, Change change, Plan plan, U tick, U event, bool replay) {
    const auto *old = society.find(owner);
    auto next = old ? std::make_shared<Portfolio>(*old) : std::make_shared<Portfolio>();
    const auto &rules = *policy->social_rules;
    const auto definition = change.id && change.id <= next->goals.size() ?
        next->goals[change.id - 1].goal.definition : change.goal.definition;
    if (!definition || definition > rules.definitions.size()) return 0;
    const auto access = rules.definitions[definition - 1].access;
    // The writer verified the actor's evidence and its audience at admission.
    // These are the only reference types supplied by an initiative's goal.
    const auto permitted = [](const Reference &reference) {
        return reference.key && (reference.kind == Link::entity || reference.kind == Link::evidence);
    };
    if (!change_goal(*next, change, plan, rules, access, tick, event, permitted)) return 0;
    const auto id = change.id ? change.id : next->goals.back().id;
    bytes += society.record(owner, plan, std::move(next), replay);
    return id;
}

void Block::finish(const AgendaRequest &r, EntityId owner, const Decision &d, bool replay) {
    if (policy->body_rules)
        finish_body(r, owner, d);
    memories.record(shelf(r, owner), d.journal);
    if (d.journal)
        bytes += episode_bytes;
    bytes += society.record(owner, plan(r, owner), d.portfolio, replay);
}
bool Society::same(const Society &other) const {
    if (activation != other.activation || edges != other.edges || goals != other.goals)
        return false;
    bool equal = true;
    people.each([&](EntityId id, const auto &p) {
        const auto *v = other.find(id);
        equal = equal && v && *p == *v;
    });
    return equal;
}
void Society::encode(Bytes &out, View *comparison) const {
    people.each([&](EntityId id, const auto &p) {
        for (const auto &e : p->edges) {
            put(out, id.value(), 8);
            put(out, e.target.value(), 8);
            put(out, e.axis, 2);
            put(out, static_cast<U>(e.value), 2);
            put(out, e.event, 8);
        }
        verify_block_chunk(out, comparison);
    });
    people.each([&](EntityId id, const auto &p) {
        for (const auto &row : p->goals) {
            const auto &g = row.goal;
            put(out, id.value(), 8);
            put(out, row.id, 8);
            put(out, g.definition, 2);
            put(out, static_cast<U>(g.priority), 2);
            put(out, static_cast<U>(g.state), 1);
            put(out, row.begin, 8);
            put(out, g.end, 8);
            put(out, row.first, 8);
            put(out, row.last, 8);
            put(out, g.count, 1);
            for (unsigned i = 0; i < g.count; ++i) {
                put(out, static_cast<U>(g.links[i].kind), 1);
                put(out, g.links[i].key, 8);
            }
        }
        verify_block_chunk(out, comparison);
    });
}
} // namespace corerpg::psych::detail
