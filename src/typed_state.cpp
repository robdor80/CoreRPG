#include "psychology_internal.hpp"
#include <corerpg/typed_state.hpp>
#include <corerpg/content_catalog.hpp>
#include <corerpg/timeline.hpp>
#include <corerpg/world_state.hpp>

#include "typed_state_internal.hpp"
#include "typed_persistence_internal.hpp"
#include "persistence_internal.hpp"
#include "knowledge_internal.hpp"
#include "procedural_origin_internal.hpp"
#include "world_state_internal.hpp"

#include <algorithm>
#include <bit>
#include <limits>
#include <new>

namespace corerpg::typed {
namespace {

using detail::PropertyRecord;
using detail::RecordKey;
using detail::State;

const ScalarSpec& scalar_spec(const PropertySpec& property) noexcept {
    if (const auto* scalar = std::get_if<ScalarSpec>(&property.value)) return *scalar;
    return std::get<CollectionSpec>(property.value).element;
}

std::size_t items(const ValueView& value) noexcept {
    const auto* list = std::get_if<std::span<const ScalarValue>>(&value);
    return list == nullptr ? 0 : list->size();
}

ValueStatus validate_value(const State& state, PropertyKey key, const PropertySpec& property,
                           const ValueView& value) noexcept {
    if (items(value) > SchemaLimits::max_collection_items) return ValueStatus::limit_exceeded;
    if (!std::holds_alternative<ReferenceSpec>(scalar_spec(property))) {
        return state.profile.schema.validate(key, value);
    }
    std::array<EntityTypeBinding, SchemaLimits::max_reference_bindings> bindings;
    std::size_t count = 0;
    auto add_binding = [&](const ScalarValue& scalar) {
        if (const auto* ref = std::get_if<ReferenceValue>(&scalar)) {
            if (const auto* target = state.entity(ref->entity)) {
                bindings[count++] = {target->id, target->type};
            }
        }
    };
    if (const auto* scalar = std::get_if<ScalarValue>(&value)) {
        add_binding(*scalar);
    } else if (const auto* list = std::get_if<std::span<const ScalarValue>>(&value)) {
        for (const auto& item : *list) add_binding(item);
    }
    auto selected = std::span{bindings}.first(count);
    std::ranges::sort(selected, {}, &EntityTypeBinding::entity);
    const auto unique = std::ranges::unique(selected, {}, &EntityTypeBinding::entity);
    return state.profile.schema.validate(key, value, std::span{selected.begin(), unique.begin()});
}

// These keys all point into the immutable schema held by State.
ScalarValue intern(const ScalarSpec& spec, const ScalarValue& value) noexcept {
    return std::visit([&](auto scalar) -> ScalarValue {
        using Scalar = decltype(scalar);
        if constexpr (std::same_as<Scalar, SignedValue>) {
            scalar.unit = std::get<SignedSpec>(spec).unit;
        } else if constexpr (std::same_as<Scalar, UnsignedValue>) {
            scalar.unit = std::get<UnsignedSpec>(spec).unit;
        } else if constexpr (std::same_as<Scalar, FixedValue>) {
            scalar.unit = std::get<FixedSpec>(spec).unit;
        } else if constexpr (std::same_as<Scalar, EnumId>) {
            scalar = *std::ranges::lower_bound(std::get<EnumSpec>(spec).symbols, scalar);
        } else if constexpr (std::same_as<Scalar, ReferenceValue>) {
            scalar.type = std::get<ReferenceSpec>(spec).target;
        }
        return scalar;
    }, value);
}

auto property_position(State& state, RecordKey key) noexcept {
    return std::ranges::lower_bound(state.properties, key, {}, &PropertyRecord::key);
}

constexpr std::uint64_t sign_bias = std::uint64_t{1} << 63U;

std::uint64_t ordered_integer(SignedInteger value) noexcept {
    return static_cast<std::uint64_t>(value.value()) ^ sign_bias;
}

bool translate(std::uint64_t& value, const AdjustProperty& adjust) noexcept {
    if (adjust.subtract) {
        if (adjust.magnitude > value) return false;
        value -= adjust.magnitude;
    } else {
        if (adjust.magnitude > std::numeric_limits<std::uint64_t>::max() - value) return false;
        value += adjust.magnitude;
    }
    return true;
}

StateStatus adjustment(ScalarValue& scalar, const AdjustProperty& adjust) noexcept {
    if (auto* number = std::get_if<UnsignedValue>(&scalar)) {
        auto raw = number->amount.value();
        if (!translate(raw, adjust)) return StateStatus::arithmetic_overflow;
        number->amount = UnsignedInteger{raw};
        return StateStatus::ok;
    }
    auto* signed_value = std::get_if<SignedValue>(&scalar);
    auto* fixed_value = std::get_if<FixedValue>(&scalar);
    if (signed_value == nullptr && fixed_value == nullptr) return StateStatus::invalid_property;
    auto& amount = signed_value == nullptr ? fixed_value->raw : signed_value->amount;
    auto ordered = ordered_integer(amount);
    if (!translate(ordered, adjust)) return StateStatus::arithmetic_overflow;
    amount = SignedInteger{std::bit_cast<std::int64_t>(ordered ^ sign_bias)};
    return StateStatus::ok;
}

} // namespace

namespace detail {

bool numeric_record(const PropertyRecord* record) noexcept {
    const auto* scalar = record ? std::get_if<ScalarValue>(&record->value) : nullptr;
    return scalar && (std::holds_alternative<UnsignedValue>(*scalar) ||
        std::holds_alternative<SignedValue>(*scalar) || std::holds_alternative<FixedValue>(*scalar));
}

namespace {

StateStatus adjusted_property(const State& state, EntityId id, const AdjustProperty& operation,
                             const PropertyEdits* edits, PropertyRecord& replacement) noexcept {
    if (const auto status = mutable_enrollment(state, id); status != StateStatus::ok) return status;
    const auto type = state.entity(id)->type;
    const auto* spec = state.profile.schema.find_property({type, operation.id});
    if (!spec) return StateStatus::invalid_property;
    if (spec->mutability != Mutability::effect_mutable) return StateStatus::read_only;
    const auto* found = state.property({id, spec->id}, edits);
    if (!found) return StateStatus::missing_property;
    if (!numeric_record(found)) return StateStatus::invalid_property;
    auto value = std::get<ScalarValue>(found->value);
    if (const auto status = adjustment(value, operation); status != StateStatus::ok) return status;
    const auto validation = validate_value(state, {type, spec->id}, *spec, value);
    if (validation == ValueStatus::limit_exceeded) return StateStatus::limit_exceeded;
    if (validation != ValueStatus::ok) return StateStatus::invalid_property;
    replacement = {found->key, value};
    return StateStatus::ok;
}

void replace_numeric(State& state, const PropertyRecord& record) noexcept {
    static_assert(std::is_nothrow_copy_assignable_v<ScalarValue>);
    auto pos = property_position(state, record.key);
    std::get<ScalarValue>(pos->value) = std::get<ScalarValue>(record.value);
}

} // namespace

std::span<const PropertyRecord> PropertyEdits::records() const noexcept {
    return std::span{records_}.first(count_);
}

const PropertyRecord* PropertyEdits::find(RecordKey key) const noexcept {
    const auto range = records();
    const auto found = std::ranges::lower_bound(range, key, {}, &PropertyRecord::key);
    return found != range.end() && found->key == key ? &*found : nullptr;
}

StateStatus PropertyEdits::adjust(const State& state, EntityId id, const AdjustProperty& operation) noexcept {
    PropertyRecord replacement;
    const auto status = adjusted_property(state, id, operation, this, replacement);
    if (status != StateStatus::ok) return status;
    const auto end = records_.begin() + static_cast<std::ptrdiff_t>(count_);
    const auto pos = std::ranges::lower_bound(records_.begin(), end, replacement.key, {}, &PropertyRecord::key);
    if (pos == end || pos->key != replacement.key) {
        std::move_backward(pos, end, end + 1);
        ++count_;
    }
    *pos = std::move(replacement);
    return StateStatus::ok;
}

void PropertyEdits::publish(State& state) const noexcept {
    for (const auto& record : records()) replace_numeric(state, record);
}

StateStatus edit(State& state, const Effect& effect) {
    if (const auto* operation = std::get_if<AdjustProperty>(&effect.operation)) {
        PropertyRecord replacement;
        const auto status = adjusted_property(state, effect.entity, *operation, nullptr, replacement);
        if (status == StateStatus::ok) replace_numeric(state, replacement);
        return status;
    }
    auto entity = std::ranges::lower_bound(state.entities, effect.entity, {}, &detail::EntityRecord::id);
    if (entity == state.entities.end() || entity->id != effect.entity) return StateStatus::unregistered_entity;
    if (entity->lifecycle == Lifecycle::deceased) return StateStatus::invalid_lifecycle;
    if (effect.operation.valueless_by_exception()) return StateStatus::invalid_transaction;
    return std::visit([&](const auto& operation) -> StateStatus {
        using Operation = std::decay_t<decltype(operation)>;
        if constexpr (std::same_as<Operation, TransitionLifecycle>) {
            if (!detail::valid_lifecycle_transition(entity->lifecycle, operation.target,
                                                    LifecycleTransitionMode::legacy))
                return StateStatus::invalid_lifecycle;
            entity->lifecycle = operation.target;
            return StateStatus::ok;
        } else {
            const auto* spec = state.profile.schema.find_property({entity->type, operation.id});
            if (spec == nullptr) return StateStatus::invalid_property;
            if (spec->mutability != Mutability::effect_mutable) return StateStatus::read_only;
            if constexpr (std::same_as<Operation, SetProperty>) {
                return detail::set_property(state, effect.entity, *spec, operation.value);
            } else if constexpr (std::same_as<Operation, UnsetProperty>) {
                const RecordKey key{effect.entity, spec->id};
                const auto pos = property_position(state, key);
                if (spec->presence == Presence::required) return StateStatus::missing_property;
                if (pos != state.properties.end() && pos->key == key) {
                    state.collection_items -= items(detail::view(pos->value));
                    state.property_bytes -= encoded_property_size(pos->value);
                    state.properties.erase(pos);
                }
                return StateStatus::ok;
            } else {
                return StateStatus::invalid_transaction; // AdjustProperty is handled above.
            }
        }
    }, effect.operation);
}

std::uint64_t conserved_amount(const ScalarValue& scalar) noexcept {
    if (const auto* value = std::get_if<SignedValue>(&scalar)) return ordered_integer(value->amount);
    if (const auto* value = std::get_if<UnsignedValue>(&scalar)) return value->amount.value();
    return ordered_integer(std::get<FixedValue>(scalar).raw);
}

std::uint64_t conserved_amount(const State& state, RecordKey key, const PropertyEdits* edits) noexcept {
    return conserved_amount(std::get<ScalarValue>(state.property(key, edits)->value));
}

} // namespace detail

namespace {

bool conserved(const State& before, const State& after, std::span<const EntityId> affected) noexcept {
    for (const auto id : affected) {
        const auto type = before.entity(id)->type;
        for (const auto& rule : before.profile.schema.schema().conservation) {
            detail::ExactSum old_sum;
            detail::ExactSum new_sum;
            for (const auto member : rule.members) {
                if (member.type == type) {
                    const RecordKey key{id, member.property};
                    old_sum.append(detail::conserved_amount(before, key));
                    new_sum.append(detail::conserved_amount(after, key));
                }
            }
            if (old_sum != new_sum) return false;
        }
    }
    return true;
}

} // namespace

namespace detail {

bool valid_campaign(const CampaignId& id) noexcept {
    return std::ranges::any_of(id, [](std::uint8_t byte) { return byte != 0; });
}

bool valid_profile(const Profile& profile) noexcept {
    const bool legacy = profile.validator && !profile.composite_validator && !profile.bootstrap_dependencies;
    const bool composite = !profile.validator && profile.composite_validator;
    if (const auto& projection = profile.dependency_projection) {
        if (!composite || profile.bootstrap_dependencies || projection->contract_version != 1 ||
            !std::ranges::is_sorted(projection->rules, {}, &DependencyRule::type)) return false;
        TypeId type;
        std::size_t count = 0;
        for (const auto& rule : projection->rules) {
            if (count == 0 || rule.type != type) {
                if (!profile.schema.find_type(rule.type)) return false;
                type = rule.type;
                count = 0;
            }
            if (++count > StateLimits::max_read_dependencies ||
                (rule.lifecycle && !valid_lifecycle(*rule.lifecycle))) return false;
            if (const auto* key = std::get_if<PropertyId>(&rule.source)) {
                const auto* property = profile.schema.find_property({rule.type, *key});
                const auto* scalar = property ? std::get_if<ScalarSpec>(&property->value) : nullptr;
                if (!scalar || (!std::holds_alternative<ReferenceSpec>(*scalar) &&
                                !std::holds_alternative<UnsignedSpec>(*scalar))) return false;
            } else if (!std::get<EntityId>(rule.source).is_valid()) {
                return false;
            }
        }
    }
    const auto& admission = profile.admission;
    return (!admission || (composite && admission->capabilities && admission->recipes &&
        admission->validator && admission->validator_id && admission->validator_version)) &&
        valid_campaign(profile.campaign) && (legacy || composite) &&
        profile.validator_id && profile.validator_version;
}

bool same_dependency_projection(const Profile& left, const Profile& right) noexcept {
    const auto& a = left.dependency_projection;
    const auto& b = right.dependency_projection;
    if (!a || !b) return a.has_value() == b.has_value();
    return a->contract_version == b->contract_version && a->rules == b->rules;
}

ValueStatus validate_initial_value(const State& state, PropertyKey key, const PropertySpec& spec,
                                   const ValueView& value) noexcept {
    return validate_value(state, key, spec, value);
}

StateStatus mutable_enrollment(const State& state, EntityId id) noexcept {
    const auto* record = state.entity(id);
    if (!record) return StateStatus::unregistered_entity;
    return record->lifecycle == Lifecycle::deceased ? StateStatus::invalid_lifecycle : StateStatus::ok;
}

bool valid_lifecycle(Lifecycle lifecycle) noexcept {
    return lifecycle == Lifecycle::active || lifecycle == Lifecycle::inactive || lifecycle == Lifecycle::deceased;
}

bool valid_lifecycle_transition(Lifecycle from, Lifecycle to, LifecycleTransitionMode mode) noexcept {
    return valid_lifecycle(from) && valid_lifecycle(to) && from != Lifecycle::deceased &&
           (from != to || mode == LifecycleTransitionMode::legacy);
}

ValueView view(const StoredValue& value) noexcept {
    if (const auto* scalar = std::get_if<ScalarValue>(&value)) return *scalar;
    return std::span<const ScalarValue>{*std::get<std::shared_ptr<const Collection>>(value)};
}

bool PropertyRecord::operator==(const PropertyRecord& other) const noexcept {
    if (key != other.key || value.index() != other.value.index()) return false;
    if (const auto* scalar = std::get_if<ScalarValue>(&value)) {
        return *scalar == std::get<ScalarValue>(other.value);
    }
    using List = std::shared_ptr<const Collection>;
    return *std::get<List>(value) == *std::get<List>(other.value);
}

State::State(const Profile& config) : profile{config}, descriptor{canonical_descriptor(config.schema)} {
    if (!profile.dependency_projection) return;
    for (auto& rule : profile.dependency_projection->rules) {
        rule.type = profile.schema.find_type(rule.type)->id;
        if (auto* property = std::get_if<PropertyId>(&rule.source))
            *property = profile.schema.find_property({rule.type, *property})->id;
    }
}

const EntityRecord* State::entity(EntityId id) const noexcept {
    const auto found = std::ranges::lower_bound(entities, id, {}, &EntityRecord::id);
    return found != entities.end() && found->id == id ? &*found : nullptr;
}

const PropertyRecord* State::property(RecordKey key, const PropertyEdits* edits) const noexcept {
    if (edits) {
        if (const auto* found = edits->find(key)) return found;
    }
    const auto found = std::ranges::lower_bound(properties, key, {}, &PropertyRecord::key);
    return found != properties.end() && found->key == key ? &*found : nullptr;
}

PropertyRead State::read(EntityId id, PropertyId key, const PropertyEdits* edits) const noexcept {
    const auto* entry = entity(id);
    if (entry == nullptr) return {ReadStatus::unregistered_entity, {}};
    const auto* spec = profile.schema.find_property({entry->type, key});
    if (spec == nullptr) return {ReadStatus::unknown_property, {}};
    const auto* found = property({id, spec->id}, edits);
    return found == nullptr ? PropertyRead{ReadStatus::absent, {}}
                            : PropertyRead{ReadStatus::present, view(found->value)};
}

struct SnapshotAnchor {
    const EntityRecord& record;
    std::span<const PropertyRecord>& remaining;
    const TypeSpec*& last_type;
    std::span<const PropertyRecord> replacements;
    std::optional<std::span<const PropertyRecord>> properties;

