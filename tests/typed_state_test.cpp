#include "fixtures/typed_campaign_fixture.hpp"
#include "fixtures/typed_v4_golden.hpp"

#include <corerpg/context_builder.hpp>
#include <corerpg/history.hpp>
#include <corerpg/roll_action.hpp>
#include <corerpg/visibility.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <string>

namespace {
using namespace typed_fixture;

struct Campaign {
    WorldState world;
    RandomStreams random{42};
    Timeline time;
    Profile profile = trek_profile();

    Campaign() {
        EXPECT_EQ(world.create_entity(), actor);
        EXPECT_EQ(world.create_entity(), second);
        EXPECT_EQ(world.create_entity(), unregistered);
        EXPECT_EQ(world.learn_fact(unregistered, {actor}), KnowledgeChange::applied);
        EXPECT_EQ(world.add_relation({actor, RelationKind{8}, second}), RelationChange::applied);
        EXPECT_EQ(time.advance(world, random, 42).status, TimelineStatus::completed);
        static_cast<void>(random.stream(4).uniform_closed(0, 10));
    }

    std::vector<std::uint8_t> save() const {
        auto saved = CampaignPersistence::serialize(CampaignPersistence::capture(world, random, time));
        EXPECT_EQ(saved.status, CampaignArchiveStatus::success);
        return saved.bytes;
    }

