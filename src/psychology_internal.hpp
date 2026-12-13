#pragma once
#include "personal_index.hpp"
#include "procedural_origin_internal.hpp"
#include "typed_persistence_internal.hpp"
#include <corerpg/psychology.hpp>

namespace corerpg::psych::detail {
using U = std::uint64_t;
using Pair = std::pair<U, EntityId>;
using State = typed::detail::State;
using View = std::span<const std::uint8_t>;
inline constexpr U reservation = 25 + 22 + 64 * 21 + 64 * 12;
inline constexpr U max_pairs = 262144;
struct Invalid {};
inline void require(bool test) {
    if (!test)
        throw Invalid{};
}
struct Block {
    std::shared_ptr<const Policy> policy;
    std::shared_ptr<const Bytes> descriptor;
    Lineage lineage;
    U activation{};
    Index<EntityId, std::shared_ptr<const Row>> rows;
    Index<Pair, Receipt> receipts;
    Index<EntityId, unsigned> reserved;
    U bytes{};
    unsigned owners{}, pairs{}, pending{}, slots{};
    U charge() const noexcept { return bytes + 8 + reservation * pending; }
    const Row *row(EntityId id) const noexcept {
        const auto *p = rows.get(id);
        return p ? p->get() : nullptr;
    }
    const Profile &profile(ProfileId id) const;
    bool selected(const AgendaRequest &) const noexcept;
    void reserve(EntityId, bool);
    void record(Pair, Receipt, std::shared_ptr<const Row>, bool);
    bool fits(const State &) const noexcept;
    bool same(const Block &) const noexcept;
    Bytes encode() const;
};
struct Decision {
    Outcome outcome;
    std::shared_ptr<const Row> row{};
    std::size_t edits{};
};
struct Root {
    WorldState world;
    RandomStreams rng;
    // Use throwing container constructors even when the candidate starts empty.
    Root() : world(WorldState::FreshCandidate{}), rng(CampaignSnapshot{}) {}
    Timeline timeline;
    std::shared_ptr<const int> session = std::make_shared<int>(0);
    const State &state() const noexcept { return *world.typed_state_; }
    const Block &block() const noexcept { return *state().psychology; }
    const Policy &policy() const noexcept { return *block().policy; }
    AgendaPropagationCursor cursor() const noexcept { return timeline.state_.evolution->propagation; }
    const AgendaRecord *current() const noexcept;
    bool blocked() const noexcept;
    bool partial() const noexcept;
    bool matches(const Evidence &) const noexcept;
    bool live(const Evidence &) const noexcept;
    void ack() noexcept;
    Decision decide(const Block &, const AgendaRecord &, EntityId, bool replay) const;
    View decode(View, const typed::Profile &, PersistenceLimits, const typed::AdmissionCatalog *,
                const ContentCatalog *);
    std::shared_ptr<const Block> rebuild(const Policy &, Lineage, View);
};
Bytes describe(const Policy &, const typed::Profile &);
const AgendaTransfer *transfer(const AgendaRequest &) noexcept;
std::span<const EntityId> audience(const AgendaRequest &) noexcept;
void put(Bytes &, U, unsigned);
} // namespace corerpg::psych::detail