    PropertyRead read(const SchemaRegistry& schema, PropertyId key) noexcept {
        if (!replacements.empty()) {
            const auto found = std::ranges::lower_bound(replacements, key, {},
                [](const PropertyRecord& entry) { return entry.key.second; });
            if (found != replacements.end() && found->key.second == key)
                return {ReadStatus::present, view(found->value)};
        }
        if (!properties) {
            // Both tables are ordered by entity ID. Dense walks start at the
            // next block, and sparse walks jump over unread entities.
            if (!remaining.empty() && remaining.front().key.first < record.id) {
                const auto first = std::ranges::lower_bound(remaining, record.id, {},
                    [](const PropertyRecord& entry) { return entry.key.first; });
                remaining = {first, remaining.end()};
            }
            auto end = remaining.begin();
            while (end != remaining.end() && end->key.first == record.id) ++end;
            properties.emplace(remaining.begin(), end);
            remaining = {end, remaining.end()};
        }
        const auto found = std::ranges::lower_bound(*properties, key, {},
            [](const PropertyRecord& entry) { return entry.key.second; });
        // Stored records already carry canonical, schema-validated keys.
        if (found != properties->end() && found->key.second == key)
            return {ReadStatus::present, view(found->value)};
        if (last_type == nullptr || last_type->id != record.type) last_type = schema.find_type(record.type);
        if (last_type != nullptr && std::ranges::binary_search(last_type->properties, key, {}, &PropertySpec::id))
            return {ReadStatus::absent, {}};
        return {ReadStatus::unknown_property, {}};
    }
};

std::span<EntityId> State::project_dependencies(const EntityRecord& record, std::span<EntityId> output,
                                                const PropertyEdits* edits, SnapshotAnchor* anchor) const noexcept {
    const auto& rules = profile.dependency_projection->rules;
    auto written = output.begin();
    for (auto rule = std::ranges::lower_bound(rules, record.type, {}, &DependencyRule::type);
         rule != rules.end() && rule->type == record.type; ++rule) {
        if (rule->lifecycle && *rule->lifecycle != record.lifecycle) continue;
        if (const auto* fixed = std::get_if<EntityId>(&rule->source)) {
            *written++ = *fixed;
            continue;
        }
        const auto key = std::get<PropertyId>(rule->source);
        const auto read = anchor ? anchor->read(profile.schema, key) : this->read(record.id, key, edits);
        if (!read.value) continue;
        const auto& scalar = std::get<ScalarValue>(*read.value);
        const auto* reference = std::get_if<ReferenceValue>(&scalar);
        const auto id = reference ? reference->entity : EntityId{std::get<UnsignedValue>(scalar).amount.value()};
        if (id.is_valid()) *written++ = id;
    }
    const std::span dependencies{output.begin(), written};
    std::ranges::sort(dependencies);
    return {dependencies.begin(), std::ranges::unique(dependencies).begin()};
}

void State::rebuild_dependency_index(const PropertyEdits* edits) noexcept {
    reverse_dependencies.reset();
    if (!profile.dependency_projection || !profile.dependency_projection->use_reverse_index) return;
    try {
        auto index = std::make_shared<ReverseDependencies>();
        std::span<const PropertyRecord> remaining = properties;
        const TypeSpec* last_type = nullptr;
        for (const auto& record : entities) {
            std::array<EntityId, StateLimits::max_read_dependencies> ids;
            // The common rebuild has no outstanding replacements and can walk
            // the ordered property table once.
            SnapshotAnchor anchor{record, remaining, last_type, {}, {}};
            for (const auto target : project_dependencies(record, ids, edits, edits ? nullptr : &anchor)) {
                auto& dependents = (*index)[target];
                dependents.insert(dependents.end(), record.id);
            }
        }
        reverse_dependencies = std::move(index);
    } catch (const std::bad_alloc&) {
        // The committed typed state remains sufficient for the reference walk.
    }
}

void State::update_dependency_index(const State& before, std::span<const EntityId> participants,
                                    const PropertyEdits* edits) noexcept {
    if (!reverse_dependencies) {
        rebuild_dependency_index(edits);
        return;
    }
    try {
        std::optional<ReverseDependencies> additions;
        std::optional<std::vector<std::pair<EntityId, EntityId>>> removals;
        for (const auto id : participants) {
            const auto* record = entity(id);
            if (!record) continue;
            if (edits) {
                const auto& rules = profile.dependency_projection->rules;
                const auto matching = std::ranges::equal_range(rules, record->type, {}, &DependencyRule::type);
                if (std::ranges::none_of(matching, [&](const DependencyRule& rule) {
                        const auto* key = std::get_if<PropertyId>(&rule.source);
                        return key && edits->find({id, *key});
                    })) continue;
            }
            std::array<EntityId, StateLimits::max_read_dependencies> old_ids, new_ids;
            const auto old_targets = before.project_dependencies(*record, old_ids);
            const auto new_targets = project_dependencies(*record, new_ids, edits);
            for (const auto target : old_targets) {
                if (std::ranges::binary_search(new_targets, target)) continue;
                if (!removals) removals.emplace();
                removals->emplace_back(target, id);
            }
            for (const auto target : new_targets) {
                if (std::ranges::binary_search(old_targets, target)) continue;
                if (!additions) additions.emplace();
                (*additions)[target].insert(id);
            }
        }
        if (!additions && !removals) return;
        if (reverse_dependencies.use_count() != 1)
            reverse_dependencies = std::make_shared<ReverseDependencies>(*reverse_dependencies);
        auto& index = *reverse_dependencies;
        // The temporary trees use the same allocator. Transferring their nodes
        // after the last potentially failing allocation keeps publication atomic.
        const auto removed = removals ? std::span{*removals} : std::span<std::pair<EntityId, EntityId>>{};
        for (const auto& [target, anchor] : removed) index.find(target)->second.erase(anchor);
        while (additions && !additions->empty()) {
            auto bucket = additions->extract(additions->begin());
            if (const auto existing = index.find(bucket.key()); existing != index.end())
                existing->second.merge(bucket.mapped());
            else
                index.insert(std::move(bucket));
        }
        for (const auto& edge : removed) {
            const auto bucket = index.find(edge.first);
            if (bucket != index.end() && bucket->second.empty()) index.erase(bucket);
        }
    } catch (const std::bad_alloc&) {
        reverse_dependencies.reset();
    }
}

// Each cursor references a confirmed bucket. Only its current ID is queued.
class DependencyWalk final {
public:
    DependencyWalk(const ReverseDependencies& index, std::span<const EntityId> participants)
        : participants_{participants} {
        for (const auto id : participants) {
            const auto bucket = index.find(id);
            if (bucket != index.end()) cursors_[size_++] = {bucket->second.begin(), bucket->second.end()};
        }
        std::make_heap(cursors_.begin(), cursors_.begin() + size_, later);
    }

