#pragma once

#include <corerpg/commitment.hpp>
#include <corerpg/entity_structure.hpp>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace corerpg { class WorldState; }

namespace corerpg::organization {

enum class Operation : std::uint8_t {
    affiliate = 1, delegate, revoke, order, request, authorize, appoint, release,
    review, absence, return_to_duty, assess, certify, revoke_certificate,
    seek_promotion, decide_promotion, declare_relationship, consent,
    register_relationship, end_registration, resolve_conflict, resume_work, require_declaration,
    audit_unit, audit_staff, correct_staff, publish_course, consider_course,
    apply_course, resolve_course, select_course, run_course, evaluate_course,
    close_shortage, emergency_coverage, escalate_staff, contingency, redeploy_staff, supervised_work, defer_secondary,
    request_production, authorize_production, review_experiment
};

// All IDs of acts refer to the one campaign agenda. A window is half-open.
// Each operation has a closed set of operands. Unused operands must be zero.
struct Act {
    Operation operation{};
    EntityId scope, subject, target;
    std::uint64_t basis{}, grant{}, value{};
    CommitmentWindow window;
    bool operator==(const Act &) const = default;
};

// Only organization events pay for an Act in memory.
class Payload {
    std::shared_ptr<const Act> act_;
public:
    explicit Payload(Act act) : act_{std::make_shared<const Act>(act)} {}
    Payload(const Payload &) noexcept = default;
    Payload &operator=(const Payload &) noexcept = default;
    [[nodiscard]] const Act &act() const noexcept { return *act_; }
    bool operator==(const Payload &other) const noexcept { return act() == other.act(); }
};

enum class Permission : std::uint64_t {
    staffing = 1, command = 2, credentials = 4, career = 8, registry = 16
};
enum class Absence : std::uint64_t {
    rest = 1, leave, holiday, illness, injury, incapacity, personal, family, unexpected
};

struct Unit {
    EntityId id, parent, steward;
};
struct Post {
    EntityId id, unit;
    std::uint64_t qualification{}, powers{};
    std::uint32_t category{}, action{};
    // Each post is a seat. A product can configure multiple seats per unit,
    // with identical or distinct requirements and simultaneous shifts.
    std::vector<EntityId> candidates;
    std::vector<EntityId> team_posts;
    std::string capacity;
    std::uint16_t minimum_capacity{};
    std::uint8_t credit_stages{0xff};
    bool automatic_work{};
    bool automatic_promotion{};
};

enum class SelectionCriteria : std::uint8_t { suitability, merit, rotation, lottery, combined };
enum class SelectionMode : std::uint64_t { voluntary = 1, mandatory };
enum class CourseOutcome : std::uint8_t { pending, passed, failed };
enum class StaffingIssue : std::uint16_t {
    vacant = 1, lone_specialist = 2, qualifications = 4, availability = 8,
    certificate_expiry = 16, planned_absence = 32, conflicting_duty = 64, revoked_credential = 128
};

struct CandidateEvidence {
    EntityId person;
    std::uint64_t experience{}, merit{}, seniority{}, last_designation{};
    std::int16_t competence{}, aptitude{};
};

struct Continuity {
    EntityId post, supervisor, responsible, instructor;
    std::uint16_t minimum_qualified{}, minimum_available{1};
    std::uint32_t application_action{}, training_action{};
    std::uint32_t forecast{}, application_ticks{}, correction_ticks{};
    std::uint32_t audit_interval{};
    std::uint16_t priority{1}, competence_dimension{}, aptitude_dimension{};
    SelectionCriteria criteria{};
    bool mandatory{}, automatic{}, critical{};
    // Half-open offsets from the audit tick, ordered by start. Empty uses forecast.
    std::vector<CommitmentWindow> shifts;
    std::vector<EntityId> competing_posts;
    std::uint64_t instructor_qualification{};
    std::uint64_t provisional_qualification{};
    std::uint32_t emergency_ticks{};
    EntityId emergency_supervisor, secondary_post;
    // The alternate credential and a live supervisor are both required.
    std::uint32_t supervised_action{};
    bool exceptional_closure{};
};

struct StaffingReport {
    std::uint64_t id{}, tick{}, correction{}, call{}, closure{}, contingency{};
    EntityId post, auditor;
    std::uint16_t qualified{}, available{}, issues{};
    EntityId responsible;
    std::uint64_t deadline{};
    std::uint16_t additional{}, priority{};
};

struct CourseNotice {
    std::uint64_t id{}, correction{}, published{}, deadline{}, resolution{};
    EntityId issuer, unit, post, instructor;
    std::uint64_t qualification{};
    std::uint32_t course{}, application{};
    std::uint16_t places{}, applicants{}, selected{}, passed{}, failed{};
    SelectionCriteria criteria{};
    bool mandatory_permitted{};
};

struct TrainingRecord {
    std::uint64_t selection{}, procedure{}, result{};
    EntityId instructor;
    SelectionMode mode{};
    CourseOutcome outcome{};
};

struct Rules {
    std::uint32_t version{};
    std::vector<std::uint8_t> manifest;
    std::vector<Unit> units;
    std::vector<Post> posts;
    RelationKind affiliation, relationship;
    std::uint64_t categories{};
    std::uint64_t relationship_types{};
    bool mutual_declaration{true};
    bool avoid_supervision{};
    // Only the product defines what counts as a valid qualified assessment,
    // promotion opportunity or recognition. These checks are writer-only.
    bool (*policy)(const WorldState &, EntityId actor, const Act &, std::uint64_t tick) noexcept {};
    std::vector<Continuity> continuity;
    // Signed institutional assessment using only dossier evidence and stable IDs.
    // Negative scores exclude a candidate. The policy manifest versions this callback.
    std::int32_t (*suitability)(EntityId assessor, EntityId post, const CandidateEvidence &) noexcept {};
    std::int32_t (*expected_performance)(EntityId post, const CandidateEvidence &) noexcept {};
    bool (*training_pass)(EntityId assessor, EntityId trainee, std::uint32_t course,
                          const CommitmentProgress &) noexcept {};
};

enum class CoverageMode { ordinary, redeployed, supervised, degraded };

struct Coverage {
    EntityId titular, on_duty;
    std::uint64_t appointment{}, substitution{};
    bool required{};
    CoverageMode mode{};
    EntityId supervisor;
    std::uint32_t restricted_action{};
    std::uint64_t required_qualification{}, authorized_qualification{};
    std::optional<std::int16_t> competence;
    std::optional<std::uint16_t> effective_capacity;
    std::optional<std::int32_t> expected_performance;
    bool operator==(const Coverage &) const = default;
};
struct Career {
    std::uint64_t since{}, experience{}, evaluation{};
    std::uint32_t category{};
    bool operator==(const Career &) const = default;
};
struct Registration {
    EntityId first, second;
    std::uint64_t type{}, recorded{}, ended{};
    bool operator==(const Registration &) const = default;
};

} // namespace corerpg::organization
