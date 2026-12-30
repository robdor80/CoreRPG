#include "demography_stage.hpp"
#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include <algorithm>
#include <stdexcept>
namespace corerpg::psych::detail::demography {
namespace {
bool fixture_domain(const typed::CompositeValidation&) noexcept { return true; }
Owner holder(U id){return {1,id,0};}
bool vital_authorize(const WorldState&,const AgendaRequest& req,const AgendaRecord*)noexcept {
    // At the real core entry the sealed VitalRule and vital_intent also check
    // actor, exact accounts, amount, properties, cause and revision.
    // No voluntary or read grant is part of this structural adapter.
    const auto* t=std::get_if<AgendaTransfer>(&req.payload);
    return t&&t->principal==12&&t->authority==7&&t->provenance==97&&
       t->debit=="stock"&&t->credit=="stock"&&t->magnitude==1&&
       (t->action_kind==701||t->action_kind==702||t->action_kind==703);
}
std::optional<Account> stock_account(const Root& root,U id,std::string_view property) {
    const auto* person=root.state().entity(EntityId{id});if(!person)return {};
    const auto* p=root.state().profile.schema.find_property({person->type,typed::PropertyId{property}});
    const auto* spec=p?std::get_if<typed::ScalarSpec>(&p->value):nullptr;
    const auto* num=spec?std::get_if<typed::UnsignedSpec>(spec):nullptr;
    if(!num||p->presence!=typed::Presence::required||p->mutability!=typed::Mutability::effect_mutable)return {};
    const auto* record=root.state().property({EntityId{id},typed::PropertyId{property}});
    const auto* scalar=record?std::get_if<typed::ScalarValue>(&record->value):nullptr;
    const auto* value=scalar?std::get_if<typed::UnsignedValue>(scalar):nullptr;
    if(!value||value->unit!=num->unit)return {};
    return Account{id,std::string(property),std::string(num->unit.value()),value->amount.value(),num->min.value(),num->max.value()};
}
StockKey stock_key(const Account& a){return {a.id,a.property,a.unit};}
bool shape(const bonds::CoreVitalPolicy& p,const Catalog& c) {
    if(p.service.value()!=c.source||p.subsystem||p.threshold||p.rules.size()!=3)return false;
    for(const auto& r:p.rules)if(r.principal!=12||r.authority!=7||r.provenance!=97||r.magnitude!=1||
       r.debit!="stock"||r.credit!="stock"||r.cause<1||r.cause>3||
       r.action!=(r.cause==1?703U:r.cause==2?701U:702U)||r.subject_source!=(r.cause!=3))return false;
    return permits(c,12,c.source,7,97,512,0,0,false,true);
}
}
AgendaAuthorization closed_fixture_authorize() noexcept { return vital_authorize; }
typed::CompositeValidator closed_fixture_validator() noexcept { return fixture_domain; }
bool StockBook::insert(Account a){
    if(!a.id||a.property.empty()||a.unit.empty()||a.min>a.value||a.value>a.max)return false;
    auto key=stock_key(a);return rows_.emplace(std::move(key),Row{std::move(a),0,0}).second;
}
const Account* StockBook::account(const StockKey& k)const noexcept{
    const auto i=rows_.find(k);return i==rows_.end()?nullptr:&i->second.account;
}
bool StockBook::reserve(Owner owner,const StockRight& r){
    if(!owner.kind||!owner.id||!r.amount||r.debit==r.credit||rights_.contains(owner))return false;
    auto a=rows_.find(r.debit),b=rows_.find(r.credit);
    if(a==rows_.end()||b==rows_.end()||r.debit.unit!=r.credit.unit)return false;
    auto& x=a->second;auto& y=b->second;
    if(r.amount>x.account.value-x.account.min-x.debit||r.amount>y.account.max-y.account.value-y.credit)return false;
    rights_.emplace(owner,r);x.debit+=r.amount;y.credit+=r.amount;return true;
}
bool StockBook::spend(Owner owner){
    const auto i=rights_.find(owner);if(i==rights_.end())return false;
    auto& a=rows_.at(i->second.debit);auto& b=rows_.at(i->second.credit);
    auto n=i->second.amount;a.account.value-=n;b.account.value+=n;a.debit-=n;b.credit-=n;
    rights_.erase(i);return true;
}
bool StockBook::edit(const StockKey& k,U value){
    auto i=rows_.find(k);if(i==rows_.end())return false;
    auto& r=i->second;
    if(value<r.account.min||value>r.account.max||r.debit>value-r.account.min||r.credit>r.account.max-value)return false;
    r.account.value=value;return true;
}
ClosedAuthority::ClosedAuthority(Catalog c,Lineage l,U generation,std::vector<TypeBinding> types)
    :catalog_(std::move(c)),lineage_(l),types_(std::move(types)),generation_(generation){
    const auto bytes=encode(catalog_);
    if(!generation||!bytes||types_.size()!=catalog_.types.size())throw std::invalid_argument("demography catalog");
    for(std::size_t n=0;n<types_.size();++n){
        if(types_[n].ordinal!=catalog_.types[n].id||types_[n].key.empty()||
          std::ranges::count(types_,types_[n].key,&TypeBinding::key)!=1)throw std::invalid_argument("demography type binding");
    }
    digest_=sha256(*bytes);
}
const Type* ClosedAuthority::classify(typed::TypeId type)const noexcept{
    const auto at=std::ranges::find(types_,type.value(),[](const TypeBinding& t)->std::string_view{return t.key;});
    return at==types_.end()?nullptr:catalog_.type(at->ordinal);
}
bool ClosedAuthority::member(EntityId id,typed::TypeId type)const noexcept{
    const auto* t=classify(type);return id.is_valid()&&id.value()<=catalog_.max_id&&t&&t->cls!=0;
}
bool ClosedAuthority::admit_development(Lineage l,const development::Admission& a)const noexcept{
    // The full typed identity is checked by preflight and Core. This private
    // fixture does not authorize dynamic births or new IDs.
    return available(l)&&a.owner.is_valid()&&a.owner.value()!=catalog_.source&&
      a.owner.value()<=catalog_.max_id&&std::ranges::any_of(catalog_.types,[&](const Type& t){return t.cls==2&&t.dev==a.profile;});
}
AdmissionDecision assess(const Catalog& c,const Balance& balance,const Proposal& p,const Vector& used,const Vector& held,const Vector& cap,
                         std::span<const Branch> branches,U effective,U terminal,U deadline,U living,U future) noexcept{
    if(!(c.flags&4)||!permits(c,p.principal,p.actor,p.authority,p.provenance,1,p.unit,p.rule,true,false)||
       !permits(c,p.principal,p.actor,p.authority,p.provenance,2,p.unit,p.rule,true,false))return {};
    const auto* r=c.rule(p.rule);if(!r||p.unit!=r->unit||p.roles.size()>64||!c.open)return {};
    for(std::size_t n=0;n<p.roles.size();++n){
        const auto& x=p.roles[n];
        if(!x.consent||!x.person||(n&&std::tie(p.roles[n-1].role,p.roles[n-1].ordinal)>=std::tie(x.role,x.ordinal)))return {};
        const auto& roles=r->roles;const auto role=std::ranges::find(roles,x.role,&Role::id);
        if(role==roles.end()||role->kind!=1||x.ordinal>=role->max)return {};
        if(std::ranges::count(p.roles,x.person,&RoleInput::person)!=1)return {};
        const auto* m=balance.member(x.person);
        if(!m||m->life!=1||m->source||m->unit!=p.unit||!std::ranges::binary_search(role->allowed,m->type))return {};
    }
    for(const auto& role:r->roles){
        auto n=std::ranges::count(p.roles,role.id,&RoleInput::role);
        if(n<role.min||n>role.max)return {};
        W ord=0;for(const auto& p0:p.roles)if(p0.role==role.id&&p0.ordinal!=ord++)return {};
    }
    const auto cost=maximum(branches);
    if(!cost||!admissible(used,held,*cost,cap)||r->children>infinite-future||
       !horizon(effective,0,terminal,deadline,living,future+r->children))return {};
    // Still block irreversible start: P03.3–.6 writers/reader are not available.
    return {true,false};
}
Stage::Stage(std::unique_ptr<Campaign> core,std::shared_ptr<const ClosedAuthority> a,const bonds::Config& c,
    Balance b,Budget budget,StockBook stock,std::map<U,Vector> s,std::map<U,Vector> h):
    core_(std::move(core)),authority_(std::move(a)),config_(c),balance_(std::move(b)),budget_(std::move(budget)),
    stock_(std::move(stock)),controls_(std::move(h)),sources_(std::move(s)){}
std::unique_ptr<Campaign> Stage::clone()const {
    Bytes bytes;auto cert=Root::checkpoint(*core_,bytes);if(!cert)return {};
    auto copy=std::make_unique<Campaign>();
    if(Root::restore_bonds(*copy,bytes,config_,cert)!=CampaignArchiveStatus::success)return {};
    return copy;
}
std::unique_ptr<Stage> Stage::open(std::unique_ptr<Campaign> core,std::shared_ptr<const ClosedAuthority> a,const bonds::Config& cfg,
    std::span<const Member> members,Vector cap,Vector used,U auth){
    if(!core||!a||!auth)return {};
    const auto& root=Root::inspect(*core);const auto& cat=a->catalog();
    // Only the closed fixture subset is supported here. Arbitrary callbacks,
    // missing custody, nonempty inherited work and unsupported anchor/DEV
    // shapes are rejected before exposing a demography balance.
    if(!root.domain_vital()||!root.seal||root.seal->authority!=a||!a->available(cfg.lineage)||
       root.seal->generation!=a->generation()||root.seal->lineage!=cfg.lineage||
       root.policy().authorize!=vital_authorize||!shape(*root.seal->vital,cat)||
       bool(cat.flags&16)!=cfg.independent_vital||bool(cat.flags&8)!=bool(root.development_state)||
       root.development_state||root.development_pending||root.vital_pending()||root.blocked()||core->usage().pending||
       !root.world.populations().empty()||!root.world.population_memberships().empty()||
       members.size()!=root.state().entities.size()||root.world.entity_count()>cat.max_id||
       root.state().profile.validator||root.state().profile.validator_id!=77||root.state().profile.validator_version!=1||
       root.state().profile.composite_validator!=fixture_domain||
       root.state().profile.admission||!root.state().profile.schema.schema().conservation.empty()||
       !root.seal->modes.empty())return {};
    const auto& schema=root.state().profile.schema.schema();
    if(schema.types.size()!=cat.types.size())return {};
    for(const auto& type:schema.types)if(!a->classify(type.id))return {};
    const auto snapshot=root.timeline.snapshot();
    if(!snapshot.agenda||snapshot.agenda->entry_bytes>16*MiB)return {};
    const auto effective=caps(cat,*snapshot.agenda,core->last_agenda_id(),root.world.revision());
    for(std::size_t n=0;n<dimensions;++n)if(effective.values[n])
        cap.values[n]=std::min(cap.values[n],effective.values[n]);
    U death_cap=0;for(const auto& unit:cat.units){
        if(unit.deaths>infinite-death_cap)return {};
        death_cap+=unit.deaths;
    }
    cap[Dim::deaths]=std::min(cap[Dim::deaths],death_cap);
    const auto u0=core->usage();
    if(u0.root_charge>64*MiB||u0.origins>32*MiB)return {};
    // Baseline from the real legacy candidate, not an arbitrary zero.
    auto base=layout({0,u0.root_charge,u0.origins,0,0,0,0,0,
       snapshot.agenda->reserved_streams,snapshot.agenda->entry_bytes,false});
    if(!base)return {};
    for(auto dim:{Dim::typed_bytes,Dim::origin_bytes,Dim::root,Dim::generation,Dim::streams})
        used[dim]=std::max(used[dim],(*base)[dim]);
    used[Dim::entities]=std::max<U>(used[Dim::entities],root.world.entity_count());
    used[Dim::members]=std::max<U>(used[Dim::members],members.size());
    used[Dim::properties]=std::max<U>(used[Dim::properties],root.state().properties.size());
    used[Dim::collections]=std::max<U>(used[Dim::collections],root.state().collection_items);
    if(!fits(used,cap)||cap[Dim::agenda]>snapshot.agenda->entry_bytes||
       cap[Dim::origin_bytes]>32*MiB||cap[Dim::custody]>cat.custody||
       cap[Dim::typed_bytes]>64*MiB||cap[Dim::root]>snapshot.agenda->limits.max_bytes||cap[Dim::generation]>128*MiB)return {};
    U live=0;
    for(const auto& m:members){
        const auto* e=root.state().entity(EntityId{m.id});if(!e)return {};
        const auto* t=a->classify(e->type);
        const auto* life=root.ledger.lives.get(m.id);
        if(!t||t->id!=m.type||static_cast<B>(e->lifecycle)!=m.life||bool(life)!=bool(t->cls)||
          (life&&*life!=e->lifecycle))return {};
        if(t->cls&&m.life!=3){if(!bonds::supports_member(*root.seal->vital,root.state(),EntityId{m.id})||
            t->vital!=4||t->vital_version!=1)return {};
            ++live;}
        if(root.development_state&&bool(root.development_state->rows.contains(EntityId{m.id}))!=(t->cls==2))return {};
    }
    if(!horizon(core->now(),0,core->now(),infinite,live,0))return {};
    auto balance=Balance::seal(cat,members,{},{});if(!balance)return {};
    Budget budget(cap,used);StockBook stock;std::map<U,Vector> source,control;
    const auto svc=stock_account(root,cat.source,"stock");if(!svc||!stock.insert(*svc))return {};
    // Subtract the actual pre-funded agenda legs from the base before adding
    // the full owner vectors: no H1 charge is counted twice.
    const U actual=core->usage().agenda_charge;
    if(live>infinite/273||live*273>actual||used[Dim::agenda]!=actual-live*273)return {};
    for(const auto& m:members){
        if(!cat.type(m.type)->cls||m.life==3)continue;
        const auto a0=stock_account(root,m.id,"stock");if(!a0||!stock.insert(*a0)||!stock.reserve(holder(m.id),{stock_key(*a0),stock_key(*svc),1}))return {};
        const U witness=2*(8+4+a0->property.size()+4+a0->unit.size()+2+18+32);
        Leg s{};s.selector=1;s.agenda=28+91+2*a0->property.size()+36;s.witness_bytes=witness;s.authentication=auth;s.direct=8;
        s.work=1;s.physical=1;s.revisions=1;s.terminal=1;s.ids=1;
        Leg h{};h.selector=2;h.agenda=108;h.authentication=auth;h.work=1;h.semantic=1;h.revisions=1;h.terminal=1;h.ids=1;h.deaths=m.unit?1:0;
        const auto sc=charge(s),hc=charge(h);const auto combined=sc&&hc?add(*sc,*hc):std::nullopt;
        if(!combined||!budget.reserve(holder(m.id),*combined))return {};
        source.emplace(m.id,*sc);control.emplace(m.id,*hc);
    }
    return std::unique_ptr<Stage>(new Stage(std::move(core),std::move(a),cfg,std::move(*balance),std::move(budget),
        std::move(stock),std::move(source),std::move(control)));
}
bool Stage::move(U person,U unit) {
    // Private membership only. The physical exit remains prepaid even
    // outside; the accrued demographic D reserve follows current membership.
    auto candidate=balance_;if(!candidate.move(person,unit))return false;
    const auto s=sources_.find(person),h=controls_.find(person);
    if(s==sources_.end()||h==controls_.end())return false;
    auto control=h->second;control[Dim::deaths]=unit?1:0;
    auto total=add(s->second,control);auto budget=budget_;
    if(!total||!budget.replace(holder(person),*total))return false;
    balance_.swap_same_catalog(candidate);budget_.swap(budget);h->second=control;return true;
}
bool Stage::fatal_source(const AgendaRequest& req) {
    const auto& root=Root::inspect(*core_);const auto origin=root.vital_intent(req);
    if(root.vital_pending()||!origin||origin->cause!=1||req.key.due!=core_->now()||req.key.id!=last()+1||!req.causes.empty()||req.lifecycle)return false;
    const U id=origin->subject.value();auto s=sources_.find(id),h=controls_.find(id);
    if(s==sources_.end()||h==controls_.end())return false;
    auto b=balance_;auto budget=budget_;auto stock=stock_;auto candidate=clone();
    if(!candidate||!b.source(id,req.key.id)||!budget.consume(holder(id),s->second,h->second)||!stock.spend(holder(id)))return false;
    const auto result=Root::confirm_terminal(*candidate,req,{});
    if(result.status!=TimelineStatus::completed)return false;
    const auto& next=Root::inspect(*candidate);const auto* proof=next.timeline.find(req.key.id);
    if(!proof||proof->receipt.revision_after!=proof->receipt.revision_before+1||!next.vital_origin(*proof)||!next.vital_pending()||next.vital_pending()->request.key.id!=req.key.id)return false;
    for(U account:{id,authority_->catalog().source}){
        auto row=stock_account(next,account,"stock");
        if(!row||!stock.account(stock_key(*row))||stock.account(stock_key(*row))->value!=row->value)return false;
    }
    core_.swap(candidate);balance_.swap_same_catalog(b);budget_.swap(budget);stock_.swap(stock);sources_.erase(s);return true;
}
bool Stage::fatal_control(U person) {
    const auto* member=balance_.member(person);auto h=controls_.find(person);
    if(!member||member->life==3||!member->source||h==controls_.end()||sources_.contains(person)||core_->now()==infinite)return false;
    auto b=balance_;auto budget=budget_;auto candidate=clone();
    if(!candidate||!b.control(person,member->source)||!budget.consume(holder(person),h->second,{}))return false;
    // The source is already confirmed; no second authorization or ordinary
    // agenda budget is consumed. Check the real control in the resulting root.
    if(candidate->advance(core_->now()+1,{}).status!=TimelineStatus::completed)return false;
    const auto& next=Root::inspect(*candidate);
    const auto* unit=next.state().entity(EntityId{person});
    const auto* event=next.timeline.find(candidate->last_agenda_id());
    const auto* fact=corerpg::detail::i6::get<bonds::Fact>(event);
    if(!unit||unit->lifecycle!=typed::Lifecycle::deceased||!fact||!(*fact)||(*fact)->serial!=member->source||
        (*fact)->cause!=1||(*fact)->subjects!=std::vector<U>{person}||event->request.key.priority!=AgendaClass::control||
        event->request.key.due!=core_->now()+1)return false;
    core_.swap(candidate);balance_.swap_same_catalog(b);budget_.swap(budget);controls_.erase(h);return true;
}
bool Stage::ack(const AgendaRequest& req)const{
    auto candidate=clone();if(!candidate)return false;
    const auto before=candidate->serialize_once();
    const auto result=Root::confirm_terminal(*candidate,req,{});
    return result.status==TimelineStatus::no_change&&candidate->serialize_once()==before;
}
}
