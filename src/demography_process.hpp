#pragma once
#include "demography_internal.hpp"
#include <set>

namespace corerpg::psych::detail::demography {
struct RoleInput {
    W role{},ordinal{}; U person{};
    std::optional<SegmentKey> segment;
    U quantity{};
    bool operator==(const RoleInput&)const=default;
};
struct Proposal {
    U rule{},unit{},principal{},actor{},authority{},provenance{};
    std::vector<RoleInput> roles;
    U serial{};
    bool operator==(const Proposal&)const=default;
};
// Operations with new serials are separately authorised; the proposal
// carries identity and terms, not an irrevocable licence to act.
enum class ProcessVerb : B { propose=1, start=2, change=3, resolve=4, cancel=5, stale=6, loss=7 };
struct ProcessCommand {
    ProcessVerb verb{};
    Proposal intent;
    U attempt{}, process{}, generation{}, rate{};
    bool care{};
    bool operator==(const ProcessCommand&)const=default;
};
struct ProcessApproval {
    ProcessCommand command;
    std::vector<U> consenting;
    U tick{},revision{},epoch{};
    Hash authority{};
    bool operator==(const ProcessApproval&)const=default;
};
// Role zero identifies the actor separately from any participant roles.
// The closed adapter binds a fixed-rate measure and both thresholds to the seal.
struct CapacityGate {
    U rule{};
    W role{},measure{};
    I admission{},completion{};
    std::string key;
    bool operator==(const CapacityGate&)const=default;
};
inline constexpr U process_stream_base=0xd000000000000000ULL;
struct RateBinding {
    U key{};
    I numerator{};
    W denominator{1};
    bool operator==(const RateBinding&)const=default;
};
struct Draw {
    U stream{}, ordinal{}, value{}, after{};
    bool operator==(const Draw&)const=default;
};
enum class ProcessPhase : B { running=3, resolved_alive=4, resolved_none=5 };
struct Process {
    U id{},rule{},attempt{},generation{},start{},earliest{},latest{},due{},terminal{};
    U principal{}, actor{}, rate_key{}, changes{}, losses{}, capacity{};
    W slot{UINT32_MAX}, subsystem{}, outcome{}, count{};
    B trigger{};
    ProcessPhase phase{ProcessPhase::running};
    bool continued{};
    U care_deadline{},care_units{},care_checkpoint{},care_completed{};
    std::vector<RoleInput> roles;
    std::vector<U> unavailable;
    std::vector<Draw> draws;
    bool operator==(const Process&)const=default;
};
struct ParentSlot {
    W role{},ordinal{};
    U person{}; // zero is an explicit unknown, never an entity
    bool operator==(const ParentSlot&)const=default;
};
struct Newborn {
    U id{},type{},initial{},unit{},profile{},source{},tick{};
    W ordinal{},version{};
    std::array<W,3> slots{};
    std::array<I,3> axes{};
    std::vector<ParentSlot> parents;
    Hash proof{};
    bool operator==(const Newborn&)const=default;
};
// Retained, private publication witness. The terminal and the process own
// the causal request, generation, draws and the complete original roster.
struct BirthCut {
    AgendaKey key{};
    std::optional<AgendaKey> frontier;
    U ordinal{},prefix{},previous_id{},before{},after{},process{},generation{},attempt{};
    U principal{},authority{},provenance{},rule{},n_before{},n_after{},p_before{},p_after{};
    W version{};
    Counts global_before,global_after,local_before,local_after;
    Vector reserved,paid,held_before,used_before,held_after,used_after;
    std::vector<Newborn> siblings;
    Hash binding{},receipt{};
    bool operator==(const BirthCut&)const=default;
};
struct ProcessReceipt {
    U event{}, process{}, generation{};
    ProcessVerb verb{};
    ProcessPhase phase{ProcessPhase::running};
    std::vector<U> created;
    // event remains the completion for material care. request_event is the
    // consent marker, before the independently confirmed activity.
    U request_event{};
    bool operator==(const ProcessReceipt&)const=default;
};
struct Attempt {
    Proposal terms;
    U id{}, latest{};
    bool cancelled{},started{},stock_held{};
    Vector held;
    bool operator==(const Attempt&)const=default;
};
struct Wake {
    U due{}, process{}, generation{};
    B kind{1}; // 1 resolution, 2 care deadline
    auto operator<=>(const Wake&)const=default;
};
// The private state is copied before every operation. Every record has an
// actual Timeline terminal ID; plans are not births, members or live balance.
enum class CohortVerb : B { materialize=8, shift=9, death=10 };
struct CohortCommand {
    CohortVerb verb{};
    SegmentKey segment;
    U principal{},actor{},authority{},provenance{},serial{},quantity{},type{};
    W next_stage{};
    bool operator==(const CohortCommand&)const=default;
};
struct CohortApproval {
    CohortCommand command;
    U tick{},revision{},epoch{};
    Hash binding{};
    bool operator==(const CohortApproval&)const=default;
};
struct CohortReceipt {
    U event{},tick{},before{},after{},prefix{},ordinal{};
    std::optional<AgendaKey> frontier;
    Counts global_before,global_after,local_before,local_after;
    Segment before_segment,after_segment;
    std::optional<Segment> shifted;
    std::vector<U> created;
    struct Identity {
        U id{},type{},profile{},initial{};
        std::array<W,3> slots{UINT32_MAX,UINT32_MAX,UINT32_MAX};
        std::array<I,3> axes{};
        bool operator==(const Identity&)const=default;
    };
    std::vector<Identity> identities;
    Vector charged,held_before,used_before,held_after,used_after;
    Hash binding{};
    bool operator==(const CohortReceipt&)const=default;
};
struct MembershipCommand {
    U principal{},actor{},authority{},provenance{},serial{},person{},from{},to{};
    bool operator==(const MembershipCommand&)const=default;
};
struct MembershipApproval {
    MembershipCommand command;
    U type{},tick{},revision{},epoch{},prefix{},previous_id{},last_publication{};
    std::optional<AgendaKey> frontier;
    Hash binding{};
    bool operator==(const MembershipApproval&)const=default;
};
// Retain the request at the actual priority-2 key. Neither a later rate
// nor the last outcome on the process can reconstruct a previous act.
enum class Cancellation : B { none, voluntary, horizon, control, care };
struct ProcessCut {
    AgendaKey key{};
    std::optional<AgendaKey> frontier;
    U ordinal{},prefix{},previous_id{},revision{},attempt{},process{},generation{},next_generation{};
    U principal{},actor{},authority{},provenance{},serial{},rule{},cause{};
    W version{};
    ProcessVerb marker{};
    B kind{},change{},observed_trigger{},effective_trigger{};
    Cancellation cancellation{};
    U control{},through{},earliest{},latest{},due{},checkpoint{},completed{};
    std::optional<RateBinding> rate;
    W outcome{},quantity{};
    std::vector<Draw> draws;
    Hash binding{};
    bool operator==(const ProcessCut&)const=default;
};
struct ProcessState {
    std::map<U,ProcessCut> events;
    std::map<U,Attempt> attempts;
    std::map<U,Process> processes;
    std::map<std::pair<U,U>,std::pair<ProcessCommand,ProcessReceipt>> dedup;
    std::map<std::pair<U,U>,ProcessApproval> history;
    // Each subject owns a simultaneous bound across rules. Attempt IDs
    // are replaced with process IDs on start, preserving causal ordering.
    struct Affected {
        std::set<U> proposals,running;
        bool operator==(const Affected&)const=default;
    };
    std::map<U,Affected> affected;
    std::map<SegmentKey,U> segment_reserved;
    std::set<Wake> wakes;
    struct CohortBirth {
        Segment segment;
        U process{},generation{},rule{},tick{},prefix{};
        W version{};
        Counts before,after,local_before,local_after;
        Vector charged,death_right;
        Hash authority{};
        // Exact publication position, including immediate start and
        // resolutions that yield no segment (stored in aggregate_nonbirths).
        AgendaKey key{};
        std::optional<AgendaKey> frontier;
        U ordinal{},previous_id{},revision_before{},revision_after{},attempt{},cause{},generation_after{};
        U pending_before{},pending_after{};
        B trigger{};
        W outcome{},quantity{};
        Proposal terms;
        Vector reserved_before,reserved_after,held_before,used_before,held_after,used_after;
        // Owner{8,1,0} has exactly these four peak dimensions. Retain
        // their exact values without copying two full budget vectors.
        struct CarePeak {
            U semantic{},work{},participants{},dependencies{};
            [[nodiscard]] Vector vector()const noexcept{
                Vector result;result[Dim::semantic]=semantic;result[Dim::work]=work;
                result[Dim::participants]=participants;result[Dim::dependencies]=dependencies;
                return result;
            }
            bool operator==(const CarePeak&)const=default;
        };
        // Nullopt denotes absence, not a zero-valued retained right.
        std::optional<CarePeak> care_before,care_after;
        bool operator==(const CohortBirth&)const=default;
    };
    std::map<std::pair<U,U>,std::pair<CohortApproval,CohortReceipt>> cohort_operations;
    std::map<U,CohortBirth> cohorts; // immutable origin keyed by actual terminal
    std::map<U,CohortBirth> aggregate_nonbirths; // null outcome or continuation, no segment
    struct Movement {
        MembershipApproval approval;
        U ordinal{},prefix{},previous_id{},tick{},revision{},person{},type{},from{},to{};
        Hash binding{};
        std::optional<AgendaKey> frontier;
        Counts global_before,global_after,from_before,from_after,to_before,to_after;
        Vector owned_before,owned_after,held_before,held_after,used_before,used_after;
        bool operator==(const Movement&)const=default;
    };
    std::map<std::pair<U,U>,U> membership_operations;
    std::map<U,Movement> movements; // nonterminal P03 publication ordinal

