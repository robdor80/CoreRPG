#include "../src/persistence_internal.hpp"
#include "../src/psychology_internal.hpp"
#include "fixtures/agenda_i4_fixture.hpp"
#include "fixtures/psychology_fixture.hpp"
#include <gtest/gtest.h>
#include <map>
#include <set>
namespace {
using namespace personal_fixture;
using enum TimelineStatus;
constexpr auto ok = CampaignArchiveStatus::success;

TEST(P06, PythonWire) {
    auto s = schema();
    auto p = policy();
    Campaign c;
    Migration report;
    ASSERT_EQ(c.migrate(golden("source"), s, p, branch, report), ok);
    EXPECT_EQ(save(c), golden("empty"));
    ASSERT_EQ(c.schedule(gift(1, 5)), completed);
    EXPECT_EQ(save(c), golden("queued"));
    auto result = c.advance(77, {1, 64, 64});
    ASSERT_TRUE(result.more);
    ASSERT_EQ(c.now(), 5U);
    EXPECT_EQ(save(c), golden("before"));
    auto e = c.pending();
    ASSERT_TRUE(e);
    ASSERT_EQ(c.receive(*e, c.revision(), true).status, completed);
    EXPECT_EQ(save(c), golden("deferred"));
    ASSERT_EQ(c.receive(*e, 0).status, no_change);
    EXPECT_EQ(save(c), golden("ack"));
    ASSERT_EQ(c.advance(5).status, completed);
    EXPECT_EQ(save(c), golden("enrolled"));
    ASSERT_EQ(c.schedule(gift(2, 6, 2)), completed);
    ASSERT_EQ(c.advance(6).status, completed);
    EXPECT_EQ(save(c), golden("rich"));
    for (auto name : {"empty", "queued", "before", "deferred", "ack", "enrolled", "rich", "legacy"}) {
        SCOPED_TRACE(name);
        auto bytes = golden(name);
        ASSERT_EQ(c.restore(bytes, s, p, branch), ok);
        EXPECT_EQ(save(c), bytes);
    }
    ASSERT_EQ(c.migrate(golden("source_legacy"), s, p, branch, report), ok);
    EXPECT_EQ(report.activation_id, 2U);
    EXPECT_EQ(save(c), golden("legacy"));
    ASSERT_TRUE(c.pending());
    EXPECT_EQ(c.acknowledge(*c.pending()), completed);
    ASSERT_EQ(c.advance(7).status, completed);
    EXPECT_EQ(c.usage().owners, 0U);
}
TEST(P01, Origins) {
    auto s = schema(true);
    admission_fixture::Fixture f;
    auto publication = f.trusted();
    Campaign c;
    Migration report;
    ASSERT_EQ(c.migrate(golden("source_origins"), s, policy(), branch, report, {}, &publication), ok);
    EXPECT_EQ(save(c), golden("origins"));
}

TEST(P01, IndependentOrdersAndReadmission) {
    auto s = schema(true);
    admission_fixture::Fixture f;
    const auto trusted = f.trusted();
    const std::array props{typed::AdmissionProperty{stock, typed::AdmissionScalar{amount(100)}}};
    const std::array actors{donor};
    std::map<unsigned, std::array<int, 4>> reference;
    for (bool reverse : {false, true}) {
        Campaign c;
        auto p = policy();
        ASSERT_EQ(c.restore(golden("origins"), s, p, branch, {}, &trusted), ok);
        for (unsigned j = 0; j < 12; ++j) {
            unsigned index = reverse ? 11 - j : j;
            auto key = *ProceduralKey::parse("test.pack", "valley", "person", "new/" + std::to_string(index));
            const std::array batch{typed::AdmissionCandidate{key,
                                                             f.person_recipe,
                                                             typed::OriginKind::procedural,
                                                             f.resident,
                                                             person,
                                                             typed::Lifecycle::active,
                                                             props,
                                                             {},
                                                             {}}};
            auto request = f.request(batch, donor, actors);
            request.expected_revision = c.revision();
            auto result = c.admit(request, trusted);
            ASSERT_EQ(result.status, typed::StateStatus::ok);
            EntityId id = result.admitted().front().entity;
            EXPECT_FALSE(c.query(id, id, Purpose::self));
            auto offer = gift(2 * j + 1, 2 * j + 1, 1, id, false);
            ASSERT_EQ(c.schedule(offer), completed);
            ASSERT_EQ(c.advance(2 * j + 1).status, completed);
            auto row = c.inspect(donor, id);
            ASSERT_TRUE(row);
            std::array<int, 4> sample{row->values[0].base, row->values[4].base, row->values[6].base,
                                      row->interests[0].value};
            EXPECT_EQ(row->values[5].base, std::max(0, sample[0]));
            if (reverse)
                EXPECT_EQ(reference.at(index), sample);
            else
                reference.emplace(index, sample);
            auto second = gift(2 * j + 2, 2 * j + 2, 2, id, false);
            second.causes = {{2 * j + 1, CauseKind::requires_success}};
            ASSERT_EQ(c.schedule(second), completed);
            ASSERT_EQ(c.advance(2 * j + 2).status, completed);
            auto before = save(c);
            ASSERT_EQ(c.restore(before, s, p, branch, {}, &trusted), ok);
            request.expected_revision = c.revision();
            auto retry = c.admit(request, trusted);
            ASSERT_EQ(retry.status, typed::StateStatus::ok);
            EXPECT_EQ(retry.admitted().front().entity, id);
            EXPECT_EQ(before, save(c));
            auto current = c.inspect(donor, id);
            ASSERT_TRUE(current);
            EXPECT_EQ(current->values[0].base, sample[0]);
            EXPECT_EQ(current->values[0].delta, 3);
        }
    }
    for (unsigned i = 0; i < 4; ++i) {
        std::set<int> unique;
        for (auto pair : reference)
            unique.insert(pair.second[i]);
        EXPECT_GT(unique.size(), 8U);
    }
}
TEST(P01, Lifecycle) {
    Campaign c;
    ASSERT_EQ(c.restore(golden("enrolled"), schema(), policy(), branch), ok);
    auto before = c.inspect(donor, recipient);
    ASSERT_TRUE(before);
    const std::array<typed::EntityTarget, 2> scope{donor, recipient};
    const std::array<typed::CompositeEffect, 1> effects{
        typed::EditEntity{recipient, typed::TransitionLifecycle{typed::Lifecycle::deceased}}};
    ASSERT_EQ(c.apply({1, campaign, 42, 12, donor, 7, 15, c.revision(), 8, scope, {}, effects}).status,
              typed::StateStatus::ok);
    ASSERT_EQ(c.schedule(gift(2, 7, 2)), completed);
    ASSERT_EQ(c.advance(7).status, completed);
    EXPECT_EQ(before, c.inspect(donor, recipient));
    ASSERT_EQ(c.restore(save(c), schema(), policy(), branch), ok);
    EXPECT_EQ(before, c.inspect(donor, recipient));
}
TEST(P02, DescriptorsAndArithmetic) {
    EXPECT_FALSE(scaled(INT64_MIN, -1, 1));
    EXPECT_FALSE(scaled(INT64_MAX, 2, 2));
    EXPECT_FALSE(scaled(1, 2, 0));
    EXPECT_EQ(scaled(-7, 3, 4), -5);
    EXPECT_EQ(scaled(INT64_MIN, 1, 1), INT64_MIN);
    Campaign c;
    Migration report;
    auto s = schema();
    for (unsigned i = 0; i < 12; ++i) {
        auto p = policy();
        auto &d = p.descriptor;
        auto &a = d.profiles[0].dimensions[0];
        switch (i) {
        case 0:
            a.scale = 4;
            break;
        case 1:
            a.minimum = -1001;
            break;
        case 2:
            a.maximum = 1001;
            break;
        case 3:
            a.unit = "unknown";
            break;
        case 4:
            a.duration = 1;
            break;
        case 5:
            d.profiles[0].eligible_type = "orphan";
            break;
        case 6:
            d.rules_version = 0;
            break;
        case 7:
            d.kinds.push_back(1);
            break;
        case 8:
            d.profiles.resize(65);
            break;
        case 9:
            d.profiles[0].topics.resize(65);
            break;
        case 10:
            d.profiles[0].dimensions.resize(65);
            break;
        case 11:
            a.storage = Storage::interval;
            break;
        }
        EXPECT_NE(c.migrate(golden("source"), s, p, branch, report), ok) << i;
    }
    for (bool books : {false, true}) {
        auto p = policy(books);
        ASSERT_EQ(c.migrate(golden("source"), s, p, branch, report), ok);
        ASSERT_EQ(c.schedule(gift(1, 5)), completed);
        ASSERT_EQ(c.advance(5).status, completed);
        auto row = c.inspect(donor, recipient);
        ASSERT_TRUE(row);
        EXPECT_EQ(row->values[0].base, 0);
        EXPECT_EQ(row->interests.size(), 2U);
        EXPECT_EQ(row->interests[0].value, books ? 32 : -8);
        EXPECT_EQ(row->interests[1].value, 0);
        EXPECT_NE(c.restore(save(c), s, policy(!books), branch), ok);
        auto changed = p;
        ++changed.descriptor.rules_version;
        EXPECT_NE(c.restore(save(c), s, changed, branch), ok);
    }
}
TEST(P02, LimitsAndSaturation) {
    for (auto bound : {-1001, -1000, -999, 999, 1000, 1001}) {
        for (bool saturate : {false, true}) {
            auto p = policy();
            p.descriptor.profiles[0].dimensions[0].saturate = saturate;
            p.propose = [](const Input &in, Proposal &q) noexcept {
                q.enrollment = true;
                q.values[q.count++] = {{1}, static_cast<int>(in.terminal.request.key.due) - 1001};
                return true;
            };
            Campaign c;
            Migration report;
            ASSERT_EQ(c.migrate(golden("source"), schema(), p, branch, report), ok);
            auto r = gift(1, static_cast<U>(bound + 1001), 1, recipient, false);
            r.lifecycle->expires_at.reset();
            ASSERT_EQ(c.schedule(r), completed);
            ASSERT_EQ(c.advance(3000, {1, 64, 64}).processed, 1U);
            ASSERT_TRUE(c.pending());
            auto result = c.receive(*c.pending(), c.revision());
            ASSERT_TRUE(result.receipt);
            bool accepted = saturate || std::abs(bound) <= 1000;
            EXPECT_EQ(result.receipt->outcome, accepted ? Outcome::applied : Outcome::rejected);
            auto row = c.inspect(donor, recipient);
            ASSERT_EQ(row.has_value(), accepted);
            if (row)
                EXPECT_EQ(row->values[0].base, std::clamp(bound, -1000, 1000));
            EXPECT_EQ(c.restore(save(c), schema(), p, branch), ok);
        }
    }
}
TEST(P03, ConflictRetryAndRevocation) {
    Campaign c;
    auto p = policy();
    auto s = schema();
    ASSERT_EQ(c.restore(golden("before"), s, p, branch), ok);
    auto e = *c.pending();
    EXPECT_EQ(c.receive(e, 0).status, invalid_request);
    EXPECT_EQ(c.acknowledge(e), invalid_request);
    for (int i = 0; i < 8; ++i) {
        Evidence bad = e;
        switch (i) {
        case 0:
            bad.lineage.bytes[0]++;
            break;
        case 1:
            bad.campaign[0]++;
            break;
        case 2:
            bad.terminal.receipt.revision_after++;
            break;
        case 3:
            bad.terminal.request.lifecycle->recipients.pop_back();
            break;
        case 4:
            std::get<AgendaTransfer>(bad.terminal.request.payload).magnitude++;
            break;
        case 5:
            bad.recipient = recipient;
            break;
        case 6:
            bad.terminal.request.causes.push_back({1, CauseKind::association});
            break;
        case 7:
            bad.terminal.request.key.due++;
            break;
        }
        EXPECT_EQ(c.receive(bad, c.revision()).status, key_conflict);
    }
    EXPECT_EQ(save(c), golden("before"));
    ASSERT_EQ(c.restore(golden("before"), s, p, branch), ok);
    EXPECT_EQ(c.receive(e, c.revision(), true).status, invalid_request);
    e = *c.pending();
    ASSERT_EQ(c.receive(e, c.revision(), true).status, completed);
    p.receive = [](const WorldState &, const AgendaRecord &, EntityId) noexcept { return Permission::deny; };
    ASSERT_EQ(c.restore(save(c), s, p, branch), ok);
    EXPECT_EQ(c.receive(e, 0).status, no_change);
    U rev = c.revision();
    auto omitted = c.receive(*c.pending(), rev);
    ASSERT_TRUE(omitted.receipt);
    EXPECT_EQ(omitted.receipt->outcome, Outcome::denied);
    EXPECT_EQ(c.revision(), rev);
    ASSERT_EQ(c.restore(save(c), s, policy(), branch), ok);
    const auto last = save(c);
    EXPECT_EQ(c.receive(e, UINT64_MAX).status, no_change);
    EXPECT_EQ(save(c), last);
    EXPECT_FALSE(c.inspect(donor, recipient));
    EXPECT_TRUE(c.inspect(donor, donor));
}
TEST(P03, RejectedCauseAndNullChange) {
    Campaign c;
    auto p = policy();
    p.propose = [](const Input &, Proposal &) noexcept { return true; };
    Migration report;
    ASSERT_EQ(c.migrate(golden("source"), schema(), p, branch, report), ok);
    auto invalid = gift(1, 5);
    invalid.lifecycle->expires_at = 5;
    EXPECT_EQ(c.schedule(invalid), invalid_request);
    invalid = gift(1, 5);
    invalid.lifecycle->recipients = {EntityId{3}};
    EXPECT_EQ(c.schedule(invalid), authorization_required);
    auto first = gift(1, 5, 1, recipient, false);
    std::get<AgendaTransfer>(first.payload).expected_revision = 0;
    ASSERT_EQ(c.schedule(first), completed);
    ASSERT_EQ(c.schedule(gift(2, 6, 2, recipient, false)), completed);
    ASSERT_EQ(c.schedule(gift(3, 7, 1, recipient, false)), completed);
    for (auto expected : {Outcome::unsuccessful, Outcome::unsuccessful, Outcome::unchanged}) {
        ASSERT_TRUE(c.advance(20, {1, 64, 64}).more);
        const auto rev = c.revision();
        ASSERT_TRUE(c.pending());
        auto r = c.receive(*c.pending(), rev);
        ASSERT_TRUE(r.receipt);
        EXPECT_EQ(r.receipt->outcome, expected);
        EXPECT_EQ(c.revision(), rev);
    }
    EXPECT_EQ(c.usage().owners, 0U);
    ASSERT_EQ(c.restore(save(c), schema(), p, branch), ok);
}
TEST(P04, DiscreteOracle) {
    Bytes final;
    for (auto steps : std::vector<std::vector<unsigned>>{{1}, {7}, {64}, {2, 1, 4, 3}}) {
        auto p = policy();
        auto s = schema();
        Campaign c;
        ASSERT_EQ(c.restore(golden("empty"), s, p, branch), ok);
        for (U i = 1; i <= 3; ++i)
            ASSERT_EQ(c.schedule(gift(i, 5, i == 1 ? 1 : 2)), completed);
        unsigned i = 0;
        bool active = false;
        for (U tick = 0; tick <= 13; ++tick) {
            while (c.advance(tick, {steps[i++ % steps.size()], 64, 64}).more) {
                ASSERT_LT(i, 100U);
                auto saved = save(c);
                ASSERT_EQ(c.restore(saved, s, p, branch), ok);
                ASSERT_EQ(save(c), saved);
            }
            if (tick == 5)
                active = true;
            if (tick == 12)
                active = false;
            const auto stable = save(c);
            auto page = c.query(recipient, recipient, Purpose::self);
            EXPECT_FALSE(c.query(EntityId{3}, recipient, Purpose::self));
            EXPECT_FALSE(c.query(EntityId{3}, EntityId{3}, Purpose::self));
            ASSERT_EQ(page.has_value(), tick >= 5);
            if (page) {
                EXPECT_EQ(page->fields.size(), active ? 12U : 11U);
                EXPECT_EQ(page->fields[0].value, 6);
                if (active)
                    EXPECT_EQ(page->fields[9].value, 20);
                auto part = c.query(donor, donor, Purpose::self, nullptr, 1);
                ASSERT_TRUE(part && part->next);
                EXPECT_FALSE(c.query(recipient, recipient, Purpose::self, &*part->next));
                EXPECT_TRUE(c.query(donor, donor, Purpose::self, &*part->next));
                ASSERT_EQ(c.restore(stable, s, p, branch), ok);
                EXPECT_FALSE(c.query(donor, donor, Purpose::self, &*part->next));
            }
            EXPECT_EQ(save(c), stable);
        }
        EXPECT_EQ(c.advance(UINT64_MAX).status, completed);
        auto row = c.inspect(donor, recipient);
        ASSERT_TRUE(row);
        EXPECT_EQ(row->values.back().until, 12U);
        EXPECT_EQ(row->values.back().event, 3U);
        if (final.empty())
            final = save(c);
        EXPECT_EQ(final, save(c));
    }
}
TEST(P04, OverflowPreservesRow) {
    Campaign c;
    ASSERT_EQ(c.restore(golden("enrolled"), schema(), policy(), branch), ok);
    auto prior = c.inspect(donor, recipient);
    auto event = gift(2, UINT64_MAX - 6, 2, recipient, false);
    event.lifecycle->expires_at.reset();
    ASSERT_EQ(c.schedule(event), completed);
    ASSERT_TRUE(c.advance(UINT64_MAX, {1, 64, 64}).more);
    auto result = c.receive(*c.pending(), c.revision());
    ASSERT_TRUE(result.receipt);
    EXPECT_EQ(result.receipt->outcome, Outcome::rejected);
    EXPECT_EQ(c.inspect(donor, recipient), prior);
}
TEST(P05, IsolationAndFrontier) {
    for (auto name : {"before", "ack", "deferred"}) {
        Campaign c;
        ASSERT_EQ(c.restore(golden(name), schema(), policy(), branch), ok);
        auto retained = c.capture();
        EXPECT_TRUE(c.advance(100, {0, 0, 0}).more);
        EXPECT_EQ(c.now(), 5U);
        EXPECT_FALSE(c.query(donor, donor, Purpose::self));
        EXPECT_EQ(c.schedule(gift(2, 6, 2)), invalid_request);
        EXPECT_EQ(c.apply({}).status, typed::StateStatus::invalid_transaction);
        EXPECT_EQ(save(c), golden(name));
        EXPECT_EQ(c.advance(5).status, completed);
        EXPECT_EQ(save(c), golden("enrolled"));
        EXPECT_EQ(c.usage().reserved, 0U);
        ASSERT_EQ(c.restore(golden("rich"), schema(), policy(), branch), ok);
        EXPECT_EQ(retained.serialize(), golden(name));
    }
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
TEST(P06, Adversarial) {
    auto s = schema();
    auto p = policy();
    Campaign c;
    auto original = golden("enrolled");
    ASSERT_EQ(c.restore(original, s, p, branch), ok);
    auto page = c.query(donor, donor, Purpose::self, nullptr, 1);
    ASSERT_TRUE(page && page->next);
    auto rich = golden("rich");
    const auto n = read(rich, 24);
    const auto start = 224 + n - 4 - read(rich, 320) + 8;
    const auto block = start + read(rich, start - 8);
    const auto row = block + 40 + read(rich, block + 4, 4);
    for (std::size_t position : {8UL, 16UL, 20UL, 64UL, 96UL, 200UL, 232UL, 320UL, 328UL}) {
        auto b = rich;
        b[position] ^= 1;
        checksum(b);
        EXPECT_NE(c.restore(b, s, p, branch), ok) << position;
    }
    for (auto pos :
         {start - 8,  block,    block + 2, block + 4,   block + 8,    block + 12,  block + 16, block + 32,
          block + 42, row,      row + 8,   row + 16,    row + 18,     row + 20,    row + 22,   row + 24,
          row + 25,   row + 27, row + 29,  224 + n - 5, 224 + n - 21, 224 + n - 13}) {
        auto b = rich;
        b[pos] ^= 1;
        checksum(b);
        EXPECT_NE(c.restore(b, s, p, branch), ok) << pos;
    }
    for (auto cause : {0ULL, 1ULL, 3ULL, UINT64_MAX - 0ULL}) {
        auto b = rich;
        replace(b, row + 22 + 7, cause); // acquired delta must identify the second terminal
        checksum(b);
        EXPECT_NE(c.restore(b, s, p, branch), ok) << cause;
    }
    for (auto length : {0ULL, 1ULL, UINT64_MAX - 0ULL}) {
        for (auto at : std::array<std::size_t, 3>{24, 320, start - 8}) {
            auto b = rich;
            replace(b, at, length);
            checksum(b, at != 24);
            EXPECT_NE(c.restore(b, s, p, branch), ok);
        }
    }
    auto forged = rich;
    replace(forged, 96, 0); // E below the charge for two terminals
    checksum(forged);
    EXPECT_NE(c.restore(forged, s, p, branch), ok);
    forged = rich;
    forged[224 + n - 1] ^= 1;
    checksum(forged, false);
    EXPECT_EQ(c.restore(forged, s, p, branch), CampaignArchiveStatus::checksum_mismatch);
    for (auto name : {"before", "ack", "deferred", "enrolled"}) {
        auto b = golden(name);
        replace(b, 200, std::string_view{name} == "before" ? 1 : 0);
        replace(b, 208, std::string_view{name} == "deferred" ? 1 : 0);
        if (std::string_view{name} == "deferred")
            replace(b, 200, 1);
        checksum(b);
        if (std::string_view{name} == "ack")
            continue; // legal deferred ACK
        EXPECT_NE(c.restore(b, s, p, branch), ok) << name;
    }
    for (std::size_t i = 0; i < rich.size(); ++i)
        ASSERT_NE(c.restore(std::span{rich}.first(i), s, p, branch), ok) << i;
    auto bad = rich;
    bad.back() ^= 1;
    EXPECT_EQ(c.restore(bad, s, p, branch), CampaignArchiveStatus::checksum_mismatch);
    EXPECT_EQ(save(c), original);
    EXPECT_TRUE(c.query(donor, donor, Purpose::self, &*page->next));
    EXPECT_FALSE(CampaignPersistence::deserialize_typed(rich, s).snapshot);
    EXPECT_NE(Persistence::deserialize_typed(std::span{rich}.subspan(224, n), s).status,
              PersistenceStatus::success);
}

TEST(P05, ExactQuotaAndSharedReservation) {
    auto s = schema();
    auto p = policy();
    auto v7 = CampaignPersistence::deserialize_typed(golden("source"), s);
    ASSERT_TRUE(v7.snapshot);
    auto &seed = v7.snapshot->campaign;
    Campaign c;
    ASSERT_EQ(c.create(seed, {}, s, p, branch), ok);
    EXPECT_EQ(save(c), golden("empty"));
    const auto request = gift(1, 5);
    ASSERT_EQ(c.schedule(request), completed);
    const auto used = c.usage();
    EXPECT_EQ(used.reserved, 4318U);
    EXPECT_EQ(used.agenda_charge, 212U);
    EXPECT_EQ(used.reserved_owners, 2U);
    ASSERT_EQ(c.schedule(gift(2, 7)), completed);
    EXPECT_EQ(c.usage().reserved_owners, 2U);
    EXPECT_EQ(c.usage().pending, 4U);
    for (int delta : {-1, 0, 1}) {
        AgendaConfig cfg;
        cfg.entry_bytes = used.agenda_charge + delta;
        cfg.reserved_streams = 2;
        ASSERT_EQ(c.create(seed, cfg, s, p, branch), ok);
        auto before = save(c);
        auto pressure = c.pressure(request);
        ASSERT_EQ(pressure.has_value(), delta < 0);
        if (pressure) {
            EXPECT_EQ(pressure->quota, Quota::agenda_bytes);
            EXPECT_EQ(pressure->requested, used.agenda_charge);
        }
        EXPECT_EQ(c.schedule(request), delta < 0 ? limit_exceeded : completed);
        if (delta < 0)
            EXPECT_EQ(save(c), before);
        cfg.entry_bytes = used.agenda_charge;
        cfg.limits.max_bytes = golden("empty").size() + cfg.entry_bytes + 32 + 4318 + delta;
        ASSERT_EQ(c.create(seed, cfg, s, p, branch), ok);
        EXPECT_EQ(c.open_stream(1), completed);
        EXPECT_EQ(c.open_stream(2), completed);
        before = save(c);
        EXPECT_EQ(c.open_stream(3), limit_exceeded);
        EXPECT_EQ(c.open_stream(1), no_change);
        EXPECT_EQ(save(c), before);
        pressure = c.pressure(request);
        ASSERT_EQ(pressure.has_value(), delta < 0);
        if (pressure) {
            EXPECT_EQ(pressure->quota, Quota::archive_bytes);
            EXPECT_EQ(pressure->requested, 4318U);
            EXPECT_EQ(pressure->used + pressure->reserved + pressure->requested, pressure->limit + 1);
        }
        EXPECT_EQ(c.schedule(request), delta < 0 ? limit_exceeded : completed);
        if (delta < 0)
            EXPECT_EQ(save(c), before);
        else {
            EXPECT_EQ(c.usage().root_charge, cfg.limits.max_bytes - delta);
            EXPECT_EQ(c.restore(save(c), s, p, branch), ok);
            EXPECT_EQ(c.advance(5).status, completed);
        }
        cfg.entry_bytes = 136 + delta;
        cfg.limits = PersistenceLimits{};
        ASSERT_EQ(c.create(seed, cfg, s, p, branch), ok);
        before = save(c);
        EXPECT_EQ(c.enroll_temporal(agenda_fixture::temporal_row(donor, 2, 0, 1, 0, 20, {}),
                                    agenda_fixture::allow_enrollment),
                  delta < 0 ? limit_exceeded : completed);
        if (delta < 0)
            EXPECT_EQ(save(c), before);
    }
}
TEST(P02, SeparateCounterAndSectionLimits) {
    using Block = psych::detail::Block;
    typed::detail::State state(schema());
    state.save_base_bytes = 1000;
    state.descriptor = typed::detail::canonical_descriptor(state.profile.schema);
    for (int delta : {-1, 0, 1}) {
        Block b{};
        b.bytes = typed::detail::max_typed_bytes - typed::detail::encoded_state_size(state) - 8 + delta;
        EXPECT_EQ(b.fits(state), delta <= 0);
        b.bytes = 512;
        b.owners = 65536 + delta;
        EXPECT_EQ(b.fits(state), delta <= 0);
        b.owners = 1;
        b.pairs = 262144 + delta;
        b.bytes += 25 * b.pairs;
        EXPECT_EQ(b.fits(state), delta <= 0);
        b.pairs = 0;
        b.bytes = 512;
        auto origins = std::make_shared<typed::detail::OriginRegistry>();
        origins->section_bytes = typed::AdmissionLimits::max_section_bytes + delta;
        state.origins = origins;
        EXPECT_EQ(typed::detail::fits_save_budget(state), delta <= 0);
    }
}
TEST(P05, SixtyFourEffectsAndRejectedCoupling) {
    Campaign c;
    auto s = schema();
    auto p = policy();
    auto &topics = p.descriptor.profiles.front().topics;
    topics.clear();
    for (unsigned i = 1; i <= 64; ++i)
        topics.push_back(dim(i));
    p.propose = [](const Input &in, Proposal &q) noexcept {
        if (!in.previous)
            return propose(in, q);
        for (std::uint16_t i = 1; i <= 62; ++i)
            q.interests[q.scores++] = {{i}, i};
        return true;
    };
    p.select = [](const AgendaRequest &r, EntityId) noexcept -> std::optional<Selection> {
        return Selection{{1}, true, r.key.due != 2, r.key.due == 3 ? 63U : 62U};
    };
    Migration report;
    ASSERT_EQ(c.migrate(golden("source"), s, p, branch, report), ok);
    auto stable = save(c);
    EXPECT_EQ(c.schedule(gift(1, 2)), authorization_required);
    EXPECT_EQ(c.schedule(gift(1, 3)), authorization_required);
    EXPECT_EQ(stable, save(c));
    ASSERT_EQ(c.schedule(gift(1, 5)), completed);
    ASSERT_EQ(c.schedule(gift(2, 6, 2, recipient, false)), completed);
    auto r = c.advance(6);
    ASSERT_EQ(r.status, effect_limit);
    ASSERT_TRUE(r.more && c.pending());
    auto e = *c.pending();
    stable = save(c);
    EXPECT_EQ(c.receive(e, c.revision(), false, 63).status, effect_limit);
    EXPECT_EQ(stable, save(c));
    auto result = c.receive(e, c.revision(), false, 64);
    ASSERT_EQ(result.status, completed);
    EXPECT_EQ(result.effects, 64U);
    ASSERT_EQ(c.restore(save(c), s, p, branch), ok);
    auto row = c.inspect(donor, recipient);
    ASSERT_TRUE(row);
    EXPECT_EQ(row->interests.size(), 62U);
    auto a = c.query(recipient, recipient, Purpose::self);
    ASSERT_TRUE(a && a->next);
    EXPECT_EQ(a->fields.size(), 64U);
    auto rest = c.query(recipient, recipient, Purpose::self, &*a->next);
    ASSERT_TRUE(rest);
    EXPECT_EQ(rest->fields.size(), 7U);
}
TEST(P03, CheckpointAndBranch) {
    Campaign c;
    auto s = schema();
    auto p = policy();
    ASSERT_EQ(c.restore(golden("empty"), s, p, branch), ok);
    using Op = CommitmentOperation;
    using agenda_fixture::commitment_request;
    ASSERT_EQ(
        c.schedule(commitment_request(
            1, 0, donor, {.operation = Op::propose, .participant = donor, .window = {1, 20}, .cursor = 1})),
        completed);
    ASSERT_EQ(c.schedule(commitment_request(2, 20, donor, {.operation = Op::expire, .commitment = 1})),
              completed);
    ASSERT_EQ(c.schedule(commitment_request(3, 0, donor, {.operation = Op::accept, .commitment = 1})),
              completed);
    ASSERT_EQ(c.schedule(commitment_request(4, 0, donor, {.operation = Op::schedule, .commitment = 1}, {3})),
              completed);
    ASSERT_EQ(c.schedule(commitment_request(5, 1, donor, {.operation = Op::start, .commitment = 1}, {4})),
              completed);
    auto delivery =
        commitment_request(6, 5, donor, {.operation = Op::checkpoint, .commitment = 1, .generation = 1}, {5});
    std::get<AgendaCommitmentStep>(delivery.payload).set_effect(std::get<AgendaTransfer>(gift(6, 5).payload));
    delivery.lifecycle.emplace().recipients = {recipient};
    ASSERT_EQ(c.schedule(delivery), completed);
    ASSERT_EQ(c.advance(4).status, completed);
    ASSERT_TRUE(c.advance(8, {1, 64, 64}).more);
    ASSERT_TRUE(c.pending());
    auto previous = *c.pending();
    EXPECT_EQ(previous.terminal.receipt.state, TimedState::accepted);
    ASSERT_EQ(c.fork(Lineage{10}), ok);
    EXPECT_EQ(c.receive(previous, c.revision()).status, key_conflict);
    auto image = save(c);
    EXPECT_NE(c.restore(image, s, p, branch), ok);
    ASSERT_EQ(c.restore(image, s, p, Lineage{10}), ok);
    ASSERT_EQ(c.advance(8).status, completed);
    EXPECT_TRUE(c.query(recipient, recipient, Purpose::self));
}
TEST(P03, ControlBeforeOriginAndTechnicalFailure) {
    Campaign c;
    auto s = schema();
    auto p = policy();
    ASSERT_EQ(c.restore(golden("queued"), s, p, branch), ok);
    auto revoke = agenda_fixture::control(2, 5, donor, AgendaControlKind::revoke, 1);
    ASSERT_EQ(c.schedule(revoke), completed);
    ASSERT_TRUE(c.advance(9, {3, 64, 64}).more);
    auto e = c.pending();
    ASSERT_TRUE(e);
    EXPECT_EQ(e->terminal.receipt.state, TimedState::cancelled);
    auto r = c.receive(*e, c.revision());
    ASSERT_TRUE(r.receipt);
    EXPECT_EQ(r.receipt->outcome, Outcome::unsuccessful);
    ASSERT_EQ(c.advance(9).status, completed);
    EXPECT_EQ(c.usage().owners, 0U);
    EXPECT_EQ(c.restore(save(c), s, p, branch), ok);
    p.receive = [](const WorldState &, const AgendaRecord &, EntityId) noexcept {
        return Permission::unavailable;
    };
    ASSERT_EQ(c.restore(golden("before"), s, p, branch), ok);
    EXPECT_EQ(c.advance(100).status, authorization_required);
    EXPECT_EQ(save(c), golden("before"));
}
} // namespace
namespace {
TEST(P04, EmptyAudienceAndNonMonotonicExecution) {
    Bytes expected;
    for (auto budget : {1U, 7U, 64U}) {
        Campaign c;
        auto p = policy();
        auto s = schema();
        ASSERT_EQ(c.restore(golden("empty"), s, p, branch), ok);
        ASSERT_EQ(c.schedule(gift(1, 7, 2)), completed);
        ASSERT_EQ(c.schedule(gift(2, 5, 1)), completed);
        auto last = gift(3, 8, 3);
        last.lifecycle.reset();
        ASSERT_EQ(c.schedule(last), completed);
        unsigned steps = 0;
        while (c.advance(9, {budget, 64, 64}).more) {
            ASSERT_LT(++steps, 15U);
            ASSERT_EQ(c.restore(save(c), s, p, branch), ok);
        }
        EXPECT_EQ(c.now(), 9U);
        auto row = c.inspect(donor, recipient);
        ASSERT_TRUE(row);
        EXPECT_EQ(row->enrolled, 2U);
        EXPECT_EQ(row->values[0].event, 1U);
        if (expected.empty())
            expected = save(c);
        EXPECT_EQ(expected, save(c));
    }
}
TEST(P02, IndependentProfilesInOneRoot) {
    auto p = policy();
    p.descriptor.profiles.push_back(policy(true).descriptor.profiles.front());
    p.select = [](const AgendaRequest &, EntityId id) noexcept -> std::optional<Selection> {
        return Selection{id == donor ? ProfileId{1} : ProfileId{2}, true, true};
    };
    p.propose = [](const Input &in, Proposal &q) noexcept {
        return in.recipient == donor ? propose(in, q) : loan(in, q);
    };
    Campaign c;
    Migration report;
    ASSERT_EQ(c.migrate(golden("source"), schema(), p, branch, report), ok);
    ASSERT_EQ(c.schedule(gift(1, 5)), completed);
    ASSERT_EQ(c.schedule(gift(2, 6, 2)), completed);
    ASSERT_EQ(c.advance(6).status, completed);
    ASSERT_EQ(c.restore(save(c), schema(), p, branch), ok);
    auto grower = c.inspect(donor, donor);
    auto reader = c.inspect(donor, recipient);
    ASSERT_TRUE(grower && reader);
    EXPECT_NE(grower->profile, reader->profile);
    EXPECT_EQ(grower->interests.size(), 2U);
    EXPECT_EQ(reader->interests.size(), 3U);
    EXPECT_EQ(reader->values[6].delta, 4);
    EXPECT_EQ(grower->values[6].delta, 0);
    EXPECT_EQ(reader->values[4].effective(), 5);
}
} // namespace

namespace {
TEST(P04, ThirdPartyAndRevocationDoNotLeakThroughPaging) {
    auto p = policy();
    p.visible = [](const WorldState &world, EntityId principal, EntityId owner, Purpose purpose) noexcept {
        return purpose == Purpose::self ? principal == owner
                                        : principal == donor && world.revision() == recipient.value() + 4;
    };
    Campaign c;
    ASSERT_EQ(c.restore(golden("enrolled"), schema(), p, branch), ok);
    auto self = c.query(donor, donor, Purpose::self, nullptr, 1);
    auto audit = c.query(donor, recipient, Purpose::inspection, nullptr, 1);
    ASSERT_TRUE(self && self->next && audit && audit->next);
    for (unsigned round = 0; round < 2; ++round) {
        const auto snapshot = save(c);
        for (unsigned j = 0; j < 20; ++j) {
            for (auto hidden : {donor, recipient, EntityId{9}, EntityId{UINT64_MAX}}) {
                EXPECT_FALSE(c.query(EntityId{3}, hidden, Purpose::self));
                EXPECT_FALSE(c.query(EntityId{3}, hidden, Purpose::inspection, &*audit->next));
                EXPECT_FALSE(c.inspect(EntityId{3}, hidden));
            }
            auto again = c.query(donor, donor, Purpose::self, nullptr, 1);
            ASSERT_TRUE(again);
            EXPECT_EQ(again->next, self->next);
            EXPECT_EQ(again->fields, self->fields);
        }
        EXPECT_EQ(save(c), snapshot);
        if (!round) {
            ASSERT_EQ(c.schedule(gift(2, 6, 2, recipient, false)), completed);
            ASSERT_EQ(c.advance(6).status, completed);
            EXPECT_FALSE(c.query(donor, recipient, Purpose::inspection, &*audit->next));
            EXPECT_FALSE(c.inspect(donor, recipient));
            EXPECT_TRUE(c.query(donor, donor, Purpose::self, &*self->next));
        }
    }
}

TEST(P02, DeltaCancellationAndAtomicRejection) {
    auto p = policy();
    p.propose = [](const Input &in, Proposal &q) noexcept {
        const auto id = in.terminal.request.key.id;
        if (id <= 2)
            return propose(in, q);
        q.values[q.count++] = {{1}, id == 3 ? INT64_MAX : -3};
        if (id == 4)
            q.values[q.count++] = {{2}, 42}; // immutable
        if (id == 5)
            q.interests[q.scores++] = {{4}, 0}; // undeclared topic
        if (id == 6)
            q.values[q.count++] = {{1}, -3}; // duplicate
        return true;
    };
    Campaign c;
    Migration report;
    ASSERT_EQ(c.migrate(golden("source"), schema(), p, branch, report), ok);
    for (U id = 1; id <= 7; ++id) {
        auto prior = c.inspect(donor, recipient);
        ASSERT_EQ(c.schedule(gift(id, id + 4, id == 1 ? 1 : 2, recipient, false)), completed);
        ASSERT_TRUE(c.advance(id + 4, {1, 64, 64}).more);
        const auto revision = c.revision();
        auto result = c.receive(*c.pending(), revision);
        ASSERT_TRUE(result.receipt);
        const bool rejected = id >= 3 && id <= 6;
        EXPECT_EQ(result.receipt->outcome, rejected ? Outcome::rejected : Outcome::applied);
        EXPECT_EQ(c.revision(), revision + !rejected);
        ASSERT_EQ(c.restore(save(c), schema(), p, branch), ok);
        if (rejected)
            EXPECT_EQ(c.inspect(donor, recipient), prior);
    }
    auto row = c.inspect(donor, recipient);
    ASSERT_TRUE(row);
    EXPECT_EQ(row->values[0].base, 0);
    EXPECT_EQ(row->values[0].delta, 0);
    EXPECT_EQ(row->values[0].event, 7U);
}

TEST(P05, RetainedDirectorySharesUntouchedOwners) {
    psych::detail::Block block;
    auto p = policy();
    block.policy = std::make_shared<Policy>(p);
    block.descriptor = std::make_shared<Bytes>(psych::detail::describe(p, schema()));
    block.bytes = 40 + block.descriptor->size();
    constexpr U count = 1000;
    for (U i = 1; i <= count; ++i) {
        EntityId id{i * 1000000007};
        block.reserve(id, true);
        auto row = std::make_shared<Row>();
        row->profile = {1};
        row->enrolled = i;
        block.record({i, id}, {i, Outcome::applied}, row, true);
    }
    auto old = block;
    ASSERT_TRUE(old.same(block));
    EntityId who{57 * 1000000007ULL};
    block.reserve(who, false);
    auto row = std::make_shared<Row>(*block.row(who));
    row->interests.push_back({{1}, 17, count + 1});
    block.record({count + 1, who}, {count + 1, Outcome::applied}, row, false);
    EXPECT_FALSE(old.same(block));
    unsigned shared = 0;
    old.rows.each([&](EntityId id, const auto &prior) {
        shared += block.row(id) == prior.get();
        EXPECT_TRUE(prior->interests.empty());
    });
    EXPECT_EQ(shared, count - 1);
    EXPECT_EQ(block.bytes, old.bytes + 25 + 12);
    EXPECT_EQ(old.encode().size(), old.bytes);
    EXPECT_EQ(block.encode().size(), block.bytes);
}

TEST(P06, FailedRestorePreservesLiveDelivery) {
    Campaign c;
    auto s = schema();
    auto p = policy();
    ASSERT_EQ(c.restore(golden("before"), s, p, branch), ok);
    auto delivery = *c.pending();
    auto image = golden("rich");
    const auto n = read(image, 24);
    auto offset = 224 + n - 4 - 25 * 4;
    // A plausible first receipt, followed by a duplicate instead of the second pair.
    std::copy_n(image.begin() + offset, 16, image.begin() + offset + 25);
    checksum(image);
    EXPECT_NE(c.restore(image, s, p, branch), ok);
    EXPECT_EQ(save(c), golden("before"));
    ASSERT_EQ(c.receive(delivery, c.revision()).status, completed);
    EXPECT_EQ(save(c), golden("ack"));
    std::get<AgendaTransfer>(delivery.terminal.request.payload).authority++;
    EXPECT_EQ(c.receive(delivery, 0).status, key_conflict);
    EXPECT_EQ(save(c), golden("ack"));
}
} // namespace
