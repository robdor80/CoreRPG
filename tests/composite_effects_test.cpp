#include "fixtures/agenda_typed_fixture.hpp"

#include <gtest/gtest.h>
#include <algorithm>

namespace {
using namespace composite_fixture;

struct Campaign {
    Profile config;
    WorldState world;
    RandomStreams rng{123};
    Timeline time;
    explicit Campaign(bool repair = false) : config{profile(repair)} {}
    bool ready() { return activate(world, rng, time, config); }
    auto saved() const { return bytes(world, rng, time); }
};

TEST(CompositeEffects, TwoDomainsCreateLinkedEntitiesAndRestoreAndContinue) {
    for (bool repair : {false, true}) {
        SCOPED_TRACE(repair);
        Campaign original{repair};
        ASSERT_TRUE(original.ready());
        const auto revision = original.world.revision();
        const auto applied = build(original.world, original.config, repair);
        ASSERT_EQ(applied.status, StateStatus::ok);
        EXPECT_EQ(applied.revision_before, revision);
        EXPECT_EQ(applied.revision_after, revision + 7);
        ASSERT_EQ(applied.created().size(), 2U);
        EXPECT_EQ(applied.created()[0].local, left);
        EXPECT_EQ(applied.created()[0].entity, first);
        EXPECT_EQ(applied.created()[1].local, right);
        EXPECT_EQ(applied.created()[1].entity, second);
        EXPECT_EQ(original.world.entity_count(), 5U);
        EXPECT_EQ(number(TypedState::property(original.world, actor, balance)), 93U);
        EXPECT_EQ(original.world.container_of(first).container, second);
        EXPECT_TRUE(original.world.has_relation({first, edge, second}));
        EXPECT_EQ(original.world.knowledge_of(actor).size(), 3U);
        const auto list = TypedState::property(original.world, first, peers);
        ASSERT_TRUE(list.value);
        const auto atoms = std::get<std::span<const ScalarValue>>(*list.value);
        ASSERT_EQ(atoms.size(), 2U);
        EXPECT_EQ(std::get<ReferenceValue>(atoms[0]).entity, second);
        EXPECT_EQ(std::get<ReferenceValue>(atoms[1]).entity, first);

        auto saved = original.saved();
        ASSERT_FALSE(saved.empty());
        Campaign restored{repair};
        EXPECT_EQ(CampaignPersistence::load(saved, restored.world, restored.rng, restored.time),
                  CampaignArchiveStatus::unsupported_version);
        ASSERT_EQ(CampaignPersistence::load_typed(saved, restored.world, restored.rng, restored.time, restored.config),
                  CampaignArchiveStatus::success);
        EXPECT_EQ(restored.saved(), saved);
        EXPECT_EQ(restored.time.now(), 42U);
        EXPECT_TRUE(restored.time.records().empty());
        ASSERT_TRUE(continue_campaign(original.world, original.config, repair));
        ASSERT_TRUE(continue_campaign(restored.world, restored.config, repair));
        EXPECT_EQ(restored.saved(), original.saved());
        EXPECT_TRUE(restored.world.has_relation({first, edge, second}));
        EXPECT_EQ(restored.world.knowledge_of(actor).size(), 2U);
    }
}

TEST(CompositeEffects, LateFailuresPreserveEveryPersistedByteAndSuppressIds) {
    Campaign campaign;
    ASSERT_TRUE(campaign.ready());
    const auto before = campaign.saved();
    ASSERT_FALSE(before.empty());
    const Mixed mixed;
    auto effects = mixed.effects;
    auto tx = request(campaign.world, campaign.config, effects, creation_scope);
    const auto reject = [&](StateStatus expected) {
        const auto result = TypedState::apply(campaign.world, tx);
        EXPECT_EQ(result.status, expected);
        EXPECT_EQ(result.revision_before, result.revision_after);
        EXPECT_TRUE(result.created().empty());
        EXPECT_EQ(campaign.world.entity_count(), 3U);
        EXPECT_EQ(campaign.saved(), before);
    };
    effects.back() = SetContainment{right, EntityTarget{left}};
    reject(StateStatus::invalid_structure);
    effects.back() = ChangeRelation{left, edge, LocalEntity{100}, StructuralChange::add};
    reject(StateStatus::invalid_entity);
    effects.back() = ChangeRelation{left, edge, first, StructuralChange::add};
    reject(StateStatus::invalid_entity); // Cannot guess the future ID of a local.
    effects.back() = TransferProperty{actor, balance, right, balance, 200};
    reject(StateStatus::arithmetic_overflow);
    effects.back() = TransferProperty{actor, balance, right, condition, 1};
    reject(StateStatus::invalid_property);
    effects.back() = EditEntity{left, AdjustProperty{reserve, 1, false}};
    reject(StateStatus::conservation_violation);
    effects.back() = EditEntity{left, CompositeProperty{condition, CompositeScalar{amount(48, other_units)}}};
    reject(StateStatus::domain_rejected); // 48 + 4 > 50.
    effects.back() = mixed.effects.back();
    tx.authority = 8;
    reject(StateStatus::domain_rejected);
    tx.authority = 98;
    reject(StateStatus::domain_exception);
    tx.authority = 99;
    reject(StateStatus::allocation_failure);
    tx.authority = 7;
    --tx.expected_revision;
    reject(StateStatus::stale_revision);
    ++tx.expected_revision;
    const std::array duplicate{actor, actor};
    tx.read_dependencies = duplicate;
    reject(StateStatus::invalid_scope);
    tx.read_dependencies = read_policy;
    ASSERT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::ok);
    EXPECT_EQ(campaign.world.entity_count(), 5U);
}

