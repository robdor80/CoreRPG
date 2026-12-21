#pragma once
#include <corerpg/timeline.hpp>
#include <algorithm>
#include <array>
#include <optional>

namespace corerpg::detail::i7 {
using U = std::uint64_t;
inline constexpr unsigned time_version = 18, wire_tag = 11;
inline constexpr std::size_t body_size = 52, max_manifest = 4096;

enum class Kind : std::uint8_t { suspend = 1, review, resume, abandon };
enum class Reason : std::uint8_t { priority = 1, unavailable, capacity, permission, resources,
                                   evidence, deadline, limit, withdrawal };
struct Link {
    Kind kind{};
    Reason reason{};
    std::uint8_t attempt{}, retries{};
    U origin{}, segment{}, previous{}, cause{}, end{};
    std::uint32_t generation{}, cursor{};
    bool operator==(const Link&) const = default;
};

inline AgendaClass priority(const Link& a) noexcept {
    if (a.kind == Kind::review) return AgendaClass::decision;
    if (a.kind == Kind::resume) return AgendaClass::autonomous;
    return AgendaClass::control;
}
inline bool valid(const Link& a) noexcept {
    return a.kind >= Kind::suspend && a.kind <= Kind::abandon &&
        a.reason >= Reason::priority && a.reason <= Reason::withdrawal &&
        (a.kind == Kind::abandon || a.reason <= Reason::evidence) &&
        a.attempt && a.attempt <= 3 && a.retries <= 2 && a.origin && a.cause && a.end &&
        a.generation && a.cursor <= 8 && (a.segment || !a.cursor) &&
        (a.previous || a.kind == Kind::suspend || a.kind == Kind::abandon);
}
inline bool valid(const Link& a, const AgendaRequest& r) noexcept {
    const auto& edges = r.causes;
    const auto linked = [&](U id) {
        return !id || std::ranges::find(edges, id, &AgendaCause::id) != edges.end();
    };
    return valid(a) && !r.lifecycle && r.key.priority == priority(a) &&
        (a.kind == Kind::abandon ? r.key.due <= a.end : r.key.due < a.end) &&
        !edges.empty() && edges.size() <= 4 && linked(a.origin) && linked(a.segment) &&
        linked(a.previous) && linked(a.cause) && std::ranges::is_sorted(edges, {}, &AgendaCause::id) &&
        std::ranges::adjacent_find(edges, {}, &AgendaCause::id) == edges.end() &&
        std::ranges::all_of(edges, [&](const auto& e) {
            return e.id && e.id < r.key.id && e.kind == CauseKind::association &&
                (e.id == a.origin || e.id == a.segment || e.id == a.previous || e.id == a.cause);
        });
}
using Body = std::array<std::uint8_t, body_size>;
inline Body encode(const Link& a) noexcept {
    Body out{};
    std::size_t at{};
    auto put = [&](U word, unsigned width) {
        for (unsigned i = 0; i < width; ++i, word >>= 8) out[at++] = static_cast<std::uint8_t>(word);
    };
    put(static_cast<U>(a.kind), 1);
    put(static_cast<U>(a.reason), 1);
    put(a.attempt, 1);
    put(a.retries, 1);
    for (auto v : {a.origin, a.segment, a.previous, a.cause, a.end}) put(v, 8);
    put(a.generation, 4);
    put(a.cursor, 4);
    return out;
}
inline std::optional<Link> decode(std::span<const std::uint8_t> in) noexcept {
    if (in.size() != body_size) return {};
    std::size_t at = 4;
    auto get = [&](unsigned width) {
        U v{};
        for (unsigned i = 0; i < width; ++i) v |= U{in[at++]} << (8 * i);
        return v;
    };
    Link a{Kind(in[0]), Reason(in[1]), in[2], in[3], get(8), get(8), get(8), get(8), get(8),
        static_cast<std::uint32_t>(get(4)), static_cast<std::uint32_t>(get(4))};
    return valid(a) ? std::optional{a} : std::nullopt;
}

// Admission order is immutable. A pre-activation request may execute later,
// but that alone cannot authorize adapting an old commitment.
inline bool new_fact(U cut, const AgendaRecord& event) noexcept {
    return event.request.key.id > cut && event.receipt.state == TimedState::accepted;
}
} // namespace corerpg::detail::i7
