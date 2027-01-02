#pragma once
#include "bond_wire.hpp"
#include "development_internal.hpp"
#include "personal_index.hpp"
#include <corerpg/history.hpp>
#include <corerpg/psychology.hpp>
#include <set>

namespace corerpg::psych::detail {
namespace bonds {
using namespace corerpg::detail::i7;
using Life = typed::Lifecycle;
struct Mode {
    RelationKind kind;
    std::uint32_t version{};
    U action{};
    std::uint32_t terms{};
    bool operator==(const Mode&) const = default;
};
// The custodian binds a single immutable pack and source to the lineage.
// No default permissive source. Historical attestations concern the exact
// key and actors. A service credential is never a disclosure credential.
struct Authority {
    // Pack opt-in to a distinct personal reconsideration after a learned
    // incident. Never infer a decision to leave from a failed hard gate.
    virtual bool reconsider(EntityId, EntityId, const autonomy::Candidate&) const noexcept {
        return false;
    }
    // A grant can depend on one exact interval. The immutable pack rule
    // identifies its key, never the caller or an untrusted grant payload.
    virtual std::optional<Key> dependency(EntityId, const organization::Act&) const noexcept {
        return {};
    }
    // Current permission to consult a committed vital receipt, not permission
    // to repeat its material effect. Default denies disclosure.
    virtual bool read_vital_receipt(Lineage, const AgendaRequest&) const noexcept { return false; }
    // Separate grants: approval of admission is not disclosure or a rate edit.
    virtual bool admit_development(Lineage, const development::Admission&) const noexcept { return false; }
    virtual bool read_development(Lineage, EntityId, EntityId) const noexcept { return false; }
    virtual bool change_development(Lineage, const AgendaRequest&) const noexcept { return false; }
    virtual ~Authority() = default;
    virtual bool available(Lineage) const noexcept = 0;
    virtual bool member(EntityId, typed::TypeId) const noexcept = 0;
    virtual bool permits(Lineage, AgendaKey, EntityId, const Bond&,
                         bool historical) const noexcept = 0;
    // Check the pack's historical I3 policy in its original context.
    // The final world is not a substitute for the state at execution.
    virtual bool organization_allowed(Lineage, const AgendaRequest&,
                                      bool historical) const noexcept = 0;
    virtual bool verifies(Lineage, AgendaKey, EntityId, const Vital&,
                          bool historical) const noexcept = 0;
};
// Exact pack-bound domain transaction to lifecycle consequence. The operation
// must first execute successfully through Core's ordinary typed transaction.
struct VitalRule {
    U action{}, principal{}, authority{}, provenance{}, magnitude{};
    std::string debit, credit;
    bool subject_source{};
    std::uint8_t cause{};
    bool operator==(const VitalRule&) const = default;
};
struct VitalOrigin {
    U ordinal{};
    EntityId subject;
    std::uint8_t cause{};
    Life target() const noexcept {
        return cause == 1 ? Life::deceased : cause == 2 ? Life::inactive : Life::active;
    }
};
struct VitalOperation {
    U id{};
    std::uint8_t cause{};
};
// Opt-in sources, separate from the historical pack fixture.
struct CoreVitalPolicy {
    EntityId service;
    std::uint32_t subsystem{};
    std::int64_t threshold{};
    std::vector<VitalRule> rules;
    bool operator==(const CoreVitalPolicy&) const = default;
    Bytes binding() const;
};
bool supports_member(const CoreVitalPolicy&, const typed::detail::State&, EntityId) noexcept;
struct Config {
    const typed::Profile& profile;
    const Policy& policy;
    const initiative::Catalog& initiatives;
    Lineage lineage;
    std::span<const std::uint8_t> manifest;
    U adaptation_cut;
    PersistenceLimits limits;
    const typed::AdmissionCatalog* publication{};
    const ContentCatalog* catalog{};
    bool independent_vital{};
};
// These records are produced at the actual successful publication boundary, not
// inferred from the first historical reference to an entity.
struct AdmissionCut {
    U entity{}, tick{}, last{}, terminals{}, before{}, after{}, actor{}, request{},
      principal{}, authority{}, provenance{}, action{}, used{}, bytes{}, slots{}, revisions{},
      ordinary{}, anchors{}, crossings{}, group_index{}, group_count{}, development{};
};
struct Seal {
    std::shared_ptr<const Authority> authority;
    std::optional<CoreVitalPolicy> vital;
    bool independent_vital{};
    Bytes vital_manifest;
    // Exact trusted initial anchor definitions and slots. Only sides may
    // change by executing the independently verified temporal crossing.
    std::vector<std::pair<std::uint32_t, TemporalAnchor>> vital_anchors;
    std::vector<Mode> modes = std::vector<Mode>(0);
    std::vector<Key> inherited = std::vector<Key>(0);
    std::vector<std::pair<U, Life>> members = std::vector<std::pair<U, Life>>(0);
    Bytes annex = Bytes(0);
    Migration migration;
    Lineage lineage;
    U tick{}, revision{}, terminals{}, entities{}, generation{};
    std::set<U> pending;
    HistoryHash prefix{}, descriptor{};
    // V2 recovery requires independent trusted custody of this immutable
    // checkpoint. It is not parsed from the untrusted campaign archive.
    std::optional<HistoryHash> checkpoint;
    std::optional<HistoryHash> development_checkpoint, development_admission;
    HistoryHash committed_origins{};
    std::vector<AdmissionCut> admissions = std::vector<AdmissionCut>(0);
    std::vector<U> direct_origins = std::vector<U>(0);
    std::uint16_t ordinal(RelationKind) const noexcept;
};
struct Offer {
    Key key;
    U actor{}, end{}, low{}, high{};
};
struct Document {
    Key key;
    U interval{}, confirmation{}, scope{};
    bool proven{};
};
struct Permission {
    Key key;
    U interval{}, end{}, grantee{};
};
enum class Plane { shared, registry };
struct Item {
    EntityId first, second;
    std::uint16_t mode{};
    std::uint8_t operation{}, reason{};
    std::optional<U> effective;
    U delivered{};
    bool operator==(const Item&) const = default;
};
struct Channel {
    Index<U, Item> items;
    U count{};
};
class Cursor {
    friend struct corerpg::psych::detail::Root;
    std::weak_ptr<const int> session;
    EntityId actor, scope;
    Plane plane{};
    U grant{}, after{}, count{};
};
struct Page {
    std::array<Item, 32> rows{};
    std::size_t count{};
    std::optional<Cursor> next;
};
struct Changes {
    std::vector<Key> removed = std::vector<Key>(0);
    std::optional<Key> added;
    U effects{}, events{}, tick{};
};
struct Ledger {
    Index<U, Life> lives;
    Index<Key, U> live, previous;
    Index<std::pair<Key, U>, U> ends;
    Index<U, Offer> offers;
    Index<std::pair<Key, U>, bool> proposals;
    Index<std::pair<U, U>, bool> expiry;
    Index<std::pair<U, Key>, bool> intervals;
    Index<std::pair<U, U>, bool> invitations, declarations;
    Index<U, Document> claims, seats;
    Index<U, U> sources;
    Index<U, VitalOperation> vital_operations;
    Index<U, U> source_reserves;
    void reserve_source(U id, U amount);
    void spend_source(U id);
    void start_vital(U subject, U id, std::uint8_t cause);
    void finish_vital(U subject, U id = 0);
    Index<std::pair<Plane, U>, Channel> channels;
    Index<U, Permission> permissions;
    Index<std::pair<Key, U>, bool> dependents;
    Index<U, bool> invalid;
    // Filter a capability in the requesting principal's own directory,
    // before probing a global ID or any document index.
    Index<U, Index<U, bool>> access;
    bool owns(U actor, U grant) const noexcept {
        const auto* ids = access.get(actor);
        return ids && ids->get(grant);
    }
    void expose(U actor, U grant, bool add);
    void record(Plane, U, Item);
    Index<std::tuple<Key, U, U, U, U>, bool> notices;
    Index<std::pair<U, U>, bool> corrections;
    U bytes{}, slots{}, revisions{};
    void reserve(U amount, U delta = 0) {
        bytes += amount;
        ++slots;
        revisions += delta;
    }
    void release(U amount, U delta = 0) {
        bytes -= amount;
        --slots;
        revisions -= delta;
    }
    void expire(U);
    void drop(U);
    void insert(Key, U);
    void close(Key, U, Changes&);
    bool capable(U) const noexcept;
    void vote(const Timeline&, const Seal&, const AgendaRequest&, const Bond&, Changes&);
    void transition(const AgendaRequest&, const Vital&, Changes&);
};
// Private reservation held only by a serialized dispatcher, never captured.
// Changing the prefix discards the reservation before any work can commit.
struct Prepared {
    AgendaRequest request;
    Ledger ledger;
    Changes changes;
};
struct Preparation {
    std::weak_ptr<const int> session;
    U last{}, tick{}, revision{}, request{}, effects{}, events{};
    bool started{};
    std::shared_ptr<const Prepared> held;
    Preparation() = default;
    Preparation(const Preparation&) = delete;
    Preparation& operator=(const Preparation&) = delete;
    Preparation(Preparation&&) = default;
    Preparation& operator=(Preparation&&) = default;
};
struct Result {
    TimelineStatus status;
    U id{};
    AgendaReceipt receipt{};
    AgendaWorkBudget charged{0, 0, 0, 0};
};
} // namespace bonds
} // namespace corerpg::psych::detail
