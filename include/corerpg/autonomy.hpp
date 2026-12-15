#pragma once
#include <corerpg/commitment.hpp>
#include <corerpg/memory.hpp>
#include <corerpg/knowledge.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace corerpg::psych::autonomy {

inline constexpr std::size_t max_candidates = 32;
inline constexpr std::int16_t signal_limit = 1000;

enum class Signal : std::size_t {
    personality, preference, interest, need, physiology, memory, belief, experience, aptitude, cost, count
};
using Signals = std::array<std::int16_t, static_cast<std::size_t>(Signal::count)>;

struct Key {
    std::uint32_t action{}, version{};
    std::uint64_t goal{};
    EntityId destination;
    auto operator<=>(const Key &) const = default;
};

struct Gates {
    bool known{}, permission{}, capability{}, competence{}, availability{}, resources{}, commitments{}, feasible{};
    [[nodiscard]] bool allow() const noexcept {
        return known && permission && capability && competence && availability && resources && commitments && feasible;
    }
};

struct Candidate {
    Key key;
    std::uint64_t begin{}, end{}; // Half-open authorized window.
    std::uint16_t obligation{};
    std::int16_t goal_priority{};
    Signals signals{}, weights{};
    Gates gates;
};

struct Choice {
    Key key;
    std::int32_t utility{};
    bool retained{};
    bool operator==(const Choice &) const = default;
};

enum class Status { chosen, no_action, invalid, limit };
struct Selection {
    Status status;
    std::optional<Choice> choice{};
};

// The selector has no writer, global state, allocation or random source.
[[nodiscard]] Selection select(std::span<const Candidate>, std::uint64_t tick,
                               std::optional<Key> incumbent = {}, std::uint32_t hysteresis = 0) noexcept;

// Declarative definitions supplied by a trusted, versioned pack. A zero
// ordinal leaves a signal unused. Destination and resource need recognition.
struct Rule {
    std::uint32_t action{}, version{};
    EntityId destination, resource;
    std::uint64_t quantity{};
    std::uint64_t begin{}, end{UINT64_MAX};
    std::uint16_t obligation{}, objective{}, personality{}, preference{}, need{}, aptitude{}, interest{}, competence{};
    std::optional<FactKey> credential;
    bool during_commitment{};
    std::int16_t minimum_competence{-1000};
    std::string capacity, condition;
    std::uint16_t minimum_capacity{};
    std::uint16_t remembered_kind{};
    memory::Access memory_access{memory::Access::personal};
    std::optional<memory::Claim> belief;
    Signals weights{};
    std::int16_t cost{};
};

struct StageMaterial {
    EntityId stock;
    std::uint64_t quantity{};
    bool input{};
    production::Outcome when{};
    bool operator==(const StageMaterial &) const = default;
};

// One real, interruptible stage. A missing counterparty means a purely
// personal checkpoint. A transfer always involves the session initiator.
struct Stage {
    std::uint32_t duration{};
    std::uint64_t kind{};
    EntityId counterparty;
    std::uint64_t amount{};
    std::string debit, credit;
    bool outbound{};
    bool consume{}; // Debit the matching quantitative reservation.
    std::vector<StageMaterial> materials{};
    production::Trial trial{};
    production::Operation operation{};
    bool operator==(const Stage &) const = default;
};

enum class Contact : std::uint8_t { individual, invitation, request, conversation, cooperation };

struct Procedure {
    std::uint32_t action{};
    std::uint64_t principal{}, authority{}, provenance{};
    Contact contact{};
    std::uint8_t participants{1}; // Upper bound. Shared methods require at least two.
    EntityId origin, site, equipment;
    std::uint32_t transit{}, retry{1};
    std::vector<Stage> stages;
    std::uint32_t recipe_version{};
    bool automated{};
    std::uint64_t reorder_below{};
    EntityId pattern{};
};

struct Rules {
    std::uint32_t version{};
    std::vector<std::uint8_t> manifest;
    std::vector<Rule> catalog;
    std::uint32_t hysteresis{};
    std::vector<std::uint64_t> wake_kinds; // Sorted material kinds whose personal receipts wake the recipient.
    bool wake_crossings{}, wake_commitments{};
    // Final writer check for the same action an explicit player request uses.
    // The ranker receives neither this callback nor the authoritative world.
    bool (*permit)(const WorldState &, EntityId, const Key &, std::uint64_t tick) noexcept {};
    std::vector<Procedure> procedures;
    EntityId (*initial_site)(EntityId) noexcept {}; // Immutable pack placement, covered by manifest.
    // Private response from the participant's own projection, after ranking.
    bool (*consent)(EntityId, EntityId initiator, Contact, const Candidate &) noexcept {};
};

struct OperationalView {
    EntityId actor;
    std::uint64_t tick{};
    std::array<Candidate, max_candidates> candidates{};
    std::size_t count{};
    [[nodiscard]] std::span<const Candidate> options() const noexcept {
        return std::span{candidates}.first(count);
    }
};

struct Intention {
    std::uint64_t id{}; // Agenda ID of the decision that created this proposal.
    Key key;
    std::uint64_t expires{}, review{};
    bool operator==(const Intention &) const = default;
};

} // namespace corerpg::psych::autonomy
