#include "procedural_origin_internal.hpp"
#include "world_validation_internal.hpp"

#include <corerpg/content_catalog.hpp>
#include <corerpg/timeline.hpp>

#include <algorithm>
#include <limits>
#include <new>

namespace corerpg::typed {
namespace detail {

StateStatus State::domain_admission(const AdmissionValidation& validation) const noexcept {
    try {
        return profile.admission->validator(validation) ? StateStatus::ok : StateStatus::domain_rejected;
    } catch (const std::bad_alloc&) {
        return StateStatus::allocation_failure;
    } catch (...) {
        return StateStatus::domain_exception;
    }
}

StateStatus State::domain_admission_snapshot(AdmissionPhase phase, const WorldState& world) const noexcept {
    return domain_snapshot(ValidationPhase::restore, world, {}, {}, phase);
}

} // namespace detail

const DefinitionId* ValidationView::definition(EntityId id) const noexcept {
    return world_ && permits(id) ? world_->definition_of(id) : nullptr;
}

std::optional<OriginIdentity> ValidationView::origin(EntityId id) const noexcept {
    if (!state_ || !state_->origins || !permits(id)) return {};
    const auto* record = state_->origins->find(id);
    return record ? std::optional{OriginIdentity{record->key, *record->recipe, id}}
                  : std::nullopt;
}

std::optional<PopulationRecord> ValidationView::population_of(EntityId group) const noexcept {
    return world_ && permits(group) ? world_->population_of(group) : std::nullopt;
}

std::optional<EntityId> ValidationView::population_origin(EntityId member) const noexcept {
    if (!world_ || !permits(member)) return {};
    const auto group = world_->population_origin(member);
    return group && permits(*group) ? group : std::nullopt;
}

namespace {
using detail::require_admission;

void require_ok(StateStatus status) {
    require_admission(status == StateStatus::ok, status);
}

template<class Result>
void require_applied(Result result) {
    require_admission(result == Result::applied, result == Result::revision_exhausted
        ? StateStatus::revision_exhausted : StateStatus::invalid_structure);
}

std::optional<OriginRead> origin_read(const detail::OriginRecord* record) noexcept {
    if (!record) return {};
    return OriginRead{{record->key, *record->recipe, record->entity}, record->payload};
}

struct ProposedOrigin {
    const AdmissionCandidate* input{};
    std::shared_ptr<const detail::OriginRecord> record;
    EntityId id;
    bool create{};
    EntityId population_origin{};
};

void preflight(const AdmissionRequest& request) {
    require_admission(!request.candidates.empty(), StateStatus::invalid_transaction);
    require_admission(request.candidates.size() <= AdmissionLimits::max_candidates &&
        request.participants.size() <= StateLimits::max_participants &&
        request.read_dependencies.size() <= StateLimits::max_read_dependencies, StateStatus::limit_exceeded);
    auto remaining = StateLimits::max_effects - 2 * request.candidates.size();
    for (const auto& candidate : request.candidates) {
        const auto structure = static_cast<std::size_t>(candidate.container.has_value()) +
            static_cast<std::size_t>(candidate.declared_population_total.has_value());
        require_admission(structure <= remaining && candidate.relations.size() <= remaining - structure,
                          StateStatus::limit_exceeded);
        remaining -= candidate.relations.size() + structure;
        require_admission(detail::valid_key(detail::key_parts(candidate.key)));
    }
}

struct AdmissionScope {
    std::array<EntityId, StateLimits::max_participants> participants{};
    std::array<EntityId, StateLimits::max_read_dependencies> dependencies{};
    std::array<EntityId, StateLimits::max_participants + StateLimits::max_read_dependencies> all{};
    std::size_t participant_count{};
    std::size_t dependency_count{};

