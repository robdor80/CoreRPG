#include "initiative_wire.hpp"

#include <corerpg/commitment.hpp>

#include <algorithm>
#include <bit>
#include <limits>
#include <tuple>
#include <type_traits>

namespace corerpg::detail::i6 {
namespace {

struct Reader {
    std::span<const std::uint8_t> bytes;
    bool ok{true};

    template<class T>
    void number(T& value) noexcept {
        if (bytes.size() < sizeof(T)) {
            ok = false;
            return;
        }
        U word{};
        for (std::size_t i = 0; i < sizeof(T); ++i)
            word |= U{bytes[i]} << (8 * i);
        value = static_cast<T>(word);
        bytes = bytes.subspan(sizeof(T));
    }

    template<class... Ts>
    void operator()(Ts&... values) noexcept { (number(values), ...); }
};

struct Writer {
    std::span<std::uint8_t> bytes;
    bool ok{true};

    template<class T>
    void number(T value) noexcept {
        if (bytes.size() < sizeof(T)) {
            ok = false;
            return;
        }
        auto word = static_cast<U>(value);
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            bytes[i] = static_cast<std::uint8_t>(word);
            word >>= 8;
        }
        bytes = bytes.subspan(sizeof(T));
    }

    template<class... Ts>
    void operator()(Ts... values) noexcept { (number(values), ...); }
};

template<class IO, class T> void frame(IO& io, T& v) {
    io(v.task, v.method, v.predecessors, v.next_method, v.next_child, v.base, v.premise, v.reserved);
    for (auto& end : v.child_ends) io(end);
}
template<class IO, class T> void node(IO& io, T& v) {
    io(v.index, v.domain, v.definition, v.version, v.actor, v.argument, v.predecessors, v.role);
}

template<class IO, class T> void fields(IO& io, T& v) {
    using Row = std::remove_const_t<T>;
    if constexpr (std::is_same_v<Row, Evaluation>)
        io(v.scope, v.object, v.episode, v.end, v.page);
    else if constexpr (std::is_same_v<Row, Open>)
        io(v.rule, v.version, v.scope, v.object, v.episode, v.goal, v.end, v.cooldown);
    else if constexpr (std::is_same_v<Row, Search>) {
        io(v.project, v.premises, v.generation, v.attempt, v.reactivations, v.examined, v.result);
        auto frames = static_cast<std::uint8_t>(v.stack.size());
        auto nodes = static_cast<std::uint8_t>(v.nodes.size());
        io(frames, nodes);
        if constexpr (std::is_same_v<IO, Reader>) {
            if (!io.ok || frames > max_depth || nodes > max_nodes ||
                io.bytes.size() != frames * 52U + nodes * 32U) {
                io.ok = false;
                return;
            }
            v.stack.resize(frames);
            v.nodes.resize(nodes);
        }
        for (auto& f : v.stack) frame(io, f);
        for (auto& n : v.nodes) node(io, n);
    } else if constexpr (std::is_same_v<Row, Plan>) {
        io(v.project, v.generation);
        auto count = static_cast<std::uint8_t>(v.nodes.size());
        io(count);
        if constexpr (std::is_same_v<IO, Reader>) {
            if (!io.ok || !count || count > max_nodes || io.bytes.size() != count * 32U) {
                io.ok = false;
                return;
            }
            v.nodes.resize(count);
        }
        for (auto& n : v.nodes) node(io, n);
    } else if constexpr (std::is_same_v<Row, Proposal>)
        io(v.project, v.participant, v.begin, v.end, v.terms, v.role);
    else if constexpr (std::is_same_v<Row, Response>)
        io(v.project, v.proposal, v.participant, v.terms, v.result);
    else if constexpr (std::is_same_v<Row, Leaf>)
        io(v.project, v.act, v.generation, v.node, v.domain);
    else if constexpr (std::is_same_v<Row, Milestone>)
        io(v.project, v.receipt, v.generation, v.node, v.domain);
    else if constexpr (std::is_same_v<Row, Close>)
        io(v.project, v.cooldown, v.generation, v.result);
    else if constexpr (std::is_same_v<Row, Withdraw>)
        io(v.project, v.proposal, v.terms);
    else if constexpr (std::is_same_v<Row, Cancel>)
        io(v.project, v.generation);
    else if constexpr (std::is_same_v<Row, Hypothesis>) {
        io(v.project, v.proposition, v.trial, v.version);
        auto count = static_cast<std::uint8_t>(v.sources.size());
        io(count);
        if constexpr (std::is_same_v<IO, Reader>) {
            if (!io.ok || !count || count > max_evidence || io.bytes.size() != count * 8U) {
                io.ok = false;
                return;
            }
            v.sources.resize(count);
        }
        for (auto& source : v.sources) io(source);
    } else if constexpr (std::is_same_v<Row, Review>)
        io(v.project, v.hypothesis, v.trial, v.grant, v.result);
    else if constexpr (std::is_same_v<Row, Credit>)
        io(v.project, v.checkpoint, v.participant, v.generation, v.role, v.node);
}

bool domain(Domain value) noexcept {
    return value >= Domain::activity && value <= Domain::logistics;
}

bool nodes_valid(std::span<const Node> nodes) noexcept {
    if (nodes.size() > max_nodes) return false;
    unsigned edges{};
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& n = nodes[i];
        if (n.index != i || !domain(n.domain) || !n.definition || !n.version ||
            !n.actor || !n.role || (n.predecessors >> i)) return false;
        edges += std::popcount(n.predecessors);
        if (edges > max_edges) return false;
    }
    return true;
}

