#include <corerpg/autonomy.hpp>

#include <algorithm>
#include <tuple>

namespace corerpg::psych::autonomy {
namespace {

bool bounded(const Signals &values) noexcept {
    return std::ranges::all_of(values, [](auto n) { return n >= -signal_limit && n <= signal_limit; });
}

std::int32_t utility(const Candidate &candidate) noexcept {
    std::int32_t score = 0;
    for (std::size_t i = 0; i < candidate.signals.size(); ++i)
        score += std::int32_t{candidate.signals[i]} * candidate.weights[i];
    return score;
}

auto priority(const Candidate &candidate) noexcept {
    return std::tuple{candidate.obligation, candidate.goal_priority};
}

} // namespace

Selection select(std::span<const Candidate> candidates, std::uint64_t tick, std::optional<Key> incumbent,
                 std::uint32_t hysteresis) noexcept {
    if (candidates.size() > max_candidates)
        return {Status::limit};
    const Candidate *best = nullptr, *current = nullptr;
    std::int32_t best_score{}, current_score{};
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const auto &candidate = candidates[i];
        if (!candidate.key.action || !candidate.key.version || candidate.begin >= candidate.end ||
            !bounded(candidate.signals) || !bounded(candidate.weights) ||
            std::ranges::find(candidates.first(i), candidate.key, &Candidate::key) != candidates.first(i).end())
            return {Status::invalid};
        if (!candidate.gates.allow() || tick < candidate.begin || tick >= candidate.end)
            continue;
        const auto score = utility(candidate);
        if (incumbent == candidate.key) {
            current = &candidate;
            current_score = score;
        }
        if (!best || priority(candidate) > priority(*best) ||
            (priority(candidate) == priority(*best) &&
             (score > best_score || (score == best_score && candidate.key < best->key)))) {
            best = &candidate;
            best_score = score;
        }
    }
    if (!best)
        return {Status::no_action};
    if (current && priority(*current) == priority(*best) &&
        std::int64_t{best_score} - current_score <= hysteresis)
        return {Status::chosen, Choice{current->key, current_score, true}};
    return {Status::chosen, Choice{best->key, best_score, false}};
}

} // namespace corerpg::psych::autonomy
