#include "fixtures/initiative_active.hpp"

#include <gtest/gtest.h>
#include <corerpg/history.hpp>
#include "persistence_internal.hpp"

namespace {
using namespace initiative_fixture;

initiative::Catalog catalog() {
    return {1, {'I', '6'}, {{1, 1, 1, 1, market, destination, initiative::Trigger::logistics, 0, 1, 24, 6, 8}},
        {{1, 1, initiative::Domain::activity, 1, 1}}, {}};
}

TEST(InitiativePersistence, ActivatesTime16OnACopyAndPreservesPendingLogistics) {
    Campaign original;
    const auto policy = rules();
    ASSERT_TRUE(seed_inventory(original, policy));
    auto request = operation(freight::Operation::need);
    request.scope = market;
    request.account = destination;
    request.quantity = 8;
    request.terms = 1;
    ASSERT_EQ(original.provision(1, 3, buyer, request), completed);

    const auto time16 = original.serialize_once();
    ASSERT_FALSE(time16.empty());
    EXPECT_EQ(time16[8], 16);
    const auto frozen = original.capture();
    const auto definition = catalog();
    Migration report{};
    Campaign active;
    ASSERT_EQ(active.enable_initiative(time16, inventory_profile(), policy, definition, branch, report, config().limits), ok);
    const auto time17 = active.serialize_once();
    ASSERT_FALSE(time17.empty());
    EXPECT_EQ(time17[8], 17);
    EXPECT_EQ(time17[232], 12);
    EXPECT_EQ(time17, active.capture().serialize());
    EXPECT_EQ(frozen.serialize(), time16);
    EXPECT_EQ(report.source, HistoryPersistence::hash(time16));
    EXPECT_EQ(report.target, HistoryPersistence::hash(time17));
    EXPECT_EQ(active.now(), original.now());
    EXPECT_EQ(active.revision(), original.revision());
    EXPECT_EQ(active.last_agenda_id(), original.last_agenda_id());
    EXPECT_EQ(active.usage().agenda_charge, original.usage().agenda_charge);

    Campaign copy;
    ASSERT_EQ(copy.restore_initiative(time17, inventory_profile(), policy, definition, branch, config().limits), ok);
    EXPECT_EQ(copy.serialize_once(), time17);
    EXPECT_EQ(copy.restore(time17, inventory_profile(), policy, branch, config().limits),
              CampaignArchiveStatus::unsupported_version);
    auto incompatible = definition;
    incompatible.manifest.push_back(1);
    EXPECT_EQ(copy.restore_initiative(time17, inventory_profile(), policy, incompatible, branch, config().limits),
              CampaignArchiveStatus::profile_incompatible);
    auto corrupted = time17;
    corrupted.back() ^= 1;
    EXPECT_EQ(copy.restore_initiative(corrupted, inventory_profile(), policy, definition, branch, config().limits),
              CampaignArchiveStatus::checksum_mismatch);
    EXPECT_NE(copy.restore_initiative(std::span{time17}.first(time17.size() - 1), inventory_profile(),
              policy, definition, branch, config().limits), ok);
    EXPECT_EQ(copy.serialize_once(), time17);
    until(original, 3);
    until(copy, 3);
    EXPECT_EQ(copy.logistics_result(buyer, 1), original.logistics_result(buyer, 1));
    EXPECT_EQ(copy.logistics_progress(buyer, 1)->outstanding, 8);
    EXPECT_EQ(copy.last_agenda_id(), original.last_agenda_id());
}

TEST(InitiativePersistence, ObservedDemandStartsAndCompletesTwoSessionsWithoutDriverDecisions) {
    Campaign original;
    const auto policy = project_policy();
    ASSERT_TRUE(seed_inventory(original, policy));
    auto enrollment = personal_fixture::gift(1, 1, 1, buyer, false);
    std::get<AgendaTransfer>(enrollment.payload).provenance = 97;
    ASSERT_EQ(original.schedule(enrollment), completed);
    until(original, 1);

    auto spec = catalog();
    spec.rules.front().kind = static_cast<U>(freight::Operation::need);
    spec.rules.front().window = 40;
    spec.rules.front().action = 3;
    spec.tasks.front().operation = 6;
    spec.rules.front().root = 2;
    spec.tasks.push_back({2, 1, initiative::Domain::compound, 0, 0});
    spec.methods.push_back({1, 1, 2, 0, {{1, 0}, {1, 1}}});
    const auto time16 = original.serialize_once();
    Campaign active;
    Migration report{};
    ASSERT_EQ(active.enable_initiative(time16, inventory_profile(), policy, spec, branch, report, config().limits), ok);
    Campaign control;
    ASSERT_EQ(control.restore_initiative(active.serialize_once(), inventory_profile(), policy, spec, branch, config().limits), ok);
    until(control, 25);
    EXPECT_EQ(control.usage().objectives, 0u);

    auto demand = operation(freight::Operation::need);
    demand.scope = market;
    demand.account = destination;
    demand.quantity = 8;
    demand.terms = 1;
    ASSERT_EQ(active.provision(active.last_agenda_id() + 1, 3, buyer, demand), completed);
    until(active, 5);
    EXPECT_EQ(active.usage().objectives, 1u);
    EXPECT_EQ(active.usage().active_states, 1u);
    const auto pending = active.serialize_once();
    Campaign copy;
    ASSERT_EQ(copy.restore_initiative(pending, inventory_profile(), policy, spec, branch, config().limits), ok);
    EXPECT_EQ(copy.serialize_once(), pending);
    until(active, 25);
    until(copy, 25);
    EXPECT_EQ(active.serialize_once(), copy.serialize_once());
    EXPECT_EQ(copy.usage().objectives, 1u);
    EXPECT_EQ(copy.usage().active_states, 0u);
    auto aims = copy.social_view(buyer, buyer, {memory::Access::personal, memory::Use::owner, social::Kind::objectives});
    ASSERT_TRUE(aims);
    ASSERT_EQ(aims->items().size(), 1u);
    EXPECT_EQ(std::get<social::Aim>(aims->items().front()).state, social::State::achieved);
    Campaign restored;
    ASSERT_EQ(restored.restore_initiative(copy.serialize_once(), inventory_profile(), policy, spec, branch, config().limits), ok);
    EXPECT_EQ(restored.serialize_once(), copy.serialize_once());
}

TEST(InitiativePersistence, RecomputedChecksumDoesNotAuthorizeOrphanSearch) {
    auto policy = project_policy();
    auto spec = two_sessions();
    Campaign campaign;
    ASSERT_TRUE(pending_search(campaign, policy, spec));
    const auto canonical = campaign.serialize_once();
    auto malformed = canonical;
    const auto at = [&](std::size_t offset, unsigned width) {
        U read{};
        for (unsigned byte = 0; byte < width; ++byte)
            read |= U{malformed[offset + byte]} << (byte * 8);
        return read;
    };
    const auto agenda = 224 + at(24, 8) + 136 * at(220, 4);
    ASSERT_LT(agenda + 41, malformed.size());
    ASSERT_EQ(malformed[agenda + 25], 10);
    ASSERT_EQ(malformed[agenda + 32], 3);
    malformed[agenda + 40] = 0xff; // Upper byte of the referenced project.
    const auto trailer = malformed.size() - 4;
    const auto crc = corerpg::detail::save_checksum(std::span{malformed}.first(trailer));
    for (unsigned byte = 0; byte < 4; ++byte)
        malformed[trailer + byte] = static_cast<std::uint8_t>(crc >> (8 * byte));
    EXPECT_EQ(campaign.restore_initiative(malformed, inventory_profile(), policy,
        spec, branch, config().limits), CampaignArchiveStatus::invalid_timeline);
    EXPECT_EQ(campaign.serialize_once(), canonical);
}

TEST(InitiativePersistence, SharedTermsRequireTheRecipientsOwnAcceptance) {
    for (const bool accepts : {false, true}) {
        SCOPED_TRACE(accepts);
        auto policy = project_policy();
        auto& procedure = policy.autonomy_rules->procedures.back();
        procedure.contact = autonomy::Contact::cooperation;
        procedure.participants = 2;
        policy.autonomy_rules->consent = accepts ?
            +[](EntityId, EntityId, autonomy::Contact, const autonomy::Candidate&) noexcept { return true; } :
            +[](EntityId actor, EntityId, autonomy::Contact, const autonomy::Candidate&) noexcept { return actor != seller; };
        policy.autonomy_rules->manifest.push_back(static_cast<std::uint8_t>(accepts));
        const std::array known{std::pair{buyer, seller}, std::pair{seller, buyer}, std::pair{buyer, market}};
        Campaign historical;
        ASSERT_TRUE(seed_inventory(historical, policy, 0, 8, 0, false, {}, 10, known));
        for (const auto actor : {buyer, seller}) {
            auto entrance = personal_fixture::gift(historical.last_agenda_id() + 1, 1, 1, actor, false);
            std::get<AgendaTransfer>(entrance.payload).provenance = 97;
            ASSERT_EQ(historical.schedule(entrance), completed);
        }
        until(historical, 1);
        auto spec = catalog();
        auto& rule = spec.rules.front();
        rule.action = 3;
        rule.goal = 4;
        rule.object = seller;
        rule.trigger = initiative::Trigger::memory;
        rule.kind = 3;
        rule.window = 40;
        spec.tasks.front().operation = 6;
        Campaign experiment;
        Migration report{};
        ASSERT_EQ(experiment.enable_initiative(historical.serialize_once(), inventory_profile(),
            policy, spec, branch, report, config().limits), ok);
        auto stimulus = personal_fixture::gift(experiment.last_agenda_id() + 1, 3, 3, seller, false);
        auto& effect = std::get<AgendaTransfer>(stimulus.payload);
        effect.source = buyer;
        effect.provenance = 97;
        stimulus.actor = buyer;
        stimulus.lifecycle->recipients = {buyer};
        ASSERT_EQ(experiment.schedule(stimulus), completed);
        until(experiment, 8);
        const auto pending = experiment.serialize_once();
        ASSERT_FALSE(pending.empty());
        Campaign restored;
        ASSERT_EQ(restored.restore_initiative(pending, inventory_profile(), policy,
            spec, branch, config().limits), ok);
        until(restored, 20);
        until(experiment, 20);
        EXPECT_EQ(restored.serialize_once(), experiment.serialize_once());
        const auto stage = restored.activity(buyer, buyer);
        EXPECT_EQ(bool(stage), accepts);
        if (stage) EXPECT_EQ(stage->state, CommitmentState::completed);
        EXPECT_EQ(restored.usage().objectives, 1u);
        EXPECT_EQ(restored.usage().active_states, 0u);
        unsigned visible{};
        for (U id = 1; id <= restored.last_agenda_id(); ++id) {
            const auto view = restored.project(buyer, id);
            EXPECT_FALSE(restored.project(outsider, id));
            if (!view) continue;
            ++visible;
            EXPECT_EQ(view->state, accepts ? initiative::ProjectState::achieved : initiative::ProjectState::rejected);
        }
        EXPECT_EQ(visible, 1u);
    }
}

TEST(InitiativePersistence, AutonomousTrialsConsumeTwoUnitsAcrossAllThreeOutcomes) {
    for (const auto [value, expected] : std::array{
            std::pair{2u, production::Outcome::unfavorable},
            std::pair{5u, production::Outcome::inconclusive},
            std::pair{7u, production::Outcome::favorable}}) {
        SCOPED_TRACE(value);
        auto policy = project_policy();
        auto& procedure = policy.autonomy_rules->procedures.back();
        procedure.recipe_version = 1;
        procedure.stages.front().operation = production::Operation::sink;
        procedure.stages.front().materials = {{origin, 2, true}};
        procedure.stages.front().trial = {destination, 3, 7};
        policy.organization_rules->units[1].steward = seller;
        const std::array known{std::pair{buyer, origin}, std::pair{buyer, destination}};
        Campaign historical;
        ASSERT_TRUE(seed_inventory(historical, policy, value, 8, 0, false, {}, 10, known));
        auto entrance = personal_fixture::gift(1, 1, 1, buyer, false);
        std::get<AgendaTransfer>(entrance.payload).provenance = 97;
        ASSERT_EQ(historical.schedule(entrance), completed);
        until(historical, 1);
        auto spec = catalog();
        auto& rule = spec.rules.front();
        rule.action = 3;
        rule.kind = static_cast<U>(freight::Operation::need);
        rule.window = 40;
        rule.review_required = value == 7;
        spec.tasks.front().operation = 6;
        spec.tasks.front().domain = initiative::Domain::production;
        Campaign experiment;
        Migration report{};
        ASSERT_EQ(experiment.enable_initiative(historical.serialize_once(), inventory_profile(),
            policy, spec, branch, report, config().limits), ok);
        auto observation = operation(freight::Operation::need);
        observation.scope = market;
        observation.account = destination;
        observation.quantity = 8;
        observation.terms = 1;
        ASSERT_EQ(experiment.provision(experiment.last_agenda_id() + 1, 3, buyer, observation), completed);
        until(experiment, 11);
        ASSERT_EQ(experiment.stock(buyer, origin)->remaining, 8u);
        const auto pending = experiment.serialize_once();
        ASSERT_FALSE(pending.empty());
        Campaign restored;
        ASSERT_EQ(restored.restore_initiative(pending, inventory_profile(), policy,
            spec, branch, config().limits), ok);
        until(restored, 20);
        until(experiment, 20);
        EXPECT_EQ(restored.serialize_once(), experiment.serialize_once());
        const auto trial = restored.activity(buyer, buyer);
        ASSERT_TRUE(trial);
        ASSERT_EQ(trial->state, CommitmentState::completed);
        const auto receipt = restored.material_receipt(buyer, trial->checkpoint);
        ASSERT_TRUE(receipt);
        EXPECT_EQ(receipt->receipt.intervention, static_cast<U>(expected));
        EXPECT_FALSE(restored.material_receipt(outsider, trial->checkpoint));
        unsigned reviews{};
        for (U id = 1; id <= restored.last_agenda_id(); ++id)
            if (const auto outcome = restored.experiment_result(seller, id)) {
                ++reviews;
                EXPECT_EQ(*outcome, expected);
                EXPECT_FALSE(restored.experiment_result(outsider, id));
            }
        EXPECT_EQ(reviews, rule.review_required ? 1u : 0u);
        EXPECT_EQ(restored.stock(buyer, origin)->remaining, 8u);
        EXPECT_EQ(restored.usage().active_states, 0u);
    }
}

} // namespace
