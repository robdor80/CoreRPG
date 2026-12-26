#pragma once
#include <corerpg/autonomy.hpp>
#include <corerpg/campaign_persistence.hpp>
#include <corerpg/procedural.hpp>
#include <string>
#include <corerpg/memory.hpp>
#include <corerpg/social.hpp>
#include <corerpg/physiology.hpp>

#include <corerpg/initiative.hpp>

namespace corerpg::psych {
using Bytes = std::vector<std::uint8_t>;
struct Lineage {
    std::array<std::uint8_t, 16> bytes{};
    bool operator==(const Lineage &) const = default;
};
enum class Family : std::uint8_t {
    trait = 1,
    temperament,
    value,
    principle,
    aptitude,
    motivation,
    preference,
    need,
    dynamic_state,
    affect
};
enum class Storage : std::uint8_t { fixed = 1, acquired, current, interval };
enum class Outcome : std::uint8_t { applied = 1, unchanged, denied, unsuccessful, rejected };
enum class Purpose : std::uint8_t { self = 1, inspection };
struct Dimension {
    std::string key;
    Family family;
    Storage storage;
    std::string unit;
    std::uint8_t scale;
    std::int16_t minimum, maximum;
    bool saturate{};
    std::uint64_t duration{};
};
struct Profile {
    std::string key;
    std::uint32_t version;
    std::string eligible_type;
    std::vector<Dimension> dimensions;
    std::vector<std::string> topics;
};
struct Descriptor {
    // Canonical artifacts supplied by the trusted pack registry.
    Bytes catalog_manifest;
    std::string rules_key;
    std::uint32_t rules_version;
    Bytes rules_manifest;
    std::vector<std::uint64_t> kinds;
    std::vector<Profile> profiles;
};

struct ProfileId {
    std::uint16_t ordinal{};
    bool operator==(const ProfileId &) const = default;
};
struct DimensionId {
    std::uint16_t ordinal{};
    auto operator<=>(const DimensionId &) const = default;
};
struct TopicId {
    std::uint16_t ordinal{};
    auto operator<=>(const TopicId &) const = default;
};
struct Value {
    DimensionId id;
    std::int16_t base{}, delta{};
    std::uint64_t event{}, until{};
    int effective() const noexcept { return base + delta; }
    bool operator==(const Value &) const = default;
};
struct Interest {
    TopicId id;
    std::int16_t value{};
    std::uint64_t event{};
    bool operator==(const Interest &) const = default;
};
struct Row {
    ProfileId profile;
    std::uint64_t enrolled{};
    std::vector<Value> values = std::vector<Value>(0);
    std::vector<Interest> interests = std::vector<Interest>(0);
    bool operator==(const Row &) const = default;
};
struct Input {
    const AgendaRecord &terminal;
    EntityId recipient;
    const Row *previous;
    const ProceduralKey *origin;
    std::uint32_t recipe_version;
    std::uint64_t seed;
    std::optional<organization::SelectionMode> training_mode{};
    // Derived independently per purpose. No access to live streams.
    std::optional<std::uint64_t> derive(std::string_view purpose) const noexcept;
};
struct Proposal {
    bool enrollment{};
    struct Edit {
        DimensionId id;
        std::int64_t amount;
    };
    struct Score {
        TopicId id;
        std::int64_t amount;
    };
    std::array<Edit, 64> values{};
    std::array<Score, 64> interests{};
    std::size_t count{}, scores{};
};
enum class Permission { allow, deny, unavailable };
struct Selection {
    ProfileId profile;
    bool permits_enrollment{};
    bool independent{};
    std::size_t max_edits{62};
    bool valid() const noexcept { return independent && max_edits <= 62; }
};
struct Policy {
    Descriptor descriptor;
    AgendaAuthorization authorize{};
    // Empty selection rejects unrecognized, simultaneous or coupled effects.
    // Called against immutable inputs also when verifying the archive.
    std::optional<Selection> (*select)(const AgendaRequest &, EntityId) noexcept {};
    Permission (*receive)(const WorldState &, const AgendaRecord &, EntityId) noexcept {};
    // False means technical failure, never an omission.
    bool (*propose)(const Input &, Proposal &) noexcept {};
    bool (*visible)(const WorldState &, EntityId principal, EntityId owner, Purpose) noexcept {};
    std::optional<memory::Rules> memory_rules{};
    std::optional<social::Rules> social_rules{};
    std::optional<body::Rules> body_rules{};
    std::optional<autonomy::Rules> autonomy_rules{};
    std::optional<organization::Rules> organization_rules{};
    // Versioned material catalog identity bound to TIME15. The agenda
    // authorization policy validates the recipe and scope at execution.
    std::vector<std::uint8_t> production_manifest{};
    std::optional<logistics::Rules> logistics_rules{};
};
struct Inventory {
    EntityId account, owner, custodian;
    std::string resource, unit;
    std::uint8_t scale{};
    std::uint64_t capacity{};
    ReservationCapacity quantities;
};

struct MaterialReceipt {
    production::Batch batch;
    AgendaReceipt receipt;
};

struct LogisticsReceipt {
    AgendaKey key;
    EntityId actor;
    logistics::Act act;
    AgendaReceipt receipt;
    std::vector<AgendaCause> causes;
};

struct Receipt {
    std::uint64_t revision_before;
    Outcome outcome;
    bool operator==(const Receipt &) const = default;
};
struct Evidence {
    typed::CampaignId campaign;
    Lineage lineage;
    AgendaRecord terminal;
    EntityId recipient;
    AgendaPropagationCursor cursor;
    std::optional<AgendaDelivery> credential;
};
struct Result {
    TimelineStatus status;
    std::optional<Receipt> receipt{};
    std::size_t effects{};
};
struct Usage {
    std::uint64_t typed_core{}, origins{}, block{}, reserved{}, root_charge{}, agenda_charge{}, streams{};
    std::uint32_t owners{}, receipts{}, reserved_owners{}, pending{};
    std::uint32_t episodes{}, memory_owners{}, beliefs{}, roots{}, memory_pending{};
    std::uint32_t edges{}, objectives{}, active_states{}, destinations{};
    std::uint64_t social_reserved{}, body_reserved{};
    std::uint32_t bodies{}, measures{};
    std::uint64_t anchors{}, crossing_reserve{};
};
enum class Quota {
    pending_entries,
    agenda_bytes,
    owners,
    receipts,
    typed_bytes,
    archive_bytes,
    episodes,
    edges,
    objectives,
    active_states
};
struct Pressure {
    Quota quota;
    std::uint64_t used, reserved, requested, limit;
};
struct Visible {
    std::variant<DimensionId, TopicId> field;
    std::int16_t value;
    bool operator==(const Visible &) const = default;
};
class Token {
    friend class Campaign;
    std::shared_ptr<const int> session;
    EntityId principal, owner;
    Purpose purpose{};
    std::size_t offset{};
    ProceduralFingerprint digest{};