    StateStatus apply(std::span<const Effect> effects, std::uint64_t authority = 7) {
        return TypedState::apply(world, transaction(world, profile, effects, authority)).status;
    }
};

TEST(TypedState, ActivationValidatesEnrollmentAndOwnsTemporaryValues) {
    Campaign c;
    const auto original = c.save();
    auto absent = c.profile;
    absent.validator = nullptr;
    EXPECT_EQ(enroll_trek(c.world, c.time, absent), StateStatus::missing_validator);
    const std::array bogus{EntityEnrollment{EntityId{44}, equipment, Lifecycle::active, {}}};
    EXPECT_EQ(TypedState::activate(c.world, c.time, c.profile, bogus), StateStatus::invalid_entity);
    const std::array wrong_type{EntityEnrollment{actor, TypeId{"other"}, Lifecycle::active, {}}};
    EXPECT_EQ(TypedState::activate(c.world, c.time, c.profile, wrong_type), StateStatus::unknown_type);
    const std::array missing{EntityEnrollment{actor, equipment, Lifecycle::active, {}}};
    EXPECT_EQ(TypedState::activate(c.world, c.time, c.profile, missing), StateStatus::missing_property);
    const std::array duplicates{missing.front(), missing.front()};
    EXPECT_EQ(TypedState::activate(c.world, c.time, c.profile, duplicates), StateStatus::noncanonical);
    EXPECT_EQ(c.save(), original);

    const auto revision = c.world.revision();
    ASSERT_EQ(enroll_trek(c.world, c.time, c.profile), StateStatus::ok);
    EXPECT_EQ(c.world.revision(), revision + 1);
    EXPECT_EQ(TypedState::campaign(c.world), c.profile.campaign);
    EXPECT_EQ(TypedState::entity(c.world, actor)->type, equipment);
    EXPECT_EQ(TypedState::entity(c.world, second)->lifecycle, Lifecycle::inactive);
    EXPECT_TRUE(c.world.contains(unregistered));
    EXPECT_FALSE(TypedState::entity(c.world, unregistered));
    EXPECT_EQ(TypedState::property(c.world, unregistered, charge).status, ReadStatus::unregistered_entity);
    EXPECT_EQ(TypedState::property(c.world, EntityId{4}, charge).status, ReadStatus::entity_not_found);
    EXPECT_EQ(TypedState::property(c.world, actor, PropertyId{"unknown"}).status, ReadStatus::unknown_property);
    EXPECT_EQ(TypedState::property(c.world, actor, status).status, ReadStatus::absent);
    const auto zero = TypedState::property(c.world, actor, fixed);
    ASSERT_EQ(zero.status, ReadStatus::present);
    EXPECT_EQ(std::get<FixedValue>(std::get<ScalarValue>(*zero.value)).raw.value(), 0);
    const auto stored = TypedState::property(c.world, actor, links);
    ASSERT_EQ(stored.status, ReadStatus::present);
    const auto values = std::get<std::span<const ScalarValue>>(*stored.value);
    ASSERT_EQ(values.size(), 2U);
    EXPECT_EQ(std::get<ReferenceValue>(values.front()).entity, second);
    EXPECT_EQ(enroll_trek(c.world, c.time, c.profile), StateStatus::profile_conflict);
}

TEST(TypedState, LateCoreAndDomainFailuresLeaveWholeCampaignBytesUnchanged) {
    Campaign c;
    ASSERT_EQ(enroll_trek(c.world, c.time, c.profile), StateStatus::ok);
    const auto original = c.save();
    const auto revision = c.world.revision();
    const auto watermark = c.world.entity_count();
    const std::array change_then_invalid{
        Effect{actor, UnsetProperty{fixed}}, Effect{actor, SetProperty{control, scalar(BooleanValue{false})}},
    };
    EXPECT_EQ(c.apply(change_then_invalid), StateStatus::read_only);

    const std::array good{Effect{actor, UnsetProperty{fixed}}};
    EXPECT_EQ(c.apply(good, 8), StateStatus::domain_rejected);
    EXPECT_EQ(c.apply(good, 99), StateStatus::domain_exception);
    auto stale = transaction(c.world, c.profile, good);
    --stale.expected_revision;
    EXPECT_EQ(TypedState::apply(c.world, stale).status, StateStatus::stale_revision);
    stale.expected_revision = c.world.revision();
    stale.actor = second;
    EXPECT_EQ(TypedState::apply(c.world, stale).status, StateStatus::invalid_entity);
    stale.actor = actor;
    stale.provenance = 0;
    EXPECT_EQ(TypedState::apply(c.world, stale).status, StateStatus::invalid_transaction);
    stale.provenance = 9;
    ++stale.campaign[0];
    EXPECT_EQ(TypedState::apply(c.world, stale).status, StateStatus::invalid_campaign);
    const std::array invalid_ref{ScalarValue{ReferenceValue{unregistered, equipment}}};
    const std::array invalid_links{Effect{actor, SetProperty{links, std::span<const ScalarValue>{invalid_ref}}}};
    EXPECT_EQ(c.apply(invalid_links), StateStatus::invalid_property);
    const std::array unset_required{Effect{actor, UnsetProperty{reserve}}};
    EXPECT_EQ(c.apply(unset_required), StateStatus::missing_property);
    EXPECT_EQ(c.world.revision(), revision);
    EXPECT_EQ(c.world.entity_count(), watermark);
    EXPECT_EQ(c.time.now(), 42U);
    EXPECT_EQ(c.save(), original);
    auto accepted = TypedState::apply(c.world, transaction(c.world, c.profile, good));
    EXPECT_EQ(accepted.status, StateStatus::ok);
    EXPECT_EQ(accepted.revision_before, revision);
    EXPECT_EQ(accepted.revision_after, revision + 1);
    EXPECT_EQ(TypedState::property(c.world, actor, fixed).status, ReadStatus::absent);
}

TEST(TypedState, CheckedDeltasConserveExactTotalsAndRejectCrossEntityTransfer) {
    Campaign c;
    ASSERT_EQ(enroll_trek(c.world, c.time, c.profile), StateStatus::ok);
    const auto original = c.save();
    const std::array across_entities{
        Effect{actor, AdjustProperty{charge, 1, true}}, Effect{second, AdjustProperty{charge, 1, false}},
    };
    EXPECT_EQ(c.apply(across_entities), StateStatus::conservation_violation);
    const std::array underflow{Effect{actor, AdjustProperty{charge, 101, true}}};
    EXPECT_EQ(c.apply(underflow), StateStatus::arithmetic_overflow);
    const std::array overflow{Effect{actor, AdjustProperty{reserve, 11, false}}};
    EXPECT_EQ(c.apply(overflow), StateStatus::arithmetic_overflow);
    const std::array scope_rejection{
        Effect{actor, AdjustProperty{reserve, 11, true}}, Effect{actor, AdjustProperty{charge, 11, false}},
    };
    EXPECT_EQ(c.apply(scope_rejection), StateStatus::domain_rejected);
    EXPECT_EQ(c.save(), original);
    const std::array balanced{
        Effect{actor, AdjustProperty{charge, 2, true}}, Effect{actor, AdjustProperty{reserve, 2, false}},
    };
    ASSERT_EQ(c.apply(balanced), StateStatus::ok);
    EXPECT_EQ(read_amount(TypedState::property(c.world, actor, charge)), 98U);
    EXPECT_EQ(read_amount(TypedState::property(c.world, actor, reserve)), u64_max - 8);
    const std::array minimum{Effect{actor, SetProperty{fixed, thermal(i64_min)}}};
    ASSERT_EQ(c.apply(minimum), StateStatus::ok);
    const std::array signed_underflow{Effect{actor, AdjustProperty{fixed, 1, true}}};
    EXPECT_EQ(c.apply(signed_underflow), StateStatus::arithmetic_overflow);
    const std::array full_range{Effect{actor, AdjustProperty{fixed, u64_max, false}}};
    ASSERT_EQ(c.apply(full_range), StateStatus::ok);
    const auto maximum = TypedState::property(c.world, actor, fixed);
    EXPECT_EQ(std::get<FixedValue>(std::get<ScalarValue>(*maximum.value)).raw.value(), i64_max);
    const std::array signed_overflow{Effect{actor, AdjustProperty{fixed, 1, false}}};
    EXPECT_EQ(c.apply(signed_overflow), StateStatus::arithmetic_overflow);
}

TEST(TypedState, LifecycleIsExplicitTerminalAndIndependentOfLegacyKnowledge) {
    Campaign c;
    ASSERT_EQ(enroll_trek(c.world, c.time, c.profile), StateStatus::ok);
    const auto old_view = corerpg::Visibility::project(c.world, unregistered);
    const std::array awaken{Effect{second, TransitionLifecycle{Lifecycle::active}}};
    ASSERT_EQ(c.apply(awaken), StateStatus::ok);
    EXPECT_EQ(TypedState::entity(c.world, second)->lifecycle, Lifecycle::active);
    const std::array die{Effect{second, TransitionLifecycle{Lifecycle::deceased}}};
    ASSERT_EQ(c.apply(die), StateStatus::ok);
    EXPECT_TRUE(c.world.contains(second));
    EXPECT_EQ(TypedState::entity(c.world, second)->lifecycle, Lifecycle::deceased);
    EXPECT_EQ(c.apply(awaken), StateStatus::invalid_lifecycle);
    EXPECT_TRUE(c.world.has_relation({actor, RelationKind{8}, second}));
    const auto view = corerpg::Visibility::project(c.world, unregistered);
    EXPECT_EQ(view, old_view);
    std::array<VisibleFact, 4> old_context{};
    std::array<VisibleFact, 4> new_context{};
    EXPECT_EQ(ContextBuilder::build(view, {}, new_context), ContextBuilder::build(old_view, {}, old_context));
    EXPECT_EQ(old_context, new_context);
}

TEST(TypedState, LegacyMutationEntrypointsCannotBypassProfile) {
    Campaign c;
    const auto legacy = CampaignPersistence::capture(c.world, c.random, c.time);
    ASSERT_EQ(enroll_trek(c.world, c.time, c.profile), StateStatus::ok);
    const auto original = c.save();
    WorldState other;
    EXPECT_EQ(other.create_entity(), actor);
    c.world = other;
    c.world = std::move(other);
    EXPECT_FALSE(c.world.create_entity().is_valid());
    EXPECT_EQ(c.world.place_entity(actor, second), ContainmentChange::profile_requires_transaction);
    EXPECT_EQ(c.world.remove_containment(actor), ContainmentChange::profile_requires_transaction);
    EXPECT_EQ(c.world.add_relation({actor, RelationKind{3}, second}), RelationChange::profile_requires_transaction);
    EXPECT_EQ(c.world.remove_relation({actor, RelationKind{8}, second}), RelationChange::profile_requires_transaction);
    EXPECT_EQ(c.world.declare_population(actor, 10), PopulationChange::profile_requires_transaction);
    EXPECT_EQ(c.world.materialize_population(actor, 1).status, MaterializationStatus::profile_requires_transaction);
    EXPECT_EQ(c.world.learn_fact(actor, {second}), KnowledgeChange::profile_requires_transaction);
    EXPECT_EQ(c.world.revoke_fact(unregistered, {actor}), KnowledgeChange::profile_requires_transaction);
    EXPECT_EQ(c.world.revoke_knowledge(unregistered), KnowledgeChange::profile_requires_transaction);
    const TimedAction timed{1, 42, 0, actor, StreamRollAction{999, 1, 10}};
    EXPECT_EQ(c.time.schedule(c.world, timed), TimelineStatus::profile_requires_transaction);
    EXPECT_EQ(c.time.advance(c.world, c.random, 120).status, TimelineStatus::profile_requires_transaction);
    const ActionRequest request{actor, timed.operation};
    EXPECT_EQ(ActionEngine::process(c.world, c.random, request).outcome, ActionOutcome::rejected);
    EXPECT_FALSE(c.random.contains_stream(999));
    DeterministicRandom raw{123};
    EXPECT_EQ(resolve_roll(c.world, raw, {actor, 1, 100}).status, RollStatus::profile_requires_transaction);
    EXPECT_EQ(raw.state(), 123U);
    EXPECT_EQ(Persistence::restore(legacy.campaign, c.world, c.random), PersistenceStatus::profile_required);
    EXPECT_EQ(CampaignPersistence::restore(legacy, c.world, c.random, c.time), CampaignArchiveStatus::profile_incompatible);
    auto downgrade = CampaignPersistence::capture(c.world, c.random, c.time);
    downgrade.campaign.format_version = save_format_version_v3;
    EXPECT_EQ(Persistence::serialize(downgrade.campaign).status, PersistenceStatus::unexpected_fields);
    EXPECT_EQ(c.save(), original);
}

TEST(TypedState, ImmutableStateCopiesMoveAndSwapPreserveTypedValues) {
    Campaign c;
    ASSERT_EQ(enroll_trek(c.world, c.time, c.profile), StateStatus::ok);
    const auto prior = Persistence::capture(c.world, c.random);
    WorldState copied{c.world};
    const std::array updates{Effect{actor, SetProperty{fixed, thermal(250)}}};
    ASSERT_EQ(c.apply(updates), StateStatus::ok);
    EXPECT_EQ(Persistence::capture(copied, c.random), prior);
    WorldState moved{std::move(copied)};
    EXPECT_EQ(Persistence::capture(moved, c.random), prior);
    EXPECT_FALSE(copied.typed_profile_active());
    const auto after = Persistence::capture(c.world, c.random);
    std::swap(c.world, moved);
    EXPECT_EQ(Persistence::capture(c.world, c.random), prior);
    EXPECT_EQ(Persistence::capture(moved, c.random), after);
    auto encoded = CampaignPersistence::serialize(CampaignPersistence::capture(moved, c.random, c.time));
    ASSERT_EQ(encoded.status, CampaignArchiveStatus::success);
    auto decoded = CampaignPersistence::deserialize_typed(encoded.bytes, c.profile);
    ASSERT_TRUE(decoded.snapshot);
    EXPECT_EQ(decoded.snapshot->campaign, after);
}

TEST(TypedState, BootstrapDomainScopeIsLocalWhileApplyScopesAffectedEntities) {
    const auto validate = +[](const DomainValidation& check) {
        if (check.phase == ValidationPhase::apply) {
            return check.transaction && check.scope.size() == 2 && check.before.entity(actor) &&
                check.before.entity(second) && check.after.entity(actor) && check.after.entity(second) &&
                !check.after.entity(unregistered);
        }
        if (check.transaction || check.scope.size() != 1) return false;
        const auto id = check.scope.front();
        const auto other = id == actor ? second : actor;
        return check.after.entity(id) && !check.before.entity(id) && !check.after.entity(other) &&
            check.after.property(id, charge).status == ReadStatus::present &&
            check.after.property(other, charge).status == ReadStatus::entity_not_found;
    };
    Campaign campaign;
    campaign.profile = trek_profile(validate);
    ASSERT_EQ(enroll_trek(campaign.world, campaign.time, campaign.profile), StateStatus::ok);
    const std::array effects{Effect{second, SetProperty{fixed, thermal(1)}}};
    ASSERT_EQ(campaign.apply(effects), StateStatus::ok);
    const auto bytes = campaign.save();
    WorldState restored;
    RandomStreams rng{0};
    Timeline time;
    EXPECT_EQ(CampaignPersistence::load_typed(bytes, restored, rng, time, campaign.profile),
              CampaignArchiveStatus::success);
}

TEST(TypedState, ToolRepairUsesAnIndependentDomainPolicy) {
    constexpr auto tool = TypeId{"tool"};
    constexpr auto material = PropertyId{"material"};
    constexpr auto condition = PropertyId{"state"};
    constexpr auto broken = EnumId{"broken"};
    constexpr auto usable = EnumId{"usable"};
    const auto validate = +[](const DomainValidation& check) {
        if (check.phase != ValidationPhase::apply) return true;
        const auto current = check.after.property(actor, PropertyId{"state"});
        if (std::get<EnumId>(std::get<ScalarValue>(*current.value)) == EnumId{"broken"}) return true;
        return read_amount(check.before.property(actor, PropertyId{"material"})) > 0 &&
               read_amount(check.after.property(actor, PropertyId{"material"})) + 1 ==
               read_amount(check.before.property(actor, PropertyId{"material"}));
    };
    const std::array symbols{broken, usable};
    const std::array properties{
        PropertySpec{material, ScalarSpec{UnsignedSpec{UnsignedInteger{0U}, UnsignedInteger{50U}, energy}},
                     Presence::required, Mutability::effect_mutable},
        PropertySpec{condition, ScalarSpec{EnumSpec{symbols}}, Presence::required, Mutability::effect_mutable},
    };
    const std::array types{TypeSpec{tool, properties}};
    auto registry = SchemaRegistry::build({NamespaceId{"test.nimroel_i2"}, 1, types, {}});
    ASSERT_TRUE(registry.registry);
    const Profile profile{{3}, *registry.registry, 55, 1, validate};
    WorldState world;
    RandomStreams rng{5};
    Timeline time;
    ASSERT_EQ(world.create_entity(), actor);
    const std::array values{InitialProperty{material, amount(2)}, InitialProperty{condition, scalar(broken)}};
    const std::array enrolled{EntityEnrollment{actor, tool, Lifecycle::active, values}};
    ASSERT_EQ(TypedState::activate(world, time, profile, enrolled), StateStatus::ok);
    const std::array only_status{Effect{actor, SetProperty{condition, scalar(usable)}}};
    EXPECT_EQ(TypedState::apply(world, transaction(world, profile, only_status)).status, StateStatus::domain_rejected);
    const std::array repair{Effect{actor, AdjustProperty{material, 1, true}}, only_status.front()};
    ASSERT_EQ(TypedState::apply(world, transaction(world, profile, repair)).status, StateStatus::ok);
    const std::array excessive{Effect{actor, SetProperty{material, amount(51)}}};
    EXPECT_EQ(TypedState::apply(world, transaction(world, profile, excessive)).status, StateStatus::invalid_property);
    const auto bytes = CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time));
    WorldState restored;
    RandomStreams restored_rng{0};
    Timeline restored_time;
    ASSERT_EQ(CampaignPersistence::load_typed(bytes.bytes, restored, restored_rng, restored_time, profile),
              CampaignArchiveStatus::success);
    EXPECT_EQ(read_amount(TypedState::property(restored, actor, material)), 1U);
}