    [[nodiscard]] EntityId next() {
        const auto direct = participants_.empty() ? EntityId{} : participants_.front();
        const auto indirect = size_ == 0 ? EntityId{} : *cursors_.front().current;
        const auto id = direct.is_valid() && indirect.is_valid() ? std::min(direct, indirect)
            : direct.is_valid() ? direct : indirect;
        if (direct == id && direct.is_valid()) participants_ = participants_.subspan(1);
        while (size_ != 0 && *cursors_.front().current == id) {
            std::pop_heap(cursors_.begin(), cursors_.begin() + size_, later);
            auto& cursor = cursors_[size_ - 1];
            if (++cursor.current == cursor.end) --size_;
            else std::push_heap(cursors_.begin(), cursors_.begin() + size_, later);
        }
        return id;
    }

private:
    struct Cursor { std::set<EntityId>::const_iterator current, end; };
    static bool later(const Cursor& a, const Cursor& b) { return *a.current > *b.current; }
    std::span<const EntityId> participants_;
    std::array<Cursor, StateLimits::max_participants> cursors_;
    std::size_t size_{};
};

StateStatus State::domain(ValidationPhase phase, const State* before, const Transaction* transaction,
                          std::span<const EntityId> scope) const noexcept {
    if (!profile.validator) return StateStatus::missing_validator;
    try {
        const DomainValidation validation{phase, transaction, scope, {before, scope}, {this, scope}};
        return profile.validator(validation) ? StateStatus::ok : StateStatus::domain_rejected;
    } catch (const std::bad_alloc&) {
        return StateStatus::allocation_failure;
    } catch (...) {
        return StateStatus::domain_exception;
    }
}

StateStatus State::domain_composite(const CompositeValidation& validation) const noexcept {
    if (!profile.composite_validator) return StateStatus::missing_validator;
    try {
        return profile.composite_validator(validation) ? StateStatus::ok : StateStatus::domain_rejected;
    } catch (const std::bad_alloc&) {
        return StateStatus::allocation_failure;
    } catch (...) {
        return StateStatus::domain_exception;
    }
}

StateStatus State::domain_snapshot(ValidationPhase phase, const WorldState& world,
                                   std::span<const EntityId> participants, std::span<const EntityId> allowed,
                                   std::optional<AdmissionPhase> admission, const PropertyEdits* edits,
                                   const ReverseDependencies* index)
    const noexcept {
    if (entities.empty()) return StateStatus::ineligible_world;
    const bool restricted = phase == ValidationPhase::candidate;
    std::span<const PropertyRecord> remaining = properties;
    auto replacements = edits ? edits->records() : std::span<const PropertyRecord>{};
    const TypeSpec* last_type = nullptr;
    auto participant = participants.begin();
    try {
        const auto validate_anchor = [&](const EntityRecord& record) {
            while (participant != participants.end() && *participant < record.id) ++participant;
            const bool directly_affected = !restricted ||
                (participant != participants.end() && *participant == record.id);
            if (!directly_affected && !profile.bootstrap_dependencies && !profile.dependency_projection)
                return StateStatus::ok;
            std::array<EntityId, StateLimits::max_read_dependencies> ids{};
            const std::span anchor{&record.id, 1U};
            while (!replacements.empty() && replacements.front().key.first < record.id)
                replacements = replacements.subspan(1);
            auto end = replacements.begin();
            while (end != replacements.end() && end->key.first == record.id) ++end;
            SnapshotAnchor anchor_lookup{record, remaining, last_type, {replacements.begin(), end}, {}};
            replacements = {end, replacements.end()};
            const auto count = profile.bootstrap_dependencies
                ? profile.bootstrap_dependencies(record.id, {this, anchor, &world, &anchor_lookup, edits}, ids)
                : profile.dependency_projection ? project_dependencies(record, ids, edits, &anchor_lookup).size() : 0U;
            if (count > ids.size()) return StateStatus::limit_exceeded;
            auto dependencies = std::span{ids}.first(count);
            if (!directly_affected && std::ranges::none_of(dependencies, [&](EntityId id) {
                    return std::ranges::binary_search(participants, id);
                })) return StateStatus::ok;
            if (profile.bootstrap_dependencies) std::ranges::sort(dependencies);
            if (std::ranges::adjacent_find(dependencies) != dependencies.end() ||
                std::ranges::any_of(dependencies, [&](EntityId id) {
                    return id == record.id || !world.contains(id);
                })) return StateStatus::invalid_scope;
            if (restricted && (!std::ranges::binary_search(allowed, record.id) ||
                               !std::ranges::includes(allowed, dependencies))) return StateStatus::invalid_scope;
            std::array<EntityId, StateLimits::max_read_dependencies + 1> ordered{};
            const auto scope = std::span{ordered}.first(count + 1);
            std::ranges::merge(anchor, dependencies, scope.begin());
            return admission
                ? domain_admission({*admission, nullptr, record.id, scope, {nullptr, {}},
                    {this, scope, &world, &anchor_lookup, edits}})
                : domain_composite({phase, nullptr, record.id, anchor, dependencies, {},
                    {nullptr, {}}, {this, scope, &world, &anchor_lookup, edits}});
        };
        if (index) {
            DependencyWalk walk{*index, participants};
            for (auto id = walk.next(); id.is_valid(); id = walk.next()) {
                if (const auto* record = entity(id)) {
                    if (const auto status = validate_anchor(*record); status != StateStatus::ok) return status;
                }
            }
        } else {
            for (const auto& record : entities) {
                if (const auto status = validate_anchor(record); status != StateStatus::ok) return status;
            }
        }
        return StateStatus::ok;
    } catch (const std::bad_alloc&) {
        return StateStatus::allocation_failure;
    } catch (...) {
        return StateStatus::domain_exception;
    }
}

StateStatus State::domain_bootstrap(ValidationPhase phase, const WorldState& world) const noexcept {
    if (profile.composite_validator) return domain_snapshot(phase, world);
    if (entities.empty()) return domain(phase, nullptr, nullptr, {});
    for (const auto& record : entities) {
        const auto status = domain(phase, nullptr, nullptr, std::span{&record.id, 1U});
        if (status != StateStatus::ok) return status;
    }
    return StateStatus::ok;
}

bool State::same_wire_state(const State& other) const noexcept {
    return profile.campaign == other.profile.campaign &&
        profile.validator_id == other.profile.validator_id &&
        profile.validator_version == other.profile.validator_version &&
        *descriptor == *other.descriptor && entities == other.entities && properties == other.properties &&
        same_origins(*this, other) &&
        (psychology == other.psychology ||
         (psychology && other.psychology && psychology->same(*other.psychology)));
}

StateStatus set_property(State& state, EntityId id, const PropertySpec& spec, const ValueView& value) {
    const auto* entity = state.entity(id);
    if (entity == nullptr) return StateStatus::unregistered_entity;
    const auto status = validate_value(state, {entity->type, spec.id}, spec, value);
    if (status == ValueStatus::limit_exceeded) return StateStatus::limit_exceeded;
    if (status != ValueStatus::ok) return StateStatus::invalid_property;

    const RecordKey key{id, spec.id};
    const auto pos = property_position(state, key);
    const bool exists = pos != state.properties.end() && pos->key == key;
    if (!exists && state.properties.size() == StateLimits::max_properties) return StateStatus::limit_exceeded;
    const auto other_items = state.collection_items - (exists ? items(view(pos->value)) : 0);
    if (items(value) > StateLimits::max_collection_items - other_items) return StateStatus::limit_exceeded;

    const auto& element = scalar_spec(spec);
    StoredValue owned;
    if (const auto* scalar = std::get_if<ScalarValue>(&value)) {
        owned = intern(element, *scalar);
    } else {
        const auto list = std::get<std::span<const ScalarValue>>(value);
        auto copy = std::make_shared<Collection>(list.size());
        std::ranges::transform(list, copy->begin(), [&](const auto& scalar) { return intern(element, scalar); });
        owned = std::move(copy);
    }
    const auto previous_bytes = exists ? encoded_property_size(pos->value) : 0;
    const auto next_bytes = encoded_property_size(owned);
    if (exists) pos->value = std::move(owned);
    else state.properties.insert(pos, {key, std::move(owned)});
    state.property_bytes = state.property_bytes - previous_bytes + next_bytes;
    state.collection_items = other_items + items(value);
    return StateStatus::ok;
}

StateStatus validate_complete(const State& state, std::uint64_t issued, std::size_t validated_prefix) noexcept {
    if (!valid_profile(state.profile)) return StateStatus::missing_validator;
    if (state.entities.size() > StateLimits::max_entities ||
        state.properties.size() > StateLimits::max_properties ||
        state.collection_items > StateLimits::max_collection_items) return StateStatus::limit_exceeded;
    if (validated_prefix > state.entities.size()) return StateStatus::invalid_entity;
    auto previous = validated_prefix == 0 ? EntityId{} : state.entities[validated_prefix - 1].id;
    for (const auto& entry : std::span{state.entities}.subspan(validated_prefix)) {
        if (entry.id <= previous || entry.id.value() > issued) return StateStatus::invalid_entity;
        if (!valid_lifecycle(entry.lifecycle)) return StateStatus::invalid_lifecycle;
        const auto* type = state.profile.schema.find_type(entry.type);
        if (type == nullptr) return StateStatus::unknown_type;
        for (const auto& property : type->properties) {
            if (property.presence == Presence::required && state.property({entry.id, property.id}) == nullptr) {
                return StateStatus::missing_property;
            }
        }
        previous = entry.id;
    }
    // Only set_property can insert records. It already validates keys, references and values
    // against this fixed enrollment table. The codec builds enrollments before any property.
    return StateStatus::ok;
}
} // namespace detail

std::optional<EntityProfile> ValidationView::entity(EntityId id) const noexcept {
    if (anchor_ && anchor_->record.id == id) return EntityProfile{anchor_->record.type, anchor_->record.lifecycle};
    if (state_ == nullptr || !permits(id)) return std::nullopt;
    const auto* found = state_->entity(id);
    return found == nullptr ? std::nullopt : std::optional{EntityProfile{found->type, found->lifecycle}};
}

PropertyRead ValidationView::property(EntityId id, PropertyId key) const noexcept {
    if (anchor_ && anchor_->record.id == id) {
        if (!world_->contains(id)) return {ReadStatus::entity_not_found, {}};
        return anchor_->read(state_->profile.schema, key);
    }
    if (state_ == nullptr || !permits(id)) return {ReadStatus::entity_not_found, {}};
    if (world_ && !world_->contains(id)) return {ReadStatus::entity_not_found, {}};
    return state_->read(id, key, edits_);
}

bool ValidationView::permits(EntityId id) const noexcept {
    return std::ranges::binary_search(scope_, id);
}

bool ValidationView::contains(EntityId id) const noexcept {
    return world_ && permits(id) && world_->contains(id);
}

bool ValidationView::contained_in(EntityId entity, EntityId container) const noexcept {
    return world_ && permits(entity) && permits(container) && world_->container_of(entity).container == container;
}

bool ValidationView::has_relation(EntityRelation relation) const noexcept {
    return world_ && permits(relation.source) && permits(relation.target) && world_->has_relation(relation);
}

const KnownFact* ValidationView::observation(EntityId observer, FactKey key) const noexcept {
    if (!world_ || !permits(observer) || !permits(key.subject) ||
        (key.target.is_valid() && !permits(key.target))) return nullptr;
    const auto* fact = corerpg::detail::find_fact(world_->knowledge_of(observer), key);
    return fact && (!fact->reference.is_valid() || permits(fact->reference)) ? fact : nullptr;
}

bool TypedState::prepare_save_budget(const WorldState& world, detail::State& state,
                                    std::uint64_t observed_streams) noexcept {
    auto limits = state.profile.save_budget.limits;
    if (state.profile.save_budget.storage == ArchiveStorage::autonomy)
        limits.max_bytes = std::min(limits.max_bytes, archive_ceilings(ArchiveStorage::autonomy).root_bytes);
    const auto maximum = std::min(limits.max_bytes,
        static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()));
    const auto overhead = corerpg::detail::campaign_archive_overhead +
        (state.profile.admission ? corerpg::detail::save_v5_section_header_size
                                 : corerpg::detail::save_v4_section_header_size);
    const auto streams = std::max(observed_streams, state.profile.save_budget.reserved_streams);
    const auto agenda = state.profile.save_budget.reserved_agenda_bytes;
    if (maximum < overhead || agenda > maximum - overhead || streams > limits.max_streams) return false;
    limits.max_bytes = maximum - overhead - agenda;
    const auto base = corerpg::detail::save_v3_minimum_size_for(
        world.containment_.size(), streams, world.definitions_.size(), world.relations_.size(),
        world.populations_.size(), world.population_memberships_.size(), world.knowledge_.size(), limits);
    if (!base) return false;
    auto remaining = limits.max_bytes - *base;
    const auto budget_text = [&](std::size_t bytes) {
        if (bytes > limits.max_definition_bytes || bytes > UINT32_MAX || bytes > remaining) return false;
        remaining -= bytes;
        return true;
    };
    for (const auto& definition : world.definitions_)
        if (!budget_text(definition.second->value().size())) return false;
    for (const auto& record : world.knowledge_)
        if (!budget_text(record.fact.definition_id().size())) return false;
    state.save_base_bytes = maximum - remaining;
    state.accounted_streams = streams;
    return detail::fits_save_budget(state);
}