    void prepare(const WorldState& world, const AdmissionRequest& request, std::span<const ProposedOrigin> plan) {
        participant_count = request.participants.size();
        dependency_count = request.read_dependencies.size();
        std::ranges::copy(request.participants, participants.begin());
        std::ranges::copy(request.read_dependencies, dependencies.begin());
        auto ordered = std::span{participants}.first(participant_count);
        auto reads = std::span{dependencies}.first(dependency_count);
        const auto verify = [&](std::span<EntityId> ids) {
            std::ranges::sort(ids);
            require_admission(std::ranges::adjacent_find(ids) == ids.end() &&
                std::ranges::all_of(ids, [&](EntityId id) { return world.contains(id); }), StateStatus::invalid_scope);
        };
        verify(ordered);
        verify(reads);
        require_admission(!request.actor.is_valid() || std::ranges::binary_search(ordered, request.actor),
                          StateStatus::invalid_scope);
        for (const auto& entry : plan) {
            const auto occupied = std::span{participants}.first(participant_count);
            if (std::ranges::find(occupied, entry.id) != occupied.end()) continue;
            require_admission(participant_count < participants.size(), StateStatus::limit_exceeded);
            participants[participant_count++] = entry.id;
        }
        ordered = std::span{participants}.first(participant_count);
        std::ranges::sort(ordered);
        require_admission(std::ranges::none_of(reads, [&](EntityId id) { return writable(id); }),
                          StateStatus::invalid_scope);
        std::ranges::merge(ordered, reads, all.begin());
    }

