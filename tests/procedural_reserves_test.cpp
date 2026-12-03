#include "fixtures/procedural_reserves_fixture.hpp"

#include <corerpg/history.hpp>
#include <corerpg/inspector.hpp>

#include <gtest/gtest.h>

#include <limits>
#include <string>

namespace {
using namespace admission_fixture;

std::string digest(std::span<const std::uint8_t> bytes) {
    constexpr std::string_view hex = "0123456789abcdef";
    std::string text;
    for (const auto byte : HistoryPersistence::hash(bytes)) {
        text.push_back(hex[byte >> 4U]);
        text.push_back(hex[byte & 15U]);
    }
    return text;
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

TEST(ProceduralReserves, IndependentGoldenCanonicalOrderAndConservation) {
    ReserveFixture run;
    const std::array reversed{run.batch[2], run.batch[1], run.batch[0]};
    const auto receipt = TypedState::activate_and_admit(run.core.world, run.core.timeline, run.core.profile,
        run.core.request(reversed), run.core.trusted());
    ASSERT_EQ(receipt.status, StateStatus::ok);
    ASSERT_EQ(receipt.admitted().size(), 3U);
    EXPECT_EQ(receipt.revision_after, 10U);
    EXPECT_EQ(receipt.admitted()[0].entity, reserve_group);
    EXPECT_EQ(receipt.admitted()[1].entity, first_member);
    EXPECT_EQ(receipt.admitted()[2].entity, second_member);
    EXPECT_EQ(run.core.world.population_of(reserve_group), (PopulationRecord{reserve_group, 50, 48}));
    EXPECT_EQ(run.core.world.population_origin(first_member), reserve_group);
    EXPECT_EQ(run.core.world.population_origin(second_member), reserve_group);

    const auto group = TypedState::origin(run.core.world, run.group);
    const auto a = TypedState::origin(run.core.world, run.core.person);
    const auto b = TypedState::origin(run.core.world, run.second);
    ASSERT_TRUE(group && a && b);
    ASSERT_EQ(group->payload.size(), 69U);
    ASSERT_EQ(a->payload.size(), 240U);
    EXPECT_EQ(digest(group->payload), "66fc1d652063d85580462b6429bd439b000ebfc17fd16530a71c9dfa4e801b15");
    EXPECT_EQ(digest(a->payload), "97471d96dee1f2ba936723549caa9ea117256ce385803a7fdad30c7e334347c5");
    EXPECT_TRUE(std::ranges::equal(a->payload, b->payload));

    const auto bytes = run.core.save().bytes;
    ASSERT_EQ(bytes.size(), 1582U);
    const auto save = std::span{bytes}.subspan(44, 1534);
    EXPECT_EQ(digest(save.subspan(289, 259)), "5f96fea8069e493c0d4e44085cfb51f39ddce16802dc6860cccea605ad3bf591");
    EXPECT_EQ(digest(save.subspan(548, 982)), "0c8d0509b3118babf9158a080a51f2929705b5d9a7bf680edbc98c071b57342f");
    EXPECT_EQ(digest(save), "68835445c662e7930c4d47326ffbf4cc56469deb66e070e57ee36d1e6460bc93");
    EXPECT_EQ(digest(bytes), "62e7ee2dea20d6b8dc537d68b7e1aebdee1945051c38022bb3959b5bf235afd1");
    EXPECT_TRUE(Inspector{run.core.world}.diagnose().valid());
    auto diagnostic_limits = InspectionDiagnosticLimits{};
    diagnostic_limits.max_origin_bytes = 981;
    EXPECT_EQ(Inspector{run.core.world}.diagnose(diagnostic_limits).status, InspectionDiagnosticStatus::limit_exceeded);
}

TEST(ProceduralReserves, ZeroMaximumExactLastMixedRetryAndConflict) {
    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    for (const auto total : {std::uint64_t{0}, std::uint64_t{1}, max}) {
        ReserveFixture run;
        run.batch[0].declared_population_total = total;
        ASSERT_EQ(TypedState::activate_and_admit(run.core.world, run.core.timeline, run.core.profile,
            run.core.request(std::span{run.batch}.first(1)), run.core.trusted()).status, StateStatus::ok);
        const std::array scope{reserve_group};
        const auto admit = [&](std::span<const AdmissionCandidate> batch, std::uint64_t authority = 7) {
            auto request = run.core.request(batch, reserve_group, scope);
            request.authority = authority;
            return TypedState::admit(run.core.world, request, run.core.trusted());
        };

        const auto before = run.core.save().bytes;
        const auto too_many = admit(run.batch);
        EXPECT_EQ(too_many.status, total == max ? StateStatus::ok : StateStatus::invalid_structure);
        if (total != max) {
            EXPECT_EQ(run.core.save().bytes, before);
        }
        const auto group_and_one = std::span{run.batch}.first(2);
        EXPECT_EQ(admit(group_and_one).status, total ? StateStatus::ok : StateStatus::invalid_structure);
        const auto latent = total == max ? max - 2 : 0;
        EXPECT_EQ(run.core.world.population_of(reserve_group), (PopulationRecord{reserve_group, total, latent}));
        const auto exact = run.core.save().bytes;
        EXPECT_EQ(admit(std::span{run.batch}.first(1)).status, StateStatus::ok);
        if (total) {
            const auto retry = admit(group_and_one);
            EXPECT_EQ(retry.status, StateStatus::ok);
            EXPECT_EQ(retry.revision_before, retry.revision_after);
            EXPECT_EQ(admit(group_and_one, 6).status, StateStatus::domain_rejected);
        }
        run.batch[0].declared_population_total.reset();
        EXPECT_EQ(admit(std::span{run.batch}.first(1), 6).status, StateStatus::domain_rejected);
        EXPECT_EQ(admit(std::span{run.batch}.first(1)).status, StateStatus::origin_conflict);
        EXPECT_EQ(run.core.save().bytes, exact);
    }
}

TEST(ProceduralReserves, LaterNewGroupCannotPrecedeItsMemberNumerically) {
    ReserveFixture run;
    run.group = *ProceduralKey::parse("test.pack", "region/a", "zgroup", "reserve/1");
    const auto before = run.core.save().bytes;
    EXPECT_EQ(run.bootstrap().status, StateStatus::invalid_structure);
    EXPECT_EQ(run.core.save().bytes, before);
    ASSERT_EQ(TypedState::activate_and_admit(run.core.world, run.core.timeline, run.core.profile,
        run.core.request(std::span{run.batch}.first(1)), run.core.trusted()).status, StateStatus::ok);
    const std::array scope{reserve_group};
    EXPECT_EQ(TypedState::admit(run.core.world, run.core.request(std::span{run.batch}.subspan(1),
        reserve_group, scope), run.core.trusted()).status, StateStatus::ok);
}

TEST(ProceduralReserves, RejectsConsumptionFromNewInactiveOrDeceasedGroups) {
    for (const auto lifecycle : {Lifecycle::inactive, Lifecycle::deceased}) {
        for (const bool bootstrap : {true, false}) {
            SCOPED_TRACE(static_cast<int>(lifecycle));
            SCOPED_TRACE(bootstrap);
            ReserveFixture run;
            auto& core = run.core;
            run.batch[0].lifecycle = lifecycle;
            // Keep the typed home reference and population origin; bypass the
            // separate lifecycle guard for structural containment.
            run.batch[1].container.reset();
            run.batch[2].container.reset();
            if (!bootstrap) {
                ASSERT_EQ(core.bootstrap().status, StateStatus::ok);
                static_cast<void>(core.rng.stream(3).next());
                // core.bootstrap() already admitted the first person's key.
                // Submit only the new group and the second person.
            }
            const auto before = core.save().bytes;
            ASSERT_FALSE(before.empty());
            const auto issued = core.world.entity_count();
            const auto revision = core.world.revision();
            const std::array scope{site_id};
            const std::array additions{run.batch[0], run.batch[2]};
            const auto result = bootstrap ? run.bootstrap() :
                TypedState::admit(core.world, core.request(additions, site_id, scope), core.trusted());
            EXPECT_EQ(result.status, StateStatus::invalid_lifecycle);
            EXPECT_TRUE(result.admitted().empty());
            EXPECT_EQ(core.world.entity_count(), issued);
            EXPECT_EQ(core.world.revision(), revision);
            EXPECT_FALSE(TypedState::origin(core.world, run.group));
            EXPECT_FALSE(TypedState::origin(core.world, run.second));
            EXPECT_EQ(core.save().bytes, before);
        }
    }
}

TEST(ProceduralReserves, CanDeclareAndReplayInactiveOrDeceasedGroupWithoutConsumption) {
    for (const auto lifecycle : {Lifecycle::inactive, Lifecycle::deceased}) {
        SCOPED_TRACE(static_cast<int>(lifecycle));
        ReserveFixture run;
        auto& core = run.core;
        ASSERT_EQ(core.bootstrap().status, StateStatus::ok);
        run.batch[0].lifecycle = lifecycle;
        const auto group = std::span{run.batch}.first(1);
        const std::array scope{site_id};
        const auto admit = [&] {
            return TypedState::admit(core.world, core.request(group, site_id, scope), core.trusted());
        };
        const auto result = admit();
        ASSERT_EQ(result.status, StateStatus::ok);
        ASSERT_EQ(result.admitted().size(), 1U);
        const auto group_id = result.admitted().front().entity;
        EXPECT_EQ(core.world.population_of(group_id), (PopulationRecord{group_id, 50, 50}));

        const auto before = core.save().bytes;
        ASSERT_EQ(run.load(before), CampaignArchiveStatus::success);
        const auto retry = admit();
        ASSERT_EQ(retry.status, StateStatus::ok);
        ASSERT_EQ(retry.admitted().size(), 1U);
        EXPECT_EQ(retry.admitted().front().entity, group_id);
        EXPECT_EQ(core.save().bytes, before);
    }
}

TEST(ProceduralReserves, LegacyGroupNeedsWriteScopeAndPreservesLegacyMembership) {
    ReserveFixture run;
    auto& core = run.core;
    const auto group = core.world.create_entity();
    ASSERT_EQ(core.world.declare_population(group, 3), PopulationChange::applied);
    const auto legacy = core.world.materialize_population(group, 1).first;
    const auto actor = core.world.create_entity();
    const std::array enrollment{EntityEnrollment{group, site_type, Lifecycle::active, {}},
                                EntityEnrollment{actor, site_type, Lifecycle::active, {}}};
    ASSERT_EQ(TypedState::activate_procedural(core.world, core.timeline, core.profile, enrollment, core.trusted()),
              StateStatus::ok);
    EXPECT_EQ(core.world.declare_population(actor, 1), PopulationChange::profile_requires_transaction);
    EXPECT_EQ(core.world.materialize_population(group, 1).status, MaterializationStatus::profile_requires_transaction);
    const auto v1 = core.save().bytes;
    ASSERT_FALSE(v1.empty());

    const std::array proposal{
        AdmissionCandidate{run.group, core.site_recipe, OriginKind::procedural, core.outpost,
                           site_type, Lifecycle::active, {}, {}, {}, 1, AdmissionTarget{group}},
        run.individual(core.person),
        AdmissionCandidate{core.site, core.site_recipe, OriginKind::procedural, core.outpost,
                           site_type, Lifecycle::active, {}, {}, {}},
    };
    const std::array read_scope{actor};
    const std::array dependency{group};
    EXPECT_EQ(TypedState::admit(core.world, core.request(proposal, actor, read_scope, dependency),
        core.trusted()).status, StateStatus::invalid_scope);
    EXPECT_EQ(core.save().bytes, v1);
    const std::array write_scope{actor, group};
    const auto receipt = TypedState::admit(core.world, core.request(proposal, actor, write_scope), core.trusted());
    ASSERT_EQ(receipt.status, StateStatus::ok);
    EXPECT_EQ(core.world.population_of(group), (PopulationRecord{group, 3, 1}));
    EXPECT_EQ(core.world.population_origin(legacy), group);
    EXPECT_EQ(core.world.population_origin(EntityId{4}), group);
    EXPECT_EQ(core.world.population_of(EntityId{4}), (PopulationRecord{EntityId{4}, 1, 0}));
    EXPECT_EQ(core.world.population_origin(EntityId{5}), EntityId{4});
    EXPECT_FALSE(core.world.population_origin(EntityId{6}));
    EXPECT_FALSE(TypedState::origin(core.world, legacy));

    ReserveFixture restored;
    ASSERT_EQ(restored.load(core.save().bytes), CampaignArchiveStatus::success);
    EXPECT_EQ(restored.core.save().bytes, core.save().bytes);
    EXPECT_EQ(TypedState::admit(restored.core.world, restored.core.request(proposal, actor, read_scope, dependency),
        restored.core.trusted()).status, StateStatus::ok);
}

TEST(ProceduralReserves, MoveDeathRestoreKeepIdentityAndRejectNewConsumption) {
    ReserveFixture run;
    run.batch[0].declared_population_total = 2;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    auto& core = run.core;
    const std::array<EntityTarget, 3> participants{reserve_group, first_member, second_member};
    const std::array<CompositeEffect, 3> changes{
        SetContainment{first_member, std::nullopt},
        EditEntity{first_member, TransitionLifecycle{Lifecycle::deceased}},
        EditEntity{reserve_group, TransitionLifecycle{Lifecycle::deceased}},
    };
    ASSERT_EQ(TypedState::apply(core.world, CompositeTransaction{1, campaign, 1, 1, second_member, 7, 1,
        core.world.revision(), 1, participants, {}, changes}).status, StateStatus::ok);
    static_cast<void>(core.rng.stream(3).next());
    const auto before = core.save().bytes;
    ASSERT_EQ(run.load(before), CampaignArchiveStatus::success);
    const std::array actor_only{second_member};
    const auto replay = TypedState::admit(core.world, core.request(run.batch, second_member, actor_only), core.trusted());
    ASSERT_EQ(replay.status, StateStatus::ok);
    EXPECT_EQ(replay.revision_after, replay.revision_before);
    EXPECT_FALSE(core.world.container_of(first_member).container.is_valid());
    EXPECT_EQ(core.world.population_origin(first_member), reserve_group);
    EXPECT_EQ(core.world.population_of(reserve_group), (PopulationRecord{reserve_group, 2, 0}));

    const auto new_key = *ProceduralKey::parse("test.pack", "region/a", "person", "npc/0003");
    const std::array extra{run.individual(new_key)};
    const std::array scope{second_member, reserve_group};
    EXPECT_EQ(TypedState::admit(core.world, core.request(extra, second_member, scope), core.trusted()).status,
              StateStatus::invalid_lifecycle);
    EXPECT_EQ(core.save().bytes, before);
}

TEST(ProceduralReserves, ViewsRestrictBothEndsAndDomainCanRejectAfterMaterialization) {
    ReserveFixture run;
    run.core.profile.admission->validator = [](const AdmissionValidation& v) {
        if (!v.request) return v.after.contains(v.anchor);
        if (v.phase == AdmissionPhase::bootstrap) {
            return !v.before.population_of(reserve_group) &&
                   v.after.population_of(reserve_group) == PopulationRecord{reserve_group, 50, 48} &&
                   v.after.population_origin(first_member) == reserve_group;
        }
        if (v.request->authority == 8) {
            return !v.after.population_of(reserve_group) && !v.after.population_origin(first_member);
        }
        return v.before.population_of(reserve_group) == v.after.population_of(reserve_group);
    };
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    const auto bytes = run.core.save().bytes;
    const auto key = *ProceduralKey::parse("test.pack", "region/a", "person", "npc/0003");
    const std::array selected{first_member, reserve_group};
    const std::array member{run.individual(key)};
    EXPECT_EQ(TypedState::admit(run.core.world, run.core.request(member, first_member, selected), run.core.trusted()).status,
              StateStatus::domain_rejected);
    EXPECT_EQ(run.core.save().bytes, bytes);
    const std::array ordinary{run.core.batch[1]};
    auto hidden = run.core.request(ordinary, first_member, std::span{selected}.first(1));
    hidden.authority = 8;
    EXPECT_EQ(TypedState::admit(run.core.world, hidden, run.core.trusted()).status, StateStatus::ok);
}

TEST(ProceduralReserves, BudgetCountsDeclarationMembersRngAndExactFraming) {
    for (const auto limit : {1581U, 1582U, 1583U}) {
        ReserveFixture run;
        run.core.profile.save_budget.limits.max_bytes = limit;
        run.core.profile.save_budget.limits.max_populations = 1;
        run.core.profile.save_budget.limits.max_memberships = 2;
        const auto before = run.core.save().bytes;
        const auto receipt = run.bootstrap();
        if (limit == 1581) {
            EXPECT_EQ(receipt.status, StateStatus::limit_exceeded);
            EXPECT_EQ(run.core.save().bytes, before);
        } else {
            ASSERT_EQ(receipt.status, StateStatus::ok);
            EXPECT_EQ(run.core.save().bytes.size(), 1582U);
        }
    }
    for (const bool limit_groups : {false, true}) {
        ReserveFixture run;
        if (limit_groups) run.core.profile.save_budget.limits.max_populations = 0;
        else run.core.profile.save_budget.limits.max_memberships = 1;
        EXPECT_EQ(run.bootstrap().status, StateStatus::limit_exceeded);
        EXPECT_EQ(run.core.world.entity_count(), 0U);
    }
    ReserveFixture run;
    run.core.profile.save_budget.reserved_streams = 1;
    run.core.profile.save_budget.limits.max_bytes = 1598;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    static_cast<void>(run.core.rng.stream(4).next());
    EXPECT_EQ(run.core.save(run.core.profile.save_budget.limits).bytes.size(), 1598U);
    ReserveFixture restore;
    restore.core.profile.save_budget.limits.max_bytes = 1597;
    EXPECT_EQ(restore.load(run.core.save().bytes), CampaignArchiveStatus::core_rejected);
}

TEST(ProceduralReserves, RejectsForgedSnapshotsAndWireEvenWithValidConservationAndCrc) {
    ReserveFixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    const auto bytes = run.core.save().bytes;
    auto snapshot = CampaignPersistence::capture(run.core.world, run.core.rng, run.core.timeline);
    ++snapshot.campaign.populations[0].latent;
    ++snapshot.campaign.populations[0].total;
    EXPECT_EQ(Inspector::diagnose_snapshot(snapshot.campaign).code, PersistenceStatus::invalid_typed_state);
    EXPECT_NE(CampaignPersistence::restore_typed(snapshot, run.core.world, run.core.rng, run.core.timeline,
        run.core.profile, run.core.trusted()), CampaignArchiveStatus::success);

    snapshot = CampaignPersistence::capture(run.core.world, run.core.rng, run.core.timeline);
    snapshot.campaign.population_memberships.pop_back();
    ++snapshot.campaign.populations[0].latent;
    EXPECT_EQ(Persistence::validate(snapshot.campaign), PersistenceStatus::invalid_typed_state);

    const auto reject = [&](auto edit) {
        auto forged = bytes;
        auto inner = std::span{forged}.subspan(44, 1534);
        edit(inner);
        fix_crc(inner);
        fix_crc(forged);
        EXPECT_NE(run.load(forged), CampaignArchiveStatus::success);
        EXPECT_EQ(run.core.save().bytes, bytes);
    };
    constexpr std::size_t section = 548;
    constexpr auto version_char = sizeof("CRPG-PROC-STATE-V2") - 2;
    // Locate the origin magic independently of manifest/record lengths.
    constexpr std::string_view origin_magic = "CRPG-PROC-ORIGIN-V2";
    const auto save = std::span{bytes}.subspan(44, 1534);
    const auto found = std::ranges::search(save, origin_magic);
    ASSERT_FALSE(found.empty());
    const auto group_start = static_cast<std::size_t>(found.begin() - save.begin());
    reject([&](auto inner) { patch(inner, group_start + 60, 0, 1); });
    reject([&](auto inner) { patch(inner, group_start + 60, 5, 1); });
    reject([&](auto inner) { patch(inner, group_start + 61, 51, 8); });
    reject([&](auto inner) { patch(inner, section + version_char, '1', 1); });
    reject([&](auto inner) {
        patch(inner, section + version_char, '1', 1);
        patch(inner, section + sizeof("CRPG-PROC-STATE-V1"), 1, 4);
    });
    const auto table = 112U + 32U + 3U * 12U + run.core.outpost.value().size() + 2U * run.core.resident.value().size();
    reject([&](auto inner) {
        patch(inner, table + 8, 51, 8);
        patch(inner, table + 16, 49, 8);
    });
    reject([&](auto inner) {
        patch(inner, table + 24 + 16 + 8, 2, 8);
    });
    EXPECT_FALSE(CampaignPersistence::deserialize(bytes).snapshot);
}

TEST(ProceduralReserves, EmptyV2AndV1WithUnrecordedPopulationAreNoncanonical) {
    Fixture run;
    ASSERT_EQ(run.bootstrap().status, StateStatus::ok);
    const auto original = run.save().bytes;
    auto forged = original;
    auto save = std::span{forged}.subspan(44, 1017);
    constexpr std::size_t section = 404;
    patch(save, section + sizeof("CRPG-PROC-STATE-V1") - 2, '2', 1);
    patch(save, section + sizeof("CRPG-PROC-STATE-V1"), 2, 4);
    fix_crc(save);
    fix_crc(forged);
    EXPECT_EQ(CampaignPersistence::deserialize_typed(forged, run.profile).status,
              CampaignArchiveStatus::core_rejected);
    EXPECT_EQ(run.save().bytes, original);

    auto snapshot = CampaignPersistence::capture(run.world, run.rng, run.timeline);
    ++snapshot.campaign.revision;
    snapshot.campaign.populations.push_back({person_id, 1, 0});
    snapshot.campaign.population_memberships.push_back({site_id, person_id});
    EXPECT_EQ(Persistence::validate(snapshot.campaign), PersistenceStatus::invalid_typed_state);
}

TEST(ProceduralReserves, CrossPackConsumptionRequiresPolicyAtAdmissionAndRestore) {
    ReserveFixture run;
    auto& core = run.core;
    const auto neighbor = *PackId::parse("neighbor.pack");
    const auto home_pack = *PackId::parse("test.pack");
    const auto definition = *DefinitionId::parse("neighbor.pack:reserve");
    const auto recipe = *RecipeRef::make(*RecipeId::parse("neighbor.pack:reserve"), 1, fingerprint(0x44),
                                         core.publication);
    const auto version = *SemanticVersion::parse("1.0.0");
    const auto contract = *SemanticVersion::parse("0.1.0");
    const auto kind = *ResourceKind::parse("entity");
    core.catalog = ContentCatalog::create({
        ContentPackInput{ContentManifest{home_pack, version, contract, contract, {}},
            {ContentDefinitionInput{ResourceDefinition{core.resident, kind}},
             ContentDefinitionInput{ResourceDefinition{core.outpost, kind}}}},
        ContentPackInput{ContentManifest{neighbor, version, contract, contract, {}},
            {ContentDefinitionInput{ResourceDefinition{definition, kind}}}},
    });
    ASSERT_TRUE(core.catalog.catalog());
    const std::array recipes{
        RecipeDescriptor{core.person_recipe, {{core.site_recipe.id(), 1}}},
        RecipeDescriptor{core.site_recipe, {}},
        RecipeDescriptor{recipe, {}},
    };
    core.profile.admission->recipes = RecipeManifest::build(core.publication, recipes).manifest;
    ASSERT_TRUE(core.profile.admission->recipes);
    run.group = *ProceduralKey::parse("neighbor.pack", "region/a", "group", "reserve/1");
    const std::array batch{
        AdmissionCandidate{run.group, recipe, OriginKind::authored, definition, site_type, Lifecycle::active,
                           {}, {}, {}, 1, {}},
        run.individual(core.person),
    };
    const auto start = [&] {
        return TypedState::activate_and_admit(core.world, core.timeline, core.profile, core.request(batch),
                                             core.trusted());
    };
    EXPECT_EQ(start().status, StateStatus::incompatible_catalog);
    EXPECT_EQ(core.world.entity_count(), 0U);
    core.profile.admission->cross_pack = [](const PackId& owner, const DefinitionId& group) {
        return owner.value() == "test.pack" && group.value() == "neighbor.pack:reserve";
    };
    ASSERT_EQ(start().status, StateStatus::ok);
    EXPECT_EQ(core.world.population_of(reserve_group)->latent, 0U);
    const auto saved = core.save().bytes;
    WorldState destination;
    RandomStreams rng{42};
    Timeline timeline;
    auto denied_profile = core.profile;
    denied_profile.admission->cross_pack = nullptr;
    EXPECT_EQ(CampaignPersistence::load_typed(saved, destination, rng, timeline, denied_profile, core.trusted()),
              CampaignArchiveStatus::profile_incompatible);
    EXPECT_EQ(destination.entity_count(), 0U);
    EXPECT_EQ(CampaignPersistence::load_typed(saved, destination, rng, timeline, core.profile, core.trusted()),
              CampaignArchiveStatus::success);
    EXPECT_EQ(destination.population_origin(first_member), reserve_group);
}

TEST(ProceduralReserves, CapacityAtMaxEffectsAndLateOverflowAreAtomic) {
    ReserveFixture run;
    ASSERT_EQ(run.core.world.create_entity(), reserve_group);
    ASSERT_EQ(run.core.world.declare_population(reserve_group, 32), PopulationChange::applied);
    const std::array enrolled{EntityEnrollment{reserve_group, site_type, Lifecycle::active, {}}};
    ASSERT_EQ(TypedState::activate_procedural(run.core.world, run.core.timeline, run.core.profile, enrolled,
        run.core.trusted()), StateStatus::ok);
    const std::array scope{reserve_group};
    std::vector<ProceduralKey> keys;
    std::vector<AdmissionCandidate> batch;
    keys.reserve(AdmissionLimits::max_candidates + 1);
    for (std::size_t i = 0; i <= AdmissionLimits::max_candidates; ++i) {
        keys.push_back(*ProceduralKey::parse("test.pack", "region/a", "group", "slot/" + std::to_string(100 + i)));
        batch.push_back({keys.back(), run.core.site_recipe, OriginKind::procedural, run.core.outpost,
                         site_type, Lifecycle::active, {}, {}, {}, {}, AdmissionTarget{reserve_group}});
    }
    const auto admit = [&](std::span<const AdmissionCandidate> input) {
        return TypedState::admit(run.core.world, run.core.request(input, reserve_group, scope), run.core.trusted());
    };
    const auto bytes = run.core.save().bytes;
    EXPECT_EQ(admit(batch).status, StateStatus::limit_exceeded);
    batch.pop_back();
    batch.back().declared_population_total = 1;
    EXPECT_EQ(admit(batch).status, StateStatus::limit_exceeded);
    batch.back().declared_population_total.reset();
    EXPECT_EQ(run.core.save().bytes, bytes);
    ASSERT_EQ(admit(batch).status, StateStatus::ok);
    EXPECT_EQ(run.core.world.population_of(reserve_group)->latent, 0U);
    EXPECT_EQ(admit(batch).status, StateStatus::ok);

    ReserveFixture late;
    ASSERT_EQ(late.bootstrap().status, StateStatus::ok);
    auto snapshot = CampaignPersistence::capture(late.core.world, late.core.rng, late.core.timeline);
    snapshot.campaign.revision = std::numeric_limits<std::uint64_t>::max() - 3;
    ASSERT_EQ(CampaignPersistence::restore_typed(snapshot, late.core.world, late.core.rng, late.core.timeline,
        late.core.profile, late.core.trusted()), CampaignArchiveStatus::success);
    const auto key = *ProceduralKey::parse("test.pack", "region/a", "person", "npc/z");
    const std::array edges{AdmissionRelation{RelationKind{9}, &late.group}};
    auto addition = late.individual(key);
    addition.relations = edges;
    const auto before = late.core.save().bytes;
    EXPECT_EQ(TypedState::admit(late.core.world, late.core.request(std::span{&addition, 1}, reserve_group, scope),
        late.core.trusted()).status, StateStatus::revision_exhausted);
    EXPECT_EQ(late.core.save().bytes, before);
}

} // namespace
