// Product source exercises the existing temporal engine. The test custodian
// deliberately accepts every externally supplied vital fact: it must never
// be consulted for proof in this opt-in profile.
#include "fixtures/bonds.hpp"
#include "initiative_agenda.hpp"
#include "persistence_internal.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>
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
    auto wrong = vital;
    ++wrong.threshold;
    check(Engine::activate(c, original, settings, active_modes, authority, 1, seal, &wrong) != ok);
    authority->missing_member = true;
    check(Engine::activate(c, original, settings, active_modes, authority, 1, seal, &vital) != ok);
    authority->missing_member = false;
    check(Engine::activate(c, original, settings, active_modes, authority, 1, seal, &vital) == ok);
    check(seal && seal->vital == vital && seal->vital_anchors.size() == 4);
    const auto initial = c.serialize_once();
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
} // namespace
int main(int argc, char** argv) {
    try {
        const std::filesystem::path output = argc == 2 ? argv[1] : "";
        if (!output.empty())
            std::filesystem::create_directories(output);
        run(true, false, {});
        run(false, false, {});
        run(false, true, output);
        std::cout << "Core-owned terminal temporal source: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