StateStatus TypedState::activate(WorldState& world, const Timeline& timeline, const Profile& profile,
                                 std::span<const EntityEnrollment> enrollment) noexcept {
    return activate_checked(world, timeline, profile, enrollment, nullptr);
}

StateStatus TypedState::activate_procedural(WorldState& world, const Timeline& timeline, const Profile& profile,
    std::span<const EntityEnrollment> enrollment, const AdmissionCatalog& catalog) noexcept {
    return activate_checked(world, timeline, profile, enrollment, &catalog);
}

StateStatus TypedState::activate_checked(WorldState& world, const Timeline& timeline, const Profile& profile,
    std::span<const EntityEnrollment> enrollment, const AdmissionCatalog* catalog) noexcept {
    if (world.typed_profile_active()) return StateStatus::profile_conflict;
    if (profile.admission.has_value() != (catalog != nullptr)) return StateStatus::profile_conflict;
    if (world.activation_blocked_ || timeline.extended() || !timeline.records().empty()) return StateStatus::ineligible_world;
    if (!detail::valid_campaign(profile.campaign)) return StateStatus::invalid_campaign;
    if (!detail::valid_profile(profile)) return StateStatus::missing_validator;
    if (catalog && !detail::catalog_matches(*profile.admission, *catalog)) return StateStatus::incompatible_catalog;
    if (catalog) {
        for (const auto& binding : world.definitions_) {
            if (!catalog->catalog.contains(*binding.second)) return StateStatus::incompatible_catalog;
        }
        for (const auto& record : world.knowledge_) {
            if (record.fact.definition && !catalog->catalog.find_by_value(record.fact.definition_id()))
                return StateStatus::incompatible_catalog;
        }
    }
    if (profile.composite_validator && enrollment.empty()) return StateStatus::ineligible_world;
    if (enrollment.size() > StateLimits::max_entities) return StateStatus::limit_exceeded;
    if (!corerpg::detail::revision_available(world.revision_)) return StateStatus::revision_exhausted;
    std::size_t properties = 0;
    std::size_t collection_items = 0;
    EntityId previous;
    for (const auto& entry : enrollment) {
        if (!world.contains(entry.entity)) return StateStatus::invalid_entity;
        if (entry.entity <= previous) return StateStatus::noncanonical;
        if (!detail::valid_lifecycle(entry.lifecycle)) return StateStatus::invalid_lifecycle;
        const auto* type = profile.schema.find_type(entry.type);
        if (type == nullptr) return StateStatus::unknown_type;
        if (entry.properties.size() > type->properties.size() ||
            entry.properties.size() > StateLimits::max_properties - properties) return StateStatus::limit_exceeded;
        properties += entry.properties.size();
        PropertyId last_key;
        for (const auto& initial : entry.properties) {
            const auto* spec = profile.schema.find_property({type->id, initial.id});
            if (spec == nullptr) return StateStatus::invalid_property;
            if (!(last_key < spec->id)) return StateStatus::noncanonical;
            if (items(initial.value) > SchemaLimits::max_collection_items ||
                items(initial.value) > StateLimits::max_collection_items - collection_items) {
                return StateStatus::limit_exceeded;
            }
            collection_items += items(initial.value);
            last_key = spec->id;
        }
        previous = entry.entity;
    }
    try {
        auto candidate = std::make_shared<State>(profile);
        if (catalog) {
            auto registry = std::make_shared<detail::OriginRegistry>();
            registry->prepare(*profile.admission);
            candidate->origins = std::move(registry);
        }
        candidate->entities.reserve(enrollment.size());
        candidate->properties.reserve(properties);
        for (const auto& entry : enrollment) {
            candidate->entities.push_back({entry.entity, profile.schema.find_type(entry.type)->id, entry.lifecycle});
        }
        for (const auto& entry : enrollment) {
            for (const auto& initial : entry.properties) {
                const auto& spec = *profile.schema.find_property({entry.type, initial.id});
                const auto status = detail::set_property(*candidate, entry.entity, spec, initial.value);
                if (status != StateStatus::ok) return status;
            }
        }
        auto status = detail::validate_complete(*candidate, world.entity_count());
        if (status == StateStatus::ok && !prepare_save_budget(world, *candidate, 0))
            status = StateStatus::limit_exceeded;
        if (status == StateStatus::ok) status = candidate->domain_bootstrap(ValidationPhase::activate, world);
        if (status == StateStatus::ok && catalog)
            status = candidate->domain_admission_snapshot(AdmissionPhase::activate, world);
        if (status != StateStatus::ok) return status;
        candidate->rebuild_dependency_index();
        WorldState::TypedSlot prepared{candidate};
        world.typed_state_.swap(prepared);
        ++world.revision_;
        return StateStatus::ok;
    } catch (const std::bad_alloc&) {
        return StateStatus::allocation_failure;
    } catch (const detail::AdmissionFailure& error) {
        return error.status;
    }
}

