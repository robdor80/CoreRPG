#include <chrono>
#include <iostream>
#include "campaign_publication.hpp"
#include "fixtures/social_recovery.hpp"
#include "fixtures/initiative_evidence.hpp"
#include <gtest/gtest.h>

namespace {
using namespace adaptation_fixture;

void change_pair(Campaign& c, RelationKind kind, typed::StructuralChange change) {
    const std::array<typed::EntityTarget, 2> people{helper, learner};
    const std::array<typed::CompositeEffect, 2> effects{
        typed::ChangeRelation{helper, kind, learner, change},
        typed::ChangeRelation{learner, kind, helper, change}};
    const auto rev = c.revision();
    ASSERT_EQ(c.apply({1, personal_fixture::campaign, 100 + rev, 12, learner, 7,
        15, rev, 8, people, {}, effects}).status, typed::StateStatus::ok);
    EXPECT_EQ(c.revision(), rev + effects.size());
}

auto restore_pair(Campaign& c, const Bytes& image, const Policy& p) {
    return c.restore_adaptation(image, inventory_profile(), p, two_sessions(), branch, pack, 0, config().limits);
}

U record(Campaign& c, U tick, EntityId actor, const Act& a, TimedState expected = on) {
    const auto id = queue(c, tick, actor, a);
    until(c, tick);
    EXPECT_EQ(c.organization_result(actor, id), expected);
    return id;
}

void pair_start(Campaign& c, const Policy& p) {
    Campaign original, legacy;
    Migration report{};
    ASSERT_TRUE(seed_inventory(original, p));
    ASSERT_EQ(legacy.enable_initiative(original.serialize_once(), inventory_profile(), p,
        two_sessions(), branch, report, config().limits), ok);
    ASSERT_EQ(c.enable_adaptation(legacy.serialize_once(), inventory_profile(), p, two_sessions(),
        branch, pack, report, config().limits), ok);
    ASSERT_EQ(report.activation_id, 0u);
    for (auto actor : {learner, helper, stranger})
        record(c, 1, buyer, {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1});
    change_pair(c, p.organization_rules->relationship, typed::StructuralChange::add);
}

// Protocol probe, not an NPC scenario. The two histories must be distinguishable
// before an implementation can use these inputs alone to certify fresh terms.
TEST(RecoveryBoundary, Time18StructuralRoundTripLosesTheInterval) {
    const auto p = project_policy();
    Campaign source;
    ASSERT_NO_FATAL_FAILURE(pair_start(source, p));
    const auto declaration = record(source, 2, learner,
        {Op::declare_relationship, workshop_unit, helper, {}, 0, 0, 1});
    record(source, 3, helper, {Op::consent, workshop_unit, {}, {}, declaration, 0, 1});
    const auto pending = source.serialize_once();
    Campaign interrupted, continuous;
    ASSERT_EQ(restore_pair(interrupted, pending, p), ok);
    ASSERT_EQ(restore_pair(continuous, pending, p), ok);
    const auto formal = p.organization_rules->relationship;
    const auto unrelated = RelationKind{52};
    using enum typed::StructuralChange;
    change_pair(interrupted, formal, remove);
    change_pair(continuous, unrelated, add);
    EXPECT_NE(interrupted.serialize_once(), continuous.serialize_once());
    until(interrupted, 4);
    until(continuous, 4);
    change_pair(interrupted, formal, add);
    change_pair(continuous, unrelated, remove);
    const auto image = interrupted.serialize_once();
    ASSERT_FALSE(image.empty());
    EXPECT_NE(image, pending);
    EXPECT_EQ(image, continuous.capture().serialize());
    ASSERT_EQ(restore_pair(source, image, p), ok);
    EXPECT_EQ(source.serialize_once(), image);
}

TEST(RecoverySocial, PersonalResponseAndPrivateExperience) {
    for (char setting : {'S', 'G'}) for (bool conflict : {false, true}) for (bool resilient : {false, true}) {
        SCOPED_TRACE(testing::Message() << setting << " conflict=" << conflict << " resilient=" << resilient);
        const auto p = social_recovery::community(resilient, setting);
        const auto spec = social_recovery::invitation();
        Campaign c;
        ASSERT_TRUE(social_recovery::begin(c, p, conflict, spec));
        until(c, 2);
        auto page = c.social_view(seller, seller, {}, nullptr, 1);
        ASSERT_TRUE(page && page->next());
        ASSERT_EQ(page->items().size(), 1u);
        EXPECT_EQ(std::get<social::Opinion>(page->items()[0]).value, 60);
        const auto* token = &*page->next();
        EXPECT_FALSE(c.social_view(outsider, seller, {}, token, 1));
        EXPECT_FALSE(c.social_view(buyer, seller));
        const auto tail = c.social_view(seller, seller, {}, token, 1);
        ASSERT_TRUE(tail && !tail->next());
        ASSERT_EQ(tail->items().size(), 1u);
        EXPECT_EQ(std::get<social::Opinion>(tail->items()[0]).value, conflict ? -30 : 30);
        const auto prefix = c.capture();
        until(c, 42);
        U project{};
        for (U id = 1; id <= c.last_agenda_id(); ++id) {
            if (const auto view = c.project(buyer, id)) {
                ASSERT_EQ(project, 0u);
                project = id;
                const bool refused = conflict && !resilient;
                EXPECT_EQ(view->state, refused ? initiative::ProjectState::rejected : initiative::ProjectState::achieved);
                EXPECT_EQ(view->completed, refused ? 0u : 1u);
            }
            EXPECT_FALSE(c.project(outsider, id));
        }
        ASSERT_NE(project, 0u);
        EXPECT_FALSE(c.recall(outsider, seller));
        const auto final = c.serialize_once();
        ASSERT_EQ(c.restore_adaptation(prefix.serialize(), inventory_profile(), p, spec, branch, pack, 0,
            config().limits), ok);
        EXPECT_FALSE(c.social_view(seller, seller, {}, token, 1));
        until(c, 42, 1);
        EXPECT_EQ(c.serialize_once(), final);
    }
}

TEST(RecoveryCredit, ExplicitAndAutomaticAckDeliverTheSameOpportunityOnce) {
    const auto p = social_recovery::community();
    const auto spec = social_recovery::invitation();
    const auto reopen = [&](Campaign& target, const Bytes& image) {
        return target.restore_adaptation(image, inventory_profile(), p, spec, branch, pack, 0, config().limits);
    };
    Campaign c;
    ASSERT_TRUE(social_recovery::begin(c, p, false, spec));
    until(c, 2);
    ASSERT_EQ(c.advance(3, {1, 64, 1, 0}).status, action_limit);
    ASSERT_TRUE(c.pending());
    const auto pending = c.serialize_once();
    const auto held = c.capture();
    const auto first = *c.pending();
    EXPECT_EQ(c.receive(first, c.revision(), false, 0).status, effect_limit);
    EXPECT_EQ(c.serialize_once(), pending);
    until(c, 42);
    const auto control = c.serialize_once();
    EXPECT_EQ(held.serialize(), pending);
    for (bool defer : {false, true}) {
        Campaign explicit_ack;
        ASSERT_EQ(reopen(explicit_ack, pending), ok);
        EXPECT_EQ(explicit_ack.receive(first, explicit_ack.revision()).status, invalid_request);
        const auto evidence = *explicit_ack.pending();
        const auto before = explicit_ack.usage().receipts;
        ASSERT_EQ(explicit_ack.receive(evidence, explicit_ack.revision(), defer).status, completed);
        EXPECT_EQ(explicit_ack.usage().receipts, before + 1);
        if (defer) {
            const auto owed = explicit_ack.capture().serialize();
            ASSERT_EQ(reopen(explicit_ack, owed), ok);
            ASSERT_TRUE(explicit_ack.pending());
            EXPECT_EQ(explicit_ack.receive(*explicit_ack.pending(), 0, false, 0).status, effect_limit);
            EXPECT_EQ(explicit_ack.serialize_once(), owed);
            EXPECT_EQ(explicit_ack.receive(*explicit_ack.pending(), 0).status, no_change);
        }
        EXPECT_FALSE(explicit_ack.pending());
        EXPECT_EQ(explicit_ack.receive(evidence, 0).status, no_change);
        EXPECT_EQ(explicit_ack.usage().receipts, before + 1);
        until(explicit_ack, 42, 7);
        EXPECT_EQ(explicit_ack.last_agenda_id(), c.last_agenda_id());
        EXPECT_EQ(explicit_ack.serialize_once(), control);
    }
}

enum class Fault { none, write, verify, before, after, lost_ack };

struct Slots {
    Bytes previous, candidate;
    Fault fault{};
    bool installed{};
    bool stage(const Bytes& bytes) {
        candidate = bytes;
        if (fault == Fault::verify) candidate.back() ^= 1;
        return fault != Fault::write;
    }
    const Bytes& staged() const { return candidate; }
    const Bytes& current() const { return installed ? candidate : previous; }
    bool replace(HistoryHash expected, HistoryHash next) {
        if (fault == Fault::before || HistoryPersistence::hash(current()) != expected ||
            HistoryPersistence::hash(candidate) != next) return false;
        installed = true;
        if (fault == Fault::lost_ack) throw std::runtime_error("lost acknowledgement");
        return fault != Fault::after;
    }
};

TEST(RecoveryPublication, OnlyConfirmedPointerCanReopenTheWriter) {
    using Publication = corerpg::psych::detail::CampaignPublication;
    using Result = Publication::Result;
    const auto p = workshop_policy(Case::shift);
    const auto spec = two_sessions();
    const auto restore = [&](Campaign& c, const Bytes& image) {
        return c.restore_adaptation(image, inventory_profile(), p, spec, branch, pack, 4, config().limits);
    };
    Campaign reference;
    ASSERT_TRUE(adaptation_fixture::start(reference, p, Case::shift));
    const auto unrelated = reference.serialize_once();
    until(reference, 7);
    const auto old = reference.capture().serialize();
    until(reference, 18);
    const auto next = reference.serialize_once();
    until(reference, 51);
    const auto final = reference.serialize_once();
    for (auto fault : {Fault::none, Fault::write, Fault::verify, Fault::before, Fault::after, Fault::lost_ack}) {
        SCOPED_TRACE(int(fault));
        Slots slots{old, {}, fault};
        Publication publication{HistoryPersistence::hash(old)};
        ASSERT_TRUE(publication.recover(slots, restore));
        ASSERT_TRUE(publication.dispatch([](Campaign& c) { until(c, 18); }));
        if (fault == Fault::lost_ack) {
            EXPECT_THROW((void)publication.publish(slots, restore), std::runtime_error);
        } else {
            const auto expected = fault == Fault::none ? Result::confirmed :
                fault <= Fault::verify ? Result::preparation_failed : Result::uncertain;
            EXPECT_EQ(publication.publish(slots, restore), expected);
        }
        EXPECT_EQ(slots.previous, old);
        EXPECT_EQ(slots.current(), slots.installed ? next : old);
        if (fault >= Fault::before) {
            EXPECT_FALSE(publication.writable());
            EXPECT_EQ(publication.publish(slots, restore), Result::blocked);
            EXPECT_FALSE(publication.dispatch([](Campaign&) { FAIL() << "writer escaped"; }));
            auto& current = slots.installed ? slots.candidate : slots.previous;
            const auto authoritative = current;
            current.back() ^= 1;
            EXPECT_FALSE(publication.recover(slots, restore));
            current = unrelated;
            EXPECT_FALSE(publication.recover(slots, restore));
            current = authoritative;
            EXPECT_FALSE(publication.recover(slots, [](Campaign&, const Bytes&) {
                return CampaignArchiveStatus::invalid_timeline;
            }));
            EXPECT_FALSE(publication.writable());
            ASSERT_TRUE(publication.recover(slots, restore));
        }
        ASSERT_TRUE(publication.dispatch([&](Campaign& c) {
            EXPECT_EQ(c.serialize_once(), fault == Fault::before ? old : next);
            until(c, 51, 1);
            EXPECT_EQ(c.serialize_once(), final);
        }));
    }
}

TEST(RecoverySocial, InstitutionalConsentRevocationAndPrivateCounterfactual) {
    std::optional<org::Registration> baseline;
    const auto p = social_recovery::community();
    const auto spec = social_recovery::invitation();
    for (bool conflict : {false, true, false}) {
        Campaign c;
        ASSERT_TRUE(social_recovery::begin(c, p, conflict, spec));
        until(c, 42);
        // Controlled I3 inputs, independent of the private counterfactual.
        record(c, 43, buyer, {Op::affiliate, workshop_unit, seller, {}, 0, 0, 1});
        record(c, 43, buyer, {Op::affiliate, workshop_unit, stranger, {}, 0, 0, 1});
        record(c, 43, seller, {Op::declare_relationship, workshop_unit, buyer, {}, 0, 0, 1}, denied);
        const auto requirement = record(c, 44, buyer,
            {Op::require_declaration, workshop_unit, seller, {}, 0, 0, 0, {44, 45}});
        const std::array<typed::EntityTarget, 2> people{buyer, seller};
        const auto kind = p.organization_rules->relationship;
        const std::array<typed::CompositeEffect, 2> effects{
            typed::ChangeRelation{buyer, kind, seller, typed::StructuralChange::add},
            typed::ChangeRelation{seller, kind, buyer, typed::StructuralChange::add}};
        ASSERT_EQ(c.apply({1, personal_fixture::campaign, 110, 12, seller, 7,
            15, c.revision(), 8, people, {}, effects}).status, typed::StateStatus::ok);
        record(c, 45, seller, {Op::declare_relationship, workshop_unit, buyer, {}, requirement, 0, 1}, denied);
        const auto claim = record(c, 45, seller, {Op::declare_relationship, workshop_unit, buyer, {}, 0, 0, 1});
        const Act confirm{Op::consent, workshop_unit, {}, {}, claim, 0, 1};
        const Act enter{Op::register_relationship, workshop_unit, {}, {}, claim};
        record(c, 45, buyer, confirm);
        record(c, 45, buyer, {Op::consent, workshop_unit, {}, {}, claim, 0, 2});
        const auto pending = c.capture().serialize();
        ASSERT_EQ(c.restore_adaptation(pending, inventory_profile(), p, spec, branch, pack, 0,
            config().limits), ok);
        const auto refused = record(c, 46, buyer, enter, denied);
        EXPECT_FALSE(c.registration(buyer, refused));
        record(c, 46, buyer, confirm);
        record(c, 46, stranger, enter, denied);
        const auto id = record(c, 46, buyer, enter);
        const auto access = record(c, 46, buyer, {Op::delegate, workshop_unit, stranger, {}, 0, 0,
            static_cast<U>(org::Permission::registry), {46, 60}});
        const auto document = c.registration(stranger, id, access);
        ASSERT_TRUE(document);
        EXPECT_EQ(document->recorded, 46u);
        EXPECT_EQ(document, c.registration(seller, id));
        EXPECT_FALSE(c.social_view(stranger, seller));
        EXPECT_FALSE(c.recall(stranger, seller));
        if (!baseline) baseline = document;
        EXPECT_EQ(document, baseline);
        record(c, 47, buyer, {Op::revoke, workshop_unit, {}, {}, access});
        record(c, 47, stranger, {Op::end_registration, workshop_unit, {}, {}, id, access}, denied);
        const auto before = c.serialize_once();
        using Clock = std::chrono::steady_clock;
        std::array<long long, 11> hidden{}, missing{};
        auto measure = [&](U target) {
            unsigned found{};
            const auto start = Clock::now();
            for (unsigned i = 0; i < 512; ++i)
                found += c.registration(stranger, target, access).has_value();
            const auto elapsed = Clock::now() - start;
            EXPECT_EQ(found, 0u);
            return std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
        };
        for (unsigned i = 0; i < hidden.size(); ++i) {
            if (i % 2) hidden[i] = measure(id);
            missing[i] = measure(UINT64_MAX);
            if (!(i % 2)) hidden[i] = measure(id);
        }
        std::ranges::sort(hidden);
        std::ranges::sort(missing);
        std::cout << "Registry 512 reads, median ns revoked=" << hidden[5] << " absent=" << missing[5] << '\n';
        EXPECT_EQ(before, c.serialize_once());
        record(c, 48, seller, {Op::end_registration, workshop_unit, {}, {}, id});
        const auto ended = c.serialize_once();
        ASSERT_EQ(c.restore_adaptation(ended, inventory_profile(), p, spec, branch, pack, 0,
            config().limits), ok);
        ASSERT_TRUE(c.registration(seller, id));
        EXPECT_EQ(c.registration(seller, id)->ended, 48u);
        EXPECT_FALSE(c.registration(stranger, id, access));
        EXPECT_EQ(c.serialize_once(), ended);
        const auto private_view = c.social_view(seller, seller, {.target=buyer, .axis=2});
        ASSERT_TRUE(private_view && private_view->items().size() == 1);
        EXPECT_EQ(std::get<social::Opinion>(private_view->items()[0]).value, conflict ? -30 : 30);
    }
}

// Bitwise Castagnoli oracle, independent of the archive writer and loader.
void reseal(Bytes& image) {
    std::uint32_t crc = 0xffffffffu;
    for (auto byte : std::span{image}.first(image.size() - 4)) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0x82f63b78u : 0u);
    }
    for (unsigned i = 0; i < 4; ++i)
        image[image.size() - 4 + i] = static_cast<std::uint8_t>(~crc >> (8 * i));
}

