#pragma once
#include "personal_index.hpp"
#include "bond_internal.hpp"
#include "procedural_origin_internal.hpp"
#include "typed_persistence_internal.hpp"
#include <corerpg/psychology.hpp>
#include <tuple>

namespace corerpg::psych::detail {
using U = std::uint64_t;
using Pair = std::pair<U, EntityId>;
using State = typed::detail::State;
using View = std::span<const std::uint8_t>;
inline constexpr U reservation = 25 + 22 + 64 * 21 + 64 * 12;
inline constexpr U max_pairs = 262144;
struct Invalid {};
inline void require(bool test) {
    if (!test)
        throw Invalid{};
}
// Compare complete records in canonical order without buffering an entire table.
inline void verify_block_chunk(Bytes &bytes, View *expected, bool flush = false) {
    constexpr std::size_t chunk_bytes = 16 * 1024;
    if (!expected || (!flush && bytes.size() < chunk_bytes)) return;
    require(bytes.size() <= expected->size() && std::ranges::equal(bytes, expected->first(bytes.size())));
    *expected = expected->subspan(bytes.size());
    bytes.clear();
}

using Shelf = std::pair<EntityId, memory::Access>;
inline constexpr U episode_bytes = 111;
inline constexpr unsigned depth = 128;
struct Episode {
    memory::Observation fact;
    U event{}, learned{}, anchor{};
    Pair root{};
    memory::Belief then;
    memory::Grade strength{};
    bool withdrawn{}, consolidated{};
    bool operator==(const Episode &) const = default;
};
using Journal = std::vector<Episode>;
struct Memory {
    U activation{};
    unsigned count{}, pending{}, owners{}, beliefs{}, roots{};
    Index<Shelf, std::shared_ptr<const Journal>> journals;
    Index<Shelf, unsigned> reserved;
    const Journal *find(Shelf) const noexcept;
    unsigned waiting(Shelf) const noexcept;
    bool reserve(Shelf);
    void record(Shelf, std::shared_ptr<const Journal>);
    std::shared_ptr<const Journal> prepare(Shelf, U, U, const memory::Observation &, const State &,
                                           const memory::Rules &, bool replay) const;
    void encode(Bytes &, View *) const;
    bool same(const Memory &) const noexcept;
};
struct Edge {
    EntityId target;
    social::Key axis{};
    std::int16_t value{}; // INT16_MIN = explicitly unknown
    U event{}, tick{};
    bool operator==(const Edge &) const = default;
};
struct Objective {
    social::Goal goal;
    U id{}, begin{}, first{}, last{};
    bool operator==(const Objective &) const = default;
};
struct Portfolio {
    std::vector<Edge> edges = std::vector<Edge>(0);
    std::vector<Objective> goals = std::vector<Objective>(0);
    unsigned active{}, destinations{};
    bool operator==(const Portfolio &) const = default;
};
using PortfolioPtr = std::shared_ptr<const Portfolio>;
struct Slots {
    unsigned edges{}, goals{}, active{};
};
struct Society {
    U activation{}, reserved_bytes{};
    unsigned edges{}, goals{}, active{}, pending_goals{}, destinations{};
    Index<EntityId, PortfolioPtr> people;
    Index<EntityId, Slots> reserved;
    const Portfolio *find(EntityId owner) const noexcept;
    std::optional<Pressure> pressure(EntityId, social::Plan, unsigned extra = 0) const noexcept;
    bool reserve(EntityId, social::Plan);
    U record(EntityId, social::Plan, PortfolioPtr, bool);
    void encode(Bytes &, View *) const;
    bool same(const Society &) const;
};
U growth(social::Plan) noexcept;
bool audience_allowed(memory::Use, memory::Access, bool);
struct Cell {
    std::int32_t value{}, rate{};
    U cause{};
    bool operator==(const Cell &) const = default;
};
struct Body {
    U enrolled{}, tick{};
    body::Key biology{};
    std::array<Cell, body::width> cells{};
    bool operator==(const Body &) const = default;
};
using BodyPtr = std::shared_ptr<const Body>;
struct Bodies {
    U activation{}, reserved{};
    unsigned owners{}, measures{};
    Index<EntityId, BodyPtr> rows;
    const Body *find(EntityId owner) const noexcept {
        const auto *v = rows.get(owner);
        return v ? v->get() : nullptr;
    }
    bool same(const Bodies &) const noexcept;
};
void describe_body(Bytes &, const Policy &);
void describe_autonomy(Bytes &, const Policy &);
autonomy::Signals memory_signals(const Root &, EntityId, const autonomy::Rule &);
bool remembers_cause(const Root &, EntityId, const AgendaRequest &, U tick);
struct Decision;
inline constexpr U intention_bytes = 56;
struct Block {
    bool bonded{};
    bool independent_vital{};
    bool expanded{};
    U intentions_count{};
    Index<EntityId, autonomy::Intention> intentions;
    void set_intention(EntityId, std::optional<autonomy::Intention>);
    Bodies bodies;
    body::Key enrollment(const AgendaRequest &, EntityId) const noexcept;
    U body_charge(const AgendaRequest &, EntityId) const;
    void reserve_body(const AgendaRequest &, EntityId);
    Decision physical(Decision, const AgendaRecord &, EntityId) const;
    void finish_body(const AgendaRequest &, EntityId, const Decision &);
    void encode_bodies(Bytes &, View *) const;
    Society society;
    social::Plan plan(const AgendaRequest &, EntityId) const noexcept;
    bool prepare_social(Decision &, const AgendaRequest &, EntityId) const;
    void finish(const AgendaRequest &, EntityId, const Decision &, bool replay = false);
    U initiative_goal(EntityId, social::Change, social::Plan, U tick, U event, bool replay);
    Memory memories;
    Shelf shelf(const AgendaRequest &, EntityId) const noexcept;
    U reserved_bytes() const noexcept {
        return bodies.reserved + society.reserved_bytes + reservation * pending + episode_bytes * memories.pending;
    }
    std::shared_ptr<const Policy> policy;
    std::shared_ptr<const initiative::Catalog> initiative_rules;
    std::shared_ptr<const Bytes> adaptation;
    U adaptation_cut{};
    std::shared_ptr<const Bytes> descriptor;
    Lineage lineage;
    U activation{};
    Index<EntityId, std::shared_ptr<const Row>> rows;
    Index<Pair, Receipt> receipts;
    Index<EntityId, unsigned> reserved;
    U bytes{};
    unsigned owners{}, pairs{}, pending{}, slots{};
    U charge() const noexcept { return bytes + 8 + reserved_bytes(); }
    const Row *row(EntityId id) const noexcept {
        const auto *p = rows.get(id);
        return p ? p->get() : nullptr;
    }
    const Profile &profile(ProfileId id) const;
    bool selected(const AgendaRequest &) const noexcept;
    void reserve(EntityId, bool);
    void record(Pair, Receipt, std::shared_ptr<const Row>, bool, bool replay = false);
    bool fits(const State &) const noexcept;
    bool same(const Block &) const noexcept;
    unsigned schema() const noexcept;
    void append_to(Bytes &, View expected = {}) const;
    Bytes encode() const;
};
struct Decision {
    Outcome outcome;
    std::shared_ptr<const Row> row{};
    std::size_t edits{};
    std::shared_ptr<const Journal> journal{};
    PortfolioPtr portfolio{};
    BodyPtr physical{};
    bool changed() const noexcept { return physical || row || journal || portfolio; }
};
const autonomy::Procedure *method(const Policy &, U provenance) noexcept;
bool knows_material_method(const Root &, EntityId, std::uint32_t action) noexcept;
void describe_procedures(Bytes &, const Policy &);
void describe_vital_manifest(Bytes&, View, U);
struct Occupation {
    U proposal{};
    EntityId location;
};
struct Organization {
    using ScopeKey = std::pair<EntityId, EntityId>;
    using Certification = std::tuple<EntityId, EntityId, U>;
    Index<EntityId, U> appointments, nominal, coverage, duties, orders;
    Index<ScopeKey, U> affiliates;
    Index<std::tuple<EntityId, EntityId, EntityId>, U> relationships;
    // Derived visibility candidates only. Never substitutes for live authority.
    Index<EntityId, Index<U, bool>> registry_documents;
    Index<ScopeKey, organization::Career> careers;
    Index<Certification, U> credentials;
    Index<EntityId, U> absences;
    Index<U, U> closed, consent, jobs;
    // Derived in commit order, including on replay. A correction can outlive
    // its source audit. Share only extra identities, never a permission.
    struct StaffingEvent {
        U id{};
        std::shared_ptr<const std::vector<EntityId>> unlisted;
    };
    Index<EntityId, StaffingEvent> audits, corrections;
    Index<EntityId, U> contingencies, designations, trainee_busy, deferred_posts;
    struct Course {
        U resolution{};
        std::uint16_t applications{}, voluntary{}, selected{}, passed{}, failed{};
    };
    Index<U, Course> courses;
    Index<U, U> current_course, training_runs, training_results;
    Index<Pair, U> applications, selections;

};
void describe_organizations(Bytes &, const Policy &);
std::optional<body::Capacity> task_capacity(const Block &, const WorldState &, const Timeline &,
                                             EntityId, std::string_view, U tick, const Root *root = nullptr,
                                             bool writer = false, EntityId principal = {});
struct LogisticsRow {
    logistics::Progress progress{.state = logistics::State::open, .executor = {}, .custodian = {},
        .location = {}, .cargo = std::vector<U>(0)};
    std::vector<logistics::Line> manifest = std::vector<logistics::Line>(0);
    std::vector<logistics::Leg> route = std::vector<logistics::Leg>(0);
    U demand{}, remaining_ticks{}, chain{}, depth{}, assigned{}, settlement{};
    bool receivable{};
};
struct Logistics {
    std::map<U, LogisticsRow> rows;
    std::set<std::tuple<EntityId, EntityId, typed::TypeId, std::uint32_t, U, U>> offers;
    std::map<std::tuple<EntityId, EntityId, EntityId, U>, U> replenishment;
    std::map<EntityId, U> custody;
    std::map<EntityId, U> asset_reservations;
    std::map<EntityId, EntityId> asset_locations;
    std::map<U, std::size_t> chain_size;
};
struct InitiativeKey {
    EntityId actor;
    U goal{}, scope{}, object{};
    auto operator<=>(const InitiativeKey &) const = default;
};
struct InitiativeEntry {
    U project{}, episode{}, goal{}, cooldown{};
    bool open{};
};
struct Initiatives {
    Index<InitiativeKey, InitiativeEntry> by_key;
    Index<EntityId, unsigned> by_actor;
    Index<std::pair<std::uint32_t, U>, unsigned> by_scope;
    Index<std::tuple<EntityId, U, U>, U> pending;
    Index<U, initiative::ProjectView> projects;
    Index<U, U> proposals;
    Index<std::pair<EntityId, U>, U> social_audience;
    struct PlayerReply { U confirmation{}, answer{}; };
    Index<U, PlayerReply> player_replies;
    Index<U, U> controls;
    [[nodiscard]] bool available(InitiativeKey, std::uint32_t rule, U episode, U tick) const noexcept;
    void opened(InitiativeKey, std::uint32_t rule, InitiativeEntry);
    void closed(InitiativeKey, std::uint32_t rule, U tick);
};

struct Root {
    std::shared_ptr<const bonds::Seal> seal;
    bonds::Ledger ledger;
    HistoryHash committed_origins{};
    static HistoryHash extend_origin(const HistoryHash&, const AgendaRecord&);
    std::vector<bonds::AdmissionCut> admission_cuts = std::vector<bonds::AdmissionCut>(0);
    std::vector<U> direct_origins = std::vector<U>(0);
    bool domain_vital() const noexcept { return seal && seal->vital && !seal->vital->rules.empty(); }
    U source_reserve() const;
    bool last_tick_safe() const noexcept;
    TimelineStatus confirm_terminal(const AgendaRequest&);
    static bonds::Result confirm_terminal(Campaign&, const AgendaRequest&, AgendaWorkBudget);
    static std::shared_ptr<const bonds::Seal> checkpoint(const Campaign&, Bytes&);
    // Private P03.3 candidate only. No public dispatch, serialization, or
    // save/restore of these cuts until P03.6.
    static std::unique_ptr<Campaign> demography_fork(const Campaign&);
    static bool demography_birth(Campaign&, const typed::CompositeTransaction&, U profile);
    static std::optional<U> demography_cut(Campaign&, std::uint8_t kind, U process, U generation,
                                           U cause, EntityId actor, U bytes);
    static std::optional<std::uint32_t> demography_enroll(Campaign&, const TemporalEnrollment&);
    static bool demography_rekey(Campaign&, std::uint32_t slot, U cause, std::int64_t rate, bool freeze);
    static bool demography_streams_free(const Campaign&, U first, U last) noexcept;
    static std::optional<U> demography_draw(Campaign&, U stream, std::optional<U> previous);

