#include "fixtures/procedural_admission_fixture.hpp"

#include <corerpg/history.hpp>
#include <corerpg/inspector.hpp>

#include <gtest/gtest.h>

#include <limits>
#include <string>

namespace {
using namespace admission_fixture;

std::string digest(std::span<const std::uint8_t> bytes) {
    const auto hash = HistoryPersistence::hash(bytes);
    constexpr std::string_view hex = "0123456789abcdef";
    std::string result;
    for (const auto byte : hash) {
        result.push_back(hex[byte >> 4U]);
        result.push_back(hex[byte & 15U]);
    }
    return result;
}

void patch(std::span<std::uint8_t> bytes, std::size_t offset, std::uint64_t value, unsigned width) {
    for (unsigned i = 0; i < width; ++i) bytes[offset + i] = static_cast<std::uint8_t>(value >> (i * 8U));
}

void fix_crc(std::span<std::uint8_t> bytes) {
    std::uint32_t crc = 0xffffffffU;
    for (const auto byte : bytes.first(bytes.size() - 4)) {
        crc ^= byte;
        for (unsigned bit = 0; bit < 8; ++bit) crc = (crc >> 1U) ^ ((crc & 1U) ? 0x82f63b78U : 0U);
    }
    patch(bytes, bytes.size() - 4, crc ^ 0xffffffffU, 4);
}

TEST(ProceduralAdmission, MatchesIndependentOriginStateSaveAndEnvelopeGolden) {
    Fixture run;
    const auto result = run.bootstrap();
    ASSERT_EQ(result.status, StateStatus::ok);
    EXPECT_EQ(result.revision_after, 6U);
    ASSERT_EQ(result.admitted().size(), 2U);
    EXPECT_EQ(result.admitted()[0].entity, person_id);
    EXPECT_EQ(result.admitted()[1].entity, site_id);
    ASSERT_NE(run.world.definition_of(person_id), nullptr);
    EXPECT_EQ(*run.world.definition_of(person_id), run.resident);
    EXPECT_EQ(run.world.container_of(person_id).container, site_id);
    const auto person = TypedState::origin(run.world, run.person);
    const auto site = TypedState::origin(run.world, site_id);
    ASSERT_TRUE(person);
    ASSERT_TRUE(site);
    EXPECT_EQ(person->identity.entity, person_id);
    EXPECT_EQ(person->identity.recipe, run.person_recipe);
    EXPECT_EQ(person->payload.size(), 183U);
    EXPECT_EQ(digest(person->payload), "9913e54f1876ccc8b21e929e62277132862887cfada219e2730823191a0f91b8");
    EXPECT_EQ(site->payload.size(), 60U);
    EXPECT_EQ(digest(site->payload), "4158a5e23f73534e39e41da8f993038916368e2cd68b294e55e1ddb4e9135f1b");
    const auto envelope = run.save();
    ASSERT_EQ(envelope.status, CampaignArchiveStatus::success);
    ASSERT_EQ(envelope.bytes.size(), 1065U);
    EXPECT_EQ(digest(envelope.bytes), "673afabdb98ea097b19dd8b0895021fa20c4e910a7fe891e3411c443bae78acf");
    const auto save = std::span{envelope.bytes}.subspan(44, 1017);
    EXPECT_EQ(digest(save), "defca1555d30671871d271ec53f62292a427c9bc566418607c92717c0404a04f");
    EXPECT_EQ(digest(save.subspan(187, 217)), "59db1de0d8eb633898685841d9990083142b6ffe1b302eb266e66761c39b24a7");
    EXPECT_EQ(digest(save.subspan(235, 116)), "37bf2b7bcea7bdcc4e49dfef6ff2809c3964e988cec1925ada630c5470dd130e");
    EXPECT_EQ(run.profile.schema.fingerprint(), 4992755944529447187ULL);
    EXPECT_EQ(digest(save.subspan(404, 609)), "38969e791aa7ca6253116ae230361c60471f319d5b2a6898e996ca05865af484");
    EXPECT_EQ(Persistence::deserialize(save).status, PersistenceStatus::unsupported_version);
    EXPECT_EQ(CampaignPersistence::deserialize(envelope.bytes).status, CampaignArchiveStatus::unsupported_version);
    EXPECT_TRUE(Inspector{run.world}.diagnose().valid());
}

TEST(ProceduralAdmission, AddsReverseDependenciesBeforeTheNextPropertyTransaction) {
    Fixture indexed, full;
    for (auto* run : {&indexed, &full}) {
        const std::array properties{
            PropertySpec{enabled, ScalarSpec{BooleanSpec{}}, Presence::required, Mutability::effect_mutable},
            PropertySpec{home, ScalarSpec{ReferenceSpec{site_type}}, Presence::required},
        };
        const std::array types{TypeSpec{person_type, properties}, TypeSpec{site_type, {}}};
        run->profile.schema = *SchemaRegistry::build({NamespaceId{"test.pack"}, 1, types, {}}).registry;
        run->profile.dependency_projection = DependencyProjection{1, {{person_type, home}}, run == &indexed};
        ASSERT_EQ(run->bootstrap().status, StateStatus::ok);
    }
    const auto new_key = *ProceduralKey::parse("test.pack", "region/a", "person", "npc/0002");
    const std::array actor_only{site_id};
    for (auto* run : {&indexed, &full}) {
        auto addition = run->batch[0];
        const AdmissionCandidate fresh{new_key, addition.recipe, addition.kind, addition.definition,
            addition.type, addition.lifecycle, addition.properties, {}, {}};
        const auto admitted = TypedState::admit(run->world,
            run->request({&fresh, 1}, site_id, actor_only), run->trusted());
        ASSERT_EQ(admitted.status, StateStatus::ok);
        ASSERT_EQ(admitted.admitted().size(), 1U);
        EXPECT_EQ(admitted.admitted().front().entity, EntityId{3});
    }
    ASSERT_EQ(indexed.save().bytes, full.save().bytes);
    const std::array<EntityTarget, 2> participants{site_id, person_id};
    const std::array edit{CompositeEffect{EditEntity{person_id,
        CompositeProperty{enabled, CompositeScalar{ScalarValue{BooleanValue{false}}}}}}};
    const std::array read_new{EntityId{3}};
    for (auto* run : {&indexed, &full}) {
        const auto before = run->save().bytes;
        CompositeTransaction tx{1, campaign, 21, 15, site_id, 7, 9, run->world.revision(),
                               12, participants, {}, edit};
        EXPECT_EQ(TypedState::apply(run->world, tx).status, StateStatus::invalid_scope);
        EXPECT_EQ(run->save().bytes, before);
        tx.read_dependencies = read_new;
        EXPECT_EQ(TypedState::apply(run->world, tx).status, StateStatus::ok);
    }
    EXPECT_EQ(indexed.save().bytes, full.save().bytes);
}

TEST(ProceduralAdmission, PreservesOriginsAcrossMovesDeathAndRestoreAndRejectsStale) {
    Fixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    ASSERT_EQ(TypedState::activate_and_admit(run.world, run.timeline, run.profile, run.request(run.batch),
        run.trusted()).status, StateStatus::profile_conflict);
    const std::array<EntityTarget, 2> participants{site_id, person_id};
    const std::array<CompositeEffect, 2> moves{
        SetContainment{person_id, std::nullopt},
        EditEntity{person_id, TransitionLifecycle{Lifecycle::deceased}},
    };
    const auto revision = run.world.revision();
    ASSERT_EQ(TypedState::apply(run.world, CompositeTransaction{1, campaign, 1, 1, site_id, 7, 1, revision,
        1, participants, {}, moves}).status, StateStatus::ok);
    EXPECT_FALSE(run.world.container_of(person_id).container.is_valid());
    ASSERT_TRUE(TypedState::entity(run.world, person_id));
    EXPECT_EQ(TypedState::entity(run.world, person_id)->lifecycle, Lifecycle::deceased);
    const std::array scope{site_id};
    auto retry = run.request(run.batch, site_id, scope);
    const auto unchanged = run.save().bytes;
    const auto accepted = TypedState::admit(run.world, retry, run.trusted());
    ASSERT_EQ(accepted.status, StateStatus::ok);
    EXPECT_EQ(accepted.admitted()[0].entity, person_id);
    EXPECT_EQ(accepted.revision_before, accepted.revision_after);
    EXPECT_EQ(run.save().bytes, unchanged);
    retry.expected_revision = revision;
    EXPECT_EQ(TypedState::admit(run.world, retry, run.trusted()).status, StateStatus::stale_revision);

    Fixture restored;
    ASSERT_EQ(CampaignPersistence::load_typed(unchanged, restored.world, restored.rng, restored.timeline,
        restored.profile, restored.trusted()), CampaignArchiveStatus::success);
    EXPECT_EQ(restored.save().bytes, unchanged);
    retry = restored.request(restored.batch, site_id, scope);
    EXPECT_EQ(TypedState::admit(restored.world, retry, restored.trusted()).status, StateStatus::ok);
    EXPECT_EQ(restored.save().bytes, unchanged);
    const std::array dead_scope{person_id};
    EXPECT_EQ(TypedState::admit(restored.world, restored.request(restored.batch, person_id, dead_scope),
        restored.trusted()).status, StateStatus::invalid_entity);
}

TEST(ProceduralAdmission, CanonicalizesPermutationsAndRollsBackConflictsAndCallbackFailures) {
    Fixture first;
    Fixture second;
    const std::array reversed{second.batch[1], second.batch[0]};
    ASSERT_EQ(first.bootstrap().status, StateStatus::ok);
    ASSERT_EQ(TypedState::activate_and_admit(second.world, second.timeline, second.profile, second.request(reversed),
        second.trusted()).status, StateStatus::ok);
    EXPECT_EQ(first.save().bytes, second.save().bytes);
    EXPECT_EQ(first.world.revision(), second.world.revision());

    static_cast<void>(first.rng.stream(3).next());
    const auto before = first.save().bytes;
    const auto fresh_key = *ProceduralKey::parse("test.pack", "region/b", "site", "site/1");
    const AdmissionCandidate fresh{fresh_key, first.site_recipe, OriginKind::authored, first.outpost,
                                   site_type, Lifecycle::active, {}, {}, {}};
    auto conflict = first.batch[1];
    conflict.kind = OriginKind::procedural;
    const std::array conflicting{fresh, conflict};
    const std::array scope{person_id};
    auto tx = first.request(conflicting, person_id, scope);
    tx.authority = 6;
    auto denied = TypedState::admit(first.world, tx, first.trusted());
    EXPECT_EQ(denied.status, StateStatus::domain_rejected);
    EXPECT_TRUE(denied.admitted().empty());
    tx.authority = 7;
    EXPECT_EQ(TypedState::admit(first.world, tx, first.trusted()).status, StateStatus::origin_conflict);
    EXPECT_EQ(first.save().bytes, before);

    const std::array mixed{fresh, first.batch[1]};
    tx = first.request(mixed, person_id, scope);
    for (const auto& [invalid_authority, expected] : std::array{
            std::pair{98U, StateStatus::domain_exception}, std::pair{99U, StateStatus::allocation_failure}}) {
        tx.authority = invalid_authority;
        EXPECT_EQ(TypedState::admit(first.world, tx, first.trusted()).status, expected);
        EXPECT_EQ(first.save().bytes, before);
    }
    tx.authority = 7;
    const auto added = TypedState::admit(first.world, tx, first.trusted());
    ASSERT_EQ(added.status, StateStatus::ok);
    EXPECT_EQ(added.admitted()[0].entity, site_id);
    EXPECT_EQ(added.admitted()[1].entity, EntityId{3});
    EXPECT_EQ(first.world.revision(), 8U);
    EXPECT_EQ(first.timeline.now(), 0U);
}

TEST(ProceduralAdmission, KeepsOriginKeyAndEntityOrderAcrossInterleavedAdmissions) {
    Fixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    const auto middle = *ProceduralKey::parse("test.pack", "region/a", "site", "site/0");
    const auto first = *ProceduralKey::parse("test.pack", "region/0", "site", "first");
    const auto last = *ProceduralKey::parse("test.pack", "region/z", "site", "last");
    const std::array scope{site_id};
    const auto candidate = [&](const ProceduralKey& key) {
        return AdmissionCandidate{key, run.site_recipe, OriginKind::procedural, run.outpost,
                                  site_type, Lifecycle::active, {}, {}, {}};
    };
    const std::array fresh{candidate(last), candidate(first), candidate(middle)};
    ASSERT_EQ(TypedState::admit(run.world, run.request(fresh, site_id, scope), run.trusted()).status,
              StateStatus::ok);

    Fixture restored;
    const auto saved = run.save();
    ASSERT_EQ(saved.status, CampaignArchiveStatus::success);
    ASSERT_EQ(CampaignPersistence::load_typed(saved.bytes, restored.world, restored.rng, restored.timeline,
        restored.profile, restored.trusted()), CampaignArchiveStatus::success);
    EXPECT_EQ(restored.save().bytes, saved.bytes);
    const std::array<const ProceduralKey*, 5> key_order{&run.person, &run.site, &first, &middle, &last};
    for (std::size_t i = 0; i < key_order.size(); ++i) {
        const EntityId id{i + 1};
        const auto by_key = TypedState::origin(run.world, *key_order[i]);
        const auto by_id = TypedState::origin(run.world, id);
        const auto restored_origin = TypedState::origin(restored.world, id);
        ASSERT_TRUE(by_key && by_id && restored_origin);
        EXPECT_EQ(by_key->identity.entity, id);
        EXPECT_EQ(by_id->identity.key, *key_order[i]);
        EXPECT_EQ(restored_origin->identity.key, by_id->identity.key);
    }

    auto retry = run.request(fresh, site_id, scope);
    const auto result = TypedState::admit(run.world, retry, run.trusted());
    ASSERT_EQ(result.status, StateStatus::ok);
    EXPECT_EQ(result.revision_after, result.revision_before);
    EXPECT_EQ(run.save().bytes, saved.bytes);
}

TEST(ProceduralAdmission, ExistingEnrollmentCannotMaskMissingRequiredPropertyOnAppend) {
    Fixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    const auto key = *ProceduralKey::parse("test.pack", "region/a", "person", "npc/0002");
    const std::array scope{site_id};
    const std::array incomplete{AdmissionCandidate{key, run.person_recipe, OriginKind::procedural, run.resident,
                                                   person_type, Lifecycle::active, {}, {}, {}}};
    const auto before = run.save().bytes;
    EXPECT_EQ(TypedState::admit(run.world, run.request(incomplete, site_id, scope), run.trusted()).status,
              StateStatus::missing_property);
    EXPECT_FALSE(TypedState::origin(run.world, key));
    EXPECT_EQ(run.save().bytes, before);
}

TEST(ProceduralAdmission, RejectsInvalidReferencesScopesCyclesAndDuplicateKeys) {
    Fixture run;
    auto a = run.batch[0];
    auto b = run.batch[1];
    b.container = &run.person;
    const std::array cycle{a, b};
    const auto initial = run.save().bytes;
    const auto boot = [&](std::span<const AdmissionCandidate> batch) {
        return TypedState::activate_and_admit(run.world, run.timeline, run.profile, run.request(batch), run.trusted());
    };
    EXPECT_EQ(boot(cycle).status, StateStatus::invalid_structure);
    const std::array duplicate{b, b};
    EXPECT_EQ(boot(duplicate).status, StateStatus::noncanonical);
    a.container = EntityId{2};
    const std::array numeric_alias{a, run.batch[1]};
    EXPECT_EQ(boot(numeric_alias).status, StateStatus::invalid_entity);
    EXPECT_EQ(run.save().bytes, initial);
    EXPECT_EQ(run.world.entity_count(), 0U);
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    const std::array scope{person_id};
    const std::array outside{run.batch[0]};
    const auto bytes = run.save().bytes;
    EXPECT_EQ(TypedState::admit(run.world, run.request(outside, person_id, scope), run.trusted()).status,
              StateStatus::invalid_scope);
    const std::array reads{site_id};
    EXPECT_EQ(TypedState::admit(run.world, run.request(outside, person_id, scope, reads), run.trusted()).status,
              StateStatus::ok);
    EXPECT_EQ(run.save().bytes, bytes);
}

TEST(ProceduralAdmission, EnforcesExactBudgetIncludingEnvelopeAndReservedStreams) {
    constexpr std::uint64_t save_size = 1017;
    constexpr std::uint64_t envelope_size = 1065;
    Fixture run;
    for (const auto limit : {save_size - 1, save_size, envelope_size - 1}) {
        run.profile.save_budget.limits.max_bytes = limit;
        EXPECT_EQ(run.bootstrap().status, StateStatus::limit_exceeded);
        EXPECT_EQ(run.world.entity_count(), 0U);
    }
    run.profile.save_budget.reserved_streams = 1;
    run.profile.save_budget.limits.max_bytes = envelope_size + 15;
    EXPECT_EQ(run.bootstrap().status, StateStatus::limit_exceeded);
    run.profile.save_budget.limits.max_bytes = envelope_size + 16;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    static_cast<void>(run.rng.stream(47).next());
    EXPECT_EQ(run.save(run.profile.save_budget.limits).bytes.size(), envelope_size + 16);
    const auto snapshot = Persistence::capture(run.world, run.rng);
    auto limits = run.profile.save_budget.limits;
    limits.max_bytes = save_size + 15;
    EXPECT_EQ(Persistence::serialize(snapshot, limits).status, PersistenceStatus::limit_exceeded);
    limits.max_bytes = save_size + 16;
    EXPECT_EQ(Persistence::serialize(snapshot, limits).bytes.size(), save_size + 16);
}

TEST(ProceduralAdmission, RestoreRecountsBudgetForTypedAndStructuralMutations) {
    constexpr PropertyId note{"note"};
    Fixture source;
    const std::array properties{
        PropertySpec{enabled, ScalarSpec{BooleanSpec{}}, Presence::required},
        PropertySpec{home, ScalarSpec{ReferenceSpec{site_type}}, Presence::required},
        PropertySpec{note, ScalarSpec{BooleanSpec{}}, Presence::optional, Mutability::effect_mutable},
    };
    const std::array types{TypeSpec{person_type, properties}, TypeSpec{site_type, {}}};
    const auto schema_result = SchemaRegistry::build({NamespaceId{"test.pack"}, 1, types, {}});
    ASSERT_TRUE(schema_result.registry);
    source.profile.schema = *schema_result.registry;
    ASSERT_EQ(source.bootstrap().status, StateStatus::ok);
    static_cast<void>(source.rng.stream(3).next());
    const auto saved = source.save().bytes;

    Fixture target;
    target.profile.schema = source.profile.schema;
    target.profile.save_budget.limits.max_bytes = saved.size() - 1;
    EXPECT_EQ(CampaignPersistence::load_typed(saved, target.world, target.rng, target.timeline, target.profile,
        target.trusted()), CampaignArchiveStatus::core_rejected);
    target.profile.save_budget.limits.max_bytes = saved.size();
    ASSERT_EQ(CampaignPersistence::load_typed(saved, target.world, target.rng, target.timeline, target.profile,
        target.trusted()), CampaignArchiveStatus::success);
    const std::array<EntityTarget, 2> scope{person_id, site_id};
    const std::array<CompositeEffect, 1> typed_change{
        EditEntity{person_id, CompositeProperty{note, CompositeScalar{ScalarValue{BooleanValue{true}}}}}
    };
    const std::array<CompositeEffect, 1> structural_change{
        ChangeRelation{person_id, RelationKind{1}, site_id, StructuralChange::add}
    };
    const auto apply = [&](std::span<const CompositeEffect> effects) {
        return TypedState::apply(target.world, CompositeTransaction{1, campaign, 1, 1, person_id, 7, 1,
            target.world.revision(), 1, scope, {}, effects}).status;
    };
    EXPECT_EQ(apply(typed_change), StateStatus::limit_exceeded);
    EXPECT_EQ(apply(structural_change), StateStatus::limit_exceeded);
    EXPECT_EQ(target.save().bytes, saved);
}

TEST(ProceduralAdmission, NumericEditsAndNewOriginsFitTheExactSizeAfterRestore) {
    constexpr PropertyId energy{"energy"}, notes{"notes"};
    Fixture source;
    const std::array fields{
        PropertySpec{enabled, ScalarSpec{BooleanSpec{}}, Presence::required},
        PropertySpec{energy, ScalarSpec{SignedSpec{SignedInteger{-10}, SignedInteger{10}, UnitId{"unit"}}},
                     Presence::optional, Mutability::effect_mutable},
        PropertySpec{home, ScalarSpec{ReferenceSpec{site_type}}, Presence::required},
        PropertySpec{notes, CollectionSpec{ScalarSpec{BooleanSpec{}}, 0, 3}, Presence::optional,
                     Mutability::effect_mutable},
    };
    const std::array types{TypeSpec{person_type, fields}, TypeSpec{site_type, {}}};
    const auto schema_result = SchemaRegistry::build({NamespaceId{"test.pack"}, 1, types, {}});
    ASSERT_TRUE(schema_result.registry);
    source.profile.schema = *schema_result.registry;
    ASSERT_EQ(source.bootstrap().status, StateStatus::ok);
    static_cast<void>(source.rng.stream(3).next());
    const auto original = source.save().bytes;
    const std::array list{CompositeScalar{ScalarValue{BooleanValue{false}}},
                          CompositeScalar{ScalarValue{BooleanValue{true}}}};
    const std::array set{
        CompositeEffect{EditEntity{person_id, CompositeProperty{energy,
            CompositeScalar{ScalarValue{SignedValue{SignedInteger{-1}, UnitId{"unit"}}}}}}},
        CompositeEffect{EditEntity{person_id, CompositeProperty{notes, std::span{list}}}},
    };
    const std::array shrink{CompositeEffect{EditEntity{person_id, CompositeProperty{notes, std::span{list}.first(0)}}}};
    const std::array unset{CompositeEffect{EditEntity{person_id, UnsetProperty{notes}}}};
    const std::array adjust{CompositeEffect{EditEntity{person_id, AdjustProperty{energy, 2, false}}}};
    const std::array<EntityTarget, 1> scope{person_id};
    const auto apply = [&](Fixture& run, std::span<const CompositeEffect> effects) {
        return TypedState::apply(run.world, CompositeTransaction{1, campaign, 1, 1, person_id, 7, 1,
            run.world.revision(), 1, scope, {}, effects}).status;
    };
    ASSERT_EQ(apply(source, set), StateStatus::ok);
    EXPECT_EQ(source.save().bytes.size(), original.size() + 19 + 17);
    ASSERT_EQ(apply(source, shrink), StateStatus::ok);
    EXPECT_EQ(source.save().bytes.size(), original.size() + 19 + 13);
    ASSERT_EQ(apply(source, unset), StateStatus::ok);
    EXPECT_EQ(source.save().bytes.size(), original.size() + 19);
    const auto intermediate = source.save().bytes;
    ASSERT_EQ(apply(source, adjust), StateStatus::ok);
    EXPECT_EQ(source.save().bytes.size(), intermediate.size());

    const auto key = *ProceduralKey::parse("test.pack", "region/b", "site", "site/2");
    const std::array candidates{AdmissionCandidate{key, source.site_recipe, OriginKind::authored,
        source.outpost, site_type, Lifecycle::active, {}, {}, {}}};
    const std::array writers{person_id};
    const auto admit = [&](Fixture& run) {
        return TypedState::admit(run.world, run.request(candidates, person_id, writers), run.trusted()).status;
    };
    ASSERT_EQ(admit(source), StateStatus::ok);
    const auto expected = source.save().bytes;
    ASSERT_GT(expected.size(), intermediate.size());
    for (const bool exact : {false, true}) {
        Fixture target;
        target.profile.schema = source.profile.schema;
        target.profile.save_budget.limits.max_bytes = expected.size() - (exact ? 0 : 1);
        ASSERT_EQ(CampaignPersistence::load_typed(intermediate, target.world, target.rng, target.timeline,
                  target.profile, target.trusted()), CampaignArchiveStatus::success);
        ASSERT_EQ(apply(target, adjust), StateStatus::ok);
        const auto before = target.save().bytes;
        EXPECT_EQ(admit(target), exact ? StateStatus::ok : StateStatus::limit_exceeded);
        EXPECT_EQ(target.save().bytes, exact ? expected : before);
    }
}

TEST(ProceduralAdmission, RejectsMixedVersionsCorruptionAndSnapshotForgery) {
    Fixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    const auto good = run.save().bytes;
    auto corrupt = good;
    patch(corrupt, 8, 2, 4);
    fix_crc(corrupt);
    EXPECT_EQ(CampaignPersistence::deserialize_typed(corrupt, run.profile).status,
              CampaignArchiveStatus::unsupported_version);
    const auto reject = [&](std::size_t offset, std::uint64_t value, unsigned width) {
        corrupt = good;
        auto inner = std::span{corrupt}.subspan(44, 1017);
        patch(inner, offset, value, width);
        fix_crc(inner);
        fix_crc(corrupt);
        EXPECT_NE(CampaignPersistence::load_typed(corrupt, run.world, run.rng, run.timeline,
            run.profile, run.trusted()), CampaignArchiveStatus::success);
        EXPECT_EQ(run.save().bytes, good);
    };
    reject(8, 4, 4);                  // v4 inside envelope v3
    reject(104, UINT64_MAX, 8);         // procedural section length
    reject(1012, 0x77, 1);             // malformed final origin relation count
    reject(404 + 23, 8, 8);            // admission validator ID
    reject(937, 1, 8);                 // duplicate entity in the origin registry
    auto forged = CampaignPersistence::capture(run.world, run.rng, run.timeline);
    forged.campaign.definitions[0].definition_id = "test.pack:outpost";
    EXPECT_FALSE(Inspector::diagnose_snapshot(forged.campaign).valid());
    EXPECT_NE(CampaignPersistence::restore_typed(forged, run.world, run.rng, run.timeline,
        run.profile, run.trusted()), CampaignArchiveStatus::success);
    forged = CampaignPersistence::capture(run.world, run.rng, run.timeline);
    forged.campaign.format_version = save_format_version_v4;
    EXPECT_FALSE(Inspector::diagnose_snapshot(forged.campaign).valid());
    EXPECT_EQ(run.save().bytes, good);
    InspectionDiagnosticLimits diagnostic;
    diagnostic.max_origin_bytes = 608;
    EXPECT_EQ(Inspector{run.world}.diagnose(diagnostic).status, InspectionDiagnosticStatus::limit_exceeded);
}

TEST(ProceduralAdmission, ExplicitLegacyActivationUsesV5WithoutInventingOrigins) {
    Fixture run;
    const auto id = run.world.create_entity();
    const std::array enrollments{EntityEnrollment{id, site_type, Lifecycle::active, {}}};
    EXPECT_EQ(TypedState::activate(run.world, run.timeline, run.profile, enrollments), StateStatus::profile_conflict);
    ASSERT_EQ(TypedState::activate_procedural(run.world, run.timeline, run.profile, enrollments, run.trusted()),
              StateStatus::ok);
    EXPECT_FALSE(TypedState::origin(run.world, id));
    EXPECT_EQ(Persistence::capture(run.world, run.rng).format_version, save_format_version_v5);
    EXPECT_FALSE(run.world.create_entity().is_valid());
    const auto bytes = run.save().bytes;
    auto historical = run.profile;
    historical.admission.reset();
    EXPECT_EQ(CampaignPersistence::deserialize_typed(bytes, historical).status, CampaignArchiveStatus::unsupported_version);
    Fixture other;
    ASSERT_EQ(CampaignPersistence::load_typed(bytes, other.world, other.rng, other.timeline, other.profile,
        other.trusted()), CampaignArchiveStatus::success);
    EXPECT_EQ(other.save().bytes, bytes);
}

TEST(ProceduralAdmission, InvertedVisitsKeepLogicalOriginsAndReferences) {
    Fixture one;
    Fixture two;
    const auto visit = [](Fixture& run, std::string_view region) {
        const auto person = *ProceduralKey::parse("test.pack", region, "person", "npc/0001");
        const auto site = *ProceduralKey::parse("test.pack", region, "site", "site/1");
        auto props = run.properties;
        props[1].value = AdmissionScalar{AdmissionReference{&site, site_type}};
        const std::array candidates{
            AdmissionCandidate{person, run.person_recipe, OriginKind::procedural, run.resident,
                               person_type, Lifecycle::active, props, AdmissionTarget{&site}, {}},
            AdmissionCandidate{site, run.site_recipe, OriginKind::authored, run.outpost,
                               site_type, Lifecycle::active, {}, {}, {}},
        };
        const std::array participants{EntityId{1}};
        return TypedState::admit(run.world, run.request(candidates, EntityId{1}, participants), run.trusted()).status;
    };
    for (auto* run : {&one, &two}) {
        const std::array enrollments{EntityEnrollment{run->world.create_entity(), site_type, Lifecycle::active, {}}};
        ASSERT_EQ(TypedState::activate_procedural(run->world, run->timeline, run->profile, enrollments, run->trusted()),
                  StateStatus::ok);
    }
    ASSERT_EQ(visit(one, "region/a"), StateStatus::ok);
    ASSERT_EQ(visit(one, "region/b"), StateStatus::ok);
    ASSERT_EQ(visit(two, "region/b"), StateStatus::ok);
    ASSERT_EQ(visit(two, "region/a"), StateStatus::ok);
    for (const std::string_view region : {"region/a", "region/b"}) {
        const auto key = *ProceduralKey::parse("test.pack", region, "person", "npc/0001");
        const auto lhs = TypedState::origin(one.world, key);
        const auto rhs = TypedState::origin(two.world, key);
        ASSERT_TRUE(lhs);
        ASSERT_TRUE(rhs);
        EXPECT_NE(lhs->identity.entity, rhs->identity.entity);
        EXPECT_TRUE(std::ranges::equal(lhs->payload, rhs->payload));
        const auto first_home = TypedState::origin(one.world, one.world.container_of(lhs->identity.entity).container);
        const auto second_home = TypedState::origin(two.world, two.world.container_of(rhs->identity.entity).container);
        ASSERT_TRUE(first_home);
        ASSERT_TRUE(second_home);
        EXPECT_EQ(first_home->identity.key, second_home->identity.key);
    }
}

TEST(ProceduralAdmission, ResolvesEnrolledLegacyReferencesAndChecksCrossPackPolicy) {
    Fixture run;
    const auto foreign = *DefinitionId::parse("test.foreign:resident");
    const auto contract = *SemanticVersion::parse("0.1.0");
    const auto catalog = ContentCatalog::create({ContentPackInput{
        ContentManifest{foreign.pack_id(), contract, contract, contract, {}},
        {ContentDefinitionInput{ResourceDefinition{foreign, *ResourceKind::parse("entity")}}}}});
    ASSERT_TRUE(catalog.catalog());
    const AdmissionCatalog publication{*catalog.catalog(), run.publication};
    const auto actor = run.world.create_entity();
    const std::array enrollments{EntityEnrollment{actor, site_type, Lifecycle::active, {}}};
    const std::array participants{actor};
    auto properties = run.properties;
    properties[1].value = AdmissionScalar{AdmissionReference{actor, site_type}};
    const std::array outgoing{AdmissionRelation{RelationKind{9}, actor}};
    const std::array proposed{
        AdmissionCandidate{run.person, run.person_recipe, OriginKind::procedural, foreign,
                           person_type, Lifecycle::active, properties, AdmissionTarget{actor}, outgoing}
    };
    auto rejected_profile = run.profile;
    WorldState denied_world = run.world;
    ASSERT_EQ(TypedState::activate_procedural(denied_world, run.timeline, rejected_profile, enrollments, publication),
              StateStatus::ok);
    auto tx = run.request(proposed, actor, participants);
    tx.expected_revision = denied_world.revision();
    EXPECT_EQ(TypedState::admit(denied_world, tx, publication).status, StateStatus::incompatible_catalog);
    EXPECT_EQ(denied_world.entity_count(), 1U);

    run.profile.admission->cross_pack = [](const PackId& owner, const DefinitionId& binding) {
        return owner.value() == "test.pack" && binding.value() == "test.foreign:resident";
    };
    ASSERT_EQ(TypedState::activate_procedural(run.world, run.timeline, run.profile, enrollments, publication),
              StateStatus::ok);
    const auto accepted = TypedState::admit(run.world, run.request(proposed, actor, participants), publication);
    ASSERT_EQ(accepted.status, StateStatus::ok);
    const auto entrant = accepted.admitted().front().entity;
    EXPECT_EQ(run.world.container_of(entrant).container, actor);
    EXPECT_TRUE(run.world.has_relation({entrant, RelationKind{9}, actor}));
    const auto ref = TypedState::property(run.world, entrant, home);
    ASSERT_TRUE(ref.value);
    EXPECT_EQ(std::get<ReferenceValue>(std::get<ScalarValue>(*ref.value)).entity, actor);
    EXPECT_EQ(CampaignPersistence::load_typed(run.save().bytes, denied_world, run.rng, run.timeline,
        rejected_profile, publication), CampaignArchiveStatus::profile_incompatible);
    EXPECT_EQ(denied_world.entity_count(), 1U);
}

TEST(ProceduralAdmission, HistoryAndMismatchedTrustedProfilesFailClosed) {
    Fixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    const auto snapshot = CampaignPersistence::capture(run.world, run.rng, run.timeline);
    HistoryArchive history;
    EXPECT_EQ(HistoryPersistence::validate_active(history, snapshot), HistoryStatus::unsupported_version);
    EXPECT_EQ(HistoryPersistence::publish(history, run.world, run.rng, run.timeline),
              HistoryStatus::unsupported_version);

    Fixture target;
    auto other = target.profile;
    ++other.admission->validator_version;
    const auto bytes = run.save().bytes;
    EXPECT_EQ(CampaignPersistence::deserialize_typed(bytes, other).status, CampaignArchiveStatus::profile_incompatible);
    const auto empty_catalog = ContentCatalog::create({});
    const AdmissionCatalog missing{*empty_catalog.catalog(), run.publication};
    EXPECT_NE(CampaignPersistence::load_typed(bytes, target.world, target.rng, target.timeline,
        target.profile, missing), CampaignArchiveStatus::success);
    EXPECT_EQ(target.world.entity_count(), 0U);
    EXPECT_FALSE(target.world.typed_profile_active());
    EXPECT_EQ(CampaignPersistence::load_typed(bytes, target.world, target.rng, target.timeline,
        target.profile, target.trusted()), CampaignArchiveStatus::success);
    target.profile.admission->validator = [](const AdmissionValidation&) { return true; };
    EXPECT_EQ(CampaignPersistence::load_typed(bytes, target.world, target.rng, target.timeline,
        target.profile, target.trusted()), CampaignArchiveStatus::profile_incompatible);
    EXPECT_EQ(target.save().bytes, bytes);
}

TEST(ProceduralAdmission, NoOpAtMaximumRevisionAndNewEffectExhaustion) {
    Fixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    auto snapshot = CampaignPersistence::capture(run.world, run.rng, run.timeline);
    snapshot.campaign.revision = std::numeric_limits<std::uint64_t>::max();
    ASSERT_EQ(CampaignPersistence::restore_typed(snapshot, run.world, run.rng, run.timeline, run.profile,
        run.trusted()), CampaignArchiveStatus::success);
    const std::array scope{person_id};
    EXPECT_EQ(TypedState::admit(run.world, run.request(run.batch, person_id, scope), run.trusted()).status,
              StateStatus::ok);
    const auto key = *ProceduralKey::parse("test.pack", "region/c", "site", "site/1");
    const std::array fresh{AdmissionCandidate{key, run.site_recipe, OriginKind::authored, run.outpost,
                                              site_type, Lifecycle::active, {}, {}, {}}};
    const auto before = run.save().bytes;
    EXPECT_EQ(TypedState::admit(run.world, run.request(fresh, person_id, scope), run.trusted()).status,
              StateStatus::revision_exhausted);
    EXPECT_EQ(run.save().bytes, before);
}

TEST(ProceduralAdmission, ExhaustionOnLastEffectRollsBackCreationBindingAndOrigin) {
    Fixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    auto snapshot = CampaignPersistence::capture(run.world, run.rng, run.timeline);
    snapshot.campaign.revision = std::numeric_limits<std::uint64_t>::max() - 2;
    ASSERT_EQ(CampaignPersistence::restore_typed(snapshot, run.world, run.rng, run.timeline, run.profile,
        run.trusted()), CampaignArchiveStatus::success);
    const std::array scope{site_id};
    const auto key = *ProceduralKey::parse("test.pack", "region/c", "site", "site/1");
    const std::array relationship{AdmissionRelation{RelationKind{1}, &run.site}};
    const std::array proposal{AdmissionCandidate{key, run.site_recipe, OriginKind::authored, run.outpost,
                                                 site_type, Lifecycle::active, {}, {}, relationship}};
    const auto before = run.save().bytes;
    const auto result = TypedState::admit(run.world, run.request(proposal, site_id, scope), run.trusted());
    EXPECT_EQ(result.status, StateStatus::revision_exhausted);
    EXPECT_TRUE(result.admitted().empty());
    EXPECT_FALSE(TypedState::origin(run.world, key));
    EXPECT_EQ(run.world.entity_count(), 2U);
    EXPECT_EQ(run.save().bytes, before);
}

} // namespace
