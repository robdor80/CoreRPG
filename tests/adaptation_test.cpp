#include "fixtures/adaptation.hpp"
#include "fixtures/initiative_evidence.hpp"
#include "adaptation_prefix.hpp"
#include "initiative_agenda.hpp"
#include "agenda_internal.hpp"
#include "persistence_internal.hpp"
#include <gtest/gtest.h>

namespace {
using namespace initiative_fixture;
namespace i7 = corerpg::detail::i7;
namespace i6 = corerpg::detail::i6;
using ByteVec = std::vector<std::uint8_t>;
using CO = CommitmentOperation;
constexpr std::array<std::uint8_t, 3> manifest{40, 'A', 1};

bool activate(Campaign& c, const Policy& p) {
    Campaign original;
    Migration report{};
    return seed_inventory(original, p) && c.enable_initiative(original.serialize_once(), inventory_profile(),
        p, two_sessions(), branch, report, config().limits) == ok;
}
auto restore(Campaign& c, const ByteVec& bytes, const Policy& p, U cut) {
    return c.restore_adaptation(bytes, inventory_profile(), p, two_sessions(), branch, manifest, cut, config().limits);
}
void repair(ByteVec& bytes, std::size_t begin, std::size_t end) {
    const auto crc = corerpg::detail::save_checksum(std::span{bytes}.subspan(begin, end - begin - 4));
    for (unsigned i = 0; i < 4; ++i) bytes[end - 4 + i] = static_cast<std::uint8_t>(crc >> (8 * i));
}
AgendaRequest step(U id, U due, EntityId actor, AgendaCommitment op) {
    AgendaRequest r;
    const auto kind = op.operation;
    const auto control = kind == CO::expire || kind == CO::cancel || kind == CO::interrupt;
    if (kind != CO::expire) {
        op.principal = 12;
        op.authority = 7;
        op.provenance = 97;
    }
    r.key = {due, control ? AgendaClass::control : AgendaClass::autonomous, id};
    r.actor = actor;
    r.payload = AgendaCommitmentStep{op};
    if (op.commitment) r.causes.push_back({op.commitment, CauseKind::association});
    return r;
}

TEST(AdaptationPreflight, HistoricalCancellationPendingWorkAndLaterRevocation) {
    const auto p = project_policy();
    Campaign old, live, restored;
    ASSERT_TRUE(activate(old, p));
    ASSERT_EQ(old.schedule(step(1, 1, helper, {.operation=CO::propose, .participant=helper,
        .window={1, 20}, .cursor=1})), completed);
    ASSERT_EQ(old.schedule(step(2, 20, helper, {.operation=CO::expire, .commitment=1})), completed);
    ASSERT_EQ(old.schedule(step(3, 2, helper, {.operation=CO::cancel, .commitment=1})), completed);
    const auto grant = queue(old, 1, reporter, {Op::delegate, enterprise, stranger, learner, 0, 0,
        static_cast<U>(org::Permission::command), {1, 18}});
    auto offer = operation(freight::Operation::offer);
    offer.scope = market;
    offer.peer = buyer;
    offer.expires = 17;
    offer.terms = 6;
    offer.lines = {{origin, destination, {}, 2}};
    ASSERT_EQ(old.provision(5, 5, seller, offer), completed);
    until(old, 2);
    ASSERT_EQ(InitiativeEvidence::record(old, 3)->receipt.state, on);
    ASSERT_EQ(InitiativeEvidence::record(old, 5)->receipt.state, TimedState::pending);
    auto frozen = old.capture();
    const auto time17 = old.serialize_once();
    ASSERT_EQ(old.restore_initiative(time17, inventory_profile(), p, two_sessions(), branch, config().limits), ok);
    EXPECT_EQ(old.serialize_once(), time17);
    Migration report{};
    ASSERT_EQ(live.enable_adaptation(time17, inventory_profile(), p, two_sessions(), branch,
        manifest, report, config().limits), ok);
    const auto cut = report.activation_id;
    EXPECT_EQ(cut, old.last_agenda_id());
    EXPECT_EQ(frozen.serialize(), time17);
    const auto image = live.serialize_once();
    ASSERT_EQ(image.size(), time17.size() + 14 + manifest.size());
    EXPECT_EQ(image[8], 18);
    EXPECT_EQ(image[232], 12);
    EXPECT_EQ(live.capture().serialize(), image);
    EXPECT_EQ(old.restore_initiative(image, inventory_profile(), p, two_sessions(), branch, config().limits),
              CampaignArchiveStatus::unsupported_version);
    EXPECT_EQ(old.serialize_once(), time17);
    ASSERT_EQ(restore(restored, image, p, cut), ok);
    EXPECT_EQ(restored.serialize_once(), image);
    EXPECT_NE(restore(restored, image, p, cut - 1), ok);
    EXPECT_NE(restore(restored, image, p, cut + 1), ok);
    auto future = image;
    future[8] = 19;
    repair(future, 0, future.size());
    EXPECT_EQ(restore(restored, future, p, cut), CampaignArchiveStatus::unsupported_version);
    auto catalog = two_sessions();
    catalog.manifest.push_back(1);
    EXPECT_NE(restored.restore_adaptation(image, inventory_profile(), p, catalog, branch, manifest, cut, config().limits), ok);
    auto tampered = image;
    const auto block = live.usage().block;
    U end = 224;
    for (unsigned i = 0; i < 8; ++i) end += U{image[24 + i]} << (8 * i);
    const auto start = end - 4 - block - live.usage().origins;
    U length{};
    for (unsigned i = 0; i < 4; ++i) length += U{image[start + 4 + i]} << (8 * i);
    auto& byte = tampered[start + 40 + length - manifest.size() - 10];
    ASSERT_EQ(byte, cut);
    --byte;
    repair(tampered, 224, end);
    repair(tampered, 0, tampered.size());
    EXPECT_NE(restore(restored, tampered, p, cut), ok);
    EXPECT_EQ(restored.serialize_once(), image);
    const auto revocation = queue(restored, 6, reporter, {Op::revoke, enterprise, {}, {}, grant});
    until(restored, 6);
    ASSERT_EQ(InitiativeEvidence::record(restored, 5)->receipt.state, on);
    EXPECT_FALSE(i7::new_fact(cut, *InitiativeEvidence::record(restored, 3)));
    EXPECT_FALSE(i7::new_fact(cut, *InitiativeEvidence::record(restored, 5)));
    EXPECT_TRUE(i7::new_fact(cut, *InitiativeEvidence::record(restored, revocation)));
    EXPECT_EQ(InitiativeEvidence::timeline(restored).commitment(1)->state, CommitmentState::cancelled);
    EXPECT_EQ(restore(live, restored.serialize_once(), p, cut), ok);
    EXPECT_EQ(live.serialize_once(), restored.serialize_once());
}

TEST(AdaptationPreflight, TagGoldenBoundsAndReceiptCharge) {
    const i7::Body bytes{
        3, 2, 2, 1, 1,0,0,0,0,0,0,0, 2,0,0,0,0,0,0,0, 3,0,0,0,0,0,0,0,
        4,0,0,0,0,0,0,0, 0x34,0x12,0,0,0,0,0,0, 2,0,0,0, 1,0,0,0};
    const i7::Link link{i7::Kind::resume, i7::Reason::unavailable, 2, 1, 1, 2, 3, 4, 0x1234, 2, 1};
    const std::array classes{AgendaClass::control, AgendaClass::decision, AgendaClass::autonomous, AgendaClass::control};
    for (unsigned index = 0; index < classes.size(); ++index) {
        auto body = bytes;
        body[0] = static_cast<std::uint8_t>(index + 1);
        auto expected = link;
        expected.kind = static_cast<i7::Kind>(index + 1);
        EXPECT_EQ(i7::encode(expected), body);
        ASSERT_EQ(i7::decode(body), expected);
        EXPECT_EQ(i7::priority(expected), classes[index]);
    }
    EXPECT_EQ(i7::decode(bytes), link);
    EXPECT_EQ(i7::encode(link), bytes);
    EXPECT_FALSE(i6::decode(bytes));
    for (std::size_t n = 0; n < bytes.size(); ++n) EXPECT_FALSE(i7::decode(std::span{bytes}.first(n)));
    ByteVec longer(bytes.begin(), bytes.end());
    longer.push_back(0);
    EXPECT_FALSE(i7::decode(longer));
    for (unsigned at : {0, 1, 2, 3, 48}) {
        auto wrong = bytes;
        wrong[at] = 255;
        EXPECT_FALSE(i7::decode(wrong));
    }
    for (std::size_t count = 0; count <= 5; ++count) {
        auto value = link;
        value.kind = i7::Kind::suspend;
        value.segment = count > 1 ? 2 : 1;
        value.previous = count > 2 ? 3 : 0;
        value.cause = count > 3 ? 4 : 1;
        AgendaRequest r;
        r.key = {9, AgendaClass::control, 7};
        r.actor = helper;
        r.payload = i6::PayloadAccess::make(value, i7::encode(value));
        for (U id = 1; id <= count; ++id) r.causes.push_back({id, CauseKind::association});
        EXPECT_EQ(i7::valid(value, r), count >= 1 && count <= 4);
        if (!count || count > 4) continue;
        const auto charge = corerpg::detail::request_size(r) + corerpg::detail::agenda_receipt_size(true);
        ASSERT_EQ(charge, 120 + 9 * count);
        TimelineSnapshot snapshot;
        snapshot.agenda = config();
        snapshot.evolution.emplace();
        snapshot.temporal_version = 1;
        snapshot.logistics = true;
        snapshot.pending.emplace_back().request = r;
        for (int delta : {-1, 0, 1}) {
            snapshot.agenda->entry_bytes = charge + delta;
            ByteVec frame(8);
            corerpg::detail::append_agenda_header(frame, snapshot, 0, 1, 0, true, true);
            corerpg::detail::append_agenda_tail(frame, snapshot, nullptr, nullptr);
            EXPECT_EQ(frame[8], 18);
            EXPECT_EQ(frame[224 + 25], 11);
            auto decode = [&] {
                TimelineSnapshot read;
                std::span<const std::uint8_t> core;
                return corerpg::detail::read_agenda(frame, read, core, true, true, true,
                    ArchiveStorage::autonomy, config().limits, 2, true, true, nullptr, nullptr, true);
            };
            using enum corerpg::detail::AgendaDecode;
            EXPECT_EQ(decode(), delta < 0 ? limit : ok);
            frame[8] = 17;
            EXPECT_EQ(decode(), invalid);
        }
    }
}

TEST(AdaptationPreflight, ExactDescriptorAndMigrationAtomicity) {
    Campaign old, live;
    auto p = project_policy();
    ASSERT_TRUE(activate(old, p));
    const auto source = old.serialize_once();
    Migration report{};
    for (std::size_t n : {1, 4095, 4096, 4097, 0}) {
        ByteVec pack(n, 42);
        const auto before = n == 1 ? ByteVec{} : live.serialize_once();
        const auto status = live.enable_adaptation(source, inventory_profile(), p, two_sessions(),
            branch, pack, report, config().limits);
        if (!n || n > 4096) {
            EXPECT_EQ(status, CampaignArchiveStatus::profile_incompatible);
            EXPECT_EQ(live.serialize_once(), before);
            continue;
        }
        ASSERT_EQ(status, ok);
        EXPECT_EQ(live.usage().block, old.usage().block + n + 14);
        EXPECT_EQ(live.usage().root_charge, old.usage().root_charge + n + 14);
        EXPECT_EQ(live.serialize_once().size(), source.size() + n + 14);
        EXPECT_EQ(live.capture().serialize(), live.serialize_once());
        const auto image = live.serialize_once();
        pack.back() ^= 1;
        EXPECT_NE(live.restore_adaptation(image, inventory_profile(), p, two_sessions(), branch,
            pack, report.activation_id, config().limits), ok);
        EXPECT_EQ(live.serialize_once(), image);
    }
}

// Protocol vector, deliberately using the existing .04 operations directly.
// Production policy is tested separately with no controller-selected successor.
TEST(AdaptationPreflight, RestoreOldAckThenFenceAndAttributeExactlyOneSuccessor) {
    auto p = project_policy();
    p.authorize = [](const WorldState&, const AgendaRequest& r, const AgendaRecord*) noexcept {
        const auto* payload = std::get_if<AgendaCommitmentStep>(&r.payload);
        return payload && (payload->operation.operation != CO::handoff || r.actor == learner);
    };
    Campaign c;
    ASSERT_TRUE(activate(c, p));
    const auto plan = [&](U tick, EntityId actor, AgendaCommitment op) {
        return c.schedule(step(c.last_agenda_id() + 1, tick, actor, op));
    };
    ASSERT_EQ(plan(1, helper, {.operation=CO::propose, .participant=helper, .window={1, 16}, .cursor=2}), completed);
    ASSERT_EQ(plan(16, helper, {.operation=CO::expire, .commitment=1}), completed);
    ASSERT_EQ(plan(1, helper, {.operation=CO::accept, .commitment=1}), completed);
    ASSERT_EQ(plan(1, helper, {.operation=CO::schedule, .commitment=1}), completed);
    ASSERT_EQ(plan(1, helper, {.operation=CO::start, .commitment=1}), completed);
    auto checkpoint = [](U id, U tick, EntityId actor, unsigned cursor, unsigned generation) {
        auto r = step(id, tick, actor, {.operation=CO::checkpoint, .commitment=1,
            .cursor=cursor, .generation=generation});
        if (generation == 1) r.causes.push_back({5, CauseKind::requires_success});
        if (cursor) r.causes.push_back({6, CauseKind::requires_success});
        if (generation == 2) r.causes.push_back({10, CauseKind::requires_success});
        auto gift = personal_fixture::gift(id, tick, 1, actor, false);
        auto effect = std::get<AgendaTransfer>(gift.payload);
        effect.source = reporter;
        effect.provenance = 97;
        r.lifecycle = gift.lifecycle;
        std::get<AgendaCommitmentStep>(r.payload).set_effect(effect);
        return r;
    };
    ASSERT_EQ(c.schedule(checkpoint(6, 2, helper, 0, 1)), completed);
    ASSERT_EQ(c.schedule(checkpoint(7, 6, helper, 1, 1)), completed);
    ASSERT_EQ(plan(3, helper, {.operation=CO::interrupt, .commitment=1, .cursor=1, .generation=1}), completed);
    ASSERT_EQ(plan(4, stranger, {.operation=CO::handoff, .commitment=1, .participant=stranger,
        .cursor=1, .generation=1}), completed);
    ASSERT_EQ(plan(4, learner, {.operation=CO::handoff, .commitment=1, .participant=learner,
        .cursor=1, .generation=1}), completed);
    const auto finish = checkpoint(11, 6, learner, 1, 2);
    ASSERT_EQ(c.schedule(finish), completed);
    ASSERT_EQ(plan(7, learner, {.operation=CO::complete, .commitment=1, .cursor=2, .generation=2}), completed);
    until(c, 1);
    ASSERT_TRUE(c.stock(seller, origin));
    const auto stock = c.stock(seller, origin)->remaining;
    EXPECT_FALSE(c.inventory(carrier, cargo)); // Transit accounts remain private.
    EXPECT_EQ(InitiativeEvidence::custodian(c, cargo), helper);
    (void)c.advance(2, {1, 64, 1, 0});
    const auto old = c.pending();
    ASSERT_TRUE(old);
    ASSERT_TRUE(c.receive(*old, c.revision(), true).receipt);
    const auto original = c.serialize_once();
    const auto credited = c.usage().episodes;
    ASSERT_EQ(credited, 1u);
    Migration report{};
    Campaign resumed;
    ASSERT_EQ(resumed.enable_adaptation(original, inventory_profile(), p, two_sessions(), branch,
        manifest, report, config().limits), ok);
    ASSERT_EQ(report.activation_id, 12u);
    const auto saved = resumed.serialize_once();
    ASSERT_EQ(restore(resumed, saved, p, report.activation_id), ok);
    EXPECT_EQ(resumed.serialize_once(), saved);
    EXPECT_NE(resumed.acknowledge(*old), completed);
    ASSERT_TRUE(resumed.pending());
    EXPECT_EQ(resumed.pending()->recipient, helper);
    EXPECT_EQ(resumed.pending()->terminal.request.key.id, 6u);
    EXPECT_EQ(InitiativeEvidence::record(resumed, 7)->receipt.state, TimedState::pending);
    auto method = p.autonomy_rules->procedures.at(1);
    auto rival = method;
    ++rival.action;
    ++rival.stages.back().duration;
    EXPECT_TRUE(i7::compatible(method, rival, 1));
    ++rival.stages.front().amount;
    EXPECT_FALSE(i7::compatible(method, rival, 1));
    const auto& t = InitiativeEvidence::timeline(resumed);
    const i7::Milestone first{1, 6, 0, helper};
    EXPECT_EQ(i7::confirmed(t, 1, 1, 6, 0, false), first);
    EXPECT_FALSE(i7::confirmed(t, 1, 1, 7, 0, false));
    until(resumed, 4, 1);
    EXPECT_EQ(resumed.usage().episodes, credited);
    EXPECT_EQ(t.find(8)->receipt.state, on);
    EXPECT_EQ(t.find(9)->receipt.state, denied);
    EXPECT_EQ(t.find(10)->receipt.state, on);
    EXPECT_EQ(t.commitment(1)->participant, learner);
    EXPECT_EQ(t.commitment(1)->generation, 2u);
    const auto revision = resumed.revision();
    Campaign parallel;
    ASSERT_EQ(restore(parallel, resumed.serialize_once(), p, report.activation_id), ok);
    until(parallel, 8, 7);
    until(resumed, 8);
    EXPECT_EQ(resumed.serialize_once(), parallel.serialize_once());
    EXPECT_EQ(t.find(7)->receipt.state, denied);
    EXPECT_EQ(t.find(11)->receipt.state, on);
    EXPECT_EQ(t.commitment(1)->state, CommitmentState::completed);
    EXPECT_EQ(resumed.usage().episodes, credited + 1);
    EXPECT_EQ(resumed.revision(), revision + 2); // one transfer and one receiver
    EXPECT_FALSE(resumed.inventory(carrier, cargo)); // Transit accounts remain private.
    EXPECT_EQ(InitiativeEvidence::custodian(resumed, cargo), helper);
    ASSERT_TRUE(resumed.stock(seller, origin));
    EXPECT_EQ(resumed.stock(seller, origin)->remaining, stock);
    EXPECT_EQ(i7::confirmed(t, 1, 1, 6, 0, false), first);
    const i7::Milestone second{1, 11, 1, learner};
    EXPECT_EQ(i7::confirmed(t, 1, 1, 11, 0, false), second);
    EXPECT_EQ(resumed.schedule(finish), no_change);
    EXPECT_EQ(resumed.serialize_once(), parallel.serialize_once());
    EXPECT_EQ(c.serialize_once(), original);
}
} // namespace