    std::weak_ptr<const bonds::Prepared> preparing;
    std::optional<bonds::Preparation> pending_choice;
    mutable std::size_t vital_cursor{};
    bool vital_crossing(const AgendaRecord&) const noexcept;
    bool vital_kind(U) const noexcept;
    bool vital_action(const AgendaRequest&) const noexcept;
    std::optional<bonds::VitalOrigin> vital_intent(const AgendaRequest&) const noexcept;
    std::optional<bonds::VitalOrigin> vital_origin(const AgendaRecord&) const noexcept;
    bool vital_eligible(const bonds::VitalOrigin&) const noexcept;
    const AgendaRecord* vital_pending_at(std::size_t&, std::size_t end) const noexcept;
    const AgendaRecord* vital_pending() const noexcept;
    bool vital_due() const noexcept;
    bool verifies_vital(AgendaKey, EntityId, const bonds::Vital&, bool historical) const noexcept;
    bool vital_reserved(TemporalIdentity) const noexcept;
    // A CRPGDEV-bound root is a sealed activation prefix, not a playable root.
    bool development_pending{};
    // One cut predicate for sealing, reopening the activation prefix and
    // publishing the staged development state; compatible future work is legal.
    bool development_activation_cut(std::span<const development::Profile>,
                                    const bonds::Authority&) const noexcept;
    std::unique_ptr<development::State> development_state;
    static TimelineStatus activate_development(Campaign&, std::span<const development::Profile>,
                                               std::span<const development::Admission>);
    bool restore_development(development::State&, std::span<const AgendaRecord* const> vital_prefixes);
    bool development_reserved(TemporalIdentity) const noexcept;
    bool development_edit_allowed(const AgendaRequest&, bool execution = false) const noexcept;
    TimelineStatus schedule_development(const AgendaRequest&);
    void development_rate_finished(U id) noexcept;
    std::optional<U> development_deadline(TemporalIdentity) const noexcept;
    void development_rekey(TemporalIdentity, U old) noexcept;
    void development_crossing(const AgendaRecord&) noexcept;
    void development_death(EntityId, U tick, U cause) noexcept;
    std::optional<U> development_control(EntityId) const noexcept;
    bool development_allows_admission(const development::State&, U additions) const noexcept;
    bool development_allows_tick(U) const noexcept;
    bool development_allows_origin(U tick, EntityId subject, bool terminal) const noexcept;
    bool development_origin_fits(const development::State&, U tick, EntityId subject, bool terminal) const noexcept;
    bool development_allows_frontier(const development::State*, U tick, const AgendaRecord* proof) const noexcept;
    bool development_action_allowed(EntityId, U action) const noexcept;
    bool development_action_allowed(EntityId, U action, U tick) const noexcept;
    bool development_read_allowed(EntityId principal, EntityId owner) const noexcept;
    std::optional<development::Reading> read_development(EntityId principal, EntityId owner) const noexcept;
    std::optional<std::int64_t> development_measure(TemporalIdentity, U tick,
        std::string_view unit, unsigned scale) const noexcept;
    void verify_vital_anchors() const;
    TimelineStatus dispatch_vital(Campaign&, const AgendaRecord&, AgendaWorkBudget, TimelineResult&);
    static CampaignArchiveStatus activate(Campaign&, View, const bonds::Config&,
                                          std::span<const bonds::Mode>,
                                          std::shared_ptr<const bonds::Authority>, U generation,
                                          std::shared_ptr<const bonds::Seal>&);
    static CampaignArchiveStatus activate(Campaign&, View, const bonds::Config&,
                                          std::span<const bonds::Mode>,
                                          std::shared_ptr<const bonds::Authority>, U generation,
                                          std::shared_ptr<const bonds::Seal>&, const bonds::CoreVitalPolicy*);
    static CampaignArchiveStatus restore_bonds(Campaign&, View, const bonds::Config&,
                                               std::shared_ptr<const bonds::Seal>);
    static bonds::Result commit(Campaign&, AgendaKey, EntityId,
                                const std::variant<bonds::Bond, bonds::Fact, organization::Act>&,
                                AgendaWorkBudget = {}, bonds::Preparation* = nullptr, U notice = 0);
    static const Root& inspect(const Campaign& c) {
        return *c.root;
    }
    std::optional<bonds::Page> page(EntityId, bonds::Plane, EntityId, U, std::size_t,
                                    const bonds::Cursor* = nullptr) const;
    void seed_bonds();
    void verify_bonds() const;
    void verify_bond_image(const Block &, View) const;
    void expire_bonds(U);
    bool registry(bonds::Ledger&, const Block&, const AgendaRequest&, bool inherited,
                  bool historical = false) const;
    bonds::Changes change(bonds::Ledger&, const Block&, const AgendaRequest&, bool replay) const;
    bool fits_bonds(const bonds::Ledger&, U used, U last, U revision) const;
    bool capable(EntityId actor) const noexcept {
        return !seal || ledger.capable(actor.value());
    }
    bool protected_type(RelationKind k) const noexcept {
        return seal && seal->ordinal(k);
    }
    bool protected_edit(const typed::CompositeTransaction&) const noexcept;
    bool protected_admission(const typed::AdmissionRequest&) const noexcept;
    template <class Result> Result enroll(auto&&, const auto&);
    TimelineStatus deliberate(Campaign&, AgendaWorkBudget, TimelineResult&);
    TimelineStatus deliberate(Campaign&, AgendaWorkBudget, TimelineResult&, bool inspect_only);
    static bonds::Result commit(Campaign&, AgendaKey, EntityId,
                                const std::variant<bonds::Bond, bonds::Fact, organization::Act>&,
                                AgendaWorkBudget, bonds::Preparation*, U notice, bool inspect_only);

