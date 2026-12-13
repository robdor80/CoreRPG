#include "fixtures/memory/biography.hpp"
#include "../src/persistence_internal.hpp"
#include "../src/psychology_internal.hpp"
#include "fixtures/memory_fixture.hpp"
#include <gtest/gtest.h>

namespace {
using namespace memory_fixture;
using enum TimelineStatus;
constexpr auto ok = CampaignArchiveStatus::success;
constexpr EntityId a{1}, b{2}, c{3}, d{4}, e{5};

CampaignSnapshot initial() {
    WorldState w;
    Timeline timeline;
    RandomStreams rng{42};
    std::vector<typed::EntityEnrollment> people;
    const std::array props{typed::InitialProperty{stock, amount(1000)}};
    for (int i = 0; i < 5; ++i)
        people.push_back({w.create_entity(), person, typed::Lifecycle::active, props});
    EXPECT_EQ(typed::TypedState::activate(w, timeline, schema(), people), typed::StateStatus::ok);
    return Persistence::capture(w, rng);
}
AgendaRequest shipment(U id, std::initializer_list<EntityId> recipients, U when = 0) {
    auto r = gift(id, when ? when : id, 1, b);
    r.lifecycle->recipients = recipients;
    r.lifecycle->expires_at.reset();
    return r;
}
void deliver(Campaign &world, U id, std::initializer_list<EntityId> recipients) {
    ASSERT_EQ(world.schedule(shipment(id, recipients)), completed);
    ASSERT_EQ(world.advance(id).status, completed);
}
Policy documents(bool books = false) {
    auto p = remembered(books);
    p.descriptor.rules_manifest.push_back('D');
    p.select = [](const AgendaRequest &, EntityId) noexcept -> std::optional<Selection> {
        return Selection{{1}, false, true, 0};
    };
    p.propose = [](const Input &, Proposal &) noexcept { return true; };
    p.memory_rules->manifest = {'D'};
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        o.claim = {90, 1, 1, Meaning::number, 1};
        o.channel = Channel::observation;
        o.role = Role::support;
        o.relevance = 75;
        o.precision = 8;
        o.confidence = 33;
        o.kind = 1;
        o.occurred = o.observed = in.terminal.request.key.due;
        return true;
    };
    return p;
}
Recollection latest(const Campaign &world, EntityId owner) {
    return world.recall(owner, owner).value().items.at(0);
}
TEST(P07, DistributionAndPartialAudience) {
    auto p = documents();
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        const auto who = in.recipient;
        o.claim = {90, 1, 1, Meaning::number, 1};
        o.role = Role::support;
        o.kind = 1;
        o.relevance = 20;
        o.observed = in.terminal.request.key.due;
        o.occurred = 1;
        if (who == c) {
            o.channel = Channel::observation;
            o.claim = {91, 2, 1, Meaning::unknown};
            o.role = Role::inconclusive;
        } else if (who == d) {
            o.channel = Channel::testimony;
            o.source = b;
            o.reference = 1;
        } else {
            o.channel = Channel::participation;
            o.participant = who == a ? b : a;
        }
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    deliver(w, 1, {a, b, c});
    EXPECT_FALSE(w.recall(d, d));
    deliver(w, 2, {d});
    EXPECT_EQ(latest(w, a).participant, b);
    EXPECT_EQ(latest(w, b).participant, a);
    EXPECT_EQ(latest(w, c).claim.meaning, Meaning::unknown);
    EXPECT_FALSE(latest(w, c).participant.is_valid());
    EXPECT_EQ(latest(w, d).channel, Channel::testimony);
    EXPECT_EQ(latest(w, d).occurred, 1U);
    EXPECT_EQ(latest(w, d).learned, 2U);
    EXPECT_FALSE(w.recall(e, e));
    EXPECT_FALSE(w.query(d, d, Purpose::self));
    EXPECT_EQ(w.usage().memory_owners, 4U);
}
TEST(P08, CircularReportsAndSeparateWitness) {
    auto p = documents();
    p.memory_rules->corroboration = 2;
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        const auto id = in.terminal.request.key.id;
        o.claim = {90, 1, 1};
        o.channel = id == 1 ? Channel::observation : Channel::rumor;
        o.role = Role::support;
        o.observed = id;
        o.occurred = 1;
        o.kind = 1;
        o.relevance = 9;
        o.confidence = id == 1 ? 8 : 80;
        if (id > 1 && id < 6) {
            o.source = id == 2 ? a : id == 3 ? b : c;
            o.reference = id == 5 ? 1 : id - 1;
        }
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    deliver(w, 1, {a, c});
    deliver(w, 2, {b});
    deliver(w, 3, {c});
    deliver(w, 4, {a});
    EXPECT_EQ(latest(w, a).current, (Belief{Stance::possible, 8}));
    auto held = save(w);
    ASSERT_EQ(w.restore(held, schema(), p, branch), ok);
    deliver(w, 5, {a});
    EXPECT_EQ(latest(w, a).current.stance, Stance::believes);
    deliver(w, 6, {d});
    deliver(w, 7, {d});
    EXPECT_EQ(latest(w, d).current, (Belief{Stance::possible, 0}));
    EXPECT_EQ(w.usage().episodes, 8U);
    EXPECT_EQ(w.usage().roots, 2U);
    EXPECT_EQ(w.usage().beliefs, 4U);
}
TEST(P09, PartialRetractionAndScientificDisagreement) {
    auto p = documents(true);
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        const auto id = in.terminal.request.key.id;
        // The working hypothesis predicts nine items per delivery. Each transfer moves one.
        o.claim = {42, 3, 1, Meaning::number, 9};
        o.observed = id;
        o.channel = id == 1 ? Channel::reasoning : id == 6 ? Channel::certified : Channel::observation;
        if (id == 6)
            o.source = c;
        o.role = std::array{Role::tentative,    Role::support, Role::oppose, Role::retract,
                            Role::inconclusive, Role::support, Role::retract}
                     .at(id - 1);
        o.reference = id == 4 ? 2 : id == 7 ? 3 : 0;
        o.kind = 3;
        o.relevance = 99;
        o.confidence = 255;
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    const Claim hypothesis{42, 3, 1, Meaning::number, 9};
    auto stance = [&](EntityId who) { return w.proposition(who, who, hypothesis).value().belief.stance; };
    EXPECT_FALSE(w.proposition(a, a, hypothesis));
    deliver(w, 1, {a, b});
    EXPECT_EQ(stance(a), Stance::possible);
    EXPECT_EQ(latest(w, a).current.stance, Stance::possible);
    deliver(w, 2, {a, b});
    EXPECT_EQ(latest(w, a).current.stance, Stance::believes);
    EXPECT_EQ(stance(a), Stance::believes);
    deliver(w, 3, {a});
    EXPECT_EQ(latest(w, a).current.stance, Stance::doubts);
    EXPECT_EQ(stance(a), Stance::doubts);
    deliver(w, 4, {a});
    EXPECT_EQ(latest(w, a).current.stance, Stance::rejects);
    EXPECT_EQ(stance(a), Stance::rejects);
    EXPECT_EQ(latest(w, b).current.stance, Stance::believes);
    EXPECT_EQ(stance(b), Stance::believes);
    deliver(w, 5, {a});
    EXPECT_EQ(latest(w, a).role, Role::inconclusive);
    deliver(w, 6, {a});
    EXPECT_EQ(latest(w, a).current.stance, Stance::doubts);
    deliver(w, 7, {a});
    auto bytes = save(w);
    ASSERT_EQ(w.restore(bytes, schema(), p, branch), ok);
    const auto history = w.recall(a, a).value().items;
    ASSERT_EQ(history.size(), 7U);
    EXPECT_EQ(history.front().current.stance, Stance::accredited);
    EXPECT_EQ(stance(a), Stance::accredited);
    EXPECT_TRUE(history[5].withdrawn);
    EXPECT_EQ(history[5].then.stance, Stance::believes);
    // Compare the objective typed table with an independent run without memory.
    Campaign control;
    p.memory_rules.reset();
    ASSERT_EQ(control.create(initial(), {}, schema(), p, branch), ok);
    deliver(control, 1, {a, b});
    deliver(control, 2, {a, b});
    for (U id = 3; id <= 7; ++id)
        deliver(control, id, {a});
    auto truth = [](const Bytes &archive) {
        auto get = [&](U at) {
            U n = 0;
            for (unsigned i = 0; i < 8; ++i)
                n |= U(archive.at(at + i)) << (8 * i);
            return n;
        };
        auto start = 224 + get(24) - 4 - get(224 + 96);
        return Bytes(archive.data() + start + 8, archive.data() + start + 8 + get(start));
    };
    EXPECT_EQ(truth(bytes), truth(save(control)));
}
TEST(P10, DecayPartitionsAndPureRecall) {
    auto p = remembered();
    Bytes reference;
    for (U step : {1U, 7U, 64U, 11U}) {
        Campaign w;
        ASSERT_EQ(w.restore(image("enrolled"), schema(), p, branch), ok);
        int expected = 50;
        U tick = 5;
        while (tick < 60) {
            U horizon = std::min<U>(60, tick + step);
            while (tick < horizon) {
                ++tick;
                expected = std::max(0, expected - 1);
            }
            ASSERT_EQ(w.advance(tick).status, completed);
            auto before = save(w);
            if (expected)
                EXPECT_EQ(latest(w, donor).accessibility, expected);
            else
                EXPECT_FALSE(w.recall(donor, donor));
            EXPECT_EQ(save(w), before);
        }
        if (reference.empty())
            reference = save(w);
        EXPECT_EQ(save(w), reference);
        EXPECT_EQ(w.usage().episodes, 2U);
    }
}
TEST(P10, ReinforcementConsolidationAndExpiry) {
    auto p = documents();
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        const auto id = in.terminal.request.key.id;
        o.claim = {90, 1, 1};
        o.kind = static_cast<std::uint16_t>(id);
        o.relevance = id == 1 ? 2 : 10;
        o.channel = Channel::participation;
        o.role = id == 1 ? Role::support : id == 2 ? Role::reinforce : Role::consolidate;
        o.observed = id;
        o.valid_until = 5;
        o.decay = 1;
        o.reference = id == 1 ? 0 : 1;
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    Search q;
    q.kind = 1;
    deliver(w, 1, {b});
    deliver(w, 2, {b});
    EXPECT_EQ(w.recall(b, b, q).value().items.at(0).accessibility, 10);
    deliver(w, 3, {b});
    ASSERT_EQ(w.advance(4).status, completed);
    EXPECT_FALSE(w.recall(b, b, q).value().items.at(0).stale);
    ASSERT_EQ(w.advance(5).status, completed);
    EXPECT_TRUE(w.recall(b, b, q).value().items.at(0).stale);
    q.current_only = true;
    EXPECT_FALSE(w.recall(b, b, q));
    ASSERT_EQ(w.advance(UINT64_MAX).status, completed);
    EXPECT_TRUE(latest(w, b).consolidated);
    EXPECT_EQ(w.usage().roots, 1U);
}
TEST(P10, AppraisalUsesPriorProfileWithoutAutomaticChange) {
    auto p = remembered();
    p.propose = [](const Input &in, Proposal &q) noexcept {
        if (in.previous)
            return true;
        if (!propose(in, q))
            return false;
        q.values[0].amount = in.recipient == a ? 9 : -4;
        return true;
    };
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        if (!in.previous)
            return true;
        auto &o = out.emplace();
        o.claim = {90, 1, 1};
        o.kind = 1;
        o.interpretation = in.previous->values[0].base;
        o.relevance = o.interpretation > 0 ? 20 : 80;
        o.channel = Channel::participation;
        o.role = Role::support;
        o.observed = in.terminal.request.key.due;
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    deliver(w, 1, {a, b});
    const auto previous = w.inspect(a, b);
    deliver(w, 2, {a, b});
    EXPECT_EQ(latest(w, a).relevance, 20);
    EXPECT_EQ(latest(w, b).relevance, 80);
    EXPECT_EQ(latest(w, b).interpretation, -4);
    EXPECT_EQ(w.inspect(a, b), previous);
}

