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

TEST(InitiativePersistence, UnobservedStockDoesNotChangeSelectionAndInterestDoes) {
    auto policy = project_policy();
    auto& ranking = policy.autonomy_rules->catalog;
    auto alternative = ranking[1];
    alternative.action = 7;
    alternative.weights[static_cast<std::size_t>(autonomy::Signal::interest)] = -9;
    ranking.push_back(alternative);
    policy.propose = [](const Input& input, Proposal& q) noexcept {
        const auto* effect = personal_fixture::transfer(input.terminal.request);
        if (!effect || effect->action_kind != 1) return true;
        if (!personal_fixture::propose(input, q)) return false;
        q.interests[0].amount = effect->magnitude == 1 ? -20 : 20;
        return true;
    };
    auto spec = two_sessions();
    auto second = spec.rules.front();
    second.id = 2;
    second.action = 7;
    second.root = 1;
    spec.rules.push_back(second);
    const auto run = [&](U concealed_stock, U interest_input) {
        Campaign historical;
        if (!seed_inventory(historical, policy, 0, 8, 0, false, {}, concealed_stock))
            throw std::runtime_error("initiative evaluation setup");
        auto enrollment = personal_fixture::gift(1, 1, 1, buyer, false);
        auto& enrollment_effect = std::get<AgendaTransfer>(enrollment.payload);
        enrollment_effect.provenance = 97;
        enrollment_effect.magnitude = interest_input;
        if (historical.schedule(enrollment) != completed) throw std::runtime_error("initiative enrollment");
        until(historical, 1);
        Campaign campaign;
        Migration report{};
        if (campaign.enable_initiative(historical.serialize_once(), inventory_profile(), policy, spec,
                branch, report, config().limits) != ok) throw std::runtime_error("initiative profile");
        auto demand = operation(freight::Operation::need);
        demand.scope = market;
        demand.account = destination;
        demand.quantity = 8;
        demand.terms = 1;
        if (campaign.provision(2, 3, buyer, demand) != completed) throw std::runtime_error("initiative stimulus");
        until(campaign, 25);
        for (U id = 1; id <= campaign.last_agenda_id(); ++id)
            if (const auto view = campaign.project(buyer, id))
                return std::tuple{view->state, view->stages, view->completed, view->id,
                    campaign.last_agenda_id(), campaign.now()};
        throw std::runtime_error("initiative did not open");
    };
    const auto original = run(10, 1);
    EXPECT_EQ(run(37, 1), original);
    EXPECT_EQ(run(10, 1), original);
    EXPECT_EQ(std::get<0>(original), initiative::ProjectState::achieved);
    EXPECT_EQ(std::get<1>(original), 1u);
    EXPECT_EQ(std::get<1>(run(10, 2)), 2u);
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

    for (auto* run : {&copy, &restored}) {
        const auto repeated = run->last_agenda_id() + 1;
        ASSERT_EQ(run->provision(repeated, 50, buyer, demand), completed);
        until(*run, 70);
        EXPECT_EQ(run->logistics_result(buyer, repeated), TimedState::accepted);
        EXPECT_EQ(run->logistics_progress(buyer, 2)->outstanding, 8);
        EXPECT_EQ(run->usage().objectives, 1u);
        EXPECT_EQ(run->usage().active_states, 0u);

        const auto dispatch = [&](U due, EntityId actor, const freight::Act& act) {
            const auto key = run->last_agenda_id() + 1;
            EXPECT_EQ(run->provision(key, due, actor, act), completed);
            until(*run, due);
            EXPECT_EQ(run->logistics_result(actor, key), TimedState::accepted);
            return key;
        };
        auto offer = operation(freight::Operation::offer);
        offer.scope = market;
        offer.peer = buyer;
        offer.expires = 80;
        offer.quantity = 8;
        offer.terms = 1;
        offer.lines = {{origin, destination, {}, 8}};
        const auto sale = dispatch(71, seller, offer);
        auto accept = operation(freight::Operation::accept, sale, sale);
        accept.terms = 1;
        const auto approved = dispatch(72, buyer, accept);
        auto settle = operation(freight::Operation::settle, sale, approved);
        settle.prerequisite = 2;
        settle.terms = 1;
        (void)dispatch(73, seller, settle);
        EXPECT_EQ(run->logistics_progress(buyer, 2)->outstanding, 0);
        EXPECT_EQ(run->stock(buyer, destination)->remaining, 8);
        auto new_demand = demand;
        new_demand.quantity = 12;
        (void)dispatch(75, buyer, new_demand);
        until(*run, 93);
        EXPECT_EQ(run->usage().objectives, 2u);
        EXPECT_EQ(run->usage().active_states, 0u);
    }
    EXPECT_EQ(restored.serialize_once(), copy.serialize_once());
}