TEST(RecoveryPublication, TruncationQuotasAndForgedReferencesPreserveInstalledRoot) {
    const auto p = project_policy();
    Campaign source;
    ASSERT_NO_FATAL_FAILURE(pair_start(source, p));
    const auto claim = record(source, 2, learner,
        {Op::declare_relationship, workshop_unit, helper, {}, 0, 0, 1});
    const auto confirmation = record(source, 3, helper, {Op::consent, workshop_unit, {}, {}, claim, 0, 1});
    const auto prior = source.serialize_once();
    const auto id = record(source, 4, buyer, {Op::register_relationship, workshop_unit, {}, {}, claim});
    const auto image = source.serialize_once();
    auto candidate = image;
    reseal(candidate);
    ASSERT_EQ(candidate, image);
    Campaign live;
    ASSERT_EQ(restore_pair(live, prior, p), ok);
    const auto held = live.capture();
    const auto profile = inventory_profile();
    const auto spec = two_sessions();
    const auto limits = config().limits;
    for (std::size_t n = 0; n < image.size(); ++n) {
        ASSERT_NE(live.restore_adaptation(std::span{image}.first(n), profile, p, spec, branch, pack, 0,
            limits), ok) << n;
    }
    std::cout << "Rejected " << image.size() << " proper prefixes\n";
    EXPECT_EQ(live.serialize_once(), prior);
    candidate[8] = 19;
    reseal(candidate);
    EXPECT_EQ(restore_pair(live, candidate, p), CampaignArchiveStatus::unsupported_version);
    const std::array<std::uint8_t, 4> key{8, 0, 0, static_cast<std::uint8_t>(Op::register_relationship)};
    const auto entry = std::ranges::search(image, key);
    ASSERT_FALSE(entry.empty());
    const auto tag = static_cast<std::size_t>(entry.begin() - image.begin());
    ASSERT_GE(tag, 25u);
    ASSERT_EQ(image.at(tag - 25), id);
    ASSERT_EQ(image.at(tag - 9), buyer.value());
    ASSERT_EQ(image.at(tag + 28), claim);
    for (const auto& [at, value] : std::array{
            std::pair{tag - 9, stranger.value()}, std::pair{tag + 28, confirmation},
            std::pair{tag + 4, support_unit.value()}}) {
        candidate = image;
        candidate.at(at) = static_cast<std::uint8_t>(value);
        reseal(candidate);
        EXPECT_NE(restore_pair(live, candidate, p), ok);
        EXPECT_EQ(live.serialize_once(), prior);
        EXPECT_FALSE(live.registration(helper, id));
    }
    auto small = limits;
    --small.max_bytes;
    EXPECT_EQ(live.restore_adaptation(image, profile, p, spec, branch, pack, 0, small),
        CampaignArchiveStatus::limit_exceeded);
    EXPECT_EQ(live.serialize_once(), prior);
    ASSERT_EQ(restore_pair(live, image, p), ok);
    EXPECT_TRUE(live.registration(helper, id));
    EXPECT_EQ(live.serialize_once(), image);
    EXPECT_EQ(held.serialize(), prior);
}

