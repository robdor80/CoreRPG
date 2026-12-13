#pragma once
#include <corerpg/memory.hpp>
#include <span>
#include <string>
#include <variant>

namespace corerpg::psych {
struct Row;
namespace social {
using memory::Access;
using memory::Tick;
using memory::Use;
using Key = std::uint16_t;
using ObjectiveId = std::uint64_t;
struct Axis {
    std::string dimension, context, unit;
    Access access{};
    std::int16_t minimum{-1000}, maximum{1000};
    std::uint8_t scale{};
    bool saturate{};
    std::optional<std::int16_t> initial{};
    Tick duration{}; // replacement only, half-open
};
struct Definition {
    std::string key;
    std::uint32_t version{};
    Access access{};
};
enum class State : std::uint8_t { active = 1, suspended, achieved, retired };
enum class Link : std::uint8_t { entity = 1, definition, evidence };
struct Reference {
    Link kind{};
    std::uint64_t key{};
    auto operator<=>(const Reference &) const = default;
};
struct Goal {
    Key definition{};
    std::int16_t priority{};
    State state{State::active};
    Tick end{};
    std::uint8_t count{};
    std::array<Reference, 8> links{};
    bool operator==(const Goal &) const = default;
};
struct Change {
    ObjectiveId id{}; // zero allocates, nonzero changes priority and/or state only
    Goal goal;
};
enum class Operation : std::uint8_t { set = 1, add, unknown };
struct Edit {
    Key axis{};
    Operation operation{};
    std::int64_t amount{};
};
struct Effects {
    std::array<Edit, 12> edits{};
    unsigned count{};
    std::optional<Change> objective{};
};
struct Plan {
    unsigned additions{}, references{};
    bool create{}, resume{};
    bool operator==(const Plan &) const = default;
};
struct Experience {
    EntityId owner;
    const Row &profile; // previous, or validated first enrollment
    Access access;
    const memory::Observation &observation;
    memory::Belief belief;
    Tick now;
};
struct Rules {
    std::uint32_t version{};
    std::vector<std::uint8_t> manifest;
    std::vector<Axis> axes;
    std::vector<Definition> definitions;
    Plan (*reserve)(const AgendaRequest &, EntityId) noexcept {};
    bool (*evaluate)(const Experience &, Effects &) noexcept {};
    // Complete compartment grant, including knowledge of owner. Zero epoch denies.
    std::uint64_t (*grant)(const WorldState &, EntityId, EntityId, Use, Access) noexcept {};
    bool (*recognizes)(const WorldState &, EntityId, EntityId, Use, Access) noexcept {};
};
enum class Presence : std::uint8_t { absent = 1, implicit, known, unknown, expired };
struct Opinion {
    EntityId target;
    Key axis{};
    Presence presence{};
    std::int16_t value{};
    Tick since{};
    bool operator==(const Opinion &) const = default;
};
struct Aim {
    std::uint64_t ordinal{}; // local to granted compartment, never a writer ID
    Key definition{};
    std::int16_t priority{};
    State state{};
    Tick begin{}, end{};
    bool operator==(const Aim &) const = default;
};
using Item = std::variant<Opinion, Aim>;
enum class Kind { opinions, objectives, active };
struct Search {
    Access access{Access::personal};
    Use use{Use::owner};
    Kind kind{};
    EntityId target{};
    Key axis{};
    bool operator==(const Search &) const = default;
};
class Continuation {
    friend class psych::Campaign;
    std::shared_ptr<const int> session;
    EntityId principal, owner;
    Search search;
    std::uint64_t epoch{};
    std::size_t offset{};
    std::array<std::uint8_t, 32> digest{};

  public:
    bool operator==(const Continuation &) const = default;
};
class ObserverView {
    friend class psych::Campaign;
    std::vector<Item> data = std::vector<Item>(0);
    std::optional<Continuation> more;
    bool diagnostic{};

  public:
    static constexpr unsigned version = 1;
    std::span<const Item> items() const noexcept { return data; }
    const std::optional<Continuation> &next() const noexcept { return more; }
    bool inspection() const noexcept { return diagnostic; }
};
} // namespace social
} // namespace corerpg::psych