namespace {
using adaptation_fixture::Case;

std::vector<EntityId> authors(const Campaign& c, U provenance = 0) {
    std::vector<EntityId> result;
    for (U id = 1; id <= c.last_agenda_id(); ++id) {
        const auto& r = *InitiativeEvidence::record(c, id);
        auto* s = std::get_if<AgendaCommitmentStep>(&r.request.payload);
        if (!s || s->operation.operation != CO::checkpoint || r.receipt.state != on ||
            (provenance && provenance != s->operation.provenance)) continue;
        EXPECT_TRUE(r.request.lifecycle);
        if (r.request.lifecycle)
            EXPECT_EQ(r.request.lifecycle->recipients, std::vector<EntityId>{r.request.actor});
        result.push_back(r.request.actor);
    }
    return result;
}

std::vector<i7::Link> links(const Campaign& c, i7::Kind kind) {
    std::vector<i7::Link> result;
    for (U id = 1; id <= c.last_agenda_id(); ++id)
        if (auto* a = i6::get<i7::Link>(InitiativeEvidence::record(c, id)); a && a->kind == kind)
            result.push_back(*a);
    return result;
}

void workshop(Case scenario, char setting) {
    const bool shift = scenario >= Case::shift;
    const bool closed = scenario == Case::revoked || scenario == Case::uncovered;
    const auto p = adaptation_fixture::workshop_policy(scenario, setting);
    Campaign c;
    ASSERT_TRUE(adaptation_fixture::start(c, p, scenario));
    std::vector<ByteVec> cuts;
    for (U tick : {3, 5, 6, 7, 8, 9, 10, 11, 12, 14, 18, 19, 20, 21, 22, 29}) {
        until(c, tick);
        if (tick == 6 && !shift)
            EXPECT_EQ(c.stock(buyer, destination)->remaining, scenario == Case::before ? 6u : 4u);
        if (tick == 8 && shift) {
            EXPECT_EQ(c.stock(buyer, destination)->available(), 4u);
            EXPECT_EQ(c.stock(buyer, destination)->remaining, 4u);
        }
        cuts.push_back(c.capture().serialize());
    }
    until(c, 51);
    ASSERT_EQ(c.stock(buyer, destination)->remaining, closed ? 4u : 3u);
    EXPECT_EQ(c.stock(buyer, destination)->available(), closed ? 4u : 3u);
    ASSERT_EQ(c.stock(buyer, second_source)->remaining, closed ? 0u : 1u);
    EXPECT_EQ(InitiativeEvidence::custodian(c, cargo), carrier);
    const auto pauses = links(c, i7::Kind::suspend);
    ASSERT_EQ(pauses.size(), scenario == Case::shift ? 2u : 1u);
    EXPECT_EQ(pauses.front().cursor, scenario == Case::before ? 0u : 1u);
    const auto resumes = links(c, i7::Kind::resume);
    EXPECT_EQ(resumes.size(), closed ? 0u : pauses.size());
    EXPECT_EQ(links(c, i7::Kind::abandon).size(), unsigned(closed));
    const auto reviews = links(c, i7::Kind::review);
    EXPECT_LE(reviews.size(), 9u);
    if (closed) {
        ASSERT_EQ(reviews.size(), 9u);
        EXPECT_EQ(reviews.back().attempt, 3);
        EXPECT_EQ(reviews.back().retries, 2);
    }
    if (shift) {
        std::vector<EntityId> expected{helper};
        if (!closed) {
            expected.push_back(learner);
            expected.push_back(scenario == Case::shift ? helper : learner);
        }
        EXPECT_EQ(authors(c), expected);
        if (scenario == Case::shift) {
            EXPECT_EQ(pauses.back().cursor, 2u);
            EXPECT_EQ(pauses.back().origin, pauses.front().origin);
            EXPECT_EQ(resumes.back().generation, 3u);
        }
    } else {
        EXPECT_EQ(authors(c, 25).size(), closed ? 1u : 2u);
        EXPECT_EQ(authors(c, 26).size(), unsigned(scenario <= Case::after));
        EXPECT_TRUE(authors(c, 27).empty());
    }
    const auto expected = c.serialize_once();
    cuts.push_back(expected);
    for (const auto& cut : cuts) {
        Campaign copy;
        SCOPED_TRACE(cut.size());
        ASSERT_EQ(restore(copy, cut, p, shift ? 4 : 1), ok);
        ASSERT_EQ(copy.serialize_once(), cut);
        until(copy, 51, 1);
        ASSERT_EQ(copy.serialize_once(), expected);
    }
}

TEST(AdaptationWorkshop, PriorityTieAndRepeatedSignalsBeforeAndAfterConsumption) {
    for (char setting : {'S', 'G'})
        for (auto scenario : {Case::before, Case::after}) workshop(scenario, setting);
}

TEST(AdaptationWorkshop, FiniteWaitOrRecoveryAfterRevocation) {
    for (auto scenario : {Case::temporary, Case::revoked}) workshop(scenario, 'G');
}

TEST(AdaptationWorkshop, QualifiedSubstituteAndReturnOrContinuedAbsence) {
    for (auto scenario : {Case::shift, Case::absent}) workshop(scenario, 'S');
}

TEST(AdaptationWorkshop, EmptyCoverageWithAndWithoutLaterCertification) {
    for (auto scenario : {Case::uncovered, Case::late}) workshop(scenario, 'G');
}
} // namespace

