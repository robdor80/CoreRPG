#include <corerpg/campaign_persistence.hpp>
#include <corerpg/typed_state.hpp>

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <limits>

namespace {
using namespace corerpg;
using namespace corerpg::typed;

constexpr EntityId actor{1}, other{2};
constexpr TypeId type{"resident"};
constexpr PropertyId values{"values"};
constexpr UnitId unit{"unit"};

bool accept_i2(const DomainValidation&) { return true; }
bool accept_i3(const CompositeValidation&) { return true; }

Profile profile(bool composite) {
    const std::array properties{PropertySpec{values,
        CollectionSpec{ScalarSpec{UnsignedSpec{UnsignedInteger{0U}, UnsignedInteger{100U}, unit}}, 0, 256},
        Presence::optional, Mutability::effect_mutable}};
    const std::array types{TypeSpec{type, properties}};
    auto schema = SchemaRegistry::build({NamespaceId{"budget.test"}, 1, types, {}});
    Profile result{{5}, schema.registry.value(), 19, 1, composite ? nullptr : accept_i2,
                   composite ? accept_i3 : nullptr};
    result.save_budget.reserved_streams = 2;
    return result;
}

struct Fixture {
    WorldState world;
    RandomStreams rng{42};
    Timeline timeline;
    Fixture() {
        EXPECT_EQ(world.create_entity(), actor);
        EXPECT_EQ(world.create_entity(), other);
        EXPECT_EQ(world.add_relation({actor, RelationKind{1}, other}), RelationChange::applied);
        (void)rng.stream(10).next();
        (void)rng.stream(20).next();
        EXPECT_EQ(timeline.advance(world, rng, 42).status, TimelineStatus::completed);
    }
    StateStatus activate(const Profile& config) {
        const std::array enrollment{EntityEnrollment{actor, type, Lifecycle::active, {}},
                                    EntityEnrollment{other, type, Lifecycle::active, {}}};
        return TypedState::activate(world, timeline, config, enrollment);
    }
    auto save(PersistenceLimits limits = {}) const {
        return CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, timeline), limits);
    }
};

enum class Operation { i2_edit, i3_edit, i3_create, i3_mixed };
struct Applied { StateStatus status; std::size_t created; };
Applied apply(Fixture& f, const Profile& p, Operation op) {
    const std::array list{ScalarValue{UnsignedValue{UnsignedInteger{10U}, unit}},
                          ScalarValue{UnsignedValue{UnsignedInteger{20U}, unit}}};
    if (op == Operation::i2_edit) {
        const std::array effects{Effect{actor, SetProperty{values, std::span<const ScalarValue>{list}}}};
        const Transaction tx{1, p.campaign, 1, 1, actor, 1, 1, f.world.revision(), effects};
        return {TypedState::apply(f.world, tx).status, 0};
    }
    const std::array atoms{CompositeScalar{list[0]}, CompositeScalar{list[1]}};
    const CompositeProperty prop{values, std::span<const CompositeScalar>{atoms}};
    const std::array properties{prop};
    const LocalEntity local{3};
    const std::array<EntityTarget, 3> participants{actor, other, local};
    const std::array<CompositeEffect, 2> mixed{
        EditEntity{actor, prop}, ChangeRelation{actor, RelationKind{2}, other, StructuralChange::add}};
    const std::array<CompositeEffect, 1> create{CreateEntity{local, type, Lifecycle::active, properties}};
    const std::array<CompositeEffect, 1> edit{EditEntity{actor, prop}};
    const auto scope = std::span<const EntityTarget>{participants}.first(op == Operation::i3_create ? 3 : 2);
    const auto effects = op == Operation::i3_create ? std::span<const CompositeEffect>{create}
        : op == Operation::i3_mixed ? std::span<const CompositeEffect>{mixed}
        : std::span<const CompositeEffect>{edit};
    const CompositeTransaction tx{1, p.campaign, 1, 1, actor, 1, 1, f.world.revision(), 1, scope, {}, effects};
    const auto result = TypedState::apply(f.world, tx);
    return {result.status, result.created().size()};
}