    bool writable(EntityId id) const noexcept {
        return std::ranges::binary_search(writes(), id);
    }
    std::span<const EntityId> writes() const noexcept { return std::span{participants}.first(participant_count); }
    std::span<const EntityId> scope() const noexcept {
        return std::span{all}.first(participant_count + dependency_count);
    }
};

detail::OriginKey plan_key(const ProposedOrigin& entry) noexcept {
    return detail::key_parts(entry.input->key);
}

void authorize_population_group(const AdmissionProfile& profile, const AdmissionCatalog& catalog,
                                const PackId& owner, const WorldState& world, EntityId group) {
    const auto origin = TypedState::origin(world, group);
    require_admission(detail::population_group_allowed(profile, catalog, owner,
        origin ? &origin->identity.key.pack() : nullptr, world.definition_of(group)), StateStatus::incompatible_catalog);
}

struct PopulationUsage {
    std::size_t declarations{};
    std::size_t members{};
};

PopulationUsage plan_population(std::span<ProposedOrigin> plan, const WorldState& world,
                                const detail::State* before, const AdmissionRequest& request,
                                const AdmissionProfile& profile, const AdmissionCatalog& catalog) {
    std::array<PopulationRecord, AdmissionLimits::max_candidates> balances{};
    std::size_t balance_count = 0;
    PopulationUsage usage;
    for (auto& entry : plan) {
        if (!entry.create) continue;
        const auto& input = *entry.input;
        usage.declarations += input.declared_population_total.has_value();
        if (!input.population_origin) continue;
        ++usage.members;

        const ProposedOrigin* new_group = nullptr;
        EntityId group;
        if (const auto* legacy = std::get_if<EntityId>(&*input.population_origin)) {
            group = *legacy;
            require_admission(!before || !before->origins->find(group), StateStatus::invalid_entity);
        } else {
            // The encoder has already validated key shape and pointer presence.
            const auto group_key = detail::key_parts(*std::get<const ProceduralKey*>(*input.population_origin));
            const auto planned = std::ranges::lower_bound(plan, group_key, {}, plan_key);
            if (planned != plan.end() && plan_key(*planned) == group_key && planned->create) {
                new_group = &*planned;
                group = planned->id;
            } else if (const auto* persisted = before ? before->origins->find(group_key) : nullptr) {
                group = persisted->entity;
            }
        }
        require_admission(group.is_valid(), StateStatus::invalid_entity);
        require_admission(group < entry.id, StateStatus::invalid_structure);
        std::optional<PopulationRecord> population;
        if (new_group) {
            const auto& source = *new_group->input;
            require_admission(source.lifecycle == Lifecycle::active, StateStatus::invalid_lifecycle);
            if (source.declared_population_total)
                population = PopulationRecord{group, *source.declared_population_total, *source.declared_population_total};
            require_admission(detail::population_group_allowed(profile, catalog, input.key.pack(),
                &source.key.pack(), &source.definition), StateStatus::incompatible_catalog);
        } else {
            const auto* enrolled = before ? before->entity(group) : nullptr;
            require_admission(enrolled != nullptr, StateStatus::unregistered_entity);
            require_admission(std::ranges::find(request.participants, group) != request.participants.end(),
                              StateStatus::invalid_scope);
            require_admission(enrolled->lifecycle == Lifecycle::active, StateStatus::invalid_lifecycle);
            authorize_population_group(profile, catalog, input.key.pack(), world, group);
            population = world.population_of(group);
        }
        require_admission(population.has_value(), StateStatus::invalid_structure);

        const auto active = std::span{balances}.first(balance_count);
        const auto balance = std::ranges::find(active, group, &PopulationRecord::group);
        const auto index = static_cast<std::size_t>(balance - active.begin());
        if (index == balance_count) balances[balance_count++] = *population;
        require_admission(balances[index].latent != 0, StateStatus::invalid_structure);
        --balances[index].latent;
        entry.population_origin = group;
    }
    return usage;
}

const RecipeRef& match_recipe(const AdmissionProfile& profile, const AdmissionCandidate& input) {
    const auto& id = input.recipe.id().definition();
    require_admission(id.value().size() <= 256 && id.pack_id() == input.key.pack() &&
        detail::valid_definition(id), StateStatus::incompatible_catalog);
    const auto recipes = profile.recipes->descriptors();
    const auto found = detail::find_recipe(*profile.recipes, input.recipe.id());
    require_admission(found != recipes.end() && found->ref == input.recipe, StateStatus::incompatible_catalog);
    return found->ref;
}

} // namespace

std::optional<OriginRead> TypedState::origin(const WorldState& world, EntityId id) noexcept {
    if (!world.typed_state_ || !world.typed_state_->origins) return {};
    return origin_read(world.typed_state_->origins->find(id));
}

std::optional<OriginRead> TypedState::origin(const WorldState& world, const ProceduralKey& key) noexcept {
    if (!world.typed_state_ || !world.typed_state_->origins) return {};
    return origin_read(world.typed_state_->origins->find(detail::key_parts(key)));
}

AdmissionResult TypedState::activate_and_admit(WorldState& world, const Timeline& timeline, const Profile& profile,
    const AdmissionRequest& request, const AdmissionCatalog& catalog) noexcept {
    if (world.typed_profile_active()) return {{StateStatus::profile_conflict, world.revision(), world.revision()}};
    if (world.activation_blocked_ || timeline.now() || timeline.extended() || !timeline.records().empty() || world.entity_count() ||
        world.revision() || !world.containment_.empty() || !world.definitions_.empty() ||
        !world.relations_.empty() || !world.populations_.empty() || !world.population_memberships_.empty() ||
        !world.knowledge_.empty()) return {{StateStatus::ineligible_world, world.revision(), world.revision()}};
    return admit_checked(world, &profile, request, catalog);
}

AdmissionResult TypedState::admit(WorldState& world, const AdmissionRequest& request,
                                  const AdmissionCatalog& catalog) noexcept {
    return admit_checked(world, nullptr, request, catalog);
}

AdmissionResult TypedState::admit_checked(WorldState& world, const Profile* bootstrap, const AdmissionRequest& request,
                                          const AdmissionCatalog& catalog) noexcept {
    const auto revision = world.revision();
    const auto reject = [revision](StateStatus status) { return AdmissionResult{{status, revision, revision}}; };
    const auto* before = world.typed_state_ ? &*world.typed_state_ : nullptr;
    if (!bootstrap && (!before || !before->profile.admission)) return reject(StateStatus::profile_required);
    const auto& profile = bootstrap ? *bootstrap : before->profile;
    if (!profile.admission || !detail::valid_profile(profile)) return reject(StateStatus::missing_validator);
    if (request.campaign != profile.campaign) return reject(StateStatus::invalid_campaign);
    if (request.expected_revision != revision) return reject(StateStatus::stale_revision);
    if (!detail::catalog_matches(*profile.admission, catalog)) return reject(StateStatus::incompatible_catalog);
    if (request.contract_version != 1 || !request.request_id || !request.principal || !request.authority ||
        !request.provenance || !request.action_kind || request.actor.is_valid() == (bootstrap != nullptr))
        return reject(StateStatus::invalid_transaction);
    if (!bootstrap) {
        const auto* actor = before->entity(request.actor);
        if (!actor || actor->lifecycle != Lifecycle::active) return reject(StateStatus::invalid_entity);
    }

    try {
        preflight(request);
        AdmissionResult receipt{{StateStatus::ok, revision, revision}};
        std::array<ProposedOrigin, AdmissionLimits::max_candidates> proposed{};
        const auto plan = std::span{proposed}.first(request.candidates.size());
        for (std::size_t i = 0; i < plan.size(); ++i) plan[i].input = &request.candidates[i];
        std::ranges::sort(plan, {}, plan_key);
        require_admission(std::ranges::adjacent_find(plan, {}, plan_key) == plan.end());

        std::size_t additions = 0;
        std::size_t batch_bytes = 0;
        bool conflict = false;
        std::array<std::uint8_t, AdmissionLimits::max_origin_bytes> buffer;
        for (auto& entry : plan) {
            const auto* existing = before ? before->origins->find(plan_key(entry)) : nullptr;
            const auto& input = *entry.input;
            const auto& recipe = match_recipe(*profile.admission, input);
            require_admission(profile.schema.find_type(input.type) != nullptr, StateStatus::unknown_type);
            const auto payload = detail::encode_origin(input, profile.save_budget.limits, buffer);
            require_admission(payload.size() <= AdmissionLimits::max_batch_bytes - batch_bytes, StateStatus::limit_exceeded);
            batch_bytes += payload.size();
            if (existing) {
                entry.id = existing->entity;
                conflict |= *existing->recipe != recipe || !std::ranges::equal(existing->payload, payload);
            } else {
                ++additions;
                require_admission(additions <= std::numeric_limits<std::uint64_t>::max() - world.entity_count(),
                                  StateStatus::revision_exhausted);
                entry.id = EntityId{world.entity_count() + additions};
                entry.create = true;
                entry.record = std::make_shared<const detail::OriginRecord>(input.key, entry.id,
                    std::shared_ptr<const RecipeRef>{profile.admission->recipes, &recipe}, payload);
            }
            receipt.mappings[receipt.mapping_count++] = {
                static_cast<std::size_t>(&input - request.candidates.data()), entry.id};
        }
        require_admission(additions <= StateLimits::max_entities - (before ? before->entities.size() : 0U),
                          StateStatus::limit_exceeded);

        AdmissionScope selected;
        selected.prepare(world, request, plan);
        const auto scope = selected.scope();
        const auto phase = bootstrap ? AdmissionPhase::bootstrap : AdmissionPhase::admit;

        // A conflict must pass the bound authority callback before it is reported.
        if (conflict) {
            require_ok(before->domain_admission({phase, &request, {}, scope,
                {before, scope, &world}, {before, scope, &world}}));
            return reject(StateStatus::origin_conflict);
        }

        for (const auto& entry : plan) {
            const auto& input = *entry.input;
            require_admission(detail::definition_allowed(*profile.admission, catalog, input.key.pack(), input.definition),
                              StateStatus::incompatible_catalog);
            if (!entry.create) {
                const auto initial = detail::parse_origin(*before->origins->find(entry.id), *before,
                    profile.save_budget.limits.max_definition_bytes, scope, true);
                if (initial.population_origin.is_valid())
                    authorize_population_group(*profile.admission, catalog, input.key.pack(), world,
                                               initial.population_origin);
            }
        }
        if (!additions) {
            require_ok(before->domain_admission({phase, &request, {}, scope,
                {before, scope, &world}, {before, scope, &world}}));
            return receipt;
        }

        const auto population = plan_population(plan, world, before, request, *profile.admission, catalog);
        const auto limits = profile.save_budget.limits;
        require_admission(world.populations_.size() <= limits.max_populations &&
            population.declarations <= limits.max_populations - world.populations_.size() &&
            world.population_memberships_.size() <= limits.max_memberships &&
            population.members <= limits.max_memberships - world.population_memberships_.size(),
            StateStatus::limit_exceeded);

        require_admission(additions <= std::numeric_limits<std::uint64_t>::max() - revision,
                          StateStatus::revision_exhausted);
        auto candidate = before ? std::make_shared<detail::State>(*before) : std::make_shared<detail::State>(profile);
        auto registry = std::make_shared<detail::OriginRegistry>();
        const auto validated_enrollments = candidate->entities.size();
        candidate->entities.reserve(validated_enrollments + additions);
        std::array<std::shared_ptr<const detail::OriginRecord>, AdmissionLimits::max_candidates> new_records{};
        std::size_t new_count = 0;
        for (const auto& entry : plan) {
            if (!entry.create) continue;
            const auto& input = *entry.input;
            new_records[new_count++] = entry.record;
            candidate->entities.push_back({entry.id, profile.schema.find_type(input.type)->id, input.lifecycle});
        }
        const auto new_origins = std::span{new_records}.first(new_count);
        if (before) {
            registry->prepare_append(*before->origins, new_origins);
        } else {
            registry->records.assign(new_origins.begin(), new_origins.end());
            registry->prepare(*profile.admission);
        }
        candidate->origins = std::move(registry);

        WorldState staged{world};
        WorldState::TypedSlot detached;
        staged.typed_state_.swap(detached);
        if (bootstrap) ++staged.revision_;
        // Creation and binding already account for two effects per candidate.
        // Use those slots for the entity and its optional population source.
        std::array<EntityId, StateLimits::max_effects> affected{};
        std::size_t affected_count = 0;
        for (const auto& entry : plan) {
            if (!entry.create) continue;
            if (entry.population_origin.is_valid()) {
                const auto member = staged.materialize_population(entry.population_origin, 1);
                require_applied(member.status);
                require_admission(member.first == entry.id && member.count == 1, StateStatus::invalid_structure);
                affected[affected_count++] = entry.population_origin;
            } else {
                require_admission(staged.create_entity() == entry.id, StateStatus::revision_exhausted);
            }
            if (const auto total = entry.input->declared_population_total)
                require_applied(staged.declare_population(entry.id, *total));
        }
        for (const auto& entry : plan) {
            if (!entry.create) continue;
            affected[affected_count++] = entry.id;
            const auto& input = *entry.input;
            const auto initial = detail::parse_origin(*entry.record, *candidate,
                profile.save_budget.limits.max_definition_bytes, scope, true, candidate.get());
            require_admission(initial.population_origin == entry.population_origin, StateStatus::invalid_structure);
            require_applied(staged.bind_definition(entry.id, catalog.catalog, input.definition));
            const auto structural = [&](EntityId target) {
                require_admission(selected.writable(target), StateStatus::invalid_scope);
                require_ok(detail::mutable_enrollment(*candidate, entry.id));
                require_ok(detail::mutable_enrollment(*candidate, target));
                affected[affected_count++] = target;
            };
            if (initial.container.is_valid()) {
                structural(initial.container);
                require_applied(staged.place_entity(entry.id, initial.container));
            }
            for (const auto& relation : std::span{initial.relations}.first(initial.relation_count)) {
                structural(relation.target);
                require_applied(staged.add_relation(relation));
            }
        }

        // All staged properties are initial values for the newly issued IDs.
        // The committed enrollments, schema and their required properties are unchanged.
        require_ok(detail::validate_complete(*candidate, staged.entity_count(), validated_enrollments));
        require_admission(prepare_save_budget(staged, *candidate, candidate->accounted_streams), StateStatus::limit_exceeded);
        const corerpg::detail::WorldValidationView view{
            staged.entity_count(), staged.revision(), staged.containment_, staged.definitions_,
            staged.relations_, staged.populations_, staged.population_memberships_, staged.knowledge_, save_format_version_v3};
        require_admission(corerpg::detail::validate_world_structure(view) == PersistenceStatus::success,
                          StateStatus::invalid_structure);
        const auto changed = std::span{affected}.first(affected_count);
        std::ranges::sort(changed);
        const auto unique = std::ranges::unique(changed);
        require_ok(bootstrap ? candidate->domain_bootstrap(ValidationPhase::activate, staged)
            : candidate->domain_snapshot(ValidationPhase::candidate, staged, {changed.begin(), unique.begin()}, scope));
        require_ok(candidate->domain_admission({phase, &request, {}, scope,
            {before, scope, &world}, {candidate.get(), scope, &staged}}));
        candidate->rebuild_dependency_index();
        receipt.revision_after = staged.revision();
        if (bootstrap) {
            WorldState::TypedSlot prepared{candidate};
            staged.typed_state_.swap(prepared);
        } else {
            staged.typed_state_.swap(detached);
            staged.typed_state_.publish(std::move(candidate));
        }
        world.swap_state(staged);
        return receipt;
    } catch (const detail::AdmissionFailure& error) {
        return reject(error.status);
    } catch (const std::bad_alloc&) {
        return reject(StateStatus::allocation_failure);
    } catch (...) {
        return reject(StateStatus::domain_exception);
    }
}

} // namespace corerpg::typed
