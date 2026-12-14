#include "../src/persistence_internal.hpp"
#include "../src/psychology_internal.hpp"
#include "fixtures/physiology/pack.hpp"
#include "fixtures/agenda_i4_fixture.hpp"
#include "fixtures/social/domains.hpp"
#include <corerpg/inspector.hpp>
#include <gtest/gtest.h>
namespace {
using namespace domains;
namespace pf = physiology_fixture;
namespace bio = corerpg::psych::body;
using enum TimelineStatus;

Policy field(bool alternative = false) {
    auto p = domain();
    p.authorize = pf::permit;
    auto& r = p.body_rules.emplace(pf::rules());
    r.manifest = {'D', static_cast<unsigned char>(alternative)};
    // A second pack omits food entirely. A consignment here causes exertion only.
    if (alternative) {
        auto& b = r.catalog.front();
        b.key = "test.pack:solar";
        b.measures.erase(b.measures.begin());
        b.tasks[0].weights = {0, 0, -2};
        b.tasks[1].weights = {-2, -4, 0};
    }
    r.apply = [](const AgendaRecord& e, EntityId owner, bio::Key, bio::Effects& q) noexcept {
        const auto& t = *transfer(e.request);
        if (owner != t.target || t.magnitude != 1)
            return true;
        switch (t.action_kind) {
        case 2: // confirmed unit to consumption
            q.entries[q.count++] = {1, -40};
            q.entries[q.count++] = {4, 10, -2};
            break;
        case 33: // heavy load with accredited functional restriction
            q.entries[q.count++] = {2, 120, -5};
            q.entries[q.count++] = {3, 20};
            break;
        case 34:
            q.entries[q.count++] = {1, INT64_MAX};
            break;
        case 35:
            q.entries[q.count++] = {2, 0, 0};
            break;
        case 36:
            q.entries[q.count++] = {2, 0, -5};
            break;
        case 37:
            q.entries[q.count++] = {4, 30, -1};
            break;
        }
        return true;
    };
    if (alternative)
        r.apply = [](const AgendaRecord& e, EntityId owner, bio::Key, bio::Effects& q) noexcept {
            const auto& t = *transfer(e.request);
            if (owner == t.target && t.action_kind == 37 && t.magnitude == 1)
                q.entries[q.count++] = {3, 60, -2};
            return true;
        };
    return p;
}
auto value(const Campaign& w, std::string_view key) {
    return w.condition(learner, learner, key).value().value;
}
void start(Campaign& w, const Policy& p, int rate = 0) {
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    send(w, 1, 1);
    ASSERT_EQ(w.enroll_temporal(pf::anchor(learner, rate), pf::consent), completed);
}
TEST(AutonomyStorage, MigratesB4WithPendingReservationsAndChecksExactBudgets) {
    const auto policy = field();
    Campaign historical;
    start(historical, policy);
    auto pending = order(2, 2, {learner}, 9);
    ASSERT_EQ(historical.schedule(pending), completed);
    const auto old = save(historical);

    auto profile = schema();
    profile.save_budget.storage = ArchiveStorage::autonomy;
    profile.save_budget.limits.max_bytes = 256ULL * 1024 * 1024;
    AgendaConfig expanded;
    expanded.storage = ArchiveStorage::autonomy;
    expanded.limits = profile.save_budget.limits;
    expanded.entry_bytes = 64ULL * 1024 * 1024;

    Campaign migrated;
    Migration report;
    ASSERT_EQ(migrated.expand_storage(old, expanded, profile, policy, branch, report), ok);
    const auto image = save(migrated);
    ASSERT_GT(image.size(), 336u);
    EXPECT_EQ(image[8], 12);
    EXPECT_EQ(image[224 + 8], 10);
    EXPECT_EQ(report.source_size, old.size());
    EXPECT_EQ(report.target_size, image.size());
    EXPECT_EQ(save(historical), old);
    EXPECT_EQ(migrated.usage().reserved, historical.usage().reserved);
    EXPECT_EQ(migrated.usage().agenda_charge, historical.usage().agenda_charge);
    EXPECT_EQ(CampaignPersistence::deserialize(image, expanded.limits).status,
              CampaignArchiveStatus::unsupported_version);

    auto old_config = expanded;
    old_config.storage = ArchiveStorage::historical;
    EXPECT_EQ(historical.create(initial(), old_config, schema(), policy, branch), CampaignArchiveStatus::limit_exceeded);
    EXPECT_EQ(save(historical), old);
    auto bad_config = expanded;
    ++bad_config.entry_bytes;
    EXPECT_EQ(migrated.expand_storage(old, bad_config, profile, policy, branch, report),
              CampaignArchiveStatus::limit_exceeded);
    EXPECT_EQ(save(migrated), image);

    bad_config = expanded;
    bad_config.limits.max_bytes = migrated.usage().root_charge - 1;
    EXPECT_EQ(migrated.expand_storage(old, bad_config, profile, policy, branch, report),
              CampaignArchiveStatus::limit_exceeded);
    EXPECT_EQ(save(migrated), image);
    ++bad_config.limits.max_bytes;
    ASSERT_EQ(migrated.expand_storage(old, bad_config, profile, policy, branch, report), ok);
    const auto exact = save(migrated);
    Campaign restored;
    ASSERT_EQ(restored.restore(exact, profile, policy, branch, expanded.limits), ok);
    EXPECT_EQ(save(restored), exact);
    ASSERT_EQ(restored.advance(9).status, completed);
    ASSERT_EQ(historical.advance(9).status, completed);
    EXPECT_EQ(value(restored, pf::food), value(historical, pf::food));

    auto damaged = exact;
    damaged.back() ^= 1;
    EXPECT_EQ(migrated.restore(damaged, profile, policy, branch, expanded.limits),
              CampaignArchiveStatus::checksum_mismatch);
    EXPECT_EQ(save(migrated), exact);
}

TEST(AutonomyStorage, RejectsOversizeFramingAndFutureFormatsBeforePublication) {
    auto profile = schema();
    profile.save_budget.storage = ArchiveStorage::autonomy;
    profile.save_budget.limits.max_bytes = 256ULL * 1024 * 1024;
    AgendaConfig config;
    config.storage = ArchiveStorage::autonomy;
    config.entry_bytes = 64ULL * 1024 * 1024;
    config.limits = profile.save_budget.limits;
    Campaign world;
    const auto policy = field();
    ASSERT_EQ(world.create(initial(), config, profile, policy, branch), ok);
    const auto before = save(world);
    const auto write = [](Bytes &image, std::size_t offset, U value, unsigned width) {
        for (unsigned i = 0; i < width; ++i)
            image[offset + i] = static_cast<std::uint8_t>(value >> (i * 8));
    };
    const auto seal_independently = [&](Bytes &image, std::size_t start, std::size_t end) {
        std::uint32_t crc = 0xFFFFFFFFu;
        for (auto byte : std::span{image}.subspan(start, end - start)) {
            crc ^= byte;
            for (unsigned bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ ((crc & 1u) ? 0x82F63B78u : 0u);
        }
        write(image, end, ~crc, 4);
    };
    U core_size{};
    for (unsigned i = 0; i < 8; ++i) core_size |= U{before[24 + i]} << (8 * i);
    for (const auto &[offset, maximum] : std::array<std::pair<std::size_t,U>, 4>{
            {{96, config.entry_bytes}, {120, config.limits.max_bytes},
             {224 + 96, 64ULL * 1024 * 1024}, {224 + 104, 32ULL * 1024 * 1024}}}) {
        auto malformed = before;
        write(malformed, offset, maximum + 1, 8);
        if (offset >= 224) seal_independently(malformed, 224, 224 + core_size - 4);
        seal_independently(malformed, 0, malformed.size() - 4);
        EXPECT_EQ(world.restore(malformed, profile, policy, branch, config.limits), CampaignArchiveStatus::limit_exceeded);
        EXPECT_EQ(save(world), before);
    }
    auto future = before;
    write(future, 8, 13, 4);
    seal_independently(future, 0, future.size() - 4);
    EXPECT_NE(world.restore(future, profile, policy, branch, config.limits), ok);
    EXPECT_EQ(save(world), before);
}

namespace auto_ai = corerpg::psych::autonomy;
bool decision_permitted = true;

Policy autonomous_policy(bool alternative = false) {
    auto policy = field(alternative);
    auto &rules = policy.autonomy_rules.emplace();
    rules.version = 1;
    rules.manifest = {'A', static_cast<unsigned char>(alternative)};
    rules.permit = [](const WorldState &, EntityId, const auto_ai::Key &key, U) noexcept {
        return key.action == 10 || (decision_permitted && key.action == 20);
    };
    auto_ai::Rule routine;
    routine.action = 10;
    routine.version = 1;
    routine.end = 25;
    auto_ai::Rule learned = routine;
    learned.action = 20;
    learned.remembered_kind = 2;
    learned.weights[static_cast<std::size_t>(auto_ai::Signal::memory)] = 100;
    auto_ai::Rule unavailable = routine;
    unavailable.action = 30;
    unavailable.capacity = pf::attention;
    unavailable.minimum_capacity = 1000;
    unavailable.cost = 1000;
    unavailable.weights[static_cast<std::size_t>(auto_ai::Signal::cost)] = 1000;
    auto_ai::Rule hidden = unavailable;
    hidden.action = 40;
    hidden.destination = witness;
    rules.catalog = {routine, learned, unavailable, hidden};
    return policy;
}

auto expanded_profile() {
    auto profile = schema();
    profile.save_budget.storage = ArchiveStorage::autonomy;
    profile.save_budget.limits.max_bytes = archive_ceilings(ArchiveStorage::autonomy).root_bytes;
    return profile;
}

auto expanded_config() {
    AgendaConfig config;
    config.storage = ArchiveStorage::autonomy;
    config.entry_bytes = archive_ceilings(config.storage).agenda_bytes;
    config.limits = expanded_profile().save_budget.limits;
    return config;
}

TEST(AutonomyDecision, IndependentArgmaxHardGatesAndHysteresis) {
    std::array<auto_ai::Candidate, 3> input{};
    for (unsigned i = 0; i < input.size(); ++i) {
        auto &c = input[i];
        c.key = {3 - i, 1, 0, {}};
        c.end = 100;
        c.gates = {true, true, true, true, true, true, true, true};
        c.weights[0] = 3;
    }
    for (int a : {-2, 0, 7})
        for (int b : {-2, 0, 7})
            for (unsigned mask = 0; mask < 8; ++mask) {
                const std::array scores{a * 3, b * 3, 300};
                const unsigned actions[3] = {3, 2, 1};
                unsigned expected{};
                int maximum = -10000;
                for (std::size_t i = 0; i < input.size(); ++i) {
                    const bool allow = (mask & (1U << i)) != 0;
                    input[i].gates.permission = allow;
                    input[i].signals[0] = static_cast<std::int16_t>(scores[i] / 3);
                    if (allow && scores[i] >= maximum) {
                        maximum = scores[i];
                        expected = actions[i];
                    }
                }
                const auto obtained = auto_ai::select(input, 0);
                if (expected) {
                    ASSERT_TRUE(obtained.choice);
                    EXPECT_EQ(obtained.choice->key.action, expected);
                    EXPECT_EQ(obtained.choice->utility, maximum);
                } else EXPECT_EQ(obtained.status, auto_ai::Status::no_action);
            }
    input[2].gates.permission = false;
    input[0].signals[0] = 1;
    input[1].signals[0] = 2;
    EXPECT_TRUE(auto_ai::select(input, 0, input[0].key, 3).choice->retained);
    input[0].gates.resources = false;
    EXPECT_EQ(auto_ai::select(input, 0, input[0].key, 3).choice->key, input[1].key);
    input[0].weights[0] = 1001;
    EXPECT_EQ(auto_ai::select(input, 0).status, auto_ai::Status::invalid);
    std::array<auto_ai::Candidate, auto_ai::max_candidates + 1> oversize{};
    EXPECT_EQ(auto_ai::select(oversize, 0).status, auto_ai::Status::limit);
}

TEST(AutonomyDecision, MemoryCounterfactualPermissionAndSameTickRoundtrip) {
    auto profile = expanded_profile();
    auto config = expanded_config();
    for (bool alternative : {false, true}) {
        auto policy = autonomous_policy(alternative);
        Bytes previous;
        for (bool memory : {false, true, false}) {
            Campaign world;
            ASSERT_EQ(world.create(initial(), config, profile, policy, branch), ok);
            send(world, 1, 1);
            ASSERT_EQ(world.enroll_temporal(pf::anchor(learner, 0), pf::consent), completed);
            send(world, 2, memory ? 2 : 32);
            const auto view = world.decision_view(learner, learner);
            ASSERT_TRUE(view);
            EXPECT_EQ(view->count, 3u);
            EXPECT_FALSE(view->options().back().gates.capability);
            EXPECT_FALSE(world.decision_view(witness, learner));
            EXPECT_EQ(world.wake(learner, 3, 3, DecisionTrigger::opportunity), completed);
            auto suspended = world.advance(3, {64, 0, 64, 0});
            ASSERT_EQ(suspended.status, action_limit);
            EXPECT_EQ(suspended.events, 1u);
            EXPECT_EQ(suspended.effects, 0u);
            const auto prefix = save(world);
            Campaign resumed;
            ASSERT_EQ(resumed.restore(prefix, profile, policy, branch, config.limits), ok);
            EXPECT_EQ(save(resumed), prefix);
            ASSERT_EQ(world.advance(3).decisions, 1u);
            EXPECT_EQ(resumed.advance(3).decisions, 1u);
            const auto intent = world.intention(learner, learner);
            ASSERT_TRUE(intent);
            EXPECT_EQ(intent->key.action, memory ? 20u : 10u);
            EXPECT_EQ(intent->id, 3u);
            EXPECT_EQ(intent->review, 4u);
            EXPECT_EQ(world.wake(learner, 3, 3, DecisionTrigger::opportunity), no_change);
            EXPECT_EQ(save(resumed), save(world));
            if (!memory && previous.empty()) previous = save(world);
            else if (!memory) EXPECT_EQ(save(world), previous);

            if (memory) {
                decision_permitted = false;
                EXPECT_FALSE(world.intention(learner, learner));
                ASSERT_EQ(world.wake(learner, 5, 4, DecisionTrigger::permission), completed);
                EXPECT_EQ(world.advance(4).decisions, 1u);
                decision_permitted = true;
                ASSERT_TRUE(world.intention(learner, learner));
                EXPECT_EQ(world.intention(learner, learner)->key.action, 10u);
            }
            ASSERT_EQ(world.advance(25).status, completed);
            EXPECT_FALSE(world.intention(learner, learner));
        }
    }
}

TEST(AutonomyDecision, ReceiptWakesAndPartitionsProduceTheSameImage) {
    auto policy = autonomous_policy();
    policy.autonomy_rules->wake_kinds = {2};
    const auto config = expanded_config();
    const auto profile = expanded_profile();
    Bytes reference;
    for (U step : {1U, 7U, 64U, 0U}) {
        Campaign world;
        ASSERT_EQ(world.create(initial(), config, profile, policy, branch), ok);
        send(world, 1, 1);
        ASSERT_EQ(world.schedule(order(2, 2, {learner}, 4)), completed);
        U horizon = 1;
        U decisions = 0;
        while (horizon < 30) {
            horizon = std::min<U>(30, horizon + (step ? step : 1 + (horizon * 11) % 7));
            for (;;) {
                const auto advanced = world.advance(horizon, {1, 64, 64, 1});
                decisions += advanced.decisions;
                if (!advanced.more) {
                    ASSERT_EQ(advanced.status, completed);
                    break;
                }
                ASSERT_EQ(advanced.status, action_limit);
            }
        }
        EXPECT_EQ(decisions, 2u);
        EXPECT_EQ(world.last_agenda_id(), 4u);
        EXPECT_FALSE(world.intention(learner, learner));
        if (reference.empty()) reference = save(world);
        else EXPECT_EQ(save(world), reference);
    }
}

TEST(AutonomyDecision, ResourceKnowledgeEffectiveCapacityAndPlayerUseSameRules) {
    const auto profile = expanded_profile();
    const auto config = expanded_config();
    const auto stock = [](Campaign &world, U amount) {
        auto register_resource = agenda_fixture::commitment_request(2, 2, learner,
            {.operation = CommitmentOperation::register_resource, .resource = witness, .quantity = amount});
        ASSERT_EQ(world.schedule(register_resource), completed);
        ASSERT_EQ(world.advance(2).status, completed);
    };
    for (bool known : {false, true}) {
        for (U count : {1, 2}) {
            for (std::uint32_t explicit_request : {0, 20}) {
                auto source = initial();
                if (known)
                    source.knowledge.push_back({learner, KnownFact{FactKey{witness}, true}});
                auto policy = autonomous_policy();
                policy.authorize = [](const WorldState &w, const AgendaRequest &r, const AgendaRecord *prior) noexcept {
                    return std::holds_alternative<AgendaCommitmentStep>(r.payload) || pf::permit(w, r, prior);
                };
                auto &rule = policy.autonomy_rules->catalog[1];
                rule.resource = witness;
                rule.quantity = 2;
                rule.cost = 100;
                rule.weights[static_cast<std::size_t>(auto_ai::Signal::cost)] = 100;
                Campaign world;
                ASSERT_EQ(world.create(source, config, profile, policy, branch), ok);
                send(world, 1, 1);
                stock(world, count);
                const auto view = world.decision_view(learner, learner);
                ASSERT_TRUE(view);
                EXPECT_EQ(view->count, known ? 4u : 2u);
                ASSERT_EQ(world.wake(learner, 3, 3, DecisionTrigger::opportunity, 0, explicit_request), completed);
                ASSERT_EQ(world.advance(3).status, completed);
                const auto proposal = world.intention(learner, learner);
                if (known && count == 2) {
                    ASSERT_TRUE(proposal);
                    EXPECT_EQ(proposal->key.action, 20u);
                } else if (explicit_request) {
                    EXPECT_FALSE(proposal);
                } else {
                    ASSERT_TRUE(proposal);
                    EXPECT_EQ(proposal->key.action, 10u);
                }
            }
        }
    }
}

TEST(AutonomyDecision, ExhaustedReviewBudgetPreservesRecoverableWake) {
    auto policy = autonomous_policy();
    const auto profile = expanded_profile();
    auto config = expanded_config();
    Campaign reference;
    ASSERT_EQ(reference.create(initial(), config, profile, policy, branch), ok);
    send(reference, 1, 1);
    ASSERT_EQ(reference.wake(learner, 2, 2, DecisionTrigger::opportunity), completed);
    ASSERT_EQ(reference.advance(2).status, completed);
    const auto required = reference.usage().agenda_charge;
    for (U delta : {1U, 0U}) {
        config.entry_bytes = required - delta;
        Campaign world;
        ASSERT_EQ(world.create(initial(), config, profile, policy, branch), ok);
        send(world, 1, 1);
        ASSERT_EQ(world.wake(learner, 2, 2, DecisionTrigger::opportunity), completed);
        ASSERT_EQ(world.advance(2, {64, 64, 64, 0}).status, action_limit);
        const auto first = save(world);
        const auto advanced = world.advance(2);
        if (!delta) {
            EXPECT_EQ(advanced.status, completed);
            EXPECT_EQ(world.usage().agenda_charge, config.entry_bytes);
        } else {
            EXPECT_EQ(advanced.status, limit_exceeded);
            EXPECT_TRUE(advanced.more);
            EXPECT_EQ(world.last_agenda_id(), 2u);
            EXPECT_EQ(save(world), first);
            ASSERT_EQ(world.restore(first, profile, policy, branch, config.limits), ok);
            EXPECT_EQ(world.advance(2).status, limit_exceeded);
            EXPECT_EQ(save(world), first);
        }
    }
}

TEST(P19, ProfileApplicabilityAndParity) {
    Campaign player, npc, solar, off;
    start(player, field());
    start(npc, field());
    start(solar, field(true));
    ASSERT_EQ(off.create(initial(), {}, schema(), domain(), branch), ok);
    send(off, 1, 1);
    for (auto* w : {&player, &npc, &solar, &off}) {
        send(*w, 2, 37);
        EXPECT_EQ(w->advance(7).status, completed);
    }
    EXPECT_EQ(save(player), save(npc));
    EXPECT_EQ(value(player, pf::stress), 25);
    EXPECT_EQ(value(solar, pf::stress), 50);
    EXPECT_EQ(value(player, pf::injury), 0);
    EXPECT_FALSE(solar.condition(learner, learner, pf::food));
    EXPECT_EQ(solar.usage().measures, 3u);
    EXPECT_EQ(off.usage().bodies + off.usage().anchors + off.usage().body_reserved, 0u);
    EXPECT_FALSE(off.capacity(learner, learner, pf::attention));
    EXPECT_EQ(player.capacity(learner, learner, pf::attention)->score, 547);
    EXPECT_EQ(solar.capacity(learner, learner, pf::attention)->score, 540);
    EXPECT_EQ(aims(player), aims(solar));
}
TEST(P19, InvalidRegistryAndDuplicateAuthority) {
    Campaign w;
    for (int i = 0; i < 9; ++i) {
        auto p = field();
        auto& b = p.body_rules->catalog[0];
        switch (i) {
        case 0:
            b.measures[0].scale = 4;
            break;
        case 1:
            b.measures[0].initial = -1;
            break;
        case 2:
            b.measures[0].key = dim(8);
            break;
        case 3:
            b.measures[0].key = b.temporal_key;
            break;
        case 4:
            b.tasks[0].divisor = 0;
            break;
        case 5:
            b.tasks[0].aptitude = 4;
            break;
        case 6:
            b.measures[0].max_rate = INT32_MIN;
            break;
        case 7:
            p.body_rules->version = 0;
            break;
        case 8:
            b.tasks[0].weights[4] = 1;
            break;
        }
        EXPECT_NE(w.create(initial(), {}, schema(), p, branch), ok) << i;
    }
}
TEST(P20, ExactDiscreteRestAndPartition) {
    Bytes previous;
    for (auto part : {200u, 1u, 7u, 64u, 0u}) {
        auto p = field();
        Campaign w;
        start(w, p, 3);
        // Keep a second sleeper subscribed elsewhere. No delivery on either crossing.
        ASSERT_EQ(w.enroll_temporal(pf::anchor(witness, 3, 82), pf::consent), completed);
        const std::array<std::pair<int, int>, 7> changes{
            {{9, -2}, {12, 0}, {16, 5}, {19, -7}, {26, 0}, {35, 10}, {140, -10}}};
        U id = 1;
        for (auto [tick, rate] : changes)
            ASSERT_EQ(w.schedule(pf::effort(learner, ++id, tick, rate)), completed);
        int x = 0, rate = 3, other = 0, crossings = 0;
        U events = 0;
        unsigned next = part ? part : 3;
        for (unsigned t = 2; t <= 200; t++) {
            int y = std::clamp(x + rate, 0, 1000), z = std::min(other + 3, 1000);
            for (int h : {30, 31}) {
                crossings += (x >= h) != (y >= h);
                crossings += (other >= h) != (z >= h);
            }
            x = y;
            other = z;
            for (auto [tick, v] : changes)
                if (static_cast<unsigned>(tick) == t)
                    rate = v;
            if (t != 200 && t < next)
                continue;
            next = t + (part ? part : 1 + (t * 11) % 23);
            auto result = w.advance(t);
            ASSERT_EQ(result.status, completed);
            events += result.events;
            ASSERT_EQ(value(w, pf::fatigue), x) << t;
            ASSERT_EQ(value(w, pf::food), 99 + static_cast<int>(t));
            ASSERT_EQ(w.capacity(learner, learner, pf::attention)->score, (5500 - x) / 10);
            if (part == 1 || part == 0) {
                auto bytes = save(w);
                ASSERT_EQ(w.restore(bytes, schema(), p, branch), ok) << t;
                ASSERT_EQ(save(w), bytes);
            }
        }
        EXPECT_EQ(events, changes.size() + crossings);
        EXPECT_EQ(w.usage().receipts, 1u);
        if (!previous.empty())
            EXPECT_EQ(save(w), previous);
        previous = save(w);
    }
}
TEST(P20, TieBeforeChangeBudgetAndContinuation) {
    Campaign w;
    auto p = field();
    start(w, p, 8);
    ASSERT_EQ(w.schedule(pf::effort(learner, 2, 5, -4)), completed);
    ASSERT_EQ(w.advance(4).status, completed);
    auto prior = save(w);
    ASSERT_EQ(w.restore(prior, schema(), p, branch), ok);
    auto first = w.advance(5, {1, 64, 1});
    ASSERT_TRUE(first.more);
    EXPECT_EQ(first.events, 1u);
    EXPECT_FALSE(w.capacity(learner, learner, pf::attention));
    auto half = save(w);
    ASSERT_EQ(w.restore(half, schema(), p, branch), ok);
    auto second = w.advance(5, {64, 0, 64});
    EXPECT_EQ(second.events, 1u);
    EXPECT_EQ(second.status, effect_limit);
    EXPECT_EQ(w.advance(5).events, 1u);
    EXPECT_EQ(value(w, pf::fatigue), 32);
    EXPECT_EQ(w.usage().crossing_reserve, 212u);
    auto after = save(w);
    ASSERT_EQ(w.restore(after, schema(), p, branch), ok);
    EXPECT_EQ(w.advance(6).events, 2u);
    EXPECT_EQ(value(w, pf::fatigue), 28);
    EXPECT_EQ(w.advance(UINT64_MAX).events, 0u);
    EXPECT_EQ(value(w, pf::fatigue), 0);
    EXPECT_EQ(value(w, pf::food), 1000);
}
TEST(P20, CancelPendingRateAndRejectUnauthorizedChange) {
    Campaign w;
    start(w, field(), 3);
    auto rest = pf::effort(learner, 2, 5, -3);
    rest.lifecycle.emplace().expires_at = 6;
    ASSERT_EQ(w.schedule(rest), completed);
    AgendaRequest cancel;
    cancel.actor = learner;
    cancel.key = {4, AgendaClass::control, 3};
    cancel.payload = AgendaControl{AgendaControlKind::cancel, 2, 0, 12, 7, 15};
    ASSERT_EQ(w.schedule(cancel), completed);
    ASSERT_EQ(w.schedule(pf::effort(learner, 4, 6, -11)), completed);
    EXPECT_EQ(w.advance(11).events, 4u);
    EXPECT_EQ(value(w, pf::fatigue), 30);
}
// Inspect the saved typed stock independently of the B4 effect and the callback.
U stock_at(const Bytes& bytes, EntityId owner) {
    corerpg::psych::detail::Root copy;
    copy.decode(bytes, schema(), {}, nullptr, nullptr);
    auto v = typed::TypedState::property(copy.world, owner, stock);
    return std::get<typed::UnsignedValue>(std::get<typed::ScalarValue>(v.value.value()))
        .amount.value();
}
TEST(P21, MealRequiresExecutionAndOneReceipt) {
    Campaign w;
    auto p = field();
    start(w, p);
    const auto inventory = save(w);
    auto fail = order(2, 2);
    std::get<AgendaTransfer>(fail.payload).expected_revision = 0;
    ASSERT_EQ(w.schedule(fail), completed);
    ASSERT_TRUE(w.advance(2, {1, 64, 64}).more);
    auto prior = w.pending().value();
    EXPECT_EQ(w.receive(prior, w.revision()).receipt.value().outcome, Outcome::unsuccessful);
    EXPECT_EQ(value(w, pf::food), 101);
    EXPECT_EQ(stock_at(save(w), helper), stock_at(inventory, helper));
    EXPECT_EQ(stock_at(save(w), learner), stock_at(inventory, learner));
    auto meal = order(3, 2);
    ASSERT_EQ(w.schedule(meal), completed);
    EXPECT_EQ(w.usage().body_reserved, 0u);
    const auto rev = w.revision();
    ASSERT_TRUE(w.advance(3, {1, 64, 64}).more);
    EXPECT_EQ(w.revision(), rev + 1);
    auto pair = w.pending().value();
    auto before = save(w);
    EXPECT_EQ(stock_at(before, helper) + 1, stock_at(inventory, helper));
    EXPECT_EQ(stock_at(before, learner), stock_at(inventory, learner) + 1);
    EXPECT_EQ(w.receive(pair, w.revision(), false, 1).status, effect_limit);
    EXPECT_EQ(save(w), before);
    EXPECT_FALSE(w.condition(learner, learner, pf::food));
    ASSERT_EQ(w.receive(pair, w.revision(), true).receipt.value().outcome, Outcome::applied);
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    EXPECT_EQ(w.receive(pair, 0).status, no_change);
    EXPECT_EQ(w.revision(), rev + 2);
    EXPECT_EQ(value(w, pf::food), 62);
    EXPECT_EQ(w.receive(pair, 0).status, no_change);
    EXPECT_EQ(value(w, pf::food), 62);
    EXPECT_EQ(stock_at(save(w), helper), stock_at(before, helper));
    EXPECT_EQ(stock_at(save(w), learner), stock_at(before, learner));
}
TEST(P21, LateFailureDiscardsAllFourFamilies) {
    auto p = field();
    p.body_rules->apply = [](const AgendaRecord&, EntityId, bio::Key, bio::Effects& q) noexcept {
        if (pf::technical)
            return false;
        q.entries[q.count++] = {1, -1};
        q.entries[q.count++] = {3, 0, 1}; // persistent channel forbids recovery by elapsed time
        return true;
    };
    Campaign w;
    ASSERT_EQ(w.create(initial(), {}, schema(), p, branch), ok);
    const auto inventory = save(w);
    ASSERT_EQ(w.schedule(order(1, 1)), completed);
    EXPECT_EQ(w.usage().body_reserved, 89u);
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    ASSERT_TRUE(w.advance(1, {1, 64, 64}).more);
    const auto image = save(w);
    EXPECT_EQ(stock_at(image, helper) + 1, stock_at(inventory, helper));
    EXPECT_EQ(stock_at(image, learner), stock_at(inventory, learner) + 1);
    ASSERT_EQ(w.restore(image, schema(), p, branch), ok);
    const auto e = w.pending().value();
    const auto snap = w.capture();
    const auto rev = w.revision();
    pf::technical = true;
    auto failure = w.receive(e, rev);
    pf::technical = false;
    EXPECT_FALSE(failure.receipt);
    EXPECT_EQ(save(w), image);
    EXPECT_EQ(w.receive(e, rev).receipt.value().outcome, Outcome::rejected);
    EXPECT_EQ(w.revision(), rev);
    EXPECT_EQ(w.usage().owners + w.usage().bodies + w.usage().episodes + w.usage().edges +
                  w.usage().objectives,
              0u);
    EXPECT_EQ(w.usage().receipts, 1u);
    EXPECT_EQ(w.usage().reserved, 0u);
    EXPECT_EQ(snap.serialize(), image);
    const auto rejected = save(w);
    EXPECT_EQ(stock_at(rejected, helper), stock_at(image, helper));
    EXPECT_EQ(stock_at(rejected, learner), stock_at(image, learner));
    ASSERT_EQ(w.restore(rejected, schema(), p, branch), ok);
    EXPECT_EQ(w.receive(e, 0).status, no_change);
    EXPECT_EQ(save(w), rejected);
}
TEST(P21, InterruptedRecoveryAndPersistentCause) {
    auto p = field();
    Campaign w;
    start(w, p);
    send(w, 2, 33);
    ASSERT_EQ(w.schedule(order(3, 35, {learner}, 9)), completed);
    EXPECT_EQ(w.advance(15).status, completed);
    EXPECT_EQ(value(w, pf::injury), 85);
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    ASSERT_EQ(w.schedule(order(4, 36, {learner}, 16)), completed);
    ASSERT_EQ(w.advance(33).status, completed);
    EXPECT_EQ(value(w, pf::injury), 0);
    EXPECT_EQ(value(w, pf::lasting), 20);
    ASSERT_EQ(w.schedule(order(5, 34, {learner}, 34)), completed);
    ASSERT_TRUE(w.advance(34, {1, 64, 64}).more);
    EXPECT_EQ(w.receive(w.pending().value(), w.revision()).receipt.value().outcome,
              Outcome::rejected);
    EXPECT_EQ(value(w, pf::food), 133);
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    EXPECT_EQ(w.condition(helper, learner, pf::lasting, bio::Use::inspection)->cause, 2u);
    EXPECT_FALSE(w.condition(learner, learner, pf::lasting)->cause);
    EXPECT_EQ(w.capacity(learner, learner, pf::manual)->score, 528);
}
TEST(P22, SamePublicCapacityWithHiddenRestrictionAndDeniedFirstDelivery) {
    auto p = field();
    p.receive = [](const WorldState&, const AgendaRecord& e, EntityId) noexcept {
        return e.request.key.id == 3 ? Permission::deny : Permission::allow;
    };
    Campaign a, b;
    start(a, p);
    start(b, p);
    send(a, 2, 33);
    send(b, 2, 32);
    EXPECT_NE(value(a, pf::lasting), value(b, pf::lasting));
    auto visible = [](const Campaign& w) {
        return w.capacity(reporter, learner, pf::attention, bio::Use::professional);
    };
    EXPECT_EQ(visible(a), visible(b));
    ASSERT_EQ(b.schedule(order(3, 33)), completed);
    ASSERT_TRUE(b.advance(3, {1, 64, 64}).more);
    auto pair = b.pending().value();
    EXPECT_EQ(b.receive(pair, b.revision()).receipt.value().outcome, Outcome::denied);
    ASSERT_EQ(b.restore(save(b), schema(), p, branch), ok);
    EXPECT_EQ(b.receive(pair, 0).status, no_change);
    EXPECT_EQ(value(b, pf::lasting), 0);
    EXPECT_EQ(b.usage().episodes, 1u);
    EXPECT_EQ(b.usage().reserved, 0u);
}
TEST(P22, PureFunctionalCounterfactual) {
    const auto claim = Claim{90, 1, 1, Meaning::number, 1};
    const auto viable = [](const bio::Capacity& v) { return v.score >= 545; };
    for (bool alternate : {false, true}) {
        SCOPED_TRACE(alternate);
        const auto p = field(alternate);
        Campaign player, npc, off;
        start(player, p, 10);
        start(npc, p, 10);
        ASSERT_EQ(off.create(initial(), {}, schema(), domain(), branch), ok);
        send(off, 1, 1);
        const auto knowledge = off.proposition(learner, learner, claim);
        ASSERT_TRUE(knowledge);
        const auto profile = off.query(learner, learner, Purpose::self).value();
        const auto goals = aims(off);
        const auto trust = opinion(off, learner, 5);
        for (auto* w : {&player, &npc})
            ASSERT_EQ(w->schedule(pf::effort(learner, 2, 11, -10)), completed);
        for (const auto& [tick, score, fatigue] :
             std::array{std::array{1, 550, 0}, std::array{11, 540, 100}, std::array{21, 550, 0}}) {
            for (auto* w : {&player, &npc, &off})
                ASSERT_EQ(w->advance(tick).status, completed);
            for (auto* w : {&player, &npc, &off}) {
                const auto before = save(*w);
                const auto capacity = w->capacity(learner, learner, pf::attention);
                if (w == &off) {
                    EXPECT_FALSE(capacity);
                    EXPECT_FALSE(w->condition(learner, learner, pf::fatigue));
                } else {
                    ASSERT_TRUE(capacity);
                    EXPECT_EQ(capacity->score, score);
                    EXPECT_EQ(viable(*capacity), score == 550);
                    EXPECT_EQ(value(*w, pf::fatigue), fatigue);
                }
                EXPECT_EQ(w->query(learner, learner, Purpose::self)->fields, profile.fields);
                EXPECT_EQ(w->proposition(learner, learner, claim), knowledge);
                EXPECT_EQ(aims(*w), goals);
                EXPECT_EQ(opinion(*w, learner, 5), trust);
                EXPECT_EQ(save(*w), before);
            }
            EXPECT_EQ(save(player), save(npc));
        }
    }
}
TEST(P22, NoPrivateProjectionThroughProfessionalGrant) {
    Campaign a, b;
    start(a, field());
    start(b, field());
    send(a, 2, 33);
    send(b, 2, 37);
    auto query = [](const Campaign& w, EntityId id) {
        return w.capacity(id, learner, pf::attention, bio::Use::professional);
    };
    EXPECT_FALSE(query(a, stranger));
    EXPECT_EQ(query(a, stranger), query(b, stranger));
    EXPECT_NE(query(a, reporter), query(b, reporter));
    EXPECT_FALSE(a.condition(reporter, learner, pf::injury, bio::Use::professional));
    EXPECT_FALSE(a.condition(reporter, learner, pf::injury, bio::Use::inspection));
    EXPECT_FALSE(a.capacity(reporter, learner, pf::manual, bio::Use::professional));
    bio::Capacity out{};
    ASSERT_TRUE(ContextBuilder::build_capacity(query(a, reporter), out));
    pf::permission = false;
    EXPECT_FALSE(ContextBuilder::build_capacity(query(a, reporter), out));
    EXPECT_EQ(out, bio::Capacity{});
    EXPECT_EQ(a.restore(save(a), schema(), field(), branch), ok);
    EXPECT_FALSE(query(a, reporter));
    pf::permission = true;
    EXPECT_TRUE(query(a, reporter));
    EXPECT_EQ(a.advance(50).status, completed);
    EXPECT_FALSE(query(a, reporter));
}
Bytes sample(const char* name) {
    return golden(name, "physiology");
}
TEST(P21, EffectLimitAndProfessionalInspection) {
    auto p = field();
    auto& topics = p.descriptor.profiles.front().topics;
    topics.clear();
    for (unsigned i = 1; i <= 64; ++i)
        topics.push_back(dim(i));
    p.propose = [](const Input& x, Proposal& q) noexcept {
        if (!x.previous)
            return propose(x, q);
        const unsigned n = x.terminal.request.key.id == 2 ? 51 : 52;
        for (std::uint16_t i = 1; i <= n; ++i)
            q.interests[q.scores++] = {{i}, i};
        return true;
    };
    static bool verified;
    verified = false;
    p.visible = [](const WorldState& world, EntityId principal, EntityId owner,
                   Purpose purpose) noexcept {
        Inspector inspector(world);
        verified = inspector.physical_causes(owner, 1) == InspectedCauses{1, 2, 1} &&
                   !inspector.physical_causes(owner, 0) && !inspector.physical_causes(owner, 5);
        return principal == helper && purpose == Purpose::inspection;
    };
    Campaign w;
    start(w, p);
    ASSERT_EQ(w.schedule(order(2, 2)), completed);
    ASSERT_EQ(w.advance(2).status, effect_limit);
    auto e = w.pending().value();
    auto before = save(w);
    ASSERT_EQ(w.receive(e, w.revision(), false, 63).status, effect_limit);
    EXPECT_EQ(save(w), before);
    auto result = w.receive(e, w.revision());
    ASSERT_EQ(result.receipt.value().outcome, Outcome::applied);
    ASSERT_EQ(result.effects, 64u);
    send(w, 3, 2);
    ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
    EXPECT_EQ(value(w, pf::food), 62);
    EXPECT_EQ(w.usage().episodes, 2u);
    EXPECT_TRUE(w.inspect(helper, learner));
    EXPECT_TRUE(verified);
}
TEST(P23, RootExactPlusMinusOne) {
    auto source = CampaignPersistence::deserialize_typed(golden("source"), schema());
    ASSERT_TRUE(source.snapshot);
    for (int delta : {-1, 0, 1}) {
        AgendaConfig cfg;
        cfg.entry_bytes = 212;
        cfg.reserved_streams = 2;
        cfg.limits.max_bytes = sample("empty").size() + 212 + 32 + 4900 + delta;
        Campaign w;
        auto p = pf::pack();
        ASSERT_EQ(w.create(source.snapshot->campaign, cfg, schema(), p, branch), ok);
        auto before = save(w);
        auto request = gift(1, 5);
        auto pressure = w.pressure(request);
        ASSERT_EQ(pressure.has_value(), delta < 0);
        if (pressure) {
            EXPECT_EQ(pressure->quota, Quota::archive_bytes);
            EXPECT_EQ(pressure->requested, 4900u);
            EXPECT_EQ(w.schedule(request), limit_exceeded);
            EXPECT_EQ(save(w), before);
        } else {
            ASSERT_EQ(w.schedule(request), completed);
            EXPECT_EQ(w.usage().reserved, 4900u);
            ASSERT_EQ(w.restore(save(w), schema(), p, branch), ok);
            EXPECT_EQ(w.usage().body_reserved, 178u);
            EXPECT_EQ(w.advance(5).status, completed);
            EXPECT_EQ(w.usage().reserved, 0u);
            EXPECT_EQ(w.usage().bodies, 2u);
        }
    }
}
TEST(P23, IndependentVectorsAndUpgrade) {
    Campaign w;
    auto p = pf::pack();
    for (auto name :
         {"empty", "queued", "before", "deferred", "ack", "enrolled", "rich", "upgrade"}) {
        auto image = sample(name);
        ASSERT_EQ(w.restore(image, schema(), p, branch), ok) << name;
        ASSERT_EQ(save(w), image);
    }
    for (auto name : {"queued", "deferred", "rich"}) {
        auto old = social_fixture::vector(name);
        ASSERT_EQ(w.restore(old, schema(), wire(), branch), ok);
        EXPECT_EQ(save(w), old);
        Migration report;
        ASSERT_EQ(w.upgrade(old, schema(), p, branch, report), ok);
        EXPECT_EQ(w.usage().bodies + w.usage().body_reserved, 0u);
        if (std::string_view(name) == "rich")
            EXPECT_EQ(save(w), sample("upgrade"));
        ASSERT_EQ(w.advance(6).status, completed);
        EXPECT_EQ(w.usage().bodies, 0u);
    }
    admission_fixture::Fixture f;
    auto trusted = f.trusted();
    ASSERT_EQ(w.restore(sample("origins"), schema(true), p, branch, {}, &trusted), ok);
    EXPECT_EQ(save(w), sample("origins"));
}
U read(const Bytes& v, std::size_t offset) {
    U n = 0;
    for (unsigned i = 0; i < 8; ++i)
        n |= U(v[offset + i]) << (i * 8);
    return n;
}
void seal(Bytes& b, std::size_t start, std::size_t n) {
    auto crc = corerpg::detail::save_checksum(std::span{b}.subspan(start, n - 4));
    for (unsigned i = 0; i < 4; ++i)
        b[start + n - 4 + i] = static_cast<std::uint8_t>(crc >> (i * 8));
}
TEST(P23, FalseAnchorCauseAndTruncation) {
    Campaign w;
    auto p = pf::pack();
    auto source = sample("rich"), prior = sample("queued");
    ASSERT_EQ(w.restore(prior, schema(), p, branch), ok);
    EXPECT_EQ(w.usage().body_reserved, 178u);
    auto n = read(source, 24);
    for (auto i = 224 + n - 4 - 100 - 178; i < 224 + n - 4; ++i) {
        auto bad = source;
        bad[i] ^= 0x40;
        seal(bad, 224, n);
        seal(bad, 0, bad.size());
        ASSERT_NE(w.restore(bad, schema(), p, branch), ok) << i;
    }
    for (std::size_t i = 0; i < source.size(); ++i)
        ASSERT_NE(w.restore(std::span{source}.first(i), schema(), p, branch), ok);
    source[232] = 8;
    seal(source, 224, n);
    seal(source, 0, source.size());
    EXPECT_NE(w.restore(source, schema(), p, branch), ok);
    EXPECT_EQ(save(w), prior);
}
} // namespace