TEST(CompositeEffects, ExplicitAccessAndLifecycleAreEnforced) {
    Campaign campaign;
    ASSERT_TRUE(campaign.ready());
    ASSERT_EQ(build(campaign.world, campaign.config, false).status, StateStatus::ok);
    auto saved = campaign.saved();
    const std::array<EntityTarget, 2> missing_container{actor, first};
    const std::array refs{CompositeScalar{ReferenceValue{second, item}}};
    std::array<CompositeEffect, 1> effect{SetContainment{first, {}}};
    auto tx = request(campaign.world, campaign.config, effect, missing_container);
    const std::array read_only{policy, second};
    tx.read_dependencies = read_only;
    EXPECT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::invalid_scope);
    effect[0] = EditEntity{second, TransitionLifecycle{Lifecycle::inactive}};
    EXPECT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::invalid_scope);
    effect[0] = EditEntity{first, CompositeProperty{peers, std::span{refs}}};
    tx.read_dependencies = read_policy;
    EXPECT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::invalid_scope);
    EXPECT_EQ(campaign.saved(), saved);

    tx.participants = resident_scope;
    ASSERT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::ok);
    effect[0] = SetContainment{first, EntityTarget{actor}};
    tx.expected_revision = campaign.world.revision();
    ASSERT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::ok);
    EXPECT_EQ(campaign.world.container_of(first).container, actor);
    effect[0] = EditEntity{second, TransitionLifecycle{Lifecycle::deceased}};
    tx.expected_revision = campaign.world.revision();
    ASSERT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::ok);
    saved = campaign.saved();
    effect[0] = TransferProperty{second, balance, first, reserve, 1};
    tx.expected_revision = campaign.world.revision();
    EXPECT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::invalid_lifecycle);
    effect[0] = EditEntity{second, TransitionLifecycle{Lifecycle::active}};
    EXPECT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::invalid_lifecycle);
    const std::array i2{Effect{actor, AdjustProperty{condition, 1, false}}};
    const Transaction legacy{1, campaign.config.campaign, 99, 1, actor, 1, 1, campaign.world.revision(), i2};
    EXPECT_EQ(TypedState::apply(campaign.world, legacy).status, StateStatus::invalid_transaction);
    EXPECT_EQ(campaign.world.remove_containment(first), ContainmentChange::profile_requires_transaction);
    EXPECT_FALSE(campaign.world.create_entity().is_valid());
    EXPECT_EQ(campaign.saved(), saved);
}