TEST(TypedSaveBudget, ActivationChecksExactCampaignBytesAndIsAtomic) {
    for (bool composite : {false, true}) {
        auto config = profile(composite);
        Fixture baseline;
        ASSERT_EQ(baseline.activate(config), StateStatus::ok);
        const auto archive = baseline.save();
        ASSERT_EQ(archive.status, CampaignArchiveStatus::success);
        ASSERT_GT(archive.bytes.size(), 1U);
        Fixture candidate;
        const auto original = candidate.save();
        ASSERT_EQ(original.status, CampaignArchiveStatus::success);
        config.save_budget.limits.max_bytes = archive.bytes.size() - 1;
        EXPECT_EQ(candidate.activate(config), StateStatus::limit_exceeded);
        EXPECT_FALSE(candidate.world.typed_profile_active());
        EXPECT_EQ(candidate.save().bytes, original.bytes);
        config.save_budget.limits.max_bytes = archive.bytes.size();
        ASSERT_EQ(candidate.activate(config), StateStatus::ok);
        EXPECT_EQ(candidate.save(config.save_budget.limits).bytes, archive.bytes);
    }
}

TEST(TypedSaveBudget, AllEffectPathsRejectAboveAndAcceptAtOrBelowBudget) {
    for (const auto operation : {Operation::i2_edit, Operation::i3_edit,
                                  Operation::i3_create, Operation::i3_mixed}) {
        SCOPED_TRACE(static_cast<int>(operation));
        auto config = profile(operation != Operation::i2_edit);
        Fixture reference;
        ASSERT_EQ(reference.activate(config), StateStatus::ok);
        const auto before_reference = reference.save();
        ASSERT_EQ(before_reference.status, CampaignArchiveStatus::success);
        ASSERT_EQ(apply(reference, config, operation).status, StateStatus::ok);
        const auto after_reference = reference.save();
        ASSERT_EQ(after_reference.status, CampaignArchiveStatus::success);
        ASSERT_GT(after_reference.bytes.size(), before_reference.bytes.size());
        for (const int delta : {-1, 0, 1}) {
            SCOPED_TRACE(delta);
            Fixture candidate;
            config.save_budget.limits.max_bytes = delta < 0 ? after_reference.bytes.size() - 1
                : after_reference.bytes.size() + static_cast<std::size_t>(delta);
            ASSERT_EQ(candidate.activate(config), StateStatus::ok);
            const auto prior = candidate.save(config.save_budget.limits);
            ASSERT_EQ(prior.status, CampaignArchiveStatus::success);
            const auto revision = candidate.world.revision();
            const auto count = candidate.world.entity_count();
            const auto result = apply(candidate, config, operation);
            const auto saved = candidate.save(config.save_budget.limits);
            ASSERT_EQ(saved.status, CampaignArchiveStatus::success);
            if (delta < 0) {
                EXPECT_EQ(result.status, StateStatus::limit_exceeded);
                EXPECT_EQ(result.created, 0U);
                EXPECT_EQ(candidate.world.revision(), revision);
                EXPECT_EQ(candidate.world.entity_count(), count);
                EXPECT_EQ(saved.bytes, prior.bytes);
            } else {
                EXPECT_EQ(result.status, StateStatus::ok);
                EXPECT_EQ(result.created, operation == Operation::i3_create ? 1U : 0U);
                EXPECT_EQ(saved.bytes, after_reference.bytes);
            }
        }
    }
}

