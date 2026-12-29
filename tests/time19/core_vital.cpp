// Product source exercises the existing temporal engine. The test custodian
// deliberately accepts every externally supplied vital fact: it must never
// be consulted for proof in this opt-in profile.
#include "fixtures/bonds.hpp"
#include "initiative_agenda.hpp"
#include "agenda_internal.hpp"
#include "persistence_internal.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string_view>
#include <source_location>
#include <stdexcept>

namespace {
using namespace bond_fixture;
using Life = typed::Lifecycle;
using enum TimelineStatus;
namespace i6 = corerpg::detail::i6;
constexpr std::uint32_t vital_clock = 707;
const b::CoreVitalPolicy vital{market, vital_clock, 30};
void check(bool good, std::source_location where = std::source_location::current()) {
    if (!good) throw std::runtime_error("core vital invariant, line " + std::to_string(where.line()));
}
struct Custodian final : b::Authority {
    mutable unsigned calls{};
    U first_new{};
    bool missing_member{};
    bool receipt_access{true};
    bool dependent_registry{};
    std::optional<b::Key> dependency(EntityId, const org::Act& act) const noexcept override {
        if (dependent_registry && act.scope == market && act.subject == stranger &&
            act.value == static_cast<U>(org::Permission::registry)) return ab;
        return {};
    }
    bool read_vital_receipt(Lineage l, const AgendaRequest& r) const noexcept override {
        return receipt_access && l == branch && r.actor == market;
    }
    bool available(Lineage l) const noexcept override { return l == branch; }
    bool member(EntityId actor, typed::TypeId type) const noexcept override {
        return actor == helper || actor == learner || actor == buyer || actor == stranger ||
               (missing_member && actor == seller) ||
               (first_new && actor.value() >= first_new && type == person);
    }
    bool permits(Lineage, AgendaKey, EntityId, const b::Bond&, bool) const noexcept override { return true; }
    bool organization_allowed(Lineage, const AgendaRequest&, bool) const noexcept override { return true; }
    bool verifies(Lineage, AgendaKey, EntityId, const b::Vital&, bool) const noexcept override {
        ++calls;
        return true;
    }
};
TemporalEnrollment clock(EntityId actor) {
    return {{actor, vital_clock}, {actor == helper || actor == learner ? 3 : 1,
                                  0, 1000, 1, true, 1, {30}}, 0, {}};
}
bool consent(const WorldState&, const TemporalEnrollment&) noexcept { return true; }
Life life(const Campaign& c, EntityId actor) {
    const auto& root = Engine::inspect(c);
    const auto* row = root.state().entity(actor);
    check(row && root.ledger.lives.get(actor.value()) &&
          *root.ledger.lives.get(actor.value()) == row->lifecycle);
    return row->lifecycle;
}
void patch(Bytes& bytes, std::size_t offset, U value, unsigned width = 8) {
    for (unsigned i = 0; i < width; ++i)
        bytes.at(offset + i) = static_cast<std::uint8_t>(value >> (i * 8));
}
void crc(Bytes& bytes) {
    patch(bytes, bytes.size() - 4,
          corerpg::detail::save_checksum(std::span{bytes}.first(bytes.size() - 4)), 4);
}
void save(const std::filesystem::path& path, const Bytes& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    check(out.good());
}
void run(bool with_bonds, bool saturated, const std::filesystem::path& output) {
    auto p = project_policy();
    auto profile = inventory_profile();
    auto catalog = two_sessions();
    auto authority = std::make_shared<Custodian>();
    Bytes manifest(pack.begin(), pack.end());
    const auto binding = vital.binding();
    manifest.insert(manifest.end(), binding.begin(), binding.end());
    b::Config settings{profile, p, catalog, branch, manifest, 0, config().limits};
    std::shared_ptr<const b::Seal> seal;
    Campaign base, old, source, c;
    Migration m{};
    check(seed_inventory(base, p));
    authority->first_new = Engine::inspect(base).world.entity_count() + 1;
    for (auto actor : {helper, learner, stranger, buyer})
        check(base.enroll_temporal(clock(actor), consent) == completed);
    check(old.enable_initiative(base.serialize_once(), profile, p, catalog, branch, m, config().limits) == ok);
    check(source.enable_adaptation(old.serialize_once(), profile, p, catalog, branch, manifest, m,
                                   config().limits) == ok);
    if (with_bonds) {
        const std::array<typed::EntityTarget, 2> people{helper, learner};
        const std::array<typed::CompositeEffect, 2> edges{
            typed::ChangeRelation{helper, RelationKind{51}, learner, typed::StructuralChange::add},
            typed::ChangeRelation{learner, RelationKind{51}, helper, typed::StructuralChange::add}};
        check(source.apply({1, personal_fixture::campaign, 100 + source.revision(), 12, learner, 7,
            15, source.revision(), 8, people, {}, edges}).status == typed::StateStatus::ok);
    }
    const auto active_modes = with_bonds ? std::span<const b::Mode>(modes) : std::span<const b::Mode>{};
    auto original = source.serialize_once();
    if (saturated) {
        // All four living members receive a 108-byte exit reserve.
        // Leave no ordinary agenda space after activation.
        patch(original, 96, source.usage().agenda_charge + 4 * 108);
        crc(original);
    }
    // Manifest advertises a vital profile: an otherwise valid bonded
    // activation must never discard it, including with legitimate modes.
    if (with_bonds) {
        check(Engine::activate(c, original, settings, active_modes, authority, 1, seal) != ok);
        check(!seal);
        Bytes duplicate = manifest;
        duplicate.insert(duplicate.end(), binding.begin(), binding.end());
        Campaign duplicated;
        Migration duplicate_migration{};
        check(duplicated.enable_adaptation(old.serialize_once(), profile, p, catalog, branch,
            duplicate, duplicate_migration, config().limits) == ok);
        auto duplicate_settings = settings;
        duplicate_settings.manifest = duplicate;
        check(Engine::activate(c, duplicated.serialize_once(), duplicate_settings, active_modes,
            authority, 1, seal, &vital) != ok);
        auto truncated = manifest;
        truncated.pop_back();
        Campaign malformed;
        check(malformed.enable_adaptation(old.serialize_once(), profile, p, catalog, branch,
            truncated, duplicate_migration, config().limits) == ok);
        auto truncated_settings = settings;
        truncated_settings.manifest = truncated;
        check(Engine::activate(c, malformed.serialize_once(), truncated_settings, active_modes,
            authority, 1, seal) != ok);
        check(Engine::activate(c, malformed.serialize_once(), truncated_settings, active_modes,
            authority, 1, seal, &vital) != ok);
    }
    auto wrong = vital;
    ++wrong.threshold;
    check(Engine::activate(c, original, settings, active_modes, authority, 1, seal, &wrong) != ok);
    authority->missing_member = true;
    check(Engine::activate(c, original, settings, active_modes, authority, 1, seal, &vital) != ok);
    authority->missing_member = false;
    check(Engine::activate(c, original, settings, active_modes, authority, 1, seal, &vital) == ok);
    check(seal && seal->vital == vital && seal->vital_anchors.size() == 4);
    const auto initial = c.serialize_once();
    if (with_bonds) {
        auto wrong_seal = std::make_shared<b::Seal>(*seal);
        wrong_seal->vital.reset();
        Campaign empty;
        check(Engine::restore_bonds(empty, initial, settings, wrong_seal) != ok);
        check(Engine::restore_bonds(c, initial, settings, wrong_seal) != ok);
        auto legacy_settings = settings;
        legacy_settings.manifest = std::span<const std::uint8_t>(pack);
        check(Engine::restore_bonds(empty, initial, legacy_settings, wrong_seal) != ok);
        check(c.serialize_once() == initial);
    }
    // Legacy admission can create a person, but the closed-source opt-in
    // must not publish that identity without an authenticated exit origin.
    if (!saturated) {
        Campaign legacy;
        check(legacy.restore_adaptation(original, profile, p, catalog, branch, manifest, 0,
                                         config().limits) == ok);
        const typed::LocalEntity local{1};
        const std::array<typed::EntityTarget, 2> scope{helper, local};
        const std::array props{typed::CompositeProperty{personal_fixture::stock,
            typed::CompositeScalar{personal_fixture::amount(1000)}}};
        const std::array<typed::CompositeEffect, 1> effects{
            typed::CreateEntity{local, person, Life::active, props}};
        const typed::CompositeTransaction tx{1, personal_fixture::campaign, 103, 12, helper,
            7, 15, c.revision(), 8, scope, {}, effects};
        check(legacy.apply(tx).status == typed::StateStatus::ok);
        check(c.apply(tx).status == typed::StateStatus::read_only);
        check(c.serialize_once() == initial);
    }
    if (saturated)
        check(c.usage().agenda_charge == source.usage().agenda_charge + 4 * 108);
    check(c.enroll_temporal(clock(stranger), consent) == invalid_request);
    auto change = physiology_fixture::effort(helper, c.last_agenda_id() + 1, 2, 0, 0);
    std::get<AgendaTemporalChange>(change.payload).identity = {helper, vital_clock};
    check(c.schedule(change) == authorization_required);
    check(c.serialize_once() == initial);
    // Alter the authenticated anchor's rate in an otherwise valid TIME
    // envelope; no replacement generation or source rule authorizes this.
    auto changed_anchor = initial;
    U core_size{};
    for (unsigned i = 0; i < 8; ++i)
        core_size |= U(initial[24 + i]) << (8 * i);
    patch(changed_anchor, 224 + core_size + 28, (U{1} << 63) + 2);
    crc(changed_anchor);
    check(Engine::restore_bonds(c, changed_anchor, settings, seal) != ok && c.serialize_once() == initial);
    if (with_bonds)
        check(Engine::inspect(c).ledger.live.get(ab));
    auto forged = std::make_shared<const b::Vital>(b::Vital{1, 1, 900, 900, {helper.value()}});
    check(Engine::commit(c, {0, AgendaClass::control, 0}, market, forged).status == invalid_request);
    check(authority->calls == 0 && c.serialize_once() == initial);
    until(c, 9);
    check(life(c, helper) == Life::active && life(c, learner) == Life::active);
    const auto reserve = Engine::inspect(c).ledger.bytes;
    until(c, 10);
    check(life(c, helper) == Life::active && life(c, learner) == Life::active);
    const auto prefix = c.serialize_once();
    check(!prefix.empty());
    const auto* proof = Engine::inspect(c).vital_pending();
    check(proof && proof->request.actor == helper && proof->request.key.due == 10);
    const auto id = proof->request.key.id;
    check(Engine::restore_bonds(c, prefix, settings, seal) == ok && c.serialize_once() == prefix);
    // Recomputed CRC cannot legitimize skipping the pending vital control.
    auto omitted = prefix;
    patch(omitted, 32, 12);
    crc(omitted);
    check(Engine::restore_bonds(c, omitted, settings, seal) != ok && c.serialize_once() == prefix);
    auto blocked = c.advance(11, {64, 0, 64, 64});
    check(blocked.status == effect_limit && blocked.more);
    check(life(c, helper) == Life::active && life(c, learner) == Life::active);
    const auto pending = c.serialize_once();
    check(!pending.empty());
    const auto rejected = c.schedule(change);
    check(rejected == authorization_required || rejected == invalid_request);
    Campaign recovered;
    check(Engine::restore_bonds(recovered, pending, settings, seal) == ok);
    until(c, 20, 1);
    until(recovered, 20);
    check(life(c, helper) == Life::deceased && life(c, learner) == Life::deceased);
    check(life(c, stranger) == Life::active &&
          Engine::inspect(c).ledger.bytes == reserve - 216 - (with_bonds ? 140 : 0));
    if (with_bonds) {
        check(!Engine::inspect(c).ledger.live.get(ab));
        check(!Engine::inspect(c).world.has_relation({helper, RelationKind{51}, learner}));
        check(!Engine::inspect(c).world.has_relation({learner, RelationKind{51}, helper}));
    }
    check(c.serialize_once() == recovered.serialize_once());
    const auto confirmed = c.serialize_once();
    check(!confirmed.empty() && Engine::restore_bonds(c, confirmed, settings, seal) == ok);
    auto fact = std::make_shared<const b::Vital>(b::Vital{1, 1, id, id, {helper.value()}});
    const auto replay = Engine::commit(c, {11, AgendaClass::control, 0}, market, fact);
    check(replay.status == no_change && c.serialize_once() == confirmed);
    if (saturated) {
        auto wrong_proof = confirmed;
        patch(wrong_proof, confirmed.size() - 4 - 216 + 48, id + 1);
        crc(wrong_proof);
        check(Engine::restore_bonds(c, wrong_proof, settings, seal) != ok &&
              c.serialize_once() == confirmed);
    }
    auto wrong_fact = std::make_shared<const b::Vital>(b::Vital{1, 1, id, id, {stranger.value()}});
    check(Engine::commit(c, {11, AgendaClass::control, 0}, market, wrong_fact).status == key_conflict);
    check(authority->calls == 0 && c.serialize_once() == confirmed);
    if (!output.empty() && saturated) {
        save(output / "initial", initial);
        save(output / "crossing", prefix);
        save(output / "confirmed", confirmed);
    }
}
// V2 uses normal committed typed domain transactions, never the test
// custodian's injected facts. Pure transfer receipts are independent proofs.
std::shared_ptr<const b::Seal> custody(const Campaign& c, const Bytes& expected) {
    Bytes captured;
    auto cert = Engine::checkpoint(c, captured);
    check(cert && captured == expected && cert->checkpoint.has_value());
    return cert;
}
// Simulate independently protected custody in a new process. These test
// sidecars are emitted from the live root, never derived from input images.
void save_custody(const std::filesystem::path& path, const b::Seal& cert) {
    std::ofstream out(path.string() + ".custody");
    for (auto byte : *cert.checkpoint) out << unsigned(byte) << ' ';
    for (auto byte : cert.committed_origins) out << unsigned(byte) << ' ';
    out << cert.admissions.size() << ' ' << cert.direct_origins.size() << '\n';
    for (const auto& a : cert.admissions)
        out << a.entity << ' ' << a.tick << ' ' << a.last << ' ' << a.terminals << ' '
            << a.before << ' ' << a.after << ' ' << a.actor << ' ' << a.request << ' '
            << a.principal << ' ' << a.authority << ' ' << a.provenance << ' ' << a.action << ' ' << a.used << ' ' << a.bytes << ' ' << a.slots << ' ' << a.revisions << ' ' << a.ordinary << ' ' << a.anchors << ' ' << a.crossings << ' ' << a.group_index << ' ' << a.group_count << '\n';
    for (auto id : cert.direct_origins) out << id << ' ';
    check(out.good());
}
std::shared_ptr<const b::Seal> load_custody(const std::filesystem::path& path, const b::Seal& activation) {
    auto cert = std::make_shared<b::Seal>(activation);
    std::ifstream in(path.string() + ".custody");
    cert->checkpoint.emplace();
    for (auto& byte : *cert->checkpoint) { unsigned v{}; in >> v; check(v <= 255); byte = static_cast<std::uint8_t>(v); }
    for (auto& byte : cert->committed_origins) { unsigned v{}; in >> v; check(v <= 255); byte = static_cast<std::uint8_t>(v); }
    std::size_t n{}, d{};
    in >> n >> d; check(n < 100 && d < 100);
    cert->admissions.resize(n);
    cert->direct_origins.resize(d);
    for (auto& a : cert->admissions)
        in >> a.entity >> a.tick >> a.last >> a.terminals >> a.before >> a.after >> a.actor >>
            a.request >> a.principal >> a.authority >> a.provenance >> a.action >> a.used >> a.bytes >> a.slots >> a.revisions >> a.ordinary >> a.anchors >> a.crossings >> a.group_index >> a.group_count;
    for (auto& id : cert->direct_origins) in >> id;
    check(bool(in));
    return cert;
}
// Same-subject saturation, both TIME19 and TIME20. Preserve the queued
// ordinary request, reject its later effect, and restore each prefix.
void same_subject(const Bytes& source, U base_charge, U reserve, const b::Config& settings,
                  const b::CoreVitalPolicy& policy, const std::shared_ptr<Custodian>& authority,
                  const AgendaRequest& probe, const std::filesystem::path& output, std::string prefix) {
    const auto bytes = corerpg::detail::request_size(probe)+36;
    for (bool inactive : {false,true}) {
        auto image = source;
        const auto capacity = base_charge+reserve+bytes+108+(inactive ? bytes+108 : 0);
        patch(image,96,capacity); patch(image,112,1); crc(image);
        Campaign full;
        std::shared_ptr<const b::Seal> cert;
        check(Engine::activate(full,image,settings,{},authority,1,cert,&policy)==ok);
        if (inactive) {
            check(full.schedule(probe)==completed);
            until(full,3);
            check(life(full,helper)==Life::inactive);
        }
        auto future=probe;
        future.key={full.now()+2,AgendaClass::autonomous,full.last_agenda_id()+1};
        if (inactive) {
            auto& op=std::get<AgendaTransfer>(future.payload);
            op.action_kind=702; std::swap(op.source,op.target);
        }
        check(full.schedule(future)==completed);
        check(full.usage().agenda_charge==capacity);
        auto loss=probe;
        loss.key={full.now(),AgendaClass::autonomous,full.last_agenda_id()+1};
        std::get<AgendaTransfer>(loss.payload).action_kind=703;
        const auto committed=Engine::confirm_terminal(full,loss,{});
        check(committed.status==completed);
        check(full.usage().agenda_charge==capacity-108);
        const auto pending=full.serialize_once();
        Campaign replay;
        check(Engine::restore_bonds(replay,pending,settings,custody(full,pending))==ok);
        authority->receipt_access=false;
        check(Engine::confirm_terminal(full,loss,{}).status==authorization_required);
        check(Engine::confirm_terminal(replay,loss,{}).status==authorization_required);
        check(full.serialize_once()==pending && replay.serialize_once()==pending);
        authority->receipt_access=true;
        const auto retry=Engine::confirm_terminal(replay,loss,{});
        check(retry.status==no_change && retry.id==committed.id && retry.receipt==committed.receipt &&
              retry.charged.actions==0 && retry.charged.effects==0 && retry.charged.events==0);
        auto wrong_actor=loss; wrong_actor.actor=learner;
        check(Engine::confirm_terminal(replay,wrong_actor,{}).status==authorization_required);
        check(replay.serialize_once()==pending);
        until(full,loss.key.due+1); until(replay,loss.key.due+1);
        check(life(full,helper)==Life::deceased && full.serialize_once()==replay.serialize_once());
        until(full,future.key.due+1); until(replay,future.key.due+1);
        check(life(full,helper)==Life::deceased && full.serialize_once()==replay.serialize_once());
        const auto final=full.serialize_once();
        const auto* receipt=Engine::inspect(full).timeline.find(future.key.id);
        check(receipt && receipt->receipt.state==TimedState::rejected);
        check(Engine::restore_bonds(replay,final,settings,custody(full,final))==ok);
        if (!output.empty()) {
            const auto name=prefix+(inactive?"_same_inactive":"_same_active");
            save(output/name,final); save_custody(output/name,*custody(full,final));
        }
    }
}
// REV-04: an unconfirmed terminal request has the same priority rule
// as any other unconfirmed vital obligation, without releasing its control.
void terminal_priority(const Bytes& source, U base_charge, U reserve, const b::Config& settings,
                       const b::CoreVitalPolicy& policy, const std::shared_ptr<Custodian>& authority,
                       const AgendaRequest& probe, const std::filesystem::path& output, std::string prefix) {
    const auto bytes = corerpg::detail::request_size(probe)+36;
    for (bool inactive : {false,true}) {
        auto image=source;
        const auto capacity=base_charge+reserve+bytes+(inactive?bytes+108:0);
        patch(image,96,capacity); patch(image,112,1); crc(image);
        Campaign full, replay, negative;
        std::shared_ptr<const b::Seal> cert;
        check(Engine::activate(full,image,settings,{},authority,1,cert,&policy)==ok);
        if (inactive) {
            check(full.schedule(probe)==completed);
            until(full,3);
            check(life(full,helper)==Life::inactive);
        }
        auto future=probe;
        future.key={full.now()+2,AgendaClass::autonomous,full.last_agenda_id()+1};
        std::get<AgendaTransfer>(future.payload).action_kind=703;
        // A pending request on the same tick with a smaller key retains
        // precedence, even before its receipt has been confirmed.
        Campaign same_day;
        const auto prefix_image=full.serialize_once();
        check(Engine::restore_bonds(same_day,prefix_image,settings,custody(full,prefix_image))==ok);
        auto earlier=future; earlier.key.due=full.now();
        check(same_day.schedule(earlier)==completed);
        auto competing=earlier; ++competing.key.id;
        const auto same_day_image=same_day.serialize_once();
        check(Engine::confirm_terminal(same_day,competing,{}).status==authorization_required);
        check(same_day.serialize_once()==same_day_image);
        check(full.schedule(future)==completed);
        check(full.usage().agenda_charge==capacity);
        const auto incoming=full.serialize_once();
        const auto incoming_cert=custody(full,incoming);
        check(Engine::restore_bonds(replay,incoming,settings,incoming_cert)==ok);
        check(Engine::restore_bonds(negative,incoming,settings,incoming_cert)==ok);
        const auto name=prefix+(inactive?"_terminal_inactive":"_terminal_active");
        auto evidence=[&](const std::string& stage, const Campaign& campaign) {
            if (!output.empty()) {
                const auto data=campaign.serialize_once();
                save(output/(name+stage),data);
                save_custody(output/(name+stage),*custody(campaign,data));
            }
        };
        evidence("_queued",full);
        auto loss=future;
        loss.key={full.now(),AgendaClass::autonomous,full.last_agenda_id()+1};
        const auto ledger_before=Engine::inspect(full).ledger.bytes;
        const auto source_bytes=Engine::inspect(full).source_reserve();
        const auto revision=full.revision();
        const auto committed=Engine::confirm_terminal(full,loss,{});
        check(committed.status==completed);
        check(committed.charged.actions==1 && committed.charged.effects==1 && committed.charged.events==1);
        check(full.revision()==revision+1 && full.usage().agenda_charge==capacity);
        check(Engine::inspect(full).ledger.bytes==ledger_before-source_bytes);
        const auto* pending=Engine::inspect(full).timeline.find(future.key.id);
        check(pending && pending->receipt.state==TimedState::pending);
        check(Engine::confirm_terminal(replay,loss,{}).status==completed);
        const auto confirmed=full.serialize_once();
        check(replay.serialize_once()==confirmed);
        check(Engine::restore_bonds(replay,confirmed,settings,custody(full,confirmed))==ok);
        check(Engine::confirm_terminal(replay,loss,{}).status==no_change);
        auto duplicate=loss; ++duplicate.key.id;
        check(Engine::confirm_terminal(replay,duplicate,{}).status==authorization_required);
        check(replay.serialize_once()==confirmed);
        evidence("_direct",full);
        until(full,loss.key.due+1); until(replay,loss.key.due+1);
        check(life(full,helper)==Life::deceased && full.serialize_once()==replay.serialize_once());
        const auto controlled_revision=full.revision();
        check(controlled_revision==revision+2);
        until(full,future.key.due+1); until(replay,future.key.due+1);
        check(full.revision()==controlled_revision && full.serialize_once()==replay.serialize_once());
        const auto* rejected=Engine::inspect(full).timeline.find(future.key.id);
        check(rejected && rejected->receipt.state==TimedState::rejected);
        const auto final=full.serialize_once();
        check(Engine::restore_bonds(replay,final,settings,custody(full,final))==ok);
        check(replay.serialize_once()==final);
        evidence("_final",full);
        // Same-date earlier key must execute first; after authentic
        // confirmation, even before its control, it cannot be displaced.
        until(negative,future.key.due);
        const auto* accepted=Engine::inspect(negative).timeline.find(future.key.id);
        check(accepted && accepted->receipt.state==TimedState::accepted);
        check(life(negative,helper)==(inactive?Life::inactive:Life::active));
        const auto confirmed_ordinary=negative.serialize_once();
        evidence("_ordinary",negative);
        auto late=future;
        ++late.key.id;
        check(Engine::confirm_terminal(negative,late,{}).status==authorization_required);
        check(negative.serialize_once()==confirmed_ordinary);
        check(Engine::restore_bonds(replay,confirmed_ordinary,settings,custody(negative,confirmed_ordinary))==ok);
        check(Engine::confirm_terminal(replay,late,{}).status==authorization_required);
        check(replay.serialize_once()==confirmed_ordinary);
        evidence("_ordinary_after",negative);
        std::cout << "REV-04 " << name << ": PASS (queue=1, exact charge, replay, confirmed negative)\n";
    }
}
void domain_sources(const std::filesystem::path& output, bool focal_only=false) {
    auto p = project_policy();
    auto profile = inventory_profile();
    auto catalog = two_sessions();
    auto authority = std::make_shared<Custodian>();
    const b::CoreVitalPolicy policy{market, 0, 0, {
        {701, 12, 7, 97, 1, "stock", "stock", true, 2},
        {702, 12, 7, 97, 1, "stock", "stock", false, 3},
        {703, 12, 7, 97, 1, "stock", "stock", true, 1}}};
    Bytes manifest(pack.begin(), pack.end());
    const auto binding = policy.binding();
    manifest.insert(manifest.end(), binding.begin(), binding.end());
    b::Config settings{profile, p, catalog, branch, manifest, 0, config().limits};
    std::shared_ptr<const b::Seal> seal;
    Campaign base, old, source, c;
    Migration m{};
    check(seed_inventory(base, p));
    authority->first_new = Engine::inspect(base).world.entity_count() + 1;
    check(old.enable_initiative(base.serialize_once(), profile, p, catalog, branch, m, config().limits) == ok);
    check(source.enable_adaptation(old.serialize_once(), profile, p, catalog, branch, manifest, m, config().limits) == ok);
    check(Engine::activate(c, source.serialize_once(), settings, {}, authority, 1, seal, &policy) == ok);
    const auto start = c.serialize_once();
    if (!output.empty()) save(output / "domain_initial", start);
    const auto reserve = Engine::inspect(c).ledger.bytes;
    auto request = [&](U tick, U action, EntityId subject, bool from) {
        AgendaRequest r;
        r.key = {tick, AgendaClass::autonomous, c.last_agenda_id() + 1};
        r.actor = market;
        r.payload = AgendaTransfer{personal_fixture::campaign, 12, 7, 97, action, {},
            from ? subject : market, from ? market : subject, {}, "stock", "stock", 1};
        return r;
    };
    auto absent = request(2, 701, helper, true);
    terminal_priority(source.serialize_once(),source.usage().agenda_charge,reserve,settings,policy,authority,absent,output,"domain");
    if (focal_only) return;
    auto wrong = absent;
    std::get<AgendaTransfer>(wrong.payload).magnitude = 2;
    check(c.schedule(wrong) == authorization_required);
    check(c.serialize_once() == start);
    auto forged = std::make_shared<const b::Vital>(b::Vital{2, 2, absent.key.id, absent.key.id, {helper.value()}});
    check(Engine::commit(c, {3, AgendaClass::control, 0}, market, forged).status == invalid_request);
    // A direct composite operation must not masquerade as the reserved
    // agenda domain that creates an independently confirmed origin.
    const std::array<typed::EntityTarget, 2> operands{helper, market};
    const std::array<typed::CompositeEffect, 1> move{typed::TransferProperty{helper, personal_fixture::stock,
        market, personal_fixture::stock, 1}};
    check(c.apply({1, personal_fixture::campaign, 777, 12, market, 7, 97, c.revision(), 701,
                   operands, {}, move}).status == typed::StateStatus::read_only);
    check(c.schedule(absent) == completed);
    check(c.schedule(absent) == no_change);
    check(Engine::inspect(c).ledger.bytes == reserve + 108);
    auto conflicting = request(2, 703, helper, true);
    check(c.schedule(conflicting) == authorization_required);
    const auto queued = c.serialize_once();
    if (!output.empty()) save(output / "domain_pending", queued);
    check(!queued.empty() && Engine::restore_bonds(c, queued, settings, custody(c, queued)) == ok);
    until(c, 2);
    const auto prefix = c.serialize_once();
    if (!output.empty()) save(output / "domain_proof", prefix);
    check(life(c, helper) == Life::active && !prefix.empty());
    const auto* proof = Engine::inspect(c).vital_pending();
    check(proof && proof->request.key.id == absent.key.id && proof->receipt.state == TimedState::accepted);
    Campaign recovered;
    check(Engine::restore_bonds(recovered, prefix, settings, custody(c, prefix)) == ok);
    until(c, 3, 1);
    until(recovered, 3);
    check(c.serialize_once() == recovered.serialize_once() && life(c, helper) == Life::inactive);
    check(Engine::inspect(c).ledger.bytes == reserve);
    const auto inactive = c.serialize_once();
    if (!output.empty()) save(output / "domain_absent", inactive);
    check(Engine::restore_bonds(c, inactive, settings, custody(c, inactive)) == ok);
    auto tampered = inactive;
    patch(tampered, tampered.size() - 4 - 108 + 40, 4); // wrong rule ordinal
    crc(tampered);
    check(Engine::restore_bonds(c, tampered, settings, custody(c, inactive)) != ok && c.serialize_once() == inactive);
    tampered = inactive;
    patch(tampered, tampered.size() - 4 - 108 + 56, learner.value()); // wrong serial
    crc(tampered);
    check(Engine::restore_bonds(c, tampered, settings, custody(c, inactive)) != ok && c.serialize_once() == inactive);
    tampered = prefix;
    patch(tampered, tampered.size() - 4 - 165 + 68, 702); // alter canonical origin action
    crc(tampered);
    check(Engine::restore_bonds(c, tampered, settings, custody(c, inactive)) != ok && c.serialize_once() == inactive);
    check(c.schedule(request(4, 701, helper, true)) == authorization_required);
    auto back = request(4, 702, helper, false);
    check(c.schedule(back) == completed);
    until(c, 5);
    check(life(c, helper) == Life::active && Engine::inspect(c).ledger.bytes == reserve);
    if (!output.empty()) save(output / "domain_return", c.serialize_once());
    auto stale = request(6, 701, helper, true);
    std::get<AgendaTransfer>(stale.payload).expected_revision = 0;
    check(c.schedule(stale) == completed);
    until(c, 7);
    check(life(c, helper) == Life::active && Engine::inspect(c).ledger.bytes == reserve);
    const auto rejected = c.serialize_once();
    if (!output.empty()) save(output / "domain_rejected", rejected);
    check(!rejected.empty() && Engine::restore_bonds(c, rejected, settings, custody(c, rejected)) == ok);
    // Dynamic identity gets its terminal reserve before publication.
    const typed::LocalEntity local{1};
    const std::array<typed::EntityTarget, 2> scope{helper, local};
    const std::array props{typed::CompositeProperty{personal_fixture::stock,
        typed::CompositeScalar{personal_fixture::amount(1000)}}};
    const std::array<typed::CompositeEffect, 1> effects{typed::CreateEntity{local, person, Life::active, props}};
    const typed::CompositeTransaction tx{1, personal_fixture::campaign, 103, 12, helper,
        7, 15, c.revision(), 8, scope, {}, effects};
    check(c.apply(tx).status == typed::StateStatus::ok);
    const EntityId newcomer{authority->first_new};
    check(life(c, newcomer) == Life::active && Engine::inspect(c).ledger.bytes == reserve + 108 + Engine::inspect(c).source_reserve());
    if (!output.empty()) save(output / "domain_admitted", c.serialize_once());
    auto death = request(8, 703, newcomer, true);
    check(c.schedule(death) == completed);
    until(c, 9);
    check(life(c, newcomer) == Life::deceased && Engine::inspect(c).ledger.bytes == reserve);
    check(c.schedule(request(10, 702, newcomer, false)) == authorization_required);
    const auto terminal = c.serialize_once();
    check(!terminal.empty() && Engine::restore_bonds(c, terminal, settings, custody(c, terminal)) == ok);
    check(c.serialize_once() == terminal && authority->calls == 0);
    if (!output.empty()) save(output / "domain_terminal", terminal);
    // Exact 0 ordinary bytes after admitting a reversible source, plus
    // one byte below the necessary capacity. Rejected entry is atomic.
    const auto size = corerpg::detail::request_size(absent) + 36;
    for (bool exact : {false, true}) {
        auto image = source.serialize_once();
        patch(image, 96, source.usage().agenda_charge + reserve + size + 108 - !exact);
        crc(image);
        Campaign limited;
        std::shared_ptr<const b::Seal> limited_seal;
        check(Engine::activate(limited, image, settings, {}, authority, 1, limited_seal, &policy) == ok);
        const auto initial = limited.serialize_once();
        check(limited.schedule(absent) == (exact ? completed : limit_exceeded));
        if (!exact) {
            check(limited.serialize_once() == initial);
            continue;
        }
        check(limited.usage().agenda_charge == source.usage().agenda_charge + reserve + size + 108);
        until(limited, 3);
        check(life(limited, helper) == Life::inactive);
        const auto done = limited.serialize_once();
        check(!done.empty() && Engine::restore_bonds(limited, done, settings, custody(limited, done)) == ok);
    }
    same_subject(source.serialize_once(), source.usage().agenda_charge, reserve, settings, policy, authority, absent, output, "domain");
    // A real derived social boundary can survive expiry: at max-1 its
    // no-change evaluation cannot strand authentic terminal sources.
    {
        Campaign full;
        std::shared_ptr<const b::Seal> cert;
        check(Engine::activate(full,source.serialize_once(),settings,modes,authority,1,cert,&policy)==ok);
        until(full,UINT64_MAX-2);
        const auto offered=issue(full,helper.value(), b::Bond{b::Verb::offer,0,ab,1,UINT64_MAX-1});
        check(offered.status==completed);
        until(full,UINT64_MAX-1);
        const auto boundary=Engine::inspect(full).social_boundary();
        check(boundary && boundary->due==full.now() && boundary->priority==AgendaClass::control);
        const auto prefix=full.serialize_once();
        check(Engine::restore_bonds(full,prefix,settings,custody(full,prefix))==ok);
        for (auto subject:{helper,learner,stranger,buyer}) {
            auto loss=absent;
            loss.key={full.now(),AgendaClass::autonomous,full.last_agenda_id()+1};
            auto& op=std::get<AgendaTransfer>(loss.payload);
            op.action_kind=703; op.source=subject;
            check(Engine::confirm_terminal(full,loss,{}).status==completed);
        }
        until(full,UINT64_MAX);
        const auto final=full.serialize_once();
        check(Engine::restore_bonds(full,final,settings,custody(full,final))==ok);
        if (!output.empty()) {
            save(output/"domain_social_last",final);
            save_custody(output/"domain_social_last",*custody(full,final));
        }
    }
    // A rejected source releases its hold. A later member can then use it,
    // and loading must not charge that member before its creation.
    {
        auto image = source.serialize_once();
        // Expected revision adds no encoded bytes in this format.
        patch(image, 96, source.usage().agenda_charge + reserve + size + 108 + Engine::inspect(c).source_reserve());
        crc(image);
        Campaign limited;
        std::shared_ptr<const b::Seal> limited_seal;
        check(Engine::activate(limited, image, settings, {}, authority, 1, limited_seal, &policy) == ok);
        auto cancelled = absent;
        std::get<AgendaTransfer>(cancelled.payload).expected_revision = 0;
        check(limited.schedule(cancelled) == completed);
        until(limited, 3);
        const typed::CompositeTransaction admission{1, personal_fixture::campaign, 103, 12, helper,
            7, 15, limited.revision(), 8, scope, {}, effects};
        check(limited.apply(admission).status == typed::StateStatus::ok);
        const auto saved = limited.serialize_once();
        check(!saved.empty() && Engine::restore_bonds(limited, saved, settings, custody(limited, saved)) == ok);
    }
    // The independently confirmed typed receipt can also be cancelled before
    // execution; its ordinary hold is recovered without a lifecycle fact.
    {
        Campaign cancelled;
        std::shared_ptr<const b::Seal> cert;
        check(Engine::activate(cancelled, source.serialize_once(), settings, {}, authority, 1, cert, &policy) == ok);
        check(cancelled.schedule(absent) == completed);
        AgendaRequest stop;
        stop.key = {1, AgendaClass::control, absent.key.id + 1};
        stop.actor = market;
        stop.payload = AgendaControl{AgendaControlKind::cancel, absent.key.id, 0, 12, 7, 97};
        check(cancelled.schedule(stop) == completed);
        until(cancelled, 3);
        check(life(cancelled, helper) == Life::active && Engine::inspect(cancelled).ledger.bytes == reserve);
        const auto saved = cancelled.serialize_once();
        check(!saved.empty() && Engine::restore_bonds(cancelled, saved, settings, custody(cancelled, saved)) == ok);
    }
    // A temporal terminal proof can supersede an admitted, future
    // reversible source. Both origin families share one lifecycle writer.
    {
        auto mixed = policy;
        mixed.subsystem = vital_clock;
        mixed.threshold = 30;
        Bytes mixed_manifest(pack.begin(), pack.end());
        const auto mixed_binding = mixed.binding();
        mixed_manifest.insert(mixed_manifest.end(), mixed_binding.begin(), mixed_binding.end());
        b::Config mixed_settings{profile, p, catalog, branch, mixed_manifest, 0, config().limits};
        Campaign initial, prev, adapted, live_campaign;
        check(seed_inventory(initial, p));
        check(initial.enroll_temporal(clock(helper), consent) == completed);
        check(prev.enable_initiative(initial.serialize_once(), profile, p, catalog, branch, m, config().limits) == ok);
        check(adapted.enable_adaptation(prev.serialize_once(), profile, p, catalog, branch, mixed_manifest, m, config().limits) == ok);
        std::shared_ptr<const b::Seal> mixed_seal;
        check(Engine::activate(live_campaign, adapted.serialize_once(), mixed_settings, {}, authority, 1, mixed_seal, &mixed) == ok);
        auto future = absent;
        future.key.due = 20;
        check(live_campaign.schedule(future) == completed);
        const auto held = Engine::inspect(live_campaign).ledger.bytes;
        until(live_campaign, 11);
        check(life(live_campaign, helper) == Life::deceased);
        check(Engine::inspect(live_campaign).ledger.bytes == held - 216 - Engine::inspect(live_campaign).source_reserve());
        const auto before_future = live_campaign.serialize_once();
        check(Engine::restore_bonds(live_campaign, before_future, mixed_settings, custody(live_campaign, before_future)) == ok);
        until(live_campaign, 21);
        check(life(live_campaign, helper) == Life::deceased &&
              Engine::inspect(live_campaign).ledger.bytes == held - 216 - Engine::inspect(live_campaign).source_reserve());
        const auto finished = live_campaign.serialize_once();
        check(Engine::restore_bonds(live_campaign, finished, mixed_settings, custody(live_campaign, finished)) == ok);
        if (!output.empty()) { save(output/"domain_mixed",finished); save_custody(output/"domain_mixed",*custody(live_campaign,finished)); }
    }
    std::cout << "Core-owned domain vital sources: PASS\n";
}
Bytes read_image(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    check(in.good());
    return Bytes(std::istreambuf_iterator<char>(in), {});
}
void independent_sources(const std::filesystem::path& output, bool recovery = false, bool focal_only=false) {
    auto p = project_policy();
    p.organization_rules.reset();
    p.production_manifest.clear();
    p.logistics_rules.reset();
    p.autonomy_rules.reset();
    auto profile = inventory_profile();
    corerpg::psych::initiative::Catalog no_initiatives{};
    auto authority = std::make_shared<Custodian>();
    const b::CoreVitalPolicy policy{market, 0, 0, {
        {701, 12, 7, 97, 1, "stock", "stock", true, 2},
        {702, 12, 7, 97, 1, "stock", "stock", false, 3},
        {703, 12, 7, 97, 1, "stock", "stock", true, 1}}};
    Bytes manifest(pack.begin(), pack.end());
    const auto binding = policy.binding();
    manifest.insert(manifest.end(), binding.begin(), binding.end());
    b::Config settings{profile, p, no_initiatives, branch, manifest, 0, config().limits, nullptr, nullptr, true};
    Campaign base, c;
    check(seed_inventory(base, p));
    authority->first_new = Engine::inspect(base).world.entity_count() + 1;
    const auto source = base.serialize_once();
    check(!source.empty() && source[8] == 12 && source[232] == 10);
    std::shared_ptr<const b::Seal> cert;
    check(Engine::activate(c, source, settings, {}, authority, 1, cert, nullptr) != ok);
    check(Engine::activate(c, source, settings, {}, authority, 1, cert, &policy) == ok);
    const auto initial = c.serialize_once();
    check(!initial.empty() && initial[8] == 20 && initial[232] == 12);
    check(c.capture().serialize() == initial);
    if (recovery) {
        // This invocation starts in a fresh process without a previous
        // live Root. The trusted configuration is rebuilt from the same
        // canonical activation source, never from a self-asserted fact.
        check(source == read_image(output / "standalone_source"));
        check(initial == read_image(output / "standalone_initial"));
        for (const auto* name : {"standalone_pending", "standalone_proof"}) {
            Campaign restored;
            check(Engine::restore_bonds(restored, read_image(output / name), settings, load_custody(output / name, *cert)) == ok);
            until(restored, 3);
            check(restored.serialize_once() == read_image(output / "standalone_absent"));
        }
        Campaign restored;
        const auto terminal = read_image(output / "standalone_terminal");
        check(Engine::restore_bonds(restored, terminal, settings, load_custody(output / "standalone_terminal", *cert)) == ok);
        check(restored.serialize_once() == terminal && life(restored, EntityId{authority->first_new}) == Life::deceased);
        check(authority->calls == 0);
        std::cout << "Independent vital recovery in fresh process: PASS\n";
        return;
    }
    AgendaRequest focal_probe;
    focal_probe.key={2,AgendaClass::autonomous,1};
    focal_probe.actor=market;
    focal_probe.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,701,{},helper,market,{},"stock","stock",1};
    terminal_priority(source,base.usage().agenda_charge,Engine::inspect(c).ledger.bytes,settings,policy,authority,focal_probe,output,"standalone");
    if (focal_only) return;
    Campaign wrong_reader;
    check(wrong_reader.restore(initial, profile, p, branch, config().limits) != ok);
    auto wrong_settings = settings;
    wrong_settings.independent_vital = false;
    check(Engine::restore_bonds(c, initial, wrong_settings, cert) != ok);
    auto incomplete = std::make_shared<b::Seal>(*cert);
    incomplete->vital.reset();
    check(Engine::restore_bonds(c, initial, settings, incomplete) != ok);
    auto dupe = manifest;
    dupe.insert(dupe.end(), binding.begin(), binding.end());
    wrong_settings.independent_vital = true;
    wrong_settings.manifest = dupe;
    std::shared_ptr<const b::Seal> invalid_seal;
    check(Engine::activate(wrong_reader, source, wrong_settings, {}, authority, 1, invalid_seal, &policy) != ok);
    check(Engine::restore_bonds(c, initial, wrong_settings, cert) != ok);
    auto bad_save = initial;
    patch(bad_save, 232, 10, 4);
    crc(bad_save);
    check(Engine::restore_bonds(c, bad_save, settings, cert) != ok);
    check(c.serialize_once() == initial);
    if (!output.empty()) {
        save(output / "standalone_source", source);
        save(output / "standalone_initial", initial);
    }
    const auto reserve = Engine::inspect(c).ledger.bytes;
    auto request = [&](U tick, U action, EntityId subject, bool from) {
        AgendaRequest r;
        r.key = {tick, AgendaClass::autonomous, c.last_agenda_id() + 1};
        r.actor = market;
        r.payload = AgendaTransfer{personal_fixture::campaign, 12, 7, 97, action, {},
            from ? subject : market, from ? market : subject, {}, "stock", "stock", 1};
        return r;
    };
    check(c.schedule(request(2, 701, helper, true)) == completed);
    check(Engine::inspect(c).ledger.bytes == reserve + 108);
    const auto pending = c.serialize_once();
    if (!output.empty()) save_custody(output / "standalone_pending", *custody(c, pending));
    check(Engine::restore_bonds(c, pending, settings, custody(c, pending)) == ok);
    until(c, 2);
    const auto proof = c.serialize_once();
    if (!output.empty()) save_custody(output / "standalone_proof", *custody(c, proof));
    Campaign recovered;
    check(Engine::restore_bonds(recovered, proof, settings, custody(c, proof)) == ok);
    until(c, 3);
    until(recovered, 3);
    const auto absent = c.serialize_once();
    check(life(c, helper) == Life::inactive && recovered.serialize_once() == absent);
    check(Engine::inspect(c).ledger.bytes == reserve);
    check(c.schedule(request(4, 702, helper, false)) == completed);
    until(c, 5);
    check(life(c, helper) == Life::active);
    const auto back = c.serialize_once();
    const typed::LocalEntity local{1};
    const std::array<typed::EntityTarget, 2> scope{helper, local};
    const std::array props{typed::CompositeProperty{personal_fixture::stock,
        typed::CompositeScalar{personal_fixture::amount(1000)}}};
    const std::array<typed::CompositeEffect, 1> effects{typed::CreateEntity{local, person, Life::active, props}};
    const typed::CompositeTransaction tx{1, personal_fixture::campaign, 103, 12, helper,
        7, 15, c.revision(), 8, scope, {}, effects};
    check(c.apply(tx).status == typed::StateStatus::ok);
    const EntityId newcomer{authority->first_new};
    check(life(c, newcomer) == Life::active && Engine::inspect(c).ledger.bytes == reserve + 108 + Engine::inspect(c).source_reserve());
    check(c.schedule(request(6, 703, newcomer, true)) == completed);
    until(c, 7);
    check(life(c, newcomer) == Life::deceased);
    const auto terminal = c.serialize_once();
    check(Engine::restore_bonds(recovered, terminal, settings, custody(c, terminal)) == ok);
    check(recovered.serialize_once() == terminal && authority->calls == 0);
    if (!output.empty()) {
        save_custody(output / "standalone_terminal", *custody(c, terminal));
        save(output / "standalone_pending", pending);
        save(output / "standalone_proof", proof);
        save(output / "standalone_absent", absent);
        save(output / "standalone_return", back);
        save(output / "standalone_terminal", terminal);
    }
    // H02 and reversible hold remain identical on the independent port.
    AgendaRequest probe;
    probe.key = {2, AgendaClass::autonomous, 1};
    probe.actor = market;
    probe.payload = AgendaTransfer{personal_fixture::campaign, 12, 7, 97, 701, {},
        helper, market, {}, "stock", "stock", 1};
    const auto bytes = corerpg::detail::request_size(probe) + 36;
    for (bool exact : {false, true}) {
        auto constrained = source;
        patch(constrained, 96, base.usage().agenda_charge + reserve + bytes + 108 - !exact);
        crc(constrained);
        Campaign limited;
        std::shared_ptr<const b::Seal> limited_seal;
        check(Engine::activate(limited, constrained, settings, {}, authority, 1, limited_seal, &policy) == ok);
        const auto before = limited.serialize_once();
        if (exact) {
            check(limited.schedule(probe) == completed);
            until(limited, 3);
            check(life(limited, helper) == Life::inactive);
            const auto limited_image = limited.serialize_once();
            check(Engine::restore_bonds(limited, limited_image, settings, custody(limited, limited_image)) == ok);
        } else {
            check(limited.schedule(probe) == limit_exceeded);
            check(limited.serialize_once() == before);
        }
    }
    {
        auto saturated = source;
        patch(saturated, 96, base.usage().agenda_charge + reserve);
        crc(saturated);
        Campaign full;
        std::shared_ptr<const b::Seal> full_cert;
        check(Engine::activate(full, saturated, settings, {}, authority, 1, full_cert, &policy) == ok);
        const auto initial_full = full.serialize_once();
        check(full.advance(UINT64_MAX, {}).status == limit_exceeded);
        check(full.serialize_once() == initial_full);
        until(full, UINT64_MAX - 1);
        for (auto subject : {helper, learner, stranger, buyer}) {
            AgendaRequest terminal_source;
            terminal_source.key = {full.now(), AgendaClass::autonomous, full.last_agenda_id() + 1};
            terminal_source.actor = market;
            terminal_source.payload = AgendaTransfer{personal_fixture::campaign, 12, 7, 97, 703, {},
                subject, market, {}, "stock", "stock", 1};
            auto rejected = terminal_source;
            std::get<AgendaTransfer>(rejected.payload).expected_revision = 0;
            const auto stable = full.serialize_once();
            check(Engine::confirm_terminal(full, rejected, {}).status != completed && full.serialize_once() == stable);
            check(Engine::confirm_terminal(full, terminal_source, {0,1,1,0}).status == action_limit);
            check(Engine::confirm_terminal(full, terminal_source, {1,0,1,0}).status == effect_limit);
            check(Engine::confirm_terminal(full, terminal_source, {1,1,0,0}).status == event_limit);
            check(full.serialize_once() == stable);
            check(Engine::confirm_terminal(full, terminal_source, {}).status == completed);
            check(Engine::confirm_terminal(full, terminal_source, {}).status == no_change);
            const auto confirmed_source = full.serialize_once();
            authority->receipt_access = false;
            check(Engine::confirm_terminal(full, terminal_source, {}).status == authorization_required);
            auto conflict = terminal_source;
            std::get<AgendaTransfer>(conflict.payload).magnitude = 2;
            check(Engine::confirm_terminal(full, conflict, {}).status == authorization_required);
            check(full.serialize_once() == confirmed_source);
            check(Engine::restore_bonds(full, confirmed_source, settings, full_cert) != ok);
            auto trusted = custody(full, confirmed_source);
            auto broken = std::make_shared<b::Seal>(*trusted);
            broken->committed_origins[0] ^= 1;
            check(Engine::restore_bonds(full, confirmed_source, settings, broken) != ok);
            check(full.serialize_once() == confirmed_source);
            check(Engine::restore_bonds(full, confirmed_source, settings, trusted) == ok);
            check(Engine::confirm_terminal(full, terminal_source, {}).status == authorization_required);
            authority->receipt_access = true;
            check(Engine::confirm_terminal(full, terminal_source, {}).status == no_change);
        }
        until(full, UINT64_MAX);
        for (auto subject : {helper, learner, stranger, buyer})
            check(life(full, subject) == Life::deceased);
        const auto final_image = full.serialize_once();
        if (!output.empty()) {
            save(output / "standalone_last_tick", final_image);
            save_custody(output / "standalone_last_tick", *custody(full, final_image));
        }
        check(Engine::restore_bonds(full, final_image, settings, custody(full, final_image)) == ok);
    }
    {
        // Saturate both independent dimensions: exactly one ordinary queue
        // entry, with precisely its bytes and reversible control hold.
        auto saturated = source;
        const auto capacity = base.usage().agenda_charge + reserve + bytes + 108;
        patch(saturated, 96, capacity);
        patch(saturated, 112, 1);
        crc(saturated);
        Campaign full;
        std::shared_ptr<const b::Seal> full_cert;
        check(Engine::activate(full, saturated, settings, {}, authority, 1, full_cert, &policy) == ok);
        check(full.schedule(probe) == completed);
        check(full.usage().agenda_charge == capacity);
        AgendaRequest loss;
        loss.key = {full.now(), AgendaClass::autonomous, full.last_agenda_id() + 1};
        loss.actor = market;
        loss.payload = AgendaTransfer{personal_fixture::campaign, 12, 7, 97, 703, {},
            learner, market, {}, "stock", "stock", 1};
        check(Engine::confirm_terminal(full, loss, {}).status == completed && full.usage().agenda_charge == capacity);
        auto pending_loss = full.serialize_once();
        if (!output.empty()) {
            save(output / "standalone_saturated_queue", pending_loss);
            save_custody(output / "standalone_saturated_queue", *custody(full, pending_loss));
        }
        Campaign replay;
        check(Engine::restore_bonds(replay, pending_loss, settings, custody(full, pending_loss)) == ok);
        until(full, 1);
        until(replay, 1);
        check(life(full, learner) == Life::deceased && full.serialize_once() == replay.serialize_once());
        until(full, 3);
        check(life(full, helper) == Life::inactive);
        const auto saved = full.serialize_once();
        check(Engine::restore_bonds(full, saved, settings, custody(full, saved)) == ok);
    }
    same_subject(source,base.usage().agenda_charge,reserve,settings,policy,authority,probe,output,"standalone");
    // Same transaction, consecutive commits at the same ordinal, and
    // mixed clocks + reversible control reservation. Exact and minus-one
    // bytes, plus independent revision and slot boundary.
    const auto per=108+Engine::inspect(c).source_reserve();
    const typed::LocalEntity second{2};
    const std::array<typed::EntityTarget,3> multi_scope{helper,local,second};
    const std::array<typed::CompositeEffect,2> multi_effects{
        typed::CreateEntity{local,person,Life::active,props},
        typed::CreateEntity{second,person,Life::active,props}};
    for (bool mixed_case:{false,true}) {
        auto mixed=policy;
        mixed.subsystem=vital_clock; mixed.threshold=30;
        Bytes mixed_manifest(pack.begin(),pack.end());
        const auto mix_binding=mixed.binding();
        mixed_manifest.insert(mixed_manifest.end(),mix_binding.begin(),mix_binding.end());
        auto cfg=settings;
        Campaign mixed_base;
        if (mixed_case) {
            cfg.manifest=mixed_manifest;
            check(seed_inventory(mixed_base,p));
            check(mixed_base.enroll_temporal(clock(learner),consent)==completed);
        }
        for (bool exact:{false,true}) {
            auto image=mixed_case?mixed_base.serialize_once():source;
            patch(image,96,(mixed_case?mixed_base.usage().agenda_charge+bytes+108:base.usage().agenda_charge)+reserve+2*per-!exact);
            crc(image);
            Campaign full;
            std::shared_ptr<const b::Seal> cert2;
            check(Engine::activate(full,image,cfg,{},authority,1,cert2,mixed_case?&mixed:&policy)==ok);
            if (mixed_case) check(full.schedule(probe)==completed);
            const auto before=full.serialize_once();
            const typed::CompositeTransaction tx2{1,personal_fixture::campaign,103,12,helper,
                7,15,full.revision(),8,multi_scope,{},multi_effects};
            check(full.apply(tx2).status==(exact?typed::StateStatus::ok:typed::StateStatus::limit_exceeded));
            if (!exact) { check(full.serialize_once()==before); continue; }
            const auto final=full.serialize_once();
            auto trusted=custody(full,final);
            check(trusted->admissions.size()==2 && trusted->admissions[0].group_count==2 && trusted->admissions[1].group_index==1);
            check(trusted->admissions[0].ordinary==(mixed_case?bytes:0) &&
                  trusted->admissions[0].anchors==U(mixed_case) &&
                  trusted->admissions[0].crossings==(mixed_case?corerpg::detail::crossing_charge:0));
            Campaign fresh;
            check(Engine::restore_bonds(fresh,final,cfg,trusted)==ok);
            for (int mutation:{0,1,2}) {
                auto wrong=std::make_shared<b::Seal>(*trusted);
                if (mutation==0) ++wrong->admissions[1].group_index;
                if (mutation==1) ++wrong->admissions[0].ordinary;
                if (mutation==2) ++wrong->admissions[0].crossings;
                check(Engine::restore_bonds(fresh,final,cfg,wrong)!=ok && fresh.serialize_once()==final);
            }
            if (mixed_case) {
                auto wrong=std::make_shared<b::Seal>(*trusted);
                for(auto& cut:wrong->admissions){cut.used-=cut.crossings;cut.crossings=0;}
                check(Engine::restore_bonds(fresh,final,cfg,wrong)!=ok);
                until(full,11); until(fresh,11);
                check(full.serialize_once()==fresh.serialize_once() && life(full,learner)==Life::deceased);
                const auto done=full.serialize_once();
                check(Engine::restore_bonds(fresh,done,cfg,custody(full,done))==ok);
            }
            if (!output.empty()) {
                const auto name=mixed_case?"standalone_mixed_multi":"standalone_multi";
                save(output/name,final); save_custody(output/name,*trusted);
            }
        }
    }
    {
        Campaign full;
        std::shared_ptr<const b::Seal> cert2;
        check(Engine::activate(full,source,settings,{},authority,1,cert2,&policy)==ok);
        for (U id:{103,104}) {
            const typed::CompositeTransaction one{1,personal_fixture::campaign,id,12,helper,7,15,
                full.revision(),8,scope,{},effects};
            check(full.apply(one).status==typed::StateStatus::ok);
        }
        const auto final=full.serialize_once(); const auto trusted=custody(full,final);
        check(trusted->admissions.size()==2 && trusted->admissions[0].terminals==trusted->admissions[1].terminals);
        check(trusted->admissions[0].after==trusted->admissions[1].before);
        Campaign fresh;
        check(Engine::restore_bonds(fresh,final,settings,trusted)==ok);
        if (!output.empty()) {save(output/"standalone_two_commits",final);save_custody(output/"standalone_two_commits",*trusted);}
    }
    for (bool exact:{false,true}) {
        auto image=source;
        const auto target=UINT64_MAX-8-4-2+!exact;
        patch(image,224+24,target);
        U size{};for(unsigned i=0;i<8;++i)size|=U(image[24+i])<<(8*i);
        patch(image,224+size-4,corerpg::detail::save_checksum(std::span{image}.subspan(224,size-4)),4);crc(image);
        Campaign full;std::shared_ptr<const b::Seal> cert2;
        check(Engine::activate(full,image,settings,{},authority,1,cert2,&policy)==ok);
        const auto before=full.serialize_once();
        const typed::CompositeTransaction multi{1,personal_fixture::campaign,103,12,helper,7,15,full.revision(),8,multi_scope,{},multi_effects};
        check(full.apply(multi).status==(exact?typed::StateStatus::ok:typed::StateStatus::limit_exceeded));
        if(!exact){check(full.serialize_once()==before);continue;}
        check(full.revision()==UINT64_MAX-12);
        const auto final=full.serialize_once();Campaign fresh;const auto trusted=custody(full,final);
        check(Engine::restore_bonds(fresh,final,settings,trusted)==ok);
        const auto& root=Engine::inspect(full);
        const auto slots=config().entry_bytes/(corerpg::detail::i6::min_record_bytes+36);
        check(root.fits_bonds(root.ledger,0,slots-root.ledger.slots,full.revision()));
        check(!root.fits_bonds(root.ledger,0,slots-root.ledger.slots+1,full.revision()));
        if(!output.empty()){save(output/"standalone_revision_multi",final);save_custody(output/"standalone_revision_multi",*trusted);}
    }
    // An ordinary crossing later in priority at the last useful instant.
    {
        Campaign late_base,full;
        check(seed_inventory(late_base,p)); until(late_base,UINT64_MAX-2);
        auto generic=clock(helper);generic.identity.subsystem=vital_clock+1;
        generic.rule.rate=1;generic.rule.thresholds[0]=1;
        check(late_base.enroll_temporal(generic,consent)==completed);
        std::shared_ptr<const b::Seal> cert2;
        check(Engine::activate(full,late_base.serialize_once(),settings,{},authority,1,cert2,&policy)==ok);
        check(full.advance(UINT64_MAX-1,{}).status==limit_exceeded && full.now()==UINT64_MAX-1);
        const auto prefix=full.serialize_once();check(!prefix.empty());
        if(!output.empty()){save(output/"standalone_last_prefix",prefix);save_custody(output/"standalone_last_prefix",*custody(full,prefix));}
        check(Engine::restore_bonds(full,prefix,settings,custody(full,prefix))==ok);
        for(auto subject:{helper,learner,stranger,buyer}){
            auto loss=probe;loss.key={full.now(),AgendaClass::autonomous,full.last_agenda_id()+1};
            auto& op=std::get<AgendaTransfer>(loss.payload);op.action_kind=703;op.source=subject;
            check(Engine::confirm_terminal(full,loss,{}).status==completed);
        }
        until(full,UINT64_MAX);check(life(full,helper)==Life::deceased);
        const auto final=full.serialize_once();check(Engine::restore_bonds(full,final,settings,custody(full,final))==ok);
        if(!output.empty()){save(output/"standalone_last_crossing",final);save_custody(output/"standalone_last_crossing",*custody(full,final));}
    }
    // V1 clocks use the same standalone carrier and bypass initiative.
    Bytes clocks(pack.begin(), pack.end());
    const auto v1 = vital.binding();
    clocks.insert(clocks.end(), v1.begin(), v1.end());
    b::Config clock_cfg{profile, p, no_initiatives, branch, clocks, 0, config().limits, nullptr, nullptr, true};
    for (auto actor : {helper, learner, stranger, buyer})
        check(base.enroll_temporal(clock(actor), consent) == completed);
    Campaign timed;
    std::shared_ptr<const b::Seal> clock_cert;
    check(Engine::activate(timed, base.serialize_once(), clock_cfg, {}, authority, 1, clock_cert, &vital) == ok);
    until(timed, 11);
    check(life(timed, helper) == Life::deceased && life(timed, learner) == Life::deceased);
    const auto timed_image = timed.serialize_once();
    check(Engine::restore_bonds(timed, timed_image, clock_cfg, clock_cert) == ok);
    if (!output.empty()) save(output / "standalone_clock", timed_image);
    std::cout << "Independent Core-owned vital carrier: PASS\n";
}
// P01.5 fixture family: real native domain origin in the integrated
// carrier, crossing the H1 boundary with actual dependent permissions.
// The custodian supplies membership/authorization, never a vital fact.
void p015_integrated(const std::filesystem::path& output) {
    auto p=project_policy();
    auto profile=inventory_profile();
    auto catalog=two_sessions();
    auto authority=std::make_shared<Custodian>();
    authority->dependent_registry=true;
    const b::CoreVitalPolicy policy{market,0,0,{
        {701,12,7,97,1,"stock","stock",true,2},
        {702,12,7,97,1,"stock","stock",false,3},
        {703,12,7,97,1,"stock","stock",true,1}}};
    Bytes manifest(pack.begin(),pack.end());
    const auto binding=policy.binding();
    manifest.insert(manifest.end(),binding.begin(),binding.end());
    b::Config settings{profile,p,catalog,branch,manifest,0,config().limits};
    Campaign base,old,source;
    Migration m{};
    check(seed_inventory(base,p));
    authority->first_new=Engine::inspect(base).world.entity_count()+1;
    check(old.enable_initiative(base.serialize_once(),profile,p,catalog,branch,m,config().limits)==ok);
    check(source.enable_adaptation(old.serialize_once(),profile,p,catalog,branch,manifest,m,config().limits)==ok);
    for(auto actor:{learner,helper,stranger}) queue(source,1,buyer,{Op::affiliate,market,actor,{},0,0,1});
    until(source,1);
    const std::array<typed::EntityTarget,2> pair{helper,learner};
    const std::array<typed::CompositeEffect,2> edges{
        typed::ChangeRelation{helper,RelationKind{51},learner,typed::StructuralChange::add},
        typed::ChangeRelation{learner,RelationKind{51},helper,typed::StructuralChange::add}};
    check(source.apply({1,personal_fixture::campaign,103,12,learner,7,15,
        source.revision(),8,pair,{},edges}).status==typed::StateStatus::ok);
    const auto activation=source.serialize_once();
    for(bool inactive:{false,true}) {
        Campaign c,replay;
        std::shared_ptr<const b::Seal> seal;
        check(Engine::activate(c,activation,settings,modes,authority,1,seal,&policy)==ok);
        const auto name=std::string("p015_h1_")+(inactive?"inactive":"active");
        auto evidence=[&](const std::string& stage) {
            const auto data=c.serialize_once();
            const auto saved=custody(c,data);
            if(!output.empty()) {
                save(output/(name+stage),data);
                save_custody(output/(name+stage),*saved);
            }
            return data;
        };
        const auto notice=issue(c,1,Bond{Verb::notice,4,ab,0,0,0,0,7});
        check(notice.status==completed);
        const auto claim=issue(c,2,Act{Op::declare_relationship,market,helper,{},0,0,1},0,notice.id);
        check(claim.status==completed);
        check(issue(c,1,Act{Op::consent,market,{}, {},claim.id,0,1}).status==completed);
        const auto grant=queue(c,2,buyer,{Op::delegate,market,stranger,{},0,0,16,{2,50}});
        const auto future=queue(c,10,buyer,{Op::register_relationship,market,{}, {},claim.id});
        until(c,2);
        const b::Key affected_pair{1,helper.value(),stranger.value()};
        const b::Key independent_pair{1,std::min(stranger.value(),buyer.value()),std::max(stranger.value(),buyer.value())};
        const auto affected=issue(c,helper.value(),Bond{Verb::offer,0,affected_pair,1,50});
        const auto independent=issue(c,stranger.value(),Bond{Verb::offer,0,independent_pair,1,50});
        check(affected.status==completed && independent.status==completed);
        const auto vote_a=issue(c,helper.value(),Bond{Verb::yes,0,affected_pair,0,0,0,affected.id});
        const auto vote_b=issue(c,stranger.value(),Bond{Verb::yes,0,affected_pair,0,0,0,affected.id});
        check(vote_a.status==completed && vote_b.status==completed);
        // Both a valid-but-hidden grant and an unknown grant are denied to
        // outsiders. This is a narrow receipt/view check, not full C08.
        auto visible=[&](const Campaign& a, EntityId viewer, U token) {
            return Engine::inspect(a).page(viewer,b::Plane::registry,market,token,1).has_value();
        };
        auto connected=[&](const Campaign& a) {
            const auto& r=Engine::inspect(a);
            return r.ledger.live.get(ab) &&
                   r.world.has_relation({helper,RelationKind{51},learner}) &&
                   r.world.has_relation({learner,RelationKind{51},helper});
        };
        check(visible(c,stranger,grant) && !visible(c,outsider,grant) &&
              !visible(c,outsider,UINT64_MAX) && connected(c));
        const auto reserve=Engine::inspect(c).ledger.bytes;
        // Four members with 108 B terminal + 165 B source, inherited
        // interval 140, removable confirmation 129, two open offers 149.
        check(reserve==4*(108+165)+140+129+2*149);
        const auto initial=evidence("_initial");
        auto request=[&](U tick,U action,bool from) {
            AgendaRequest r;
            r.key={tick,AgendaClass::autonomous,c.last_agenda_id()+1};
            r.actor=market;
            r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,action,{},
                from?helper:market,from?market:helper,{},"stock","stock",1};
            return r;
        };
        auto away=request(3,701,true);
        check(c.schedule(away)==completed);
        until(c,4);
        check(life(c,helper)==Life::inactive && connected(c) && !visible(c,stranger,grant));
        check(!visible(c,outsider,grant) && !visible(c,outsider,UINT64_MAX));
        check(Engine::inspect(c).ledger.bytes==reserve);
        check(Engine::inspect(c).ledger.offers.get(affected.id) && Engine::inspect(c).ledger.offers.get(independent.id));
        const auto absent=evidence("_absent");
        check(Engine::restore_bonds(c,absent,settings,custody(c,absent))==ok);
        if(!inactive) {
            check(c.schedule(request(5,702,false))==completed);
            until(c,6);
            check(life(c,helper)==Life::active && connected(c) && visible(c,stranger,grant));
            check(Engine::inspect(c).ledger.bytes==reserve);
            evidence("_returned");
        }
        check(c.schedule(request(7,703,true))==completed);
        until(c,7);
        const auto origin=c.last_agenda_id();
        const auto proof=evidence("_proof");
        check(life(c,helper)==(inactive?Life::inactive:Life::active) && connected(c));
        const auto stopped=c.advance(8,{64,0,64,64});
        check(stopped.status==effect_limit && stopped.more);
        check(life(c,helper)==(inactive?Life::inactive:Life::active) && connected(c));
        check(Engine::inspect(c).ledger.bytes==reserve);
        const auto pause=evidence("_pause");
        check(Engine::restore_bonds(replay,pause,settings,custody(c,pause))==ok);
        until(c,8,1); until(replay,8);
        check(c.serialize_once()==replay.serialize_once() && life(c,helper)==Life::deceased);
        check(!connected(c) && !visible(c,stranger,grant) && !visible(c,outsider,grant) &&
              !visible(c,outsider,UINT64_MAX));
        const auto& root=Engine::inspect(c);
        check(!root.ledger.live.get(ab) && !root.world.has_relation({helper,RelationKind{51},learner}) &&
              !root.world.has_relation({learner,RelationKind{51},helper}));
        check(!root.ledger.claims.get(claim.id) && root.ledger.invalid.get(grant));
        check(!root.ledger.offers.get(affected.id) && root.ledger.offers.get(independent.id));
        check(root.ledger.bytes==reserve-(108+165+140+129+149));
        const auto* pending=root.timeline.find(future);
        check(pending && pending->receipt.state==TimedState::pending);
        const auto terminal=evidence("_terminal");
        check(issue(c,stranger.value(),Bond{Verb::open,0,affected_pair,0,0,0,
              affected.id,vote_a.id,vote_b.id}).status==invalid_request);
        check(issue(c,learner.value(),Act{Op::consent,market,{}, {},claim.id,0,2}).status==invalid_request);
        check(c.serialize_once()==terminal);
        // Test a CRC-correct semantic mutation both with real custody and
        // with only the checkpoint hash hypothetically refreshed. The latter
        // is adversarial test data, never a production custody operation.
        auto tampered=terminal;
        const auto pos=tampered.size()-4-108;
        check(tampered.at(pos+25)==13);
        patch(tampered,pos+40,2); crc(tampered);
        auto trusted=custody(c,terminal);
        check(Engine::restore_bonds(replay,tampered,settings,trusted)!=ok && replay.serialize_once()==terminal);
        auto wrong=std::make_shared<b::Seal>(*trusted);
        wrong->checkpoint=HistoryPersistence::hash(tampered);
        check(Engine::restore_bonds(replay,tampered,settings,wrong)!=ok && replay.serialize_once()==terminal);
        if(!output.empty()) save(output/(name+"_bad_rule"),tampered);
        until(c,10); until(replay,10,1);
        check(c.serialize_once()==replay.serialize_once());
        const auto* rejected=Engine::inspect(c).timeline.find(future);
        check(rejected && rejected->receipt.state==TimedState::rejected &&
              rejected->receipt.rejection==ActionRejection::precondition_failed);
        check(!c.registration(buyer,future));
        const auto final=evidence("_final");
        check(Engine::restore_bonds(replay,final,settings,custody(c,final))==ok);
        check(replay.serialize_once()==final && authority->calls==0);
        std::cout << name << ": PASS (origin " << origin << ", queued " << future
                  << ", grant " << grant << ", claim " << claim.id << ")\n";
    }
}
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc == 3 && std::string_view(argv[1]) == "--p01-5") {
            std::filesystem::create_directories(argv[2]);
            p015_integrated(argv[2]);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--rev04") {
            std::filesystem::create_directories(argv[2]);
            domain_sources(argv[2],true);
            independent_sources(argv[2],false,true);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--recover-independent") {
            independent_sources(argv[2], true);
            return 0;
        }
        const std::filesystem::path output = argc == 2 ? argv[1] : "";
        if (!output.empty())
            std::filesystem::create_directories(output);
        run(true, false, {});
        run(false, false, {});
        run(false, true, output);
        domain_sources(output);
        independent_sources(output);
        p015_integrated(output);
        std::cout << "Core-owned terminal temporal source: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