namespace {
TEST(AdaptationStudy, OnlyOwnAdverseMeasurementChangesCompatibleMethod) {
    for (auto meter : {2u, 5u, 7u}) for (bool visible : {true, false}) for (bool compatible : {true, false}) {
        SCOPED_TRACE(meter);
        SCOPED_TRACE(visible);
        SCOPED_TRACE(compatible);
        const auto p = adaptation_fixture::study_policy(visible, compatible);
        const auto spec = adaptation_fixture::study_catalog();
        Campaign live;
        ASSERT_TRUE(adaptation_fixture::study_start(live, p, meter));
        std::vector<ByteVec> cuts;
        for (auto tick : {5u, 7u, 10u, 12u, 13u, 14u, 15u}) {
            until(live, tick);
            cuts.push_back(live.capture().serialize());
        }
        until(live, 44);
        const bool changed = visible && compatible && meter < 3;
        const auto pauses = links(live, i7::Kind::suspend);
        ASSERT_EQ(pauses.size(), unsigned(changed));
        ASSERT_EQ(authors(live, 25).size(), changed ? 1u : 2u);
        EXPECT_EQ(authors(live, 26).size(), unsigned(changed));
        EXPECT_EQ(live.stock(buyer, destination)->remaining, 3u);
        EXPECT_EQ(live.stock(buyer, second_source)->remaining, meter + 1);
        EXPECT_EQ(live.usage().active_states, 0u);
        if (changed) {
            const auto origin = pauses.front().origin;
            EXPECT_FALSE(live.recovery(outsider, origin));
            auto self = live.recovery(buyer, origin);
            ASSERT_TRUE(self);
            EXPECT_EQ(self->reason, RecoveryReason::evidence);
            EXPECT_TRUE(self->resuming);
            EXPECT_EQ(self->confirmed, 1u);
        }
        const auto expected = live.serialize_once();
        for (const auto& cut : cuts) {
            Campaign copy;
            ASSERT_EQ(copy.restore_adaptation(cut, inventory_profile(), p, spec, branch, manifest, 1,
                config().limits), ok);
            until(copy, 44, 1);
            ASSERT_EQ(copy.serialize_once(), expected);
            EXPECT_EQ(InitiativeEvidence::random(live), InitiativeEvidence::random(copy));
        }
    }
}
} // namespace

