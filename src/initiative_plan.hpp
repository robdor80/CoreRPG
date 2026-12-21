#pragma once

#include "initiative_wire.hpp"

namespace corerpg::detail::i6 {

enum class Feasibility { eligible, infeasible, waiting };

struct PlanningView {
    const void* input{};
    EntityId actor, object;
    Feasibility (*leaf)(const void*, const Task&, std::span<const Node>, std::uint32_t predecessors) {};
    bool (*eligible)(const void*, std::uint32_t action) {};
};

// The state is the value of the next immutable search act. A page performs
// at most eight attempted methods or leaf validations.
void expand(const Catalog&, Search&, const PlanningView&);
[[nodiscard]] bool search_matches(const Catalog&, const Search&) noexcept;
[[nodiscard]] bool plan_matches(const Catalog&, const Plan&) noexcept;

} // namespace corerpg::detail::i6