    std::optional<AgendaKey> social_boundary() const;
    Organization organization;
    Logistics logistics;
    Initiatives initiatives;
    struct Recovery {
        Index<U, U> latest, suspended;
        Index<EntityId, U> waiting;
    } recovery;
    U initiative_window{};
    std::shared_ptr<const initiative::Catalog> initiative_rules;
    std::shared_ptr<const Bytes> adaptation;
    U adaptation_cut{};
    [[nodiscard]] bool player_controlled(EntityId actor) const noexcept {
        return initiative_rules && actor.is_valid() && initiative_rules->player == actor;
    }
    void rebuild_logistics(const Block &);
    void replay_initiative(Block &, const AgendaRecord &);
    void rebuild_pending_initiatives(Block &);
    [[nodiscard]] TimelineStatus logistics_transition(const Block &, const AgendaRequest &, AgendaReceipt &, bool replay);
    void rebuild_organization(const Block &, std::vector<const AgendaRecord*>* vital_prefixes = nullptr);
    [[nodiscard]] std::optional<U> prepare_organization(const Block &, Organization &, bonds::Ledger &,
        const AgendaRequest &, std::optional<U> replay = {}, bool inherited = false,
        const Campaign *live = nullptr) const;
    [[nodiscard]] std::optional<U> continuity_transition(const Block &, Organization &,
        const AgendaRequest &, std::optional<U> replay, bool inherited) const;
    [[nodiscard]] std::optional<U> organization_transition(const Block &, Organization &,
        const AgendaRequest &, std::optional<U> replay, bool inherited, const Campaign *live) const;
    [[nodiscard]] bool organization_available(const Block &, EntityId, const organization::Post &,
        U tick, bool busy) const;
    [[nodiscard]] bool has_organization_authority(const Block &, const Organization &,
        EntityId actor, EntityId unit, organization::Permission, U grant, U tick, EntityId target = {},
        bool inherited = false) const;

