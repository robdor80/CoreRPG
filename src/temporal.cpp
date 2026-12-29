#include "agenda_internal.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <tuple>

namespace corerpg::detail {
namespace {
constexpr auto sign = std::uint64_t{1} << 63U;

std::uint64_t magnitude(std::int64_t rate) noexcept {
    const auto bits = static_cast<std::uint64_t>(rate);
    return rate < 0 ? std::uint64_t{0} - bits : bits;
}
} // namespace

std::uint64_t ordered_value(std::int64_t value) noexcept {
    return static_cast<std::uint64_t>(value) ^ sign;
}

std::int64_t signed_value(std::uint64_t value) noexcept {
    return value < sign ? INT64_MIN + static_cast<std::int64_t>(value)
                        : static_cast<std::int64_t>(value - sign);
}

std::int64_t project(const TemporalAnchor& anchor, std::uint64_t tick) noexcept {
    const auto& row = anchor.definition;
    const auto& rule = row.rule;
    if (!rule.enabled || !rule.rate) return row.value;
    const bool rising = rule.rate > 0;
    const auto value = ordered_value(row.value);
    const auto bound = ordered_value(rising ? rule.maximum : rule.minimum);
    const auto remaining = rising ? bound - value : value - bound;
    const auto step = magnitude(rule.rate);
    const auto duration = tick - anchor.tick;
    if (duration > remaining / step) return rising ? rule.maximum : rule.minimum;
    const auto displacement = duration * step;
    return signed_value(rising ? value + displacement : value - displacement);
}

bool dependencies_valid(const TemporalDependencies& keys) noexcept {
    std::uint64_t previous{};
    bool ended{};
    for (const auto key : keys) {
        if (!key) ended = true;
        else {
            if (ended || key <= previous) return false;
            previous = key;
        }
    }
    return true;
}

bool enrollment_valid(const TemporalEnrollment& row, std::uint64_t last) noexcept {
    if (!row.identity.owner.is_valid() || row.identity.owner.value() > last || !row.identity.subsystem ||
        row.rule.version != 1 || row.rule.minimum > row.value || row.value > row.rule.maximum ||
        row.rule.threshold_count > row.rule.thresholds.size() || !dependencies_valid(row.dependencies))
        return false;
    const auto thresholds = std::span{row.rule.thresholds}.first(row.rule.threshold_count);
    return std::ranges::is_sorted(thresholds) &&
        std::ranges::adjacent_find(thresholds) == thresholds.end() &&
        std::ranges::all_of(std::span{row.rule.thresholds}.subspan(thresholds.size()),
                            [](auto value) { return value == 0; });
}

bool change_valid(const AgendaTemporalChange& change, std::uint64_t last) noexcept {
    if (change.minimum > change.maximum || !change.principal || !change.authority || !change.provenance)
        return false;
    if (change.dependency) {
        if (change.identity != TemporalIdentity{} || change.replace_dependencies) return false;
    } else if (!change.identity.owner.is_valid() || change.identity.owner.value() > last ||
               !change.identity.subsystem) return false;
    return change.replace_dependencies ? dependencies_valid(change.dependencies)
                                       : change.dependencies == TemporalDependencies{};
}

std::uint8_t sides(const TemporalEnrollment& row) noexcept {
    std::uint8_t mask{};
    for (std::size_t i = 0; i < row.rule.threshold_count; ++i)
        if (row.value >= row.rule.thresholds[i]) mask |= static_cast<std::uint8_t>(1U << i);
    return mask;
}

TemporalPlan plan(const TemporalAnchor& anchor, std::uint32_t slot) noexcept {
    TemporalPlan result;
    const auto& row = anchor.definition;
    const auto& rule = row.rule;
    if (!rule.enabled || !rule.rate) return result;
    const bool rising = rule.rate > 0;
    const auto value = ordered_value(row.value);
    const auto step = magnitude(rule.rate);
    for (std::size_t i = 0; i < rule.threshold_count; ++i) {
        const auto threshold = rule.thresholds[i];
        const bool above = (anchor.sides & (1U << i)) != 0;
        if (rising ? above || threshold <= row.value || threshold > rule.maximum
                   : !above || threshold > row.value || threshold <= rule.minimum) continue;
        const auto ordered = ordered_value(threshold);
        const auto distance = rising ? ordered - value : value - ordered + 1U;
        const auto ticks = distance / step + static_cast<std::uint64_t>(distance % step != 0);
        if (ticks > UINT64_MAX - anchor.tick) continue;
        const auto due = anchor.tick + ticks;
        ++result.crossings;
        if (!result.key || due < result.key->due) {
            result.key = AgendaKey{due, AgendaClass::temporal_crossing, static_cast<std::uint64_t>(slot) + 1};
            result.threshold = i;
        }
    }
    return result;
}

bool validate_temporal(const TimelineSnapshot& s, std::uint64_t last, std::uint64_t charged,
                       std::span<const AgendaRecord* const> by_id, std::span<const AgendaRecord* const> by_execution,
                       std::optional<AgendaKey>& next) {
    if (!s.temporal_version) return s.anchors.empty() && !s.development_charge && s.development_frozen.empty();
    if (s.development_frozen.size() > s.anchors.size() ||
        std::ranges::any_of(s.development_frozen, [](auto v){return v > 1;})) return false;
    if (s.temporal_version != 1 || !s.evolution || s.anchors.size() > AgendaConfig::max_pending_entries ||
        s.anchors.size() > (s.agenda->entry_bytes - charged) / temporal_anchor_bytes) return false;
    charged += s.anchors.size() * temporal_anchor_bytes;
    struct History {
        const TemporalDependencies* dependencies{};
        std::optional<AgendaKey> last_direct, witness, origin;
        std::uint64_t direct{}, possible_shared{}, shared_baseline{};
        std::uint64_t generation{1}, direct_at_witness{}, possible_at_witness{};
        std::uint8_t crossed{};
    };
    std::map<TemporalIdentity, std::uint32_t> slots;
    std::multimap<std::uint64_t, std::uint32_t> openings;
    std::vector<History> histories(s.anchors.size());
    std::size_t pending = by_id.size() - by_execution.size();
    std::optional<AgendaKey> last_wake;
    if (s.frontier && s.frontier->priority == AgendaClass::temporal_crossing) {
        const auto& crossing = std::get<AgendaTemporalCrossing>(by_id[s.frontier->id - 1]->request.payload);
        last_wake = AgendaKey{s.frontier->due, AgendaClass::temporal_crossing, crossing.slot + 1ULL};
    }
    for (std::uint32_t slot = 0; slot < s.anchors.size(); ++slot) {
        const auto& anchor = s.anchors[slot];
        if (!enrollment_valid(anchor.definition, last) || !anchor.generation || anchor.tick > s.now ||
            (anchor.generation == 1) != (anchor.cause == 0) ||
            (!anchor.definition.rule.enabled && anchor.generation != 1) ||
            !slots.emplace(anchor.definition.identity, slot).second) return false;
        histories[slot].dependencies = &anchor.definition.dependencies;
        if (!anchor.cause) continue;
        if (anchor.cause > by_id.size()) return false;
        const auto& record = *by_id[anchor.cause - 1];
        const auto* change = std::get_if<AgendaTemporalChange>(&record.request.payload);
        const auto& row = anchor.definition;
        if (!change || record.receipt.state != TimedState::accepted || record.request.key.due != anchor.tick ||
            (change->dependency ? std::ranges::find(row.dependencies, change->dependency) == row.dependencies.end()
                                : change->identity != row.identity) ||
            change->rate != row.rule.rate || change->minimum != row.rule.minimum || change->maximum != row.rule.maximum ||
            (change->replace_dependencies && change->dependencies != row.dependencies)) return false;
        openings.emplace(anchor.cause, slot);
    }
    // Before the first persisted replacement the original subscriptions are
    // unknown. Without a replacement the current subscriptions held throughout.
    for (const auto* record : by_execution) {
        const auto* change = std::get_if<AgendaTemporalChange>(&record->request.payload);
        if (!change || !change->replace_dependencies || record->receipt.state != TimedState::accepted) continue;
        const auto found = slots.find(change->identity);
        if (found == slots.end()) return false;
        histories[found->second].dependencies = nullptr;
    }
    std::map<std::uint64_t, std::vector<AgendaKey>> shared_by_key;
    std::vector<AgendaKey> shared(0);
    const auto shared_prefix = [&](const TemporalDependencies* dependencies, std::optional<AgendaKey> through = {}) {
        const auto count_through = [through](const auto& keys) {
            return through ? static_cast<std::size_t>(std::ranges::upper_bound(keys, *through) - keys.begin())
                           : keys.size();
        };
        if (!dependencies) return count_through(shared);
        std::size_t count{};
        for (const auto key : *dependencies)
            if (const auto found = shared_by_key.find(key); found != shared_by_key.end())
                count += count_through(found->second);
        return count;
    };
    const auto observe = [&](History& history, std::uint64_t generation, std::optional<AgendaKey> origin,
                             AgendaKey key) {
        const auto possible = history.direct + history.possible_shared +
            (shared_prefix(history.dependencies) - history.shared_baseline);
        if (generation < history.generation || (history.last_direct && origin < history.last_direct)) return false;
        const auto delta = generation - history.generation;
        if (delta < history.direct - history.direct_at_witness) return false;
        if (delta) {
            if (!origin || (history.witness && origin <= history.witness)) return false;
            const auto possible_at_origin = history.direct + history.possible_shared +
                (shared_prefix(history.dependencies, origin) - history.shared_baseline);
            if (possible_at_origin < history.possible_at_witness ||
                delta > possible_at_origin - history.possible_at_witness) return false;
            history.crossed = 0;
        } else if (origin != history.origin) return false;
        history.generation = generation;
        history.origin = origin;
        history.witness = key;
        history.direct_at_witness = history.direct;
        history.possible_at_witness = possible;
        return true;
    };
    std::optional<std::tuple<std::uint64_t, std::uint32_t, std::int64_t>> previous_crossing;
    std::uint64_t previous_crossing_id{};
    for (const auto* record : by_execution) {
        const auto& request = record->request;
        const auto* change = std::get_if<AgendaTemporalChange>(&request.payload);
        if (change && record->receipt.state == TimedState::accepted) {
            if (change->dependency) {
                shared.push_back(request.key);
                shared_by_key.try_emplace(change->dependency, 0).first->second.push_back(request.key);
            } else {
                const auto found = slots.find(change->identity);
                if (found == slots.end()) return false;
                const auto& anchor = s.anchors[found->second];
                if (!anchor.definition.rule.enabled || !anchor.cause ||
                    request.key > by_id[anchor.cause - 1]->request.key) return false;
                auto& history = histories[found->second];
                ++history.direct;
                history.last_direct = request.key;
                if (change->replace_dependencies) {
                    history.possible_shared += shared_prefix(history.dependencies) - history.shared_baseline;
                    history.dependencies = &change->dependencies;
                    history.shared_baseline = shared_prefix(history.dependencies);
                }
            }
            const auto [first, end] = openings.equal_range(request.key.id);
            for (auto it = first; it != end; ++it) {
                const auto slot = it->second;
                if (!observe(histories[slot], s.anchors[slot].generation, request.key, request.key)) return false;
            }
        }
        const auto* crossing = std::get_if<AgendaTemporalCrossing>(&request.payload);
        if (!crossing) continue;
        if (crossing->slot >= s.anchors.size() || !request.key.due) return false;
        const auto& anchor = s.anchors[crossing->slot];
        const auto& row = anchor.definition;
        const auto thresholds = std::span{row.rule.thresholds}.first(row.rule.threshold_count);
        const auto threshold = std::ranges::find(thresholds, crossing->threshold);
        const auto key = std::tuple{request.key.due, crossing->slot, crossing->threshold};
        if ((previous_crossing && key <= *previous_crossing) || request.key.id <= previous_crossing_id ||
            (crossing->value >= crossing->threshold) != crossing->rising ||
            !row.rule.enabled || row.identity.owner != request.actor ||
            row.identity.subsystem != crossing->subsystem || crossing->generation > anchor.generation ||
            threshold == thresholds.end() || (crossing->generation == 1) != request.causes.empty() ||
            (crossing->generation < anchor.generation && request.key.due > anchor.tick)) return false;
        previous_crossing = key;
        previous_crossing_id = request.key.id;
        auto& history = histories[crossing->slot];
        std::optional<AgendaKey> origin;
        if (!request.causes.empty()) {
            const auto& parent = *by_id[request.causes.front().id - 1];
            const auto* source = std::get_if<AgendaTemporalChange>(&parent.request.payload);
            if (!source || parent.receipt.state != TimedState::accepted ||
                (source->dependency ? history.dependencies &&
                    std::ranges::find(*history.dependencies, source->dependency) == history.dependencies->end()
                    : source->identity != row.identity) ||
                (source->rate > 0) != crossing->rising || !source->rate ||
                crossing->value < source->minimum || crossing->value > source->maximum) return false;
            origin = parent.request.key;
        }
        if (!observe(history, crossing->generation, origin, request.key)) return false;
        const auto bit = static_cast<std::uint8_t>(1U << (threshold - thresholds.begin()));
        if (history.crossed & bit) return false;
        history.crossed |= bit;
        if (crossing->generation == anchor.generation) {
            const auto due = request.key.due;
            if (due <= anchor.tick || project(anchor, due) != crossing->value ||
                (project(anchor, due - 1) >= crossing->threshold) == crossing->rising) return false;
        }
    }
    for (std::uint32_t slot = 0; slot < s.anchors.size(); ++slot) {
        const auto& anchor = s.anchors[slot];
        const auto& row = anchor.definition;
        const auto& history = histories[slot];
        if (!history.dependencies || *history.dependencies != row.dependencies ||
            anchor.sides != (sides(row) ^ history.crossed)) return false;
        if (slot < s.development_frozen.size() && s.development_frozen[slot]) continue;
        const auto future = plan(anchor, slot);
        if (!future.key) continue;
        if (future.key->due < s.now || (last_wake && *future.key < *last_wake) ||
            (s.frontier && s.frontier->priority == AgendaClass::temporal_change && future.key->due == s.frontier->due) ||
            ++pending > s.agenda->max_pending || future.crossings > (s.agenda->entry_bytes - charged) / crossing_charge)
            return false;
        charged += future.crossings * crossing_charge;
        if (!next || *future.key < *next) next = future.key;
    }
    return true;
}

} // namespace corerpg::detail