template<class T> bool valid_row(const T& v) noexcept {
    if constexpr (std::is_same_v<T, i7::Link> || std::is_same_v<T, i7::Bond> || std::is_same_v<T, i7::Fact>) return false; // Separate tag, never a TIME17 body.
    else if constexpr (std::is_same_v<T, Evaluation>)
        return v.scope && v.object && v.episode && v.end && v.page < 2;
    else if constexpr (std::is_same_v<T, Open>)
        return v.rule && v.version && v.scope && v.object && v.episode && v.end && v.cooldown > v.end;
    else {
        if (!v.project) return false;
        if constexpr (std::is_same_v<T, Search>) {
            return v.generation && v.attempt && v.attempt <= max_attempts &&
                v.reactivations <= max_reactivations && v.examined <= max_expansions &&
                v.result <= SearchResult::pending_wait && v.stack.size() <= max_depth &&
                ((v.result != SearchResult::pending && v.result != SearchResult::pending_wait) || !v.stack.empty()) &&
                nodes_valid(v.nodes) && std::ranges::all_of(v.stack, [&](const auto& f) {
                    return f.task && f.next_method <= max_methods && f.next_child <= max_nodes &&
                        f.base <= v.nodes.size() && f.reserved == 0 &&
                        std::ranges::all_of(f.child_ends, [&](auto end) { return end <= v.nodes.size(); }) &&
                        std::ranges::all_of(std::span{f.child_ends}.subspan(f.next_child),
                            [](auto end) { return end == 0; });
                });
        } else if constexpr (std::is_same_v<T, Plan>)
            return v.generation && !v.nodes.empty() && nodes_valid(v.nodes);
        else if constexpr (std::is_same_v<T, Proposal>)
            return v.participant && v.begin < v.end && v.terms && v.role;
        else if constexpr (std::is_same_v<T, Response>)
            return v.proposal && v.participant && v.terms &&
                v.result >= ResponseResult::accept && v.result <= ResponseResult::decline;
        else if constexpr (std::is_same_v<T, Leaf>)
            return v.act && v.generation && v.node < max_nodes && domain(v.domain);
        else if constexpr (std::is_same_v<T, Milestone>)
            return v.receipt && v.generation && v.node < max_nodes && domain(v.domain);
        else if constexpr (std::is_same_v<T, Close>)
            return v.generation && v.cooldown &&
                v.result >= CloseResult::achieved && v.result <= CloseResult::rejected;
        else if constexpr (std::is_same_v<T, Withdraw>)
            return v.proposal && v.terms;
        else if constexpr (std::is_same_v<T, Cancel>)
            return v.generation != 0;
        else if constexpr (std::is_same_v<T, Hypothesis>)
            return v.proposition && v.trial && v.version && !v.sources.empty() &&
                v.sources.size() <= max_evidence && v.sources.front() &&
                std::ranges::is_sorted(v.sources) &&
                std::ranges::adjacent_find(v.sources) == v.sources.end();
        else if constexpr (std::is_same_v<T, Review>)
            return v.hypothesis && v.trial &&
                v.result >= ReviewResult::accept && v.result <= ReviewResult::request_evidence;
        else
            return v.checkpoint && v.participant && v.generation && v.role && v.node < max_nodes;
    }
}

