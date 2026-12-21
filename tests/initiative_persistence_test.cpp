#include "fixtures/initiative_active.hpp"

#include <gtest/gtest.h>
#include <corerpg/history.hpp>
#include "persistence_internal.hpp"
#include "psychology_internal.hpp"
#include <chrono>
#include <iostream>

namespace corerpg::psych {
struct InitiativeEvidence {
    static auto random(const Campaign& campaign) {
        const auto snapshot = Persistence::capture(campaign.root->world, campaign.root->rng);
        return std::pair{snapshot.master_seed, snapshot.streams};
    }
    static const AgendaRecord* record(const Campaign& campaign, std::uint64_t id) {
        return campaign.root->timeline.find(id);
    }
};
}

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
        const auto visible = campaign.decision_view(buyer, buyer);
        const auto recall = campaign.recall(buyer, buyer, {}, nullptr, 1);
        if (!visible || !recall || !recall->next) throw std::runtime_error("initiative decision projection");
        const auto next = campaign.recall(buyer, buyer, {}, &*recall->next, 64);
        if (!next) throw std::runtime_error("initiative decision cursor");
        const auto selected = autonomy::select(visible->options(), visible->tick);
        const auto objectives = campaign.social_view(buyer, buyer,
            {memory::Access::personal, memory::Use::owner, social::Kind::objectives}, nullptr, 1);
        if (!objectives) throw std::runtime_error("initiative objective projection");
        for (U id = 1; id <= campaign.last_agenda_id(); ++id)
            if (const auto view = campaign.project(buyer, id))
                return std::tuple{view->state, view->stages, view->completed, view->id,
                    campaign.last_agenda_id(), campaign.now(), visible->count, selected.choice, recall->items,
                    next->items, bool(next->next), std::vector(objectives->items().begin(), objectives->items().end()),
                    bool(objectives->next()), corerpg::psych::InitiativeEvidence::random(campaign)};
        throw std::runtime_error("initiative did not open");
    };
    const auto original = run(10, 1);
    EXPECT_EQ(run(37, 1), original);
    EXPECT_EQ(run(10, 1), original);
    EXPECT_EQ(std::get<0>(original), initiative::ProjectState::achieved);
    EXPECT_EQ(std::get<1>(original), 1u);
    EXPECT_EQ(std::get<1>(run(10, 2)), 2u);
}