TEST(RecoveryCredit, IndependentWorkBudgetsResumeWithoutASecondDecision) {
    const auto policy = social_recovery::community();
    const auto spec = social_recovery::invitation();
    Campaign control;
    ASSERT_TRUE(social_recovery::begin(control, policy, false, spec));
    until(control, 42);
    const auto expected = control.serialize_once();
    for (const auto budget : {AgendaWorkBudget{0,64,64,64}, AgendaWorkBudget{64,0,64,64},
                              AgendaWorkBudget{64,64,0,64}, AgendaWorkBudget{64,64,64,0}}) {
        Campaign c;
        ASSERT_TRUE(social_recovery::begin(c, policy, false, spec));
        const auto pause = c.advance(42, budget);
        ASSERT_TRUE(pause.more);
        EXPECT_LE(pause.processed, budget.actions);
        EXPECT_LE(pause.effects, budget.effects);
        EXPECT_LE(pause.events, budget.events);
        EXPECT_LE(pause.decisions, budget.decisions);
        const auto image = c.capture().serialize();
        const auto repeat = c.advance(42, budget);
        EXPECT_EQ(repeat.status, pause.status);
        EXPECT_EQ(c.serialize_once(), image);
        ASSERT_EQ(c.restore_adaptation(image, inventory_profile(), policy, spec, branch, pack, 0,
            config().limits), ok);
        until(c, 42, 7);
        EXPECT_EQ(c.serialize_once(), expected);
    }
}