template<std::size_t Index = 0>
bool load(Reader& reader, Act& act, std::size_t ordinal) {
    if constexpr (Index < std::variant_size_v<Act>) {
        if (ordinal == Index) {
            fields(reader, act.emplace<Index>());
            return reader.ok && reader.bytes.empty() && valid(act);
        }
        return load<Index + 1>(reader, act, ordinal);
    }
    return false;
}

const Task* task(const Catalog& c, std::uint32_t id) {
    const auto at = std::ranges::lower_bound(c.tasks, id, {}, &Task::id);
    return at != c.tasks.end() && at->id == id ? &*at : nullptr;
}

bool catalog_valid(const Catalog& c) {
    if (!c.version || c.manifest.empty() || c.manifest.size() > 4096 ||
        c.rules.empty() || c.rules.size() > max_rules || c.tasks.empty() ||
        c.tasks.size() > max_declarations || c.methods.size() > max_declarations - c.tasks.size())
        return false;
    std::uint32_t prior{};
    for (const auto& t : c.tasks) {
        if (t.id <= prior || !t.version ||
            (t.domain == Domain::compound ? t.operation || t.operation_version || t.initiative_only :
                                           !domain(t.domain) || !t.operation || !t.operation_version))
            return false;
        if (const auto* supply = std::get_if<Replenishment>(&t.parameters)) {
            if (t.domain != Domain::logistics || !supply->target_level || !supply->terms ||
                (supply->require_delivery && t.version < 2)) return false;
        } else if (const auto* order = std::get_if<ProductionOrder>(&t.parameters)) {
            if (t.domain != Domain::organization || !order->site.is_valid() || !order->recipe) return false;
        } else if (const auto* participant = std::get_if<ParticipantOption>(&t.parameters)) {
            if (t.version < 2 || (t.domain != Domain::activity && t.domain != Domain::production) ||
                !participant->person.is_valid() || !participant->role) return false;
        } else if (t.domain == Domain::logistics || t.domain == Domain::organization) return false;
        prior = t.id;
    }
    prior = 0;
    for (const auto& rule : c.rules) {
        if (rule.id <= prior || !rule.version || !rule.action || !rule.goal || rule.trigger < Trigger::crossing || rule.trigger > Trigger::experiment ||
            (rule.trigger == Trigger::experiment && rule.kind > static_cast<U>(production::Outcome::inconclusive)) ||
            !task(c, rule.root) || !rule.window || !rule.cooldown || rule.priority < -1000 || rule.priority > 1000 ||
            rule.alternative_count > rule.alternatives.size() || (rule.alternative_count && rule.version < 2))
            return false;
        const auto alternatives = std::span{rule.alternatives}.first(rule.alternative_count);
        for (const auto& candidate : alternatives)
            if (!candidate.person.is_valid() || !candidate.role || candidate.person == rule.object ||
                std::ranges::count(alternatives, candidate.person, &ParticipantOption::person) != 1) return false;
        prior = rule.id;
    }

    std::array<unsigned, max_declarations> counts{}, heights{};
    std::array<bool, max_declarations> visiting{};
    std::tuple<std::uint32_t, std::uint8_t, std::uint32_t> previous{};
    for (const auto& method : c.methods) {
        const auto order = std::tuple{method.task, method.order, method.id};
        const auto* parent = task(c, method.task);
        if (!method.id || !method.version || !parent || parent->domain != Domain::compound ||
            (method.eligible_action && method.version < 2) ||
            order <= previous || method.children.empty() || method.children.size() > max_nodes ||
            ++counts[parent - c.tasks.data()] > max_methods ||
            std::ranges::count(c.methods, method.id, &Method::id) != 1)
            return false;
        previous = order;
        for (std::size_t i = 0; i < method.children.size(); ++i) {
            const auto& child = method.children[i];
            if (!task(c, child.task) || (child.predecessors >> i)) return false;
        }
    }

    const auto depth = [&](auto& recurse, const Task& t, unsigned level) -> unsigned {
        const auto index = &t - c.tasks.data();
        if (level > max_depth || visiting[index]) return max_depth + 1;
        if (heights[index]) return heights[index];
        if ((t.domain == Domain::compound) != (counts[index] != 0)) return max_depth + 1;
        visiting[index] = true;
        unsigned height = 1;
        for (const auto& method : c.methods) {
            if (method.task != t.id) continue;
            for (const auto& child : method.children) {
                height = std::max(height, 1 + recurse(recurse, *task(c, child.task), level + 1));
                if (height + level - 1 > max_depth) return max_depth + 1;
            }
        }
        visiting[index] = false;
        return heights[index] = height;
    };
    return std::ranges::all_of(c.tasks, [&](const auto& t) { return depth(depth, t, 1) <= max_depth; });
}

} // namespace