bool revoked = false;
TEST(P11, HiddenUpdatesDoNotInvalidateVisiblePage) {
    auto p = documents();
    p.memory_rules->partition = [](const AgendaRequest &r, EntityId) noexcept {
        return r.key.id > 2 ? Access::restricted : Access::shared;
    };
    p.memory_rules->grant = [](const WorldState &, EntityId who, EntityId owner, Use, Access) noexcept {
        return !revoked && (who == owner || who == a);
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    deliver(w, 1, {b});
    deliver(w, 2, {b});
    Search q;
    q.access = Access::shared;
    q.use = Use::disclosure;
    auto first = w.recall(a, b, q, nullptr, 1);
    ASSERT_TRUE(first && first->next);
    EXPECT_EQ(first->items.front().learned, 2U);
    for (U i = 3; i < 40; ++i)
        deliver(w, i, {b});
    EXPECT_EQ(w.recall(a, b, q, nullptr, 1), first);
    auto token = *first->next;
    auto next = w.recall(a, b, q, &token);
    ASSERT_TRUE(next);
    EXPECT_EQ(next->items.front().learned, 1U);
    EXPECT_FALSE(next->next);
    EXPECT_FALSE(w.recall(b, b, q, &token));
    EXPECT_FALSE(w.recall(a, b, q, nullptr, 65));
    q.kind = 1;
    EXPECT_FALSE(w.recall(a, b, q, &token));
    q.kind = 0;
    revoked = true;
    EXPECT_FALSE(w.recall(a, b, q, &token));
    revoked = false;
    EXPECT_FALSE(w.recall(a, b));
    EXPECT_EQ(w.recall(e, b, q), w.recall(e, EntityId{999}, q));
    auto bytes = save(w);
    ASSERT_EQ(w.restore(bytes, schema(), p, branch), ok);
    EXPECT_FALSE(w.recall(a, b, q, &token));
    EXPECT_EQ(w.recall(a, b, q).value().items.size(), 2U);
    q.access = Access::restricted;
    EXPECT_FALSE(w.recall(a, b, q));
    q.use = Use::inspection;
    EXPECT_EQ(w.recall(a, b, q).value().items.size(), 37U);
}
void replace(Bytes &b, std::size_t at, U n, unsigned width = 8) {
    for (unsigned i = 0; i < width; ++i)
        b[at + i] = static_cast<std::uint8_t>(n >> (i * 8));
}
U read(const Bytes &b, std::size_t at, unsigned width = 8) {
    U n = 0;
    for (unsigned i = 0; i < width; ++i)
        n |= U(b[at + i]) << (i * 8);
    return n;
}
void checksum(Bytes &b, bool inner = true) {
    if (inner) {
        auto n = read(b, 24);
        replace(b, 224 + n - 4, corerpg::detail::save_checksum(std::span{b}.subspan(224, n - 4)), 4);
    }
    replace(b, b.size() - 4, corerpg::detail::save_checksum(std::span{b}.first(b.size() - 4)), 4);
}
TEST(P12, IndependentWireAndLegacyUpgrade) {
    Campaign w;
    auto p = remembered();
    Migration report;
    ASSERT_EQ(w.migrate(golden("source"), schema(), p, branch, report), ok);
    EXPECT_EQ(save(w), image("empty"));
    ASSERT_EQ(w.schedule(gift(1, 5)), completed);
    EXPECT_EQ(w.usage().reserved, 4540U);
    EXPECT_EQ(save(w), image("queued"));
    ASSERT_TRUE(w.advance(5, {1, 64, 64}).more);
    EXPECT_EQ(save(w), image("before"));
    auto delivery = w.pending().value();
    EXPECT_FALSE(w.recall(donor, donor));
    EXPECT_EQ(w.receive(delivery, w.revision(), false, 3).status, effect_limit);
    EXPECT_EQ(save(w), image("before"));
    ASSERT_EQ(w.receive(delivery, w.revision(), true).status, completed);
    EXPECT_EQ(save(w), image("deferred"));
    EXPECT_EQ(w.usage().reserved, 2270U);
    ASSERT_EQ(w.restore(image("deferred"), schema(), p, branch), ok);
    EXPECT_EQ(w.receive(delivery, 0).status, no_change);
    EXPECT_EQ(save(w), image("ack"));
    EXPECT_EQ(w.receive(delivery, 0).status, no_change);
    delivery.terminal.request.actor = recipient;
    EXPECT_EQ(w.receive(delivery, 0).status, key_conflict);
    ASSERT_EQ(w.advance(5).status, completed);
    EXPECT_EQ(save(w), image("enrolled"));
    ASSERT_EQ(w.schedule(gift(2, 6, 2)), completed);
    ASSERT_EQ(w.advance(6).status, completed);
    EXPECT_EQ(save(w), image("rich"));
    ASSERT_EQ(w.upgrade(golden("rich"), schema(), p, branch, report), ok);
    EXPECT_EQ(save(w), image("upgrade"));
    EXPECT_EQ(report.activation_id, 2U);
    EXPECT_FALSE(w.recall(donor, donor));
    EXPECT_EQ(w.usage().receipts, 4U);
    ASSERT_EQ(w.upgrade(golden("queued"), schema(), p, branch, report), ok);
    EXPECT_EQ(w.usage().reserved, 4318U);
    ASSERT_EQ(w.advance(5).status, completed);
    EXPECT_EQ(w.usage().episodes, 0U);
    ASSERT_EQ(w.schedule(gift(2, 6, 2)), completed);
    ASSERT_EQ(w.advance(6).status, completed);
    EXPECT_EQ(w.usage().episodes, 2U);
    admission_fixture::Fixture f;
    auto trusted = f.trusted();
    ASSERT_EQ(w.restore(image("origins"), schema(true), p, branch, {}, &trusted), ok);
    EXPECT_EQ(save(w), image("origins"));
}
TEST(P12, CorruptEpisodeWithRecomputedChecksums) {
    auto p = remembered();
    Campaign w;
    ASSERT_EQ(w.restore(image("before"), schema(), p, branch), ok);
    const auto live = w.pending().value();
    auto held = w.capture();
    auto rich = image("rich");
    const auto end = 224 + read(rich, 24) - 4;
    for (U offset = end - 100 - 444; offset < end; ++offset) {
        auto bad = rich;
        bad[offset] ^= 1;
        checksum(bad);
        ASSERT_NE(w.restore(bad, schema(), p, branch), ok) << offset;
    }
    for (std::size_t n = 0; n < rich.size(); ++n)
        ASSERT_NE(w.restore(std::span{rich}.first(n), schema(), p, branch), ok);
    EXPECT_NE(w.restore(rich, schema(), policy(), branch), ok);
    p.memory_rules->version++;
    EXPECT_NE(w.restore(rich, schema(), p, branch), ok);
    EXPECT_EQ(save(w), image("before"));
    EXPECT_EQ(w.receive(live, w.revision()).status, completed);
    EXPECT_EQ(held.serialize(), image("before"));
}
TEST(P12, DeepHistoryReservationAndContinuation) {
    auto p = documents();
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    for (U i = 1; i <= 128; ++i) {
        ASSERT_EQ(w.schedule(shipment(i, {b})), completed);
        if (i == 63 || i == 100) {
            for (;;) {
                auto r = w.advance(i, {7, 64, 64});
                if (!r.more)
                    break;
                ASSERT_TRUE(r.processed);
            }
            auto bytes = save(w);
            ASSERT_EQ(w.restore(bytes, schema(), p, branch), ok);
            EXPECT_EQ(save(w), bytes);
        }
    }
    auto held = w.capture();
    auto before = held.serialize();
    auto request = shipment(129, {a, b});
    ASSERT_TRUE(w.pressure(request));
    EXPECT_EQ(w.pressure(request)->quota, Quota::episodes);
    EXPECT_EQ(w.schedule(request), limit_exceeded);
    EXPECT_EQ(save(w), before);
    ASSERT_EQ(w.restore(before, schema(), p, branch), ok);
    while (w.advance(128).more) {
    }
    EXPECT_EQ(w.usage().episodes, 128U);
    EXPECT_EQ(w.usage().receipts, 128U);
    EXPECT_EQ(w.usage().reserved, 0U);
    EXPECT_EQ(w.usage().roots, 128U);
    EXPECT_FALSE(w.recall(a, a));
    EXPECT_EQ(held.serialize(), before);
    auto first = w.recall(b, b).value();
    ASSERT_TRUE(first.next);
    EXPECT_EQ(first.items.size(), 64U);
    EXPECT_EQ(w.recall(b, b, {}, &*first.next).value().items.size(), 64U);
}
TEST(P12, InvalidSupportRollsBackPersonality) {
    auto p = remembered();
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        o.kind = 1;
        o.claim = {1, 1, 1};
        o.observed = in.terminal.request.key.due;
        o.channel = Channel::testimony;
        o.role = Role::support;
        o.source = recipient;
        o.reference = 88;
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.restore(image("before"), schema(), p, branch), ok);
    auto delivery = w.pending().value();
    auto prior = w.revision();
    auto result = w.receive(delivery, prior);
    ASSERT_TRUE(result.receipt);
    EXPECT_EQ(result.receipt->outcome, Outcome::rejected);
    EXPECT_EQ(w.revision(), prior);
    EXPECT_EQ(w.usage().owners, 0U);
    EXPECT_EQ(w.usage().episodes, 0U);
}
TEST(P07, HistoricalContractAndPresentCorrection) {
    using namespace biography;
    static_assert(valid(facts, views));
    auto duplicate = facts;
    duplicate[2].history_key = 11;
    EXPECT_FALSE(valid(duplicate, views));
    auto invalid = views;
    invalid[1].lived_year = 200;
    EXPECT_FALSE(valid(facts, invalid));
    EXPECT_EQ(views[1].key, views[2].key);
    EXPECT_NE(views[1].interpretation, views[2].interpretation);
    EXPECT_TRUE(views[4].private_record);
    auto p = documents();
    // Two current deliveries contain a statement about the old award and
    // its correction. No historical event is executed or simulated here.
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        o.claim = {14, 2, 1, Meaning::symbol, 1};
        o.observed = in.terminal.request.key.due;
        o.kind = 4;
        o.relevance = 10;
        o.channel = o.observed == 1 ? Channel::rumor : Channel::certified;
        o.role = o.observed == 1 ? Role::support : Role::oppose;
        o.source = b;
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    EXPECT_EQ(w.now(), 0U);
    EXPECT_FALSE(w.recall(a, a));
    deliver(w, 1, {a});
    EXPECT_EQ(latest(w, a).current.stance, Stance::possible);
    EXPECT_FALSE(latest(w, a).occurred);
    auto bytes = save(w);
    ASSERT_EQ(w.restore(bytes, schema(), p, branch), ok);
    deliver(w, 2, {a});
    EXPECT_EQ(w.now(), 2U);
    EXPECT_EQ(latest(w, a).current.stance, Stance::rejects);
    EXPECT_FALSE(w.recall(b, b));
}
TEST(P08, EqualTicksAndReverseEmissionAcrossRestore) {
    auto p = documents();
    Campaign world;
    ASSERT_EQ(world.create(initial(), {}, schema(), p, branch), ok);
    ASSERT_EQ(world.schedule(shipment(1, {b}, 3)), completed);
    ASSERT_EQ(world.schedule(shipment(2, {b}, 2)), completed);
    ASSERT_EQ(world.schedule(shipment(3, {b}, 2)), completed);
    ASSERT_TRUE(world.advance(3, {1, 64, 64}).more);
    auto delivery = world.pending().value();
    EXPECT_EQ(delivery.terminal.request.key.id, 2U);
    auto bytes = save(world);
    ASSERT_EQ(world.restore(bytes, schema(), p, branch), ok);
    EXPECT_EQ(world.receive(delivery, world.revision()).status, invalid_request);
    EXPECT_FALSE(world.recall(b, b));
    ASSERT_EQ(world.advance(3).status, completed);
    auto saved = save(world);
    ASSERT_EQ(world.restore(saved, schema(), p, branch), ok);
    EXPECT_EQ(save(world), saved);
    EXPECT_EQ(world.usage().episodes, 3U);
    EXPECT_EQ(latest(world, b).learned, 3U);
}
TEST(P07, RevokeOrFailBeforeAcquisition) {
    auto p = documents();
    p.receive = [](const WorldState &, const AgendaRecord &, EntityId who) noexcept {
        return who == c ? Permission::deny : Permission::allow;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    deliver(w, 1, {b, c});
    EXPECT_FALSE(w.recall(c, c));
    auto overdrawn = shipment(2, {b, c});
    std::get<AgendaTransfer>(overdrawn.payload).magnitude = 1001;
    ASSERT_EQ(w.schedule(overdrawn), completed);
    ASSERT_EQ(w.advance(2).status, completed);
    EXPECT_EQ(w.usage().episodes, 1U);
    EXPECT_EQ(w.usage().receipts, 4U);
    EXPECT_EQ(w.usage().reserved, 0U);
    auto empty = shipment(3, {});
    empty.lifecycle->expires_at = 4;
    ASSERT_EQ(w.schedule(empty), completed);
    ASSERT_TRUE(w.advance(3, {1, 64, 64}).more);
    ASSERT_EQ(w.advance(3).status, completed);
    auto bytes = save(w);
    ASSERT_EQ(w.restore(bytes, schema(), p, branch), ok);
    EXPECT_EQ(w.usage().episodes, 1U);
}
TEST(P08, InaccessibleParentCannotBeForwarded) {
    auto p = documents();
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        o.claim = {90, 1, 1};
        o.kind = 1;
        o.observed = in.terminal.request.key.due;
        o.role = Role::support;
        o.relevance = 1;
        o.decay = 1;
        o.channel = o.observed == 1 ? Channel::observation : Channel::testimony;
        o.reference = o.observed == 1 ? 0 : 1;
        o.source = a;
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    deliver(w, 1, {a});
    deliver(w, 2, {b});
    EXPECT_EQ(w.usage().episodes, 1U);
    EXPECT_FALSE(w.recall(b, b));
    auto bytes = save(w);
    ASSERT_EQ(w.restore(bytes, schema(), p, branch), ok);
    EXPECT_EQ(save(w), bytes);
}
TEST(P12, UnresolvedSourceKeepsPendingCredentialAndReserve) {
    auto p = documents();
    p.memory_rules->observe = [](const Input &, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        o.claim = {90, 1, 1};
        o.kind = 1;
        o.role = Role::support;
        o.channel = Channel::certified;
        o.source = EntityId{6};
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    ASSERT_EQ(w.schedule(shipment(1, {a})), completed);
    ASSERT_TRUE(w.advance(1, {1, 64, 64}).more);
    auto before = save(w);
    auto delivery = w.pending().value();
    EXPECT_EQ(w.receive(delivery, w.revision()).status, authorization_required);
    EXPECT_EQ(w.usage().reserved, 2270U);
    EXPECT_EQ(w.usage().receipts, 0U);
    EXPECT_EQ(save(w), before);
}
TEST(P12, NoCrossVersionReinterpretation) {
    auto rich = image("rich");
    const auto n = read(rich, 24);
    EXPECT_FALSE(CampaignPersistence::deserialize_typed(rich, schema()).snapshot);
    EXPECT_FALSE(Persistence::deserialize_typed(std::span{rich}.subspan(224, n), schema()).snapshot);
    CampaignArchiveSnapshot forbidden;
    forbidden.campaign.format_version = 7;
    EXPECT_EQ(HistoryPersistence::validate_active({}, forbidden), HistoryStatus::unsupported_version);
    Campaign w;
    for (auto offset : {8, 232}) {
        for (auto delta : {-1, 1}) {
            auto bad = rich;
            bad[offset] = static_cast<std::uint8_t>(bad[offset] + delta);
            checksum(bad);
            EXPECT_EQ(w.restore(bad, schema(), remembered(), branch),
                      CampaignArchiveStatus::unsupported_version);
        }
    }
}
TEST(P09, PropositionValidityAndUnresolvedAreDistinctFromIgnorance) {
    auto p = documents();
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        const auto id = in.terminal.request.key.id;
        o.claim = id == 1 ? Claim{90, 1, 1, Meaning::symbol, 4, 3, 7}
                          : Claim{91, 1, 1, Meaning::unknown};
        o.channel = id == 1 ? Channel::certified : Channel::observation;
        o.role = id == 1 ? Role::support : Role::inconclusive;
        o.source = a;
        o.observed = in.terminal.request.key.due;
        o.valid_until = 4;
        o.kind = 1;
        o.relevance = 2;
        o.decay = 1;
        o.confidence = 33;
        return true;
    };
    Campaign w;
    const Claim training{90, 1, 1, Meaning::symbol, 4, 3, 7};
    const Claim reported_unknown{91, 1, 1, Meaning::unknown};
    const PropositionStatus accredited{{Stance::accredited, 33}, ClaimValidity::current};
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    deliver(w, 1, {b});
    EXPECT_EQ(w.proposition(b, b, training),
              (PropositionStatus{accredited.belief, ClaimValidity::future}));
    EXPECT_TRUE(w.recall(b, b));
    EXPECT_FALSE(w.proposition(b, b, reported_unknown));
    deliver(w, 2, {b});
    EXPECT_EQ(w.proposition(b, b, reported_unknown),
              (PropositionStatus{{Stance::unresolved, 0}, ClaimValidity::current}));
    auto wrong_value = training;
    wrong_value.value = 5;
    EXPECT_FALSE(w.proposition(b, b, wrong_value));
    ASSERT_EQ(w.advance(3).status, completed);
    EXPECT_EQ(w.proposition(b, b, training), accredited);
    ASSERT_EQ(w.advance(6).status, completed);
    EXPECT_FALSE(w.recall(b, b));
    EXPECT_EQ(w.proposition(b, b, training), accredited);
    ASSERT_EQ(w.advance(7).status, completed);
    EXPECT_EQ(w.proposition(b, b, training),
              (PropositionStatus{accredited.belief, ClaimValidity::expired}));
}

TEST(P10, PropositionSurvivesAllEpisodesAndKeepsCampaignPure) {
    Campaign w;
    const auto p = remembered();
    const Claim claim{90, 1, 1};
    ASSERT_EQ(w.restore(image("rich"), schema(), p, branch), ok);
    ASSERT_EQ(w.open_stream(577), completed);
    const auto acquired = w.proposition(recipient, recipient, claim);
    ASSERT_EQ(acquired, (PropositionStatus{{Stance::believes, 42}, ClaimValidity::current}));
    ASSERT_TRUE(w.recall(recipient, recipient));
    ASSERT_EQ(w.advance(56).status, completed);
    const auto stable = save(w);
    const auto revision = w.revision();
    for (int repeat = 0; repeat < 20; ++repeat) {
        EXPECT_FALSE(w.recall(recipient, recipient));
        EXPECT_EQ(w.proposition(recipient, recipient, claim), acquired);
        EXPECT_FALSE(w.pending());
    }
    EXPECT_EQ(w.now(), 56U);
    EXPECT_EQ(w.revision(), revision);
    EXPECT_EQ(w.usage().receipts, 4U);
    EXPECT_EQ(w.usage().streams, 1U);
    EXPECT_EQ(save(w), stable);
    ASSERT_EQ(w.restore(stable, schema(), p, branch), ok);
    EXPECT_FALSE(w.recall(recipient, recipient));
    EXPECT_EQ(w.proposition(recipient, recipient, claim), acquired);
    EXPECT_EQ(save(w), stable);
}

TEST(P11, PropositionGrantsHidePrivateSupportAndPartialFrontiers) {
    auto p = documents();
    p.memory_rules->partition = [](const AgendaRequest &r, EntityId) noexcept {
        return r.key.id == 1 ? Access::shared : Access::restricted;
    };
    p.memory_rules->grant = [](const WorldState &, EntityId who, EntityId owner, Use, Access) noexcept {
        return !revoked && (who == owner || who == a);
    };
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        o.claim = {90, 1, 1};
        o.channel = Channel::observation;
        o.role = in.terminal.request.key.id == 1 ? Role::support : Role::oppose;
        o.kind = 1;
        o.relevance = 10;
        o.confidence = in.terminal.request.key.id == 1 ? 12 : 99;
        return true;
    };
    Campaign w;
    const Claim claim{90, 1, 1};
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    deliver(w, 1, {b});
    const auto shared = w.proposition(a, b, claim, Access::shared, Use::disclosure);
    EXPECT_EQ(shared, (PropositionStatus{{Stance::believes, 12}, ClaimValidity::current}));
    ASSERT_EQ(w.schedule(shipment(2, {b})), completed);
    ASSERT_TRUE(w.advance(2, {1, 64, 64}).more);
    const auto partial = save(w);
    EXPECT_FALSE(w.proposition(a, b, claim, Access::shared, Use::disclosure));
    EXPECT_EQ(save(w), partial);
    ASSERT_EQ(w.advance(2).status, completed);
    EXPECT_EQ(w.proposition(a, b, claim, Access::shared, Use::disclosure), shared);
    EXPECT_EQ(w.proposition(b, b, claim, Access::restricted),
              (PropositionStatus{{Stance::rejects, 99}, ClaimValidity::current}));
    EXPECT_FALSE(w.proposition(a, b, claim, Access::restricted, Use::disclosure));
    EXPECT_EQ(w.proposition(e, b, claim, Access::shared, Use::disclosure),
              w.proposition(e, EntityId{999}, claim, Access::shared, Use::disclosure));
    EXPECT_FALSE(w.proposition(a, b, Claim{91, 1, 1}, Access::shared, Use::disclosure));
    revoked = true;
    const auto denied = w.proposition(a, b, claim, Access::shared, Use::disclosure);
    revoked = false;
    EXPECT_FALSE(denied);
    EXPECT_EQ(w.proposition(a, b, claim, Access::shared, Use::disclosure), shared);
}
TEST(P11, PropositionSearchIncludesOldestAtJournalCapacity) {
    auto p = documents();
    p.memory_rules->observe = [](const Input &in, std::optional<Observation> &out) noexcept {
        auto &o = out.emplace();
        o.claim = {in.terminal.request.key.id, 1, 1};
        o.channel = Channel::observation;
        o.role = Role::support;
        o.kind = 1;
        o.relevance = 1;
        o.decay = 1;
        o.observed = in.terminal.request.key.due;
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    for (U id = 1; id <= 128; ++id)
        deliver(w, id, {b});
    deliver(w, 129, {c});
    ASSERT_EQ(w.advance(130).status, completed);
    EXPECT_FALSE(w.recall(b, b));
    EXPECT_EQ(w.proposition(b, b, Claim{1, 1, 1}),
              (PropositionStatus{{Stance::believes, 0}, ClaimValidity::current}));
    EXPECT_FALSE(w.proposition(b, b, Claim{129, 1, 1}));
    EXPECT_TRUE(w.proposition(c, c, Claim{129, 1, 1}));
    EXPECT_EQ(w.usage().episodes, 129U);
}
} // namespace