TEST(CompositeEffects, RestoreUsesBoundedJointInvariantBeforeWorldRandomAndClockPublication) {
    for (const bool repair : {false, true}) {
        SCOPED_TRACE(repair);
        Campaign campaign{repair};
        ASSERT_TRUE(campaign.ready());
        ASSERT_EQ(build(campaign.world, campaign.config, repair).status, StateStatus::ok);
        const auto before = campaign.saved();
        auto edited = CampaignPersistence::capture(campaign.world, campaign.rng, campaign.time);
        if (repair) edited.campaign.containment.clear();
        else edited.campaign.relations.clear();
        ++edited.timeline.now;
        ++edited.campaign.master_seed;
        const auto changed = CampaignPersistence::serialize(edited);
        ASSERT_EQ(changed.status, CampaignArchiveStatus::success);
        EXPECT_EQ(CampaignPersistence::load_typed(changed.bytes, campaign.world, campaign.rng, campaign.time,
                                                 campaign.config), CampaignArchiveStatus::core_rejected);
        EXPECT_EQ(campaign.saved(), before);
    }
}

TEST(CompositeEffects, ReverseDependencyRequiresScopeAndProtectsTheSnapshotInvariant) {
    Campaign campaign;
    ASSERT_TRUE(campaign.ready());
    ASSERT_EQ(build(campaign.world, campaign.config, false).status, StateStatus::ok);
    const auto saved = campaign.saved();
    const std::array<EntityTarget, 2> direct{actor, second};
    std::array<CompositeEffect, 1> effect{
        EditEntity{second, CompositeProperty{condition, CompositeScalar{amount(48, other_units)}}}};
    auto tx = request(campaign.world, campaign.config, effect, direct);
    EXPECT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::invalid_scope);
    const std::array reads{policy, first};
    tx.read_dependencies = reads;
    EXPECT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::domain_rejected);
    EXPECT_EQ(campaign.saved(), saved);
    effect[0] = EditEntity{second, CompositeProperty{condition, CompositeScalar{amount(47, other_units)}}};
    EXPECT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::ok);
}

TEST(CompositeEffects, NumericBatchesKeepSnapshotsAndReadTheirOwnWritesAtTheExactBudget) {
    Campaign campaign;
    campaign.config.composite_validator = [](const CompositeValidation& validation) {
        if (validation.transaction && validation.transaction->action_kind == 77) {
            const auto& before = validation.before;
            const auto& after = validation.after;
            if (number(after.property(actor, balance)) + 7 != number(before.property(actor, balance)) ||
                number(after.property(first, reserve)) != number(before.property(first, reserve)) + 4 ||
                number(after.property(second, balance)) != number(before.property(second, balance)) + 3 ||
                number(after.property(second, condition)) != number(before.property(second, condition)) + 3 ||
                !before.has_relation({first, edge, second}) || !after.has_relation({first, edge, second}) ||
                before.property(outsider, balance).value || after.property(outsider, balance).value) return false;
        }
        return energy_domain(validation);
    };
    ASSERT_TRUE(campaign.ready());
    ASSERT_EQ(build(campaign.world, campaign.config, false).status, StateStatus::ok);
    const auto original = CampaignPersistence::capture(campaign.world, campaign.rng, campaign.time);
    const auto original_bytes = CampaignPersistence::serialize(original).bytes;
    const auto core_bytes = Persistence::serialize(original.campaign).bytes;
    ASSERT_FALSE(original_bytes.empty());
    campaign.config.save_budget.limits.max_bytes = original_bytes.size();
    ASSERT_EQ(CampaignPersistence::load_typed(original_bytes, campaign.world, campaign.rng, campaign.time,
              campaign.config), CampaignArchiveStatus::success);
    const auto retained = CampaignPersistence::capture(campaign.world, campaign.rng, campaign.time);
    const WorldState copied = campaign.world;
    std::array<CompositeEffect, 4> effects{
        TransferProperty{actor, balance, first, reserve, 7},
        TransferProperty{first, reserve, second, balance, 3},
        EditEntity{second, AdjustProperty{condition, 4, false}},
        EditEntity{second, AdjustProperty{condition, 1, true}},
    };
    const auto initial_revision = campaign.world.revision();
    for (unsigned i = 0; i < 2; ++i) {
        auto tx = request(campaign.world, campaign.config, effects, resident_scope);
        tx.action_kind = 77;
        const auto result = TypedState::apply(campaign.world, tx);
        ASSERT_EQ(result.status, StateStatus::ok);
        EXPECT_EQ(result.revision_after, initial_revision + i + 1);
        EXPECT_TRUE(result.created().empty());
    }
    EXPECT_EQ(number(TypedState::property(campaign.world, actor, balance)), 79U);
    EXPECT_EQ(number(TypedState::property(campaign.world, first, reserve)), 13U);
    EXPECT_EQ(number(TypedState::property(campaign.world, second, balance)), 8U);
    EXPECT_EQ(number(TypedState::property(campaign.world, second, condition)), 10U);
    EXPECT_EQ(number(TypedState::property(copied, actor, balance)), 93U);
    EXPECT_EQ(CampaignPersistence::serialize(original).bytes, original_bytes);
    EXPECT_EQ(CampaignPersistence::serialize(retained).bytes, original_bytes);

    const auto updated = Persistence::capture(campaign.world, campaign.rng);
    auto limits = campaign.config.save_budget.limits;
    limits.max_bytes = core_bytes.size();
    EXPECT_EQ(Persistence::serialize(updated, limits).bytes.size(), core_bytes.size());
    --limits.max_bytes;
    EXPECT_EQ(Persistence::serialize(updated, limits).status, PersistenceStatus::limit_exceeded);
    const auto saved = campaign.saved();
    EXPECT_EQ(saved.size(), original_bytes.size());
    effects.back() = EditEntity{second, AdjustProperty{condition, UINT64_MAX, true}};
    EXPECT_EQ(TypedState::apply(campaign.world, request(campaign.world, campaign.config, effects,
        resident_scope)).status, StateStatus::arithmetic_overflow);
    EXPECT_EQ(campaign.saved(), saved);
    Campaign resumed;
    resumed.config = campaign.config;
    ASSERT_EQ(CampaignPersistence::load_typed(saved, resumed.world, resumed.rng, resumed.time, resumed.config),
              CampaignArchiveStatus::success);
    EXPECT_EQ(resumed.saved(), saved);
}