TEST(TypedSaveBudget, RestoreRebindsBudgetAndAccountsForExistingRngStreams) {
    auto config = profile(true);
    Fixture original;
    ASSERT_EQ(original.activate(config), StateStatus::ok);
    const auto saved = original.save();
    ASSERT_EQ(saved.status, CampaignArchiveStatus::success);
    Fixture destination;
    const auto prior = destination.save();
    ASSERT_EQ(prior.status, CampaignArchiveStatus::success);
    config.save_budget.reserved_streams = 0; // Actual restored count is still two.
    config.save_budget.limits.max_bytes = saved.bytes.size() - 1;
    EXPECT_EQ(CampaignPersistence::load_typed(saved.bytes, destination.world, destination.rng,
                                             destination.timeline, config),
              CampaignArchiveStatus::core_rejected);
    EXPECT_EQ(destination.save().bytes, prior.bytes);
    config.save_budget.limits.max_bytes = saved.bytes.size();
    ASSERT_EQ(CampaignPersistence::load_typed(saved.bytes, destination.world, destination.rng,
                                              destination.timeline, config),
              CampaignArchiveStatus::success);
    EXPECT_EQ(destination.save(config.save_budget.limits).bytes, saved.bytes);
    EXPECT_EQ(apply(destination, config, Operation::i3_edit).status, StateStatus::limit_exceeded);
    EXPECT_EQ(destination.save(config.save_budget.limits).bytes, saved.bytes);
}

TEST(TypedSaveBudget, CountLimitsAndInvalidReservationsRejectWithoutPublication) {
    auto config = profile(true);
    Fixture candidate;
    const auto prior = candidate.save();
    ASSERT_EQ(prior.status, CampaignArchiveStatus::success);
    config.save_budget.limits.max_streams = 1;
    EXPECT_EQ(candidate.activate(config), StateStatus::limit_exceeded);
    config.save_budget.limits.max_streams = 2;
    config.save_budget.limits.max_relations = 0;
    EXPECT_EQ(candidate.activate(config), StateStatus::limit_exceeded);
    EXPECT_EQ(candidate.save().bytes, prior.bytes);
    config.save_budget.limits.max_relations = 1;
    ASSERT_EQ(candidate.activate(config), StateStatus::ok);
    const auto typed = candidate.save(config.save_budget.limits);
    ASSERT_EQ(typed.status, CampaignArchiveStatus::success);
    EXPECT_EQ(apply(candidate, config, Operation::i3_mixed).status, StateStatus::limit_exceeded);
    EXPECT_EQ(candidate.save(config.save_budget.limits).bytes, typed.bytes);
}
TEST(TypedSaveBudget, EditedDetachedSnapshotRecomputesAccountingAndRebindsOnlyDestination) {
    auto config = profile(true);
    Fixture original;
    ASSERT_EQ(original.activate(config), StateStatus::ok);
    const auto bytes = original.save();
    ASSERT_EQ(bytes.status, CampaignArchiveStatus::success);
    auto snapshot = CampaignPersistence::capture(original.world, original.rng, original.timeline);
    snapshot.campaign.streams.push_back({30, 42});
    Fixture destination;
    const auto prior = destination.save();
    config.save_budget.limits.max_bytes = bytes.bytes.size() + 15U;
    EXPECT_EQ(CampaignPersistence::restore_typed(snapshot, destination.world, destination.rng,
                                                destination.timeline, config),
              CampaignArchiveStatus::core_rejected);
    EXPECT_EQ(destination.save().bytes, prior.bytes);
    config.save_budget.limits.max_bytes = bytes.bytes.size() + 16U;
    ASSERT_EQ(CampaignPersistence::restore_typed(snapshot, destination.world, destination.rng,
                                                destination.timeline, config),
              CampaignArchiveStatus::success);
    auto saved = destination.save(config.save_budget.limits);
    ASSERT_EQ(saved.status, CampaignArchiveStatus::success);
    EXPECT_EQ(saved.bytes.size(), config.save_budget.limits.max_bytes);
    EXPECT_EQ(apply(destination, config, Operation::i3_edit).status, StateStatus::limit_exceeded);
    EXPECT_EQ(destination.save(config.save_budget.limits).bytes, saved.bytes);
    // Rebinding the destination must not alter the original shared state or its policy.
    EXPECT_EQ(original.save().bytes, bytes.bytes);
    EXPECT_EQ(apply(original, profile(true), Operation::i3_edit).status, StateStatus::ok);
}
} // namespace
