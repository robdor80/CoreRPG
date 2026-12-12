// Model of an opt-in selector that is total and reads only its own anchor's properties.
// This executable has no hook into CoreRPG's production validation or persistence.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <new>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <vector>

namespace {
using Id = std::uint64_t;
using Ids = std::span<const Id>;
using Projection = std::array<Id, 2>; // Sorted, with unused trailing entries set to zero.
using Forward = std::map<Id, Projection>;
using Reverse = std::map<Id, std::set<Id>>;

enum class Route { local, structural, admission, opaque };
enum class Status { accepted, invalid_scope, rejected };

bool has(Ids ids, Id id) { return std::ranges::binary_search(ids, id); }

void require(bool valid, const char* message) {
    if (!valid) throw std::runtime_error(message);
}

struct Delta {
    Forward forward;
    Reverse additions;
    std::vector<std::pair<Id, Id>> removals;
    std::vector<Id> anchors;
    std::size_t queries{};
    std::uint64_t from{}, to{};
};

class Index {
public:
    template<class Project>
    void rebuild(Ids anchors, std::uint64_t revision, Project project) {
        Forward forward;
        Reverse reverse;
        for (const auto anchor : anchors) {
            const auto links = project(anchor);
            forward.emplace(anchor, links);
            for (const auto target : links) {
                if (target != 0) reverse[target].insert(anchor);
            }
        }
        forward_.swap(forward);
        reverse_.swap(reverse);
        revision_ = revision;
    }

    template<class Project>
    std::optional<Delta> stage(std::uint64_t from, std::uint64_t to, Route route, Ids participants,
                               Ids changed, Project project) const {
        if (route != Route::local || revision_ != from) return std::nullopt;
        Delta delta;
        delta.from = from;
        delta.to = to;
        for (const auto participant : participants) {
            if (forward_.contains(participant)) delta.anchors.push_back(participant);
            if (const auto bucket = reverse_.find(participant); bucket != reverse_.end())
                delta.anchors.insert(delta.anchors.end(), bucket->second.begin(), bucket->second.end());
        }
        for (const auto anchor : changed) {
            const auto found = forward_.find(anchor);
            if (found == forward_.end()) return std::nullopt;
            const auto before = found->second;
            const auto after = project(anchor);
            ++delta.queries;
            if (after == before) continue;
            delta.forward.emplace(anchor, after);
            delta.anchors.push_back(anchor);
            for (const auto target : before) {
                if (target != 0 && std::ranges::find(after, target) == after.end())
                    delta.removals.emplace_back(target, anchor);
            }
            for (const auto target : after) {
                if (target != 0 && std::ranges::find(before, target) == before.end())
                    delta.additions[target].insert(anchor);
            }
        }
        std::ranges::sort(delta.anchors);
        delta.anchors.erase(std::ranges::unique(delta.anchors).begin(), delta.anchors.end());
        return delta;
    }

    [[nodiscard]] Projection candidate(const Delta& delta, Id anchor) const {
        if (const auto found = delta.forward.find(anchor); found != delta.forward.end()) return found->second;
        return cached(anchor);
    }

    void commit(Delta& delta) {
        require(revision_ == delta.from, "stale index update");
        for (const auto& [anchor, links] : delta.forward) forward_.find(anchor)->second = links;
        for (const auto& [target, anchor] : delta.removals) reverse_.find(target)->second.erase(anchor);
        while (!delta.additions.empty()) {
            auto bucket = delta.additions.extract(delta.additions.begin());
            if (auto found = reverse_.find(bucket.key()); found != reverse_.end()) {
                found->second.merge(bucket.mapped());
            } else {
                reverse_.insert(std::move(bucket));
            }
        }
        for (const auto& [target, anchor] : delta.removals) {
            if (auto found = reverse_.find(target); found != reverse_.end() && found->second.empty())
                reverse_.erase(found);
        }
        revision_ = delta.to;
    }

    void invalidate() noexcept { revision_.reset(); }

private:
    [[nodiscard]] Projection cached(Id anchor) const {
        if (const auto found = forward_.find(anchor); found != forward_.end()) return found->second;
        return {};
    }

