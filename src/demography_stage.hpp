#pragma once
#include "demography_internal.hpp"
#include <algorithm>
#include "demography_process.hpp"
#include "psychology_internal.hpp"

namespace corerpg::psych::detail::demography {
// Unsigned fixed-width integral account fixture. Other kinds/validators must
// have an audited adapter and cannot enter this private stage by default.
struct Account { U id{}; std::string property,unit; U value{},min{},max{}; bool operator==(const Account&)const=default; };
struct StockKey { U id{};std::string property,unit;auto operator<=>(const StockKey&)const=default; };
struct StockRight { StockKey debit,credit;U amount{};bool operator==(const StockRight&)const=default; };
class StockBook {
    struct Row {Account account;U debit{},credit{};bool operator==(const Row&)const=default;};
    struct Future {
        StockKey credit;
        U initial{},type{},debit_value{},count{};
        bool operator==(const Future&)const=default;
    };
    std::map<Owner,Future> future_;
    std::map<StockKey,Row> rows_;
    std::map<Owner,StockRight> rights_;
public:
    void swap(StockBook& b) noexcept { rows_.swap(b.rows_); rights_.swap(b.rights_);future_.swap(b.future_); }
    bool operator==(const StockBook&)const=default;
    bool reserve_future(Owner,const Catalog&,const Rule&,U count);
    bool convert(Owner,const Catalog&,const Rule&,std::span<const Account>);
    bool settle_future(Owner,const Catalog&,const Rule&,U count);
    U reserved_credit(const StockKey& k)const {return rows_.at(k).credit;}
    bool insert(Account);
    bool reserve(Owner,const StockRight&);
    bool hold(const StockKey&,U,bool credit); // dry-run on a disposable copy
    bool release(Owner);
    bool spend(Owner); // committed source only; deterministic no borrowing
    bool edit(const StockKey&,U value); // cannot spend the reserved extremes
    const Account* account(const StockKey&)const noexcept;
};
// A closed authority for the private fixture. No per-ID callbacks, mutable
// grant or disclosure can alter eligibility for the immutable type table.
AgendaAuthorization closed_fixture_authorize() noexcept;
AgendaAuthorization closed_care_authorize() noexcept;
typed::CompositeValidator closed_fixture_validator() noexcept;
struct TypeBinding { U ordinal{};std::string key; };
// Exact opt-in stage transition for the closed pack, not a universal
// maturation clock. No latent migration or implicit transition.
struct CohortTransition { U profile{};B cls{};W from{},to{};bool operator==(const CohortTransition&)const=default; };
class ClosedAuthority final : public bonds::Authority {
    friend struct SealCodec;
    Catalog catalog_; Lineage lineage_; std::vector<TypeBinding> types_;
    Hash digest_; U generation_;
    Bytes descriptor_,manifest_;
    std::map<U,U> owners_;
    std::vector<development::Profile> profiles_;
    U binding_bytes_{};
    std::vector<RateBinding> rates_;
    Hash physiology_{};
    std::vector<CapacityGate> gates_;
    std::vector<Segment> initial_segments_;
    std::vector<Legacy> initial_legacy_;
    std::vector<CohortTransition> transitions_;
    std::vector<Member> initial_members_;
    std::vector<PopulationMembership> initial_memberships_;
public:
    ClosedAuthority(Catalog,Lineage,U generation,std::vector<TypeBinding>,const typed::detail::State&,
                    std::span<const B> prefix,const bonds::CoreVitalPolicy&,
                    std::vector<development::Profile> profiles={}, std::vector<RateBinding> rates={}, Hash physiology={},
                    std::vector<CapacityGate> gates={},std::vector<Segment> initial_segments={},
                    std::vector<Legacy> initial_legacy={},std::vector<CohortTransition> transitions={},
                    std::vector<Member> initial_members={},std::vector<PopulationMembership> initial_memberships={});
    bool allows_shift(const SegmentKey& s,W to)const noexcept{
        return std::ranges::find(transitions_,CohortTransition{s.profile,s.cls,s.stage,to})!=transitions_.end();
    }
    bool matches_population(std::span<const Segment> s,std::span<const Legacy> l,
                            std::span<const Member> members,std::span<const PopulationMembership> memberships)const noexcept{
        return std::ranges::equal(s,initial_segments_)&&std::ranges::equal(l,initial_legacy_)&&
            std::ranges::equal(members,initial_members_)&&std::ranges::equal(memberships,initial_memberships_);
    }
    std::span<const CapacityGate> gates()const noexcept{return gates_;}
    const Bytes& manifest()const noexcept{return manifest_;}
    U binding_bytes()const noexcept{return binding_bytes_;}
    const Hash& physiology()const noexcept{return physiology_;}
    std::span<const development::Profile> profiles()const noexcept{return profiles_;}
    [[nodiscard]] const RateBinding* rate(U key)const noexcept;
    [[nodiscard]] std::optional<std::pair<I,I>> progress(const Rule&, U key)const noexcept;