void replace_crc(std::span<std::uint8_t> bytes) {
    std::uint32_t crc = 0xffffffffU;
    for (const auto byte : bytes.first(bytes.size() - 4)) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ ((crc & 1U) ? 0x82f63b78U : 0U);
    }
    crc ^= 0xffffffffU;
    for (auto& byte : bytes.last(4)) {
        byte = static_cast<std::uint8_t>(crc);
        crc >>= 8;
    }
}

TEST(TypedPersistence, IndependentGoldenAndExactSchemaMatch) {
    const auto profile = golden_profile();
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    ASSERT_TRUE(build_golden(world, rng, time, profile));
    const auto start = CampaignPersistence::capture(world, rng, time);
    const auto archive = CampaignPersistence::serialize(start);
    ASSERT_EQ(archive.status, CampaignArchiveStatus::success);
    EXPECT_TRUE(std::ranges::equal(archive.bytes, golden_v4));
    const auto inner = std::span<const std::uint8_t>{archive.bytes}.subspan(44, archive.bytes.size() - 48);
    EXPECT_EQ(Persistence::deserialize(inner).status, PersistenceStatus::unsupported_version);
    auto decoded = Persistence::deserialize_typed(inner, profile);
    ASSERT_TRUE(decoded.snapshot);
    EXPECT_EQ(*decoded.snapshot, start.campaign);
    EXPECT_EQ(CampaignPersistence::deserialize(archive.bytes).status, CampaignArchiveStatus::unsupported_version);
    EXPECT_EQ(CampaignPersistence::deserialize_typed(archive.bytes, golden_profile(2)).status,
              CampaignArchiveStatus::profile_incompatible);
    auto altered = archive.bytes;
    constexpr std::string_view name = "test.golden";
    const auto position = std::search(altered.begin(), altered.end(), name.begin(), name.end());
    ASSERT_NE(position, altered.end());
    *position = 'w';
    // Leave the existing FNV bytes in place, repair both CRCs, then demand exact comparison.
    replace_crc(std::span{altered}.subspan(44, altered.size() - 48));
    replace_crc(altered);
    EXPECT_EQ(CampaignPersistence::load_typed(altered, world, rng, time, profile),
              CampaignArchiveStatus::profile_incompatible);
    EXPECT_EQ(CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time)).bytes, archive.bytes);
}