struct SnapshotTrace {
    std::vector<std::pair<char, EntityId>> calls;
    EntityId failed_provider;
    bool allocation_failure{};
    EntityId rejected_anchor;
};

thread_local SnapshotTrace snapshot_trace;

std::size_t changing_dependencies(EntityId id, const ValidationView& view, std::span<EntityId> output) {
    snapshot_trace.calls.emplace_back('d', id);
    if (id == snapshot_trace.failed_provider) {
        if (snapshot_trace.allocation_failure) throw std::bad_alloc{};
        throw 1;
    }
    const auto enrolled = view.entity(id);
    EXPECT_TRUE(enrolled);
    EXPECT_FALSE(view.entity(outsider));
    EXPECT_EQ(view.property(outsider, peers).status, ReadStatus::entity_not_found);
    const auto links = view.property(id, peers);
    if (id == policy) {
        EXPECT_EQ(links.status, ReadStatus::unknown_property);
        return 0;
    }
    EXPECT_EQ(view.property(id, limit).status, ReadStatus::unknown_property);
    EXPECT_EQ(view.property(id, peer).status, ReadStatus::absent);
    EXPECT_EQ(number(view.property(id, balance)), 100U);
    output[0] = policy;
    if (!links.value) {
        EXPECT_EQ(links.status, ReadStatus::absent);
        return 1;
    }
    EXPECT_EQ(links.status, ReadStatus::present);
    const auto stored = std::get<std::span<const ScalarValue>>(*links.value);
    if (stored.empty()) return 1;
    output[1] = std::get<ReferenceValue>(stored.front()).entity;
    return 2;
}

bool traced_snapshot(const CompositeValidation& validation) {
    snapshot_trace.calls.emplace_back(validation.transaction ? 'a' : 'v', validation.anchor);
    if (validation.transaction) return true;
    const auto& view = validation.after;
    EXPECT_TRUE(view.entity(validation.anchor));
    for (const auto id : validation.read_dependencies) {
        EXPECT_TRUE(view.contains(id));
        EXPECT_EQ(number(view.property(id, id == policy ? limit : balance)), id == policy ? 50U : 100U);
    }
    return validation.anchor != snapshot_trace.rejected_anchor;
}

