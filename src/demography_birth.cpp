#include "demography_stage.hpp"
#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include "typed_persistence_internal.hpp"
#include <algorithm>

namespace corerpg::psych::detail {
// Called only on a disposable campaign at an authenticated private birth or
// materialization terminal. Campaign::apply supplies real IDs, revision,
// enrollment ledger and source reserves. Never reactivate DEV at admission.
bool Root::demography_birth(Campaign& c,const typed::CompositeTransaction& tx,U profile){
    const bool birth=tx.action_kind==15,legacy=tx.action_kind==17,material=tx.action_kind==16||legacy;
    if(!c.root||!c.root->domain_vital()||(!birth&&!material)||
       tx.principal!=12||tx.authority!=7||tx.provenance!=97)return false;
    auto& r=*c.root;
    auto& t=r.timeline;
    auto* dev=r.development_state.get();
    const auto* spec=dev?dev->profile(profile):nullptr;
    if((birth&&!spec)||(bool(dev)!=bool(spec))||(!dev&&profile))return false;
    if(material&&spec&&(spec->axes[1].count||spec->axes[2].count))return false;
    const auto at=t.terminal_.find(tx.request_id);
    const auto count=tx.effects.size();
    const U first=r.world.entity_count()+1;
    const auto previous=r.admission_cuts.size();
    if(!count||count>32||at==t.terminal_.end()||t.last_id_!=tx.request_id||
       !t.state_.frontier||*t.state_.frontier!=at->second.request.key||
       !corerpg::detail::i6::demography_cut(at->second.request)||
       at->second.receipt.state!=TimedState::accepted||at->second.request.key.due!=t.now()||
       tx.actor!=r.seal->vital->service||tx.expected_revision!=at->second.receipt.revision_before||
       at->second.receipt.revision_after!=tx.expected_revision||(dev&&!r.development_allows_admission(*dev,count)))return false;
    const auto* marker=corerpg::detail::i6::demography_cut(at->second.request);
    if((material&&marker->kind!=8)||(birth&&marker->kind!=2&&marker->kind!=4&&marker->kind!=7))return false;
    EntityId group;
    if(legacy){
        if(tx.participants.size()!=count+2)return false;
        const auto* g=std::get_if<EntityId>(&tx.participants[1]);
        if(!g||*g==tx.actor)return false;
        group=*g;
        const auto record=r.world.population_of(group);
        if(!record||record->latent<count||r.state().profile.admission)return false;
    }else if(tx.participants.size()!=count+1)return false;
    for(const auto& effect:tx.effects)if(!std::holds_alternative<typed::CreateEntity>(effect))return false;
    const auto enrolled=c.apply(tx);
    if(enrolled.status!=typed::StateStatus::ok||enrolled.creation_count!=count||
       c.revision()!=tx.expected_revision+count||r.admission_cuts.size()!=previous+count)return false;
    if(legacy){
        auto& world=r.world;
        world.require_save_growth(WorldState::SaveTable::memberships,count);
        auto population=std::ranges::find(world.populations_,group,&PopulationRecord::group);
        if(population==world.populations_.end()||population->latent<count)return false;
        const auto& limits=r.state().profile.save_budget.limits;
        if(world.population_memberships_.size()>limits.max_memberships||
           count>limits.max_memberships-world.population_memberships_.size())return false;
        population->latent-=count;
        for(U i=0;i<count;++i)world.population_memberships_.push_back({EntityId{first+i},group});
        auto state=std::make_shared<typed::detail::State>(r.state());
        if(state->save_base_bytes>UINT64_MAX-16*count)return false;
        state->save_base_bytes+=16*count;
        if(!typed::detail::fits_save_budget(*state))return false;
        world.typed_state_.publish(std::move(state));
    }
    const U extra=dev?count*development::row_charge:0;
    if(extra>t.state_.agenda->entry_bytes-t.charged_bytes_-t.reserved_crossings_)return false;
    t.charged_bytes_+=extra;t.state_.development_charge+=extra;
    for(std::size_t n=0;n<count;++n){
        const EntityId id{first+n};
        const auto* e=r.state().entity(id);
        const auto& cut=r.admission_cuts[previous+n];
        const auto* source=r.ledger.source_reserves.get(id.value());
        const development::Admission admission{id,profile,birth?development::Origin::known:development::Origin::unknown,
            birth?tx.request_id:0,0,{0,0,0}};
        if(enrolled.creations[n].local.key!=n+1||enrolled.creations[n].entity!=id||
           !e||(spec&&e->type.value()!=spec->type)||!r.capable(id)||!source||*source!=165||
           cut.entity!=id.value()||cut.request!=tx.request_id||cut.group_index!=n||cut.group_count!=count)return false;
        if(!dev)continue;
        if(!development::valid(*spec,admission)||dev->rows.contains(id))return false;
        development::Row row;
        row.profile=profile;row.source=admission.source;row.origin=admission.origin;
        for(unsigned k=0;k<3;++k){
            if(material&&k==0)continue; // no invented chronological age
            const auto& axis=spec->axes[k];
            const TemporalIdentity key{id,axis.subsystem};
            if(r.vital_reserved(key)||axis.subsystem>=0xd0000000U)return false;
            const TemporalEnrollment entry{key,{axis.rate,0,axis.maximum,1,true,axis.count,axis.thresholds},0,{}};
            const auto slot=static_cast<std::uint32_t>(t.state_.anchors.size());
            if(t.enroll_temporal(r.world,entry,[](const WorldState&,const TemporalEnrollment&)noexcept{return true;})
                !=TimelineStatus::completed)return false;
            row.slots[k]=slot;
            if(!dev->deadlines.emplace(development::safe_until(0,axis.rate,axis.maximum,t.now()),slot).second)return false;
        }
        if(!dev->rows.emplace(id,row).second)return false;
    }
    t.state_.development_frozen.resize(t.state_.anchors.size());
    if((dev&&!dev->covers(t.now()))||!r.fits_bonds(r.ledger,t.charged_bytes_-r.ledger.bytes+t.reserved_crossings_,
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
    const auto ordinal=state.publication_ordinal(cut.prefix);if(!ordinal)return false;
    cut.ordinal=*ordinal;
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
namespace {
Vector cohort_cost(U n,bool material,bool dev,bool legacy,bool shift){
    Vector v;
    // Private bounded request, receipt, exact provenance, before/after
    // counters and proof. This includes the terminal; no production codec.
    v[Dim::agenda]=256;
    v[Dim::extension]=v[Dim::envelope]=v[Dim::custody]=4096;
    v[Dim::journal]=v[Dim::proof]=v[Dim::dedup]=v[Dim::ids]=v[Dim::terminal]=1;
    v[Dim::semantic]=material?1:shift?4:5;v[Dim::work]=16;v[Dim::participants]=1;
    if(shift)v[Dim::segments]=1;
    if(material){
        v[Dim::physical]=n;v[Dim::semantic]+=n*(dev?7:4);
        v[Dim::work]+=48*n;v[Dim::participants]+=n+U(legacy);
        v[Dim::candidates]=v[Dim::entities]=v[Dim::members]=v[Dim::properties]=v[Dim::revisions]=n;
        v[Dim::typed_bytes]=n*(30+16*U(legacy));
        v[Dim::agenda]+=n*(dev?2*136+93:0);
        v[Dim::anchors]=dev?2*n:0;
        v[Dim::envelope]+=dev?93*n:0;
        v[Dim::extension]+=4096*n;v[Dim::custody]+=4096*n;
    }
    v[Dim::metadata]=v[Dim::origin_bytes]=v[Dim::extension]+v[Dim::custody];
    v[Dim::root]=v[Dim::generation]=v[Dim::origin_bytes]+v[Dim::typed_bytes];
    return v;
}
}
std::optional<CohortReceipt> Stage::cohort(const CohortCommand& q){
    const auto& cat=authority_->catalog();
    const bool material=q.verb==CohortVerb::materialize,shift=q.verb==CohortVerb::shift,death=q.verb==CohortVerb::death;
    const W permission=material?32:128;
    const W feature=material?2:shift?4:16;
    if(!registry_||(!material&&!shift&&!death)||!(cat.features&feature)||
       !q.serial||q.principal!=12||q.actor!=cat.source||q.authority!=7||q.provenance!=97||
       !permits(cat,q.principal,q.actor,q.authority,q.provenance,permission,q.segment.unit,material?q.type:0,false,false))return {};
    const auto identity=std::pair{q.principal,q.serial};
    const auto* proof=registry_->cohort(identity.first,identity.second);
    const bool fresh=proof&&proof->command==q&&proof->binding==authority_->digest()&&proof->tick==now()&&
        proof->revision==revision()&&proof->epoch==epoch_;
    const bool read=registry_->read_cohort(q,authority_->digest());
    if(!fresh&&!read)return {};
    if(auto i=cycle_.cohort_operations.find(identity);i!=cycle_.cohort_operations.end()){
        if(!read||i->second.first.command!=q)return {};
        return i->second.second;
    }
    if(!fresh||!cycle_.available(identity,cat.dedup)||!q.quantity||epoch_==infinite||process_pending()||
       Root::inspect(*core_).vital_pending())return {};
    // Only the unreserved portion of a segment may be consumed. Future
    // identified admissions keep their local and global headroom.
    try{
        const auto* row=balance_.segment(q.segment);
        if(!row||q.quantity>row->quantity||q.segment.stage>2||(!material&&q.type)||
           (!shift&&q.next_stage)||(shift&&!authority_->allows_shift(q.segment,q.next_stage)))return {};
        auto reserved_role=cycle_.segment_reserved.find(q.segment);
        if(reserved_role!=cycle_.segment_reserved.end()&&reserved_role->second>row->quantity-q.quantity)return {};
        if(material){
            const auto* local=balance_.counts(row->unit);const auto* unit=cat.unit(row->unit);
            if(!local||!unit||q.quantity>unit->i-local->i)return {};
            U pending=0;
            for(const auto& [_,a]:cycle_.attempts)if(a.terms.unit==row->unit){
                if(a.held[Dim::identified]>infinite-pending)return {};
                pending+=a.held[Dim::identified];
            }
            if(pending>unit->i-local->i-q.quantity)return {};
        }
        const bool legacy=row->cls==1;
        const auto* type=material?cat.type(q.type):nullptr;
        const auto* init=type?cat.initial(type->initial):nullptr;
        const bool dev=type&&type->cls==2;
        if(material&&(!type||!type->cls||!init||init->properties.size()!=1||q.quantity>32||
           q.segment.stage!=1||(!dev&&Root::inspect(*core_).development_state)||
           (dev&&!Root::inspect(*core_).development_state)))return {};
        if(material&&dev){
            const auto pr=std::ranges::find(authority_->profiles(),type->dev,&development::Profile::id);
            if(pr==authority_->profiles().end()||pr->axes[1].count||pr->axes[2].count)return {};
        }
        auto core=clone();if(!core)return {};
        auto& root=Root::inspect(*core);
        Population pop(*this);auto b=budget_;auto stock=stock_;auto cycle=cycle_;
        CohortReceipt result;result.tick=now();result.before=revision();result.before_segment=*row;
        result.prefix=root.timeline.terminal_count();result.frontier=root.timeline.snapshot().frontier;
        const auto ordinal=cycle.publication_ordinal(result.prefix);if(!ordinal)return {};
        result.ordinal=*ordinal;
        result.held_before=b.held();result.used_before=b.used();
        result.global_before=*balance_.counts(0);result.local_before=*balance_.counts(row->unit);result.binding=authority_->digest();
        const Owner segment=segment_owner(q.segment),operation{13,q.serial,q.principal};
        const auto* reserved=b.reservation(segment);
        if(!reserved||(*reserved)[Dim::deaths]!=row->quantity)return {};
        Vector remains=*reserved;remains[Dim::deaths]-=q.quantity;
        const auto cost=cohort_cost(q.quantity,material,dev,legacy,shift);
        if(cost[Dim::physical]+cost[Dim::semantic]>64||!b.reserve(operation,cost))return {};
        Vector debit;debit[Dim::deaths]=death?q.quantity:0;
        if(!b.consume(segment,debit,remains))return {};
        const auto terminal=Root::demography_cut(*core,static_cast<B>(q.verb),0,0,legacy?0:q.segment.origin,EntityId{cat.source},256);
        if(!terminal)return {};
        result.event=*terminal;
        if(root.timeline.terminal_count()!=result.prefix+1)return {};
        if(material){
            const U first=root.world.entity_count()+1;
            const auto& x=init->properties.front();
            const auto svc=stock_account_for(root.state(),cat.source,x.name);
            if(!svc||q.quantity>b.cap_[Dim::credit]-b.used()[Dim::credit]-b.held()[Dim::credit])return {};
            if(!pop.balance.materialize(q.segment,first,q.quantity,q.type))return {};
            const std::array props{typed::CompositeProperty{typed::PropertyId{x.name},typed::CompositeScalar{
                typed::ScalarValue{typed::UnsignedValue{typed::UnsignedInteger{x.value.bits},typed::UnitId{x.unit}}}}}};
            std::vector<typed::EntityTarget> parties{EntityId{cat.source}};
            if(legacy)parties.emplace_back(EntityId{q.segment.origin});
            std::vector<typed::CompositeEffect> effects;
            for(W n=0;n<q.quantity;++n){
                typed::LocalEntity local{n+1};parties.emplace_back(local);
                effects.emplace_back(typed::CreateEntity{local,typed::TypeId{init->definition},typed::Lifecycle::active,props});
            }
            Leg src{};src.act=Act::source;src.selector=1;src.agenda=165;src.witness_bytes=2*(73+x.unit.size());
            src.authentication=64;src.work=src.physical=src.revisions=src.terminal=src.ids=1;src.direct=8;
            Leg ctl{};ctl.act=Act::control;ctl.selector=2;ctl.agenda=108;ctl.authentication=64;
            ctl.work=ctl.semantic=dev?4:1;ctl.revisions=ctl.ids=ctl.terminal=ctl.deaths=1;
            auto sc=charge(src),hc=charge(ctl);if(!sc||!hc)return {};
            (*sc)[Dim::credit]=1;
            const auto rights=sequential(*sc,*hc);if(!rights)return {};
            for(U n=0;n<q.quantity;++n)if(!b.reserve({1,first+n,0},*rights))return {};
            if(!b.recount(pop.balance.counts(0)->i,pop.balance.counts(0)->l))return {};
            const typed::CompositeTransaction tx{1,root.state().profile.campaign,*terminal,12,EntityId{cat.source},7,97,
                core->revision(),legacy?17U:16U,parties,{},effects};
            const auto before=core->usage();
            if(!Root::demography_birth(*core,tx,type->dev))return {};
            const auto after=core->usage();
            if(after.typed_core-before.typed_core!=30*q.quantity||after.origins!=before.origins||
               after.agenda_charge-before.agenda_charge!=(273+(dev?2*136+88:0))*q.quantity||
               after.anchors-before.anchors!=(dev?2*q.quantity:0))return {};
            for(U n=0;n<q.quantity;++n){
                U id=first+n;
                const auto a=stock_account_for(root.state(),id,x.name);
                if(!a||!stock.insert(*a)||!stock.reserve({1,id,0},{{id,x.name,x.unit},{cat.source,x.name,x.unit},1})||
                   !pop.sources.emplace(id,*sc).second||!pop.controls.emplace(id,*hc).second)return {};
                result.created.push_back(id);
                CohortReceipt::Identity identity{id,q.type,type->dev,init->id};
                if(dev){
                    const auto& d=root.development_state->rows.at(EntityId{id});
                    if(d.origin!=development::Origin::unknown||d.source||d.precision||d.slots[0]!=UINT32_MAX)return {};
                    identity.slots=d.slots;identity.axes=d.initial;
                }
                result.identities.push_back(identity);
            }
            if(legacy){
                const auto actual=root.world.population_of(EntityId{q.segment.origin});
                const auto& g=pop.balance.legacy().at(q.segment.origin);
                if(!actual||actual->total!=g.total||actual->latent!=g.latent)return {};
                for(auto id:result.created)if(root.world.population_origin(EntityId{id})!=EntityId{g.group})return {};
            }else for(auto id:result.created)if(root.world.population_origin(EntityId{id}))return {};
        }else if(shift){
            auto next=pop.balance.cohort_shift(q.segment,q.quantity,q.next_stage);if(!next)return {};
            result.shifted=*pop.balance.segment(*next);
            Vector d;d[Dim::deaths]=q.quantity;
            if(!b.reserve(segment_owner(*next),d))return {};
        }else{
            if(!pop.balance.cohort_death(q.segment,q.quantity)||
               !b.recount(pop.balance.counts(0)->i,pop.balance.counts(0)->l))return {};
        }
        if(!b.consume(operation,cost,{})||!process_horizon(*core,cycle,core->now()))return {};
        result.charged=cost;result.held_after=b.held();result.used_after=b.used();
        result.after=core->revision();result.after_segment=*pop.balance.segment(q.segment);
        result.global_after=*pop.balance.counts(0);result.local_after=*pop.balance.counts(q.segment.unit);
        if(!cycle.cohort_operations.emplace(identity,std::pair{*proof,result}).second)return {};
        pop.publish(*this);core_.swap(core);budget_.swap(b);stock_.swap(stock);cycle_.swap(cycle);
        process_mode_=true;++epoch_;return result;
    }catch(const std::bad_alloc&){return {};}catch(const std::length_error&){return {};}
}

}