TEST(TypedPersistence, MalformedTransactionsAndSavesNeverReplaceDestination) {
    const auto profile = golden_profile();
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    ASSERT_TRUE(build_golden(world, rng, time, profile));
    const auto original = CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time)).bytes;
    auto bad = original;
    bad[22] ^= 1;
    EXPECT_EQ(CampaignPersistence::load_typed(bad, world, rng, time, profile), CampaignArchiveStatus::checksum_mismatch);
    bad = original;
    bad[8] = 3;
    EXPECT_EQ(CampaignPersistence::load_typed(bad, world, rng, time, profile), CampaignArchiveStatus::unsupported_version);
    EXPECT_EQ(CampaignPersistence::load_typed(std::span{original}.first(original.size() - 1), world, rng, time, profile),
              CampaignArchiveStatus::invalid_size);
    bad = original;
    bad[bad.size() - 9] = 2; // bool encoding, before the two CRCs
    replace_crc(std::span{bad}.subspan(44, bad.size() - 48));
    replace_crc(bad);
    EXPECT_EQ(CampaignPersistence::load_typed(bad, world, rng, time, profile), CampaignArchiveStatus::core_rejected);
    auto wrong = profile;
    ++wrong.campaign[0];
    EXPECT_EQ(CampaignPersistence::load_typed(original, world, rng, time, wrong), CampaignArchiveStatus::profile_incompatible);
    wrong = profile;
    ++wrong.validator_version;
    EXPECT_EQ(CampaignPersistence::load_typed(original, world, rng, time, wrong), CampaignArchiveStatus::profile_incompatible);
    EXPECT_EQ(CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time)).bytes, original);

    WorldState fresh;
    const auto rejects_restore = +[](const DomainValidation& view) { return view.phase != ValidationPhase::restore; };
    const auto restricted = golden_profile(1, rejects_restore);
    EXPECT_EQ(CampaignPersistence::load_typed(original, fresh, rng, time, restricted), CampaignArchiveStatus::core_rejected);
    EXPECT_FALSE(fresh.typed_profile_active());
    ASSERT_EQ(CampaignPersistence::load_typed(original, fresh, rng, time, profile), CampaignArchiveStatus::success);
    EXPECT_EQ(time.now(), 42U);
}