TEST(InitiativePersistence, RecomputedChecksumDoesNotAuthorizeForgedSearch) {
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
    ASSERT_LT(agenda + 53, malformed.size());
    ASSERT_EQ(malformed[agenda + 25], 10);
    ASSERT_EQ(malformed[agenda + 32], 3);
    const auto checksum = [](auto& bytes) {
        const auto trailer = bytes.size() - 4;
        const auto crc = corerpg::detail::save_checksum(std::span{bytes}.first(trailer));
        for (unsigned byte = 0; byte < 4; ++byte)
            bytes[trailer + byte] = static_cast<std::uint8_t>(crc >> (8 * byte));
    };
    malformed[agenda + 40] = 0xff; // Upper byte of the referenced project.
    checksum(malformed);
    EXPECT_EQ(campaign.restore_initiative(malformed, inventory_profile(), policy,
        spec, branch, config().limits), CampaignArchiveStatus::invalid_timeline);
    EXPECT_EQ(campaign.serialize_once(), canonical);

    malformed = canonical;
    ASSERT_EQ(malformed[agenda + 49], 1); // First byte of the initial generation.
    malformed[agenda + 49] = 3;
    checksum(malformed);
    EXPECT_EQ(campaign.restore_initiative(malformed, inventory_profile(), policy,
        spec, branch, config().limits), CampaignArchiveStatus::core_rejected);
    EXPECT_EQ(campaign.serialize_once(), canonical);
}

TEST(InitiativePersistence, OwnerCancellationFencesPendingPlanAcrossRestore) {
    const auto policy = project_policy();
    const auto spec = two_sessions();
    Campaign campaign;
    ASSERT_TRUE(pending_search(campaign, policy, spec));
    U project{};
    for (U id = 1; id <= campaign.last_agenda_id(); ++id)
        if (campaign.project(buyer, id)) project = id;
    ASSERT_NE(project, 0u);
    const auto control = campaign.last_agenda_id() + 1;
    EXPECT_EQ(campaign.cancel_project(control, outsider, project), authorization_required);
    ASSERT_EQ(campaign.cancel_project(control, buyer, project), completed);
    EXPECT_EQ(campaign.cancel_project(control, buyer, project), no_change);
    const auto snapshot = campaign.capture().serialize();
    Campaign restored;
    ASSERT_EQ(restored.restore_initiative(snapshot, inventory_profile(), policy, spec, branch, config().limits), ok);
    until(campaign, 25);
    until(restored, 25);
    EXPECT_EQ(campaign.serialize_once(), restored.serialize_once());
    ASSERT_TRUE(restored.project(buyer, project));
    EXPECT_EQ(restored.project(buyer, project)->state, initiative::ProjectState::abandoned);
    EXPECT_FALSE(restored.activity(buyer, buyer));
    EXPECT_EQ(restored.usage().active_states, 0u);
}

