#include <corerpg/typed_state.hpp>
#include <corerpg/world_state.hpp>

#include "persistence_internal.hpp"
#include "typed_persistence_internal.hpp"
#include "world_state_internal.hpp"
#include "world_validation_internal.hpp"

#include <algorithm>
#include <limits>
#include <new>

namespace corerpg::typed {
namespace {

using detail::RecordKey;
using detail::State;
using detail::PropertyEdits;

constexpr bool changed(StructuralChange change) noexcept {
    return change == StructuralChange::add || change == StructuralChange::remove;
}

template<class Change>
StateStatus structural_status(Change change, StateStatus failure = StateStatus::invalid_structure) noexcept {
    if (change == Change::applied || change == Change::no_change) return StateStatus::ok;
    if (change == Change::revision_exhausted) return StateStatus::revision_exhausted;
    return failure;
}

struct StagedTransfer {
    RecordKey source;
    TypeId source_type;
    RecordKey target;
    TypeId target_type;
    std::uint64_t magnitude;
};

bool compatible_numbers(const ScalarValue& source, const ScalarValue& target) noexcept {
    if (source.index() != target.index()) return false;
    if (const auto* value = std::get_if<UnsignedValue>(&source))
        return value->unit == std::get<UnsignedValue>(target).unit;
    if (const auto* value = std::get_if<SignedValue>(&source))
        return value->unit == std::get<SignedValue>(target).unit;
    if (const auto* value = std::get_if<FixedValue>(&source)) {
        const auto& to = std::get<FixedValue>(target);
        return value->unit == to.unit && value->scale == to.scale;
    }
    return false;
}

// All IDs in the receipt are reserved in effect order. Existence of a local
// ID in the staged world still depends on its CreateEntity having run.
struct Plan {
    const WorldState& base;
    std::span<const CreatedEntity> creations;
    std::span<const EntityId> participants;
    std::span<const EntityId> scope;

    [[nodiscard]] EntityId resolve(const EntityTarget& target) const noexcept {
        if (const auto* id = std::get_if<EntityId>(&target)) return base.contains(*id) ? *id : EntityId{};
        const auto* local = std::get_if<LocalEntity>(&target);
        if (!local) return {};
        const auto found = std::ranges::find(creations, *local, &CreatedEntity::local);
        return found == creations.end() ? EntityId{} : found->entity;
    }

    [[nodiscard]] bool participates(EntityId id) const noexcept {
        return std::ranges::binary_search(participants, id);
    }

    [[nodiscard]] bool readable(EntityId id) const noexcept {
        return std::ranges::binary_search(scope, id);
    }

    [[nodiscard]] StateStatus operand(EntityId id, const WorldState& staged, bool write) const noexcept {
        if (!staged.contains(id)) return StateStatus::invalid_entity;
        if (!(write ? participates(id) : readable(id))) return StateStatus::invalid_scope;
        return StateStatus::ok;
    }
};

bool can_stage_numeric(const State& state, const Plan& plan, const CompositeEffect& effect) noexcept {
    if (std::holds_alternative<TransferProperty>(effect)) return true;
    const auto* edit = std::get_if<EditEntity>(&effect);
    if (!edit) return false;
    const auto* adjust = std::get_if<AdjustProperty>(&edit->operation);
    return adjust && detail::numeric_record(state.property({plan.resolve(edit->entity), adjust->id}));
}

StateStatus resolve_atom(const Plan& plan, const CompositeScalar& source, ScalarValue& atom) noexcept {
    if (const auto* local = std::get_if<LocalReference>(&source)) {
        const auto id = plan.resolve(local->entity);
        if (!id.is_valid()) return StateStatus::invalid_entity;
        if (!plan.participates(id)) return StateStatus::invalid_scope;
        atom = ReferenceValue{id, local->type};
    } else {
        atom = std::get<ScalarValue>(source);
        if (const auto* ref = std::get_if<ReferenceValue>(&atom)) {
            if (!plan.base.contains(ref->entity)) return StateStatus::invalid_entity;
            if (!plan.readable(ref->entity)) return StateStatus::invalid_scope;
        }
    }
    return StateStatus::ok;
}

template<class Apply>
StateStatus resolve_value(const Plan& plan, const CompositeValue& input, Apply apply) {
    if (const auto* scalar = std::get_if<CompositeScalar>(&input)) {
        ScalarValue atom;
        const auto status = resolve_atom(plan, *scalar, atom);
        return status == StateStatus::ok ? apply(ValueView{atom}) : status;
    }
    const auto source = std::get<std::span<const CompositeScalar>>(input);
    if (source.size() > SchemaLimits::max_collection_items) return StateStatus::limit_exceeded;
    std::array<ScalarValue, SchemaLimits::max_collection_items> atoms;
    for (std::size_t i = 0; i < source.size(); ++i) {
        if (const auto status = resolve_atom(plan, source[i], atoms[i]); status != StateStatus::ok) return status;
    }
    return apply(ValueView{std::span{atoms}.first(source.size())});
}

class Staging final {
public:
    Staging(WorldState& structure, const State& typed_state, const Plan& plan,
            State* candidate, PropertyEdits* edits)
        : world_{structure}, state_{typed_state}, plan_{plan}, candidate_{candidate}, edits_{edits} {}

