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
void validate(Root&, const Policy&, const AgendaRecord&, const Link&);
} // namespace corerpg::psych::detail::adapt