namespace corerpg {
namespace {
void reserve_more(auto& sequence, std::size_t size) {
    if (size > sequence.capacity()) sequence.reserve(std::max(size, sequence.capacity() * 2 + 1));
}
} // namespace

std::size_t Timeline::required_event_ordinals(std::uint64_t reserved_crossings) const noexcept {
    return event_ids_.size() + pending_.size() +
        static_cast<std::size_t>(reserved_crossings / detail::crossing_charge);
}

void Timeline::update_wake(std::uint32_t slot, std::optional<AgendaKey> key) noexcept {
    const auto position = wake_positions_[slot];
    if (!key) {
        if (position != no_position) remove_queue_entry(position);
    } else if (position == no_position) {
        wake_positions_[slot] = static_cast<std::uint32_t>(queue_.size());
        queue_.push_back(*key);
        promote_last();
    } else {
        const auto old = queue_[position];
        queue_[position] = *key;
        if (*key < old) sift_up(position);
        else sift_down(position);
    }
}

void Timeline::rebuild_temporal(const TimelineSnapshot& snapshot) {
    state_.temporal_version = snapshot.temporal_version;
    if (!state_.temporal_version) return;
    state_.anchors = snapshot.anchors;
    wake_positions_.resize(state_.anchors.size(), no_position);
    charged_bytes_ += state_.anchors.size() * detail::temporal_anchor_bytes;
    queue_.reserve(queue_.size() + state_.anchors.size());
    for (std::uint32_t slot = 0; slot < state_.anchors.size(); ++slot) {
        const auto& anchor = state_.anchors[slot];
        temporal_slots_.emplace(anchor.definition.identity, slot);
        if (slot < state_.development_frozen.size() && state_.development_frozen[slot]) continue;
        if (anchor.definition.rule.enabled)
            for (const auto key : anchor.definition.dependencies)
                if (key) subscriptions_.emplace(key, slot);
        const auto future = detail::plan(anchor, slot);
        if (future.key) queue_.push_back(*future.key);
        reserved_crossings_ += future.crossings * detail::crossing_charge;
    }
}

TimelineStatus Timeline::enroll_temporal(const WorldState& world, const TemporalEnrollment& row,
                                         TemporalEnrollmentAuthorization authorize) {
    if (!state_.temporal_version || advancing_ || !bound_to(world) ||
        (!queue_.empty() && queue_.front().due <= now()) ||
        !detail::enrollment_valid(row, world.entity_count()) || !world.contains(row.identity.owner))
        return TimelineStatus::invalid_request;
    if (!authorize) return TimelineStatus::authorization_required;
    advancing_ = true;
    const auto permitted = authorize(world, row);
    advancing_ = false;
    if (!permitted) return TimelineStatus::invalid_request;
    if (temporal_slots_.contains(row.identity)) return TimelineStatus::key_conflict;
    const auto slot = static_cast<std::uint32_t>(state_.anchors.size());
    const TemporalAnchor anchor{row, now(), 1, 0, detail::sides(row)};
    const auto future = detail::plan(anchor, slot);
    const auto reserve = future.crossings * detail::crossing_charge;
    if (slot >= AgendaConfig::max_pending_entries || (future.key && queue_.size() >= state_.agenda->max_pending) ||
        detail::temporal_anchor_bytes + reserve > state_.agenda->entry_bytes - charged_bytes_ - reserved_crossings_)
        return TimelineStatus::limit_exceeded;
    try {
        reserve_more(state_.anchors, slot + 1ULL);
        reserve_more(wake_positions_, slot + 1ULL);
        if (future.key) reserve_more(queue_, queue_.size() + 1);
        reserve_more(event_ids_, required_event_ordinals(reserved_crossings_ + reserve));
        decltype(subscriptions_) added{std::less<Subscription>{}};
        if (row.rule.enabled)
            for (const auto key : row.dependencies)
                if (key) added.emplace(key, slot);
        temporal_slots_.emplace(row.identity, slot);
        subscriptions_.merge(added);
    } catch (const std::bad_alloc&) {
        return TimelineStatus::allocation_failure;
    } catch (const std::length_error&) {
        return TimelineStatus::capacity_failure;
    }
    state_.anchors.push_back(anchor);
    wake_positions_.push_back(no_position);
    charged_bytes_ += detail::temporal_anchor_bytes;
    reserved_crossings_ += reserve;
    update_wake(slot, future.key);
    if (state_.continuation) state_.continuation->next = queue_.front();
    return TimelineStatus::completed;
}

std::optional<std::int64_t> Timeline::temporal_value(TemporalIdentity key, std::uint64_t tick) const noexcept {
    if (tick > now() || (!queue_.empty() && queue_.front().due <= tick)) return {};
    const auto found = temporal_slots_.find(key);
    if (found == temporal_slots_.end()) return {};
    const auto& anchor = state_.anchors[found->second];
    if (tick < anchor.tick) return {};
    return detail::project(anchor, tick);
}

std::optional<std::uint64_t> Timeline::temporal_frontier(TemporalIdentity key) const noexcept {
    const auto found = temporal_slots_.find(key);
    if (found == temporal_slots_.end()) return {};
    const auto position = wake_positions_[found->second];
    if (position == no_position) return {};
    return queue_[position].due;
}

TimelineStatus Timeline::execute_crossing(WorldState& world, AgendaKey key) {
    const auto slot = static_cast<std::uint32_t>(key.id - 1);
    auto& anchor = state_.anchors[slot];
    const auto next = detail::plan(anchor, slot);
    const auto& row = anchor.definition;
    const auto rising = row.rule.rate > 0;
    if (last_id_ == UINT64_MAX) return TimelineStatus::capacity_failure;
    AgendaRequest occurrence;
    occurrence.key = {key.due, key.priority, last_id_ + 1};
    occurrence.actor = row.identity.owner;
    occurrence.payload.emplace<AgendaTemporalCrossing>(slot, row.identity.subsystem, anchor.generation,
        row.rule.thresholds[next.threshold], detail::project(anchor, key.due), rising);
    if (anchor.cause) occurrence.causes.push_back({anchor.cause, CauseKind::association});
    reserve_more(heap_positions_, heap_positions_.size() + 1);
    const auto charge = detail::request_size(occurrence) + detail::agenda_receipt_size(true);
    const auto revision = world.revision();
    const auto id = occurrence.key.id;
    terminal_.try_emplace(id, occurrence, AgendaReceipt{TimedState::accepted, revision, revision,
        ActionRejection::none, typed::StateStatus::ok, {}, 0});
    ++last_id_;
    heap_positions_.push_back(no_position);
    event_ids_.push_back(id);
    charged_bytes_ += charge;
    reserved_crossings_ -= detail::crossing_charge;
    anchor.sides ^= static_cast<std::uint8_t>(1U << next.threshold);
    update_wake(slot, detail::plan(anchor, slot).key);
    state_.frontier = occurrence.key;
    state_.now = key.due;
    return TimelineStatus::completed;
}

TimelineStatus Timeline::apply_temporal_change(const AgendaRequest& request, const AgendaTemporalChange& change) {
    struct Update {
        std::uint32_t slot;
        TemporalAnchor candidate;
        detail::TemporalPlan future;
    };
    std::vector<Update> updates(0);
    auto reserved = reserved_crossings_;
    auto pending = queue_.size() - 1; // The current command will become terminal.
    const auto stage = [&](std::uint32_t slot) {
        const auto& current = state_.anchors[slot];
        if (!current.definition.rule.enabled) return true;
        if (current.generation == UINT64_MAX) return false;
        auto candidate = current;
        auto& row = candidate.definition;
        row.value = std::clamp(detail::project(current, request.key.due), change.minimum, change.maximum);
        row.rule.rate = change.rate;
        row.rule.minimum = change.minimum;
        row.rule.maximum = change.maximum;
        if (change.replace_dependencies) row.dependencies = change.dependencies;
        if (row.rule == current.definition.rule && row.dependencies == current.definition.dependencies) return true;
        candidate.tick = request.key.due;
        candidate.cause = request.key.id;
        ++candidate.generation;
        candidate.sides = detail::sides(row);
        const auto before = detail::plan(current, slot);
        const auto future = detail::plan(candidate, slot);
        reserved -= before.crossings * detail::crossing_charge;
        reserved += future.crossings * detail::crossing_charge;
        if (before.key) --pending;
        if (future.key) ++pending;
        updates.push_back({slot, candidate, future});
        return true;
    };
    if (change.dependency) {
        for (auto i = subscriptions_.lower_bound({change.dependency, 0});
             i != subscriptions_.end() && i->first == change.dependency; ++i)
            if (!stage(i->second)) return TimelineStatus::limit_exceeded;
    } else {
        const auto found = temporal_slots_.find(change.identity);
        if (found == temporal_slots_.end()) return TimelineStatus::invalid_request;
        if (!stage(found->second)) return TimelineStatus::limit_exceeded;
    }
    if (updates.empty()) return TimelineStatus::no_change;
    if (pending > state_.agenda->max_pending || reserved > state_.agenda->entry_bytes - charged_bytes_)
        return TimelineStatus::limit_exceeded;
    reserve_more(queue_, pending + 1);
    reserve_more(event_ids_, required_event_ordinals(reserved));
    decltype(subscriptions_) added{std::less<Subscription>{}};
    if (change.replace_dependencies) {
        const auto slot = updates.front().slot;
        const auto& old = state_.anchors[slot].definition.dependencies;
        for (const auto key : change.dependencies)
            if (key && std::ranges::find(old, key) == old.end()) added.emplace(key, slot);
        for (const auto key : old)
            if (key && std::ranges::find(change.dependencies, key) == change.dependencies.end())
                subscriptions_.erase({key, slot});
        subscriptions_.merge(added);
    }
    for (const auto& update : updates) update_wake(update.slot, {});
    for (const auto& update : updates) {
        state_.anchors[update.slot] = update.candidate;
        update_wake(update.slot, update.future.key);
    }
    reserved_crossings_ = reserved;
    return TimelineStatus::completed;
}

} // namespace corerpg
