#include "fixtures/composite_campaign_fixture.hpp"

#include <gtest/gtest.h>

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

} // namespace
