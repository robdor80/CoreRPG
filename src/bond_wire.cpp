#include "initiative_agenda.hpp"

namespace corerpg::detail::i7 {
namespace {
using Bytes = std::vector<std::uint8_t>;
void write(Bytes& out, U v, unsigned n = 8) {
    for (; n; --n, v >>= 8)
        out.push_back(static_cast<std::uint8_t>(v));
}
auto links(const Bond& b) noexcept {
    std::array<U, 4> refs{b.interval, b.base, b.verb == Verb::open ? b.x : 0, b.y};
    std::ranges::sort(refs);
    return refs;
}
} // namespace
void associate(AgendaRequest& r, const Bond& b) {
    for (auto id : links(b))
        if (id && (r.causes.empty() || id != r.causes.back().id))
            r.causes.push_back({id, CauseKind::association});
}
bool valid(const Bond& b, const AgendaRequest& r, U last) noexcept {
    if (r.key.priority != AgendaClass::control || r.lifecycle || !b.key.mode || b.key.mode > 32 ||
        !b.key.low || b.key.low >= b.key.high || b.key.high > last)
        return false;
    std::size_t n{};
    U prev{};
    for (auto id : links(b)) {
        if (id == prev)
            continue;
        if (id >= r.key.id || n >= r.causes.size() ||
            r.causes[n++] != AgendaCause{id, CauseKind::association})
            return false;
        prev = id;
    }
    if (n != r.causes.size())
        return false;
    using enum Verb;
    if (b.verb != offer && (b.terms || b.until))
        return false;
    switch (b.verb) {
    case offer:
        return !b.reason && b.terms && b.until > r.key.due && !b.interval && !b.x && !b.y;
    case yes:
    case no:
    case revoke:
        return !b.reason && b.base && !b.interval && !b.x && !b.y;
    case open:
        return !b.reason && !b.interval && b.base && b.x && b.y && n == 3;
    case end:
        return b.reason == 1 && !b.base && !b.x && !b.y;
    case notice:
        return b.x && b.x <= last &&
               ((b.reason == 1 && b.interval && b.interval == b.base && !b.y) ||
                (b.reason == 4 && !b.interval && !b.base && !b.y) ||
                ((b.reason == 2 || b.reason == 5) && b.base));
    case correct:
        return b.reason == 3 && b.base && b.x && b.x <= last && b.y;
    }
    return false;
}
bool valid(const Fact& f, const AgendaRequest& r, U last) noexcept {
    if (!f || r.key.priority != AgendaClass::control || r.lifecycle || !r.causes.empty() ||
        !f->authority || !f->evidence || !f->serial || f->cause < 1 || f->cause > 3 ||
        f->subjects.empty() || f->subjects.size() > 65536)
        return false;
    U previous{};
    for (auto id : f->subjects) {
        if (id <= previous || id > last || id == r.actor.value())
            return false;
        previous = id;
    }
    return true;
}
Bytes body(const Bond& b) {
    Bytes out(0);
    out.reserve(72);
    write(out, static_cast<U>(b.verb), 1);
    write(out, b.reason, 1);
    write(out, b.key.mode, 2);
    write(out, 0, 4);
    for (auto v : {b.key.low, b.key.high, b.terms, b.until, b.interval, b.base, b.x, b.y})
        write(out, v);
    return out;
}
Bytes body(const Fact& f) {
    Bytes out(0);
    out.reserve(32 + 8 * f->subjects.size());
    write(out, 1, 1);
    write(out, f->cause, 1);
    write(out, f->target(), 1);
    write(out, 0, 1);
    write(out, f->subjects.size(), 4);
    for (auto v : {f->authority, f->evidence, f->serial})
        write(out, v);
    for (auto id : f->subjects)
        write(out, id);
    return out;
}
bool decode_bond(AgendaRequest& r, unsigned tag, std::span<const std::uint8_t> bytes) {
    std::size_t i{};
    auto read = [&](unsigned n = 8) {
        U v{};
        for (unsigned j = 0; j < n; ++j)
            v |= U{bytes[i++]} << (j * 8);
        return v;
    };
    if (tag == 12) {
        if (bytes.size() != 72)
            return false;
        const auto verb = Verb(read(1));
        const auto reason = static_cast<std::uint8_t>(read(1));
        const auto mode = static_cast<std::uint16_t>(read(2));
        if (read(4))
            return false;
        Bond b{verb,   reason, {mode, read(), read()}, read(), read(), read(), read(),
               read(), read()};
        r.payload = i6::PayloadAccess::make(b, bytes);
    } else {
        if (bytes.size() < 40 || read(1) != 1)
            return false;
        auto f = std::make_shared<Vital>();
        f->cause = static_cast<std::uint8_t>(read(1));
        if (read(1) != f->target() || read(1))
            return false;
        const auto count = read(4);
        if (!count || count > 65536 || bytes.size() != 32 + 8 * count)
            return false;
        f->authority = read();
        f->evidence = read();
        f->serial = read();
        f->subjects.reserve(count);
        while (i < bytes.size())
            f->subjects.push_back(read());
        r.payload = i6::PayloadAccess::make(Fact{f}, bytes);
    }
    return true;
}
} // namespace corerpg::detail::i7