namespace {
TEST(AdaptationWorkshop, RepairedChecksumCannotChangeExecutorCursorOrAttempt) {
    auto p = adaptation_fixture::workshop_policy(Case::shift);
    Campaign live;
    ASSERT_TRUE(adaptation_fixture::start(live, p, Case::shift));
    until(live, 20);
    const auto resumes = links(live, i7::Kind::resume);
    ASSERT_EQ(resumes.size(), 2u);
    const auto image = live.serialize_once();
    const auto body = i7::encode(resumes.back());
    const auto pos = std::ranges::search(image, body);
    ASSERT_FALSE(pos.empty());
    const auto offset = pos.begin() - image.begin();
    ASSERT_GE(offset, 32);
    for (const int field : {-16, 2, 3, 4, 12, 20, 28, 36, 44, 48}) {
        SCOPED_TRACE(field);
        auto fake = image;
        fake[offset + field] ^= field == -16 ? 3 : 1;
        repair(fake, 0, fake.size());
        EXPECT_NE(restore(live, fake, p, 4), ok);
        EXPECT_EQ(live.serialize_once(), image);
    }
}

TEST(AdaptationWorkshop, EveryActionBoundaryIncludingPendingReceipt) {
    const auto scenario = Case::after;
    const auto policy = adaptation_fixture::workshop_policy(scenario);
    Campaign live, control;
    ASSERT_TRUE(adaptation_fixture::start(control, policy, scenario));
    ASSERT_TRUE(adaptation_fixture::start(live, policy, scenario));
    until(control, 24);
    const auto expected = control.serialize_once();
    bool pending = false;
    for (unsigned n = 0; n < 128; ++n) {
        const auto result = live.advance(24, {1, 64, 64, 1});
        pending |= live.pending().has_value();
        const auto cut = live.capture().serialize();
        Campaign copy;
        ASSERT_EQ(restore(copy, cut, policy, 1), ok) << n;
        ASSERT_EQ(copy.serialize_once(), cut);
        until(copy, 24);
        ASSERT_EQ(copy.serialize_once(), expected) << n;
        if (!result.more) break;
    }
    EXPECT_TRUE(pending);
    EXPECT_EQ(live.serialize_once(), expected);
}
} // namespace