TransactionResult TypedState::apply(WorldState& world, const Transaction& tx) noexcept {
    const auto revision = world.revision();
    const auto reject = [revision](StateStatus status) { return TransactionResult{status, revision, revision}; };
    if (!world.typed_profile_active()) return reject(StateStatus::profile_required);
    const auto& before = *world.typed_state_;
    if (!before.profile.validator) return reject(StateStatus::invalid_transaction);
    if (tx.campaign != before.profile.campaign) return reject(StateStatus::invalid_campaign);
    if (tx.expected_revision != revision) return reject(StateStatus::stale_revision);
    if (!corerpg::detail::revision_available(revision)) return reject(StateStatus::revision_exhausted);
    if (tx.effects.size() > StateLimits::max_effects) return reject(StateStatus::limit_exceeded);
    if (tx.contract_version != 1 || !tx.request_id || !tx.principal || !tx.authority ||
        !tx.provenance || tx.effects.empty()) return reject(StateStatus::invalid_transaction);
    if (!detail::valid_profile(before.profile)) return reject(StateStatus::missing_validator);
    const auto* actor = before.entity(tx.actor);
    if (actor == nullptr || actor->lifecycle != Lifecycle::active) return reject(StateStatus::invalid_entity);
    std::array<EntityId, StateLimits::max_effects + 1> affected;
    affected[0] = tx.actor;
    std::size_t count = 1;
    for (const auto& effect : tx.effects) {
        if (!world.contains(effect.entity)) return reject(StateStatus::invalid_entity);
        if (before.entity(effect.entity) == nullptr) return reject(StateStatus::unregistered_entity);
        affected[count++] = effect.entity;
    }
    auto selected = std::span{affected}.first(count);
    std::ranges::sort(selected);
    const auto unique = std::ranges::unique(selected);
    const std::span<const EntityId> scope{selected.begin(), unique.begin()};
    try {
        auto candidate = std::make_shared<State>(before);
        for (const auto& effect : tx.effects) {
            if (const auto status = detail::edit(*candidate, effect); status != StateStatus::ok) return reject(status);
        }
        if (!conserved(before, *candidate, scope)) return reject(StateStatus::conservation_violation);
        if (!detail::fits_save_budget(*candidate)) return reject(StateStatus::limit_exceeded);
        if (const auto status = candidate->domain(ValidationPhase::apply, &before, &tx, scope); status != StateStatus::ok) {
            return reject(status);
        }
        world.typed_state_.publish(std::move(candidate));
        ++world.revision_;
        return {StateStatus::ok, revision, world.revision_};
    } catch (const std::bad_alloc&) {
        return reject(StateStatus::allocation_failure);
    }
}

std::optional<CampaignId> TypedState::campaign(const WorldState& world) noexcept {
    if (!world.typed_profile_active()) return std::nullopt;
    return world.typed_state_->profile.campaign;
}

std::optional<EntityProfile> TypedState::entity(const WorldState& world, EntityId id) noexcept {
    if (!world.typed_profile_active()) return std::nullopt;
    const auto* found = world.typed_state_->entity(id);
    return found == nullptr ? std::nullopt : std::optional{EntityProfile{found->type, found->lifecycle}};
}

PropertyRead TypedState::property(const WorldState& world, EntityId id, PropertyId property) noexcept {
    if (!world.typed_profile_active()) return {ReadStatus::profile_required, {}};
    if (!world.contains(id)) return {ReadStatus::entity_not_found, {}};
    return world.typed_state_->read(id, property);
}

} // namespace corerpg::typed
