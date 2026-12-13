#pragma once
#include "lab.hpp"

namespace lab {
// Hypothesis for the lab: leave 2 MiB of the 16 MiB typed envelope for
// enrollments, schema and other properties. Never a production quota.
constexpr std::size_t domain_cap = 14 * 1024 * 1024;
constexpr std::size_t envelope = 32, owner_bytes = 76, edge_bytes = 28, episode_bytes = 30;
struct Hot {
    Id owner;
    std::array<Score,16> fields;
};
struct Cold {
    std::array<Interest,8> interests;
    std::vector<Edge> edges;
    std::vector<Episode> episodes;
};
class Compact final : public Store {
    struct Data {
        std::vector<Hot> hot;
        std::vector<Cold> cold;
        std::vector<std::uint32_t> slots; // derived, ordinal + 1
        std::size_t bytes = envelope;
        Id revision = 1;
    };
    Data data;
    std::size_t n;
    std::uint32_t slot(Id) const;
    bool insert(Data&, Id, const Row&) const;
    template<class Item> bool replace(Id, std::span<const Item>, std::vector<Item> Cold::*);
public:
    explicit Compact(std::size_t residents);
    bool activate(const Input&) override;
    Row read(Id) const override;
    Score peek(Id) const override;
    bool adjust(std::span<const Id>, int) override;
    bool replace_edges(Id, std::span<const Edge>) override;
    bool replace_episodes(Id, std::span<const Episode>) override;
    Bytes save() const override;
    bool load(std::span<const std::uint8_t>) override;
    void rebuild();
    bool validate() const;
    std::size_t size() const { return data.bytes; }
    struct Change { std::uint32_t index; Score value; };
    using Stage = std::array<Change,64>;
    bool stage(Stage&, std::span<const Id>, int) const;
};
}