namespace {
TEST(AdaptationWorkshop, ExcludeUninformedOrDeniedCandidateAndHandleRemoval) {
    for (auto scenario : {Case::denied, Case::ignorant, Case::dismissal}) {
        SCOPED_TRACE(int(scenario));
        const auto p = adaptation_fixture::workshop_policy(scenario);
        Campaign live;
        ASSERT_TRUE(adaptation_fixture::start(live, p, scenario));
        until(live, 10);
        Campaign copy;
        ASSERT_EQ(restore(copy, live.serialize_once(), p, 4), ok);
        until(copy, 51, 1);
        until(live, 51);
        const auto incoming = scenario == Case::dismissal ? learner : stranger;
        EXPECT_EQ(authors(live), (std::vector<EntityId>{helper, incoming, incoming}));
        EXPECT_EQ(live.stock(buyer, destination)->remaining, 3u);
        EXPECT_EQ(copy.serialize_once(), live.serialize_once());
    }
}

TEST(AdaptationWorkshop, FacilityReleasedByAnotherWorkerAndCapacityRecovered) {
    for (auto scenario : {Case::facility, Case::fatigue}) {
        SCOPED_TRACE(int(scenario));
        const auto p = adaptation_fixture::workshop_policy(scenario);
        Campaign live;
        ASSERT_TRUE(adaptation_fixture::start(live, p, scenario));
        until(live, 10);
        const auto pauses = links(live, i7::Kind::suspend);
        ASSERT_EQ(pauses.size(), 1u);
        EXPECT_EQ(pauses.front().cursor, 1u);
        if (scenario == Case::facility) {
            ASSERT_TRUE(live.availability(reporter));
            EXPECT_EQ(live.availability(reporter)->available(), 0u);
        } else EXPECT_EQ(pauses.front().reason, i7::Reason::capacity);
        Campaign copy;
        ASSERT_EQ(restore(copy, live.serialize_once(), p, scenario == Case::facility ? 2 : 1), ok);
        until(copy, 51, 1);
        until(live, 51);
        EXPECT_EQ(links(live, i7::Kind::resume).size(), 1u);
        EXPECT_EQ(live.stock(buyer, destination)->remaining, 3u);
        EXPECT_EQ(live.stock(buyer, second_source)->remaining, 1u);
        if (scenario == Case::facility) {
            EXPECT_EQ(authors(live, 26), std::vector<EntityId>{learner});
            EXPECT_EQ(live.availability(reporter)->available(), 1u);
        }
        EXPECT_EQ(copy.serialize_once(), live.serialize_once());
    }
}
} // namespace