    std::map<U,BirthCut> births; // keyed by the unique resolution event
    U nonterminal_publications{};
    bool available(std::pair<U,U> key,U limit)const noexcept{
        return !dedup.contains(key)&&!membership_operations.contains(key)&&!cohort_operations.contains(key)&&
            dedup.size()+membership_operations.size()+cohort_operations.size()<limit;
    }
    [[nodiscard]] std::optional<U> publication_ordinal(U prefix)const noexcept{
        if(nonterminal_publications>=infinite-prefix)return {};
        return prefix+nonterminal_publications+1;
    }
    std::map<U,U> unit_pending;
    U total_pending{};
    bool operator==(const ProcessState&)const=default;
    void swap(ProcessState& b) noexcept {
        events.swap(b.events);membership_operations.swap(b.membership_operations);
        attempts.swap(b.attempts);processes.swap(b.processes);dedup.swap(b.dedup);
        history.swap(b.history);affected.swap(b.affected);segment_reserved.swap(b.segment_reserved);
        births.swap(b.births);std::swap(nonterminal_publications,b.nonterminal_publications);
        wakes.swap(b.wakes);cohorts.swap(b.cohorts);aggregate_nonbirths.swap(b.aggregate_nonbirths);movements.swap(b.movements);cohort_operations.swap(b.cohort_operations);unit_pending.swap(b.unit_pending);
        std::swap(total_pending,b.total_pending);
    }
};
}