    // Rebuilt solely from proposals and confirmed checkpoints.
    std::map<EntityId, Occupation> occupations{std::less<EntityId>{}};
    bool busy(EntityId) const noexcept;
    [[nodiscard]] EntityId confirmed_location(const Block &, const Occupation &) const;
    void rebuild_activities(const Block &);
    WorldState world;
    RandomStreams rng;
    // Use throwing container constructors even when the candidate starts empty.
    Root() : world(WorldState::FreshCandidate{}), rng(CampaignSnapshot{}) {}
    Timeline timeline;
    std::shared_ptr<const int> session = std::make_shared<int>(0);
    const State &state() const noexcept { return *world.typed_state_; }
    const Block &block() const noexcept { return *state().psychology; }
    const Policy &policy() const noexcept { return *block().policy; }
    std::optional<std::int64_t> temporal_at_key(TemporalIdentity, U tick) const noexcept;
    AgendaPropagationCursor cursor() const noexcept { return timeline.state_.evolution->propagation; }
    const AgendaRecord *current() const noexcept;
    bool blocked() const noexcept;
    bool partial() const noexcept;
    bool matches(const Evidence &) const noexcept;
    bool live(const Evidence &) const noexcept;
    void ack() noexcept;
    Decision personality(const Block &, const AgendaRecord &, EntityId, bool replay) const;
    Decision personal(const Block &, const AgendaRecord &, EntityId, bool, bool) const;
    Decision decide(const Block &, const AgendaRecord &, EntityId, bool replay,
                    bool must_apply = false) const;
    CampaignArchiveStatus load_core(View, const typed::Profile &, PersistenceLimits,
                                const typed::AdmissionCatalog *, const ContentCatalog *, Bytes *scratch = nullptr,
                                View *personal = nullptr);
    static CampaignArchiveBytes encode_core(const CampaignArchiveSnapshot &, PersistenceLimits);
    View decode(View, const typed::Profile &, PersistenceLimits, const typed::AdmissionCatalog *,
                const ContentCatalog *);
    std::shared_ptr<const Block> rebuild(const Policy &, Lineage, View);
    std::shared_ptr<const Block> rebuild(const Policy &, Lineage, View, const Block *prior);
    std::shared_ptr<const Block> rebuild(const Policy &, Lineage, View, const Block *prior,
                                         std::vector<const AgendaRecord*>* vital_prefixes);
};
Bytes describe(const Policy &, const typed::Profile &);
const AgendaTransfer *transfer(const AgendaRequest &) noexcept;
std::span<const EntityId> audience(const AgendaRequest &) noexcept;
void put(Bytes &, U, unsigned);
} // namespace corerpg::psych::detail