    bool matches(const typed::detail::State&)const noexcept;
    const Catalog& catalog()const noexcept{return catalog_;}
    const Hash& digest()const noexcept{return digest_;}
    U generation()const noexcept{return generation_;}
    const Type* classify(typed::TypeId)const noexcept;
    bool available(Lineage l)const noexcept override{return l==lineage_;}
    bool member(EntityId,typed::TypeId)const noexcept override;
    bool permits(Lineage,AgendaKey,EntityId,const bonds::Bond&,bool)const noexcept override{return false;}
    bool organization_allowed(Lineage,const AgendaRequest&,bool)const noexcept override{return false;}
    bool verifies(Lineage,AgendaKey,EntityId,const bonds::Vital&,bool)const noexcept override{return false;}
    bool admit_development(Lineage,const development::Admission&)const noexcept override;
    bool read_vital_receipt(Lineage l,const AgendaRequest& r)const noexcept override{return available(l)&&r.actor.value()==catalog_.source;}
};
struct AdmissionDecision { bool eligible{}; bool may_start{}; Vector maximum{}; };
struct Approval {
    Proposal intent;
    std::vector<U> consenting;
    U tick{},revision{},epoch{};
    Hash authority{};
};
// Trusted fixture boundary. Only an immutable grant for this exact intent
// and state may be used. No public deserialization or caller boolean.
struct ConsentRegistry {
    virtual ~ConsentRegistry()=default;
    virtual const Approval* lookup(U principal,U serial)const noexcept=0;
    // Current right to the exact private receipt, independent of consent.
    virtual bool read_receipt(const ProcessCommand&,const Hash&)const noexcept{return false;}
    virtual const ProcessApproval* process(U,U)const noexcept{return nullptr;}
    virtual const MembershipApproval* membership(U,U)const noexcept{return nullptr;}
    virtual bool read_membership(const MembershipCommand&,const Hash&)const noexcept{return false;}
    virtual const CohortApproval* cohort(U,U)const noexcept{return nullptr;}
    virtual bool read_cohort(const CohortCommand&,const Hash&)const noexcept{return false;}
};
[[nodiscard]] bool clean_cut(const TimelineSnapshot&) noexcept;
[[nodiscard]] std::optional<Vector> exit_cost(U unit_bytes,U auth,bool counted,bool crossing=false) noexcept;
[[nodiscard]] std::optional<Vector> scale_plan(const Catalog&,const AgendaConfig&,U population,U possible,U unit_bytes,U dev_binding);
// Use Core's actual V2 source and control on a disposable candidate. This
// private stage is never reachable from Campaign's public API and cannot be
// persisted after publication yet. SealCodec handles private initial cuts only.
// Upper bounds for one closed material care session (including expiry).
struct CareCost {
    static constexpr U semantic=8, physical=14, work=22, revisions=2, pending=2;
};
struct BirthPlan {
    Vector paid,source,control,crossing,total;
};
std::optional<BirthPlan> birth_plan(const ClosedAuthority&,const Rule&,U count);
bool settle_crossings(const Campaign&,Budget&,U previous);
std::optional<Account> stock_account_for(const typed::detail::State&,U,std::string_view);
class Stage {
    friend struct SealCodec;
    friend struct ProcessProbe;
    std::unique_ptr<Campaign> core_;
    std::shared_ptr<const ClosedAuthority> authority_;
    std::shared_ptr<const ConsentRegistry> registry_;
    U epoch_{};
    typed::Profile profile_;
    Policy policy_;
    initiative::Catalog initiatives_;
    bonds::Config config_;
    Balance balance_;
    Budget budget_;
    StockBook stock_;
    std::map<U,Vector> controls_;
    std::map<U,Vector> sources_;
    ProcessState cycle_;
    bool process_mode_{};
    struct Population {
        Balance balance;
        std::map<U,Vector> sources,controls;
        explicit Population(const Stage& s):balance(s.balance_),sources(s.sources_),controls(s.controls_){}
        void publish(Stage& s)noexcept{
            balance.swap_same_catalog(s.balance_);sources.swap(s.sources_);controls.swap(s.controls_);
        }
    };
    bool admit_birth(Campaign&,Population&,Budget&,StockBook&,ProcessState&,Process&,Attempt&,
                     const Rule&,BirthCut)const;
    bool refresh_care_peak(const ProcessState&,Budget&)const;
    bool process_authorized(const ProcessCommand&)const;
    bool capacity(const Campaign&,U rule,W role,U person,bool completion)const;
    std::optional<Vector> loss_peak(const ProcessState&,U person,bool voluntary)const;
    bool index_attempt(ProcessState&,Budget&,const Proposal&,U attempt,U process,bool insert)const;
    bool process_roles(const Proposal&,const Balance&)const;
    bool process_care(Campaign&,Budget&,StockBook&,ProcessState&,Process&,Attempt&,const ProcessCommand&,U& completion)const;
    bool process_horizon(const Campaign&,const ProcessState&,U tick,U additional=0,U prospective=0)const;
    bool process_loss(Campaign&,Population&,Budget&,StockBook&,ProcessState&,U person,U control)const;
    bool process_due(Campaign&,Population&,Budget&,StockBook&,ProcessState&,U tick)const;
    bool process_expire(Campaign&,Budget&,StockBook&,ProcessState&,const std::set<U>& targets,Cancellation,U)const;
    std::optional<U> process_event(Campaign&,ProcessState&,const Proposal&,ProcessVerb,U attempt,U process,
        U generation,U cause,const ProcessCommand*,Cancellation why=Cancellation::none,U context=0)const;
    bool process_resolve(Campaign&,Population&,Budget&,StockBook&,ProcessState&,Process&,B trigger,U cause,U retire_person=0)const;