namespace {
TEST(AdaptationWorkshop, DefinitiveWithdrawalSupersedesPendingRecovery) {
    for (U tick : {9, 12}) {
        auto policy = adaptation_fixture::workshop_policy(tick == 9 ? Case::temporary : Case::after);
        Campaign c;
        ASSERT_TRUE(adaptation_fixture::start(c, policy, tick == 9 ? Case::temporary : Case::after));
        until(c, tick);
        ASSERT_EQ(c.withdraw(c.last_agenda_id() + 1, buyer), completed);
        Campaign copy;
        ASSERT_EQ(restore(copy, c.serialize_once(), policy, 1), ok);
        until(copy, 51);
        EXPECT_EQ(copy.stock(buyer, destination)->remaining, 4u);
        EXPECT_EQ(copy.stock(buyer, second_source)->remaining, 0u);
        EXPECT_EQ(authors(copy, 25).size(), 1u);
        const auto abandoned = links(copy, i7::Kind::abandon);
        ASSERT_EQ(abandoned.size(), 1u);
        EXPECT_EQ(abandoned.front().reason, i7::Reason::withdrawal);
        EXPECT_EQ(restore(c, copy.serialize_once(), policy, 1), ok);
    }
}
} // namespace

namespace {
TEST(AdaptationWorkshop, MandateRecheckedAtHandoffAndRetryBudgetRetained) {
    auto p = adaptation_fixture::workshop_policy(Case::absent);
    p.organization_rules->manifest.push_back('R');
    p.organization_rules->policy = [](const WorldState&, EntityId, const Act& act, U tick) noexcept {
        return act.operation != Op::resume_work || tick > 10;
    };
    Campaign c;
    ASSERT_TRUE(adaptation_fixture::start(c, p, Case::absent));
    until(c, 10);
    EXPECT_EQ(authors(c), std::vector<EntityId>{helper});
    EXPECT_EQ(c.stock(buyer, destination)->available(), 4u);
    Campaign copy;
    ASSERT_EQ(restore(copy, c.serialize_once(), p, 4), ok);
    until(copy, 51);
    const auto reviews = links(copy, i7::Kind::review);
    ASSERT_EQ(reviews.size(), 2u);
    EXPECT_EQ(reviews.back().retries, 1);
    EXPECT_EQ(authors(copy), (std::vector<EntityId>{helper, learner, learner}));
    EXPECT_EQ(copy.stock(buyer, destination)->remaining, 3u);
    EXPECT_EQ(restore(c, copy.serialize_once(), p, 4), ok);
}
} // namespace

