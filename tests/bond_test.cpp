#include "campaign_publication.hpp"
#include "fixtures/bonds.hpp"
#include "initiative_agenda.hpp"
#include <chrono>
#include <gtest/gtest.h>
#include <iostream>

namespace {
using namespace bond_fixture;
using Plane = b::Plane;
using enum TimelineStatus;

void seed_history(Fixture& f, Campaign& c, bool legacy = false) {
    Campaign base, old, source;
    Migration m{};
    ASSERT_TRUE(seed_inventory(base, f.p));
    ASSERT_EQ(old.enable_initiative(base.serialize_once(), f.profile, f.p, f.catalog, branch, m,
                                    config().limits),
              ok);
    ASSERT_EQ(source.enable_adaptation(old.serialize_once(), f.profile, f.p, f.catalog, branch,
                                       pack, m, config().limits),
              ok);
    for (auto actor : {learner, helper, stranger})
        queue(source, 1, buyer, {Op::affiliate, market, actor, {}, 0, 0, 1});
    until(source, 1);
    if (legacy) {
        const std::array<typed::EntityTarget, 2> pair{helper, learner};
        const std::array<typed::CompositeEffect, 2> changes{
            typed::ChangeRelation{helper, RelationKind{51}, learner, typed::StructuralChange::add},
            typed::ChangeRelation{learner, RelationKind{51}, helper, typed::StructuralChange::add}};
        ASSERT_EQ(source
                      .apply({1,
                              personal_fixture::campaign,
                              103,
                              12,
                              learner,
                              7,
                              15,
                              source.revision(),
                              8,
                              pair,
                              {},
                              changes})
                      .status,
                  typed::StateStatus::ok);
    }
    const auto original = source.serialize_once();
    ASSERT_EQ(f.activate(c, original), ok);
    EXPECT_EQ(source.serialize_once(), original);
    EXPECT_EQ(f.seal->migration.source, HistoryPersistence::hash(original));
}
void open(Campaign& c, U end = 0) {
    auto offer = issue(c, 2, Bond{Verb::offer, 0, ab, 1, c.now() + 20, 0, end});
    ASSERT_EQ(offer.status, completed);
    const auto a = issue(c, 1, Bond{Verb::yes, 0, ab, 0, 0, 0, offer.id});
    const auto d = issue(c, 2, Bond{Verb::yes, 0, ab, 0, 0, 0, offer.id});
    ASSERT_EQ(issue(c, 2, Bond{Verb::open, 0, ab, 0, 0, 0, offer.id, a.id, d.id}).status,
              completed);
}
TEST(Time19, RetainedFrameSurvivesRollbackReplacementAndWriterDestruction) {
    Fixture f;
    Snapshot retained;
    Bytes first;
    {
        Campaign c;
        ASSERT_NO_FATAL_FAILURE(seed_history(f, c));
        first = c.serialize_once();
        retained = c.capture();
        auto copy = retained;
        ASSERT_EQ(issue(c, 1, Bond{Verb::offer, 0, ab, 1, 6}).status, completed);
        const auto second = c.serialize_once();
        ASSERT_NE(first, second);
        const auto newer = c.capture();
        auto damaged = first;
        damaged.back() ^= 1;
        EXPECT_NE(f.restore(c, damaged), ok);
        EXPECT_EQ(c.serialize_once(), second);
        ASSERT_EQ(f.restore(c, first), ok);
        ASSERT_EQ(f.restore(c, first), ok);
        Bytes scratch(second);
        EXPECT_EQ(std::move(copy).serialize_once(&scratch), first);
        EXPECT_EQ(newer.serialize(), second);
        EXPECT_EQ(c.serialize_once(), first);
    }
    EXPECT_EQ(retained.serialize(), first);
    Campaign reopened;
    ASSERT_EQ(f.restore(reopened, retained.serialize()), ok);
    EXPECT_EQ(reopened.serialize_once(), first);
}

TEST(Time19, ConcurrentResponsesAndDirectFences) {
    Fixture f;
    Campaign c;
    ASSERT_NO_FATAL_FAILURE(seed_history(f, c));
    const auto one = issue(c, 1, Bond{Verb::offer, 0, ab, 1, 6});
    const auto two = issue(c, 2, Bond{Verb::offer, 0, ab, 1, 6});
    ASSERT_EQ(one.id, 4u);
    ASSERT_EQ(two.id, 5u);
    for (auto id : {one.id, two.id}) {
        for (auto actor : {1, 2})
            ASSERT_EQ(issue(c, actor, Bond{Verb::yes, 0, ab, 0, 0, 0, id}).status, completed);
    }
    ASSERT_EQ(issue(c, 1, Bond{Verb::revoke, 0, ab, 0, 0, 0, 6}).status, completed);
    EXPECT_EQ(issue(c, 1, Bond{Verb::open, 0, ab, 0, 0, 0, 4, 6, 7}).status, invalid_request);
    const Bond start{Verb::open, 0, ab, 0, 0, 0, 5, 8, 9};
    const auto live = issue(c, 2, start);
    ASSERT_EQ(live.status, completed);
    ASSERT_EQ(f.restore(c, c.capture().serialize()), ok);
    EXPECT_EQ(issue(c, 2, start, live.id).status, no_change);
    EXPECT_EQ(issue(c, 1, start, live.id).status, key_conflict);
    const auto before = c.serialize_once();
    const std::array<typed::EntityTarget, 2> pair{helper, learner};
    using enum typed::StructuralChange;
    const auto try_change = [&](auto effect, auto inverse) {
        const std::array<typed::CompositeEffect, 2> changes{effect, inverse};
        EXPECT_EQ(c.apply({1,
                           personal_fixture::campaign,
                           103,
                           12,
                           learner,
                           7,
                           15,
                           c.revision(),
                           8,
                           pair,
                           {},
                           changes})
                      .status,
                  typed::StateStatus::read_only);
        EXPECT_EQ(c.serialize_once(), before);
    };
    try_change(typed::ChangeRelation{helper, RelationKind{51}, learner, remove},
               typed::ChangeRelation{helper, RelationKind{51}, learner, add});
    try_change(typed::ChangeObservation{helper, learner, FactKind::relation, RelationKind{51},
                                        helper, add},
               typed::ChangeRelation{typed::LocalEntity{1}, RelationKind{51}, helper, add});
    try_change(typed::EditEntity{helper, typed::TransitionLifecycle{typed::Lifecycle::inactive}},
               typed::EditEntity{helper, typed::TransitionLifecycle{typed::Lifecycle::active}});
    const Bond stop{Verb::end, 1, ab, 0, 0, live.id};
    const auto end = issue(c, 1, stop);
    ASSERT_EQ(end.status, completed);
    ASSERT_NO_FATAL_FAILURE(open(c, end.id));
    EXPECT_EQ(issue(c, 2, stop).status, invalid_request);
    EXPECT_EQ(issue(c, 1, Bond{Verb::notice, 2, ab, 0, 0, live.id, end.id, 7}).status, completed);
    EXPECT_EQ(issue(c, 1, Bond{Verb::notice, 2, ab, 0, 0, live.id, end.id, 7}).status,
              invalid_request);
    EXPECT_EQ(issue(c, 1, Bond{Verb::notice, 2, ab, 0, 0, 0, end.id, 7}).status, invalid_request);
    EXPECT_EQ(f.restore(c, c.serialize_once()), ok);
}

TEST(Time19, ExactIntervalDelegationExpiryAndPrivatePagination) {
    Fixture f;
    Campaign c;
    ASSERT_NO_FATAL_FAILURE(seed_history(f, c, true));
    const auto attest = issue(c, 1, Bond{Verb::notice, 4, ab, 0, 0, 0, 0, 7});
    ASSERT_EQ(attest.status, completed);
    const auto claim =
        issue(c, 2, Act{Op::declare_relationship, market, helper, {}, 0, 0, 1}, 0, attest.id);
    ASSERT_EQ(claim.status, completed);
    const auto approval = issue(c, 1, Act{Op::consent, market, {}, {}, claim.id, 0, 1});
    ASSERT_EQ(approval.status, completed);
    const auto grant = queue(c, 2, buyer, {Op::delegate, market, stranger, {}, 0, 0, 16, {2, 50}});
    until(c, 2);
    ASSERT_EQ(c.organization_result(buyer, grant), on);
    const auto page = [&](EntityId viewer, U token, const b::Cursor* cursor = nullptr) {
        return Engine::inspect(c).page(viewer, Plane::registry, market, token, 1, cursor);
    };
    const auto first = page(stranger, grant);
    ASSERT_TRUE(first && first->next);
    EXPECT_FALSE(page(outsider, grant, &*first->next));
    EXPECT_FALSE(page(buyer, 0, &*first->next));
    EXPECT_TRUE(page(stranger, grant, &*first->next));
    const auto end = issue(c, 2, Bond{Verb::end, 1, ab});
    ASSERT_EQ(end.status, completed);
    EXPECT_EQ(end.charged.events, 1u);
    EXPECT_FALSE(page(stranger, grant));
    EXPECT_FALSE(page(stranger, grant, &*first->next));
    const auto same = page(buyer, 0);
    ASSERT_TRUE(same && same->next);
    EXPECT_EQ(same->rows[0], first->rows[0]);
    ASSERT_NO_FATAL_FAILURE(open(c, end.id));
    EXPECT_FALSE(page(stranger, grant));
    EXPECT_EQ(issue(c, 5, Act{Op::register_relationship, market, {}, {}, claim.id}).status,
              invalid_request);
    EXPECT_EQ(issue(c, 1, Act{Op::consent, market, {}, {}, claim.id, 0, 2}).status, completed);
    ASSERT_EQ(f.restore(c, c.serialize_once()), ok);
    EXPECT_FALSE(page(buyer, 0, &*same->next));
    const auto baseline = c.serialize_once();
    for (unsigned sample = 0; sample < 40; ++sample) {
        for (auto token : sample % 2 ? std::array{grant, U{9999}} : std::array{U{9999}, grant}) {
            const auto before = std::chrono::steady_clock::now();
            unsigned visible{};
            for (int i = 0; i < 512; ++i)
                visible += bool(page(stranger, token));
            const auto elapsed = std::chrono::steady_clock::now() - before;
            EXPECT_EQ(visible, 0u);
            std::cout << "privacy," << sample << ',' << token << ','
                      << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count()
                      << '\n';
        }
    }
    EXPECT_EQ(c.serialize_once(), baseline);
}
TEST(Time19, FractionalGroupAndRetriesAreOneCommit) {
    Fixture f;
    Campaign c;
    ASSERT_NO_FATAL_FAILURE(seed_history(f, c, true));
    const b::Key other{1, 1, 4};
    for (int i = 0; i < 65; ++i)
        ASSERT_EQ(issue(c, 4, Bond{Verb::offer, 0, other, 1, 45}).status, completed);
    until(c, 15);
    const auto old = c.serialize_once();
    const auto fact = std::make_shared<const b::Vital>(f.authority->facts.at(102).second);
    b::Preparation progress;
    const AgendaKey when{15, AgendaClass::control, 0};
    for (unsigned i = 0; i < 66; ++i) {
        const auto result = Engine::commit(c, when, market, fact, {1, 4, 1, 0}, &progress);
        EXPECT_EQ(result.charged.actions, unsigned(i == 0));
        EXPECT_EQ(result.charged.effects, i ? 0u : 4u);
        EXPECT_EQ(result.charged.events, 1u);
        if (i < 65) {
            ASSERT_EQ(result.status, event_limit);
            EXPECT_EQ(c.advance(16, {1, 64, 1, 1}).status, authorization_required);
            EXPECT_EQ(issue(c, 1, Bond{Verb::end, 1, ab}).status, authorization_required);
            ASSERT_EQ(c.serialize_once(), old);
        } else
            ASSERT_EQ(result.status, completed);
    }
    ASSERT_EQ(f.restore(c, c.serialize_once()), ok);
    const auto twice = Engine::commit(c, when, market, fact);
    EXPECT_EQ(twice.status, no_change);
    EXPECT_EQ(twice.charged.actions, 0u);
    EXPECT_EQ(c.usage().agenda_charge, 387 + 65 * 140 + 116 + 216u);
    f.authority->enabled = false;
    EXPECT_EQ(Engine::commit(c, when, market, fact).status, invalid_request);
}
void start(Fixture& f, Campaign& c, bool conflict, bool resilient, bool unavailable = false,
           bool retract = false) {
    f.p = social_recovery::community(resilient);
    f.catalog = social_recovery::invitation();
    f.authority->community = true;
    if (unavailable)
        f.p = bond_fixture::unavailable();
    Campaign prior;
    ASSERT_TRUE(social_recovery::begin(prior, f.p, conflict, f.catalog));
    ASSERT_EQ(f.activate(c, prior.serialize_once()), ok);
    if (retract)
        ASSERT_EQ(incident(c), completed);
}
TEST(Time19, SilentExpiryAndPersonalWithdrawal) {
    for (bool withdraw : {false, true}) {
        Fixture f;
        Campaign c;
        ASSERT_NO_FATAL_FAILURE(start(f, c, false, false, !withdraw, withdraw));
        until(c, 10);
        ASSERT_EQ(f.restore(c, c.capture().serialize()), ok);
        until(c, 51, 1);
        ASSERT_EQ(f.restore(c, c.capture().serialize()), ok);
        const auto& root = Engine::inspect(c);
        auto page = root.page(buyer, Plane::shared, buyer, 0, 10);
        ASSERT_TRUE(page);
        ASSERT_EQ(page->count, 2u);
        EXPECT_EQ(page->rows[0].operation, 1);
        EXPECT_EQ(page->rows[1].operation, withdraw ? 4 : 2);
        EXPECT_FALSE(root.ledger.live.get({1, 3, 5}));
        EXPECT_EQ(root.ledger.bytes, 5 * 108u);
    }
}

TEST(Time19, SameCommunicationsDifferentPrivateKnowledge) {
    std::optional<b::Page> first;
    for (bool conflict : {false, true}) {
        Fixture f;
        Campaign c;
        ASSERT_NO_FATAL_FAILURE(start(f, c, conflict, true));
        until(c, 42);
        const b::Key k{1, 3, 5};
        const auto* opened = Engine::inspect(c).ledger.live.get(k);
        ASSERT_TRUE(opened);
        const auto interval = *opened;
        const auto enrolled = queue(c, 43, buyer, {Op::affiliate, market, seller, {}, 0, 0, 1});
        until(c, 43);
        ASSERT_EQ(c.organization_result(buyer, enrolled), on);
        f.authority->communicate = false;
        const Bond message{Verb::notice, 1, k, 0, 0, interval, interval, 7};
        const auto old = c.serialize_once();
        ASSERT_EQ(issue(c, 3, message).status, invalid_request);
        EXPECT_EQ(c.serialize_once(), old);
        f.authority->communicate = true;
        const auto notice = issue(c, 3, message);
        ASSERT_EQ(notice.status, completed);
        const auto claim =
            issue(c, 3, Act{Op::declare_relationship, market, buyer, {}, 0, 0, 1}, 0, notice.id);
        ASSERT_EQ(claim.status, completed);
        ASSERT_EQ(issue(c, 5, Act{Op::consent, market, {}, {}, claim.id, 0, 1}).status, completed);
        const auto record = issue(c, 5, Act{Op::register_relationship, market, {}, {}, claim.id});
        ASSERT_EQ(record.status, completed);
        ASSERT_TRUE(c.registration(seller, record.id));
        ASSERT_EQ(f.restore(c, c.serialize_once()), ok);
        const auto before = c.serialize_once();
        auto page = Engine::inspect(c).page(buyer, Plane::registry, market, 0, 32);
        ASSERT_TRUE(page);
        EXPECT_EQ(page->count, 4u);
        EXPECT_EQ(page->rows[0].effective, 11u);
        EXPECT_EQ(page->rows[0].delivered, 43u);
        if (first)
            EXPECT_EQ(first->rows, page->rows);
        else
            first = page;
        const auto feelings = c.social_view(seller, seller, {.target = buyer, .axis = 2});
        ASSERT_TRUE(feelings && feelings->items().size() == 1);
        EXPECT_EQ(std::get<social::Opinion>(feelings->items()[0]).value, conflict ? -30 : 30);
        const auto memories = c.recall(seller, seller, {.participant = buyer, .kind = 2});
        ASSERT_TRUE(memories && memories->items.size() == 1);
        EXPECT_EQ(memories->items[0].interpretation, conflict ? -30 : 30);
        EXPECT_FALSE(c.recall(buyer, seller));
        EXPECT_FALSE(c.social_view(buyer, seller));
        EXPECT_FALSE(Engine::inspect(c).page(outsider, Plane::registry, market, 0, 32));
        EXPECT_EQ(before, c.serialize_once());
    }
}
TEST(Time19, QueuedDelegationCannotFollowReconciliation) {
    Fixture f;
    Campaign c;
    ASSERT_NO_FATAL_FAILURE(seed_history(f, c, true));
    const auto grant = queue(c, 8, buyer, {Op::delegate, market, stranger, {}, 0, 0, 16, {8, 50}});
    const auto before = Engine::inspect(c).timeline.find(grant)->request;
    until(c, 4);
    const auto end = issue(c, 1, Bond{Verb::end, 1, ab});
    ASSERT_EQ(end.status, completed);
    ASSERT_NO_FATAL_FAILURE(open(c, end.id));
    ASSERT_EQ(f.restore(c, c.capture().serialize()), ok);
    until(c, 8);
    const auto* entry = Engine::inspect(c).timeline.find(grant);
    ASSERT_NE(entry, nullptr);
    EXPECT_EQ(entry->request.key, before.key);
    EXPECT_EQ(entry->receipt.state, TimedState::rejected);
    EXPECT_EQ(entry->receipt.rejection, ActionRejection::precondition_failed);
    EXPECT_EQ(entry->receipt.revision_before, entry->receipt.revision_after);
    ASSERT_EQ(f.restore(c, c.serialize_once()), ok);
}

TEST(Time19, AbsentHolderReturnsBeforeJointInvalidation) {
    Fixture f;
    Campaign c;
    ASSERT_NO_FATAL_FAILURE(seed_history(f, c, true));
    auto source = [&](U serial) {
        return std::make_shared<const b::Vital>(f.authority->facts.at(serial).second);
    };
    const auto notice = issue(c, 1, Bond{Verb::notice, 4, ab, 0, 0, 0, 0, 7});
    ASSERT_EQ(notice.status, completed);
    const auto claim =
        issue(c, 2, Act{Op::declare_relationship, market, helper, {}, 0, 0, 1}, 0, notice.id);
    ASSERT_EQ(claim.status, completed);
    ASSERT_EQ(issue(c, 1, Act{Op::consent, market, {}, {}, claim.id, 0, 1}).status, completed);
    const auto grant = queue(c, 2, buyer, {Op::delegate, market, stranger, {}, 0, 0, 16, {2, 50}});
    const auto expired =
        queue(c, 2, buyer, {Op::delegate, market, stranger, {}, 0, 0, 16, {2, 10}});
    const auto queued = queue(c, 16, buyer, {Op::register_relationship, market, {}, {}, claim.id});
    const auto view = [&](U token) {
        return Engine::inspect(c).page(stranger, Plane::registry, market, token, 1);
    };
    until(c, 6);
    ASSERT_TRUE(view(grant) && view(expired));
    const auto reserve = Engine::inspect(c).ledger.bytes;
    ASSERT_EQ(issue(c, 7, source(103)).status, completed);
    EXPECT_FALSE(view(grant));
    EXPECT_EQ(Engine::inspect(c).ledger.bytes, reserve);
    ASSERT_EQ(f.restore(c, c.serialize_once()), ok);
    EXPECT_EQ(issue(c, 1, Bond{Verb::end, 1, ab}).status, invalid_request);
    until(c, 7);
    ASSERT_EQ(issue(c, 7, source(104)).status, completed);
    EXPECT_TRUE(view(grant));
    until(c, 15);
    EXPECT_FALSE(view(expired));
    auto prior = c.serialize_once();
    const auto fact = source(102);
    const AgendaKey when{15, AgendaClass::control, 0};
    {
        b::Preparation lease;
        const auto pause = Engine::commit(c, when, market, fact, {1, 1, 0, 0}, &lease);
        EXPECT_EQ(pause.status, effect_limit);
        EXPECT_EQ(pause.charged.effects, 1u);
        EXPECT_EQ(c.serialize_once(), prior);
    }
    const auto terminal = issue(c, 7, fact);
    ASSERT_EQ(terminal.status, completed);
    // Both endpoints share the same J, D, C and live P. Expired P costs zero.
    EXPECT_EQ(terminal.charged.events, 4u);
    EXPECT_EQ(terminal.charged.effects, 4u);
    EXPECT_EQ(Engine::inspect(c).ledger.bytes, 216u);
    EXPECT_FALSE(view(grant));
    EXPECT_EQ(issue(c, 1, Act{Op::consent, market, {}, {}, claim.id, 0, 2}).status,
              invalid_request);
    ASSERT_EQ(f.restore(c, c.serialize_once()), ok);
    until(c, 16);
    const auto* entry = Engine::inspect(c).timeline.find(queued);
    ASSERT_EQ(entry->receipt.state, TimedState::rejected);
    EXPECT_EQ(entry->receipt.rejection, ActionRejection::precondition_failed);
    EXPECT_FALSE(c.registration(buyer, queued));
    const Bond transfer{Verb::notice, 5, ab, 0, 0, 0, terminal.id, 7};
    f.authority->communicate = false;
    EXPECT_EQ(issue(c, 7, transfer).status, invalid_request);
    f.authority->communicate = true;
    ASSERT_EQ(issue(c, 7, transfer).status, completed);
    auto page = Engine::inspect(c).page(buyer, Plane::registry, market, 0, 10);
    ASSERT_TRUE(page && page->count == 4);
    EXPECT_EQ(page->rows[3].effective, 15u);
    EXPECT_EQ(page->rows[3].delivered, 16u);
    EXPECT_FALSE(view(grant));
    ASSERT_EQ(f.restore(c, c.serialize_once()), ok);
    const auto valid = c.serialize_once();
    f.authority->facts.at(102).second.evidence++;
    EXPECT_NE(f.restore(c, valid), ok);
    EXPECT_EQ(c.serialize_once(), valid);
}
TEST(Time19, AutonomousOpeningResumesWithOneEffect) {
    Fixture f;
    Campaign c;
    ASSERT_NO_FATAL_FAILURE(start(f, c, false, false));
    until(c, 10);
    for (unsigned step = 0; step < 12; ++step) {
        auto page = Engine::inspect(c).page(seller, Plane::shared, seller, 0, 10);
        if (page && page->count == 3)
            break;
        const auto result = c.advance(11, {1, 64, 1, 1});
        ASSERT_TRUE(result.more);
    }
    const auto& root = Engine::inspect(c);
    auto page = root.page(seller, Plane::shared, seller, 0, 10);
    ASSERT_TRUE(page && page->count == 3);
    const auto prior = c.serialize_once();
    const auto pause = c.advance(11, {1, 1, 1, 1});
    ASSERT_EQ(pause.status, effect_limit);
    EXPECT_TRUE(pause.more);
    EXPECT_EQ(pause.effects, 1u);
    EXPECT_EQ(pause.decisions, 1u);
    EXPECT_EQ(pause.processed, 1u);
    EXPECT_EQ(c.serialize_once(), prior);
    Campaign reboot;
    ASSERT_EQ(f.restore(reboot, c.capture().serialize()), ok);
    EXPECT_FALSE(root.ledger.live.get({1, 3, 5}));
    const auto resume = c.advance(11, {0, 1, 0, 0});
    EXPECT_EQ(resume.effects, 1u);
    EXPECT_EQ(resume.decisions, 0u);
    EXPECT_EQ(resume.processed, 0u);
    ASSERT_TRUE(root.ledger.live.get({1, 3, 5}));
    until(c, 51);
    until(reboot, 51, 1);
    EXPECT_EQ(c.serialize_once(), reboot.serialize_once());
}
TEST(Time19, AdmissionAndHistoricalCatalogFences) {
    Fixture f;
    Campaign c;
    ASSERT_NO_FATAL_FAILURE(seed_history(f, c, true));
    const auto old = c.serialize_once();
    admission_fixture::Fixture producer;
    const auto trusted = producer.trusted();
    const auto key = *ProceduralKey::parse("test.pack", "valley", "person", "new/19");
    const auto other = *ProceduralKey::parse("test.pack", "valley", "person", "new/20");
    const std::array actors{helper, learner};
    for (typed::AdmissionTarget target :
         {typed::AdmissionTarget{learner}, typed::AdmissionTarget{&other}}) {
        const std::array links{typed::AdmissionRelation{RelationKind{51}, target}};
        const std::array people{typed::AdmissionCandidate{key,
                                                          producer.person_recipe,
                                                          typed::OriginKind::procedural,
                                                          producer.resident,
                                                          personal_fixture::person,
                                                          typed::Lifecycle::active,
                                                          {},
                                                          {},
                                                          links},
                                typed::AdmissionCandidate{other,
                                                          producer.person_recipe,
                                                          typed::OriginKind::procedural,
                                                          producer.resident,
                                                          personal_fixture::person,
                                                          typed::Lifecycle::active,
                                                          {},
                                                          {},
                                                          {}}};
        auto request = producer.request(people, helper, actors);
        request.expected_revision = c.revision();
        EXPECT_EQ(c.admit(request, trusted).status, typed::StateStatus::read_only);
        EXPECT_EQ(c.serialize_once(), old);
    }
    auto alternative = f;
    alternative.p.autonomy_rules->manifest.push_back('X');
    EXPECT_NE(alternative.restore(c, old), ok);
    EXPECT_EQ(c.serialize_once(), old);
    alternative = f;
    alternative.catalog.manifest.push_back('Y');
    EXPECT_NE(alternative.restore(c, old), ok);
    EXPECT_EQ(c.serialize_once(), old);
    EXPECT_EQ(
        c.restore_adaptation(old, f.profile, f.p, f.catalog, branch, pack, f.cut, config().limits),
        CampaignArchiveStatus::unsupported_version);
    EXPECT_EQ(c.serialize_once(), old);
}
} // namespace