TEST(TypedHistory, RejectionPreservesRootAndLegacyRestoreCannotLaunderProjection) {
    Campaign typed;
    ASSERT_EQ(enroll_trek(typed.world, typed.time, typed.profile), StateStatus::ok);
    const auto original = typed.save();
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = std::filesystem::temp_directory_path() / ("corerpg-typed-history-" + std::to_string(unique));
    const HistoryCampaignId id{1};
    HistoryArchive history;
    EXPECT_EQ(HistoryPersistence::migrate(root, id, typed.world, typed.random, typed.time, history),
              HistoryStatus::unsupported_version);
    EXPECT_FALSE(std::filesystem::exists(root));
    WorldState archived;
    RandomStreams rng{0};
    Timeline time;
    ASSERT_EQ(archived.create_entity(), actor);
    ASSERT_EQ(archived.create_entity(), second);
    ASSERT_EQ(time.advance(archived, rng, 10).status, TimelineStatus::completed);
    ASSERT_EQ(HistoryPersistence::migrate(root, id, archived, rng, time, history), HistoryStatus::success);
    const auto read_root = [&] {
        std::ifstream file(root / "CURRENT", std::ios::binary);
        return std::string{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
    };
    const auto before = read_root();
    ASSERT_FALSE(before.empty());
    const std::array selection{HistorySelection{actor, 0, 5}};
    EXPECT_EQ(HistoryPersistence::validate_active(history,
        CampaignPersistence::capture(typed.world, typed.random, typed.time)), HistoryStatus::unsupported_version);
    EXPECT_EQ(HistoryPersistence::publish(history, typed.world, typed.random, typed.time), HistoryStatus::unsupported_version);
    EXPECT_EQ(HistoryPersistence::consolidate(history, typed.world, typed.random, typed.time, selection, 5),
              HistoryStatus::unsupported_version);
    EXPECT_EQ(HistoryPersistence::recover(root, history, typed.world, typed.random, typed.time),
              HistoryStatus::unsupported_version);
    EXPECT_EQ(read_root(), before);
    EXPECT_EQ(typed.save(), original);
    EXPECT_EQ(TypedState::activate(archived, time, typed.profile, {}), StateStatus::ineligible_world);
    ASSERT_EQ(HistoryPersistence::consolidate(history, archived, rng, time, selection, 5), HistoryStatus::success);

    WorldState restored;
    ASSERT_EQ(HistoryPersistence::recover(root, history, restored, rng, time), HistoryStatus::success);
    EXPECT_EQ(history.locate(actor, restored.entity_count()), HistoryLocation::archived);
    EXPECT_EQ(TypedState::activate(restored, time, typed.profile, {}), StateStatus::ineligible_world);
    EXPECT_EQ(CampaignPersistence::load_typed(original, restored, rng, time, typed.profile),
              CampaignArchiveStatus::profile_incompatible);
    const auto projection = CampaignPersistence::serialize(CampaignPersistence::capture(restored, rng, time));
    WorldState unmarked;
    ASSERT_EQ(CampaignPersistence::load(projection.bytes, unmarked, rng, time), CampaignArchiveStatus::success);
    EXPECT_EQ(TypedState::activate(unmarked, time, typed.profile, {}), StateStatus::ineligible_world);
}

TEST(TypedHistory, UncertainPublicationBlocksActivationAcrossWorldReplacements) {
    const auto profile = golden_profile();
    const auto seed = [](WorldState& world, RandomStreams& rng, Timeline& time) {
        EXPECT_EQ(world.create_entity(), actor);
        EXPECT_EQ(world.create_entity(), second);
        EXPECT_EQ(time.advance(world, rng, 10).status, TimelineStatus::completed);
    };
    const auto name = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto typed_save = std::span<const std::uint8_t>{golden_v4};
    const std::array faults{HistoryFault::after_publish, HistoryFault::publish_io_after_replace};

    for (const auto fault : faults) {
        for (const std::string_view operation : {"migrate", "publish", "consolidate"}) {
            SCOPED_TRACE(operation);
            SCOPED_TRACE(static_cast<int>(fault));
            const auto path = std::filesystem::temp_directory_path() /
                ("corerpg-uncertain-" + name + "-" + std::string(operation) + "-" +
                 std::to_string(static_cast<int>(fault)));
            WorldState world;
            RandomStreams rng{42};
            Timeline time;
            seed(world, rng, time);
            HistoryArchive history;
            if (operation != "migrate") {
                // The separate input to publish/consolidate starts without a mark.
                auto initial = world;
                ASSERT_EQ(HistoryPersistence::migrate(path, {1}, initial, rng, time, history),
                          HistoryStatus::success);
            }
            const auto previous = history.generation();
            const auto checkpoint = CampaignPersistence::capture(world, rng, time);
            const auto before = CampaignPersistence::serialize(checkpoint).bytes;
            HistoryStatus result;
            if (operation == "migrate") {
                result = HistoryPersistence::migrate(path, {1}, world, rng, time, history, {}, {}, fault);
            } else if (operation == "publish") {
                result = HistoryPersistence::publish(history, world, rng, time, {}, fault);
            } else {
                const std::array chosen{HistorySelection{actor, 0, 5}};
                result = HistoryPersistence::consolidate(history, world, rng, time, chosen, 5, nullptr, {}, fault);
            }
            ASSERT_EQ(result, fault == HistoryFault::after_publish
                              ? HistoryStatus::injected_failure : HistoryStatus::io_error);
            EXPECT_EQ(history.generation(), previous);
            EXPECT_EQ(CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time)).bytes, before);
            EXPECT_TRUE(std::filesystem::exists(path / "CURRENT"));

            const auto blocked = [&](WorldState& attempt) {
                EXPECT_EQ(TypedState::activate(attempt, time, profile, {}), StateStatus::ineligible_world);
                EXPECT_EQ(CampaignPersistence::load_typed(typed_save, attempt, rng, time, profile),
                          CampaignArchiveStatus::profile_incompatible);
            };
            blocked(world);
            WorldState copied{world};
            blocked(copied);
            WorldState moved{std::move(copied)};
            blocked(moved);
            copied = world;
            blocked(copied);
            WorldState assigned;
            assigned = std::move(moved);
            blocked(assigned);
            WorldState swapped;
            std::swap(swapped, assigned);
            blocked(swapped);
            EXPECT_EQ(CampaignPersistence::restore(checkpoint, swapped, rng, time), CampaignArchiveStatus::success);
            blocked(swapped);
            WorldState restored;
            EXPECT_EQ(CampaignPersistence::load(before, restored, rng, time), CampaignArchiveStatus::success);
            blocked(restored);

            EXPECT_EQ(HistoryPersistence::recover(path, history, world, rng, time, nullptr, {}, HistoryFault::read),
                      HistoryStatus::injected_failure);
            blocked(world);
            ASSERT_EQ(HistoryPersistence::recover(path, history, world, rng, time), HistoryStatus::success);
            EXPECT_EQ(history.generation(), previous + 1U);
            EXPECT_EQ(history.locate(actor, world.entity_count()), operation == "consolidate"
                ? HistoryLocation::archived : HistoryLocation::resident);
            blocked(world);
        }
    }
}