TEST(InitiativePersistence, SharedTermsRequireTheRecipientsOwnAcceptance) {
    for (const auto [accepts, withdraws, changes_recipient] : std::array{
            std::tuple{false, false, false}, std::tuple{true, false, false}, std::tuple{true, true, false},
            std::tuple{false, false, true}}) {
        SCOPED_TRACE(accepts);
        SCOPED_TRACE(withdraws);
        SCOPED_TRACE(changes_recipient);
        auto policy = project_policy();
        auto& procedure = policy.autonomy_rules->procedures.back();
        procedure.contact = autonomy::Contact::cooperation;
        procedure.participants = 2;
        policy.autonomy_rules->consent = accepts ?
            +[](EntityId, EntityId, autonomy::Contact, const autonomy::Candidate&) noexcept { return true; } :
            +[](EntityId actor, EntityId, autonomy::Contact, const autonomy::Candidate&) noexcept { return actor != seller; };
        policy.autonomy_rules->manifest.push_back(static_cast<std::uint8_t>(accepts));
        const std::array known{std::pair{buyer, seller}, std::pair{seller, buyer}, std::pair{buyer, market},
            std::pair{buyer, substitute}, std::pair{substitute, buyer}};
        Campaign historical;
        ASSERT_TRUE(seed_inventory(historical, policy, 0, 8, 0, false, {}, 10, known));
        for (const auto actor : {buyer, seller, substitute}) {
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
        if (changes_recipient) {
            rule.version = 2;
            rule.alternative_count = 1;
            rule.alternatives.front() = {substitute, 2};
        }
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
        until(experiment, changes_recipient ? 11 : withdraws ? 9 : 8);
        if (withdraws) {
            U project{};
            for (U id = 1; id <= experiment.last_agenda_id(); ++id)
                if (const auto view = experiment.project(buyer, id);
                    view && view->state == initiative::ProjectState::waiting_for_response)
                    project = id;
            ASSERT_NE(project, 0u);
            const auto request = experiment.last_agenda_id() + 1;
            EXPECT_EQ(experiment.withdraw_project(request, outsider, project), authorization_required);
            ASSERT_EQ(experiment.withdraw_project(request, seller, project), completed);
            EXPECT_EQ(experiment.withdraw_project(request, seller, project), no_change);
        }
        const auto pending = experiment.serialize_once();
        ASSERT_FALSE(pending.empty());
        Campaign restored;
        ASSERT_EQ(restored.restore_initiative(pending, inventory_profile(), policy,
            spec, branch, config().limits), ok);
        until(restored, 28);
        until(experiment, 28);
        EXPECT_EQ(restored.serialize_once(), experiment.serialize_once());
        const auto stage = restored.activity(buyer, buyer);
        EXPECT_EQ(bool(stage), (accepts && !withdraws) || changes_recipient);
        if (stage) EXPECT_EQ(stage->state, CommitmentState::completed);
        if (changes_recipient) {
            EXPECT_FALSE(restored.activity(seller, seller));
            ASSERT_TRUE(restored.activity(substitute, substitute));
            EXPECT_EQ(restored.activity(substitute, substitute)->state, CommitmentState::completed);
            const auto checkpoint = restored.activity(substitute, substitute)->checkpoint;
            const auto contribution = restored.project_contribution(substitute, checkpoint);
            ASSERT_TRUE(contribution);
            EXPECT_EQ(contribution->role, 2u);
            EXPECT_EQ(contribution->checkpoint, checkpoint);
            EXPECT_FALSE(restored.project_contribution(seller, checkpoint));
            EXPECT_FALSE(restored.project_contribution(outsider, checkpoint));
        }
        EXPECT_EQ(restored.usage().objectives, 1u);
        EXPECT_EQ(restored.usage().active_states, 0u);
        unsigned visible{};
        for (U id = 1; id <= restored.last_agenda_id(); ++id) {
            const auto view = restored.project(buyer, id);
            EXPECT_FALSE(restored.project(outsider, id));
            if (!view) continue;
            ++visible;
            EXPECT_EQ(view->state, withdraws ? initiative::ProjectState::abandoned :
                (accepts || changes_recipient) ? initiative::ProjectState::achieved : initiative::ProjectState::rejected);
        }
        EXPECT_EQ(visible, 1u);
        if (accepts && !withdraws) {
            const auto canonical = restored.serialize_once();
            auto forged = canonical;
            // Tag, three causes, lifecycle flag, 30-byte body and response subtype.
            const std::array<std::uint8_t, 8> header{10, 3, 0, 30, 0, 0, 0, 6};
            const auto response = std::ranges::search(forged, header);
            ASSERT_FALSE(response.empty());
            const auto position = static_cast<std::size_t>(response.begin() - forged.begin()) + 36;
            ASSERT_LT(position, forged.size() - 4);
            ASSERT_EQ(forged[position], 1u);
            forged[position] = 2;
            const auto trailer = forged.size() - 4;
            const auto crc = corerpg::detail::save_checksum(std::span{forged}.first(trailer));
            for (unsigned byte = 0; byte < 4; ++byte)
                forged[trailer + byte] = static_cast<std::uint8_t>(crc >> (8 * byte));
            EXPECT_EQ(restored.restore_initiative(forged, inventory_profile(), policy, spec,
                branch, config().limits), CampaignArchiveStatus::invalid_timeline);
            EXPECT_EQ(restored.serialize_once(), canonical);
        }
    }
}

TEST(InitiativePersistence, LogisticsLeafUsesAccreditedReplenishmentAndKeepsStockSeparate) {
    auto policy = project_policy();
    auto spec = two_sessions();
    auto& task = spec.tasks.front();
    task.domain = initiative::Domain::logistics;
    task.operation = static_cast<unsigned>(freight::Operation::replenish);
    task.parameters = initiative::Replenishment{8, 1};
    spec.rules.front().root = task.id;
    spec.tasks.resize(1);
    spec.methods.clear();
    Campaign campaign;
    ASSERT_TRUE(pending_search(campaign, policy, spec));
    until(campaign, 25);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 0u);
    unsigned credited{};
    for (U id = 1; id <= campaign.last_agenda_id(); ++id)
        if (const auto receipt = campaign.logistics_receipt(buyer, id);
            receipt && receipt->act.operation == freight::Operation::replenish) {
            ++credited;
            EXPECT_EQ(receipt->receipt.state, TimedState::accepted);
            EXPECT_EQ(campaign.logistics_progress(buyer, id)->outstanding, 8u);
        }
    EXPECT_EQ(credited, 1u);
    EXPECT_EQ(campaign.usage().active_states, 0u);
    const auto drained = campaign.serialize_once();
    Campaign restored;
    ASSERT_EQ(restored.restore_initiative(drained, inventory_profile(), policy, spec,
        branch, config().limits), ok);
    EXPECT_EQ(restored.serialize_once(), drained);
}