TEST(RecoverySocial, ANewEncounterNeedsFreshResponsesAfterAConflict) {
    const auto p = social_recovery::community();
    const auto spec = social_recovery::invitation();
    for (bool conflict : {false, true}) {
        Campaign c;
        ASSERT_TRUE(social_recovery::begin(c, p, conflict, spec));
        // Both external incidents and opportunities precede the first advance.
        // No project ID or NPC outcome is known to the input stream.
        for (auto kind : {conflict ? 4u : 2u, 3u}) {
            auto r = personal_fixture::gift(c.last_agenda_id() + 1, kind == 3 ? 51 : 50, kind, seller, false);
            auto& t = std::get<AgendaTransfer>(r.payload);
            r.actor = t.source = buyer;
            t.provenance = 97;
            r.lifecycle->recipients = {kind == 3 ? buyer : seller};
            r.lifecycle->expires_at.reset();
            ASSERT_EQ(c.schedule(r), completed);
        }
        until(c, 50);
        auto cut = c.capture();
        until(c, 98);
        using enum initiative::ProjectState;
        std::vector<initiative::ProjectState> outcomes;
        for (U id = 1; id <= c.last_agenda_id(); ++id)
            if (const auto view = c.project(buyer, id)) outcomes.push_back(view->state);
        ASSERT_EQ(outcomes.size(), 2u);
        EXPECT_EQ(outcomes[0], conflict ? rejected : achieved);
        EXPECT_EQ(outcomes[1], conflict ? achieved : rejected);
        const auto memories = c.recall(seller, seller, {.participant=buyer, .kind=2});
        ASSERT_TRUE(memories);
        EXPECT_EQ(memories->items.size(), 2u);
        const auto final = c.serialize_once();
        ASSERT_EQ(c.restore_adaptation(cut.serialize(), inventory_profile(), p, spec, branch, pack, 0,
            config().limits), ok);
        until(c, 98, 1);
        EXPECT_EQ(c.serialize_once(), final);
    }
}