TEST(TypedHistory, AConfirmedPrepublicationFailureDoesNotMarkAnUnpublishedWorld) {
    const auto name = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto path = std::filesystem::temp_directory_path() / ("corerpg-unpublished-" + name);
    WorldState world;
    RandomStreams rng{42};
    Timeline time;
    HistoryArchive history;
    ASSERT_EQ(world.create_entity(), actor);
    ASSERT_EQ(HistoryPersistence::migrate(path, {1}, world, rng, time, history, {}, {},
                                         HistoryFault::before_publish), HistoryStatus::injected_failure);
    EXPECT_FALSE(std::filesystem::exists(path / "CURRENT"));
    EXPECT_EQ(TypedState::activate(world, time, golden_profile(), {}), StateStatus::ok);
}

TEST(TypedHistory, VersionGuardsRejectRehashedCheckpointAndSegment) {
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path() / ("corerpg-typed-history-wire-" + std::to_string(unique));
    WorldState world;
    Timeline time;
    RandomStreams rng{0};
    ASSERT_EQ(world.create_entity(), actor);
    ASSERT_EQ(world.create_entity(), second);
    ASSERT_EQ(time.advance(world, rng, 10).status, TimelineStatus::completed);
    HistoryArchive archive;
    ASSERT_EQ(HistoryPersistence::migrate(path, {1}, world, rng, time, archive), HistoryStatus::success);
    const std::array chosen{HistorySelection{actor, 0, 5}};
    ASSERT_EQ(HistoryPersistence::consolidate(archive, world, rng, time, chosen, 5), HistoryStatus::success);
    const auto before = CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time)).bytes;

    const auto read_bytes = [](const auto& file) {
        std::ifstream input(file, std::ios::binary);
        return std::vector<std::uint8_t>{std::istreambuf_iterator<char>{input}, {}};
    };
    const auto write_bytes = [](const auto& file, std::span<const std::uint8_t> bytes) {
        std::ofstream output(file, std::ios::binary | std::ios::trunc);
        output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        output.close();
        return static_cast<bool>(output);
    };
    const auto object = [&](const HistoryHash& hash) {
        constexpr auto digits = "0123456789abcdef";
        std::string name;
        for (const auto byte : hash) {
            name += digits[byte >> 4];
            name += digits[byte & 15];
        }
        return path / (name + ".obj");
    };
    const auto put_u64 = [](std::span<std::uint8_t> bytes, std::uint64_t n) {
        for (auto& byte : bytes.first(8)) {
            byte = static_cast<std::uint8_t>(n);
            n >>= 8;
        }
    };

    const auto pointer_path = path / "CURRENT";
    const auto pointer = read_bytes(pointer_path);
    ASSERT_EQ(pointer.size(), 52U);
    HistoryHash root{};
    std::copy_n(pointer.begin() + 20, root.size(), root.begin());
    const auto manifest = read_bytes(object(root));
    ASSERT_GE(manifest.size(), 196U);

    const auto try_restore = [&](std::vector<std::uint8_t> changed) {
        const auto hash = HistoryPersistence::hash(changed);
        ASSERT_TRUE(write_bytes(object(hash), changed));
        auto new_pointer = pointer;
        std::copy(hash.begin(), hash.end(), new_pointer.begin() + 20);
        ASSERT_TRUE(write_bytes(pointer_path, new_pointer));
        EXPECT_EQ(HistoryPersistence::recover(path, archive, world, rng, time), HistoryStatus::unsupported_version);
        EXPECT_EQ(read_bytes(pointer_path), new_pointer);
        EXPECT_EQ(CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time)).bytes, before);
        EXPECT_EQ(archive.locate(actor, world.entity_count()), HistoryLocation::archived);
    };

    const auto try_checkpoint = [&](std::span<const std::uint8_t> checkpoint) {
        const auto checkpoint_hash = HistoryPersistence::hash(checkpoint);
        ASSERT_TRUE(write_bytes(object(checkpoint_hash), checkpoint));
        auto typed_checkpoint = manifest;
        std::copy(checkpoint_hash.begin(), checkpoint_hash.end(), typed_checkpoint.begin() + 68);
        put_u64(std::span{typed_checkpoint}.subspan(100), checkpoint.size());
        try_restore(std::move(typed_checkpoint));
    };
    try_checkpoint(golden_v4);

    auto legacy = CampaignPersistence::capture(world, rng, time);
    auto extended = CampaignPersistence::extended_copy(legacy, {});
    ASSERT_EQ(extended.status, CampaignArchiveStatus::success);
    auto lifecycle = CampaignPersistence::lifecycle_copy(*extended.snapshot);
    ASSERT_EQ(lifecycle.status, CampaignArchiveStatus::success);
    auto temporal = CampaignPersistence::temporal_copy(*lifecycle.snapshot);
    ASSERT_EQ(temporal.status, CampaignArchiveStatus::success);
    auto commitments = CampaignPersistence::commitment_copy(*temporal.snapshot);
    ASSERT_EQ(commitments.status, CampaignArchiveStatus::success);
    for (const auto* snapshot : {&*lifecycle.snapshot, &*temporal.snapshot, &*commitments.snapshot}) {
        auto checkpoint = CampaignPersistence::serialize(*snapshot);
        ASSERT_EQ(checkpoint.status, CampaignArchiveStatus::success);
        try_checkpoint(checkpoint.bytes);

        // Authenticate the modified object in History, but invalidate its CRC.
        // Unsupported format must win before the campaign decoder checks the CRC.
        checkpoint.bytes.back() ^= 1U;
        ASSERT_EQ(CampaignPersistence::deserialize(checkpoint.bytes).status,
                  CampaignArchiveStatus::checksum_mismatch);
        try_checkpoint(checkpoint.bytes);
    }

    auto segment = read_bytes(object(archive.segments().front().hash));
    ASSERT_GT(segment.size(), 124U);
    segment.resize(124);
    const auto inner = std::span{golden_v4}.subspan(44, golden_v4.size() - 48);
    put_u64(std::span{segment}.subspan(116), inner.size());
    segment.insert(segment.end(), inner.begin(), inner.end());
    const auto segment_hash = HistoryPersistence::hash(segment);
    ASSERT_TRUE(write_bytes(object(segment_hash), segment));
    auto typed_segment = manifest;
    put_u64(std::span{typed_segment}.subspan(124), segment.size());
    std::copy(segment_hash.begin(), segment_hash.end(), typed_segment.begin() + 164);
    try_restore(std::move(typed_segment));
}
} // namespace
