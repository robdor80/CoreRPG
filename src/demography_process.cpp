#include "demography_stage.hpp"
#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include <algorithm>
#include <numeric>
#include <stdexcept>

namespace corerpg::psych::detail {
using namespace demography;
// Closed, disposable in-memory fork. The only caller is Stage; DEV and
// outstanding public work are deliberately rejected by Stage::open.
// Historical checkpoints continue to use checkpoint/restore_bonds.
std::unique_ptr<Campaign> Root::demography_fork(const Campaign& c) {
    const auto& from=inspect(c);
    if(!from.domain_vital()||!from.seal->independent_vital||
       from.development_pending||!from.preparing.expired()||
       from.pending_choice||!from.occupations.empty())return {};
    auto other=std::make_unique<Campaign>();
    other->root=std::make_unique<Root>();
    auto& r=*other->root;
    WorldState world(from.world);r.world.swap_state(world);
    r.timeline=from.timeline;r.rng=from.rng;
    r.seal=from.seal;r.ledger=from.ledger;r.committed_origins=from.committed_origins;
    r.admission_cuts=from.admission_cuts;r.direct_origins=from.direct_origins;
    r.vital_cursor=from.vital_cursor;
    if(from.development_state)r.development_state=std::make_unique<development::State>(*from.development_state);
    r.organization=from.organization;r.logistics=from.logistics;r.initiatives=from.initiatives;
    r.recovery=from.recovery;r.initiative_window=from.initiative_window;r.initiative_rules=from.initiative_rules;
    r.adaptation=from.adaptation;r.adaptation_cut=from.adaptation_cut;
    return other;
}
std::optional<U> Root::demography_cut(Campaign& c,B kind,U process,U gen,U cause,EntityId actor,U bytes) {
    auto& r=*c.root; auto& t=r.timeline;
    if(!kind||!actor.is_valid()||!r.world.contains(actor)||!bytes||!r.domain_vital()||
       !r.seal->independent_vital||r.current()||r.vital_due()||t.advancing_||t.last_id_==infinite)return {};
    const AgendaKey key{t.now(),AgendaClass::autonomous,t.last_id_+1};
    if((t.state_.frontier&&key<=*t.state_.frontier)||(!t.queue_.empty()&&key>=t.queue_.front()))return {};
    if(cause){const auto* p=t.find(cause);if(!p||p->request.key>=key||p->receipt.state!=TimedState::accepted)return {};}
    if(bytes>t.state_.agenda->entry_bytes-t.charged_bytes_||
       t.reserved_crossings_>t.state_.agenda->entry_bytes-t.charged_bytes_-bytes||
       !r.fits_bonds(r.ledger,t.charged_bytes_-r.ledger.bytes+bytes+t.reserved_crossings_,key.id,r.world.revision()))return {};
    AgendaRequest req;req.key=key;req.actor=actor;
    req.payload=corerpg::detail::i6::PayloadAccess::make_demography({kind,process,gen,cause});
    if(cause)req.causes.push_back({cause,CauseKind::association});
    const auto revision=r.world.revision();
    AgendaReceipt receipt{TimedState::accepted,revision,revision,ActionRejection::none,typed::StateStatus::ok,{},0};
    t.heap_positions_.reserve(t.heap_positions_.size()+1);
    t.event_ids_.reserve(t.event_ids_.size()+1);
    if(!t.terminal_.try_emplace(key.id,req,receipt).second)return {};
    t.heap_positions_.push_back(Timeline::no_position);t.event_ids_.push_back(key.id);
    t.state_.frontier=key;++t.state_.evolution->propagation.event;t.last_id_=key.id;t.charged_bytes_+=bytes;
    return key.id;
}
std::optional<W> Root::demography_enroll(Campaign& c,const TemporalEnrollment& row) {
    auto& r=*c.root;auto& t=r.timeline;
    if(row.identity.owner!=r.seal->vital->service||row.identity.subsystem<0xd0000000U||
       row.rule.threshold_count||row.dependencies!=TemporalDependencies{})return {};
    const auto slot=t.state_.anchors.size();
    if(t.enroll_temporal(r.world,row,[](const WorldState&,const TemporalEnrollment&)noexcept{return true;})!=TimelineStatus::completed)return {};
    if(r.development_state)t.state_.development_frozen.resize(t.state_.anchors.size());
    return static_cast<W>(slot);
}
bool Root::demography_rekey(Campaign& c,W slot,U cause,I rate,bool freeze) {
    auto& t=c.root->timeline;
    if(slot>=t.state_.anchors.size()||!cause||!t.find(cause)||t.find(cause)->request.key.due!=t.now()||rate<0)return false;
    auto& a=t.state_.anchors[slot];
    if(a.definition.identity.subsystem<0xd0000000U||!a.definition.rule.enabled||
       a.generation==infinite||a.definition.rule.threshold_count||a.definition.dependencies!=TemporalDependencies{})return false;
    a.definition.value=corerpg::detail::project(a,t.now());a.tick=t.now();a.cause=cause;
    a.definition.rule.rate=freeze?0:rate;a.definition.rule.enabled=!freeze;++a.generation;
    a.sides=corerpg::detail::sides(a.definition);
    return true;
}
std::optional<U> Root::demography_draw(Campaign& c,U stream) {
    if(stream<0xd000000000000000ULL)return {};
    const auto result=c.open_stream(stream);
    if(result!=TimelineStatus::completed&&result!=TimelineStatus::no_change)return {};
    return c.root->rng.stream(stream).next();
}
}

