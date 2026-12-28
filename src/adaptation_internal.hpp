#pragma once
#include "adaptation_prefix.hpp"
#include "initiative_agenda.hpp"
#include "organization_internal.hpp"

namespace corerpg::psych::detail::adapt {
namespace i6 = corerpg::detail::i6;
using namespace corerpg::detail::i7;
using namespace organizational;

inline const AgendaRecord* link_of(const Timeline& t, const AgendaRequest& proposal) {
    for (auto edge : proposal.causes) {
        const auto* r = t.find(edge.id);
        if (i6::get<Link>(r)) return r;
    }
    return nullptr;
}
inline U mandate(const Timeline& t, const AgendaRequest& proposal) {
    for (auto edge : proposal.causes) {
        const auto* a = act_of(t.find(edge.id));
        if (a && (a->operation == organization::Operation::order ||
                  a->operation == organization::Operation::resume_work)) return edge.id;
    }
    return 0;
}
inline const autonomy::Procedure* procedure(const Policy& p, const AgendaRecord* r) {
    const auto* step = r ? std::get_if<AgendaCommitmentStep>(&r->request.payload) : nullptr;
    return step && step->operation.operation == CommitmentOperation::propose ?
        method(p, step->operation.provenance) : nullptr;
}
inline bool arrived(const Timeline& t, const Link& a) {
    const auto* first = t.commitment(a.origin);
    return first && first->cursor;
}
// Institutional methods are declared exact suffixes checked by I3. Personal
// work retains its versioned procedure and omits the already receipted prefix.
inline void trim(autonomy::Procedure& p, const Timeline& t, const Link& a) {
    require(a.cursor < p.stages.size());
    p.stages.erase(p.stages.begin(), p.stages.begin() + a.cursor);
    if (p.transit && arrived(t, a)) {
        p.transit = 0;
        p.origin = {};
    }
}
inline i6::Work work(const Timeline& t, const AgendaRequest& proposal) {
    for (auto edge : proposal.causes)
        if (auto w = i6::work(t, t.find(edge.id))) return w;
    return {};
}
// Only sibling methods of the same single-leaf task can replace a live
// primitive. An arbitrary action with the same recipe is not a method.
inline std::uint32_t family(const Root& root, U origin, std::uint32_t action, std::uint32_t alternate) {
    const auto& catalog = *root.initiative_rules;
    const auto w = work(root.timeline, root.timeline.find(origin)->request);
    const auto* plan = i6::get<i6::Plan>(w.plan);
    if (plan && (plan->nodes.size() != 1 || w.proposal)) return 0;
    const auto* open = plan ? i6::get<i6::Open>(root.timeline.find(plan->project)) : nullptr;
    if (plan && !open) return 0;
    for (const auto& rule : catalog.rules) {
        if (open ? open->rule != rule.id : rule.action != action) continue;
        bool from = false, to = false;
        for (const auto& method : std::ranges::equal_range(catalog.methods, rule.root, {}, &initiative::Method::task)) {
            if (method.children.size() != 1) continue;
            const auto leaf = std::ranges::lower_bound(catalog.tasks, method.children.front().task, {}, &initiative::Task::id);
            if (leaf == catalog.tasks.end() || leaf->id != method.children.front().task ||
                (leaf->domain != initiative::Domain::activity && leaf->domain != initiative::Domain::production) ||
                (!open && leaf->initiative_only) || !std::holds_alternative<std::monostate>(leaf->parameters)) continue;
            from |= leaf->operation == action;
            to |= leaf->operation == alternate;
        }
        if (from && to) return rule.root;
    }
    return 0;
}

inline const i6::Search* search_for(const Timeline& t, const i6::Work& w) {
    if (w.plan) for (auto edge : w.plan->request.causes)
        if (auto* search = i6::get<i6::Search>(t.find(edge.id))) return search;
    return nullptr;
}

void validate(Root&, const Policy&, const AgendaRecord&, const Link&);
} // namespace corerpg::psych::detail::adapt