TEST(InitiativePersistence, ReplenishmentWithDeliverySettlesOnlyAnAuthorizedOffer) {
    enum class Scenario { deliver, missing_offer, cancelled };
    for (const auto scenario : {Scenario::deliver, Scenario::missing_offer, Scenario::cancelled}) {
        SCOPED_TRACE(static_cast<int>(scenario));
        auto policy = project_policy();
        auto& manufacture = policy.autonomy_rules->procedures.back();
        auto finish = manufacture;
        finish.action = 7;
        finish.provenance += 1;
        manufacture.recipe_version = 1;
        manufacture.stages.front().operation = production::Operation::transform;
        manufacture.stages.front().materials = {{destination, 2, true}, {second_source, 1, false}};
        policy.autonomy_rules->procedures.push_back(finish);
        auto action = policy.autonomy_rules->catalog.back();
        action.action = 7;
        policy.autonomy_rules->catalog.push_back(action);
        auto spec = two_sessions();
        spec.tasks.front().domain = initiative::Domain::production;
        spec.tasks.push_back({3, 2, initiative::Domain::logistics,
            static_cast<unsigned>(freight::Operation::replenish), 1, false,
            initiative::Replenishment{8, 1, true}});
        spec.tasks.push_back({4, 1, initiative::Domain::activity, 7, 1, true});
        spec.methods.front().children = {{3, 0}, {1, 1}, {4, 2}};
        const std::array known{std::pair{buyer, destination}, std::pair{buyer, second_source}};
        Campaign historical;
        ASSERT_TRUE(seed_inventory(historical, policy, 0, 8, 0, false, {}, 10, known));
        auto enrollment = personal_fixture::gift(1, 1, 1, buyer, false);
        std::get<AgendaTransfer>(enrollment.payload).provenance = 97;
        ASSERT_EQ(historical.schedule(enrollment), completed);
        auto offer = operation(freight::Operation::offer);
        offer.scope = market;
        offer.peer = buyer;
        offer.expires = 35;
        offer.quantity = 8;
        offer.terms = scenario == Scenario::missing_offer ? 2 : 1;
        offer.lines = {{origin, destination, {}, 8}};
        ASSERT_EQ(historical.provision(2, 2, seller, offer), completed);
        until(historical, 2);
        ASSERT_EQ(historical.logistics_result(seller, 2), TimedState::accepted);

        Campaign world;
        Migration report{};
        ASSERT_EQ(world.enable_initiative(historical.serialize_once(), inventory_profile(), policy,
            spec, branch, report, config().limits), ok);
        auto demand = operation(freight::Operation::need);
        demand.scope = market;
        demand.account = destination;
        demand.quantity = 8;
        demand.terms = 1;
        ASSERT_EQ(world.provision(world.last_agenda_id() + 1, 3, buyer, demand), completed);
        until(world, 9);
        ASSERT_EQ(world.stock(buyer, destination)->remaining, 0u);
        U project{};
        for (U id = 1; id <= world.last_agenda_id(); ++id)
            if (world.project(buyer, id)) project = id;
        ASSERT_NE(project, 0u);
        EXPECT_EQ(world.project(buyer, project)->completed, 0u);
        if (scenario == Scenario::cancelled)
            ASSERT_EQ(world.cancel_project(world.last_agenda_id() + 1, buyer, project), completed);
        Campaign restored;
        ASSERT_EQ(restored.restore_initiative(world.serialize_once(), inventory_profile(), policy,
            spec, branch, config().limits), ok);
        until(restored, 40);
        until(world, 40);
        EXPECT_EQ(world.serialize_once(), restored.serialize_once());

        const bool delivered = scenario == Scenario::deliver;
        const auto summary = restored.project(buyer, project);
        ASSERT_TRUE(summary);
        EXPECT_EQ(summary->state, delivered ? initiative::ProjectState::achieved : initiative::ProjectState::abandoned);
        EXPECT_EQ(summary->completed, delivered ? 3u : 0u);
        EXPECT_EQ(restored.stock(buyer, origin)->remaining, delivered ? 2u : 10u);
        EXPECT_EQ(restored.stock(buyer, destination)->remaining, delivered ? 6u : 0u);
        EXPECT_EQ(restored.stock(buyer, second_source)->remaining, delivered ? 11u : 10u);
        unsigned settlements{};
        for (U id = 1; id <= restored.last_agenda_id(); ++id) {
            if (const auto receipt = restored.logistics_receipt(buyer, id);
                receipt && receipt->act.operation == freight::Operation::settle && receipt->receipt.state == TimedState::accepted) {
                ++settlements;
                EXPECT_EQ(receipt->act.root, 2u);
                EXPECT_EQ(restored.logistics_progress(buyer, receipt->act.prerequisite)->outstanding, 0u);
            }
        }
        EXPECT_EQ(settlements, delivered ? 1u : 0u);
    }
}

