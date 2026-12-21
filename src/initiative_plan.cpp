#include "initiative_plan.hpp"

#include <algorithm>
#include <bit>
#include <ranges>

namespace corerpg::detail::i6 {
namespace {

const Task* find_task(const Catalog& c, std::uint32_t id) noexcept {
    const auto at = std::ranges::lower_bound(c.tasks, id, {}, &Task::id);
    return at != c.tasks.end() && at->id == id ? &*at : nullptr;
}

std::span<const Method> methods(const Catalog& c, std::uint32_t task) noexcept {
    const auto values = std::ranges::equal_range(c.methods, task, {}, &Method::task);
    return {values.begin(), values.end()};
}

const Method* chosen(const Catalog& c, const Frame& frame) noexcept {
    const auto candidates = methods(c, frame.task);
    if (!frame.next_method || frame.next_method > candidates.size()) return nullptr;
    const auto& method = candidates[frame.next_method - 1];
    return method.id == frame.method ? &method : nullptr;
}

std::uint32_t lower_bits(unsigned count) noexcept {
    return count == max_nodes ? UINT32_MAX : (1U << count) - 1;
}

// A predecessor of a compound child depends on the sinks of its selected
// subgraph. Transitive edges to its earlier leaves are already represented.
std::uint32_t child_predecessors(const Frame& parent, std::uint32_t children,
    std::span<const Node> nodes) noexcept {
    auto result = parent.predecessors;
    while (children) {
        const auto child = std::countr_zero(children);
        children &= children - 1;
        const auto begin = child ? parent.child_ends[child - 1] : parent.base;
        const auto end = parent.child_ends[child];
        const auto members = lower_bits(end) & ~lower_bits(begin);
        std::uint32_t internal{};
        for (auto i = begin; i < end; ++i) internal |= nodes[i].predecessors;
        result |= members & ~internal;
    }
    return result;
}

void complete_child(Search& search) {
    search.stack.pop_back();
    if (search.stack.empty())
        search.result = SearchResult::found;
    else {
        auto& parent = search.stack.back();
        parent.child_ends[parent.next_child++] = static_cast<std::uint8_t>(search.nodes.size());
    }
}

void reject_child(Search& search) {
    const auto base = search.stack.back().base;
    search.nodes.resize(base);
    search.stack.pop_back();
    if (search.stack.empty())
        search.result = search.result == SearchResult::pending_wait ? SearchResult::waiting : SearchResult::infeasible;
    else {
        auto& parent = search.stack.back();
        search.nodes.resize(parent.base);
        parent.method = 0;
        parent.next_child = 0;
        parent.child_ends.fill(0);
    }
}

bool matches_node(const Catalog& catalog, const Node& n) noexcept {
    return std::ranges::any_of(catalog.tasks, [&](const auto& t) {
        if (t.domain != n.domain) return false;
        if (t.domain == Domain::organization || t.domain == Domain::logistics)
            return t.id == n.definition && t.version == n.version;
        if (const auto* participant = std::get_if<ParticipantOption>(&t.parameters);
            participant && (participant->person.value() != n.argument || participant->role != n.role)) return false;
        return t.operation == n.definition && t.operation_version == n.version;
    });
}

} // namespace

bool plan_matches(const Catalog& catalog, const Plan& plan) noexcept {
    return valid(plan) && std::ranges::all_of(plan.nodes, [&](const auto& node) {
        return matches_node(catalog, node);
    });
}

bool search_matches(const Catalog& catalog, const Search& search) noexcept {
    if (!valid(search) || !std::ranges::all_of(search.nodes, [&](const auto& node) {
            return matches_node(catalog, node);
        })) return false;
    for (std::size_t n = 0; n < search.stack.size(); ++n) {
        const auto& frame = search.stack[n];
        const auto* task = find_task(catalog, frame.task);
        if (!task || (frame.predecessors & ~lower_bits(frame.base)) ||
            frame.next_method > methods(catalog, frame.task).size()) return false;
        if (n && search.stack[n - 1].base > frame.base) return false;
        if (!frame.method) {
            if (frame.next_child || n + 1 < search.stack.size()) return false;
            continue;
        }
        const auto* method = chosen(catalog, frame);
        if (!method || frame.next_child > method->children.size()) return false;
        auto previous = frame.base;
        for (const auto end : std::span{frame.child_ends}.first(frame.next_child)) {
            if (end <= previous || end > search.nodes.size()) return false;
            previous = end;
        }
        if (n + 1 < search.stack.size()) {
            if (frame.next_child >= method->children.size()) return false;
            const auto& child = method->children[frame.next_child];
            const auto& next = search.stack[n + 1];
            if (next.task != child.task || next.base != previous ||
                next.predecessors != child_predecessors(frame, child.predecessors, search.nodes)) return false;
        }
    }
    return true;
}

void expand(const Catalog& catalog, Search& state, const PlanningView& view) {
    if (state.result != SearchResult::pending && state.result != SearchResult::pending_wait) return;
    if (!view.leaf || !view.actor.is_valid() || !search_matches(catalog, state)) {
        state.result = SearchResult::infeasible;
        return;
    }
    // A selected method may span several logical ticks. Its guard can expire
    // while the continuation is in the agenda, so recheck the selected path.
    // Restart the provisional tree under the same cumulative expansion limit.
    if (std::ranges::any_of(state.stack, [&](const auto& frame) {
            const auto* method = chosen(catalog, frame);
            return method && method->eligible_action &&
                (!view.eligible || !view.eligible(view.input, method->eligible_action));
        })) {
        const auto root = state.stack.front().task;
        state.stack.clear();
        state.stack.push_back({root});
        state.nodes.clear();
        state.result = SearchResult::pending;
    }
    unsigned expanded{};
    while (!state.stack.empty()) {
        auto& frame = state.stack.back();
        const auto& task = *find_task(catalog, frame.task);
        const auto choices = methods(catalog, task.id);
        if (task.domain == Domain::compound) {
            if (const auto* method = chosen(catalog, frame)) {
                if (frame.next_child == method->children.size()) {
                    complete_child(state);
                } else {
                    if (state.stack.size() == max_depth) {
                        state.result = SearchResult::limit;
                        return;
                    }
                    const auto& child = method->children[frame.next_child];
                    const auto predecessors = child_predecessors(frame, child.predecessors, state.nodes);
                    state.stack.push_back({child.task, 0, predecessors, 0, 0,
                        static_cast<std::uint8_t>(state.nodes.size())});
                }
                continue;
            }
            if (frame.next_method == choices.size()) {
                reject_child(state);
                continue;
            }
        }
        if (state.examined == max_expansions) {
            state.result = SearchResult::limit;
            return;
        }
        if (expanded == page_expansions) return;
        ++expanded;
        ++state.examined;
        if (task.domain == Domain::compound) {
            const auto& method = choices[frame.next_method++];
            if (!method.eligible_action || (view.eligible && view.eligible(view.input, method.eligible_action)))
                frame.method = method.id;
            continue;
        }
        const auto feasible = view.leaf(view.input, task, state.nodes, frame.predecessors);
        if (feasible != Feasibility::eligible) {
            if (feasible == Feasibility::waiting) state.result = SearchResult::pending_wait;
            reject_child(state);
            continue;
        }
        unsigned edges = std::popcount(frame.predecessors);
        for (const auto& node : state.nodes) edges += std::popcount(node.predecessors);
        if (state.nodes.size() == max_nodes || edges > max_edges) {
            state.result = SearchResult::limit;
            return;
        }
        const bool domain_act = task.domain == Domain::organization || task.domain == Domain::logistics;
        const auto* participant = std::get_if<ParticipantOption>(&task.parameters);
        state.nodes.push_back({static_cast<std::uint8_t>(state.nodes.size()), task.domain,
            domain_act ? task.id : task.operation, domain_act ? task.version : task.operation_version,
            view.actor.value(), participant ? participant->person.value() : view.object.value(),
            frame.predecessors, participant ? participant->role : std::uint16_t{1}});
        complete_child(state);
    }
}

} // namespace corerpg::detail::i6