namespace {
TEST(AdaptationWorkshop, WithdrawBeforeProposalAndBeforeFirstEffect) {
    for (U tick : {2, 3}) {
        auto p = adaptation_fixture::workshop_policy(Case::revoked);
        Campaign live;
        ASSERT_TRUE(adaptation_fixture::start(live, p, Case::revoked));
        until(live, tick);
        ASSERT_EQ(live.withdraw(live.last_agenda_id() + 1, buyer), completed);
        Campaign copy;
        ASSERT_EQ(restore(copy, live.serialize_once(), p, 1), ok);
        until(copy, 6);
        EXPECT_TRUE(authors(copy).empty());
        EXPECT_TRUE(links(copy, i7::Kind::suspend).empty());
        ASSERT_EQ(copy.stock(buyer, destination)->remaining, 6u);
        EXPECT_EQ(copy.stock(buyer, destination)->available(), 6u);
        EXPECT_EQ(restore(live, copy.serialize_once(), p, 1), ok);
    }
}
} // namespace

namespace {
TEST(AdaptationWorkshop, RepeatedWriterRefusalCannotResetAnExecutionAttempt) {
    auto p = adaptation_fixture::workshop_policy(Case::temporary);
    p.autonomy_rules->manifest.push_back('D');
    p.autonomy_rules->permit = [](const WorldState&, EntityId, const ai::Key&, U) noexcept { return true; };
    p.authorize = [](const WorldState&, const AgendaRequest& r, const AgendaRecord*) noexcept {
        const auto* step = std::get_if<AgendaCommitmentStep>(&r.payload);
        return !step || step->operation.operation != CO::checkpoint;
    };
    Campaign c;
    ASSERT_TRUE(adaptation_fixture::start(c, p, Case::temporary));
    until(c, 11);
    Campaign copy;
    ASSERT_EQ(restore(copy, c.serialize_once(), p, 1), ok);
    until(copy, 60, 1);
    until(c, 60);
    const auto abandoned = links(copy, i7::Kind::abandon);
    ASSERT_EQ(abandoned.size(), 1u);
    EXPECT_EQ(abandoned.front().reason, i7::Reason::limit);
    EXPECT_EQ(abandoned.front().attempt, 3u);
    EXPECT_EQ(links(copy, i7::Kind::suspend).size(), 3u);
    EXPECT_EQ(links(copy, i7::Kind::resume).size(), 2u);
    EXPECT_TRUE(authors(copy).empty());
    EXPECT_EQ(copy.stock(buyer, destination)->available(), 6u);
    EXPECT_EQ(copy.stock(buyer, second_source)->remaining, 0u);
    EXPECT_EQ(c.serialize_once(), copy.serialize_once());
    EXPECT_EQ(restore(c, copy.serialize_once(), p, 1), ok);
}
} // namespace