TEST(CompositeEffects, SnapshotWalkPreservesSparseAnchorReadsDynamicScopeAndFailureOrder) {
    snapshot_trace = {};
    Campaign campaign;
    campaign.config.bootstrap_dependencies = changing_dependencies;
    campaign.config.composite_validator = traced_snapshot;
    for (std::uint64_t id = 1; id <= 11; ++id) ASSERT_EQ(campaign.world.create_entity(), EntityId{id});
    constexpr EntityId tail{11};
    const std::array stock{InitialProperty{balance, amount(100)}, InitialProperty{condition, amount(0, other_units)},
                           InitialProperty{reserve, amount(0)}};
    const std::array cap{InitialProperty{limit, amount(50, other_units)}};
    const std::array enroll{EntityEnrollment{actor, item, Lifecycle::active, stock},
                            EntityEnrollment{policy, rules, Lifecycle::active, cap},
                            EntityEnrollment{first, item, Lifecycle::active, stock},
                            EntityEnrollment{second, item, Lifecycle::active, stock},
                            EntityEnrollment{tail, item, Lifecycle::active, stock}};
    ASSERT_EQ(TypedState::activate(campaign.world, campaign.time, campaign.config, enroll), StateStatus::ok);
    (void)campaign.rng.stream(3).next();
    const std::array links{CompositeScalar{ReferenceValue{second, item}}};
    const std::array first_selected{EntityTarget{first}, EntityTarget{actor}};
    const std::array first_reads{second, policy};
    const std::array set_link{CompositeEffect{EditEntity{first, CompositeProperty{peers, std::span{links}}}}};
    ASSERT_EQ(TypedState::apply(campaign.world, request(campaign.world, campaign.config, set_link,
        first_selected, first_reads)).status, StateStatus::ok);
    const auto saved = campaign.saved();
    const auto revision = campaign.world.revision();

    const std::array second_selected{EntityTarget{second}, EntityTarget{actor}};
    const std::array second_reads{first, policy};
    const std::array edit{CompositeEffect{EditEntity{second, AdjustProperty{condition, 1, false}}}};
    auto tx = request(campaign.world, campaign.config, edit, second_selected);
    using Call = std::pair<char, EntityId>;
    const std::vector<Call> prefix{{'d', actor}, {'v', actor}, {'d', policy}, {'d', first}};
    snapshot_trace.calls.clear();
    EXPECT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::invalid_scope);
    EXPECT_EQ(snapshot_trace.calls, prefix);
    tx.read_dependencies = second_reads;
    snapshot_trace.failed_provider = tail;
    snapshot_trace.rejected_anchor = first;
    snapshot_trace.calls.clear();
    EXPECT_EQ(TypedState::apply(campaign.world, tx).status, StateStatus::domain_rejected);
    auto rejected = prefix;
    rejected.emplace_back('v', first);
    EXPECT_EQ(snapshot_trace.calls, rejected);
    snapshot_trace.rejected_anchor = {};
    auto failed = rejected;
    failed.insert(failed.end(), {{'d', second}, {'v', second}, {'d', tail}});
    for (const auto status : {StateStatus::domain_exception, StateStatus::allocation_failure}) {
        snapshot_trace.allocation_failure = status == StateStatus::allocation_failure;
        snapshot_trace.calls.clear();
        const auto result = TypedState::apply(campaign.world, tx);
        EXPECT_EQ(result.status, status);
        EXPECT_EQ(result.revision_before, revision);
        EXPECT_EQ(result.revision_after, revision);
        EXPECT_EQ(snapshot_trace.calls, failed);
        EXPECT_EQ(campaign.saved(), saved);
    }

    snapshot_trace = {};
    Campaign restored;
    restored.config = campaign.config;
    ASSERT_EQ(CampaignPersistence::load_typed(saved, restored.world, restored.rng, restored.time, restored.config),
              CampaignArchiveStatus::success);
    EXPECT_EQ(restored.saved(), saved);
    const std::array unlink{CompositeEffect{EditEntity{first, UnsetProperty{peers}}}};
    ASSERT_EQ(TypedState::apply(restored.world, request(restored.world, restored.config, unlink,
        first_selected)).status, StateStatus::ok);
    snapshot_trace.calls.clear();
    EXPECT_EQ(TypedState::apply(restored.world, request(restored.world, restored.config, edit,
        second_selected)).status, StateStatus::ok);
    const std::vector<Call> unlinked{{'d', actor}, {'v', actor}, {'d', policy}, {'d', first}, {'d', second},
                                     {'v', second}, {'d', tail}, {'a', EntityId{}}};
    EXPECT_EQ(snapshot_trace.calls, unlinked);
}

