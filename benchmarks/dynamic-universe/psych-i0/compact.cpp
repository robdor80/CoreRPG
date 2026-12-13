#include "compact.hpp"

#include <algorithm>
#include <bit>
#include <limits>
#include <stdexcept>
#include <utility>

namespace lab {
namespace {
constexpr Id max_id = std::numeric_limits<Id>::max();
bool bounded(Score x) { return x >= -1000 && x <= 1000; }
bool valid(std::span<const Interest> values) {
    unsigned last = 0;
    for (auto v : values) {
        if (v.key <= last || v.key > 256 || !bounded(v.weight)) return false;
        last = v.key;
    }
    return values.size() == 8;
}
bool valid(std::span<const Edge> list, Id owner, Id n) {
    Id last = 0;
    for (auto x : list) {
        if (x.target <= last || x.target == owner || x.target > n || !x.tick || !x.cause ||
            !x.context || x.context > 16 || !bounded(x.trust)) return false;
        last = x.target;
    }
    return list.size() <= 256;
}
bool valid(std::span<const Episode> list, Id owner, Id n) {
    Id last = 0;
    for (auto x : list) {
        if (!x.source || x.source == owner || x.source > n || !x.tick || x.cause <= last ||
            !x.kind || x.kind > 16 || !bounded(x.appraisal) || x.confidence > 1000) return false;
        last = x.cause;
    }
    return list.size() <= 256;
}

std::size_t width(std::size_t e, std::size_t m) {
    return owner_bytes + edge_bytes * e + episode_bytes * m;
}
std::vector<std::uint32_t> index(std::size_t n, const std::vector<Hot>& rows) {
    // Fixture IDs form a bounded interval. A real campaign would map enrolled
    // EntityIds to ordinals, never allocate by maximum issued EntityId.
    std::vector<std::uint32_t> result(n + 1);
    std::uint32_t ordinal = 0;
    for (auto& h : rows) result[h.owner] = ++ordinal;
    return result;
}
}

Compact::Compact(std::size_t residents) : n(residents) {
    if (!n || n > 30'000) throw std::invalid_argument("fixture scale");
}
std::unique_ptr<Store> compact(std::size_t n) { return std::make_unique<Compact>(n); }
void Compact::rebuild() { data.slots = index(n, data.hot); }
std::uint32_t Compact::slot(Id id) const {
    return id && id < data.slots.size() ? data.slots[id] : 0;
}
bool Compact::insert(Data& out, Id id, const Row& row) const {
    if (!id || id > n || (!out.hot.empty() && id <= out.hot.back().owner) ||
        !std::ranges::all_of(row.fields, bounded) || !valid(row.interests) ||
        !valid(row.edges, id, n) || !valid(row.episodes, id, n)) return false;
    const auto bytes = width(row.edges.size(), row.episodes.size());
    if (bytes > domain_cap - out.bytes) return false;
    out.hot.push_back({id, row.fields});
    auto& cold = out.cold.emplace_back();
    std::ranges::copy(row.interests, cold.interests.begin());
    cold.edges = row.edges;
    cold.episodes = row.episodes;
    out.bytes += bytes;
    return true;
}
bool Compact::activate(const Input& rows) {
    if (!data.slots.empty() || rows.size() != n) return false;
    Data next;
    const auto count = std::ranges::count(rows, true, &Row::enabled);
    next.hot.reserve(count);
    next.cold.reserve(count);
    for (Id i = 0; i < n; ++i) {
        if (!rows[i].enabled) {
            if (rows[i] != Row{}) return false;
        } else if (!insert(next, i + 1, rows[i])) return false;
    }
    next.slots = index(n, next.hot);
    static_assert(std::is_nothrow_move_assignable_v<Data>);
    data = std::move(next);
    return true;
}
bool Compact::validate() const {
    if (data.hot.size() != data.cold.size() || data.slots.size() != n + 1) return false;
    std::size_t bytes = envelope;
    Id last = 0;
    for (std::size_t i = 0; i < data.hot.size(); ++i) {
        auto& [id, fields] = data.hot[i];
        auto& c = data.cold[i];
        if (id <= last || slot(id) != i + 1 || !std::ranges::all_of(fields, bounded) ||
            !valid(c.interests) || !valid(c.edges, id, n) || !valid(c.episodes, id, n)) return false;
        bytes += width(c.edges.size(), c.episodes.size());
        last = id;
    }
    return bytes == data.bytes && bytes <= domain_cap;
}
Row Compact::read(Id id) const {
    auto s = slot(id);
    if (!s) return {};
    auto& c = data.cold[s - 1];
    return {true, data.hot[s - 1].fields, {c.interests.begin(), c.interests.end()}, c.edges, c.episodes};
}
Score Compact::peek(Id id) const {
    auto s = slot(id);
    if (!s) throw std::out_of_range("no profile");
    return data.hot[s - 1].fields[10];
}
bool Compact::stage(Stage& out, std::span<const Id> ids, int delta) const {
    if (ids.empty() || ids.size() > out.size() || (delta != 1 && delta != -1) ||
        data.revision == max_id) return false;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const auto s = slot(ids[i]);
        if (!s || std::ranges::find(ids.first(i), ids[i]) != ids.begin() + i) return false;
        const int next = data.hot[s - 1].fields[10] + delta;
        if (next < -1000 || next > 1000) return false;
        out[i] = {s - 1, static_cast<Score>(next)};
    }
    return true;
}
bool Compact::adjust(std::span<const Id> ids, int delta) {
    Stage staged;
    if (!stage(staged, ids, delta)) return false;
    for (auto change : std::span{staged}.first(ids.size()))
        data.hot[change.index].fields[10] = change.value;
    ++data.revision;
    return true;
}
template<class Item>
bool Compact::replace(Id id, std::span<const Item> values, std::vector<Item> Cold::* member) {
    const auto s = slot(id);
    if (!s || data.revision == max_id || !valid(values, id, n)) return false;
    auto& list = data.cold[s - 1].*member;
    constexpr auto stride = std::same_as<Item, Edge> ? edge_bytes : episode_bytes;
    const auto bytes = data.bytes - stride * list.size() + stride * values.size();
    if (bytes > domain_cap) return false;
    std::vector<Item> staged(values.begin(), values.end());
    list.swap(staged);
    data.bytes = bytes;
    ++data.revision;
    return true;
}
bool Compact::replace_edges(Id id, std::span<const Edge> values) {
    return replace(id, values, &Cold::edges);
}
bool Compact::replace_episodes(Id id, std::span<const Episode> values) {
    return replace(id, values, &Cold::episodes);
}

namespace {
// Private experiment only. No SAVE/CRPGTIME code point.
constexpr unsigned magic = 0x3042414c; // LAB0
Id checksum(std::span<const std::uint8_t> bytes) {
    Id h = 14695981039346656037ULL;
    for (auto byte : bytes) h = (h ^ byte) * 1099511628211ULL;
    return h;
}
struct BadImage {};
struct Reader {
    std::span<const std::uint8_t> rest;
    Id get(unsigned width) {
        if (rest.size() < width) throw BadImage{};
        Id v = 0;
        for (unsigned i = 0; i < width; ++i) v |= Id{rest[i]} << (8 * i);
        rest = rest.subspan(width);
        return v;
    }
    std::uint16_t small() { return static_cast<std::uint16_t>(get(2)); }
    Score score() { return std::bit_cast<Score>(small()); }
};
}

Bytes Compact::save() const {
    if (!validate()) throw std::logic_error("invalid candidate");
    Bytes out;
    out.reserve(data.bytes);
    auto put = [&](Id v, unsigned bytes) {
        for (unsigned i = 0; i < bytes; ++i) out.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
    };
    put(magic, 4);
    put(1, 4);
    put(n, 4);
    put(data.hot.size(), 4);
    put(data.revision, 8);
    for (std::size_t i = 0; i < data.hot.size(); ++i) {
        const auto& c = data.cold[i];
        put(data.hot[i].owner, 8);
        for (auto x : data.hot[i].fields) put(x, 2);
        for (auto x : c.interests) {
            put(x.key, 2);
            put(x.weight, 2);
        }
        put(c.edges.size(), 2);
        put(c.episodes.size(), 2);
        for (auto x : c.edges) {
            put(x.target, 8);
            put(x.tick, 8);
            put(x.cause, 8);
            put(x.context, 2);
            put(x.trust, 2);
        }
        for (auto x : c.episodes) {
            put(x.source, 8);
            put(x.tick, 8);
            put(x.cause, 8);
            put(x.kind, 2);
            put(x.appraisal, 2);
            put(x.confidence, 2);
        }
    }
    put(checksum(out), 8);
    if (out.size() != data.bytes) throw std::logic_error("budget drift");
    return out;
}

bool Compact::load(std::span<const std::uint8_t> bytes) try {
    if (bytes.size() > domain_cap || bytes.size() < envelope) return false;
    Reader r{bytes.first(bytes.size() - 8)};
    if (Reader{bytes.last(8)}.get(8) != checksum(r.rest) ||
        r.get(4) != magic || r.get(4) != 1 || r.get(4) != n) return false;
    auto count = r.get(4);
    Data next;
    next.revision = r.get(8);
    if (!next.revision || count > n || count > r.rest.size() / owner_bytes) return false;
    next.hot.reserve(count);
    next.cold.reserve(count);
    Row row;
    row.enabled = true;
    row.interests.resize(8);
    for (Id i = 0; i < count; ++i) {
        const auto owner = r.get(8);
        for (auto& x : row.fields) x = r.score();
        for (auto& x : row.interests) x = {r.small(), r.score()};
        const auto e = r.small(), m = r.small();
        if (e > 256 || m > 256 || width(e, m) - owner_bytes > r.rest.size()) return false;
        row.edges.resize(e);
        row.episodes.resize(m);
        for (auto& x : row.edges) x = {r.get(8), r.get(8), r.get(8), r.small(), r.score()};
        for (auto& x : row.episodes) x = {r.get(8), r.get(8), r.get(8), r.small(), r.score(), r.small()};
        if (!insert(next, owner, row)) return false;
    }
    if (!r.rest.empty() || next.bytes != bytes.size()) return false;
    next.slots = index(n, next.hot);
    data = std::move(next);
    return true;
} catch (BadImage&) {
    return false;
} catch (std::bad_alloc&) {
    return false;
}
}