    StateStatus operator()(const CreateEntity& create) {
        const auto id = plan_.resolve(create.entity);
        if (world_.create_entity() != id) return StateStatus::revision_exhausted;
        const auto type = state_.profile.schema.find_type(create.type);
        PropertyId previous;
        for (const auto& initial : create.properties) {
            const auto* spec = state_.profile.schema.find_property({type->id, initial.id});
            if (!spec) return StateStatus::invalid_property;
            if (!(previous < spec->id)) return StateStatus::noncanonical;
            const auto status = resolve_value(plan_, initial.value, [&](const auto& value) {
                return detail::set_property(*candidate_, id, *spec, value);
            });
            if (status != StateStatus::ok) return status;
            previous = spec->id;
        }
        for (const auto& property : type->properties) {
            if (property.presence == Presence::required && !state_.property({id, property.id}))
                return StateStatus::missing_property;
        }
        return StateStatus::ok;
    }

    StateStatus operator()(const EditEntity& edit) {
        const auto id = plan_.resolve(edit.entity);
        if (const auto status = plan_.operand(id, world_, true); status != StateStatus::ok) return status;
        if (const auto* adjust = std::get_if<AdjustProperty>(&edit.operation)) return apply_adjustment(id, *adjust);
        return std::visit([&](const auto& field) {
            if constexpr (std::same_as<std::decay_t<decltype(field)>, CompositeProperty>) {
                return resolve_value(plan_, field.value, [&](const auto& value) {
                    return detail::edit(*candidate_, {id, SetProperty{field.id, value}});
                });
            } else {
                return detail::edit(*candidate_, {id, field});
            }
        }, edit.operation);
    }

    StateStatus operator()(const SetContainment& move) {
        const auto entity = plan_.resolve(move.entity);
        if (const auto status = mutable_entity(entity); status != StateStatus::ok) return status;
        const auto old = world_.container_of(entity).container;
        if (old.is_valid() && !plan_.participates(old)) return StateStatus::invalid_scope;
        if (!move.container) return structural_status(world_.remove_containment(entity));
        const auto container = plan_.resolve(*move.container);
        if (const auto status = mutable_entity(container); status != StateStatus::ok) return status;
        return structural_status(world_.place_entity(entity, container));
    }

    StateStatus operator()(const ChangeRelation& change) {
        if (!changed(change.change)) return StateStatus::invalid_structure;
        const auto source = plan_.resolve(change.source);
        const auto target = plan_.resolve(change.target);
        if (const auto status = mutable_entity(source); status != StateStatus::ok) return status;
        if (const auto status = mutable_entity(target); status != StateStatus::ok) return status;
        const EntityRelation relation{source, change.kind, target};
        return structural_status(change.change == StructuralChange::add
            ? world_.add_relation(relation) : world_.remove_relation(relation));
    }

    StateStatus operator()(const TransferProperty& transfer) {
        const auto source = plan_.resolve(transfer.source);
        const auto target = plan_.resolve(transfer.target);
        if (source == target || transfer.magnitude == 0) return StateStatus::invalid_transaction;
        if (const auto status = mutable_entity(source); status != StateStatus::ok) return status;
        if (const auto status = mutable_entity(target); status != StateStatus::ok) return status;
        const auto source_type = state_.entity(source)->type;
        const auto target_type = state_.entity(target)->type;
        const PropertyKey debit{source_type, transfer.debit};
        const PropertyKey credit{target_type, transfer.credit};
        const auto from = state_.read(source, debit.property, edits_);
        const auto to = state_.read(target, credit.property, edits_);
        if (from.status == ReadStatus::unknown_property || to.status == ReadStatus::unknown_property)
            return StateStatus::invalid_property;
        if (!from.value || !to.value) return StateStatus::missing_property;
        const auto* amount = std::get_if<ScalarValue>(&*from.value);
        const auto* destination = std::get_if<ScalarValue>(&*to.value);
        if (!amount || !destination || !compatible_numbers(*amount, *destination)) return StateStatus::invalid_property;
        for (const auto& rule : state_.profile.schema.schema().conservation) {
            if (std::ranges::binary_search(rule.members, debit) != std::ranges::binary_search(rule.members, credit))
                return StateStatus::conservation_violation;
        }
        auto status = apply_adjustment(source, {debit.property, transfer.magnitude, true});
        if (status == StateStatus::ok)
            status = apply_adjustment(target, {credit.property, transfer.magnitude, false});
        if (status == StateStatus::ok)
            transfers_[transfer_count_++] = {{source, debit.property}, source_type,
                                            {target, credit.property}, target_type, transfer.magnitude};
        return status;
    }