namespace corerpg::psych::detail::demography {
namespace {
constexpr U cut_bytes(U roles) noexcept{return 1024+90*roles;}
constexpr U stream_base=0xd000000000000000ULL;
constexpr U max_changes=16;
constexpr U max_rate_bindings=64;
Owner owner(const Attempt& a){return {2,a.terms.serial,a.terms.principal};}
Owner stock_owner(const Attempt& a){return {4,a.terms.serial,a.terms.principal};}
bool release_stock(StockBook& stock,Attempt& a){
    if(!a.stock_held)return true;
    if(!stock.release(stock_owner(a)))return false;
    a.stock_held=false;return true;
}
std::optional<StockRight> care_right(const Catalog& c,const Rule& r,const Proposal& p){
    if(r.care.size()!=1||r.resources.size()!=2)return {};
    const auto& debit=r.resources[0];const auto& credit=r.resources[1];
    if(std::ranges::count(p.roles,debit.role,&RoleInput::role)!=1)return {};
    auto who=std::ranges::find(p.roles,debit.role,&RoleInput::role)->person;
    if(who!=p.actor||credit.account!=c.source)return {};
    return StockRight{{who,debit.property,debit.unit},{c.source,credit.property,credit.unit},debit.amount};
}
bool terms(const Proposal& a,const Proposal& b){
    auto x=a,y=b;x.serial=0;y.serial=0;return x==y;
}
const Attempt* attempt(const ProcessState& s,U id){auto i=s.attempts.find(id);return i==s.attempts.end()?nullptr:&i->second;}
bool plus(U a,U b,U& n){if(b>infinite-a)return false;n=a+b;return true;}
std::optional<U> next_due(const TemporalAnchor& a,U tick,U earliest,U latest){
    if(tick>latest||tick<a.tick)return {};
    const I v=corerpg::detail::project(a,tick), end=a.definition.rule.maximum;
    const I rate=a.definition.rule.rate;
    if(v<0||v>end||rate<0)return {};
    if(v==end)return std::max(tick,earliest);
    if(!rate)return latest;
    const U diff=static_cast<U>(end-v),step=static_cast<U>(rate);
    const U n=diff/step+(diff%step!=0);
    if(n>latest-tick)return {};
    return std::max(earliest,tick+n);
}
std::optional<Vector> cuts(U n,U roles){
    Vector v;v[Dim::agenda]=n*cut_bytes(roles);v[Dim::ids]=v[Dim::terminal]=n;
    v[Dim::journal]=v[Dim::proof]=v[Dim::dedup]=n;
    // Private bound: shape + a maximum literal proof/authentication envelope
    // per cut, retained in the candidate's plan. No production wire claimed.
    v[Dim::extension]=n*(2048+90*roles);
    v[Dim::custody]=n*(2048+90*roles);
    v[Dim::origin_bytes]=v[Dim::root]=v[Dim::generation]=v[Dim::metadata]=v[Dim::extension]+v[Dim::custody];
    v[Dim::envelope]=v[Dim::extension];
    v[Dim::participants]=roles+1;v[Dim::dependencies]=roles;
    v[Dim::work]=roles+3;v[Dim::semantic]=1;
    return v;
}
std::optional<Vector> future(const Catalog& c,const Rule& r){
    U n=0;for(const auto& o:r.outcomes)n=std::max<U>(n,o.max);
    if(!n)return Vector{};
    Vector v;
    // No children created by P03.3. Keep the full potential output and
    // prepaid exit rights; a later writer must refine against exact codecs.
    v[Dim::births]=v[Dim::living]=n;
    v[Dim::candidates]=n;
    if(r.modality>2){v[Dim::latent]=n;v[Dim::segments]=1;v[Dim::deaths]=n;}
    else{
        const auto* init=c.initial(r.initial);if(!init||init->properties.size()!=1)return {};
        auto h=exit_cost(init->properties.front().unit.size(),64,true,true);if(!h)return {};
        auto all=multiply(*h,n);if(!all)return {};
        auto both=sequential(v,*all);if(!both)return {};
        v=*both;v[Dim::entities]=n;v[Dim::identified]=v[Dim::members]=n;
        v[Dim::anchors]+=3*n;v[Dim::properties]=n;
        // Pending individual plan: future typed entity, initial DEV axes,
        // admission proof/origin and exact lineage still belong to P03.4.
        // Reserve a conservative fixed maximum for this closed shape.
        v[Dim::typed_bytes]+=4096*n;v[Dim::extension]+=4096*n;v[Dim::custody]+=4096*n;
        v[Dim::origin_bytes]+=8192*n;v[Dim::root]+=12288*n;v[Dim::generation]+=12288*n;
        v[Dim::agenda]+=3*136*n;v[Dim::envelope]+=4096*n;
    }
    return v;
}
std::optional<Vector> reservation(const Catalog& c,const Rule& r,U roles){
    if(r.changes>max_changes||roles>16||r.steps<roles+3||(!r.resources.empty()&&r.care.empty()))return {};
    auto v=cuts(3+3*r.changes+roles+(r.care.empty()?0:8),roles);
    auto children=future(c,r);
    if(!v||!children)return {};
    (*v)[Dim::processes]=1;(*v)[Dim::streams]=2;(*v)[Dim::anchors]=r.modality%2;
    (*v)[Dim::pending]=r.modality%2?1+r.changes:0;(*v)[Dim::work]=r.steps;
    (*v)[Dim::semantic]=std::max<U>(1,r.semantic);
    (*v)[Dim::physical]=r.physical;
    if(r.modality%2)(*v)[Dim::agenda]+=136;
    if(!r.care.empty()){(*v)[Dim::revisions]=2;(*v)[Dim::typed_bytes]+=4096;(*v)[Dim::debit]=(*v)[Dim::credit]=1;(*v)[Dim::pending]+=1;}
    return sequential(*v,*children);
}
bool subtract(Vector& held,const Vector& spent){
    // For the maxima of per-act work, dimensions stay in the remaining
    // reservation; Budget::consume takes their max, never cumulative sum.
    for(std::size_t n=0;n<dimensions;++n){
        const auto d=static_cast<Dim>(n);
        if(d==Dim::physical||d==Dim::semantic||d==Dim::work||d==Dim::participants||
           d==Dim::dependencies||d==Dim::candidates||d==Dim::origin_record)continue;
        if(spent.values[n]>held.values[n])return false;
        held.values[n]-=spent.values[n];
    }
    return true;
}
bool spend(Budget& budget,Attempt& a,const Vector& spent,const std::optional<Vector>& final={}){
    auto hold=a.held;if(!subtract(hold,spent))return false;
    if(final){if(!fits(*final,hold))return false;hold=*final;}
    if(!budget.consume(owner(a),spent,hold))return false;
    a.held=hold;return true;
}
bool room(const Catalog& cat,const Balance& b,const ProcessState& s,U unit,U count,bool cohort){
    const auto* u=cat.unit(unit);const auto* x=b.counts(unit);
    if(!u||!x)return false;
    const U prior=s.unit_pending.contains(unit)?s.unit_pending.at(unit):0;
    U total{};if(!plus(prior,count,total))return false;
    if(total>u->births-x->b||total>u->deaths-x->d-x->reserved_d||
       total>u->living-x->i-x->l||total>(cohort?u->l-x->l:u->i-x->i))return false;
    const auto* g=b.counts(0);
    return g&&s.total_pending<=cat.max_living-g->i-g->l&&count<=cat.max_living-g->i-g->l-s.total_pending&&
        (!cohort||(s.total_pending<=cat.max_latent-g->l&&count<=cat.max_latent-g->l-s.total_pending));
}
bool release(ProcessState& s,U unit,U n){
    auto& u=s.unit_pending.at(unit);
    if(n>u||n>s.total_pending)return false;
    u-=n;s.total_pending-=n;return true;
}
}
const RateBinding* ClosedAuthority::rate(U key)const noexcept {
    auto i=std::ranges::find(rates_,key,&RateBinding::key);return i==rates_.end()?nullptr:&*i;
}
std::optional<std::pair<I,I>> ClosedAuthority::progress(const Rule& r,U key)const noexcept {
    if(!r.modality||!(r.modality%2)||r.rates.size()>max_rate_bindings||
       std::ranges::find(r.rates,key)==r.rates.end()||!r.threshold_den)return {};
    // The entire set shares one exact integer scale. Reject overflow or
    // unbound keys, never use a floating-point approximation of progress.
    U scale=r.threshold_den;
    for(U k:r.rates){
        const auto* x=rate(k);if(!x||!x->denominator||x->numerator<0)return {};
        const U q=x->denominator/std::gcd<U>(scale,x->denominator);
        if(q>static_cast<U>(INT64_MAX)/scale)return {};
        scale*=q;
    }
    auto scaled=[&](I n,W d)->std::optional<I>{
        if(!d||n<0||scale%d||static_cast<U>(n)>static_cast<U>(INT64_MAX)/(scale/d))return {};
        return static_cast<I>(static_cast<U>(n)*(scale/d));
    };
    auto fraction_le=[](U a,W b,U c,W d){
        return a/b!=c/d?a/b<c/d:(a%b)*d<=(c%d)*b;
    };
    const auto* x=rate(key);
    if(!x||!x->denominator||!fraction_le(r.rate_min,r.rate_min_den,x->numerator,x->denominator)||
       !fraction_le(x->numerator,x->denominator,r.rate_max,r.rate_max_den))return {};
    const auto v=scaled(x->numerator,x->denominator),end=scaled(r.threshold,r.threshold_den);
    if(!v||!end||!*end)return {};
    return std::pair{*v,*end};
}
bool Stage::process_authorized(const ProcessCommand& cmd)const{
    const auto& p=cmd.intent;const auto& cat=authority_->catalog();
    const auto v=static_cast<B>(cmd.verb);
    if(!registry_||v<1||v>5||v==4||!p.serial||!p.unit||!p.rule||p.roles.empty()||p.roles.size()>16||
       !permits(cat,p.principal,p.actor,p.authority,p.provenance,1U<<(v-1),p.unit,p.rule,true,false)||
       (cmd.care&&(cmd.verb!=ProcessVerb::change||!permits(cat,p.principal,p.actor,p.authority,p.provenance,256,p.unit,p.rule,true,false))))return false;
    const auto* proof=registry_->process(p.principal,p.serial);
    if(!proof||proof->command!=cmd||proof->tick!=now()||proof->epoch!=epoch_||
       proof->revision!=revision()||proof->authority!=authority_->digest()||
       proof->consenting.size()!=(cmd.verb==ProcessVerb::cancel?0:p.roles.size()))return false;
    if(cmd.verb==ProcessVerb::cancel)return true;
    for(std::size_t n=0;n<p.roles.size();++n)if(proof->consenting[n]!=p.roles[n].person)return false;
    return true;
}
bool Stage::process_roles(const Proposal& p,const Balance& b)const{
    const auto& cat=authority_->catalog();const auto* rule=cat.rule(p.rule);
    if(!rule||rule->unit!=p.unit||!cat.unit(p.unit))return false;
    auto active=[&](U id){const auto* m=b.member(id);return m&&m->life==1&&!m->source&&m->unit==p.unit&&
          sources_.contains(id)&&Root::inspect(*core_).development_action_allowed(EntityId{id},p.rule);};
    if(!active(p.actor))return false;
    std::set<U> persons;std::size_t i=0;
    for(const auto& role:rule->roles){
        W n=0;
        while(i<p.roles.size()&&p.roles[i].role==role.id){
            const auto& part=p.roles[i++];
            if(role.kind!=1||part.ordinal!=n++||n>role.max||!active(part.person)||
               !persons.emplace(part.person).second||
               std::ranges::find(role.allowed,b.member(part.person)->type)==role.allowed.end())return false;
        }
        if(n<role.min)return false;
    }
    return i==p.roles.size();
}
bool Stage::process_horizon(const Campaign& core,const ProcessState& s,U tick,U additional,U prospective)const{
    const auto& root=Root::inspect(core);const auto& cat=authority_->catalog();
    U z=std::max(tick,prospective);
    for(const auto& [_,p]:s.processes)if(p.phase==ProcessPhase::running)z=std::max(z,p.latest);
    U pending{};if(!plus(s.total_pending,additional,pending))return false;
    const auto* dev=root.development_state.get();
    U alive=dev?dev->unclocked:controls_.size(),history=dev?dev->last_sealed_control:0;
    U deadline=dev&&!dev->deadlines.empty()?dev->deadlines.begin()->first:infinite;
    if(dev){
        // For each possible individually identified newborn use the exact
        // bound profile, initial coordinates 0, and earliest permitted birth.
        // Closed fixture uses known chronology, no invented age.
        for(const auto& rule:cat.rules)if(rule.modality<=2){
            const auto* type=cat.type(rule.output);
            const auto* profile=type?dev->profile(type->dev):nullptr;
            if(!profile)return false;
            U earliest=tick;
            for(const auto& [_,p]:s.processes)if(p.rule==rule.id&&p.phase!=ProcessPhase::resolved_none)
                earliest=std::min(earliest,p.earliest);
            for(const auto& [_,a]:s.attempts)if(a.terms.rule==rule.id&&!a.cancelled&&!a.started)
                earliest=std::min(earliest,a.latest);
            for(const auto& axis:profile->axes)
                deadline=std::min(deadline,development::safe_until(0,axis.rate,axis.maximum,earliest));
        }
    }
    return horizon(tick,history,z,deadline,alive,pending);
}
Hash Stage::core_digest()const {
    if(!process_mode_)return sha256(core_->serialize_once());
    // Diagnostic fingerprint, not a save or a custody proof.
    Bytes bytes;auto put=[&](U x){for(unsigned n=0;n<8;++n)bytes.push_back(static_cast<B>(x>>(8*n)));};
    put(now());put(last());put(revision());put(epoch_);
    for(U n:budget_.used().values)put(n);
    for(U n:budget_.held().values)put(n);
    for(const auto& [id,p]:cycle_.processes){
        for(U n:{id,p.generation,p.due,p.terminal,p.care_units,p.care_deadline,p.care_checkpoint,p.care_completed,static_cast<U>(p.phase),static_cast<U>(p.outcome),static_cast<U>(p.count)})put(n);
        for(const auto& draw:p.draws){put(draw.stream);put(draw.ordinal);put(draw.value);}
    }
    for(const auto& a:Root::inspect(*core_).timeline.snapshot().anchors){
        put(a.tick);put(a.generation);put(a.cause);put(a.definition.identity.subsystem);
        put(static_cast<U>(a.definition.value));put(static_cast<U>(a.definition.rule.rate));put(a.definition.rule.enabled);
    }
    for(const auto& [id,a]:cycle_.attempts){put(id);put(a.cancelled);put(a.started);put(a.stock_held);for(U n:a.held.values)put(n);}
    for(const auto& w:cycle_.wakes){put(w.due);put(w.process);put(w.generation);put(w.kind);}
    for(const auto& [id,p]:cycle_.processes)for(const auto& d:p.draws){
        const auto* stream=Root::inspect(*core_).rng.find_stream(d.stream);put(stream?stream->state():0);
    }
    for(const auto& [k,d]:cycle_.dedup){put(k.first);put(k.second);put(d.second.event);}
    return sha256(bytes);
}
std::optional<ProcessReceipt> Stage::process(const ProcessCommand& cmd) {
    // All operations are disposable copies; none commits until the entire
    // prefix and all dimensions agree. Permission precedes protected lookup.
    if(!process_authorized(cmd)||Root::inspect(*core_).vital_pending()||epoch_==infinite)return {};
    const auto* actor=balance_.member(cmd.intent.actor);
    if(!actor||actor->life!=1||actor->source||!Root::inspect(*core_).capable(EntityId{cmd.intent.actor}))return {};
    const auto key=std::pair{cmd.intent.principal,cmd.intent.serial};
    if(auto i=cycle_.dedup.find(key);i!=cycle_.dedup.end())
        return i->second.first==cmd?std::optional{i->second.second}:std::nullopt;
    try{
        const auto& cat=authority_->catalog();const auto* rule=cat.rule(cmd.intent.rule);
        if(!rule||(cmd.verb!=ProcessVerb::cancel&&!process_roles(cmd.intent,balance_))||
           cycle_.dedup.size()>=cat.dedup||
           (!cycle_.wakes.empty()&&cycle_.wakes.begin()->due<=now()))return {};
        // The current closed V2 root does not support DEV/individual birth,
        // resource transfers or care obligations. These must fail before
        // allocating an event, opening a stream or holding a process.
        if((rule->modality<=2&&!Root::inspect(*core_).development_state)||(!rule->resources.empty()&&rule->care.empty()))return {};
        auto core=clone();if(!core)return {};
        auto s=cycle_;auto b=budget_;auto stock=stock_;auto spent=cuts(1,cmd.intent.roles.size());
        if(!spent)return {};
        ProcessReceipt receipt{};receipt.verb=cmd.verb;
        if(cmd.verb==ProcessVerb::propose){
            if(cmd.attempt||cmd.process||cmd.generation||cmd.rate||cmd.care)return {};
            U open=0;
            for(const auto& [_,a]:s.attempts)if(!a.cancelled&&!a.started)++open;
            // Also handle no open proposal but running processes.
            for(const auto& p:cmd.intent.roles){
                U concurrent=0;
                for(const auto& [_,other]:s.attempts)if(!other.cancelled&&!other.started&&other.terms.rule==rule->id&&
                    std::ranges::any_of(other.terms.roles,[&](const RoleInput& i){return i.person==p.person;}))++concurrent;
                for(const auto& [_,other]:s.processes)if(other.phase==ProcessPhase::running&&other.rule==rule->id&&
                    std::ranges::any_of(other.roles,[&](const RoleInput& i){return i.person==p.person;}))++concurrent;
                if(concurrent>=rule->concurrent)return {};
            }
            const U running=std::ranges::count_if(s.processes,[](const auto& pair){return pair.second.phase==ProcessPhase::running;});
            if(open+running>=cat.open||s.processes.size()+open>=cat.processes)return {};
            auto cost=reservation(cat,*rule,cmd.intent.roles.size());
            auto kids=future(cat,*rule);
            if(!cost||!kids||!room(cat,balance_,s,cmd.intent.unit,(*kids)[Dim::births],rule->modality>2))return {};
            // Proposal is valid for this exact confirmed tick only; start
            // revalidates the grant, actual state and horizon in a new cut.
            U latest{};
            if(!plus(now(),rule->duration_max,latest)||!process_horizon(*core,s,now(),(*kids)[Dim::births],latest))return {};
            Attempt a{cmd.intent,0,now(),false,false,false,*cost};
            if(!rule->care.empty()){auto right=care_right(cat,*rule,cmd.intent);
                if(!right||!stock.reserve(stock_owner(a),*right))return {};a.stock_held=true;}
            if(!b.reserve(owner(a),*cost)||!spend(b,a,*spent))return {};
            auto id=Root::demography_cut(*core,static_cast<B>(cmd.verb),0,0,0,EntityId{cmd.intent.actor},cut_bytes(cmd.intent.roles.size()));
            if(!id)return {};
            a.id=*id;s.attempts.emplace(*id,a);
            s.unit_pending[cmd.intent.unit]+=(*kids)[Dim::births];s.total_pending+=(*kids)[Dim::births];
            receipt.event=*id;
        }else{
            auto it=s.attempts.find(cmd.attempt);
            if(it==s.attempts.end()||!terms(it->second.terms,cmd.intent))return {};
            auto& a=it->second;
            auto kids=future(cat,*rule);if(!kids)return {};
            if(cmd.verb==ProcessVerb::cancel){
                if(a.cancelled||a.started||cmd.process||cmd.generation||cmd.rate||!balance_.member(cmd.intent.actor)||
                   balance_.member(cmd.intent.actor)->life!=1||balance_.member(cmd.intent.actor)->source)return {};
                auto id=Root::demography_cut(*core,static_cast<B>(cmd.verb),0,0,a.id,EntityId{cmd.intent.actor},cut_bytes(cmd.intent.roles.size()));
                if(!id||!spend(b,a,*spent,Vector{})||!release_stock(stock,a)||!release(s,cmd.intent.unit,(*kids)[Dim::births]))return {};
                a.cancelled=true;receipt.event=*id;
            }else if(cmd.verb==ProcessVerb::start){
                if(a.cancelled||a.started||cmd.process||cmd.generation||a.latest!=now())return {};
                U first{},latest{};
                if(!plus(now(),rule->duration_min,first)||!plus(now(),rule->duration_max,latest)||
                   !process_horizon(*core,s,now(),0,latest))return {};
                const bool gestated=rule->modality%2;
                if(gestated!=bool(cmd.rate))return {};
                auto id=Root::demography_cut(*core,static_cast<B>(cmd.verb),core->last_agenda_id()+1,1,a.id,
                    EntityId{cmd.intent.actor},cut_bytes(cmd.intent.roles.size()));
                if(!id)return {};
                Process p{};p.id=*id;p.rule=rule->id;p.attempt=a.id;p.generation=1;p.start=now();p.earliest=first;
                p.latest=latest;p.principal=cmd.intent.principal;p.actor=cmd.intent.actor;
                p.roles=cmd.intent.roles;p.capacity=(*kids)[Dim::births];p.rate_key=cmd.rate;
                p.due=now();a.started=true;
                if(!rule->care.empty()&&!plus(now(),rule->obligations_spec.front().delay,p.care_deadline))return {};
                (*spent)[Dim::processes]=1;
                if(gestated){
                    auto spec=authority_->progress(*rule,cmd.rate);if(!spec)return {};
                    const auto n=Root::inspect(*core).timeline.snapshot().anchors.size();
                    if(n>=65536)return {};
                    p.subsystem=0xd0000000U+static_cast<W>(n);
                    TemporalEnrollment row{{EntityId{cat.source},p.subsystem},
                        {spec->first,0,spec->second,1,true,0,{}},0,{}};
                    auto slot=Root::demography_enroll(*core,row);if(!slot)return {};
                    p.slot=*slot;
                    const auto snap=Root::inspect(*core).timeline.snapshot();
                    auto due=next_due(snap.anchors[p.slot],now(),first,latest);if(!due)return {};
                    p.due=*due;
                    (*spent)[Dim::anchors]=1;(*spent)[Dim::agenda]+=136;
                    // Current wake uses its pre-reserved logical slot.
                    s.wakes.emplace(Wake{p.due,p.id,1});
                    if(p.care_deadline&&p.care_deadline<=p.due)s.wakes.emplace(Wake{p.care_deadline,p.id,1,2});
                }
                if(!spend(b,a,*spent))return {};
                auto [p_it,ok]=s.processes.emplace(p.id,std::move(p));if(!ok)return {};
                auto& row=p_it->second;
                if(!gestated&&!process_resolve(*core,b,stock,s,row,1,0))return {};
                receipt.event=*id;receipt.process=*id;receipt.generation=row.generation;receipt.phase=row.phase;
            }else if(cmd.verb==ProcessVerb::change){
                auto i=s.processes.find(cmd.process);
                if(!a.started||a.cancelled||i==s.processes.end()||i->second.attempt!=a.id)return {};
                auto& p=i->second;
                if(p.phase!=ProcessPhase::running||p.generation!=cmd.generation||!p.subsystem||
                   p.changes>=rule->changes||p.continued||now()>=p.due)return {};
                if(cmd.care){
                    U completion{};
                    if(cmd.rate||!process_care(*core,b,stock,s,p,a,cmd,completion))return {};
                    receipt.event=completion;receipt.process=p.id;receipt.generation=p.generation;receipt.phase=p.phase;
                }else{
                if(!cmd.rate||p.rate_key==cmd.rate)return {};
                auto rate=authority_->progress(*rule,cmd.rate);if(!rate)return {};
                auto id=Root::demography_cut(*core,static_cast<B>(cmd.verb),p.id,p.generation+1,p.id,
                    EntityId{cmd.intent.actor},cut_bytes(cmd.intent.roles.size()));
                if(!id||!Root::demography_rekey(*core,p.slot,*id,rate->first,false))return {};
                const auto snap=Root::inspect(*core).timeline.snapshot();
                auto due=next_due(snap.anchors[p.slot],now(),p.earliest,p.latest);if(!due)return {};
                s.wakes.erase(Wake{p.due,p.id,p.generation});
                if(p.care_deadline)s.wakes.erase(Wake{p.care_deadline,p.id,p.generation,2});
                p.due=*due;p.rate_key=cmd.rate;++p.generation;++p.changes;
                s.wakes.emplace(Wake{p.due,p.id,p.generation});
                if(p.care_deadline&&!p.care_completed&&p.care_deadline<=p.due)s.wakes.emplace(Wake{p.care_deadline,p.id,p.generation,2});
                if(!spend(b,a,*spent))return {};
                receipt.event=*id;receipt.process=p.id;receipt.generation=p.generation;receipt.phase=p.phase;
                }
            }else return {};
        }
        if(!s.dedup.emplace(key,std::pair{cmd,receipt}).second)return {};
        core_.swap(core);budget_.swap(b);stock_.swap(stock);cycle_.swap(s);process_mode_=true;++epoch_;
        return receipt;
    }catch(const std::bad_alloc&){return {};}catch(const std::length_error&){return {};}
}
bool Stage::process_resolve(Campaign& core,Budget& budget,StockBook& stock,ProcessState& s,Process& p,B trigger,U cause)const {
    const auto& cat=authority_->catalog();const auto* r=cat.rule(p.rule);
    auto a=s.attempts.find(p.attempt);
    if(!r||a==s.attempts.end()||p.phase!=ProcessPhase::running||core.now()>p.latest||!trigger||trigger>4)return false;
    // Any continuation that cannot legally fit the original window is a
    // catalog-defined biological limit (4), never a technical failure.
    if(trigger==2||trigger==3){
        const auto it=std::ranges::find_if(r->outcomes,[&](const Outcome& o){return o.trigger==trigger&&o.kind==3;});
        if(it!=r->outcomes.end()&&(p.changes>=r->changes||it->continuation>p.latest-core.now()))trigger=4;
    }
    U weights=0;for(const auto& o:r->outcomes)if(o.trigger==trigger)weights+=o.weight;
    if(!weights||(weights&(weights-1))||p.id>=(infinite-stream_base)/2)return false;
    const U stream=stream_base+2*p.id;
    auto draw=Root::demography_draw(core,stream);if(!draw)return false;
    U x=*draw&(weights-1);const Outcome* selected=nullptr;
    for(const auto& o:r->outcomes)if(o.trigger==trigger){if(x<o.weight){selected=&o;break;}x-=o.weight;}
    if(!selected)return false;
    auto spent=cuts(1,p.roles.size());if(!spent)return false;
    if(p.draws.empty())(*spent)[Dim::streams]=1;
    p.draws.push_back({stream,static_cast<U>(std::ranges::count(p.draws,stream,&Draw::stream)),*draw});
    U count=selected->min;
    if(selected->max!=selected->min){
        auto child=Root::demography_draw(core,stream+1);if(!child)return false;
        if(std::ranges::none_of(p.draws,[&](const Draw& d){return d.stream==stream+1;}))++(*spent)[Dim::streams];
        p.draws.push_back({stream+1,static_cast<U>(std::ranges::count(p.draws,stream+1,&Draw::stream)),*child});
        count+=*child&(static_cast<U>(selected->max)-selected->min);
    }
    // Instant start and resolution share the genuine start AgendaId.
    U id=p.id;
    if(r->modality%2){
        auto cut=Root::demography_cut(core,static_cast<B>(trigger==2||trigger==3?ProcessVerb::loss:ProcessVerb::resolve),
                                     p.id,p.generation,cause?cause:p.id,EntityId{cat.source},cut_bytes(p.roles.size()));
        if(!cut)return false;
        id=*cut;
    }else{
        const U streams=(*spent)[Dim::streams];*spent=Vector{};(*spent)[Dim::streams]=streams;
    }
    p.outcome=selected->id;p.trigger=trigger;
    if(selected->kind==3){
        s.wakes.erase(Wake{p.due,p.id,p.generation});
        if(p.care_deadline)s.wakes.erase(Wake{p.care_deadline,p.id,p.generation,2});
        ++p.changes;++p.generation;++p.losses;p.continued=true;p.due=core.now()+selected->continuation;
        s.wakes.emplace(Wake{p.due,p.id,p.generation});
        return spend(budget,a->second,*spent);
    }
    if(p.slot!=UINT32_MAX&&!Root::demography_rekey(core,p.slot,id,0,true))return false;
    if(trigger==2||trigger==3)++p.losses;
    s.wakes.erase(Wake{p.due,p.id,p.generation});
    if(p.care_deadline)s.wakes.erase(Wake{p.care_deadline,p.id,p.generation,2});
    p.terminal=id;p.count=static_cast<W>(count);p.phase=count?ProcessPhase::resolved_alive:ProcessPhase::resolved_none;
    auto held=future(cat,*r);if(!held)return false;
    // Keep a conservative full child reserve for a positive private plan.
    // No unit balance, EntityId or affiliation is published here.
    if(!count)*held=Vector{};
    if(!spend(budget,a->second,*spent,*held)||!release_stock(stock,a->second))return false;
    if(count)s.children.emplace(p.id,*held);
    else if(!release(s,r->unit,p.capacity))return false;
    return true;
}
bool Stage::process_due(Campaign& core,const Balance& balance,Budget& budget,StockBook& stock,ProcessState& s,U tick)const{
    if(core.now()!=tick)return false;
    while(!s.wakes.empty()&&s.wakes.begin()->due<=tick){
        const auto w=*s.wakes.begin();s.wakes.erase(s.wakes.begin());
        if(w.due!=tick)return false;
        auto at=s.processes.find(w.process);if(at==s.processes.end())return false;
        auto& p=at->second;
        if(p.phase!=ProcessPhase::running||p.generation!=w.generation)continue; // obsolete wake, no RNG
        if(w.kind==2){
            if(p.care_deadline!=tick)return false;
            if(!p.care_completed&&!process_resolve(core,budget,stock,s,p,3,0))return false;
            continue;
        }
        if(p.due!=tick)return false;
        B trigger=1;
        if(!p.continued){
            const auto* actor=balance.member(p.actor);
            if(!actor||actor->life!=1||actor->source)trigger=2;
            else if(!Root::inspect(core).development_action_allowed(EntityId{p.actor},p.rule))trigger=3;
        }
        if(!p.continued)for(const auto& role:p.roles){
            const auto* m=balance.member(role.person);
            if(!m||m->life!=1||m->source){trigger=2;break;}
            if(!Root::inspect(core).development_action_allowed(EntityId{role.person},p.rule))trigger=3;
        }
        if(trigger==1&&p.care_deadline&&!p.care_completed)trigger=3;
        if(trigger==1){
            auto snap=Root::inspect(core).timeline.snapshot();
            if(p.slot>=snap.anchors.size())return false;
            const auto& a=snap.anchors[p.slot];
            if(corerpg::detail::project(a,tick)<a.definition.rule.maximum)trigger=4;
        }
        if(!process_resolve(core,budget,stock,s,p,trigger,0))return false;
    }
    return true;
}
bool Stage::process_loss(Campaign& core,Balance& balance,Budget& budget,StockBook& stock,ProcessState& s,U person,U control)const{
    if(!balance.member(person)||balance.member(person)->life!=3||
       !Root::inspect(core).timeline.find(control))return false;
    if(!process_expire(core,budget,stock,s,core.now(),person))return false;
    for(auto& [_,p]:s.processes){
        if(p.phase!=ProcessPhase::running||std::ranges::find(p.unavailable,person)!=p.unavailable.end())continue;
        if(p.actor!=person&&std::ranges::none_of(p.roles,[&](const RoleInput& i){return i.person==person;}))continue;
        p.unavailable.push_back(person);
        if(!process_resolve(core,budget,stock,s,p,2,control))return false;
    }
    return true;
}
bool Stage::process_expire(Campaign& core,Budget& budget,StockBook& stock,ProcessState& s,U through,std::optional<U> lost)const{
    const auto& cat=authority_->catalog();
    for(auto& [id,a]:s.attempts){
        if(a.started||a.cancelled)continue;
        bool affected=lost&&(a.terms.actor==*lost||std::ranges::any_of(a.terms.roles,[&](const RoleInput& i){return i.person==*lost;}));
        if(!affected&&a.latest>=through)continue;
        const auto* r=cat.rule(a.terms.rule);if(!r)return false;
        const auto kids=future(cat,*r),spent=cuts(1,a.terms.roles.size());if(!kids||!spent)return false;
        auto event=Root::demography_cut(core,static_cast<B>(ProcessVerb::cancel),0,0,id,EntityId{cat.source},cut_bytes(a.terms.roles.size()));
        if(!event||!spend(budget,a,*spent,Vector{})||!release_stock(stock,a)||!release(s,r->unit,(*kids)[Dim::births]))return false;
        a.cancelled=true;
    }
    return true;
}
bool Stage::advance_process(U tick){
    if(tick<now()||Root::inspect(*core_).vital_pending()||epoch_==infinite||
       !process_horizon(*core_,cycle_,tick))return false;
    try{
        auto core=clone();if(!core)return false;
        auto s=cycle_;auto b=budget_;auto stock=stock_;
        if(!process_expire(*core,b,stock,s,tick,{}))return false;
        while(!s.wakes.empty()&&s.wakes.begin()->due<=tick){
            const U due=s.wakes.begin()->due;
            if(due<core->now()||core->advance(due,{}).status!=TimelineStatus::completed||
               !process_due(*core,balance_,b,stock,s,due))return false;
        }
        if(core->advance(tick,{}).status!=TimelineStatus::completed)return false;
        core_.swap(core);budget_.swap(b);stock_.swap(stock);cycle_.swap(s);++epoch_;return true;
    }catch(const std::bad_alloc&){return false;}catch(const std::length_error&){return false;}
}
bool Stage::process_care(Campaign& core,Budget& budget,StockBook& stock,ProcessState& state,
                         Process& p,Attempt& a,const ProcessCommand& cmd,U& completion)const {
    const auto& cat=authority_->catalog();const auto* rule=cat.rule(p.rule);
    if(!rule||rule->care.size()!=1||rule->obligations_spec.size()!=1||p.care_completed||!a.stock_held)return false;
    const auto& ob=rule->obligations_spec.front();const auto& effect=rule->care.front();
    const auto right=care_right(cat,*rule,cmd.intent);if(!right)return false;
    const auto actor=EntityId{p.actor};const U begin=core.now();U end{};
    if(!plus(begin,ob.effective,end)||end>=p.due||end>p.care_deadline||end==infinite||
       !process_horizon(core,state,end)||(!state.wakes.empty()&&state.wakes.begin()->due<=end))return false;
    const auto& root=Root::inspect(core);const auto* old=root.block().bodies.find(actor);
    // Closed evidence pack uses genuine initial enrollment or an existing
    // body row with fixed rate. Never construct or write a Body directly.
    const auto& rules=root.policy().body_rules;
    if(!rules||rules->catalog.size()!=1||effect.measure>rules->catalog[0].measures.size())return false;
    const auto& measure=rules->catalog[0].measures[effect.measure-1];
    I before=measure.initial;
    if(old){
        if(old->biology!=1||old->cells[effect.measure-1].rate!=0)return false;
        before=old->cells[effect.measure-1].value;
    }
    const I delta=effect.direction==1?-effect.amount:effect.amount;
    if(before+delta<measure.minimum||before+delta>measure.maximum)return false;
    if(!process_expire(core,budget,stock,state,end,{}))return false;
    auto consent=Root::demography_cut(core,static_cast<B>(ProcessVerb::change),p.id,p.generation+1,p.id,actor,cut_bytes(p.roles.size()));
    if(!consent)return false;
    U commitment=0,checkpoint_id=0,start_id=0,effects=0,work=0;
    using enum CommitmentOperation;
    const auto revision=core.revision();
    for(auto operation:{propose,accept,schedule,start,checkpoint,complete}){
        // A real Core commitment, not an elapsed-ticks surrogate. Each
        // stage is confirmed through Campaign's typed agenda.
        AgendaCommitment op{};op.operation=operation;
        op.commitment=operation==propose?0:commitment;
        op.principal=cmd.intent.principal;op.authority=cmd.intent.authority;op.provenance=cmd.intent.provenance;
        if(operation==propose){op.participant=actor;op.window={begin,end+1};op.cursor=1;}
        if(operation==checkpoint||operation==complete){op.generation=1;op.cursor=operation==complete?1:0;}
        AgendaRequest req;req.key={operation==checkpoint||operation==complete?end:begin,
                                   AgendaClass::autonomous,core.last_agenda_id()+1};req.actor=actor;
        if(operation!=propose)req.causes.push_back({commitment,CauseKind::association});
        if(operation==checkpoint)req.causes.push_back({start_id,CauseKind::association});
        AgendaCommitmentStep step(op);
        if(operation==checkpoint){
            step.set_effect(AgendaTransfer{root.state().profile.campaign,cmd.intent.principal,cmd.intent.authority,
                cmd.intent.provenance,704,{},actor,EntityId{cat.source},{},"stock","stock",1});
            req.lifecycle=AgendaLifecycle{};req.lifecycle->recipients={actor};
        }
        req.payload=step;
        const auto scheduled=core.schedule(req);
        if(scheduled!=TimelineStatus::completed)return false;
        if(operation==propose){
            commitment=req.key.id;
            AgendaCommitment expiry{};expiry.operation=expire;expiry.commitment=commitment;
            AgendaRequest deadline;deadline.key={end+1,AgendaClass::control,core.last_agenda_id()+1};
            deadline.actor=actor;deadline.payload=AgendaCommitmentStep(expiry);
            deadline.causes={{commitment,CauseKind::association}};
            if(core.schedule(deadline)!=TimelineStatus::completed)return false;
        }
        const auto advanced=core.advance(req.key.due,{});
        if(advanced.status!=TimelineStatus::completed)return false;
        effects+=advanced.effects;work+=advanced.processed;
        const auto* proof=Root::inspect(core).timeline.find(req.key.id);
        if(!proof||proof->receipt.state!=TimedState::accepted)return false;
        if(operation==start)start_id=req.key.id;
        if(operation==checkpoint)checkpoint_id=req.key.id;
        if(operation==complete)completion=req.key.id;
    }
    const auto& final=Root::inspect(core);const auto* progress=final.timeline.commitment(commitment);
    const auto* body=final.block().bodies.find(actor);
    if(!progress||progress->state!=CommitmentState::completed||progress->confirmed_ticks!=ob.effective||
       progress->checkpoint!=checkpoint_id||!body||body->biology!=1||body->tick!=end||
       body->cells[effect.measure-1].cause!=checkpoint_id||body->cells[effect.measure-1].value!=before+delta||
       body->cells[effect.measure-1].rate!=measure.rate||core.revision()!=revision+2)return false;
    if(!stock.spend(stock_owner(a)))return false;a.stock_held=false;
    const auto verify=[&](const StockKey& k){
        const auto* expected=stock.account(k);
        const auto current=typed::TypedState::property(final.world,EntityId{k.id},typed::PropertyId{k.property});
        const auto* scalar=current.value?std::get_if<typed::ScalarValue>(&*current.value):nullptr;
        const auto* value=scalar?std::get_if<typed::UnsignedValue>(scalar):nullptr;
        return expected&&value&&value->amount.value()==expected->value;
    };
    if(!verify(right->debit)||!verify(right->credit))return false;
    auto spent=cuts(8,p.roles.size());if(!spent)return false;
    (*spent)[Dim::revisions]=2;(*spent)[Dim::typed_bytes]=4096;(*spent)[Dim::physical]=effects;
    (*spent)[Dim::semantic]=8;(*spent)[Dim::work]=work+8;
    (*spent)[Dim::debit]=(*spent)[Dim::credit]=1;
    if(!spend(budget,a,*spent))return false;
    state.wakes.erase(Wake{p.due,p.id,p.generation});
    state.wakes.erase(Wake{p.care_deadline,p.id,p.generation,2});
    ++p.generation;++p.changes;
    state.wakes.emplace(Wake{p.due,p.id,p.generation});
    p.care_units=progress->confirmed_ticks;p.care_checkpoint=checkpoint_id;p.care_completed=completion;
    return true;
}

}
