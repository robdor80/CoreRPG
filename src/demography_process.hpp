#pragma once
#include "demography_internal.hpp"
#include <set>

namespace corerpg::psych::detail::demography {
struct RoleInput { W role{},ordinal{}; U person{}; bool operator==(const RoleInput&)const=default; };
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
struct ProcessState {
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
    std::set<Wake> wakes;
    std::map<U,Vector> children; // only aggregate plans until P03.5
    std::map<U,BirthCut> births; // keyed by the unique resolution event
    U nonterminal_publications{};
    std::map<U,U> unit_pending;
    U total_pending{};
    bool operator==(const ProcessState&)const=default;
    void swap(ProcessState& b) noexcept {
        attempts.swap(b.attempts);processes.swap(b.processes);dedup.swap(b.dedup);
        history.swap(b.history);affected.swap(b.affected);
        births.swap(b.births);std::swap(nonterminal_publications,b.nonterminal_publications);
        wakes.swap(b.wakes);children.swap(b.children);unit_pending.swap(b.unit_pending);
        std::swap(total_pending,b.total_pending);
    }
};
}
