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
public:
    ClosedAuthority(Catalog,Lineage,U generation,std::vector<TypeBinding>);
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
struct RoleInput { W role{},ordinal{}; U person{}; bool consent{}; };
struct Proposal {
    U rule{},unit{},principal{},actor{},authority{},provenance{};
    std::vector<RoleInput> roles;
};
struct AdmissionDecision { bool eligible{}; bool may_start{}; };
// Only evaluates role membership/authority before lookup, balance and fully
// bounded branch costs. Never publishes a process or acquires future children.
[[nodiscard]] AdmissionDecision assess(const Catalog&,const Balance&,const Proposal&,const Vector& used,const Vector& held,const Vector& cap,std::span<const Branch>,U effective,U terminal,U deadline,U living,U future) noexcept;

// Use Core's actual V2 source and control on a disposable candidate. This
// private stage is never reachable from Campaign's public API and cannot be
// saved/restored as P03. The phase-gated production entry remains disabled.
class Stage {
    std::unique_ptr<Campaign> core_;
    std::shared_ptr<const ClosedAuthority> authority_;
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
       const bonds::Config&,std::span<const Member>,Vector caps,Vector used,U authentication_bytes);
    const Balance& balance()const noexcept{return balance_;}
    const Budget& budget()const noexcept{return budget_;}
    U now()const{return core_->now();}
    U last()const{return core_->last_agenda_id();}
    // This is a digest of the *legacy Core candidate*, not a DMP proof.
    Hash core_digest()const{return sha256(core_->serialize_once());}
    bool move(U person,U unit);
    bool fatal_source(const AgendaRequest&);
    bool fatal_control(U person);
    bool ack(const AgendaRequest&)const;
};
}
