#include "demography_stage.hpp"
#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include <algorithm>

namespace corerpg::psych::detail {
// Called only on a disposable campaign, at the exact terminal that selected
// a live outcome. Campaign::apply supplies the real typed IDs, revision,
// enrollment ledger and source reserves. Never reactivate DEV at birth.
bool Root::demography_birth(Campaign& c,const typed::CompositeTransaction& tx,U profile){
    if(!c.root||!c.root->domain_vital()||!c.root->development_state||tx.action_kind!=15||
       tx.principal!=12||tx.authority!=7||tx.provenance!=97)return false;
    auto& r=*c.root;
    auto& t=r.timeline;
    auto& dev=*r.development_state;
    const auto* spec=dev.profile(profile);
    const auto at=t.terminal_.find(tx.request_id);
    const auto count=tx.effects.size();
    const U first=r.world.entity_count()+1;
    const auto previous=r.admission_cuts.size();
    if(!spec||!count||count>32||at==t.terminal_.end()||t.last_id_!=tx.request_id||
       !t.state_.frontier||*t.state_.frontier!=at->second.request.key||
       !corerpg::detail::i6::demography_cut(at->second.request)||
       at->second.receipt.state!=TimedState::accepted||at->second.request.key.due!=t.now()||
       tx.actor!=r.seal->vital->service||tx.expected_revision!=at->second.receipt.revision_before||
       at->second.receipt.revision_after!=tx.expected_revision||!r.development_allows_admission(dev,count))return false;
    for(const auto& effect:tx.effects)if(!std::holds_alternative<typed::CreateEntity>(effect))return false;
    const auto enrolled=c.apply(tx);
    if(enrolled.status!=typed::StateStatus::ok||enrolled.creation_count!=count||
       c.revision()!=tx.expected_revision+count||r.admission_cuts.size()!=previous+count)return false;
    const U extra=count*development::row_charge;
    if(extra>t.state_.agenda->entry_bytes-t.charged_bytes_-t.reserved_crossings_)return false;
    t.charged_bytes_+=extra;t.state_.development_charge+=extra;
    for(std::size_t n=0;n<count;++n){
        const EntityId id{first+n};
        const auto* e=r.state().entity(id);
        const auto& cut=r.admission_cuts[previous+n];
        const auto* source=r.ledger.source_reserves.get(id.value());
        const development::Admission admission{id,profile,development::Origin::known,tx.request_id,0,{0,0,0}};
        if(enrolled.creations[n].local.key!=n+1||enrolled.creations[n].entity!=id||
           !e||e->type.value()!=spec->type||!r.capable(id)||!source||*source!=165||
           cut.entity!=id.value()||cut.request!=tx.request_id||cut.group_index!=n||cut.group_count!=count||
           !development::valid(*spec,admission)||dev.rows.contains(id))return false;
        development::Row row;
        row.profile=profile;row.source=tx.request_id;row.origin=admission.origin;
        for(unsigned k=0;k<3;++k){
            const auto& axis=spec->axes[k];
            const TemporalIdentity key{id,axis.subsystem};
            if(r.vital_reserved(key)||axis.subsystem>=0xd0000000U)return false;
            const TemporalEnrollment entry{key,{axis.rate,0,axis.maximum,1,true,axis.count,axis.thresholds},0,{}};
            const auto slot=static_cast<std::uint32_t>(t.state_.anchors.size());
            if(t.enroll_temporal(r.world,entry,[](const WorldState&,const TemporalEnrollment&)noexcept{return true;})
                !=TimelineStatus::completed)return false;
            row.slots[k]=slot;
            if(!dev.deadlines.emplace(development::safe_until(0,axis.rate,axis.maximum,t.now()),slot).second)return false;
        }
        if(!dev.rows.emplace(id,row).second)return false;
    }
    t.state_.development_frozen.resize(t.state_.anchors.size());
    if(!dev.covers(t.now())||!r.fits_bonds(r.ledger,t.charged_bytes_-r.ledger.bytes+t.reserved_crossings_,
        t.last_id_+t.reserved_crossings_/corerpg::detail::crossing_charge,c.revision()))return false;
    at->second.receipt.revision_after=c.revision();
    return true;
}
}

