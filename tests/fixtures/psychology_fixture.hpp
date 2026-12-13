#pragma once
#include "procedural_admission_fixture.hpp"
#include <charconv>
#include <corerpg/history.hpp>
#include <corerpg/psychology.hpp>
#include <fstream>
#include <stdexcept>

namespace personal_fixture {
using namespace corerpg;
using namespace corerpg::psych;
using U = std::uint64_t;
inline constexpr EntityId donor{1}, recipient{(1ULL << 40) + 7};
inline constexpr Lineage branch{9};
inline constexpr typed::PropertyId stock{"stock"};
inline constexpr typed::UnitId units{"unit"};
inline constexpr typed::TypeId person{"person"};
inline constexpr typed::CampaignId campaign{1};
inline typed::ScalarValue amount(U n) { return typed::UnsignedValue{typed::UnsignedInteger{n}, units}; }
inline typed::Profile schema(bool procedural = false) {
    using namespace corerpg::typed;
    const std::array props{
        PropertySpec{stock, ScalarSpec{UnsignedSpec{UnsignedInteger{0U}, UnsignedInteger{UINT64_MAX}, units}},
                     Presence::required, Mutability::effect_mutable}};
    const std::array types{TypeSpec{person, props}};
    auto registry = SchemaRegistry::build({NamespaceId{"test.pack"}, 1, types, {}});
    typed::Profile profile{campaign, *registry.registry, 8, 1, nullptr, admission_fixture::domain};
    profile.dependency_projection = DependencyProjection{1, {}, true};
    if (procedural) {
        admission_fixture::Fixture f;
        const std::array recipes{RecipeDescriptor{f.person_recipe, {}}};
        profile.admission = AdmissionProfile{CapabilityManifest::build(1, {}).manifest,
                                             RecipeManifest::build(f.publication, recipes).manifest, 7, 1,
                                             admission_fixture::authority};
    }
    return profile;
}
inline const AgendaTransfer *transfer(const AgendaRequest &r) noexcept {
    if (auto step = std::get_if<AgendaCommitmentStep>(&r.payload))
        return step->effect();
    return std::get_if<AgendaTransfer>(&r.payload);
}
inline bool authorize(const WorldState &, const AgendaRequest &r, const AgendaRecord *) noexcept {
    auto t = transfer(r);
    return !t || (t->principal == 12 && t->authority == 7 && t->provenance == 15 && t->debit == "stock" &&
                  t->credit == "stock");
}
inline std::optional<Selection> select(const AgendaRequest &r, EntityId id) noexcept {
    // Independent participants in a distribution of produce or a book loan.
    const auto *t = transfer(r);
    if (!t || (id != t->target && id != t->source) || t->principal != 12 || t->authority != 7 ||
        t->provenance != 15 || t->debit != "stock" || t->credit != "stock")
        return {};
    return Selection{{1}, t->action_kind == 1, true};
}
inline bool propose(const Input &in, Proposal &q) noexcept {
    const auto *t = transfer(in.terminal.request);
    if (t->action_kind == 1) {
        q.enrollment = true;
        for (std::uint16_t i = 1; i <= 9; ++i)
            q.values[q.count++] = {{i}, i == 1 ? 0 : i};
        q.interests[q.scores++] = {{1}, -8};
        q.interests[q.scores++] = {{2}, 0};
        if (in.origin) {
            auto trait = in.derive("identity/curiosity");
            auto aptitude = in.derive("identity/focus");
            auto preference = in.derive("identity/preference");
            auto interest = in.derive("identity/interest");
            if (!trait || !aptitude || !preference || !interest)
                return false;
            q.values[0].amount = static_cast<int>(*trait % 801) - 400;
            q.values[4].amount = static_cast<int>(*aptitude % 1001);
            q.values[6].amount = static_cast<int>(*preference % 2001) - 1000;
            q.interests[0].amount = static_cast<int>(*interest % 2001) - 1000;
            q.values[5].amount = std::max<std::int64_t>(0, q.values[0].amount);
        }
    } else {
        q.values[q.count++] = {{1}, 3};
        q.values[q.count++] = {{8}, 12};
        q.values[q.count++] = {{10}, 20};
        q.interests[q.scores++] = {{1}, -6};
    }
    return true;
}
inline bool loan(const Input &in, Proposal &q) noexcept {
    if (transfer(in.terminal.request)->action_kind == 1) {
        if (!propose(in, q))
            return false;
        q.interests[0].amount = 32;
    } else {
        q.values[q.count++] = {{7}, 4};
        q.interests[q.scores++] = {{3}, 15};
    }
    return true;
}
inline std::string dim(unsigned i) {
    return std::string{"test.pack:d"} + (i < 10 ? "0" : "") + std::to_string(i);
}
inline Policy policy(bool books = false) {
    Profile profile{books ? "test.pack:reader" : "test.pack:grower",
                    1,
                    "person",
                    {},
                    books
                        ? std::vector<std::string>{"test.pack:atlas", "test.pack:poetry", "test.pack:science"}
                        : std::vector<std::string>{"test.pack:fruit", "test.pack:grain", "test.pack:herbs"}};
    for (unsigned i = 1; i <= 11; ++i) {
        auto storage = i == 10                      ? Storage::interval
                       : i >= 8                     ? Storage::current
                       : i == 1 || i == 6 || i == 7 ? Storage::acquired
                                                    : Storage::fixed;
        profile.dimensions.push_back({dim(i), static_cast<Family>(std::min(i, 10U)), storage,
                                      "test.pack:points", static_cast<std::uint8_t>(i % 4), -1000, 1000,
                                      i == 1, i == 10 ? 7U : 0U});
    }
    const std::string catalog = books ? "library" : "market", rules = books ? "loan" : "harvest";
    return {{{catalog.begin(), catalog.end()},
             "test.pack:policy",
             1,
             {rules.begin(), rules.end()},
             {1, 2},
             {profile}},
            authorize,
            select,
            [](const WorldState &, const AgendaRecord &, EntityId) noexcept { return Permission::allow; },
            books ? loan : propose,
            [](const WorldState &, EntityId principal, EntityId owner, Purpose purpose) noexcept {
                return purpose == Purpose::inspection ? principal == donor : principal == owner;
            }};
}
inline AgendaRequest gift(U id, U tick, U kind = 1, EntityId target = recipient, bool both = true) {
    AgendaRequest r;
    r.key = {tick, AgendaClass::autonomous, id};
    r.actor = donor;
    r.payload = AgendaTransfer{campaign, 12, 7, 15, kind, {}, donor, target, {}, "stock", "stock", 1};
    auto &life = r.lifecycle.emplace();
    life.expires_at = 40;
    if (both)
        life.recipients.push_back(donor);
    life.recipients.push_back(target);
    if (id == 2 && kind == 2)
        r.causes.push_back({1, CauseKind::requires_success});
    return r;
}
inline Bytes golden(std::string name, std::string folder = "psychology") {
    std::string dir = std::string{CORERPG_SOURCE_DIR} + "/tests/fixtures/" + folder + "/";
    std::ifstream input(dir + name + ".hex");
    Bytes out(0);
    std::string text;
    while (input >> text)
        for (std::size_t i = 0; i < text.size(); i += 2)
            out.push_back(static_cast<std::uint8_t>(std::stoul(text.substr(i, 2), nullptr, 16)));
    std::ifstream hashes(dir + "sha256.txt");
    std::size_t length;
    std::string file, digest;
    while (hashes >> digest >> length >> file)
        if (file == name) {
            if (out.size() != length)
                break;
            std::string actual;
            for (auto byte : HistoryPersistence::hash(out)) {
                constexpr auto hex = "0123456789abcdef";
                actual += hex[byte / 16];
                actual += hex[byte % 16];
            }
            if (actual == digest)
                return out;
        }
    throw std::runtime_error("Golden mismatch " + name);
}
inline Bytes save(const Campaign &c) { return c.capture().serialize(); }
} // namespace personal_fixture