  public:
    bool operator==(const Token &) const = default;
};
struct Page {
    ProfileId profile;
    std::vector<Visible> fields;
    std::optional<Token> next;
};
namespace detail {
struct Block;
struct Root;
} // namespace detail
class Snapshot {
    friend class Campaign;
    std::shared_ptr<const CampaignArchiveSnapshot> core;
    std::shared_ptr<const detail::Block> block;

  public:
    [[nodiscard]] Bytes serialize() const;
    // Discard a one-shot capture once the validated agenda is encoded.
    // Optional disposable storage is consumed, not a rollback image.
    [[nodiscard]] Bytes serialize_once(Bytes *scratch = nullptr) &&;
};
struct Migration {
    std::uint64_t source_size{}, target_size{}, activation_id{};
    ProceduralFingerprint source{}, target{};
};
// A private projection of the last decision about the caller's own work.
enum class RecoveryReason : std::uint8_t { priority = 1, unavailable, capacity, permission, resources,
                                           evidence, deadline, limit, withdrawal };
struct RecoveryView {
    RecoveryReason reason{};
    std::uint32_t confirmed{};
    std::uint8_t attempt{}, retries{};
    bool resuming{}, abandoned{};
    bool operator==(const RecoveryView&) const = default;
};

// Trusted single writer. Deliberately offers no mutable aliases to the three
// live destinations. The host authenticates the principal before any query.
class Campaign final {
    std::unique_ptr<detail::Root> root;
    std::optional<autonomy::Intention> current_intention(EntityId) const;
    TimelineStatus admit_session(std::uint64_t, EntityId, std::span<const EntityId>,
                                 const autonomy::Intention &, const autonomy::Intention *response = nullptr,
                                 std::uint64_t organization_order = 0,
                                 std::span<const std::uint64_t> roles = {});
    bool routine_ready(EntityId, const autonomy::Procedure &, std::uint64_t end) const;
    bool routine_ready(EntityId, const autonomy::Procedure &, std::uint64_t end,
                       std::span<std::pair<EntityId, std::uint64_t>> forecast) const;
    bool stage_allowed(const AgendaRequest &) const;
    void index_activity(const AgendaRecord &) noexcept;
    static void attach(detail::Root &, std::shared_ptr<const detail::Block>);
    friend struct detail::Root;
    friend struct InitiativeEvidence;
    friend class corerpg::Timeline;
    [[nodiscard]] TimelineStatus execute_organization(const AgendaRequest &, AgendaReceipt &);
    [[nodiscard]] TimelineStatus execute_initiative(const AgendaRequest &, AgendaReceipt &);
    TimelineStatus adapt_event(const AgendaRecord &);
    TimelineStatus dispatch_adaptation(const AgendaRecord &);
    TimelineStatus schedule_adaptation(const AgendaRequest &);
    TimelineStatus abandon_initiative(const AgendaRecord &);
    [[nodiscard]] TimelineStatus dispatch_initiative(const AgendaRecord &);
    [[nodiscard]] TimelineStatus initiative_notice(const AgendaRecord &, EntityId);
    [[nodiscard]] TimelineStatus append_initiative(const AgendaRequest &);
    [[nodiscard]] TimelineStatus start_initiative_node(const AgendaRecord &);
    [[nodiscard]] TimelineStatus initiative_completion(const AgendaRecord &);
    [[nodiscard]] TimelineStatus initiative_review(const AgendaRecord &);
    [[nodiscard]] TimelineStatus withdraw_at(std::uint64_t id, EntityId participant, std::uint64_t due);
    [[nodiscard]] TimelineStatus organize_internal(std::uint64_t, std::uint64_t, EntityId,
                                                   const organization::Act &, std::uint64_t, bool, std::uint64_t context = 0);
    [[nodiscard]] TimelineStatus provision_internal(std::uint64_t, std::uint64_t, EntityId,
                                                    const logistics::Act &, std::uint64_t context);
    void supply_offers_internal(EntityId principal, EntityId scope, EntityId account,
                                std::uint64_t after, logistics::Offers &) const;
    [[nodiscard]] TimelineStatus execute_logistics(const AgendaRequest &, AgendaReceipt &);
    [[nodiscard]] TimelineStatus dispatch_logistics(const AgendaRecord &);
    [[nodiscard]] bool production_capacity(const AgendaCommitmentStep &, production::Outcome) const;
    [[nodiscard]] TimelineStatus dispatch_organization(const AgendaRecord &);
    [[nodiscard]] TimelineStatus admit_automatic(const AgendaRecord &, const autonomy::Procedure &);
    [[nodiscard]] TimelineStatus dispatch_continuity(const AgendaRecord &);
    [[nodiscard]] TimelineStatus staffing_changes(const AgendaRecord &);
    [[nodiscard]] bool professional_stage(const AgendaRequest &) const;
    [[nodiscard]] TimelineStatus resolve_decision(const AgendaRecord &);
    [[nodiscard]] TimelineStatus wake_after(EntityId, const AgendaRecord &, DecisionTrigger);
    [[nodiscard]] autonomy::OperationalView project_decision(EntityId, std::uint32_t requested = 0, bool include_initiative = false) const;
    [[nodiscard]] std::optional<body::Capacity> project_capacity(EntityId, EntityId, std::string_view,
                                                                  body::Use, bool decision) const;
    [[nodiscard]] std::optional<body::Reading> project_condition(EntityId, EntityId, std::string_view,
                                                                  body::Use, bool decision) const;

