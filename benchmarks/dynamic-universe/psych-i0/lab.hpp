#pragma once
// Isolated I0 comparison. Nothing in this directory belongs to CoreRPG's public API.
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace lab {
using Id = std::uint64_t;
using Bytes = std::vector<std::uint8_t>;
using Score = std::int16_t; // [-1000,1000]
struct Interest {
    std::uint16_t key; // 1..256
    Score weight;
    bool operator==(const Interest&) const = default;
};
struct Edge {
    Id target, tick, cause;
    std::uint16_t context; // 1..16
    Score trust;
    bool operator==(const Edge&) const = default;
};
struct Episode {
    Id source, tick, cause;
    std::uint16_t kind; // 1..16
    Score appraisal;
    std::uint16_t confidence; // 0..1000
    bool operator==(const Episode&) const = default;
};
struct Row {
    bool enabled{};
    std::array<Score,16> fields{}; // traits, aptitudes, dynamic. Mutate index 10.
    std::vector<Interest> interests;
    std::vector<Edge> edges;
    std::vector<Episode> episodes;
    bool operator==(const Row&) const = default;
};
// Dense input order only for fixtures. Real EntityIds 1..N. Off => no properties.
// Exactly 8 interests for enabled rows, strictly increasing keys. Edges strictly by
// target. Episodes strictly by cause. Nonzero ticks/causes. No self references.
// References may point to a resident without psychology.
using Input = std::vector<Row>;
struct Store {
    virtual ~Store() = default;
    virtual void retain(bool) {} // A-only diagnostic with a live snapshot
    virtual bool activate(const Input&) = 0;
    virtual Row read(Id) const = 0;
    virtual Score peek(Id) const = 0; // field 10
    virtual bool adjust(std::span<const Id>, int delta) = 0; // distinct, +/-1, 1..64
    virtual bool replace_edges(Id, std::span<const Edge>) = 0;
    virtual bool replace_episodes(Id, std::span<const Episode>) = 0;
    virtual Bytes save() const = 0;
    virtual bool load(std::span<const std::uint8_t>) = 0;
};
std::unique_ptr<Store> typed(std::size_t residents, bool indexed = true);
std::unique_ptr<Store> compact(std::size_t residents);
void oracle();
}