TEST(InitiativePersistence, RememberedExperienceAndCurrentObligationIndependentlyRankInitiative) {
    auto policy = project_policy();
    auto& ai = policy.autonomy_rules->catalog;
    ai[1].weights = {};
    auto remembered = ai[1];
    remembered.action = 7;
    remembered.remembered_kind = 2;
    remembered.weights[static_cast<std::size_t>(autonomy::Signal::memory)] = 1;
    ai.push_back(remembered);
    auto duty = ai[1];
    duty.action = 8;
    duty.objective = 2;
    duty.obligation = 1;
    ai.push_back(duty);
    auto forbidden = remembered;
    forbidden.action = 9;
    forbidden.credential = FactKey{outsider};
    forbidden.weights[static_cast<std::size_t>(autonomy::Signal::memory)] = 100;
    ai.push_back(forbidden);
    policy.memory_rules->observe = [](const Input& input, std::optional<memory::Observation>& out) noexcept {
        const auto* transfer = personal_fixture::transfer(input.terminal.request);
        auto& observation = out.emplace();
        observation.kind = transfer && transfer->action_kind == 1 ? 2 : 1;
        observation.claim = {90, 2, 1, memory::Meaning::number, 1};
        observation.channel = memory::Channel::participation;
        observation.role = memory::Role::support;
        observation.observed = input.terminal.request.key.due;
        observation.confidence = 80;
        observation.relevance = 10;
        if (observation.kind == 2) observation.interpretation = transfer->magnitude == 1 ? 0 : 20;
        return true;
    };
    policy.social_rules->reserve = [](const AgendaRequest& event, EntityId) noexcept {
        const auto* transfer = personal_fixture::transfer(event);
        return transfer && transfer->action_kind == 3 ? social::Plan{0, 0, true} : social::Plan{};
    };
    policy.social_rules->evaluate = [](const social::Experience& input, social::Effects& effects) noexcept {
        if (input.now == 2) effects.objective = social::Change{0, {2, 0}};
        return true;
    };
    auto spec = two_sessions();
    spec.rules.front().root = 1;
    auto second = spec.rules.front();
    second.id = 2;
    second.action = 7;
    second.root = 2;
    spec.rules.push_back(second);
    auto third = second;
    third.id = 3;
    third.action = 8;
    third.root = 3;
    spec.rules.push_back(third);
    auto fourth = third;
    fourth.id = 4;
    fourth.action = 9;
    fourth.priority = 99;
    spec.rules.push_back(fourth);
    spec.tasks.push_back({3, 1, initiative::Domain::compound});
    spec.methods.push_back({2, 1, 3, 0, {{1, 0}, {1, 1}, {1, 2}}});
    for (const auto [positive_memory, obligation, expected] : std::array{
            std::tuple{false, false, 1u}, std::tuple{true, false, 2u}, std::tuple{false, true, 3u}}) {
        SCOPED_TRACE(expected);
        Campaign historical;
        ASSERT_TRUE(seed_inventory(historical, policy));
        auto enrollment = personal_fixture::gift(1, 1, 1, buyer, false);
        auto& effect = std::get<AgendaTransfer>(enrollment.payload);
        effect.provenance = 97;
        effect.magnitude = positive_memory ? 2 : 1;
        ASSERT_EQ(historical.schedule(enrollment), completed);
        if (obligation) {
            auto assignment = personal_fixture::gift(2, 2, 3, buyer, false);
            std::get<AgendaTransfer>(assignment.payload).provenance = 97;
            ASSERT_EQ(historical.schedule(assignment), completed);
        }
        until(historical, 2);
        Campaign campaign;
        Migration migration{};
        ASSERT_EQ(campaign.enable_initiative(historical.serialize_once(), inventory_profile(), policy,
            spec, branch, migration, config().limits), ok);
        auto demand = operation(freight::Operation::need);
        demand.scope = market;
        demand.account = destination;
        demand.quantity = 8;
        demand.terms = 1;
        ASSERT_EQ(campaign.provision(campaign.last_agenda_id() + 1, 3, buyer, demand), completed);
        until(campaign, 38);
        unsigned matched{};
        for (U id = 1; id <= campaign.last_agenda_id(); ++id)
            if (const auto project = campaign.project(buyer, id)) {
                ++matched;
                EXPECT_EQ(project->completed, expected);
                EXPECT_EQ(project->state, initiative::ProjectState::achieved);
            }
        EXPECT_EQ(matched, 1u);
    }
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

TEST(InitiativePersistence, PlayerProposesAndAnswersThroughCore) {
    using Answer = initiative::SocialResponse;
    for (const auto [outgoing, answer] : std::array{
            std::pair{true, std::optional<Answer>{}},
            std::pair{false, std::optional{Answer::accept}},
            std::pair{false, std::optional{Answer::decline}},
            std::pair{false, std::optional<Answer>{}}}) {
        SCOPED_TRACE(outgoing);
        SCOPED_TRACE(answer ? static_cast<unsigned>(*answer) : 0u);
        auto policy = project_policy();
        auto& procedure = policy.autonomy_rules->procedures.back();
        procedure.contact = autonomy::Contact::cooperation;
        procedure.participants = 2;
        // The player can accept despite the NPC callback veto. On the silent
        // path the callback would accept if the engine consulted it.
        if (outgoing)
            policy.autonomy_rules->consent = [](EntityId actor, EntityId, autonomy::Contact,
                                                const autonomy::Candidate&) noexcept { return actor != buyer; };
        else if (answer)
            policy.autonomy_rules->consent = [](EntityId actor, EntityId, autonomy::Contact,
                                                const autonomy::Candidate&) noexcept { return actor != seller; };
        policy.autonomy_rules->manifest.push_back(static_cast<std::uint8_t>(outgoing ? 1 : answer ? 2 : 3));
        const std::array known{std::pair{buyer, seller}, std::pair{seller, buyer}, std::pair{buyer, market}};
        Campaign historical;
        ASSERT_TRUE(seed_inventory(historical, policy, 0, 8, 0, false, {}, 10, known));
        for (const auto actor : {buyer, seller}) {
            auto enrollment = personal_fixture::gift(historical.last_agenda_id() + 1, 1, 1, actor, false);
            std::get<AgendaTransfer>(enrollment.payload).provenance = 97;
            ASSERT_EQ(historical.schedule(enrollment), completed);
        }
        until(historical, 1);
        auto spec = catalog();
        spec.player = outgoing ? buyer : seller;
        spec.rules.front() = {1, 1, outgoing ? 6u : 3u, 4, market, seller,
            outgoing ? initiative::Trigger::opportunity : initiative::Trigger::memory,
            outgoing ? 6u : 3u, 1, 40, 6, 8};
        spec.tasks.front() = {1, 1, initiative::Domain::activity, 6, 1, true};
        Campaign campaign;
        Migration migration{};
        ASSERT_EQ(campaign.enable_initiative(historical.serialize_once(), inventory_profile(), policy,
            spec, branch, migration, config().limits), ok);
        const auto first = campaign.last_agenda_id() + 1;
        if (outgoing) {
            EXPECT_EQ(campaign.propose_social(first, outsider, seller, 6), authorization_required);
            EXPECT_EQ(campaign.propose_social(first, buyer, outsider, 6), authorization_required);
            ASSERT_EQ(campaign.propose_social(first, buyer, seller, 6), completed);
            EXPECT_EQ(campaign.propose_social(first, buyer, seller, 6), no_change);
        } else {
            auto stimulus = personal_fixture::gift(first, 3, 3, seller, false);
            auto& effect = std::get<AgendaTransfer>(stimulus.payload);
            effect.source = buyer;
            effect.provenance = 97;
            stimulus.actor = buyer;
            stimulus.lifecycle->recipients = {buyer};
            ASSERT_EQ(campaign.schedule(stimulus), completed);
            until(campaign, 12);
            U project{};
            for (U id = first; id <= campaign.last_agenda_id(); ++id)
                if (campaign.project(buyer, id)) project = id;
            ASSERT_NE(project, 0u);
            const auto offer = campaign.social_proposal(seller, project);
            ASSERT_TRUE(offer);
            EXPECT_EQ(offer->initiator, buyer);
            EXPECT_EQ(offer->recipient, seller);
            EXPECT_TRUE(offer->awaiting_player);
            EXPECT_EQ(campaign.social_proposals(seller).items, std::vector{*offer});
            EXPECT_EQ(campaign.social_proposals(seller).total, 1u);
            EXPECT_EQ(campaign.social_proposals(seller).next, 0u);
            EXPECT_TRUE(campaign.social_proposals(seller, project).items.empty());
            EXPECT_EQ(campaign.social_proposals(seller, project).total, 1u);
            EXPECT_TRUE(campaign.social_proposals(outsider).items.empty());
            EXPECT_EQ(campaign.social_proposals(outsider).total, 0u);
            EXPECT_EQ(campaign.social_proposals(outsider).next, 0u);
            EXPECT_FALSE(campaign.social_proposal(outsider, project));
            EXPECT_FALSE(campaign.social_proposal(outsider, UINT64_MAX));
            if (!answer) {
                using Clock = std::chrono::steady_clock;
                const auto before = campaign.serialize_once();
                std::array<Clock::duration, 9> hidden{}, missing{};
                const auto measure = [&](U target) {
                    const auto start = Clock::now();
                    unsigned exposed{};
                    for (unsigned query = 0; query < 512; ++query)
                        exposed += campaign.social_proposal(outsider, target).has_value();
                    const auto elapsed = Clock::now() - start;
                    EXPECT_EQ(exposed, 0u);
                    return elapsed;
                };
                for (std::size_t sample = 0; sample < hidden.size(); ++sample) {
                    if (sample % 2) {
                        hidden[sample] = measure(project);
                        missing[sample] = measure(UINT64_MAX);
                    } else {
                        missing[sample] = measure(UINT64_MAX);
                        hidden[sample] = measure(project);
                    }
                }
                std::ranges::sort(hidden);
                std::ranges::sort(missing);
                const auto ns = [](Clock::duration elapsed) {
                    return std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
                };
                std::cout << "P34 observer 512 queries, median ns, hidden " << ns(hidden[4])
                          << ", nonexistent " << ns(missing[4]) << '\n';
                EXPECT_EQ(campaign.serialize_once(), before);
            }
            EXPECT_FALSE(campaign.activity(seller, seller));
            const auto id = campaign.last_agenda_id() + 1;
            EXPECT_EQ(campaign.respond_social(id, outsider, offer->id, offer->terms, Answer::accept),
                authorization_required);
            EXPECT_EQ(campaign.respond_social(id, seller, offer->id, offer->terms + 1, Answer::accept),
                authorization_required);
            Campaign revoked;
            ASSERT_EQ(revoked.restore_initiative(campaign.serialize_once(), inventory_profile(), policy,
                spec, branch, config().limits), ok);
            const std::array<typed::EntityTarget, 1> principals{seller};
            const std::array dependencies{buyer};
            const std::array<typed::CompositeEffect, 1> revoke{typed::ChangeObservation{
                seller, buyer, FactKind::existence, {}, {}, typed::StructuralChange::remove}};
            const auto revision = revoked.revision();
            ASSERT_EQ(revoked.apply({1, personal_fixture::campaign, revision + 100, 12, seller, 7,
                105, revision, 2, principals, dependencies, revoke}).status, typed::StateStatus::ok);
            EXPECT_FALSE(revoked.social_proposal(seller, project));
            const auto missing = revoked.social_proposals(seller);
            EXPECT_EQ(missing.total, 0u);
            EXPECT_EQ(missing.next, 0u);
            EXPECT_TRUE(missing.items.empty());
            EXPECT_EQ(revoked.respond_social(id, seller, offer->id, offer->terms, Answer::accept),
                authorization_required);
            if (answer) {
                ASSERT_EQ(campaign.respond_social(id, seller, offer->id, offer->terms, *answer), completed);
                EXPECT_EQ(campaign.respond_social(id, seller, offer->id, offer->terms, *answer), no_change);
                EXPECT_EQ(campaign.respond_social(id + 1, seller, offer->id, offer->terms, *answer),
                    authorization_required);
            }
        }
        const auto pending = campaign.serialize_once();
        ASSERT_FALSE(pending.empty());
        Campaign restored;
        auto different_player = spec;
        different_player.player = outsider;
        EXPECT_EQ(restored.restore_initiative(pending, inventory_profile(), policy,
            different_player, branch, config().limits), CampaignArchiveStatus::profile_incompatible);
        ASSERT_EQ(restored.restore_initiative(pending, inventory_profile(), policy,
            spec, branch, config().limits), ok);
        EXPECT_EQ(restored.serialize_once(), pending);
        until(campaign, 50);
        until(restored, 50);
        EXPECT_EQ(restored.serialize_once(), campaign.serialize_once());
        const auto expected = outgoing || answer == Answer::accept ? initiative::ProjectState::achieved :
            answer ? initiative::ProjectState::rejected : initiative::ProjectState::expired;
        unsigned projects{};
        for (U id = first; id <= restored.last_agenda_id(); ++id) {
            if (const auto project = restored.project(buyer, id)) {
                ++projects;
                EXPECT_EQ(project->state, expected);
                EXPECT_FALSE(restored.social_proposal(seller, id));
            }
        }
        EXPECT_EQ(projects, 1u);
        EXPECT_EQ(restored.usage().active_states, 0u);
        EXPECT_EQ(bool(restored.activity(seller, seller)), expected == initiative::ProjectState::achieved);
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

TEST(InitiativeVertical, WorkshopConsumesObservesTrainsReplenishesAndInstalls) {
    enum class Case { workshop, enough, hidden, insufficient };
    for (const auto scenario : {Case::workshop, Case::enough, Case::hidden, Case::insufficient}) {
        SCOPED_TRACE(static_cast<int>(scenario));
        auto policy = project_policy();
        auto& ai = *policy.autonomy_rules;
        const auto baseline = ai.catalog.back();
        const auto stage = ai.procedures.back();
        auto& use = ai.procedures.back();
        use.recipe_version = 1;
        use.stages.front().kind = 6;
        use.stages.front().operation = production::Operation::sink;
        use.stages.front().materials = {{destination, 1, true}};
        for (std::uint32_t action = 7; action <= 9; ++action) {
            auto choice = baseline;
            auto procedure = stage;
            choice.action = procedure.action = action;
            if (action == 7) {
                choice.competence = 6;
                choice.minimum_competence = 7;
            }
            procedure.provenance += action - 6;
            ai.catalog.push_back(choice);
            ai.procedures.push_back(procedure);
        }
        auto& collaboration = ai.procedures[ai.procedures.size() - 3];
        collaboration.contact = autonomy::Contact::cooperation;
        collaboration.participants = 2;
        auto& make = ai.procedures[ai.procedures.size() - 2];
        make.recipe_version = 1;
        make.stages.front().kind = 8;
        make.stages.front().operation = production::Operation::transform;
        make.stages.front().materials = {{destination, 2, true}, {second_source, 1, false}};
        auto& install = ai.procedures.back();
        install.recipe_version = 1;
        install.stages.front().kind = 9;
        install.stages.front().operation = production::Operation::sink;
        install.stages.front().materials = {{second_source, 1, true}};
        ai.permit = [](const WorldState& state, EntityId actor, const autonomy::Key& action, U) noexcept {
            if (action.action != 3 || actor != buyer) return true;
            const auto quantity = typed::TypedState::property(state, destination, products::quantity);
            const auto* scalar = quantity.value ? std::get_if<typed::ScalarValue>(&*quantity.value) : nullptr;
            const auto* value = scalar ? std::get_if<typed::UnsignedValue>(scalar) : nullptr;
            return value && value->amount.value() < 4;
        };
        ai.consent = [](EntityId actor, EntityId initiator, autonomy::Contact,
                        const autonomy::Candidate& option) noexcept {
            return option.key.action != 7 || actor == initiator || actor == substitute;
        };
        const auto training_effect = [](const Input& input, Proposal& changes) noexcept {
            if (!continuity_fixture::outlook<continuity_fixture::Applicants::one>(input, changes)) return false;
            if (changes.enrollment && input.recipient != substitute) changes.values[5].amount = 7;
            return true;
        };
        policy.propose = training_effect;
        policy.authorize = [](const WorldState& world, const AgendaRequest& request, const AgendaRecord* prior) noexcept {
            const auto* effect = personal_fixture::transfer(request);
            if (effect && effect->provenance == 97) return true;
            return (effect && effect->provenance == 17 && effect->authority == 7 && effect->principal == 12 &&
                effect->debit == "stock" && effect->credit == "stock") ||
                personal_fixture::authorize(world, request, prior);
        };
        auto spec = two_sessions();
        spec.rules.front() = {1, 2, 3, 1, market, destination, initiative::Trigger::activity, 25, 2, 100, 8, 8};
        auto& rule = spec.rules.front();
        rule.alternative_count = 1;
        rule.alternatives.front() = {substitute, 3};
        spec.tasks.front() = {1, 2, initiative::Domain::activity, 7, 1, true, initiative::ParticipantOption{seller, 2}};
        spec.tasks.push_back({3, 2, initiative::Domain::logistics, static_cast<unsigned>(freight::Operation::replenish),
            1, false, initiative::Replenishment{8, 1, true}});
        spec.tasks.push_back({4, 1, initiative::Domain::production, 8, 1, true});
        spec.tasks.push_back({5, 1, initiative::Domain::production, 9, 1, true});
        spec.methods.front().children = {{1, 0}, {3, 1}, {4, 2}, {5, 4}};
        std::vector<std::pair<EntityId, EntityId>> known{{buyer, destination}, {buyer, second_source},
            {buyer, seller}, {seller, buyer}, {buyer, substitute}, {substitute, buyer}, {substitute, seller}};
        if (scenario != Case::hidden) known.emplace_back(buyer, market);
        for (const auto actor : {buyer, carrier, substitute, stranger, candidate}) {
            known.emplace_back(actor, reporter);
            for (const auto other : {buyer, carrier, substitute, stranger, candidate})
                if (actor != other) known.emplace_back(actor, other);
        }
        Campaign historical;
        ASSERT_TRUE(seed_inventory(historical, policy, scenario == Case::enough ? 9 : 1,
            8, 0, false, {}, 0, known));
        const std::array residents{buyer, seller, carrier, substitute, stranger, candidate};
        for (const auto actor : residents) {
            auto input = personal_fixture::gift(historical.last_agenda_id() + 1, 1, 1, actor, false);
            auto& effect = std::get<AgendaTransfer>(input.payload);
            effect.provenance = 97;
            if (actor == effect.source) input.actor = effect.source = buyer;
            ASSERT_EQ(historical.schedule(input), completed);
        }
        AgendaRequest school;
        school.key = {2, AgendaClass::autonomous, historical.last_agenda_id() + 1};
        school.actor = carrier;
        school.payload.emplace<AgendaCommitmentStep>().operation = {
            .operation = CommitmentOperation::register_resource, .resource = reporter, .quantity = 2,
            .principal = 12, .authority = 7, .provenance = 90};
        ASSERT_EQ(historical.schedule(school), completed);
        for (const auto actor : {buyer, carrier, substitute, stranger, candidate})
            queue(historical, 3, reporter, {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1});
        const auto assessment = queue(historical, 3, reporter, {Op::assess, workshop_unit, carrier, {}, 3, 0, 9});
        queue(historical, 3, reporter, {Op::certify, workshop_unit, carrier, {}, assessment, 0, qualification});
        queue(historical, 3, reporter, {Op::appoint, lead_post, carrier, {}, 0, 0, 0, {3, 150}});
        auto offer = operation(freight::Operation::offer);
        offer.scope = market;
        offer.peer = buyer;
        offer.expires = 95;
        offer.quantity = 8;
        offer.terms = scenario == Case::insufficient ? 2 : 1;
        offer.lines = {{origin, destination, {}, 8}};
        const auto offer_id = historical.last_agenda_id() + 1;
        ASSERT_EQ(historical.provision(offer_id, 3, seller, offer), completed);
        until(historical, 3);
        ASSERT_EQ(historical.logistics_result(seller, offer_id), TimedState::accepted);
        Campaign world;
        Migration migration{};
        ASSERT_EQ(world.enable_initiative(historical.serialize_once(), inventory_profile(), policy,
            spec, branch, migration, config().limits), ok);
        queue(world, 4, reporter, {Op::audit_unit, enterprise});
        // The only operational input is ordinary use of the workshop.
        ASSERT_EQ(world.wake(buyer, world.last_agenda_id() + 1, 22, DecisionTrigger::opportunity, 0, 6), completed);
        until(world, 96);
        unsigned projects{}, manufactured{}, installed{}, ordinary{};
        for (U id = offer_id + 1; id <= world.last_agenda_id(); ++id) {
            if (const auto project = world.project(buyer, id)) {
                ++projects;
                EXPECT_EQ(project->state, scenario == Case::workshop ?
                    initiative::ProjectState::achieved : initiative::ProjectState::abandoned);
                EXPECT_EQ(project->completed, scenario == Case::workshop ? 4u : 1u);
            }
            if (const auto receipt = world.material_receipt(buyer, id)) {
                ordinary += receipt->batch.recipe == 6;
                manufactured += receipt->batch.recipe == 8;
                installed += receipt->batch.recipe == 9;
            }
        }
        EXPECT_EQ(ordinary, 1u);
        EXPECT_EQ(manufactured, scenario == Case::workshop ? 1u : 0u);
        EXPECT_EQ(installed, manufactured);
        EXPECT_EQ(projects, scenario == Case::workshop || scenario == Case::insufficient ? 1u : 0u);
        EXPECT_EQ(world.stock(buyer, origin)->remaining, scenario == Case::workshop ? 2u : 10u);
        EXPECT_EQ(world.stock(buyer, destination)->remaining, scenario == Case::workshop ? 6u :
            scenario == Case::enough ? 8u : 0u);
        EXPECT_EQ(world.stock(buyer, second_source)->remaining, 0u);
        if (scenario == Case::workshop) {
            const auto status = world.staffing_report(reporter, lead_post);
            ASSERT_TRUE(status && status->call);
            const auto training = world.training_record(substitute, status->call, substitute);
            ASSERT_TRUE(training);
            EXPECT_EQ(training->outcome, org::CourseOutcome::passed);
            const auto participation = world.activity(substitute, substitute);
            ASSERT_TRUE(participation);
            const auto credit = world.project_contribution(substitute, participation->checkpoint);
            ASSERT_TRUE(credit);
            EXPECT_EQ(credit->role, 3u);
            EXPECT_FALSE(world.project_contribution(seller, participation->checkpoint));
        }
    }
}

TEST(InitiativeVertical, Uda08ContentionRefusalAlternateAndRememberedEncounter) {
    const auto spec = coexistence_catalog();
    for (const bool remember : {false, true}) {
        SCOPED_TRACE(remember);
        const auto policy = coexistence_policy(remember);
        Campaign world;
        ASSERT_TRUE(coexistence_start(world, policy, spec));
        std::array<Bytes, 3> cuts;
        U meeting{}, checkpoint{};
        for (U tick = 3; tick <= 60; ++tick) {
            until(world, tick, 7);
            for (U id = 1; id <= world.last_agenda_id(); ++id) {
                if (const auto p = world.project(buyer, id); p && p->object == seller && !meeting) meeting = id;
                EXPECT_FALSE(world.project(outsider, id));
            }
            if (meeting && cuts[0].empty()) {
                const auto offer = world.social_proposal(seller, meeting);
                if (offer) cuts[0] = world.capture().serialize();
            }
            const auto encounter = world.activity(substitute, substitute);
            if (encounter && encounter->state == CommitmentState::active && cuts[1].empty()) {
                ASSERT_TRUE(world.availability(candidate));
                EXPECT_EQ(world.availability(candidate)->reserved, 1u);
                cuts[1] = world.capture().serialize();
            }
            if (encounter && encounter->checkpoint && !checkpoint) {
                checkpoint = encounter->checkpoint;
                cuts[2] = world.capture().serialize();
            }
        }
        unsigned follow_ups{}, conflicting{};
        for (U id = 1; id <= world.last_agenda_id(); ++id) {
            if (id > meeting) {
                if (const auto next = world.project(buyer, id)) {
                    ++follow_ups;
                    EXPECT_EQ(next->state, initiative::ProjectState::achieved);
                    EXPECT_EQ(next->completed, remember ? 2u : 1u);
                }
            }
            if (const auto rival = world.project(carrier, id)) {
                ++conflicting;
                EXPECT_EQ(rival->state, initiative::ProjectState::abandoned);
                EXPECT_EQ(rival->completed, 0u);
            }
        }
        ASSERT_TRUE(world.project(buyer, meeting));
        EXPECT_EQ(world.project(buyer, meeting)->state, initiative::ProjectState::achieved);
        EXPECT_EQ(follow_ups, 1u);
        EXPECT_EQ(conflicting, 1u);
        EXPECT_EQ(world.availability(candidate)->reserved, 0u);
        ASSERT_NE(checkpoint, 0u);
        const auto owner = world.project_contribution(buyer, checkpoint);
        const auto alternative = world.project_contribution(substitute, checkpoint);
        ASSERT_TRUE(owner && alternative);
        EXPECT_EQ(owner->role, 1u);
        EXPECT_EQ(alternative->role, 2u);
        EXPECT_FALSE(world.project_contribution(seller, checkpoint));
        EXPECT_FALSE(world.project_contribution(carrier, checkpoint));
        const auto final = world.serialize_once();
        for (const auto& cut : cuts) {
            ASSERT_FALSE(cut.empty());
            Campaign restored;
            ASSERT_EQ(restored.restore_initiative(cut, inventory_profile(), policy, spec, branch, config().limits), ok);
            EXPECT_EQ(restored.serialize_once(), cut);
            until(restored, 60, 1);
            EXPECT_EQ(restored.serialize_once(), final);
        }

        Campaign acknowledging;
        ASSERT_EQ(acknowledging.restore_initiative(cuts[1], inventory_profile(), policy, spec, branch,
            config().limits), ok);
        Bytes uncredited;
        for (unsigned step = 0; step < 128; ++step) {
            const auto part = acknowledging.advance(60, {1, 64, 64, 64});
            ASSERT_EQ(part.status, action_limit);
            const auto pending = acknowledging.pending();
            if (pending && pending->terminal.request.key.id == checkpoint && pending->cursor.recipient == 1) {
                EXPECT_EQ(pending->recipient, buyer);
                uncredited = acknowledging.capture().serialize();
                break;
            }
        }
        ASSERT_FALSE(uncredited.empty());
        ASSERT_EQ(acknowledging.restore_initiative(uncredited, inventory_profile(), policy, spec, branch,
            config().limits), ok);
        until(acknowledging, 60);
        EXPECT_EQ(acknowledging.serialize_once(), final);

        Campaign withdrawn;
        ASSERT_EQ(withdrawn.restore_initiative(cuts[2], inventory_profile(), policy, spec, branch, config().limits), ok);
        const auto control = withdrawn.last_agenda_id() + 1;
        ASSERT_EQ(withdrawn.withdraw_project(control, substitute, meeting), completed);
        until(withdrawn, 60);
        ASSERT_TRUE(withdrawn.project(buyer, meeting));
        EXPECT_EQ(withdrawn.project(buyer, meeting)->state, initiative::ProjectState::abandoned);
        EXPECT_TRUE(withdrawn.project_contribution(substitute, checkpoint));
        EXPECT_EQ(withdrawn.availability(candidate)->reserved, 0u);
        EXPECT_EQ(withdrawn.activity(substitute, substitute)->checkpoint, checkpoint);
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

TEST(InitiativePersistence, RevokedTrialPermitRejectsAdmittedCheckpointWithoutScienceOrConsumption) {
    auto policy = project_policy();
    auto& procedure = policy.autonomy_rules->procedures.back();
    procedure.recipe_version = 1;
    procedure.stages.front().operation = production::Operation::sink;
    procedure.stages.front().materials = {{origin, 2, true}};
    procedure.stages.front().trial = {destination, 3, 7};
    // The pack's trial permit is a separate fact from instrument or stock access.
    policy.autonomy_rules->permit = [](const WorldState& state, EntityId actor,
                                       const autonomy::Key& action, U) noexcept {
        return action.action != 6 || std::ranges::any_of(state.knowledge_of(actor), [](const auto& entry) {
            return entry.fact.key == FactKey{candidate} && entry.fact.present;
        });
    };
    policy.organization_rules->units[1].steward = seller;
    const std::array known{std::pair{buyer, origin}, std::pair{buyer, destination},
        std::pair{buyer, market}, std::pair{buyer, candidate}};
    Campaign historical;
    ASSERT_TRUE(seed_inventory(historical, policy, 7, 8, 0, false, {}, 10, known));
    auto entrance = personal_fixture::gift(1, 1, 1, buyer, false);
    std::get<AgendaTransfer>(entrance.payload).provenance = 97;
    ASSERT_EQ(historical.schedule(entrance), completed);
    until(historical, 1);
    auto spec = catalog();
    spec.rules.front().action = 3;
    spec.rules.front().kind = static_cast<U>(freight::Operation::need);
    spec.rules.front().window = 40;
    spec.rules.front().review_required = true;
    spec.tasks.front() = {1, 1, initiative::Domain::production, 6, 1, true};
    Campaign revoked;
    Migration migration{};
    ASSERT_EQ(revoked.enable_initiative(historical.serialize_once(), inventory_profile(), policy,
        spec, branch, migration, config().limits), ok);
    auto observation = operation(freight::Operation::need);
    observation.scope = market;
    observation.account = destination;
    observation.quantity = 8;
    observation.terms = 1;
    ASSERT_EQ(revoked.provision(revoked.last_agenda_id() + 1, 3, buyer, observation), completed);
    for (U tick = 4; tick <= 11; ++tick) {
        until(revoked, tick);
        const auto activity = revoked.activity(buyer, buyer);
        if (activity && activity->state == CommitmentState::active) break;
    }
    const auto activity = revoked.activity(buyer, buyer);
    ASSERT_TRUE(activity);
    ASSERT_EQ(activity->state, CommitmentState::active);
    ASSERT_EQ(activity->checkpoint, 0u);
    const auto reserved = revoked.stock(buyer, origin);
    ASSERT_TRUE(reserved);
    ASSERT_EQ(reserved->remaining, 10u);
    ASSERT_EQ(reserved->reserved, 2u);

    using Evidence = corerpg::psych::InitiativeEvidence;
    U checkpoint{}, due{}, project{};
    for (U id = 1; id <= revoked.last_agenda_id(); ++id) {
        if (revoked.project(buyer, id)) {
            ASSERT_EQ(project, 0u);
            project = id;
        }
        const auto* record = Evidence::record(revoked, id);
        const auto* step = record ? std::get_if<AgendaCommitmentStep>(&record->request.payload) : nullptr;
        if (step && step->batch() && step->batch()->trial.measurement == destination) {
            ASSERT_EQ(checkpoint, 0u);
            ASSERT_EQ(record->receipt.state, TimedState::pending);
            checkpoint = id;
            due = record->request.key.due;
        }
    }
    ASSERT_NE(project, 0u);
    ASSERT_NE(checkpoint, 0u);
    const auto revoked_at = revoked.now();
    ASSERT_LT(revoked_at, due);
    Campaign permitted;
    ASSERT_EQ(permitted.restore_initiative(revoked.serialize_once(), inventory_profile(), policy,
        spec, branch, config().limits), ok);

    const std::array<typed::EntityTarget, 1> principals{buyer};
    const std::array dependencies{candidate};
    const std::array<typed::CompositeEffect, 1> effects{typed::ChangeObservation{
        buyer, candidate, FactKind::existence, {}, {}, typed::StructuralChange::remove}};
    const auto revision = revoked.revision();
    ASSERT_EQ(revoked.apply({1, personal_fixture::campaign, revision + 100, 12, buyer, 7,
        105, revision, 2, principals, dependencies, effects}).status, typed::StateStatus::ok);
    ASSERT_EQ(revoked.now(), revoked_at);
    ASSERT_EQ(Evidence::record(revoked, checkpoint)->receipt.state, TimedState::pending);

    until(permitted, 28);
    const auto control = permitted.material_receipt(buyer, checkpoint);
    ASSERT_TRUE(control);
    ASSERT_EQ(control->receipt.state, TimedState::accepted);
    EXPECT_EQ(control->receipt.intervention, static_cast<U>(production::Outcome::favorable));
    ASSERT_TRUE(permitted.stock(buyer, origin));
    EXPECT_EQ(permitted.stock(buyer, origin)->remaining, 8u);
    unsigned control_reviews{};
    for (U id = 1; id <= permitted.last_agenda_id(); ++id)
        if (const auto outcome = permitted.experiment_result(seller, id)) {
            ++control_reviews;
            EXPECT_EQ(*outcome, production::Outcome::favorable);
        }
    EXPECT_EQ(control_reviews, 1u);

    until(revoked, 28);
    const auto* rejected = Evidence::record(revoked, checkpoint);
    ASSERT_TRUE(rejected);
    EXPECT_EQ(rejected->receipt.state, TimedState::rejected);
    EXPECT_EQ(rejected->receipt.rejection, ActionRejection::precondition_failed);
    EXPECT_EQ(rejected->receipt.revision_before, rejected->receipt.revision_after);
    EXPECT_EQ(rejected->receipt.intervention, 0u);
    const auto balance = revoked.stock(buyer, origin);
    ASSERT_TRUE(balance);
    EXPECT_EQ(balance->remaining, reserved->remaining);
    EXPECT_EQ(balance->reserved, 0u);
    EXPECT_FALSE(revoked.material_receipt(buyer, checkpoint));
    EXPECT_FALSE(revoked.project_contribution(buyer, checkpoint));
    for (U id = 1; id <= revoked.last_agenda_id(); ++id)
        EXPECT_FALSE(revoked.experiment_result(seller, id));
    const auto closed = revoked.project(buyer, project);
    ASSERT_TRUE(closed);
    EXPECT_EQ(closed->state, initiative::ProjectState::abandoned);
    EXPECT_EQ(closed->completed, 0u);
    std::cout << "P35 project=" << project << " checkpoint=" << checkpoint
              << " revoked_at=" << revoked_at << " due=" << due
              << " stock_before=" << reserved->remaining << " stock_after=" << balance->remaining
              << " reserved_before=" << reserved->reserved << " reserved_after=" << balance->reserved
              << " measurement=" << rejected->receipt.intervention
              << " control_stock=" << permitted.stock(buyer, origin)->remaining
              << " control_reviews=" << control_reviews << '\n';
}

TEST(InitiativePersistence, SharedScienceProjectReviewsThreeDistinctTrialsAfterRestore) {
    auto policy = project_policy();
    auto& ai = *policy.autonomy_rules;
    const auto candidate = ai.catalog.back();
    const auto session = ai.procedures.back();
    ai.catalog.pop_back();
    ai.procedures.pop_back();
    const std::array meters{destination, second_source, seller_money};
    for (unsigned index = 0; index < meters.size(); ++index) {
        auto action = candidate;
        auto trial = session;
        action.action = trial.action = 6 + index;
        trial.provenance = 25 + index;
        trial.contact = autonomy::Contact::cooperation;
        trial.participants = 2;
        trial.recipe_version = 1;
        trial.stages.front().operation = production::Operation::sink;
        trial.stages.front().materials = {{origin, 2, true}};
        trial.stages.front().trial = {meters[index], 3, 7};
        ai.catalog.push_back(action);
        ai.procedures.push_back(trial);
    }
    policy.organization_rules->units[1].steward = substitute;
    const std::array known{std::pair{buyer, seller}, std::pair{seller, buyer}, std::pair{buyer, market},
        std::pair{buyer, origin}, std::pair{seller, origin}, std::pair{buyer, destination},
        std::pair{seller, destination}, std::pair{buyer, second_source}, std::pair{seller, second_source},
        std::pair{buyer, seller_money}, std::pair{seller, seller_money}};
    Campaign historical;
    ASSERT_TRUE(seed_inventory(historical, policy, 2, 8, 7, false, {}, 5, known));
    for (const auto actor : {buyer, seller}) {
        auto enrollment = personal_fixture::gift(historical.last_agenda_id() + 1, 1, 1, actor, false);
        std::get<AgendaTransfer>(enrollment.payload).provenance = 97;
        ASSERT_EQ(historical.schedule(enrollment), completed);
    }
    until(historical, 1);
    auto spec = catalog();
    spec.rules.front() = {1, 1, 3, 4, market, seller, initiative::Trigger::memory, 3, 4, 100, 6, 8, true};
    spec.tasks = {{1, 1, initiative::Domain::production, 6, 1, true},
        {2, 1, initiative::Domain::production, 7, 1, true},
        {3, 1, initiative::Domain::production, 8, 1, true}, {4, 1, initiative::Domain::compound}};
    spec.methods = {{1, 1, 4, 0, {{1, 0}, {2, 1}, {3, 2}}}};
    Campaign world;
    Migration report{};
    ASSERT_EQ(world.enable_initiative(historical.serialize_once(), inventory_profile(), policy,
        spec, branch, report, config().limits), ok);
    auto observation = personal_fixture::gift(world.last_agenda_id() + 1, 3, 3, seller, false);
    auto& evidence = std::get<AgendaTransfer>(observation.payload);
    evidence.source = buyer;
    evidence.provenance = 97;
    observation.actor = buyer;
    observation.lifecycle->recipients = {buyer};
    ASSERT_EQ(world.schedule(observation), completed);

    std::array<Bytes, 3> cuts;
    for (U tick = 4; tick <= 70; ++tick) {
        until(world, tick);
        const auto balance = world.stock(buyer, origin)->remaining;
        ASSERT_GE(balance, 4u);
        ASSERT_EQ(balance % 2, 0u);
        if (balance == 10) continue;
        auto& cut = cuts[(8 - balance) / 2];
        if (!cut.empty()) continue;
        cut = world.serialize_once();
        ASSERT_FALSE(cut.empty());
        const auto work = world.activity(buyer, buyer);
        ASSERT_TRUE(work);
        EXPECT_TRUE(world.material_receipt(buyer, work->checkpoint));
        for (U id = work->checkpoint; id <= world.last_agenda_id(); ++id)
            EXPECT_FALSE(world.experiment_result(substitute, id));
    }
    const auto final = world.serialize_once();
    for (const auto& cut : cuts) {
        ASSERT_FALSE(cut.empty());
        Campaign restored;
        ASSERT_EQ(restored.restore_initiative(cut, inventory_profile(), policy, spec, branch, config().limits), ok);
        EXPECT_EQ(restored.capture().serialize(), cut);
        until(restored, 70);
        EXPECT_EQ(restored.serialize_once(), final);
    }
    const std::array outcomes{production::Outcome::unfavorable, production::Outcome::inconclusive,
        production::Outcome::favorable};
    unsigned checkpoints{}, reviews{}, projects{};
    U first_trial{};
    for (U id = 1; id <= world.last_agenda_id(); ++id) {
        if (const auto receipt = world.material_receipt(buyer, id); receipt && receipt->batch.trial.measurement.is_valid()) {
            if (!first_trial) first_trial = id;
            ASSERT_LT(checkpoints, outcomes.size());
            EXPECT_EQ(receipt->batch.trial.measurement, meters[checkpoints]);
            EXPECT_EQ(receipt->receipt.intervention, static_cast<U>(outcomes[checkpoints]));
            ASSERT_EQ(receipt->batch.movements.size(), 1u);
            EXPECT_EQ(receipt->batch.movements.front().quantity, 2u);
            EXPECT_TRUE(world.project_contribution(buyer, id));
            EXPECT_TRUE(world.project_contribution(seller, id));
            EXPECT_FALSE(world.project_contribution(substitute, id));
            EXPECT_FALSE(world.material_receipt(substitute, id));
            EXPECT_FALSE(world.material_receipt(outsider, id));
            ++checkpoints;
        }
        if (const auto outcome = world.experiment_result(substitute, id)) {
            ASSERT_LT(reviews, outcomes.size());
            EXPECT_EQ(*outcome, outcomes[reviews++]);
            EXPECT_FALSE(world.experiment_result(buyer, id));
            EXPECT_FALSE(world.experiment_result(seller, id));
        }
        if (const auto project = world.project(buyer, id)) {
            ++projects;
            EXPECT_EQ(project->state, initiative::ProjectState::achieved);
            EXPECT_EQ(project->completed, 3u);
        }
    }
    EXPECT_EQ(checkpoints, 3u);
    EXPECT_EQ(reviews, 3u);
    EXPECT_EQ(projects, 1u);
    EXPECT_EQ(world.usage().active_states, 0u);
    EXPECT_EQ(world.stock(buyer, origin)->remaining, 4u);
    ASSERT_TRUE(first_trial);
    const auto duplicate = queue(world, 71, substitute, {Op::review_experiment, market, {}, {}, first_trial});
    const auto participant_review = queue(world, 71, seller, {Op::review_experiment, market, {}, {}, first_trial});
    until(world, 72);
    EXPECT_EQ(world.organization_result(substitute, duplicate), denied);
    EXPECT_EQ(world.organization_result(seller, participant_review), denied);
    EXPECT_EQ(world.stock(buyer, origin)->remaining, 4u);
    EXPECT_EQ(world.usage().active_states, 0u);
}

TEST(InitiativeVertical, StationObservationSuppliesCollectiveTrialAndChoosesFollowUp) {
    enum class Condition { ready, no_supply, no_site, uncalibrated, invalid_measurement, unqualified };
    for (const auto [meter, condition] : std::array{
            std::pair{2u, Condition::ready}, std::pair{5u, Condition::ready}, std::pair{7u, Condition::ready},
            std::pair{7u, Condition::no_supply}, std::pair{7u, Condition::no_site},
            std::pair{7u, Condition::uncalibrated}, std::pair{7u, Condition::invalid_measurement},
            std::pair{7u, Condition::unqualified}}) {
        SCOPED_TRACE(meter);
        SCOPED_TRACE(static_cast<int>(condition));
        const auto successful = condition == Condition::ready;
        const auto delivered = successful || condition == Condition::invalid_measurement;
        auto policy = project_policy();
        auto& ai = *policy.autonomy_rules;
        ai.initial_site = [](EntityId) noexcept { return reporter; };
        const auto initial = ai.procedures.back();
        auto& observation = ai.procedures.back();
        observation.recipe_version = 1;
        observation.stages.front().operation = production::Operation::sink;
        observation.stages.front().materials = {{destination, 1, true}};
        for (std::uint32_t action = 7; action <= 9; ++action) {
            auto option = ai.catalog.front();
            auto method = initial;
            option.action = method.action = action;
            method.provenance += action - 6;
            if (action == 7) {
                option.credential = FactKey{reserve_supervisor};
                option.competence = 6;
                option.minimum_competence = condition == Condition::unqualified ? 8 : 6;
                method.contact = autonomy::Contact::cooperation;
                method.participants = 2;
                method.site = reporter;
                method.equipment = candidate;
                method.recipe_version = 1;
                method.stages.front().operation = production::Operation::sink;
                method.stages.front().materials = {{destination, 2, true}};
                method.stages.front().trial = {condition == Condition::invalid_measurement ? candidate : second_source, 3, 7};
            } else if (action == 9) {
                method.stages.push_back(method.stages.front());
            }
            ai.catalog.push_back(option);
            ai.procedures.push_back(method);
        }
        policy.organization_rules->units[1].steward = substitute;
        auto spec = two_sessions();
        spec.rules.front() = {1, 1, 3, 1, market, destination, initiative::Trigger::activity, 25, 2, 60, 6, 8, true};
        spec.tasks.front() = {1, 2, initiative::Domain::production, 7, 1, true, initiative::ParticipantOption{seller, 2}};
        spec.tasks.push_back({3, 2, initiative::Domain::logistics, static_cast<unsigned>(freight::Operation::replenish),
            1, false, initiative::Replenishment{8, 1, true}});
        spec.methods.front().children = {{3, 0}, {1, 1}};
        spec.tasks.push_back({4, 1, initiative::Domain::activity, 8, 1, true});
        spec.tasks.push_back({5, 1, initiative::Domain::activity, 9, 1, true});
        spec.rules.push_back({2, 1, 8, 4, market, second_source, initiative::Trigger::experiment,
            static_cast<U>(production::Outcome::unfavorable), 4, 40, 6, 8});
        spec.rules.push_back({3, 1, 9, 4, market, second_source, initiative::Trigger::experiment,
            static_cast<U>(production::Outcome::inconclusive), 5, 40, 6, 8});
        std::vector<std::pair<EntityId, EntityId>> known{std::pair{buyer, market}, std::pair{buyer, destination},
            std::pair{buyer, second_source}, std::pair{buyer, seller}, std::pair{seller, buyer},
            std::pair{seller, destination}, std::pair{seller, second_source}, std::pair{buyer, candidate},
            std::pair{seller, candidate}};
        if (condition != Condition::uncalibrated) {
            known.emplace_back(buyer, reserve_supervisor);
            known.emplace_back(seller, reserve_supervisor);
        }
        Campaign historical;
        ASSERT_TRUE(seed_inventory(historical, policy, 1, 8, 0, false, {}, meter, known));
        for (const auto actor : {buyer, seller}) {
            auto enrollment = personal_fixture::gift(historical.last_agenda_id() + 1, 1, 1, actor, false);
            std::get<AgendaTransfer>(enrollment.payload).provenance = 97;
            ASSERT_EQ(historical.schedule(enrollment), completed);
        }
        for (const auto resource : {reporter, candidate}) {
            if (resource == reporter && condition == Condition::no_site) continue;
            AgendaRequest facility;
            facility.key = {2, AgendaClass::autonomous, historical.last_agenda_id() + 1};
            facility.actor = buyer;
            facility.payload.emplace<AgendaCommitmentStep>().operation = {
                .operation = CommitmentOperation::register_resource, .resource = resource,
                .quantity = resource == reporter ? 2u : 1u,
                .principal = 12, .authority = 7, .provenance = 90};
            ASSERT_EQ(historical.schedule(facility), completed);
        }
        if (condition != Condition::no_supply) {
            auto offer = operation(freight::Operation::offer);
            offer.scope = market;
            offer.peer = buyer;
            offer.expires = 50;
            offer.quantity = 8;
            offer.terms = 1;
            offer.lines = {{origin, destination, {}, 8}};
            ASSERT_EQ(historical.provision(historical.last_agenda_id() + 1, 2, seller, offer), completed);
        }
        until(historical, 2);
        Campaign world;
        Migration migration{};
        ASSERT_EQ(world.enable_initiative(historical.serialize_once(), inventory_profile(), policy,
            spec, branch, migration, config().limits), ok);
        ASSERT_EQ(world.wake(buyer, world.last_agenda_id() + 1, 3, DecisionTrigger::opportunity, 0, 6), completed);
        until(world, 65);
        unsigned studies{}, follow_ups{}, credited{}, reviewed{};
        for (U id = 1; id <= world.last_agenda_id(); ++id) {
            if (const auto project = world.project(buyer, id)) {
                if (project->object == destination) {
                    ++studies;
                    EXPECT_EQ(project->completed, successful ? 2u : delivered ? 1u : 0u);
                    EXPECT_EQ(project->state, successful ? initiative::ProjectState::achieved : initiative::ProjectState::abandoned);
                } else {
                    EXPECT_EQ(project->object, second_source);
                    EXPECT_EQ(project->state, initiative::ProjectState::achieved);
                    ++follow_ups;
                }
            }
            if (const auto trial = world.material_receipt(buyer, id); trial && trial->batch.trial.measurement.is_valid()) {
                ++credited;
                EXPECT_TRUE(world.project_contribution(seller, id));
                EXPECT_FALSE(world.project_contribution(substitute, id));
            }
            if (const auto outcome = world.experiment_result(substitute, id)) {
                ++reviewed;
                EXPECT_EQ(*outcome, meter == 2 ? production::Outcome::unfavorable :
                    meter == 5 ? production::Outcome::inconclusive : production::Outcome::favorable);
            }
        }
        EXPECT_EQ(studies, 1u);
        EXPECT_EQ(follow_ups, successful && meter != 7 ? 1u : 0u);
        EXPECT_EQ(credited, successful ? 1u : 0u);
        EXPECT_EQ(reviewed, credited);
        EXPECT_EQ(world.stock(buyer, origin)->remaining, delivered ? 2u : 10u);
        EXPECT_EQ(world.stock(buyer, destination)->remaining, successful ? 6u : delivered ? 8u : 0u);
        EXPECT_EQ(world.stock(buyer, second_source)->remaining, meter);
    }
}

} // namespace