    StateStatus operator()(const ChangeObservation& change) {
        if (!changed(change.change) || (change.kind == FactKind::relation) != change.target.has_value())
            return StateStatus::invalid_observation;
        const auto observer = plan_.resolve(change.observer);
        const auto subject = plan_.resolve(change.subject);
        if (const auto status = mutable_entity(observer); status != StateStatus::ok) return status;
        if (state_.entity(observer)->lifecycle != Lifecycle::active) return StateStatus::invalid_lifecycle;
        if (const auto status = plan_.operand(subject, world_, false); status != StateStatus::ok) return status;
        EntityId target;
        if (change.target) {
            target = plan_.resolve(*change.target);
            if (const auto status = plan_.operand(target, world_, false); status != StateStatus::ok) return status;
        }
        if (change.change == StructuralChange::add) {
            const auto reference = change.kind == FactKind::containment ? world_.container_of(subject).container
                : change.kind == FactKind::population_origin ? world_.population_origin(subject).value_or(EntityId{})
                : EntityId{};
            if (reference.is_valid() && !plan_.readable(reference)) return StateStatus::invalid_scope;
        }
        const FactKey key{subject, change.kind, change.relation_kind, target};
        return structural_status(change.change == StructuralChange::add
            ? world_.learn_fact(observer, key) : world_.revoke_fact(observer, key), StateStatus::invalid_observation);
    }

    bool conserved(const State& before, std::span<const CreateEntity* const> initial) const noexcept {
        const auto rules = state_.profile.schema.schema().conservation;
        if (rules.empty()) return true;
        for (const auto id : plan_.participants) {
            const auto* after = state_.entity(id);
            if (!after) continue;
            const auto original = before.entity(id)
                ? nullptr : initial[static_cast<std::size_t>(id.value() - plan_.base.entity_count() - 1)];
            for (const auto& rule : rules) {
                detail::ExactSum old_sum;
                detail::ExactSum new_sum;
                bool applies = false;
                for (const auto& member : rule.members) {
                    if (member.type != after->type) continue;
                    applies = true;
                    const RecordKey key{id, member.property};
                    if (original) {
                        // Required numeric properties were checked during creation.
                        const auto value = std::ranges::lower_bound(original->properties, member.property,
                                                                   {}, &CompositeProperty::id);
                        old_sum.append(detail::conserved_amount(
                            std::get<ScalarValue>(std::get<CompositeScalar>(value->value))));
                    } else {
                        old_sum.append(detail::conserved_amount(before, key));
                    }
                    new_sum.append(detail::conserved_amount(state_, key, edits_));
                }
                if (!applies) continue;
                for (const auto& transfer : std::span{transfers_}.first(transfer_count_)) {
                    if (transfer.source.first == id &&
                        std::ranges::binary_search(rule.members, PropertyKey{transfer.source_type, transfer.source.second}))
                        new_sum.append(transfer.magnitude);
                    if (transfer.target.first == id &&
                        std::ranges::binary_search(rule.members, PropertyKey{transfer.target_type, transfer.target.second}))
                        old_sum.append(transfer.magnitude);
                }
                if (old_sum != new_sum) return false;
            }
        }
        return true;
    }

private:
    StateStatus apply_adjustment(EntityId id, const AdjustProperty& adjust) {
        return edits_ ? edits_->adjust(state_, id, adjust) : detail::edit(*candidate_, {id, adjust});
    }

    StateStatus mutable_entity(EntityId id) const noexcept {
        if (const auto status = plan_.operand(id, world_, true); status != StateStatus::ok) return status;
        return detail::mutable_enrollment(state_, id);
    }

