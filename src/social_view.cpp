#include "psychology_internal.hpp"
#include <corerpg/context_builder.hpp>
#include <corerpg/history.hpp>

namespace corerpg::psych {
namespace {
using namespace social;
using namespace detail;
auto fingerprint(std::span<const Item> items) {
    Bytes out(0);
    for (const auto &item : items) {
        put(out, item.index(), 1);
        if (const auto *v = std::get_if<Opinion>(&item)) {
            put(out, v->target.value(), 8);
            put(out, v->axis, 2);
            put(out, static_cast<U>(v->presence), 1);
            put(out, static_cast<U>(v->value), 2);
            put(out, v->since, 8);
        } else {
            const auto &a = std::get<Aim>(item);
            put(out, a.ordinal, 8);
            put(out, a.definition, 2);
            put(out, static_cast<U>(a.priority), 2);
            put(out, static_cast<U>(a.state), 1);
            put(out, a.begin, 8);
            put(out, a.end, 8);
        }
    }
    return HistoryPersistence::hash(out);
}
} // namespace
std::optional<social::ObserverView> Campaign::social_view(EntityId principal, EntityId owner,
                                                          const social::Search &q,
                                                          const social::Continuation *token,
                                                          std::size_t limit) const {
    using namespace social;
    if (!root || root->partial() || !root->policy().social_rules || !limit || limit > 64 ||
        !principal.is_valid() || !root->world.contains(principal) || !owner.is_valid() ||
        !detail::audience_allowed(q.use, q.access, principal == owner) || q.kind < Kind::opinions ||
        q.kind > Kind::active || (q.kind != Kind::opinions && (q.axis || q.target.is_valid())))
        return {};
    const auto &rules = *root->policy().social_rules;
    const auto epoch = rules.grant(root->world, principal, owner, q.use, q.access);
    if (!epoch || !root->block().row(owner) ||
        (q.use == Use::inspection &&
         !root->policy().visible(root->world, principal, owner, Purpose::inspection)) ||
        (token && (token->session != root->session || token->epoch != epoch || token->owner != owner ||
                   token->principal != principal || token->search != q)))
        return {};
    const auto *person = root->block().society.find(owner);
    auto known = [&](EntityId id) {
        return id != owner && root->state().entity(id) &&
               rules.recognizes(root->world, principal, id, q.use, q.access);
    };
    // Pre-bounded by the authenticated owner's 64 cells, 16 goals and one 128-entry journal.
    std::array<Item, 64> items{};
    std::size_t count = 0;
    if (q.kind == Kind::opinions) {
        if (q.axis > rules.axes.size() || (q.axis && rules.axes[q.axis - 1].access != q.access) ||
            (q.target.is_valid() && !known(q.target)))
            return {};
        if (person)
            for (const auto &e : person->edges) {
                const auto &axis = rules.axes[e.axis - 1];
                if (axis.access != q.access || (q.axis && q.axis != e.axis) ||
                    (q.target.is_valid() && q.target != e.target) || !known(e.target))
                    continue;
                const auto state = axis.duration && now() - e.tick >= axis.duration ? Presence::expired
                                   : e.value == INT16_MIN                           ? Presence::unknown
                                                                                    : Presence::known;
                items[count++] = Opinion{e.target, e.axis, state,
                                         state == Presence::known ? e.value : std::int16_t{}, e.tick};
            }
        if (!count && q.axis && q.target.is_valid()) {
            const auto *j = root->block().memories.find({owner, q.access});
            if (!j || std::ranges::none_of(
                          *j, [&](const detail::Episode &e) { return e.fact.participant == q.target; }))
                return {};
            const auto initial = rules.axes[q.axis - 1].initial;
            items[count++] = Opinion{q.target, q.axis, initial ? Presence::implicit : Presence::absent,
                                     initial.value_or(0), 0};
        }
    } else if (person) {
        U ordinal = 0;
        for (const auto &row : person->goals) {
            const auto &g = row.goal;
            if (rules.definitions[g.definition - 1].access != q.access)
                continue;
            if (std::ranges::any_of(std::span{g.links}.first(g.count), [&](Reference ref) {
                    return ref.kind == Link::entity && !known(EntityId{ref.key});
                }))
                continue;
            ++ordinal;
            if (q.kind == Kind::active && (g.state != social::State::active || (g.end && now() >= g.end)))
                continue;
            items[count++] = Aim{ordinal, g.definition, g.priority, g.state, row.begin, g.end};
        }
        std::ranges::sort(std::span{items}.first(count), [](const Item &x, const Item &y) {
            const auto &a = std::get<Aim>(x), &b = std::get<Aim>(y);
            return a.priority != b.priority ? a.priority > b.priority : a.ordinal < b.ordinal;
        });
    }
    const auto start = token ? token->offset : 0;
    if (start >= count)
        return {};
    const auto end = std::min(start + limit, count);
    social::ObserverView page;
    page.diagnostic = q.use == Use::inspection;
    if (token || end < count) {
        Continuation next;
        next.session = root->session;
        next.principal = principal;
        next.owner = owner;
        next.search = q;
        next.epoch = epoch;
        next.offset = start;
        next.digest = fingerprint(std::span{items}.first(count));
        if (token && *token != next)
            return {};
        if (end < count) {
            next.offset = end;
            page.more = next;
        }
    }
    const auto part = std::span{items}.subspan(start, end - start);
    page.data.assign(part.begin(), part.end());
#if defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL != 0
    // Checked-vector moves may allocate a proxy inside noexcept.
    return std::optional<social::ObserverView>(page);
#else
    return page;
#endif
}
} // namespace corerpg::psych

namespace corerpg {
ContextResult ContextBuilder::build_social(const psych::social::ObserverView &view,
                                           std::span<psych::social::Item> output,
                                           ContextLimits limits) noexcept {
    ContextResult r;
    if (output.size() > ContextLimits::selection_ceiling)
        return {1, ContextStatus::invalid_limits};
    std::ranges::fill(output, psych::social::Item{});
    if (view.inspection())
        return {1, ContextStatus::invalid_request};
    if (limits.max_examined > ContextLimits::examination_ceiling ||
        limits.max_selected > ContextLimits::selection_ceiling ||
        limits.max_content_bytes > ContextLimits::content_ceiling)
        return {1, ContextStatus::invalid_limits};
    for (const auto &item : view.items()) {
        if (r.examined == limits.max_examined) {
            r.status = ContextStatus::examination_limit;
            break;
        }
        ++r.examined;
        const auto bytes = item.index() == 0 ? 22U : 30U;
        if (r.emitted == limits.max_selected)
            r.status = ContextStatus::selection_limit;
        else if (r.emitted == output.size())
            r.status = ContextStatus::output_capacity;
        else if (bytes > limits.max_content_bytes - r.content_bytes)
            r.status = ContextStatus::content_limit;
        else {
            output[r.emitted++] = item;
            r.content_bytes += bytes;
            continue;
        }
        break;
    }
    return r;
}
} // namespace corerpg