bool valid(const Act& act) noexcept {
    return std::visit([](const auto& value) { return valid_row(value); }, act);
}

bool valid(const Search& search) noexcept { return valid_row(search); }
bool valid(const Plan& plan) noexcept { return valid_row(plan); }

std::span<const std::uint8_t> encode(const Act& act, std::span<std::uint8_t> buffer) noexcept {
    if (!valid(act)) return {};
    Writer writer{buffer};
    writer.number(static_cast<std::uint8_t>(act.index() + 1));
    std::visit([&](const auto& value) { fields(writer, value); }, act);
    return writer.ok ? buffer.first(buffer.size() - writer.bytes.size()) : std::span<const std::uint8_t>{};
}

std::optional<Act> decode(std::span<const std::uint8_t> bytes) {
    if (bytes.empty() || bytes[0] == 0 || bytes[0] > body_max.size() ||
        bytes.size() > body_max[bytes[0] - 1]) return {};
    Reader reader{bytes.subspan(1)};
    Act act;
    if (!load(reader, act, bytes[0] - 1)) return {};
    return act;
}

std::optional<std::vector<std::uint8_t>> descriptor(const Catalog& c) {
    if (!catalog_valid(c)) return {};
    std::array<std::uint8_t, max_descriptor_bytes> storage{};
    Writer w{storage};
    w(c.version, static_cast<std::uint16_t>(c.manifest.size()));
    for (auto byte : c.manifest) w(byte);
    w(static_cast<std::uint8_t>(c.rules.size()), static_cast<std::uint8_t>(c.tasks.size()),
        static_cast<std::uint8_t>(c.methods.size()));
    for (const auto& r : c.rules) {
        w(r.id, r.version, r.action, r.goal, r.scope.value(), r.object.value(), r.trigger,
            r.kind, r.root, r.window, r.cooldown, r.priority, static_cast<std::uint8_t>(r.review_required));
        if (r.version >= 2) {
            w(r.alternative_count);
            for (const auto& candidate : std::span{r.alternatives}.first(r.alternative_count))
                w(candidate.person.value(), candidate.role);
        }
    }
    for (const auto& t : c.tasks) {
        w(t.id, t.version, t.domain, t.operation, t.operation_version,
            static_cast<std::uint8_t>(t.initiative_only), static_cast<std::uint8_t>(t.parameters.index()));
        if (const auto* supply = std::get_if<Replenishment>(&t.parameters)) {
            w(supply->target_level, supply->terms);
            if (t.version >= 2) w(static_cast<std::uint8_t>(supply->require_delivery));
        } else if (const auto* order = std::get_if<ProductionOrder>(&t.parameters))
            w(order->site.value(), order->recipe);
        else if (const auto* participant = std::get_if<ParticipantOption>(&t.parameters))
            w(participant->person.value(), participant->role);
    }
    for (const auto& m : c.methods) {
        w(m.id, m.version, m.task, m.order, static_cast<std::uint8_t>(m.children.size()));
        for (const auto& child : m.children) w(child.task, child.predecessors);
        if (m.version >= 2) w(m.eligible_action);
    }
    if (c.player.is_valid()) w(c.player.value());
    if (!w.ok) return {};
    return std::optional<std::vector<std::uint8_t>>{
        std::in_place, storage.data(), w.bytes.data()};
}

} // namespace corerpg::detail::i6