    WorldState& world_;
    const State& state_;
    const Plan& plan_;
    State* candidate_;
    PropertyEdits* edits_;
    std::array<StagedTransfer, StateLimits::max_effects> transfers_;
    std::size_t transfer_count_{};
};

} // namespace

CompositeResult TypedState::apply(WorldState& world, const CompositeTransaction& tx) noexcept {
    const auto revision = world.revision();
    const auto reject = [revision](StateStatus status) { return CompositeResult{{status, revision, revision}}; };
    if (!world.typed_profile_active()) return reject(StateStatus::profile_required);
    const auto& before = *world.typed_state_;
    if (!before.profile.composite_validator) return reject(StateStatus::invalid_transaction);
    if (tx.campaign != before.profile.campaign) return reject(StateStatus::invalid_campaign);
    if (tx.expected_revision != revision) return reject(StateStatus::stale_revision);
    if (!corerpg::detail::revision_available(revision)) return reject(StateStatus::revision_exhausted);
    if (tx.effects.size() > StateLimits::max_effects || tx.participants.size() > StateLimits::max_participants ||
        tx.read_dependencies.size() > StateLimits::max_read_dependencies) return reject(StateStatus::limit_exceeded);
    if (tx.contract_version != 1 || !tx.request_id || !tx.principal || !tx.authority || !tx.provenance ||
        !tx.action_kind || tx.effects.empty()) return reject(StateStatus::invalid_transaction);
    const auto* actor = before.entity(tx.actor);
    if (!actor || actor->lifecycle != Lifecycle::active) return reject(StateStatus::invalid_entity);

    CompositeResult result{{StateStatus::ok, revision, revision}};
    std::array<const CreateEntity*, StateLimits::max_effects> initial{};
    bool structural = false;
    for (const auto& effect : tx.effects) {
        const auto* create = std::get_if<CreateEntity>(&effect);
        if (!create) {
            structural |= !std::holds_alternative<EditEntity>(effect) &&
                !std::holds_alternative<TransferProperty>(effect);
            continue;
        }
        if (!create->entity.key || std::ranges::find(result.created(), create->entity, &CreatedEntity::local) !=
            result.created().end()) return reject(StateStatus::invalid_entity);
        if (result.creation_count == StateLimits::max_entities - before.entities.size())
            return reject(StateStatus::limit_exceeded);
        const auto next = result.creation_count + 1;
        if (next > std::numeric_limits<EntityId::value_type>::max() - world.entity_count() ||
            next > std::numeric_limits<std::uint64_t>::max() - revision)
            return reject(StateStatus::revision_exhausted);
        const auto* type = before.profile.schema.find_type(create->type);
        if (!type) return reject(StateStatus::unknown_type);
        if (!detail::valid_lifecycle(create->lifecycle)) return reject(StateStatus::invalid_lifecycle);
        if (create->properties.size() > type->properties.size()) return reject(StateStatus::limit_exceeded);
        initial[result.creation_count] = create;
        result.creations[result.creation_count++] = {create->entity, EntityId{world.entity_count() + next}};
    }
    Plan plan{world, result.created(), {}, {}};
    std::array<EntityId, StateLimits::max_participants> participants{};
    auto selected = std::span{participants}.first(tx.participants.size());
    std::ranges::transform(tx.participants, selected.begin(), [&](const auto& entry) { return plan.resolve(entry); });
    std::ranges::sort(selected);
    if (std::ranges::adjacent_find(selected) != selected.end() ||
        std::ranges::any_of(selected, [](EntityId id) { return !id.is_valid(); }))
        return reject(StateStatus::invalid_scope);
    plan.participants = selected;
    if (!plan.participates(tx.actor) || std::ranges::any_of(plan.creations, [&](const CreatedEntity& create) {
            return !plan.participates(create.entity);
        })) return reject(StateStatus::invalid_scope);
    std::array<EntityId, StateLimits::max_read_dependencies> dependencies{};
    auto reads = std::span{dependencies}.first(tx.read_dependencies.size());
    std::ranges::copy(tx.read_dependencies, reads.begin());
    std::ranges::sort(reads);
    if (std::ranges::adjacent_find(reads) != reads.end() ||
        std::ranges::any_of(reads, [&](EntityId id) { return !world.contains(id) || plan.participates(id); }))
        return reject(StateStatus::invalid_scope);
    std::array<EntityId, StateLimits::max_participants + StateLimits::max_read_dependencies> scope{};
    std::ranges::merge(selected, reads, scope.begin());
    plan.scope = std::span{scope}.first(selected.size() + reads.size());

    try {
        std::optional<PropertyEdits> replacements;
        std::shared_ptr<State> candidate;
        std::optional<WorldState> staged;
        WorldState::TypedSlot detached;
        if (std::ranges::all_of(tx.effects, [&](const auto& effect) {
                return can_stage_numeric(before, plan, effect);
            })) {
            replacements.emplace();
        } else {
            candidate = std::make_shared<State>(before);
            for (std::size_t i = 0; i < result.creation_count; ++i) {
                const auto* type = before.profile.schema.find_type(initial[i]->type);
                candidate->entities.push_back({result.creations[i].entity, type->id, initial[i]->lifecycle});
            }
            // Only the general route needs a detached world for legacy primitives.
            staged.emplace(world);
            staged->typed_state_.swap(detached);
        }
        auto& after_world = staged ? *staged : world;
        const auto& after = candidate ? *candidate : before;
        auto* edits = replacements ? &*replacements : nullptr;
        Staging effects{after_world, after, plan, candidate.get(), edits};
        for (const auto& effect : tx.effects) {
            const auto status = std::visit(effects, effect);
            if (status != StateStatus::ok) return reject(status);
        }
        if (!effects.conserved(before, std::span{initial}.first(result.creation_count)))
            return reject(StateStatus::conservation_violation);
        if (staged && staged->revision_ == revision) ++staged->revision_;
        if (structural) {
            if (!prepare_save_budget(after_world, *candidate, candidate->accounted_streams))
                return reject(StateStatus::limit_exceeded);
            const corerpg::detail::WorldValidationView view{
                after_world.entity_count(), after_world.revision(), after_world.containment_, after_world.definitions_,
                after_world.relations_, after_world.populations_, after_world.population_memberships_, after_world.knowledge_,
                candidate->profile.admission ? save_format_version_v5 : save_format_version_v4};
            if (corerpg::detail::validate_world_structure(view) != PersistenceStatus::success)
                return reject(StateStatus::invalid_structure);
        }
        // Every replacement preserves its key, tag and encoded payload width.
        if (!structural && !detail::fits_save_budget(after)) return reject(StateStatus::limit_exceeded);
        const auto& projection = before.profile.dependency_projection;
        const bool indexed = projection && projection->use_reverse_index;
        const bool properties_only = indexed && !structural && result.creation_count == 0 &&
            std::ranges::none_of(tx.effects, [](const auto& effect) {
                const auto* edit = std::get_if<EditEntity>(&effect);
                return edit && std::holds_alternative<TransitionLifecycle>(edit->operation);
            });
        const auto* index = properties_only ? before.reverse_dependencies.get() : nullptr;
        auto status = after.domain_snapshot(ValidationPhase::candidate, after_world, selected, plan.scope, {}, edits,
                                            index);
        if (status != StateStatus::ok) return reject(status);
        status = after.domain_composite({
            ValidationPhase::apply, &tx, {}, selected, reads, result.created(),
            {&before, plan.scope, &world}, {&after, plan.scope, &after_world, nullptr, edits}});
        if (status != StateStatus::ok) return reject(status);
        if (edits) {
            // All State instances are constructed mutable. A snapshot or a
            // world copy can retain a const owner, in which case detach before writing.
            if (world.typed_state_.share().use_count() == 1) {
                auto& state = const_cast<State&>(before);
                if (indexed) state.update_dependency_index(before, selected, edits);
                edits->publish(state);
            } else {
                candidate = std::make_shared<State>(before);
                if (indexed) candidate->update_dependency_index(before, selected, edits);
                edits->publish(*candidate);
                world.typed_state_.publish(std::move(candidate));
            }
            result.revision_after = ++world.revision_;
        } else {
            if (properties_only) {
                // The live world and the detached slot are the two internal
                // owners. Once only they remain, the candidate can reuse the
                // index without making a copy of its unaffected buckets.
                if (world.typed_state_.share().use_count() == 2)
                    const_cast<State&>(before).reverse_dependencies.reset();
                candidate->update_dependency_index(before, selected, nullptr);
            } else if (indexed) {
                candidate->rebuild_dependency_index();
            }
            result.revision_after = staged->revision();
            staged->typed_state_.swap(detached);
            staged->typed_state_.publish(std::move(candidate));
            world.swap_state(*staged);
        }
        return result;
    } catch (const std::bad_alloc&) {
        return reject(StateStatus::allocation_failure);
    }
}

} // namespace corerpg::typed