  public:
    Campaign();
    ~Campaign();
    Campaign(const Campaign &) = delete;
    Campaign &operator=(const Campaign &) = delete;
    // A fresh typed campaign starts at tick zero with empty agenda and no activation history.
    [[nodiscard]] CampaignArchiveStatus create(const CampaignSnapshot &, const AgendaConfig &,
                                               const typed::Profile &, const Policy &, Lineage,
                                               const typed::AdmissionCatalog * = nullptr,
                                               const ContentCatalog * = nullptr);
    // Validate a historical B4 image, then bind an expanded storage profile on a copy.
    [[nodiscard]] CampaignArchiveStatus expand_storage(std::span<const std::uint8_t>,
        const AgendaConfig &, const typed::Profile &, const Policy &, Lineage, Migration &,
        const typed::AdmissionCatalog * = nullptr, const ContentCatalog * = nullptr);
    // Rotate a restored copy before branching. The host supplies a fresh lineage.
    [[nodiscard]] CampaignArchiveStatus fork(Lineage);
    [[nodiscard]] CampaignArchiveStatus migrate(std::span<const std::uint8_t> v7, const typed::Profile &,
                                                const Policy &, Lineage, Migration &, PersistenceLimits = {},
                                                const typed::AdmissionCatalog * = nullptr,
                                                const ContentCatalog * = nullptr);
    [[nodiscard]] CampaignArchiveStatus restore(std::span<const std::uint8_t> v8, const typed::Profile &,
                                                const Policy &, Lineage, PersistenceLimits = {},
                                                const typed::AdmissionCatalog * = nullptr,
                                                const ContentCatalog * = nullptr);
    // Bind an existing SAVE10 campaign to its first organizational catalog on a copy.
    [[nodiscard]] CampaignArchiveStatus enable_organizations(std::span<const std::uint8_t>,
        const typed::Profile &, const Policy &, Lineage, Migration &, PersistenceLimits = {},
        const typed::AdmissionCatalog * = nullptr, const ContentCatalog * = nullptr);
    [[nodiscard]] CampaignArchiveStatus enable_production(std::span<const std::uint8_t>,
        const typed::Profile &, const Policy &, Lineage, Migration &, PersistenceLimits = {},
        const typed::AdmissionCatalog * = nullptr, const ContentCatalog * = nullptr,
        const Policy *previous_policy = nullptr);
    [[nodiscard]] CampaignArchiveStatus enable_logistics(std::span<const std::uint8_t>,
        const typed::Profile &, const Policy &, Lineage, Migration &, PersistenceLimits = {},
        const typed::AdmissionCatalog * = nullptr, const ContentCatalog * = nullptr);
    [[nodiscard]] CampaignArchiveStatus enable_initiative(std::span<const std::uint8_t>,
        const typed::Profile &, const Policy &, const initiative::Catalog &, Lineage, Migration &,
        PersistenceLimits = {}, const typed::AdmissionCatalog * = nullptr, const ContentCatalog * = nullptr);
    [[nodiscard]] CampaignArchiveStatus restore_initiative(std::span<const std::uint8_t>,
        const typed::Profile &, const Policy &, const initiative::Catalog &, Lineage,
        PersistenceLimits = {}, const typed::AdmissionCatalog * = nullptr, const ContentCatalog * = nullptr);
    // TIME18 is opt-in. The trusted migration boundary is campaign-specific,
    // independent of the pack manifest and checked before installing a save.
    [[nodiscard]] CampaignArchiveStatus enable_adaptation(std::span<const std::uint8_t>,
        const typed::Profile &, const Policy &, const initiative::Catalog &, Lineage,
        std::span<const std::uint8_t> manifest, Migration &, PersistenceLimits = {},
        const typed::AdmissionCatalog * = nullptr, const ContentCatalog * = nullptr);
    [[nodiscard]] CampaignArchiveStatus restore_adaptation(std::span<const std::uint8_t>,
        const typed::Profile &, const Policy &, const initiative::Catalog &, Lineage,
        std::span<const std::uint8_t> manifest, std::uint64_t activation_id, PersistenceLimits = {},
        const typed::AdmissionCatalog * = nullptr, const ContentCatalog * = nullptr);
    // Explicit copy migration. The existing policy must match the previous descriptor (8→9, 9→10 or 10→11).
    [[nodiscard]] CampaignArchiveStatus upgrade(std::span<const std::uint8_t> v8, const typed::Profile &,
                                                const Policy &, Lineage, Migration &, PersistenceLimits = {},
                                                const typed::AdmissionCatalog * = nullptr,
                                                const ContentCatalog * = nullptr);
    [[nodiscard]] std::optional<memory::Results> recall(EntityId principal, EntityId owner,
        const memory::Search & = {}, const memory::Continuation * = nullptr, std::size_t limit = 64) const;
    // Look up one exact claim in one authorized compartment at the stable campaign tick.
    // Missing and denied claims have the same empty result.
    [[nodiscard]] std::optional<memory::PropositionStatus> proposition(
        EntityId principal, EntityId owner, const memory::Claim &,
        memory::Access = memory::Access::personal, memory::Use = memory::Use::owner) const;
    [[nodiscard]] std::optional<social::ObserverView> social_view(EntityId principal, EntityId owner,
                                                                  const social::Search & = {},
                                                                  const social::Continuation * = nullptr,
                                                                  std::size_t limit = 64) const;
    [[nodiscard]] std::optional<body::Capacity> capacity(EntityId principal, EntityId owner,
        std::string_view task, body::Use = body::Use::self) const;
    [[nodiscard]] std::optional<body::Reading> condition(EntityId principal, EntityId owner,
        std::string_view measure, body::Use = body::Use::self) const;
    [[nodiscard]] Snapshot capture() const;
    // Synchronous save with optional disposable output capacity.
    [[nodiscard]] Bytes serialize_once(Bytes *scratch = nullptr) const;
    [[nodiscard]] Usage usage() const;
    [[nodiscard]] std::uint64_t revision() const;
    [[nodiscard]] std::uint64_t now() const;
    [[nodiscard]] TimelineStatus enroll_temporal(const TemporalEnrollment &, TemporalEnrollmentAuthorization);
    [[nodiscard]] TimelineStatus open_stream(std::uint64_t id);
    // Trusted diagnostics for a new, otherwise admissible request. No reservations are acquired.
    [[nodiscard]] std::optional<Pressure> pressure(const AgendaRequest &) const;
    [[nodiscard]] TimelineStatus schedule(const AgendaRequest &);
    // Privileged agenda notice. 'id' follows the same contiguous sequence as schedule().
    [[nodiscard]] TimelineStatus wake(EntityId actor, std::uint64_t id, std::uint64_t due,
                                       DecisionTrigger, std::uint64_t cause = 0, std::uint32_t action = 0);
    [[nodiscard]] std::uint64_t last_agenda_id() const noexcept;
    [[nodiscard]] std::optional<autonomy::OperationalView> decision_view(EntityId principal, EntityId actor) const;
    [[nodiscard]] std::optional<autonomy::Intention> intention(EntityId principal, EntityId actor) const;
    // Privileged dispatcher. Sorted unique cohort includes the initiator.
    // The request id is the contiguous agenda id of the parent proposal.
    [[nodiscard]] TimelineStatus invite(std::uint64_t id, EntityId initiator, EntityId recipient);
    [[nodiscard]] TimelineStatus undertake(std::uint64_t id, EntityId initiator,
                                           std::span<const EntityId> cohort);
    [[nodiscard]] TimelineStatus organize(std::uint64_t id, std::uint64_t due, EntityId actor,
                                           const organization::Act &, std::uint64_t cause = 0);
    [[nodiscard]] TimelineStatus provision(std::uint64_t id, std::uint64_t due, EntityId actor,
                                          const logistics::Act &);
    [[nodiscard]] std::optional<RecoveryView> recovery(EntityId principal, std::uint64_t origin) const;
    [[nodiscard]] std::optional<initiative::ProjectView> project(EntityId principal, std::uint64_t id) const;
    // Core entry points for an authenticated player principal. The action and
    // recipient select a declared opportunity, and a response binds exact terms.
    [[nodiscard]] TimelineStatus propose_social(std::uint64_t id, EntityId player, EntityId recipient,
                                               std::uint32_t action);
    [[nodiscard]] std::optional<initiative::SocialProposal> social_proposal(EntityId principal,
                                                                            std::uint64_t project) const;
    [[nodiscard]] initiative::SocialProposals social_proposals(EntityId principal, std::uint64_t after = 0) const;
    [[nodiscard]] TimelineStatus respond_social(std::uint64_t id, EntityId player, std::uint64_t proposal,
                                               std::uint32_t terms, initiative::SocialResponse);
    [[nodiscard]] std::optional<initiative::Contribution> project_contribution(EntityId participant,
                                                                                std::uint64_t checkpoint) const;
    [[nodiscard]] TimelineStatus cancel_project(std::uint64_t id, EntityId owner, std::uint64_t project);
    [[nodiscard]] TimelineStatus withdraw_project(std::uint64_t id, EntityId participant, std::uint64_t project);
    [[nodiscard]] std::optional<logistics::Progress> logistics_progress(EntityId principal, std::uint64_t id) const;
    [[nodiscard]] std::optional<TimedState> logistics_result(EntityId principal, std::uint64_t id) const;
    [[nodiscard]] std::optional<LogisticsReceipt> logistics_receipt(EntityId principal, std::uint64_t id) const;
    [[nodiscard]] logistics::Offers supply_offers(EntityId principal, EntityId scope, EntityId account,
                                                std::uint64_t after = 0) const;
    [[nodiscard]] std::optional<TimedState> organization_result(EntityId principal, std::uint64_t id) const;
    [[nodiscard]] std::optional<organization::Coverage> coverage(EntityId principal, EntityId post) const;
    [[nodiscard]] std::optional<organization::Career> career(EntityId principal, EntityId person, EntityId unit) const;
    [[nodiscard]] std::optional<CommitmentProgress> organizational_work(EntityId principal, std::uint64_t order) const;
    [[nodiscard]] std::optional<organization::Registration> registration(EntityId principal, std::uint64_t id,
        std::uint64_t grant = 0) const;
    [[nodiscard]] std::optional<organization::StaffingReport> staffing_report(EntityId principal,
        EntityId post, std::uint64_t grant = 0) const;
    [[nodiscard]] std::optional<organization::CourseNotice> course_notice(EntityId principal,
        std::uint64_t call, std::uint64_t grant = 0) const;
    [[nodiscard]] std::vector<organization::CourseNotice> course_notices(EntityId principal,
        EntityId unit, std::uint64_t after = 0, std::uint64_t grant = 0) const;
    [[nodiscard]] std::optional<organization::TrainingRecord> training_record(EntityId principal,
        std::uint64_t call, EntityId trainee, std::uint64_t grant = 0) const;
    [[nodiscard]] TimelineStatus withdraw(std::uint64_t id, EntityId participant);
    [[nodiscard]] std::optional<EntityId> location(EntityId principal, EntityId actor) const;
    [[nodiscard]] std::optional<CommitmentProgress> activity(EntityId principal, EntityId actor) const;
    [[nodiscard]] std::optional<ReservationCapacity> availability(EntityId resource) const;
    [[nodiscard]] std::optional<ReservationCapacity> stock(EntityId principal, EntityId account) const;
    [[nodiscard]] std::optional<Inventory> inventory(EntityId principal, EntityId account) const;
    [[nodiscard]] std::optional<MaterialReceipt> material_receipt(EntityId principal, std::uint64_t stage) const;
    [[nodiscard]] std::optional<production::Outcome> experiment_result(EntityId principal,
                                                                        std::uint64_t review) const;
    [[nodiscard]] TimelineResult advance(std::uint64_t horizon, AgendaWorkBudget = {});
    [[nodiscard]] std::optional<Evidence> pending() const;
    // Privileged dispatcher only. Evidence is not a public grant or an observation receipt.
    [[nodiscard]] Result receive(const Evidence &, std::uint64_t expected_revision, bool defer_ack = false,
                                 std::size_t effects = 64);
    // Historical or unrelated deliveries retain the .04 consumer protocol.
    [[nodiscard]] TimelineStatus acknowledge(const Evidence &);
    [[nodiscard]] typed::AdmissionResult admit(const typed::AdmissionRequest &,
                                               const typed::AdmissionCatalog &);
    [[nodiscard]] typed::CompositeResult apply(const typed::CompositeTransaction &);
    [[nodiscard]] std::optional<Page> query(EntityId principal, EntityId owner, Purpose,
                                            const Token * = nullptr, std::size_t limit = 64) const;
    [[nodiscard]] std::optional<Row> inspect(EntityId principal, EntityId owner) const;
};
[[nodiscard]] std::optional<std::int64_t> scaled(std::int64_t value, std::int64_t factor,
                                                 std::int64_t divisor) noexcept;
} // namespace corerpg::psych
