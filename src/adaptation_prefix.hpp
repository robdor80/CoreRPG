#pragma once
#include "adaptation.hpp"
#include <corerpg/autonomy.hpp>

namespace corerpg::detail::i7 {
// A method-local node index, a new executor or a different agenda generation
// must never allocate a second identity for a confirmed contribution.
struct Milestone {
    U origin{}, receipt{};
    std::uint32_t ordinal{};
    EntityId author;
    bool operator==(const Milestone&) const = default;
};
inline std::optional<Milestone> confirmed(const Timeline& timeline, U origin, U segment,
                                           U receipt, std::uint32_t offset, bool transit) {
    const auto* row = timeline.find(receipt);
    if (!origin || !row || row->receipt.state != TimedState::accepted) return {};
    const auto* step = std::get_if<AgendaCommitmentStep>(&row->request.payload);
    if (!step || step->operation.operation != CommitmentOperation::checkpoint ||
        step->operation.commitment != segment || step->operation.cursor < unsigned(transit)) return {};
    const auto local = step->operation.cursor - unsigned(transit);
    if (offset >= 8 || local >= 8 - offset) return {};
    return Milestone{origin, receipt, offset + local, row->request.actor};
}

inline bool compatible(const psych::autonomy::Procedure& from, const psych::autonomy::Procedure& to,
                       std::size_t done) noexcept {
    return done <= from.stages.size() && done < to.stages.size() &&
        from.recipe_version == to.recipe_version && from.pattern == to.pattern &&
        from.contact == to.contact && from.participants == to.participants &&
        std::equal(from.stages.begin(), from.stages.begin() + done, to.stages.begin());
}
} // namespace corerpg::detail::i7