TEST(CompositeEffects, ActivationChecksPreExistingParticipantsTogether) {
    const auto config = profile();
    WorldState world;
    Timeline time;
    ASSERT_EQ(world.create_entity(), actor);
    ASSERT_EQ(world.create_entity(), policy);
    ASSERT_EQ(world.create_entity(), outsider);
    const auto another = world.create_entity();
    ASSERT_TRUE(another.is_valid());
    const std::array stock{InitialProperty{balance, amount(20)}, InitialProperty{condition, amount(29, other_units)},
                           InitialProperty{peer, ScalarValue{ReferenceValue{another, item}}},
                           InitialProperty{reserve, amount(0)}};
    const std::array destination{InitialProperty{balance, amount(0)}, InitialProperty{condition, amount(22, other_units)},
                                 InitialProperty{reserve, amount(0)}};
    const std::array cap{InitialProperty{limit, amount(50, other_units)}};
    const std::array enroll{EntityEnrollment{actor, item, Lifecycle::active, stock},
                            EntityEnrollment{policy, rules, Lifecycle::active, cap},
                            EntityEnrollment{another, item, Lifecycle::active, destination}};
    ASSERT_EQ(world.add_relation({actor, edge, another}), RelationChange::applied);
    const auto before = world.revision();
    EXPECT_EQ(TypedState::activate(world, time, config, enroll), StateStatus::domain_rejected);
    EXPECT_FALSE(world.typed_profile_active());
    EXPECT_EQ(world.revision(), before);
    const std::array higher{InitialProperty{limit, amount(51, other_units)}};
    auto allowed = enroll;
    allowed[1].properties = higher;
    EXPECT_EQ(TypedState::activate(world, time, config, allowed), StateStatus::ok);
}

TEST(CompositeEffects, RevisionExhaustionAfterCreationRetainsPreviousArchive) {
    Campaign campaign;
    ASSERT_TRUE(campaign.ready());
    auto next = CampaignPersistence::capture(campaign.world, campaign.rng, campaign.time);
    next.campaign.revision = std::numeric_limits<std::uint64_t>::max() - 2;
    ASSERT_EQ(CampaignPersistence::restore_typed(next, campaign.world, campaign.rng, campaign.time, campaign.config),
              CampaignArchiveStatus::success);
    const auto saved = campaign.saved();
    const Mixed mixed;
    auto tx = request(campaign.world, campaign.config, mixed.effects, creation_scope);
    const auto result = TypedState::apply(campaign.world, tx);
    EXPECT_EQ(result.status, StateStatus::revision_exhausted);
    EXPECT_TRUE(result.created().empty());
    EXPECT_EQ(campaign.saved(), saved);
}

Profile projected_profile(bool indexed) {
    auto config = profile();
    auto schema = config.schema.schema();
    std::vector<TypeSpec> types{schema.types.begin(), schema.types.end()};
    auto* items = &*std::ranges::find(types, item, &TypeSpec::id);
    std::vector<PropertySpec> properties{items->properties.begin(), items->properties.end()};
    std::ranges::find(properties, peer, &PropertySpec::id)->mutability = Mutability::effect_mutable;
    items->properties = properties;
    schema.types = types;
    config.schema = *SchemaRegistry::build(schema).registry;
    config.bootstrap_dependencies = nullptr;
    config.composite_validator = traced_snapshot;
    config.dependency_projection = DependencyProjection{1,
        {{item, policy}, {item, peer}, {item, condition, Lifecycle::active}}, indexed};
    return config;
}

