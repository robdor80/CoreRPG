#include <corerpg/inspector.hpp>
#include "fixtures/social/domains.hpp"
#include "fixtures/memory/biography.hpp"
#include "../src/persistence_internal.hpp"
#include "../src/psychology_internal.hpp"
#include <gtest/gtest.h>
namespace {
using namespace domains;
using enum TimelineStatus;
TEST(P13, SparseDirectedContextAndExplicitAbsence) {
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), domain(), branch), ok);
    EXPECT_EQ(w.usage().edges, 0U);
    EXPECT_EQ(w.usage().objectives, 0U);
    send(w, 1, 1);
    EXPECT_EQ(opinion(w, learner, 6).presence, so::Presence::implicit);
    EXPECT_EQ(opinion(w, learner, 6).value, -1);
    EXPECT_EQ(opinion(w, learner, 2).presence, so::Presence::absent);
    EXPECT_FALSE(w.social_view(learner, learner, {Access::personal, Use::owner, {}, stranger, 6}));
    EXPECT_EQ(w.usage().edges, 1U);
    send(w, 2, 2);
    EXPECT_EQ(opinion(w, learner, 11).value, -5);
    EXPECT_EQ(opinion(w, learner, 12).value, 10);
    EXPECT_EQ(opinion(w, learner, 3).presence, so::Presence::known);
    EXPECT_EQ(opinion(w, learner, 3).value, 0);
    EXPECT_EQ(opinion(w, learner, 8).value, 20);
    EXPECT_EQ(opinion(w, learner, 9).value, 8);
    EXPECT_EQ(w.usage().destinations, 1U);
    EXPECT_FALSE(w.social_view(helper, helper));
    EXPECT_FALSE(w.social_view(helper, learner));
}
TEST(P13, PluralIntervalsAndTerminalIdentity) {
    Campaign w;
    auto p = domain();
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    for (U i = 1; i <= 5; ++i)
        send(w, i, i == 1 ? 1 : i + 6);
    auto all = aims(w, so::Kind::objectives);
    ASSERT_EQ(all.size(), 5U);
    for (unsigned i = 0; i < 5; ++i)
        EXPECT_EQ(all[i].ordinal, i + 1);
    EXPECT_EQ(all[0].definition, all[4].definition);
    EXPECT_EQ(all[2].state, so::State::active);
    EXPECT_EQ(all[2].end, 5U);
    EXPECT_EQ(aims(w).size(), 4U);
    send(w, 6, 12);
    EXPECT_EQ(aims(w).front().priority, 1000);
    send(w, 7, 13);
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    EXPECT_EQ(aims(w).size(), 3U);
    send(w, 8, 14);
    EXPECT_EQ(aims(w).front().ordinal, 1U);
    send(w, 9, 15);
    send(w, 10, 16);
    const auto n = w.usage().episodes;
    send(w, 11, 14);
    send(w, 12, 24);
    send(w, 13, 25);
    EXPECT_EQ(w.usage().episodes, n);
    send(w, 14, 23);
    all = aims(w, so::Kind::objectives);
    ASSERT_EQ(all.size(), 6U);
    EXPECT_EQ(all.front().state, so::State::achieved);
    EXPECT_EQ(all.back().state, so::State::retired);
    EXPECT_EQ(all[4].ordinal, 6U);
    known = false;
    EXPECT_EQ(aims(w, so::Kind::objectives).size(), 5U);
    known = true;
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    EXPECT_EQ(aims(w, so::Kind::objectives), all);
}
TEST(P14, OrderedSaturationOverflowAndInterval) {
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), domain(), branch), ok);
    send(w, 1, 1);
    send(w, 2, 2);
    send(w, 3, 17);
    EXPECT_EQ(w.usage().episodes, 2U);
    for (U tick = 3; tick <= 6; ++tick) {
        EXPECT_EQ(w.advance(tick).status, completed);
        EXPECT_EQ(opinion(w, learner, 4).presence, tick < 5 ? so::Presence::known : so::Presence::expired);
    }
    ASSERT_EQ(w.schedule(order(4, 20, {learner}, 8)), completed);
    ASSERT_EQ(w.schedule(order(5, 19, {learner}, 7)), completed);
    ASSERT_EQ(w.advance(8).status, completed);
    EXPECT_EQ(opinion(w, learner, 12).value, 0);
    ASSERT_EQ(w.restore(save(w), schema(), domain(), branch), ok);
    EXPECT_EQ(opinion(w, learner, 12).since, 8U);
}
TEST(P14, PartitionAndLiveCapture) {
    Bytes oracle;
    for (unsigned limit : {64U, 1U, 7U, 3U}) {
        Campaign w;
        ASSERT_EQ(w.create(initial(), {}, schema(), domain(), branch), ok);
        for (unsigned i = 1; i <= 12; ++i)
            ASSERT_EQ(w.schedule(order(i, i == 1 ? 1 : i == 2 ? 2 : 19)), completed);
        const auto held = w.capture();
        auto prior = held.serialize();
        for (unsigned i = 0; i < 50; ++i) {
            auto r = w.advance(15, {limit == 3 ? 1 + i % 5 : limit, 64, 64});
            if (!r.more)
                break;
            ASSERT_TRUE(r.processed);
            ASSERT_EQ(w.restore(save(w), schema(), domain(), branch), ok);
        }
        EXPECT_EQ(w.now(), 15U);
        EXPECT_EQ(held.serialize(), prior);
        if (oracle.empty())
            oracle = save(w);
        EXPECT_EQ(save(w), oracle);
    }
}
TEST(P15, ObservedHelpTestimonyAndRefusal) {
    for (bool books : {false, true}) {
        Campaign w;
        auto p = domain(books);
        ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
        send(w, 1, 1, {helper, learner, reporter, witness});
        send(w, 2, 2, {learner, witness});
        send(w, 3, 3, {reporter});
        send(w, 4, 3, {reporter});
        EXPECT_EQ(opinion(w, learner, 12).value, 10);
        EXPECT_EQ(opinion(w, witness, 12).value, 50);
        EXPECT_EQ(opinion(w, reporter, 7).value, 2);
        EXPECT_EQ(opinion(w, reporter, 12).presence, so::Presence::absent);
        EXPECT_FALSE(w.recall(stranger, stranger));
        EXPECT_EQ(w.recall(reporter, reporter)->items.front().channel, Channel::testimony);
        send(w, 5, 4);
        EXPECT_EQ(opinion(w, learner, 2).value, 8);
        EXPECT_EQ(opinion(w, helper, 2, learner).presence, so::Presence::absent);
        EXPECT_EQ(opinion(w, helper, 1, learner).presence, so::Presence::absent);
        EXPECT_EQ(opinion(w, learner, 1).value, 7);
        Search refusal{Access::shared, Use::disclosure};
        EXPECT_FALSE(w.recall(reporter, helper, refusal));
        send(w, 6, 5, {helper});
        ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
        const auto message = w.recall(reporter, helper, refusal);
        ASSERT_TRUE(message);
        EXPECT_EQ(message->items[0].claim.value, -1);
        EXPECT_EQ(message->items[0].channel, Channel::certified);
        EXPECT_FALSE(w.recall(stranger, helper, refusal));
        EXPECT_FALSE(w.social_view(reporter, helper));
        EXPECT_EQ(opinion(w, helper, 6, learner).presence, so::Presence::implicit);
        EXPECT_EQ(w.usage().objectives, 4U);
    }
}
TEST(P15, PerceivedAttitudeCorrectionAndInaccessibleExperience) {
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), domain(), branch), ok);
    send(w, 1, 1, {helper, learner, reporter});
    send(w, 2, 2);
    send(w, 3, 6, {learner, reporter});
    const Claim attitude{90, 6, 1, Meaning::number, 1};
    const Claim help{90, 2, 1, Meaning::number, 1};
    EXPECT_EQ(opinion(w, learner, 10).presence, so::Presence::unknown);
    EXPECT_EQ(opinion(w, helper, 10, learner).presence, so::Presence::absent);
    EXPECT_EQ(w.proposition(learner, learner, attitude)->belief.stance, Stance::accredited);
    send(w, 4, 7);
    EXPECT_EQ(w.proposition(learner, learner, attitude)->belief.stance, Stance::doubts);
    EXPECT_EQ(w.proposition(reporter, reporter, attitude)->belief.stance, Stance::accredited);
    EXPECT_EQ(opinion(w, learner, 10).value, -5);
    EXPECT_EQ(opinion(w, reporter, 10).presence, so::Presence::unknown);
    EXPECT_EQ(opinion(w, helper, 10, learner).presence, so::Presence::absent);
    ASSERT_EQ(w.restore(save(w), schema(), domain(), branch), ok);
    auto image_before = save(w);
    EXPECT_FALSE(w.recall(learner, learner, {Access::personal, Use::owner, help}));
    EXPECT_EQ(w.proposition(learner, learner, help)->belief.stance, Stance::believes);
    EXPECT_EQ(opinion(w, learner, 12).value, 10);
    EXPECT_EQ(save(w), image_before);
}
TEST(P16, NonInterferencePagesDiagnosticAndReusableBuffer) {
    std::vector<so::Item> reference;
    for (bool secret : {false, true}) {
        Campaign w;
        ASSERT_EQ(w.create(initial(), {}, schema(), domain(), branch), ok);
        send(w, 1, 1);
        send(w, 2, secret ? 2 : 32);
        send(w, 3, secret ? 8 : 32);
        send(w, 4, 21);
        const auto prior = save(w);
        so::Search q{Access::professional, Use::professional};
        const auto first = w.social_view(reporter, learner, q, nullptr, 1);
        ASSERT_TRUE(first && first->next());
        const auto token = *first->next();
        EXPECT_FALSE(w.social_view(stranger, learner, q, &token));
        EXPECT_FALSE(w.social_view(reporter, learner, q, nullptr, 65));
        EXPECT_FALSE(w.social_view(reporter, learner, q, nullptr, 0));
        auto filtered = q;
        filtered.axis = 14;
        EXPECT_FALSE(w.social_view(reporter, learner, filtered, &token));
        filtered.axis = 12;
        EXPECT_FALSE(w.social_view(reporter, learner, filtered));
        const auto second = w.social_view(reporter, learner, q, &token, 1);
        ASSERT_TRUE(second && !second->next());
        const auto page = w.social_view(reporter, learner, q).value();
        std::array<so::Item, 2> buffer;
        EXPECT_EQ(ContextBuilder::build_social(page, buffer, {2, 2, 44}).emitted, 2U);
        EXPECT_EQ(buffer[0], first->items()[0]);
        EXPECT_EQ(buffer[1], second->items()[0]);
        if (!secret)
            reference.assign(buffer.begin(), buffer.end());
        EXPECT_TRUE(std::ranges::equal(buffer, reference));
        EXPECT_EQ(ContextBuilder::build_social(page, buffer, {2, 2, 43}).status,
                  ContextStatus::content_limit);
        EXPECT_EQ(buffer[1], so::Item{});
        EXPECT_EQ(ContextBuilder::build_social(page, buffer, {0, 1, 64}).status,
                  ContextStatus::examination_limit);
        EXPECT_EQ(buffer[0], so::Item{});
        EXPECT_EQ(ContextBuilder::build_social(page, {}, {}).status, ContextStatus::output_capacity);
        EXPECT_EQ(ContextBuilder::build_social(page, buffer, {2, 1, 64}).status,
                  ContextStatus::selection_limit);
        auto goals = q;
        goals.kind = so::Kind::objectives;
        auto visible = w.social_view(reporter, learner, goals).value();
        ASSERT_EQ(visible.items().size(), 1U);
        EXPECT_EQ(std::get<so::Aim>(visible.items()[0]).ordinal, 1U);
        EXPECT_EQ(ContextBuilder::build_social(visible, buffer, {1, 1, 30}).emitted, 1U);
        auto diag = w.social_view(helper, learner, {Access::personal, Use::inspection});
        ASSERT_TRUE(diag);
        EXPECT_EQ(ContextBuilder::build_social(*diag, buffer).status, ContextStatus::invalid_request);
        EXPECT_EQ(prior, save(w));
        known = false;
        EXPECT_FALSE(w.social_view(reporter, learner, q));
        known = true;
        professional_epoch = 0;
        EXPECT_FALSE(w.social_view(reporter, learner, q, &token));
        professional_epoch = 2;
        EXPECT_FALSE(w.social_view(reporter, learner, q, &token));
        professional_epoch = 1;
        send(w, 5, 8);
        EXPECT_TRUE(w.social_view(reporter, learner, q, &token));
        auto bad = prior;
        bad.back() ^= 1;
        EXPECT_NE(w.restore(bad, schema(), domain(), branch), ok);
        EXPECT_TRUE(w.social_view(reporter, learner, q, &token));
        ASSERT_EQ(w.restore(prior, schema(), domain(), branch), ok);
        EXPECT_FALSE(w.social_view(reporter, learner, q, &token));
    }
}
TEST(P17, ContractualTrainingHistoryAndPresentContact) {
    using namespace biography;
    static_assert(valid(facts, views));
    struct Earlier {
        unsigned owner, target, history;
        so::Key key;
        int value;
    };
    constexpr std::array prior{Earlier{1, 2, 11, 6, 40}, Earlier{1, 2, 11, 12, 10}};
    constexpr so::Goal study{2, 50};
    EXPECT_EQ(views[1].key, views[2].key);
    EXPECT_NE(views[1].interpretation, views[2].interpretation);
    EXPECT_EQ(views[1].key, prior[0].history);
    EXPECT_TRUE(views[4].private_record);
    EXPECT_EQ(study.definition, 2);
    EXPECT_FALSE(std::ranges::any_of(prior, [](Earlier e) { return e.owner == 2; }));
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), domain(), branch), ok);
    EXPECT_EQ(w.usage().edges, 0U);
    send(w, 1, 1);
    send(w, 2, 2);
    const auto first = opinion(w, learner, 12);
    send(w, 3, 2);
    EXPECT_EQ(opinion(w, learner, 12).value, first.value + 40);
    EXPECT_FALSE(w.recall(stranger, learner));
    EXPECT_EQ(prior[1].value, 10);
}
TEST(P18, IndependentB3GoldenAndAckBoundaries) {
    Campaign w;
    auto p = wire();
    Migration m;
    ASSERT_EQ(w.migrate(golden("source"), schema(), p, branch, m), ok);
    EXPECT_EQ(save(w), vector("empty"));
    ASSERT_EQ(w.schedule(gift(1, 5)), completed);
    EXPECT_EQ(w.usage().reserved, 4722U);
    EXPECT_EQ(save(w), vector("queued"));
    ASSERT_TRUE(w.advance(5, {1, 64, 64}).more);
    EXPECT_EQ(save(w), vector("before"));
    auto delivery = *w.pending();
    auto held = w.capture();
    EXPECT_EQ(w.receive(delivery, w.revision(), false, 6).status, effect_limit);
    EXPECT_EQ(save(w), vector("before"));
    EXPECT_EQ(w.receive(delivery, w.revision(), true, 6).effects, 6U);
    EXPECT_EQ(save(w), vector("deferred"));
    EXPECT_FALSE(w.social_view(donor, donor));
    EXPECT_EQ(w.schedule(gift(2, 6, 2)), invalid_request);
    EXPECT_EQ(w.usage().reserved, 2361U);
    ASSERT_EQ(w.restore(vector("deferred"), schema(), p, branch), ok);
    EXPECT_EQ(w.receive(delivery, 0).status, no_change);
    EXPECT_EQ(save(w), vector("ack"));
    EXPECT_EQ(w.receive(delivery, 0).status, no_change);
    ASSERT_EQ(w.advance(5).status, completed);
    EXPECT_EQ(save(w), vector("enrolled"));
    ASSERT_EQ(w.schedule(gift(2, 6, 2)), completed);
    ASSERT_EQ(w.advance(6).status, completed);
    EXPECT_EQ(save(w), vector("rich"));
    EXPECT_EQ(held.serialize(), vector("before"));
    EXPECT_EQ(w.usage().objectives, 2U);
    EXPECT_EQ(w.usage().active_states, 0U);
    EXPECT_EQ(w.usage().edges, 2U);
    EXPECT_EQ(opinion(w, recipient, 1).value, 6);
    EXPECT_EQ(w.usage().reserved, 0U);
    EXPECT_EQ(w.restore(vector("rich"), schema(), remembered(), branch),
              CampaignArchiveStatus::core_rejected);
}
TEST(P18, OptInQueueAndDeferredUpgrade) {
    for (auto name : {"rich", "queued", "deferred"}) {
        Campaign w;
        Migration report;
        auto p = wire(true);
        ASSERT_EQ(w.upgrade(image(name), schema(), p, branch, report), ok);
        if (std::string_view(name) == "rich") {
            EXPECT_EQ(report.activation_id, 2U);
            EXPECT_EQ(save(w), vector("upgrade"));
        }
        EXPECT_EQ(w.advance(6).status, completed);
        EXPECT_EQ(w.usage().edges, 0U);
        EXPECT_EQ(w.usage().objectives, 0U);
        EXPECT_EQ(w.usage().episodes, w.usage().receipts);
        ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    }
}
U read(const Bytes &v, std::size_t offset) {
    U n = 0;
    for (unsigned i = 0; i < 8; ++i)
        n |= U(v[offset + i]) << (i * 8);
    return n;
}
void seal(Bytes &b, std::size_t start, std::size_t n) {
    auto crc = corerpg::detail::save_checksum(std::span{b}.subspan(start, n - 4));
    for (unsigned i = 0; i < 4; ++i)
        b[start + n - 4 + i] = static_cast<std::uint8_t>(crc >> (i * 8));
}
TEST(P18, ForgedTransitionsAndVersionsCannotReplaceDestination) {
    Campaign w;
    auto p = wire();
    auto source = vector("rich"), prior = vector("enrolled");
    ASSERT_EQ(w.restore(prior, schema(), p, branch), ok);
    const auto n = read(source, 24);
    const auto first = 224 + n - 4 - 100 - 126 - 56;
    for (unsigned i = 0; i < 282; ++i) {
        auto bad = source;
        bad[first + i] ^= 0x40;
        seal(bad, 224, n);
        seal(bad, 0, bad.size());
        EXPECT_NE(w.restore(bad, schema(), p, branch), ok) << i;
    }
    for (unsigned version = 6; version <= 11; ++version) {
        auto bad = source;
        bad[8] = static_cast<std::uint8_t>(version);
        bad[232] = version == 10 ? 7 : 8;
        seal(bad, 224, n);
        seal(bad, 0, bad.size());
        EXPECT_NE(w.restore(bad, schema(), p, branch), ok);
    }
    for (std::size_t i = 0; i < source.size(); ++i)
        ASSERT_NE(w.restore(std::span{source}.first(i), schema(), p, branch), ok);
    EXPECT_EQ(save(w), prior);
}
TEST(P18, LateBadReferenceDiscardsJournalAndEdits) {
    Campaign w;
    auto p = domain();
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    send(w, 1, 1);
    const auto initial_row = w.inspect(helper, learner);
    const auto held = w.capture();
    auto prior = save(w);
    ASSERT_EQ(w.schedule(order(2, 18)), completed);
    EXPECT_TRUE(w.advance(2, {1, 64, 64}).more);
    auto e = *w.pending();
    auto rev = w.revision();
    ASSERT_EQ(w.receive(e, rev).receipt->outcome, Outcome::rejected);
    EXPECT_EQ(w.revision(), rev);
    EXPECT_EQ(w.usage().episodes, 1U);
    EXPECT_EQ(w.usage().objectives, 1U);
    EXPECT_EQ(w.usage().receipts, 2U);
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    EXPECT_EQ(w.receive(e, rev).status, no_change);
    EXPECT_EQ(w.inspect(helper, learner), initial_row);
    EXPECT_EQ(opinion(w, learner, 5).value, 1);
    EXPECT_EQ(held.serialize(), prior);
}
TEST(P18, ExactSlotsAndPressure) {
    Campaign w;
    auto p = domain();
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    send(w, 1, 1);
    for (unsigned i = 2; i <= 8; ++i)
        ASSERT_EQ(w.schedule(order(i, 8)), completed);
    auto prior = save(w);
    auto r = order(9, 8);
    ASSERT_EQ(w.pressure(r)->quota, Quota::active_states);
    EXPECT_EQ(w.schedule(r), limit_exceeded);
    EXPECT_EQ(prior, save(w));
    ASSERT_EQ(w.advance(8).status, completed);
    EXPECT_EQ(w.usage().active_states, 8U);
    EXPECT_EQ(w.usage().reserved, 0U);
    send(w, 9, 15);
    send(w, 10, 8);
    EXPECT_EQ(w.usage().objectives, 9U);
    auto &s = p.social_rules.value();
    s.axes.push_back(s.axes.back());
    EXPECT_NE(w.create(initial(), {}, schema(), p, branch), ok);
    psych::detail::Society quotas;
    for (unsigned i = 0; i < 5; ++i)
        EXPECT_TRUE(quotas.reserve(learner, {12}));
    EXPECT_TRUE(quotas.reserve(learner, {4}));
    EXPECT_FALSE(quotas.reserve(learner, {1}));
    quotas.goals = 65535;
    EXPECT_TRUE(quotas.reserve(learner, {0, 8, true}));
    EXPECT_FALSE(quotas.reserve(helper, {0, 0, true}));
    EXPECT_FALSE(quotas.reserve(helper, {0, 9, true}));
}
TEST(P16, PrivilegedCausesAndSingleStructuralRecord) {
    auto p = domain();
    WorldState world;
    RandomStreams rng{42};
    // A structural relation is installed before activation in the fixture below.
    Timeline timeline;
    std::vector<typed::EntityEnrollment> people;
    const std::array props{typed::InitialProperty{stock, amount(1000)}};
    for (int i = 0; i < 5; ++i)
        people.push_back({world.create_entity(), person, typed::Lifecycle::active, props});
    ASSERT_EQ(world.add_relation({learner, RelationKind{77}, helper}), RelationChange::applied);
    ASSERT_EQ(typed::TypedState::activate(world, timeline, schema(), people), typed::StateStatus::ok);
    Campaign w;
    static bool verified;
    verified = false;
    p.visible = [](const WorldState &state, EntityId principal, EntityId owner, Purpose use) noexcept {
        if (use != Purpose::inspection || principal != helper)
            return false;
        const Inspector inspector{state};
        verified = inspector.metadata().relations == 1 &&
                   state.has_relation({learner, RelationKind{77}, helper}) &&
                   inspector.objective_causes(owner, 1) == InspectedCauses{1, 3, 1} &&
                   inspector.valuation_cause(owner, helper, 12) == InspectedCauses{2, 2, 1} &&
                   !inspector.valuation_cause(helper, owner, 12);
        return true;
    };
    ASSERT_EQ(w.create(Persistence::capture(world, rng), {}, schema(), p, branch), ok);
    send(w, 1, 1);
    send(w, 2, 2);
    send(w, 3, 12);
    ASSERT_EQ(w.advance(50).status, completed);
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    EXPECT_FALSE(
        w.recall(learner, learner, {Access::personal, Use::owner, Claim{90, 2, 1, Meaning::number, 1}}));
    EXPECT_TRUE(w.inspect(helper, learner));
    EXPECT_TRUE(verified);
}
TEST(P18, TerminalRowsCannotRecycleAndNoLivePermissionReplay) {
    auto p = domain();
    p.descriptor.rules_manifest.push_back('T');
    p.social_rules->manifest.push_back('T');
    p.social_rules->evaluate = [](const so::Experience &x, so::Effects &q) noexcept {
        if (x.observation.kind == 1 || x.observation.kind == 8)
            q.objective = so::Change{0, {1, 0}};
        else
            q.objective = so::Change{x.now / 2, {0, 0, so::State::retired}};
        return true;
    };
    static bool revoked;
    revoked = false;
    p.receive = [](const WorldState &, const AgendaRecord &, EntityId) noexcept {
        return revoked ? Permission::deny : Permission::allow;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    for (unsigned id = 1; id <= 32; ++id)
        send(w, id, id == 1 ? 1 : id % 2 ? 8 : 16);
    auto held = save(w);
    revoked = true;
    ASSERT_EQ(w.restore(held, schema(), p, branch), ok);
    EXPECT_EQ(w.usage().objectives, 16U);
    EXPECT_EQ(w.usage().active_states, 0U);
    EXPECT_EQ(w.schedule(order(33, 8)), limit_exceeded);
    EXPECT_EQ(save(w), held);
    send(w, 33, 16);
    EXPECT_EQ(w.usage().episodes, 32U);
    revoked = false;
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    EXPECT_EQ(w.usage().receipts, 33U);
    EXPECT_EQ(w.usage().episodes, 32U);
}
TEST(P18, FullEffectBudgetAndExcessAreAtomic) {
    auto p = domain();
    auto &topics = p.descriptor.profiles.front().topics;
    topics.clear();
    for (unsigned i = 1; i <= 64; ++i)
        topics.push_back(dim(i));
    p.propose = [](const Input &x, Proposal &q) noexcept {
        if (!x.previous)
            return propose(x, q);
        const unsigned n = x.terminal.request.key.id == 2 ? 54 : 55;
        for (std::uint16_t i = 1; i <= n; ++i)
            q.interests[q.scores++] = {{i}, i};
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    send(w, 1, 1);
    ASSERT_EQ(w.schedule(order(2, 2)), completed);
    ASSERT_EQ(w.advance(2).status, effect_limit);
    auto e = w.pending().value();
    auto prior = save(w);
    EXPECT_EQ(w.receive(e, w.revision(), false, 63).status, effect_limit);
    EXPECT_EQ(save(w), prior);
    auto r = w.receive(e, w.revision());
    ASSERT_TRUE(r.receipt);
    EXPECT_EQ(r.effects, 64U);
    EXPECT_EQ(r.receipt->outcome, Outcome::applied);
    auto profile = w.inspect(helper, learner);
    send(w, 3, 2);
    EXPECT_EQ(w.usage().episodes, 2U);
    EXPECT_EQ(w.inspect(helper, learner), profile);
    EXPECT_EQ(opinion(w, learner, 12).since, 2U);
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
}
TEST(P18, SixtyFourCellsAndEightReferences) {
    auto p = domain();
    auto &s = *p.social_rules;
    s.axes.clear();
    for (unsigned i = 1; i <= 64; ++i)
        s.axes.push_back({dim(i), "test.pack:work", "test.pack:points", Access::personal});
    s.reserve = [](const AgendaRequest &r, EntityId) noexcept {
        auto id = r.key.id;
        return so::Plan{id <= 8 ? 8U : id == 9 ? 0U : 1U, id == 9 ? 8U : 0U, id == 9};
    };
    s.evaluate = [](const so::Experience &x, so::Effects &q) noexcept {
        if (x.now == 9) {
            auto &g = q.objective.emplace().goal;
            g.definition = 1;
            for (unsigned i = 1; i <= 8; ++i)
                g.links[g.count++] = {so::Link::evidence, i};
        } else
            for (unsigned i = 1; i <= 8; ++i)
                q.edits[q.count++] = {static_cast<so::Key>(8 * (x.now - 1) + i), so::Operation::set, 10};
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    for (U i = 1; i <= 9; ++i)
        send(w, i, i == 1 ? 1 : 8);
    ASSERT_EQ(w.usage().edges, 64U);
    ASSERT_EQ(w.usage().objectives, 1U);
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    auto held = save(w);
    EXPECT_EQ(w.schedule(order(10, 8)), limit_exceeded);
    EXPECT_EQ(save(w), held);
    auto page = w.social_view(learner, learner).value();
    EXPECT_EQ(page.items().size(), 64U);
    EXPECT_FALSE(page.next());
}
TEST(P18, SharedRootPlusMinusOneAndOrigins) {
    admission_fixture::Fixture f;
    auto trusted = f.trusted();
    Campaign w;
    auto p = wire();
    ASSERT_EQ(w.restore(vector("origins"), schema(true), p, branch, {}, &trusted), ok);
    EXPECT_EQ(save(w), vector("origins"));
    auto old = CampaignPersistence::deserialize_typed(golden("source"), schema());
    ASSERT_TRUE(old.snapshot);
    auto r = gift(1, 5);
    for (int delta : {-1, 0, 1}) {
        AgendaConfig cfg;
        cfg.entry_bytes = 212;
        cfg.reserved_streams = 2;
        cfg.limits.max_bytes = vector("empty").size() + 212 + 32 + 4722 + delta;
        ASSERT_EQ(w.create(old.snapshot->campaign, cfg, schema(), p, branch), ok);
        auto before = save(w);
        auto pressure = w.pressure(r);
        ASSERT_EQ(pressure.has_value(), delta < 0);
        if (pressure) {
            EXPECT_EQ(pressure->quota, Quota::archive_bytes);
            EXPECT_EQ(pressure->requested, 4722U);
            EXPECT_EQ(w.schedule(r), limit_exceeded);
            EXPECT_EQ(save(w), before);
        } else {
            ASSERT_EQ(w.schedule(r), completed);
            EXPECT_EQ(w.usage().root_charge, cfg.limits.max_bytes - delta);
            EXPECT_EQ(w.usage().social_reserved, 182U);
            ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
            ASSERT_EQ(w.advance(5).status, completed);
            EXPECT_EQ(w.usage().social_reserved, 0U);
            EXPECT_EQ(w.usage().objectives, 2U);
        }
    }
}
TEST(P18, MigrationCutoffAndLifecycle) {
    auto old = domain();
    old.social_rules.reset();
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), old, branch), ok);
    send(w, 1, 1);
    ASSERT_EQ(w.schedule(order(2, 2)), completed);
    auto before = save(w);
    Migration report;
    ASSERT_EQ(w.upgrade(before, schema(), domain(), branch, report), ok);
    EXPECT_EQ(report.activation_id, 2U);
    EXPECT_EQ(w.advance(2).status, completed);
    EXPECT_EQ(w.usage().edges, 0U);
    send(w, 3, 2);
    send(w, 4, 8);
    auto expected = opinion(w, learner, 12);
    auto goals = aims(w);
    auto transition = [&](typed::Lifecycle target) {
        const std::array<typed::EntityTarget, 2> scope{helper, learner};
        const std::array<typed::CompositeEffect, 1> effects{
            typed::EditEntity{learner, typed::TransitionLifecycle{target}}};
        return w.apply({1, campaign, 42, 12, helper, 7, 15, w.revision(), 8, scope, {}, effects}).status;
    };
    ASSERT_EQ(transition(typed::Lifecycle::inactive), typed::StateStatus::ok);
    send(w, 5, 2);
    EXPECT_EQ(w.usage().episodes, 4U);
    ASSERT_EQ(transition(typed::Lifecycle::active), typed::StateStatus::ok);
    EXPECT_EQ(opinion(w, learner, 12), expected);
    EXPECT_EQ(aims(w), goals);
    ASSERT_EQ(transition(typed::Lifecycle::deceased), typed::StateStatus::ok);
    send(w, 6, 2);
    ASSERT_EQ(w.restore(save(w), schema(), domain(), branch), ok);
    EXPECT_EQ(opinion(w, learner, 12), expected);
    EXPECT_EQ(aims(w), goals);
}
} // namespace