TEST(InitiativePersistence, InstitutionalProductionWaitsForAccreditedMaterialCompletion) {
    auto policy = project_policy();
    auto& procedure = policy.autonomy_rules->procedures.back();
    procedure.recipe_version = 1;
    procedure.automated = true;
    procedure.site = carrier;
    procedure.stages.front().operation = production::Operation::source;
    procedure.stages.front().materials = {{destination, 2, false}};
    const std::array known{std::pair{buyer, carrier}};
    Campaign historical;
    ASSERT_TRUE(seed_inventory(historical, policy, 0, 8, 0, false, {}, 10, known));
    auto enrollment = personal_fixture::gift(1, 1, 1, buyer, false);
    std::get<AgendaTransfer>(enrollment.payload).provenance = 97;
    ASSERT_EQ(historical.schedule(enrollment), completed);
    AgendaRequest register_site;
    register_site.actor = buyer;
    register_site.key = {1, AgendaClass::autonomous, 2};
    auto& operation = register_site.payload.emplace<AgendaCommitmentStep>().operation;
    operation.operation = CommitmentOperation::register_resource;
    operation.resource = carrier;
    operation.quantity = 1;
    operation.principal = 12;
    operation.authority = 7;
    operation.provenance = 98;
    ASSERT_EQ(historical.schedule(register_site), completed);
    until(historical, 1);
    auto spec = catalog();
    spec.rules.front().action = 3;
    spec.rules.front().kind = static_cast<U>(freight::Operation::need);
    spec.tasks.front().domain = initiative::Domain::organization;
    spec.tasks.front().operation = static_cast<unsigned>(organization::Operation::request_production);
    spec.tasks.front().parameters = initiative::ProductionOrder{carrier, 6};

    Campaign campaign;
    Migration report{};
    ASSERT_EQ(campaign.enable_initiative(historical.serialize_once(), inventory_profile(), policy, spec,
        branch, report, config().limits), ok);
    auto deficit = logistics_fixture::operation(freight::Operation::need);
    deficit.scope = market;
    deficit.account = destination;
    deficit.quantity = 8;
    deficit.terms = 1;
    ASSERT_EQ(campaign.provision(3, 3, buyer, deficit), completed);
    until(campaign, 9);
    EXPECT_EQ(campaign.stock(buyer, destination)->remaining, 0u);
    EXPECT_EQ(campaign.usage().active_states, 1u);
    const auto pending = campaign.serialize_once();
    Campaign restored;
    ASSERT_EQ(restored.restore_initiative(pending, inventory_profile(), policy, spec,
        branch, config().limits), ok);
    until(restored, 20);
    ASSERT_TRUE(restored.stock(buyer, destination));
    EXPECT_EQ(restored.stock(buyer, destination)->remaining, 2u);
    EXPECT_EQ(restored.usage().active_states, 0u);
    until(campaign, 20);
    EXPECT_EQ(restored.serialize_once(), campaign.serialize_once());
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
        auto follow_up = procedure;
        follow_up.action = 7;
        follow_up.recipe_version = 0;
        follow_up.provenance += 1;
        follow_up.stages = {{1, 2}};
        policy.autonomy_rules->procedures.push_back(follow_up);
        auto follow_up_choice = policy.autonomy_rules->catalog.back();
        follow_up_choice.action = 7;
        policy.autonomy_rules->catalog.push_back(follow_up_choice);
        policy.organization_rules->units[1].steward = seller;
        const std::array known{std::pair{buyer, origin}, std::pair{buyer, destination}, std::pair{buyer, market}};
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
        const bool review_required = value == 7;
        rule.review_required = review_required;
        spec.tasks.front().operation = 6;
        spec.tasks.front().domain = initiative::Domain::production;
        spec.rules.push_back({2, 1, 7, 4, market, {}, initiative::Trigger::experiment,
            static_cast<U>(production::Outcome::unfavorable), 2, 30, 6, 8});
        spec.tasks.push_back({2, 1, initiative::Domain::activity, 7, 1, true});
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
        until(restored, 28);
        until(experiment, 28);
        EXPECT_EQ(restored.serialize_once(), experiment.serialize_once());
        unsigned reviews{}, assays{}, projects{};
        for (U id = 1; id <= restored.last_agenda_id(); ++id) {
            if (const auto receipt = restored.material_receipt(buyer, id);
                receipt && receipt->batch.trial.measurement.is_valid()) {
                ++assays;
                EXPECT_EQ(receipt->receipt.intervention, static_cast<U>(expected));
                EXPECT_FALSE(restored.material_receipt(outsider, id));
            }
            if (const auto project = restored.project(buyer, id)) {
                ++projects;
                EXPECT_EQ(project->completed, 1u);
            }
            if (const auto outcome = restored.experiment_result(seller, id)) {
                ++reviews;
                EXPECT_EQ(*outcome, expected);
                EXPECT_FALSE(restored.experiment_result(outsider, id));
            }
        }
        EXPECT_EQ(assays, 1u);
        EXPECT_EQ(projects, value == 2 ? 2u : 1u);
        EXPECT_EQ(reviews, review_required ? 1u : 0u);
        EXPECT_EQ(restored.stock(buyer, origin)->remaining, 8u);
        EXPECT_EQ(restored.usage().active_states, 0u);
    }
}

} // namespace