TEST(CompositeEffects, ReverseIndexMatchesFullWalkAcrossVariableEdgesAndRestoration) {
    snapshot_trace = {};
    Campaign indexed, full;
    indexed.config = projected_profile(true);
    full.config = projected_profile(false);
    for (auto* run : {&indexed, &full}) {
        ASSERT_TRUE(agenda_fixture::enable_typed(run->world, run->rng, run->time, run->config, {}, 15));
        (void)run->rng.stream(5).next();
    }

    const auto compare = [&](CompositeEffect effect, std::span<const EntityTarget> participants,
                             std::span<const EntityId> reads, StateStatus expected) {
        const auto apply = [&](Campaign& run) {
            snapshot_trace.calls.clear();
            auto tx = request(run.world, run.config, {&effect, 1}, participants, reads);
            if (participants.size() == 1) tx.actor = std::get<EntityId>(participants.front());
            return TypedState::apply(run.world, tx);
        };
        const auto reference = apply(full);
        const auto trace = snapshot_trace.calls;
        const auto actual = apply(indexed);
        EXPECT_EQ(actual.status, expected);
        EXPECT_EQ(reference.status, expected);
        EXPECT_EQ(actual.revision_before, reference.revision_before);
        EXPECT_EQ(actual.revision_after, reference.revision_after);
        EXPECT_EQ(snapshot_trace.calls, trace);
        EXPECT_EQ(indexed.saved(), full.saved());
    };
    const std::array set_participants{EntityTarget{actor}, EntityTarget{first}};
    const std::array effect_participants{EntityTarget{second}, EntityTarget{actor}};
    const std::array second_only{EntityTarget{second}};
    const std::array set_reads{second, policy};
    const std::array effect_reads{first, policy};
    const auto set_peer = [](EntityId other) -> CompositeEffect {
        return EditEntity{first, CompositeProperty{peer, CompositeScalar{ReferenceValue{other, item}}}};
    };
    const CompositeEffect edit = EditEntity{second, AdjustProperty{condition, 0, false}};
    compare(set_peer(second), set_participants, set_reads, StateStatus::ok);
    compare(edit, effect_participants, read_policy, StateStatus::invalid_scope);
    snapshot_trace.rejected_anchor = actor;
    compare(edit, effect_participants, read_policy, StateStatus::domain_rejected);
    EXPECT_EQ(snapshot_trace.calls, (std::vector{std::pair{'v', actor}}));
    snapshot_trace.rejected_anchor = {};
    compare(edit, effect_participants, effect_reads, StateStatus::ok);
    EXPECT_EQ(snapshot_trace.calls, (std::vector{std::pair{'v', actor}, std::pair{'v', first},
        std::pair{'v', second}, std::pair{'a', EntityId{}}}));

    const auto captured = CampaignPersistence::capture(indexed.world, indexed.rng, indexed.time);
    const auto saved = indexed.saved();
    auto copied_world = indexed.world;
    compare(set_peer(actor), set_participants, read_policy, StateStatus::ok);
    compare(edit, second_only, read_policy, StateStatus::ok);
    compare(EditEntity{first, AdjustProperty{condition, second.value(), false}},
        set_participants, set_reads, StateStatus::ok);
    compare(edit, second_only, read_policy, StateStatus::invalid_scope);
    compare(EditEntity{first, TransitionLifecycle{Lifecycle::inactive}}, set_participants, read_policy, StateStatus::ok);
    compare(edit, second_only, read_policy, StateStatus::ok);
    compare(EditEntity{first, UnsetProperty{peer}}, set_participants, read_policy, StateStatus::ok);
    compare(EditEntity{first, AdjustProperty{condition, second.value(), true}},
        set_participants, read_policy, StateStatus::ok);
    compare(EditEntity{first, TransitionLifecycle{Lifecycle::active}}, set_participants, read_policy, StateStatus::ok);
    compare(EditEntity{first, AdjustProperty{condition, 10'000, false}},
        set_participants, read_policy, StateStatus::invalid_scope);

    const auto restore = [&](Campaign& run) {
        return CampaignPersistence::restore_typed(captured, run.world, run.rng, run.time, run.config);
    };
    EXPECT_EQ(bytes(copied_world, indexed.rng, indexed.time), saved);
    ASSERT_EQ(restore(full), CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load_typed(saved, indexed.world, indexed.rng, indexed.time, indexed.config),
        CampaignArchiveStatus::success);
    compare(edit, effect_participants, read_policy, StateStatus::invalid_scope);
    compare(edit, effect_participants, effect_reads, StateStatus::ok);
}

TEST(CompositeEffects, EqualRevisionsInSeparateWorldsKeepDifferentReverseEdges) {
    snapshot_trace = {};
    Campaign linked, unlinked;
    linked.config = unlinked.config = projected_profile(true);
    for (auto* run : {&linked, &unlinked})
        ASSERT_TRUE(agenda_fixture::enable_typed(run->world, run->rng, run->time, run->config, {}, 10));
    const std::array writers{EntityTarget{actor}, EntityTarget{first}};
    const std::array reads{policy, second};
    for (auto* run : {&linked, &unlinked}) {
        const std::array effects{CompositeEffect{EditEntity{first, CompositeProperty{peer,
            CompositeScalar{ReferenceValue{run == &linked ? second : actor, item}}}}}};
        ASSERT_EQ(TypedState::apply(run->world, request(run->world, run->config, effects, writers, reads)).status,
            StateStatus::ok);
    }
    ASSERT_EQ(linked.world.revision(), unlinked.world.revision());
    const std::array participants{EntityTarget{actor}, EntityTarget{second}};
    const std::array edit{CompositeEffect{EditEntity{second, AdjustProperty{condition, 0, false}}}};
    const auto apply = [&](Campaign& run) {
        // The unlinked world still requires first when actor participates.
        // Use second as actor so only second is a write participant.
        auto tx = request(run.world, run.config, edit, std::span{participants}.last(1));
        tx.actor = second;
        return TypedState::apply(run.world, tx).status;
    };
    EXPECT_EQ(apply(linked), StateStatus::invalid_scope);
    EXPECT_EQ(apply(unlinked), StateStatus::ok);
}

TEST(CompositeEffects, ProjectionValidatesContractAndKeepsProfileIdentity) {
    snapshot_trace = {};
    Campaign original, restored;
    original.config = projected_profile(true);
    ASSERT_TRUE(original.ready());
    const auto captured = CampaignPersistence::capture(original.world, original.rng, original.time);
    const auto saved = original.saved();
    auto invalid = original.config;
    invalid.dependency_projection->contract_version = 2;
    EXPECT_EQ(CampaignPersistence::load_typed(saved, restored.world, restored.rng, restored.time, invalid),
        CampaignArchiveStatus::profile_incompatible);
    invalid = original.config;
    invalid.bootstrap_dependencies = dependencies;
    EXPECT_EQ(CampaignPersistence::load_typed(saved, restored.world, restored.rng, restored.time, invalid),
        CampaignArchiveStatus::profile_incompatible);
    invalid = original.config;
    invalid.dependency_projection->rules.push_back({item, peers}); // Collections have no scalar rule.
    EXPECT_EQ(CampaignPersistence::load_typed(saved, restored.world, restored.rng, restored.time, invalid),
        CampaignArchiveStatus::profile_incompatible);
    auto changed = original.config;
    changed.dependency_projection->rules.pop_back();
    EXPECT_EQ(CampaignPersistence::restore_typed(captured, restored.world, restored.rng, restored.time, changed),
        CampaignArchiveStatus::profile_incompatible);
    ++changed.validator_version;
    EXPECT_EQ(CampaignPersistence::load_typed(saved, restored.world, restored.rng, restored.time, changed),
        CampaignArchiveStatus::profile_incompatible);
    restored.config = projected_profile(false);
    ASSERT_EQ(CampaignPersistence::restore_typed(captured, restored.world, restored.rng, restored.time, restored.config),
        CampaignArchiveStatus::success);
    EXPECT_EQ(restored.saved(), saved);
}

} // namespace