    Forward forward_;
    Reverse reverse_;
    std::optional<std::uint64_t> revision_;
};

struct Validation {
    Status status{};
    std::vector<Id> visited;
    bool operator==(const Validation&) const = default;
};

template<class Project>
Validation validate(Ids anchors, Ids participants, Ids scope, Id rejected, Project project) {
    Validation result;
    for (const auto anchor : anchors) {
        const auto links = project(anchor);
        if (!has(participants, anchor) && std::ranges::none_of(links, [&](Id id) {
                return id != 0 && has(participants, id);
            })) continue;
        if (!has(scope, anchor) || std::ranges::any_of(links, [&](Id id) { return id != 0 && !has(scope, id); })) {
            result.status = Status::invalid_scope;
            return result;
        }
        result.visited.push_back(anchor);
        if (anchor == rejected) {
            result.status = Status::rejected;
            return result;
        }
    }
    return result;
}

void exercise(std::size_t scale) {
    constexpr Id actor = 1, policy = 2, other = 4;
    std::vector<Id> anchors;
    for (Id id = 1; id <= scale + 1; ++id) {
        if (id != 3) anchors.push_back(id);
    }
    const Id movable = anchors.back();
    const auto fixed = [&](Id anchor) -> Projection {
        return anchor == policy ? Projection{} : Projection{policy, 0};
    };
    const auto with_link = [&](Id anchor) -> Projection {
        return anchor == movable ? Projection{actor, policy} : fixed(anchor);
    };
    const auto with_new_link = [&](Id anchor) -> Projection {
        return anchor == movable ? Projection{policy, other} : fixed(anchor);
    };

    Index index;
    index.rebuild(anchors, 1, fixed);
    const auto compare = [&](std::uint64_t from, Ids participants, Ids changed, Ids scope, Id rejected,
                             auto project, Status expected, bool publish) {
        auto delta = index.stage(from, from + 1, Route::local, participants, changed, project);
        require(delta.has_value(), "missing derived plan");
        std::size_t full_queries = 0;
        const auto full = validate(anchors, participants, scope, rejected, [&](Id anchor) {
            ++full_queries;
            return project(anchor);
        });
        const auto reduced = validate(delta->anchors, participants, scope, rejected,
            [&](Id anchor) { return index.candidate(*delta, anchor); });
        require(full == reduced && full.status == expected, "different ordered validation");
        if (publish) {
            require(full.status == Status::accepted, "only accepted candidates may publish");
            index.commit(*delta);
        }
        return std::array{full_queries, delta->queries, delta->anchors.size(), full.visited.size()};
    };

    const std::array participants{actor, other};
    const std::array ordinary_scope{actor, policy, other};
    const auto ordinary = compare(1, participants, participants, ordinary_scope, 0, fixed,
                                  Status::accepted, true);
    // A changed anchor can add an incoming edge to a participant.
    const std::array change{movable};
    const std::array shared_scope{actor, policy, other, movable};
    compare(2, participants, change, shared_scope, movable, with_link, Status::rejected, false);
    try {
        (void)index.stage(2, 3, Route::local, participants, change,
                          [](Id) -> Projection { throw std::bad_alloc{}; });
        require(false, "injected preparation failure was ignored");
    } catch (const std::bad_alloc&) {
        compare(2, participants, {}, ordinary_scope, 0, fixed, Status::accepted, false);
    }
    compare(2, participants, change, shared_scope, 0, with_link, Status::accepted, true);
    compare(3, participants, {}, ordinary_scope, 0, with_link, Status::invalid_scope, false);
    // Moving the edge away from a participant tests the old/new union, with eligibility
    // still computed in the candidate. A later write to the new target requires the anchor.
    constexpr std::array actor_only{actor};
    compare(3, actor_only, change, ordinary_scope, 0, with_new_link, Status::accepted, true);
    constexpr std::array other_only{other};
    compare(4, other_only, {}, ordinary_scope, 0, with_new_link, Status::invalid_scope, false);
    compare(4, other_only, change, ordinary_scope, 0, fixed, Status::accepted, true);
    compare(5, other_only, {}, ordinary_scope, 0, fixed, Status::accepted, false);

    // Every item observes the shared policy. No synthetic truncation hides the bucket's cost.
    constexpr std::array shared{policy};
    const auto fanout = compare(5, shared, {}, ordinary_scope, 0, fixed, Status::invalid_scope, false);
    require(fanout[2] == scale, "lost a shared dependency");
    compare(5, shared, {}, ordinary_scope, actor, fixed, Status::rejected, false);
    for (const auto route : {Route::structural, Route::admission, Route::opaque})
        require(!index.stage(5, 6, route, participants, {}, fixed), "missing full-walk fallback");
    require(!index.stage(4, 6, Route::local, participants, {}, fixed), "stale cache used");

    // Restore and structural publication may replace the whole authoritative state.
    index.invalidate();
    const Id newly_admitted = scale + 2;
    anchors.push_back(newly_admitted);
    require(!index.stage(5, 6, Route::local, participants, {}, fixed), "invalidated cache used");
    index.rebuild(anchors, 6, with_link);
    compare(6, participants, {}, ordinary_scope, 0, with_link, Status::invalid_scope, false);
    const auto new_links = [&](Id anchor) -> Projection {
        return anchor == newly_admitted ? Projection{actor, policy} : fixed(anchor);
    };
    index.rebuild(anchors, 7, new_links);
    const std::array admission_scope{actor, policy, other, newly_admitted};
    compare(7, participants, {}, admission_scope, 0, new_links, Status::accepted, false);

    for (const auto& [name, counts] : {std::pair{"ordinary", ordinary}, std::pair{"shared-policy", fanout}}) {
        std::cout << scale << ',' << name;
        for (const auto count : counts) std::cout << ',' << count;
        std::cout << '\n';
    }
}
} // namespace

int main() {
    std::cout << "enrolled,scenario,full_provider_calls,index_provider_calls,selected_anchors,validator_calls\n";
    for (const auto scale : {1'000, 10'000, 30'000}) exercise(scale);
}
