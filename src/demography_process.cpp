#include "demography_stage.hpp"
#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include <algorithm>
#include <numeric>
#include <stdexcept>

namespace corerpg::psych::detail {
using namespace demography;
// Closed, disposable in-memory fork. The only caller is Stage; Only the closed DEV
// subset without pending crossings is accepted by Stage::open.
// Historical checkpoints continue to use checkpoint/restore_bonds.
std::unique_ptr<Campaign> Root::demography_fork(const Campaign& c) {
    const auto& from=inspect(c);
    if(!from.domain_vital()||(!from.seal->independent_vital&&!from.adaptation)||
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
       (!r.seal->independent_vital&&!r.adaptation)||r.current()||r.vital_due()||t.advancing_||t.last_id_==infinite)return {};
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
bool Root::demography_streams_free(const Campaign& c,U first,U last) noexcept {
    const auto& streams=c.root->rng.streams_;
    const auto it=streams.lower_bound(first);
    return it==streams.end()||it->first>last;
}
std::optional<U> Root::demography_draw(Campaign& c,U stream,std::optional<U> previous) {
    if(stream<process_stream_base+2)return {};
    if(previous){
        const auto* owned=c.root->rng.find_stream(stream);
        if(!owned||owned->state()!=*previous)return {};
    }else if(c.open_stream(stream)!=TimelineStatus::completed)return {};
    return c.root->rng.stream(stream).next();
}
}

namespace corerpg::psych::detail::demography {
namespace {
constexpr U cut_bytes(U roles) noexcept{return 1024+90*roles;}
constexpr U stream_base=process_stream_base;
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
    if(r.care.size()!=1||r.resources.size()!=2||c.source!=1||
       p.principal!=13||p.authority!=7||p.provenance!=97||
       !permits(c,p.principal,p.actor,p.authority,p.provenance,4,p.unit,p.rule,true,false)||
       !permits(c,p.principal,p.actor,p.authority,p.provenance,256,p.unit,p.rule,true,false))return {};
    const auto& debit=r.resources[0];const auto& credit=r.resources[1];
    if(std::ranges::count(p.roles,debit.role,&RoleInput::role)!=1)return {};
    auto who=std::ranges::find(p.roles,debit.role,&RoleInput::role)->person;
    if(who!=p.actor||credit.account!=c.source)return {};
    return StockRight{{who,debit.property,debit.unit},{c.source,credit.property,credit.unit},debit.amount};
}
bool terms(const Proposal& a,const Proposal& b){
    auto x=a,y=b;x.serial=0;y.serial=0;return x==y;
}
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
std::optional<Vector> future(const ClosedAuthority& c,const Rule& r,std::optional<U> actual={}){
    U n=0;for(const auto& o:r.outcomes)n=std::max<U>(n,o.max);
    if(actual){if(*actual>n)return {};n=*actual;}
    if(!n)return Vector{};
    Vector v;
    if(r.modality<=2){
        const auto plan=birth_plan(c,r,n);
        return plan?std::optional<Vector>{plan->total}:std::nullopt;
    }
    if(!permits(c.catalog(),12,c.catalog().source,7,97,8,r.unit,r.id,false,false))return {};
    v[Dim::births]=v[Dim::living]=v[Dim::latent]=v[Dim::deaths]=n;
    v[Dim::segments]=1;
    // Bound a retained segment and its private birth/provenance witness.
    v[Dim::extension]=v[Dim::envelope]=v[Dim::custody]=4096;
    v[Dim::metadata]=v[Dim::origin_bytes]=v[Dim::root]=v[Dim::generation]=8192;
    v[Dim::semantic]=1;v[Dim::work]=1;
    return v;
}
std::optional<Vector> reservation(const ClosedAuthority& c,const Rule& r,U roles){
    if(r.changes>max_changes||roles>16||r.steps<roles+3||(!r.resources.empty()&&r.care.empty()))return {};
    auto v=cuts(3+3*r.changes+roles+(r.care.empty()?0:8),roles);
    auto children=future(c,r);
    if(!v||!children)return {};
    (*v)[Dim::processes]=1;(*v)[Dim::streams]=2;(*v)[Dim::anchors]=r.modality%2;
    // A generation replaces the previous wake, never appends to it.
    // The logical due slot and optional care alarm are held by this
    // attempt until resolution or cancellation. Core 704 schedules use
    // separate pending entries. Neither is historical wake consumption.
    (*v)[Dim::wakes]=r.modality%2+U(!r.care.empty());
    (*v)[Dim::pending]=r.modality%2?1+r.changes:0;(*v)[Dim::work]=r.steps;
    (*v)[Dim::semantic]=std::max<U>(1,r.semantic);
    (*v)[Dim::physical]=r.physical;
    if(r.modality%2)(*v)[Dim::agenda]+=136;
    if(!r.care.empty()){
        (*v)[Dim::revisions]=CareCost::revisions;(*v)[Dim::typed_bytes]+=4096;
        (*v)[Dim::debit]=(*v)[Dim::credit]=1;(*v)[Dim::pending]+=CareCost::pending;
    }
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
// Only gestated profiles can require care. Once the alarm is retired
// the only possible successor is the resolution slot, even on a second
// continuation after the deadline. Rekeying never spends historical slots.
bool spend_after_care(Budget& budget,Attempt& a,const Vector& spent){
    auto remaining=a.held;
    if(!subtract(remaining,spent)||!remaining[Dim::wakes])return false;
    remaining[Dim::wakes]=1;
    return spend(budget,a,spent,remaining);
}
bool room(const Catalog& cat,const Balance& b,const ProcessState& s,U unit,U count,bool cohort){
    const auto* u=cat.unit(unit);const auto* x=b.counts(unit);
    if(!u||!x)return false;
    const U prior=s.unit_pending.contains(unit)?s.unit_pending.at(unit):0;
    U total{};if(!plus(prior,count,total))return false;
    if(total>u->births-x->b||total>u->deaths-x->d-x->reserved_d||
       total>u->living-x->i-x->l)return false;
    U local=0,global=0;
    for(const auto& [_,a]:s.attempts){
        const auto n=a.held[cohort?Dim::latent:Dim::identified];
        if(!plus(global,n,global)||(a.terms.unit==unit&&!plus(local,n,local)))return false;
    }
    if(!plus(local,count,local)||local>(cohort?u->l-x->l:u->i-x->i))return false;
    const auto* g=b.counts(0);
    return g&&s.total_pending<=cat.max_living-g->i-g->l&&count<=cat.max_living-g->i-g->l-s.total_pending&&
        (!cohort||(global<=cat.max_latent-g->l&&count<=cat.max_latent-g->l-global));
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
       proof->revision!=revision()||proof->authority!=authority_->digest())return false;
    if(cmd.verb==ProcessVerb::cancel)return proof->consenting.empty();
    // In the sealed 704 adapter the actor is the sole material caregiver.
    // The full historical roster remains part of the signed command.
    if(cmd.care)return proof->consenting.size()==1&&proof->consenting.front()==p.actor;
    std::size_t n=0;
    for(const auto& role:p.roles)if(!role.segment){
        if(!role.person||n>=proof->consenting.size()||proof->consenting[n++]!=role.person)return false;
    }
    // Segment quantities are authorized by the exact attested aggregate
    // command, not by manufacturing consent or an identity for a latent.
    return n==proof->consenting.size();
}
bool Stage::capacity(const Campaign& core,U rule,W role,U person,bool completion)const{
    const auto& root=Root::inspect(core);
    const EntityId id{person};
    if(!root.capable(id)||!root.development_action_allowed(id,rule))return false;
    for(const auto& g:authority_->gates())if(g.rule==rule&&g.role==role){
        // This profile has a single sealed, zero-rate measure. A person
        // without a first material checkpoint is at the catalog baseline.
        const auto& m=root.policy().body_rules->catalog.front().measures.front();
        const auto* body=root.block().bodies.find(id);
        if(body&&(body->biology!=1||body->tick>core.now()||body->cells[0].rate!=0))return false;
        const I actual=body?body->cells[0].value:m.initial;
        if(actual<(completion?g.completion:g.admission))return false;
    }
    return true;
}
// H1 reserves the worst reachable loss even before start. A voluntary
// absence buys its own complete peak. Unstarted proposals only cancel
// at that cut, so they cannot generate children in the 701 transaction.
std::optional<Vector> Stage::loss_peak(const ProcessState& s,U person,bool voluntary)const{
    const auto h=controls_.find(person);
    const auto found=s.affected.find(person);
    if(h==controls_.end()||found==s.affected.end())return {};
    Vector peak;
    peak[Dim::work]=voluntary?4:h->second[Dim::work];
    peak[Dim::semantic]=h->second[Dim::semantic];
    peak[Dim::participants]=2;
    std::map<U,U> concurrent;
    auto include=[&](const Proposal& q,bool running){
        const auto* rule=authority_->catalog().rule(q.rule);
        if(!rule||++concurrent[q.rule]>rule->concurrent)return false;
        auto cut=cuts(1,q.roles.size());
        if(rule->modality<=2&&(running||!voluntary)){
            U worst=0;
            const bool can_continue=std::ranges::any_of(rule->outcomes,[](const Outcome& o){
                return o.trigger==2&&o.kind==3;
            });
            for(const auto& o:rule->outcomes)
                if(o.trigger==2||(can_continue&&o.trigger==4))worst=std::max<U>(worst,o.max);
            if(worst){
                const auto plan=birth_plan(*authority_,*rule,worst);if(!plan)return false;
                // The shared terminal includes the service and children.
                // Keep the participants and dependencies of the input roles.
                cut=plan->paid;
                if(!plus((*cut)[Dim::participants],q.roles.size(),(*cut)[Dim::participants]))return false;
                (*cut)[Dim::dependencies]=q.roles.size();
            }
        }
        if(!cut)return false;
        for(auto d:{Dim::work,Dim::semantic,Dim::physical,Dim::participants,Dim::dependencies,Dim::candidates})
            if(!plus(peak[d],(*cut)[d],peak[d]))return false;
        peak[Dim::origin_record]=std::max(peak[Dim::origin_record],(*cut)[Dim::origin_record]);
        return peak[Dim::semantic]<=64&&peak[Dim::physical]<=64-peak[Dim::semantic];
    };
    for(U a:found->second.proposals)if(!include(s.attempts.at(a).terms,false))return {};
    for(U q:found->second.running)if(!include(s.attempts.at(s.processes.at(q).attempt).terms,true))return {};
    // The source is outside the resolution writer but publishes in the
    // same transaction. Its transfer counts against the physical cap.
    if(voluntary&&!plus(peak[Dim::physical],1,peak[Dim::physical]))return {};
    return peak;
}
// A loss is one control followed by all affected cuts. Persistent costs
// remain with their individual owners. Reserve only the *simultaneous*
// execution peaks here, so independent subjects can reuse the same window.
bool Stage::index_attempt(ProcessState& s,Budget& b,const Proposal& terms,U intent,U process,bool insert)const{
    std::set<U> people{terms.actor};
    for(const auto& role:terms.roles){
        if(!role.segment){people.insert(role.person);continue;}
        const auto* row=balance_.segment(*role.segment);
        if(!row||!role.quantity)return false;
        auto& held=s.segment_reserved[*role.segment];
        if(insert){
            if(held>row->quantity||role.quantity>row->quantity-held)return false;
            held+=role.quantity;
        }else{
            if(role.quantity>held)return false;
            held-=role.quantity;if(!held)s.segment_reserved.erase(*role.segment);
        }
    }
    for(const U id:people){
        // A terminal control has already retired this subject's joint
        // reserve when its catalog-authorized continuation ends later.
        if(!insert&&process&&!controls_.contains(id)&&!s.affected.contains(id)&&
           std::ranges::find(s.processes.at(process).unavailable,id)!=s.processes.at(process).unavailable.end())continue;
        auto& index=s.affected[id];
        auto& group=process?index.running:index.proposals;
        const U key=process?process:intent;
        if(insert){if(!group.insert(key).second)return false;}
        else if(!group.erase(key))return false;
        const Owner joint{6,id,0};
        if(index.proposals.empty()&&index.running.empty()){
            s.affected.erase(id);
            if(!b.consume(joint,{},{}))return false;
            continue;
        }
        const auto peak=loss_peak(s,id,false);
        if(!peak||!(b.reservation(joint)?b.replace(joint,*peak):b.reserve(joint,*peak)))return false;
    }
    return true;
}
bool Stage::process_roles(const Proposal& p,const Balance& b)const{
    const auto& cat=authority_->catalog();const auto* rule=cat.rule(p.rule);
    if(!rule||rule->unit!=p.unit||!cat.unit(p.unit))return false;
    auto active=[&](U id){const auto* m=b.member(id);return m&&m->life==1&&!m->source&&m->unit==p.unit&&
          sources_.contains(id);};
    if(!active(p.actor)||!capacity(*core_,p.rule,0,p.actor,false))return false;
    std::set<U> persons;std::map<SegmentKey,U> local;std::size_t i=0;
    for(const auto& role:rule->roles){
        W n=0;
        while(i<p.roles.size()&&p.roles[i].role==role.id){
            const auto& part=p.roles[i++];
            if(part.ordinal!=n++||n>role.max)return false;
            if(role.kind==1){
                if(part.segment||part.quantity||!active(part.person)||!capacity(*core_,p.rule,role.id,part.person,false)||
                   !persons.emplace(part.person).second||
                   std::ranges::find(role.allowed,b.member(part.person)->type)==role.allowed.end())return false;
            }else{
                if(!part.segment||part.person||!part.quantity||part.segment->unit!=p.unit||
                   std::ranges::find(role.allowed,part.segment->profile)==role.allowed.end())return false;
                const auto* row=b.segment(*part.segment);
                if(!row||!plus(local[*part.segment],part.quantity,local[*part.segment])||
                   local[*part.segment]>row->quantity)return false;
            }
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
            for(const auto& [_,p]:s.processes)if(p.rule==rule.id&&p.phase==ProcessPhase::running)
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
    for(const auto& [id,cut]:cycle_.births){
        put(id);bytes.insert(bytes.end(),cut.receipt.begin(),cut.receipt.end());
    }
    for(const auto& [k,n]:cycle_.segment_reserved){for(U v:{k.unit,k.profile,U(k.stage),U(k.cls),k.origin,U(k.ordinal),n})put(v);}
    for(const auto& [id,op]:cycle_.cohort_operations){put(id.first);put(id.second);put(op.second.event);for(auto n:op.second.created)put(n);}
    for(const auto& [id,cut]:cycle_.cohorts){put(id);put(cut.segment.quantity);put(cut.process);put(cut.generation);}
    for(const auto& row:balance_.segments()){for(U n:{row.unit,row.profile,U(row.stage),U(row.cls),row.origin,U(row.ordinal),row.quantity})put(n);}
    for(const auto& [id,a]:cycle_.attempts){put(id);put(a.cancelled);put(a.started);put(a.stock_held);for(U n:a.held.values)put(n);}
    for(const auto& w:cycle_.wakes){put(w.due);put(w.process);put(w.generation);put(w.kind);}
    for(const auto& [id,p]:cycle_.processes)for(const auto& d:p.draws){
        const auto* stream=Root::inspect(*core_).rng.find_stream(d.stream);put(stream?stream->state():0);
    }
    for(const auto& [k,d]:cycle_.dedup){put(k.first);put(k.second);put(d.second.event);}
    return sha256(bytes);
}
// Called on the disposable candidate exactly where the terminal is emitted.
// A care session can first expire proposals and then schedule several real
// commitments. Its consent event must not be inferred from the last ID.
std::optional<U> Stage::process_event(Campaign& core,ProcessState& s,const Proposal& terms,
    ProcessVerb verb,U attempt,U process,U generation,U cause,const ProcessCommand* cmd,
    Cancellation why,U context)const{
    const auto& cat=authority_->catalog();
    const auto* rule=cat.rule(terms.rule);
    const auto& t=Root::inspect(core).timeline;
    const auto ordinal=s.publication_ordinal(t.terminal_count());
    if(!rule||!ordinal||s.events.size()>=cat.journal)return {};
    ProcessCut cut;
    cut.prefix=t.terminal_count();cut.ordinal=*ordinal;cut.previous_id=core.last_agenda_id();
    cut.frontier=t.snapshot().frontier;cut.revision=core.revision();cut.binding=authority_->digest();
    cut.rule=rule->id;cut.version=rule->version;cut.attempt=attempt;cut.process=process;
    cut.marker=verb;cut.cause=cause;cut.cancellation=why;
    cut.kind=verb==ProcessVerb::loss?4:static_cast<B>(verb);
    cut.generation=cmd?cmd->generation:generation;cut.next_generation=generation;
    if(cmd){
        if(cmd->verb!=verb||cmd->intent!=terms||cmd->attempt!=attempt)return {};
        cut.actor=terms.actor;cut.principal=terms.principal;cut.authority=terms.authority;
        cut.provenance=terms.provenance;cut.serial=terms.serial;
        if(cmd->rate){
            const auto* rate=authority_->rate(cmd->rate);
            if(!rate||!authority_->progress(*rule,cmd->rate))return {};
            cut.rate=*rate;
        }
        if(verb==ProcessVerb::change)cut.change=cmd->care?3:1;
    }else{
        // Automatic transitions use the standing sealed rule. Do not copy
        // the voluntary serial or invent a new consent by a dead subject.
        cut.actor=cat.source;cut.principal=12;cut.authority=7;cut.provenance=97;
        const W operation=verb==ProcessVerb::cancel?16:8;
        if(!permits(cat,12,cat.source,7,97,operation,rule->unit,rule->id,false,false))return {};
        if(why==Cancellation::control)cut.control=context;
        else if(why!=Cancellation::none)cut.through=context;
    }
    const auto id=Root::demography_cut(core,static_cast<B>(verb),process,generation,cause,
        EntityId{cut.actor},cut_bytes(terms.roles.size()));
    if(!id||*id!=cut.previous_id+1||t.terminal_count()!=cut.prefix+1)return {};
    const auto* event=t.find(*id);
    if(!event||event->receipt.state!=TimedState::accepted||
       event->receipt.revision_before!=cut.revision||event->receipt.revision_after!=cut.revision)return {};
    cut.key=event->request.key;
    // Technical serial in this writer's domain, never an external OpKey.
    if(!cmd)cut.serial=*id;
    if(verb==ProcessVerb::propose){cut.attempt=*id;cut.latest=core.now();}
    if(!s.events.emplace(*id,std::move(cut)).second)return {};
    return id;
}
std::optional<ProcessReceipt> Stage::process(const ProcessCommand& cmd) {
    // All operations are disposable copies; none commits until the entire
    // prefix and all dimensions agree. Permission precedes protected lookup.
    if(!registry_||!cmd.intent.principal||!cmd.intent.serial)return {};
    const auto key=std::pair{cmd.intent.principal,cmd.intent.serial};
    const bool read=registry_->read_receipt(cmd,authority_->digest());
    const bool fresh=process_authorized(cmd);
    if(!read&&!fresh)return {};
    if(auto i=cycle_.dedup.find(key);i!=cycle_.dedup.end()){
        if(!read||i->second.first!=cmd)return {};
        const auto saved=cycle_.history.find(key);
        if(saved==cycle_.history.end()||saved->second.command!=cmd||
           saved->second.authority!=authority_->digest())return {};
        const auto& receipt=i->second.second;
        const auto found=cycle_.events.find(receipt.request_event);
        if(found==cycle_.events.end())return {};
        const auto& cut=found->second;
        if(cut.key.id!=receipt.request_event||cut.principal!=key.first||cut.serial!=key.second||
           cut.marker!=cmd.verb||cut.binding!=saved->second.authority||
           (cmd.care?cut.completed:cut.key.id)!=receipt.event)return {};
        return receipt;
    }
    if(!fresh||!cycle_.available(key,authority_->catalog().dedup)||Root::inspect(*core_).vital_pending()||epoch_==infinite)return {};
    const auto* actor=balance_.member(cmd.intent.actor);
    if(!actor||actor->life!=1||actor->source||!Root::inspect(*core_).capable(EntityId{cmd.intent.actor}))return {};
    try{
        const auto* approved=registry_->process(key.first,key.second);
        if(!approved||approved->command!=cmd)return {};
        const auto original=*approved;
        const auto& cat=authority_->catalog();const auto* rule=cat.rule(cmd.intent.rule);
        if(!rule||(cmd.verb!=ProcessVerb::cancel&&!cmd.care&&!process_roles(cmd.intent,balance_))||
           process_pending())return {};
        // Individual plans require DEV. Only the closed care adapter can transfer stock.
        if((rule->modality<=2&&!Root::inspect(*core_).development_state)||(!rule->resources.empty()&&rule->care.empty()))return {};
        auto core=clone();if(!core)return {};
        Population pop(*this);auto s=cycle_;auto b=budget_;auto stock=stock_;auto spent=cuts(1,cmd.intent.roles.size());
        if(!spent)return {};
        ProcessReceipt receipt{};receipt.verb=cmd.verb;
        if(cmd.verb==ProcessVerb::propose){
            // Expiry (including before H1) cannot depend on a new voluntary
            // approval. Check the standing cancellation grant before reserving.
            if(cmd.attempt||cmd.process||cmd.generation||cmd.rate||cmd.care||
               !permits(cat,12,cat.source,7,97,16,rule->unit,rule->id,false,false))return {};
            U open=0;
            for(const auto& [_,a]:s.attempts)if(!a.cancelled&&!a.started)++open;
            const U running=std::ranges::count_if(s.processes,[](const auto& pair){return pair.second.phase==ProcessPhase::running;});
            if(open+running>=cat.open||s.processes.size()+open>=cat.processes)return {};
            auto cost=reservation(*authority_,*rule,cmd.intent.roles.size());
            auto kids=future(*authority_,*rule);
            if(!cost||!kids||!room(cat,balance_,s,cmd.intent.unit,(*kids)[Dim::births],rule->modality>2))return {};
            // A proposal can require cancellation at the next H1 control.
            // Keep this priority-2 key clear of any earlier DEV deadline.
            if(b.held()[Dim::crosses]){
                const auto& root=Root::inspect(*core);
                for(const auto& [id,row]:root.development_state->rows){
                    const auto* profile=root.development_state->profile(row.profile);
                    auto due=root.timeline.temporal_frontier({id,profile->axes[1].subsystem});
                    if(due&&*due<=now()+1)return {};
                }
            }
            if((*kids)[Dim::crosses]){
                // One bounded, immediate maturation transition per child.
                // All simultaneously outstanding occurrences fit a Core step.
                if(b.held()[Dim::crosses]+(*kids)[Dim::crosses]>8)return {};
                auto profile=Root::inspect(*core).development_state->profile(cat.type(rule->output)->dev);
                const auto& axis=profile->axes[1];
                const U delay=static_cast<U>(axis.thresholds[0]);
                const auto& dev=*Root::inspect(*core).development_state;
                U through{};
                if(!plus(now(),delay+1,through)||!dev.covers(through,s.total_pending+(*kids)[Dim::births]))return {};
                for(const auto& x:profile->axes)
                    if(!horizon(through,0,through,development::safe_until(0,x.rate,x.maximum,now()),
                                dev.unclocked,s.total_pending+(*kids)[Dim::births]))return {};
            }
            // Proposal is valid for this exact confirmed tick only; start
            // revalidates the grant, actual state and horizon in a new cut.
            U latest{};
            if(!plus(now(),rule->duration_max,latest)||!process_horizon(*core,s,now(),(*kids)[Dim::births],latest))return {};
            Attempt a{cmd.intent,0,now(),false,false,false,*cost};
            if(!stock.reserve_future(owner(a),cat,*rule,(*kids)[Dim::births]))return {};
            if(!rule->care.empty()){auto right=care_right(cat,*rule,cmd.intent);
                if(!right||!stock.reserve(stock_owner(a),*right))return {};
                a.stock_held=true;
            }
            if(!b.reserve(owner(a),*cost)||!spend(b,a,*spent))return {};
            auto id=process_event(*core,s,cmd.intent,cmd.verb,0,0,0,0,&cmd);
            if(!id)return {};
            a.id=*id;s.attempts.emplace(*id,a);
            if(!index_attempt(s,b,a.terms,*id,0,true))return {};
            s.unit_pending[cmd.intent.unit]+=(*kids)[Dim::births];s.total_pending+=(*kids)[Dim::births];
            receipt.event=*id;
        }else{
            auto it=s.attempts.find(cmd.attempt);
            if(it==s.attempts.end()||!terms(it->second.terms,cmd.intent))return {};
            auto& a=it->second;
            auto kids=future(*authority_,*rule);if(!kids)return {};
            if(cmd.verb==ProcessVerb::cancel){
                if(a.cancelled||a.started||cmd.process||cmd.generation||cmd.rate||!balance_.member(cmd.intent.actor)||
                   balance_.member(cmd.intent.actor)->life!=1||balance_.member(cmd.intent.actor)->source)return {};
                auto id=process_event(*core,s,cmd.intent,cmd.verb,a.id,0,0,a.id,&cmd,Cancellation::voluntary);
                if(!id||!spend(b,a,*spent,Vector{})||!release_stock(stock,a)||!release(s,cmd.intent.unit,(*kids)[Dim::births]))return {};
                if(!stock.settle_future(owner(a),cat,*rule,0)||!index_attempt(s,b,a.terms,a.id,0,false))return {};
                a.cancelled=true;receipt.event=*id;
            }else if(cmd.verb==ProcessVerb::start){
                if(a.cancelled||a.started||cmd.process||cmd.generation||a.latest!=now())return {};
                U first{},latest{};
                if(!plus(now(),rule->duration_min,first)||!plus(now(),rule->duration_max,latest)||
                   !process_horizon(*core,s,now(),0,latest))return {};
                const bool gestated=rule->modality%2;
                if(gestated!=bool(cmd.rate))return {};
                auto id=process_event(*core,s,cmd.intent,cmd.verb,a.id,core->last_agenda_id()+1,1,a.id,&cmd);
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
                if(row.id>(infinite-stream_base-1)/2||
                   !Root::demography_streams_free(*core,stream_base+2*row.id,stream_base+2*row.id+1)||
                   !index_attempt(s,b,a.terms,a.id,0,false)||!index_attempt(s,b,a.terms,a.id,row.id,true))return {};
                auto& start_cut=s.events.at(*id);
                start_cut.earliest=first;start_cut.latest=latest;start_cut.due=row.due;
                if(!gestated&&!process_resolve(*core,pop,b,stock,s,row,1,0))return {};
                receipt.event=*id;receipt.process=*id;receipt.generation=row.generation;receipt.phase=row.phase;
                if(auto birth=s.births.find(row.terminal);birth!=s.births.end())
                    for(const auto& child:birth->second.siblings)receipt.created.push_back(child.id);
            }else if(cmd.verb==ProcessVerb::change){
                auto i=s.processes.find(cmd.process);
                if(!a.started||a.cancelled||i==s.processes.end()||i->second.attempt!=a.id)return {};
                auto& p=i->second;
                if(p.phase!=ProcessPhase::running||p.generation!=cmd.generation||!p.subsystem||
                   p.changes>=rule->changes||(p.continued&&!cmd.care)||now()>=p.due)return {};
                if(cmd.care){
                    // The attempt terms, live process and generation must all
                    // match before narrowing eligibility to the current act.
                    if(p.rule!=rule->id||p.actor!=cmd.intent.actor||p.roles!=cmd.intent.roles||
                       p.principal!=cmd.intent.principal||actor->unit!=rule->unit||
                       !sources_.contains(p.actor)||rule->obligations_spec.size()!=1||
                       !capacity(*core,p.rule,0,p.actor,false)||
                       !capacity(*core,p.rule,rule->obligations_spec.front().role,p.actor,false))return {};
                    U completion{};
                    if(cmd.rate||!process_care(*core,b,stock,s,p,a,cmd,completion))return {};
                    receipt.event=completion;receipt.process=p.id;receipt.generation=p.generation;receipt.phase=p.phase;
                }else{
                if(!cmd.rate||p.rate_key==cmd.rate||
                   (p.care_deadline&&!p.care_completed&&p.changes+1>=rule->changes))return {};
                auto rate=authority_->progress(*rule,cmd.rate);if(!rate)return {};
                auto id=process_event(*core,s,cmd.intent,cmd.verb,a.id,p.id,p.generation+1,p.id,&cmd);
                if(!id||!Root::demography_rekey(*core,p.slot,*id,rate->first,false))return {};
                const auto snap=Root::inspect(*core).timeline.snapshot();
                auto due=next_due(snap.anchors[p.slot],now(),p.earliest,p.latest);if(!due)return {};
                s.wakes.erase(Wake{p.due,p.id,p.generation});
                if(p.care_deadline)s.wakes.erase(Wake{p.care_deadline,p.id,p.generation,2});
                s.events.at(*id).due=*due;
                p.due=*due;p.rate_key=cmd.rate;++p.generation;++p.changes;
                s.wakes.emplace(Wake{p.due,p.id,p.generation});
                if(p.care_deadline&&!p.care_completed&&p.care_deadline<=p.due)s.wakes.emplace(Wake{p.care_deadline,p.id,p.generation,2});
                if(!spend(b,a,*spent))return {};
                receipt.event=*id;receipt.process=p.id;receipt.generation=p.generation;receipt.phase=p.phase;
                }
            }else return {};
        }
        if(s.events.empty())return {};
        const auto& request=s.events.rbegin()->second;
        if(request.principal!=key.first||request.serial!=key.second||request.marker!=cmd.verb||
           (cmd.care?request.completed:request.key.id)!=receipt.event)return {};
        receipt.request_event=request.key.id;
        const auto* proof=registry_->process(key.first,key.second);
        if(!proof||*proof!=original||!process_authorized(cmd)||!refresh_care_peak(s,b)||!s.history.emplace(key,original).second||
           !s.dedup.emplace(key,std::pair{cmd,receipt}).second)return {};
        pop.publish(*this);core_.swap(core);budget_.swap(b);stock_.swap(stock);cycle_.swap(s);process_mode_=true;++epoch_;
        return receipt;
    }catch(const std::bad_alloc&){return {};}catch(const std::length_error&){return {};}
}
bool Stage::process_resolve(Campaign& core,Population& pop,Budget& budget,StockBook& stock,ProcessState& s,Process& p,B trigger,U cause,U retire_person)const {
    const auto& cat=authority_->catalog();const auto* r=cat.rule(p.rule);
    auto a=s.attempts.find(p.attempt);
    if(!r||a==s.attempts.end()||p.phase!=ProcessPhase::running||core.now()>p.latest||!trigger||trigger>4)return false;
    const auto observed=trigger;const auto first_draw=p.draws.size();
    // Any continuation that cannot legally fit the original window is a
    // catalog-defined biological limit (4), never a technical failure.
    if(trigger==2||trigger==3){
        const auto it=std::ranges::find_if(r->outcomes,[&](const Outcome& o){return o.trigger==trigger&&o.kind==3;});
        if(it!=r->outcomes.end()&&(p.changes>=r->changes||it->continuation>p.latest-core.now()))trigger=4;
    }
    std::optional<ProcessState::CohortBirth> aggregate;
    auto care_peak=[](const Budget& b,std::optional<ProcessState::CohortBirth::CarePeak>& image){
        if(const auto* shared=b.reservation({8,1,0})){
            image.emplace(ProcessState::CohortBirth::CarePeak{(*shared)[Dim::semantic],(*shared)[Dim::work],
                (*shared)[Dim::participants],(*shared)[Dim::dependencies]});
            // Fail closed if this private owner ever acquires another dimension.
            return image->vector()==*shared;
        }
        image.reset();return true;
    };
    if(r->modality>2){
        // Instant start is itself the terminal. Use the live predecessor,
        // never the already published start in the disposable candidate.
        const auto& prior=r->modality%2?core:*core_;
        const auto& timeline=Root::inspect(prior).timeline;
        const auto& before_budget=r->modality%2?budget:budget_;
        auto& cut=aggregate.emplace();
        cut.process=p.id;cut.generation=p.generation;cut.rule=r->id;
        cut.tick=core.now();cut.prefix=timeline.terminal_count();cut.version=r->version;
        cut.frontier=timeline.snapshot().frontier;cut.previous_id=prior.last_agenda_id();
        const auto ordinal=s.publication_ordinal(cut.prefix);if(!ordinal)return false;
        cut.ordinal=*ordinal;
        cut.revision_before=prior.revision();cut.attempt=p.attempt;cut.cause=cause?cause:(r->modality%2?p.id:p.attempt);
        cut.trigger=trigger;cut.terms=a->second.terms;cut.authority=authority_->digest();
        cut.pending_before=(r->modality%2?s:cycle_).total_pending;
        cut.before=*pop.balance.counts(0);cut.local_before=*pop.balance.counts(r->unit);
        const auto* reserved=before_budget.reservation(owner(a->second));if(!reserved)return false;
        cut.reserved_before=*reserved;cut.held_before=before_budget.held();cut.used_before=before_budget.used();
        if(!care_peak(before_budget,cut.care_before))return false;
    }
    auto finish_aggregate=[&](U id,bool born)->bool{
        if(!aggregate)return true;
        auto& cut=*aggregate;
        const auto& timeline=Root::inspect(core).timeline;
        const auto* event=timeline.find(id);
        if(!event||cut.previous_id==infinite||id!=cut.previous_id+1||
           timeline.terminal_count()!=cut.prefix+1||(cut.frontier&&*cut.frontier>=event->request.key))return false;
        const auto* marker=corerpg::detail::i6::demography_cut(event->request);
        if(!marker||marker->process!=cut.process||marker->generation!=cut.generation||
           marker->cause!=cut.cause||marker->kind!=static_cast<B>(r->modality==4?ProcessVerb::start:
               trigger==2||trigger==3?ProcessVerb::loss:ProcessVerb::resolve)||
           event->receipt.state!=TimedState::accepted||event->receipt.revision_before!=cut.revision_before||
           event->receipt.revision_after!=core.revision()||core.revision()!=cut.revision_before)return false;
        cut.key=event->request.key;cut.revision_after=core.revision();cut.generation_after=p.generation;
        cut.outcome=p.outcome;cut.pending_after=s.total_pending;
        cut.after=*pop.balance.counts(0);cut.local_after=*pop.balance.counts(r->unit);
        if(const auto* held=budget.reservation(owner(a->second)))cut.reserved_after=*held;
        if(!care_peak(budget,cut.care_after))return false;
        cut.held_after=budget.held();cut.used_after=budget.used();
        return (born?s.cohorts:s.aggregate_nonbirths).emplace(id,std::move(cut)).second;
    };
    // Finalize this cut's owners before taking its AFTER image. A fatal
    // fan-out keeps the dying subject's simultaneous right until the last
    // affected cut; preceding cuts must retain their own exact states.
    auto settle_cut_owners=[&]{
        if(retire_person&&s.affected.erase(retire_person)&&
           !budget.consume({6,retire_person,0},{},{}))return false;
        return refresh_care_peak(s,budget);
    };
    U weights=0;for(const auto& o:r->outcomes)if(o.trigger==trigger)weights+=o.weight;
    if(!weights||(weights&(weights-1))||p.id>=(infinite-stream_base)/2)return false;
    const U stream=stream_base+2*p.id;
    auto next=[&](U id)->std::optional<U>{
        std::optional<U> previous;
        U ordinal=0;
        for(const auto& d:p.draws)if(d.stream==id){
            if(d.ordinal!=ordinal++)return {};
            previous=d.after;
        }
        auto value=Root::demography_draw(core,id,previous);
        if(!value)return {};
        const auto* rng=Root::inspect(core).rng.find_stream(id);
        if(!rng)return {};
        p.draws.push_back({id,ordinal,*value,rng->state()});
        return value;
    };
    const bool first=p.draws.empty();
    auto draw=next(stream);if(!draw)return false;
    U x=*draw&(weights-1);const Outcome* selected=nullptr;
    for(const auto& o:r->outcomes)if(o.trigger==trigger){if(x<o.weight){selected=&o;break;}x-=o.weight;}
    if(!selected)return false;
    auto spent=cuts(1,p.roles.size());if(!spent)return false;
    if(first)(*spent)[Dim::streams]=1;
    U count=selected->min;
    if(selected->max!=selected->min){
        if(std::ranges::none_of(p.draws,[&](const Draw& d){return d.stream==stream+1;}))++(*spent)[Dim::streams];
        auto child=next(stream+1);if(!child)return false;
        count+=*child&(static_cast<U>(selected->max)-selected->min);
    }
    // Retain the exact previous frontier, including terminal order.
    // The instant start is already in this candidate, not in the live root.
    std::optional<BirthCut> prefix;
    if(count&&r->modality<=2){
        const auto& prior=r->modality==1?core:*core_;
        const auto& timeline=Root::inspect(prior).timeline;
        auto& cut=prefix.emplace();
        cut.prefix=timeline.terminal_count();cut.frontier=timeline.snapshot().frontier;
        cut.previous_id=prior.last_agenda_id();cut.p_before=s.total_pending;
        cut.held_before=(r->modality==1?budget:budget_).held();
        cut.used_before=(r->modality==1?budget:budget_).used();
    }
    // Instant start and resolution share the genuine start AgendaId.
    U id=p.id;
    if(r->modality%2){
        auto cut=process_event(core,s,a->second.terms,trigger==2||trigger==3?ProcessVerb::loss:ProcessVerb::resolve,
                               p.attempt,p.id,p.generation,cause?cause:p.id,nullptr);
        if(!cut)return false;
        id=*cut;
    }else{
        const U streams=(*spent)[Dim::streams];*spent=Vector{};(*spent)[Dim::streams]=streams;
    }
    auto& witness=s.events.at(id);
    witness.observed_trigger=observed;witness.effective_trigger=trigger;witness.control=cause;
    witness.outcome=selected->id;witness.quantity=static_cast<W>(count);witness.due=p.due;
    witness.draws.assign(p.draws.begin()+first_draw,p.draws.end());
    p.outcome=selected->id;p.trigger=trigger;
    if(selected->kind==3){
        s.wakes.erase(Wake{p.due,p.id,p.generation});
        if(p.care_deadline)s.wakes.erase(Wake{p.care_deadline,p.id,p.generation,2});
        ++p.changes;++p.generation;++p.losses;p.continued=true;p.due=core.now()+selected->continuation;
        witness.next_generation=p.generation;
        s.wakes.emplace(Wake{p.due,p.id,p.generation});
        if(p.care_deadline>core.now()&&!p.care_completed&&p.care_deadline<p.due)
            s.wakes.emplace(Wake{p.care_deadline,p.id,p.generation,2});
        const bool ok=p.care_deadline&&!p.care_completed&&p.care_deadline<=core.now()
            ?spend_after_care(budget,a->second,*spent):spend(budget,a->second,*spent);
        return ok&&settle_cut_owners()&&finish_aggregate(id,false);
    }
    if(p.slot!=UINT32_MAX&&!Root::demography_rekey(core,p.slot,id,0,true))return false;
    if(trigger==2||trigger==3)++p.losses;
    s.wakes.erase(Wake{p.due,p.id,p.generation});
    if(p.care_deadline)s.wakes.erase(Wake{p.care_deadline,p.id,p.generation,2});
    p.terminal=id;p.count=static_cast<W>(count);p.phase=count?ProcessPhase::resolved_alive:ProcessPhase::resolved_none;
    auto held=future(*authority_,*r,count);if(!held)return false;
    if(!spend(budget,a->second,*spent,*held)||!release_stock(stock,a->second)||
       !stock.settle_future(owner(a->second),cat,*r,count)||
       !release(s,r->unit,p.capacity-count)||
       !index_attempt(s,budget,a->second.terms,p.attempt,p.id,false))return false;
    p.capacity=count;
    if(!settle_cut_owners())return false;
    if(prefix)return admit_birth(core,pop,budget,stock,s,p,a->second,*r,std::move(*prefix));
    if(count){
        Segment row{r->unit,r->cohort,r->stage,2,id,0,count};
        if(!aggregate)return false;
        auto& cut=*aggregate;cut.segment=row;cut.quantity=static_cast<W>(count);
        auto paid=*held;paid[Dim::deaths]=0;
        Vector right;right[Dim::deaths]=count;
        if(!pop.balance.cohort_birth(row,r->id)||!budget.consume(owner(a->second),paid,{})||
           !budget.reserve(segment_owner(key_of(row)),right)||!release(s,r->unit,count))return false;
        a->second.held={};cut.charged=paid;cut.death_right=right;
    }
    return finish_aggregate(id,count!=0);
}
bool Stage::process_due(Campaign& core,Population& pop,Budget& budget,StockBook& stock,ProcessState& s,U tick)const{
    if(core.now()!=tick)return false;
    if(!s.wakes.empty()&&s.wakes.begin()->due<=tick){
        const auto w=*s.wakes.begin();s.wakes.erase(s.wakes.begin());
        if(w.due!=tick)return false;
        auto at=s.processes.find(w.process);if(at==s.processes.end())return false;
        auto& p=at->second;
        if(p.phase!=ProcessPhase::running||p.generation!=w.generation)return true; // obsolete wake, no RNG
        if(w.kind==2){
            if(p.care_deadline!=tick)return false;
            if(!p.care_completed&&!process_resolve(core,pop,budget,stock,s,p,3,0))return false;
            return true;
        }
        if(p.due!=tick)return false;
        B trigger=1;
        // A death already handled by a catalog continuation removes only
        // that party. A temporary absence must have ended at the next cut.
        auto verify=[&](U person,W role){
            if(std::ranges::find(p.unavailable,person)!=p.unavailable.end())return;
            const auto* m=pop.balance.member(person);
            if(!m||m->life==3||m->source){trigger=2;return;}
            if(trigger!=2&&(m->life!=1||!capacity(core,p.rule,role,person,true)))trigger=3;
        };
        verify(p.actor,0);
        for(const auto& role:p.roles)if(!role.segment)verify(role.person,role.role);
        if(trigger==1&&p.care_deadline&&!p.care_completed)trigger=3;
        if(trigger==1){
            auto snap=Root::inspect(core).timeline.snapshot();
            if(p.slot>=snap.anchors.size())return false;
            const auto& a=snap.anchors[p.slot];
            if(corerpg::detail::project(a,tick)<a.definition.rule.maximum)trigger=4;
        }
        if(!process_resolve(core,pop,budget,stock,s,p,trigger,0))return false;
    }
    return true;
}
bool Stage::process_loss(Campaign& core,Population& pop,Budget& budget,StockBook& stock,ProcessState& s,U person,U control)const{
    const auto* m=pop.balance.member(person);
    if(!m||(m->life!=2&&m->life!=3)||!Root::inspect(core).timeline.find(control))return false;
    const auto index=s.affected.find(person);
    if(index==s.affected.end())return true;
    const B life=m->life; // a birth may replace the candidate balance
    const auto targets=index->second.running;
    const auto proposals=index->second.proposals;
    // Expiries precede any loss resolution in this compound act; finish
    // their shared reservation change before the first resolution's BEFORE.
    if(!process_expire(core,budget,stock,s,proposals,Cancellation::control,control)||!refresh_care_peak(s,budget))return false;
    for(U id:targets){
        auto& p=s.processes.at(id);
        if(p.phase!=ProcessPhase::running)return false;
        if(life==3)p.unavailable.push_back(person);
        const U retire=life==3&&id==*targets.rbegin()?person:0;
        if(!process_resolve(core,pop,budget,stock,s,p,2,control,retire))return false;
    }
    // No resolution cut exists for a proposal-only control.
    if(targets.empty()&&life==3&&s.affected.erase(person)&&!budget.consume({6,person,0},{},{}))return false;
    return true;
}
bool Stage::process_expire(Campaign& core,Budget& budget,StockBook& stock,ProcessState& s,const std::set<U>& targets,Cancellation why,U context)const{
    const auto& cat=authority_->catalog();
    for(U id:targets){
        auto& a=s.attempts.at(id);
        const auto* r=cat.rule(a.terms.rule);if(!r)return false;
        const auto kids=future(*authority_,*r),spent=cuts(1,a.terms.roles.size());if(!kids||!spent)return false;
        // The first excluded tick is invariant under splitting advance(T).
        // Do not retain the caller's arbitrary final horizon as a cause.
        if(why==Cancellation::horizon&&a.latest>=context)return false;
        auto event=process_event(core,s,a.terms,ProcessVerb::cancel,id,0,0,id,nullptr,why,
                                 why==Cancellation::horizon?a.latest+1:context);
        if(!event||!spend(budget,a,*spent,Vector{})||!release_stock(stock,a)||!release(s,r->unit,(*kids)[Dim::births]))return false;
        if(!stock.settle_future(owner(a),cat,*r,0)||!index_attempt(s,budget,a.terms,id,0,false))return false;
        a.cancelled=true;
    }
    return true;
}
namespace {
auto first_expiry(const ProcessState& s,U through){
    return std::ranges::find_if(s.attempts,[through](const auto& entry){
        const auto& a=entry.second;
        return !a.started&&!a.cancelled&&a.latest<through;
    });
}
}
bool Stage::process_pending()const{
    return Root::inspect(*core_).timeline.continuation().has_value()||
        (!cycle_.wakes.empty()&&cycle_.wakes.begin()->due<=now())||
        first_expiry(cycle_,now())!=cycle_.attempts.end();
}
bool Stage::advance_process(U tick){
    if(tick<now()||Root::inspect(*core_).vital_pending()||epoch_==infinite||
       !process_horizon(*core_,cycle_,tick))return false;
    try{
        // Each unrelated expiry or wake is a separate, already funded act.
        // On failure the published prefix (including H1) survives. Retry
        // starts at the same earliest outstanding key, never a later one.
        for(;;){
            const auto expiry=first_expiry(cycle_,tick);
            const bool expire=expiry!=cycle_.attempts.end();
            const bool wake=!cycle_.wakes.empty()&&cycle_.wakes.begin()->due<=tick;
            const auto resume=Root::inspect(*core_).timeline.continuation();
            if(!expire&&!wake&&!resume&&tick==now())return true;
            auto core=clone();if(!core)return false;
            Population pop(*this);auto s=cycle_;auto b=budget_;auto stock=stock_;
            if(resume){
                // Resume the actual queue at the published control tick.
                // Never include a later horizon in this confirmation.
                if(resume->horizon!=now()||resume->next.due!=now()||
                   resume->next.priority!=AgendaClass::temporal_crossing||
                   core->advance(now(),{}).status!=TimelineStatus::completed||
                   core->last_agenda_id()<=last()||!settle_crossings(*core,b,last()))return false;
            }else if(expire){
                if(!process_expire(*core,b,stock,s,{expiry->first},Cancellation::horizon,tick))return false;
            }else{
                const U due=wake?s.wakes.begin()->due:tick;
                if(due<now()||core->advance(due,{}).status!=TimelineStatus::completed||
                   !settle_crossings(*core,b,last())||(wake&&!process_due(*core,pop,b,stock,s,due)))return false;
            }
            const U added=core->last_agenda_id()-last();
            if(added>infinite-epoch_||!refresh_care_peak(s,b))return false;
            pop.publish(*this);core_.swap(core);budget_.swap(b);stock_.swap(stock);cycle_.swap(s);epoch_+=added;
        }
    }catch(const std::bad_alloc&){return false;}catch(const std::length_error&){return false;}
}
// A material care session is indivisible. Open proposals expire before
// its checkpoint. Fund their joint peak on admission, without pooling
// their persistent charges or spending any subject's H1 reserve.
bool Stage::refresh_care_peak(const ProcessState& s,Budget& budget)const{
    const Owner joint{8,1,0};
    Vector expiries,peak;
    constexpr Dim dims[]={Dim::semantic,Dim::work,Dim::participants,Dim::dependencies};
    for(const auto& [_,a]:s.attempts)if(!a.started&&!a.cancelled){
        const auto cost=cuts(1,a.terms.roles.size());if(!cost)return false;
        for(auto d:dims)if(!plus(expiries[d],(*cost)[d],expiries[d]))return false;
    }
    for(const auto& [_,a]:s.attempts)if(a.stock_held){
        const auto cost=cuts(1,a.terms.roles.size());if(!cost)return false;
        auto session=*cost;
        session[Dim::semantic]=CareCost::semantic;session[Dim::work]=CareCost::work;
        for(auto d:dims){
            // A proposed session replaces its own expiry on start.
            U amount=expiries[d]-(a.started?0:(*cost)[d]);
            if(!plus(amount,session[d],amount))return false;
            peak[d]=std::max(peak[d],amount);
        }
    }
    if(!peak[Dim::semantic])return !budget.reservation(joint)||budget.consume(joint,{},{});
    return budget.reservation(joint)?budget.replace(joint,peak):budget.reserve(joint,peak);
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
    I before=measure.initial;U prior_effect=0;
    if(old){
        if(old->biology!=1||old->cells[effect.measure-1].rate!=0)return false;
        before=old->cells[effect.measure-1].value;
        prior_effect=old->cells[effect.measure-1].cause;
        const auto* previous=root.timeline.find(prior_effect);
        if(!previous||previous->receipt.state!=TimedState::accepted||previous->request.actor!=actor)return false;
    }
    const I delta=effect.direction==1?-effect.amount:effect.amount;
    if(before+delta<measure.minimum||before+delta>measure.maximum)return false;
    std::set<U> expiring;
    for(const auto& [id,other]:state.attempts)
        if(!other.started&&!other.cancelled&&other.latest<end)expiring.insert(id);
    if(!budget.reservation({8,1,0})||!process_expire(core,budget,stock,state,expiring,Cancellation::care,end))return false;
    auto consent=process_event(core,state,cmd.intent,cmd.verb,a.id,p.id,p.generation+1,p.id,&cmd);
    if(!consent)return false;
    U commitment=0,checkpoint_id=0,start_id=0,effects=0,work=0;
    using enum CommitmentOperation;
    const auto revision=core.revision();
    for(auto operation:{propose,accept,schedule,start,checkpoint,complete}){
        // A real Core commitment, not an elapsed-ticks surrogate. Each
        // stage is confirmed through Campaign's typed agenda.
        // Only a prepaid priority-0 expiry from the preceding completed
        // commitment can be pending here. Drain it before accounting the
        // new checkpoint, even if both share a tick. No private wake may
        // fall inside this indivisible interval (checked above).
        if(operation==checkpoint&&core.advance(end,{}).status!=TimelineStatus::completed)return false;
        AgendaCommitment op{};op.operation=operation;
        op.commitment=operation==propose?0:commitment;
        op.principal=cmd.intent.principal;op.authority=cmd.intent.authority;op.provenance=cmd.intent.provenance;
        if(operation==propose){op.participant=actor;op.window={begin,end+1};op.cursor=1;}
        if(operation==checkpoint||operation==complete){op.generation=1;op.cursor=operation==complete?1:0;}
        AgendaRequest req;req.key={operation==checkpoint||operation==complete?end:begin,
                                   AgendaClass::autonomous,core.last_agenda_id()+1};req.actor=actor;
        if(operation==checkpoint&&prior_effect)req.causes.push_back({prior_effect,CauseKind::requires_success});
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
    if(!stock.spend(stock_owner(a)))return false;
    a.stock_held=false;
    const auto verify=[&](const StockKey& k){
        const auto* expected=stock.account(k);
        const auto current=typed::TypedState::property(final.world,EntityId{k.id},typed::PropertyId{k.property});
        const auto* scalar=current.value?std::get_if<typed::ScalarValue>(&*current.value):nullptr;
        const auto* value=scalar?std::get_if<typed::UnsignedValue>(scalar):nullptr;
        return expected&&value&&value->amount.value()==expected->value;
    };
    if(!verify(right->debit)||!verify(right->credit))return false;
    auto spent=cuts(8,p.roles.size());if(!spent)return false;
    if(effects>CareCost::physical-2||work>CareCost::work-CareCost::semantic-2)return false;
    (*spent)[Dim::revisions]=CareCost::revisions;(*spent)[Dim::typed_bytes]=4096;
    (*spent)[Dim::physical]=CareCost::physical;(*spent)[Dim::semantic]=CareCost::semantic;
    (*spent)[Dim::work]=CareCost::work;
    (*spent)[Dim::debit]=(*spent)[Dim::credit]=1;
    // The private care alarm has no successor after successful 704.
    if(!spend_after_care(budget,a,*spent))return false;
    state.wakes.erase(Wake{p.due,p.id,p.generation});
    state.nonterminal_publications+=7; // six schedules plus deadline
    state.wakes.erase(Wake{p.care_deadline,p.id,p.generation,2});
    ++p.generation;++p.changes;
    state.wakes.emplace(Wake{p.due,p.id,p.generation});
    auto& change=state.events.at(*consent);
    change.checkpoint=checkpoint_id;change.completed=completion;change.due=p.due;
    p.care_units=progress->confirmed_ticks;p.care_checkpoint=checkpoint_id;p.care_completed=completion;
    return true;
}

}