    Stage(std::unique_ptr<Campaign>,std::shared_ptr<const ClosedAuthority>,const bonds::Config&,Balance,Budget,StockBook,
          std::map<U,Vector>,std::map<U,Vector>);
    [[nodiscard]] std::unique_ptr<Campaign> clone()const;
public:
    static std::unique_ptr<Stage> open(std::unique_ptr<Campaign>,std::shared_ptr<const ClosedAuthority>,
       const bonds::Config&,std::span<const Member>,Vector caps,Vector used,U authentication_bytes,
       std::shared_ptr<const ConsentRegistry> registry={},
       std::span<const Segment> initial_segments={},std::span<const Legacy> initial_legacy={});
    const StockBook& stock()const noexcept{return stock_;}
    const Balance& balance()const noexcept{return balance_;}
    const Budget& budget()const noexcept{return budget_;}
    U now()const{return core_->now();}
    U epoch()const{return epoch_;}
    U revision()const{return Root::inspect(*core_).world.revision();}
    U last()const{return core_->last_agenda_id();}
    // This is a digest of the *legacy Core candidate*, not a DMP proof.
    Hash core_digest()const;
    [[nodiscard]] std::optional<ProcessReceipt> process(const ProcessCommand&);
    [[nodiscard]] std::optional<CohortReceipt> cohort(const CohortCommand&);
    // After an indivisible vital control, independent priority-2/3 work
    // stays queued at now(). Only advance_process may drain that prefix.
    [[nodiscard]] bool process_pending()const;
    [[nodiscard]] bool advance_process(U tick);
    const Process* process_row(U id)const noexcept {
        auto i=cycle_.processes.find(id);return i==cycle_.processes.end()?nullptr:&i->second;
    }
    const ProcessState& processes()const noexcept{return cycle_;}
    const Timeline& process_timeline()const noexcept{return Root::inspect(*core_).timeline;}

    [[nodiscard]] AdmissionDecision assess(std::span<const Proposal>)const;
    // Confirmed publication ordinal. W18 creates no agenda event or attempt.
    [[nodiscard]] std::optional<U> move(const MembershipCommand&);
    bool reversible(const AgendaRequest&);
    bool fatal_source(const AgendaRequest&);
    bool fatal_control(U person);
    bool ack(const AgendaRequest&)const;
};
}