TEST(RecoveryCredit, PendingAndPublishedEpisodesShareOneQuota) {
    const auto p = social_recovery::community();
    const auto spec = social_recovery::invitation();
    Campaign c;
    ASSERT_TRUE(social_recovery::begin(c, p, false, spec));
    until(c, 42);
    const auto history = c.recall(seller, seller);
    ASSERT_TRUE(history);
    const auto note = [&] {
        auto r = personal_fixture::gift(c.last_agenda_id() + 1, 43, 5, seller, false);
        std::get<AgendaTransfer>(r.payload).provenance = 97;
        r.lifecycle->expires_at.reset();
        return r;
    };
    for (auto count = history->items.size(); count < 128; ++count)
        ASSERT_EQ(c.schedule(note()), completed) << count;
    const auto image = c.serialize_once();
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        const auto pressure = c.pressure(note());
        ASSERT_TRUE(pressure);
        EXPECT_EQ(pressure->quota, Quota::episodes);
        EXPECT_EQ(pressure->used + pressure->reserved, 128u);
        EXPECT_EQ(pressure->requested, 1u);
        EXPECT_EQ(c.schedule(note()), limit_exceeded);
        EXPECT_EQ(c.serialize_once(), image);
        ASSERT_EQ(c.restore_adaptation(image, inventory_profile(), p, spec, branch, pack, 0,
            config().limits), ok);
    }
    until(c, 43, 7);
    EXPECT_EQ(c.usage().memory_pending, 0u);
    const auto full = c.recall(seller, seller);
    ASSERT_TRUE(full && full->next);
    const auto last = c.recall(seller, seller, {}, &*full->next);
    ASSERT_TRUE(last && !last->next);
    EXPECT_EQ(full->items.size() + last->items.size(), 128u);
}
} // namespace