namespace corerpg::psych::detail::demography {
namespace {
constexpr U frame=4096; // finite private envelope per child in D and Q
constexpr U typed_child=30; // entity + one unsigned scalar
constexpr U axes=3*136;
U parent_slots(const Rule& rule){
    U n=0;for(const auto& role:rule.roles)if(role.parent)n+=role.max;
    return n;
}
void append(Bytes& bytes,U v){
    for(unsigned n=0;n<8;++n)bytes.push_back(static_cast<B>(v>>(8*n)));
}
Hash witness(const BirthCut& cut,const Process& p,const Newborn& child){
    Bytes bytes(cut.binding.begin(),cut.binding.end());
    for(U v:{cut.ordinal,cut.key.due,cut.key.id,cut.prefix,cut.previous_id,cut.before,cut.after,
             cut.process,cut.generation,cut.attempt,cut.principal,cut.authority,cut.provenance,cut.rule,
             U(cut.version),p.actor,p.principal,U(p.outcome),U(p.trigger),U(p.count),child.id,
             child.type,child.initial,child.unit,child.profile,U(child.version),U(child.ordinal)})append(bytes,v);
    append(bytes,U(cut.key.priority));append(bytes,cut.frontier.has_value());
    if(cut.frontier)for(U v:{cut.frontier->due,U(cut.frontier->priority),cut.frontier->id})append(bytes,v);
    append(bytes,p.roles.size());
    for(auto role:p.roles)for(U v:{U(role.role),U(role.ordinal),role.person})append(bytes,v);
    for(auto v:child.slots)append(bytes,v);
    for(auto v:child.axes)append(bytes,static_cast<U>(v));
    append(bytes,child.parents.size());
    for(auto slot:child.parents)for(U v:{U(slot.role),U(slot.ordinal),slot.person})append(bytes,v);
    append(bytes,p.draws.size());
    for(auto d:p.draws)for(U v:{d.stream,d.ordinal,d.value,d.after})append(bytes,v);
    return sha256(bytes);
}
}
// Plan is evaluated at proposal and again with the actual outcome. No ID,
// transfer, stream or timetable is published by this calculation.
std::optional<BirthPlan> birth_plan(const ClosedAuthority& authority,const Rule& rule,U n){
    const auto& c=authority.catalog();
    const auto* type=c.type(rule.output);
    if(!type)return {};
    const auto profiles=authority.profiles();
    auto profile=std::ranges::find(profiles,type->dev,&development::Profile::id);
    if(profile==profiles.end())return {};
    Vector crossing;
    if(profile->axes[1].count){
        Leg x{};x.act=Act::crossing;x.selector=3;x.agenda=corerpg::detail::crossing_charge;
        x.authentication=64;x.work=x.semantic=x.ids=x.terminal=1;
        const auto cost=charge(x);if(!cost)return {};
        crossing=*cost;crossing[Dim::wakes]=crossing[Dim::crosses]=crossing[Dim::pending]=1;
    }
    const auto* init=c.initial(rule.initial);
    if(!n||n>32||n>rule.children||!init||init->properties.size()!=1||rule.modality>2||
       !permits(c,12,c.source,7,97,8,rule.unit,rule.id,false,false)||
       !permits(c,12,c.source,7,97,32,rule.unit,rule.output,false,false))return {};
    const auto width=init->properties.front().unit.size();
    if(!width||width>255)return {};
    Leg s{};s.act=Act::source;s.selector=1;s.agenda=165;s.witness_bytes=2*(73+width);
    s.authentication=64;s.work=s.physical=s.revisions=s.terminal=s.ids=1;s.direct=8;
    Leg h{};h.act=Act::control;h.selector=2;h.agenda=108;h.authentication=64;
    h.work=h.semantic=4;h.revisions=h.terminal=h.ids=h.deaths=1;
    auto source=charge(s),control=charge(h);
    if(!source||!control)return {};
    (*source)[Dim::credit]=1;
    const auto rights=sequential(*source,*control);if(!rights)return {};
    Vector paid;
    paid[Dim::births]=paid[Dim::living]=paid[Dim::identified]=paid[Dim::entities]=n;
    paid[Dim::members]=paid[Dim::properties]=paid[Dim::candidates]=paid[Dim::revisions]=n;
    paid[Dim::anchors]=3*n;paid[Dim::agenda]=(axes+93)*n;
    paid[Dim::typed_bytes]=typed_child*n;
    paid[Dim::extension]=paid[Dim::custody]=frame*n;
    paid[Dim::metadata]=paid[Dim::origin_bytes]=2*frame*n;
    paid[Dim::root]=paid[Dim::generation]=(2*frame+typed_child)*n;
    paid[Dim::envelope]=(frame+93)*n;
    // Create + property, membership, origin, DEV row, three anchors,
    // vital rights and parent slots. Shared effects include the terminal,
    // process, receipt, two balances, draws, releases and gestation freeze.
    const U slots=parent_slots(rule);
    paid[Dim::physical]=n;paid[Dim::semantic]=9+n*(8+slots+crossing[Dim::crosses]);
    paid[Dim::participants]=n+1;paid[Dim::origin_record]=254+116+73*slots;
    paid[Dim::work]=32+16*slots+n*(48+8*slots);
    if(paid[Dim::physical]>rule.physical||paid[Dim::semantic]>rule.semantic||
       paid[Dim::work]>rule.steps||paid[Dim::origin_record]>frame)return {};
    Vector total=paid;
    for(U i=0;i<n;++i){
        auto next=sequential(total,*rights);if(!next)return {};
        next=sequential(*next,crossing);if(!next)return {};
        total=*next;
    }
    return BirthPlan{paid,*source,*control,crossing,total};
}
// Retire the exact owner of each executed DEV occurrence. The queue
// slot returns to the pool. Actual crossings here have no causal suffix.
bool settle_crossings(const Campaign& core,Budget& budget,U previous){
    const auto& root=Root::inspect(core);
    while(previous<core.last_agenda_id()){
        const auto* event=root.timeline.find(++previous);
        if(!event||event->request.key.priority!=AgendaClass::temporal_crossing)continue;
        const auto& req=event->request;
        const Owner owner{10,req.actor.value(),0};
        const auto* held=budget.reservation(owner);
        if(!held||(*held)[Dim::wakes]!=1||(*held)[Dim::crosses]!=1||(*held)[Dim::pending]!=1||
           !req.causes.empty()||event->receipt.state!=TimedState::accepted||
           !std::holds_alternative<AgendaTemporalCrossing>(req.payload))return false;
        auto paid=*held;
        paid[Dim::wakes]=paid[Dim::pending]=paid[Dim::crosses]=0;
        paid[Dim::agenda]=corerpg::detail::request_size(req)+corerpg::detail::agenda_receipt_size(true);
        if(!budget.consume(owner,paid,{}))return false;
    }
    return true;
}
bool StockBook::convert(Owner owner,const Catalog& c,const Rule& rule,std::span<const Account> children){
    const auto i=future_.find(owner);
    if(i==future_.end()||i->second.count!=children.size())return false;
    const auto right=i->second;
    if(!settle_future(owner,c,rule,0))return false;
    for(const auto& a:children){
        if(a.value!=right.debit_value||!insert(a)||
           !reserve({1,a.id,0},{{a.id,a.property,a.unit},right.credit,1}))return false;
    }
    return true;
}
bool Stage::admit_birth(Campaign& core,Population& pop,Budget& budget,StockBook& stock,ProcessState& state,
                        Process& p,Attempt& attempt,const Rule& rule,BirthCut cut)const{
    const auto& cat=authority_->catalog();
    const auto plan=birth_plan(*authority_,rule,p.count);
    const auto& root=Root::inspect(core);
    const auto* event=root.timeline.find(p.terminal);
    const auto* op=event?corerpg::detail::i6::demography_cut(event->request):nullptr;
    const auto* type=cat.type(rule.output);
    const auto* init=cat.initial(rule.initial);
    const Owner owner{2,attempt.terms.serial,attempt.terms.principal};
    if(!plan||plan->total!=attempt.held||!op||op->process!=p.id||op->generation!=p.generation||
       !type||!init||!root.development_state||!attempt.started||attempt.cancelled||
       p.roles!=attempt.terms.roles||p.attempt!=attempt.id||state.births.contains(p.terminal)||
       p.count>state.total_pending||p.count>state.unit_pending.at(rule.unit)||
       p.count>cat.max_id-root.world.entity_count()||cut.previous_id+1!=p.terminal||
       cut.prefix+1!=root.timeline.terminal_count())return false;
    cut.key=event->request.key;
    if((cut.frontier&&*cut.frontier>=cut.key)||cut.key.priority!=AgendaClass::autonomous||
       cut.key.due!=core.now()||op->kind!=static_cast<B>(rule.modality==2?ProcessVerb::start:
         p.trigger==2||p.trigger==3?ProcessVerb::loss:ProcessVerb::resolve))return false;
    cut.ordinal=cut.prefix+state.nonterminal_publications+1;
    cut.before=core.revision();cut.process=p.id;cut.generation=p.generation;cut.attempt=p.attempt;
    cut.rule=rule.id;cut.version=rule.version;cut.principal=12;cut.authority=7;cut.provenance=97;
    cut.binding=authority_->digest();cut.reserved=attempt.held;cut.paid=plan->paid;
    cut.global_before=*pop.balance.counts(0);cut.local_before=*pop.balance.counts(rule.unit);
    cut.n_before=root.development_state->unclocked;
    const U first=root.world.entity_count()+1;
    const auto& x=init->properties.front();
    const std::array props{typed::CompositeProperty{typed::PropertyId{x.name},typed::CompositeScalar{
        typed::ScalarValue{typed::UnsignedValue{typed::UnsignedInteger{x.value.bits},typed::UnitId{x.unit}}}}}};
    std::vector<typed::EntityTarget> parties{EntityId{cat.source}};
    std::vector<typed::CompositeEffect> effects;
    for(W i=0;i<p.count;++i){
        const typed::LocalEntity local{i+1};
        parties.emplace_back(local);
        effects.emplace_back(typed::CreateEntity{local,typed::TypeId{init->definition},typed::Lifecycle::active,props});
    }
    const typed::CompositeTransaction tx{1,root.state().profile.campaign,p.terminal,cut.principal,EntityId{cat.source},
        cut.authority,cut.provenance,cut.before,15,parties,{},effects};
    const auto old=core.usage();
    if(!Root::demography_birth(core,tx,type->dev))return false;
    const auto next=core.usage();
    const auto& dev=*root.development_state;
    const U rows=dev.rows.size(),binding=development::binding(dev.profiles).size();
    auto floor=[binding](U n){return std::max<U>(36+binding+88*n,93*n);};
    cut.paid[Dim::agenda]=axes*p.count+floor(rows)-floor(rows-p.count);
    if(next.typed_core-old.typed_core!=typed_child*p.count||next.origins!=old.origins||
       next.crossing_reserve-old.crossing_reserve!=plan->crossing[Dim::agenda]*p.count||
       next.agenda_charge-old.agenda_charge!=(axes+88+273+plan->crossing[Dim::agenda])*p.count||
       next.anchors-old.anchors!=3ULL*p.count||!pop.balance.birth(first,p.count,type->id,rule.unit)||
       !budget.consume(owner,cut.paid,{}))return false;
    attempt.held={};cut.after=core.revision();
    cut.global_after=*pop.balance.counts(0);cut.local_after=*pop.balance.counts(rule.unit);
    const auto rights=sequential(plan->source,plan->control);if(!rights)return false;
    std::vector<Account> accounts;
    Bytes receipt;
    for(W i=0;i<p.count;++i){
        const U id=first+i;
        const auto& row=dev.rows.at(EntityId{id});
        const auto account=stock_account_for(root.state(),id,x.name);
        if(!account||!pop.sources.emplace(id,plan->source).second||!pop.controls.emplace(id,plan->control).second||
           !budget.reserve({1,id,0},*rights))return false;
        if(plan->crossing[Dim::crosses]&&!budget.reserve({10,id,0},plan->crossing))return false;
        accounts.push_back(*account);
        Newborn child{id,type->id,init->id,rule.unit,row.profile,row.source,core.now(),i,
                       type->dev_version,row.slots,row.initial};
        for(const auto& role:rule.roles)if(role.parent)for(W n=0;n<role.max;++n){
            auto party=std::ranges::find_if(p.roles,[&](auto v){return v.role==role.id&&v.ordinal==n;});
            const U parent=party==p.roles.end()?0:party->person;
            if((!parent&&n<role.min)||parent>=first||(parent&&!pop.balance.member(parent)))return false;
            child.parents.push_back({role.id,n,parent});
        }
        child.proof=witness(cut,p,child);
        receipt.insert(receipt.end(),child.proof.begin(),child.proof.end());
        cut.siblings.push_back(std::move(child));
    }
    if(!stock.convert(owner,cat,rule,accounts))return false;
    state.unit_pending.at(rule.unit)-=p.count;state.total_pending-=p.count;
    cut.p_after=state.total_pending;cut.n_after=dev.unclocked;
    cut.held_after=budget.held();cut.used_after=budget.used();
    for(U v:{cut.p_before,cut.p_after,cut.n_before,cut.n_after})append(receipt,v);
    for(const auto* values:{&cut.held_before,&cut.used_before,&cut.held_after,&cut.used_after})
        for(U v:values->values)append(receipt,v);
    cut.receipt=sha256(receipt);
    return cut.n_after==cut.n_before+p.count&&process_horizon(core,state,core.now())&&
        state.births.emplace(p.terminal,std::move(cut)).second;
}
}
