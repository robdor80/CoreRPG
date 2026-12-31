#pragma once
#include "demography_internal.hpp"
#include "psychology_internal.hpp"

namespace corerpg::psych::detail::demography {
// Unsigned fixed-width integral account fixture. Other kinds/validators must
// have an audited adapter and cannot enter this private stage by default.
struct Account { U id{}; std::string property,unit; U value{},min{},max{}; };
struct StockKey { U id{};std::string property,unit;auto operator<=>(const StockKey&)const=default; };
struct StockRight { StockKey debit,credit;U amount{}; };
class StockBook {
    struct Row {Account account;U debit{},credit{};};
    std::map<StockKey,Row> rows_;
    std::map<Owner,StockRight> rights_;
public:
    void swap(StockBook& b) noexcept { rows_.swap(b.rows_); rights_.swap(b.rights_); }
    bool insert(Account);
    bool reserve(Owner,const StockRight&);
    bool hold(const StockKey&,U,bool credit); // dry-run on a disposable copy
    bool spend(Owner); // committed source only; deterministic no borrowing
    bool edit(const StockKey&,U value); // cannot spend the reserved extremes
    const Account* account(const StockKey&)const noexcept;
};
// A closed authority for the private fixture. No per-ID callbacks, mutable
// grant or disclosure can alter eligibility for the immutable type table.
AgendaAuthorization closed_fixture_authorize() noexcept;
typed::CompositeValidator closed_fixture_validator() noexcept;
struct TypeBinding { U ordinal{};std::string key; };
class ClosedAuthority final : public bonds::Authority {
    Catalog catalog_; Lineage lineage_; std::vector<TypeBinding> types_;
    Hash digest_; U generation_;
    Bytes descriptor_,manifest_;
    std::map<U,U> owners_;
    std::vector<development::Profile> profiles_;
    U binding_bytes_{};
public:
    ClosedAuthority(Catalog,Lineage,U generation,std::vector<TypeBinding>,const typed::detail::State&,
                    std::span<const B> prefix,const bonds::CoreVitalPolicy&,
                    std::vector<development::Profile> profiles={});
    const Bytes& manifest()const noexcept{return manifest_;}
    U binding_bytes()const noexcept{return binding_bytes_;}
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
struct RoleInput { W role{},ordinal{}; U person{}; bool operator==(const RoleInput&)const=default; };
struct Proposal {
    U rule{},unit{},principal{},actor{},authority{},provenance{};
    std::vector<RoleInput> roles;
    U serial{};
    bool operator==(const Proposal&)const=default;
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
};
[[nodiscard]] bool clean_cut(const TimelineSnapshot&) noexcept;
[[nodiscard]] std::optional<Vector> exit_cost(U unit_bytes,U auth,bool counted,bool crossing=false) noexcept;
[[nodiscard]] std::optional<Vector> scale_plan(const Catalog&,const AgendaConfig&,U population,U possible,U unit_bytes,U dev_binding);
// Use Core's actual V2 source and control on a disposable candidate. This
// private stage is never reachable from Campaign's public API and cannot be
// saved/restored as P03. The phase-gated production entry remains disabled.
class Stage {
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
    Stage(std::unique_ptr<Campaign>,std::shared_ptr<const ClosedAuthority>,const bonds::Config&,Balance,Budget,StockBook,
          std::map<U,Vector>,std::map<U,Vector>);
    [[nodiscard]] std::unique_ptr<Campaign> clone()const;
public:
    static std::unique_ptr<Stage> open(std::unique_ptr<Campaign>,std::shared_ptr<const ClosedAuthority>,
       const bonds::Config&,std::span<const Member>,Vector caps,Vector used,U authentication_bytes,
       std::shared_ptr<const ConsentRegistry> registry={});
    const Balance& balance()const noexcept{return balance_;}
    const Budget& budget()const noexcept{return budget_;}
    U now()const{return core_->now();}
    U epoch()const{return epoch_;}
    U revision()const{return Root::inspect(*core_).world.revision();}
    U last()const{return core_->last_agenda_id();}
    // This is a digest of the *legacy Core candidate*, not a DMP proof.
    Hash core_digest()const{return sha256(core_->serialize_once());}
    [[nodiscard]] AdmissionDecision assess(std::span<const Proposal>)const;
    bool move(U person,U unit);
    bool fatal_source(const AgendaRequest&);
    bool fatal_control(U person);
    bool ack(const AgendaRequest&)const;
};
}
