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
}
std::optional<Account> stock_account_for(const typed::detail::State& state,U id,std::string_view property) {
    const auto* person=state.entity(EntityId{id});if(!person)return {};
    const auto* p=state.profile.schema.find_property({person->type,typed::PropertyId{property}});
    const auto* spec=p?std::get_if<typed::ScalarSpec>(&p->value):nullptr;
    const auto* num=spec?std::get_if<typed::UnsignedSpec>(spec):nullptr;
    if(!num||p->presence!=typed::Presence::required||p->mutability!=typed::Mutability::effect_mutable)return {};
    const auto* record=state.property({EntityId{id},typed::PropertyId{property}});
    const auto* scalar=record?std::get_if<typed::ScalarValue>(&record->value):nullptr;
    const auto* value=scalar?std::get_if<typed::UnsignedValue>(scalar):nullptr;
    if(!value||value->unit!=num->unit)return {};
    return Account{id,std::string(property),std::string(num->unit.value()),value->amount.value(),num->min.value(),num->max.value()};
}
namespace {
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
namespace {
bool care_authorize(const WorldState& w,const AgendaRequest& r,const AgendaRecord* prior)noexcept {
    if(vital_authorize(w,r,prior))return true;
    const auto* step=std::get_if<AgendaCommitmentStep>(&r.payload);
    if(!step||step->batch())return false;
    const auto& op=step->operation;
    if(op.principal!=13||op.authority!=7||op.provenance!=97)return false;
    using enum CommitmentOperation;
    if(op.operation==propose)return op.participant==r.actor&&op.cursor==1&&!step->effect();
    if(op.operation!=accept&&op.operation!=schedule&&op.operation!=start&&op.operation!=checkpoint&&op.operation!=complete)return false;
    const auto* parent=prior?std::get_if<AgendaCommitmentStep>(&prior->request.payload):nullptr;
    if(!parent||parent->operation.operation!=propose||prior->request.actor!=r.actor)return false;
    if(op.operation!=checkpoint)return !step->effect();
    const auto* t=step->effect();
    return t&&t->action_kind==704&&t->principal==13&&t->authority==7&&t->provenance==97&&
        t->source==r.actor&&t->target==EntityId{1}&&t->debit=="stock"&&t->credit=="stock"&&t->magnitude==1;
}
}
AgendaAuthorization closed_care_authorize() noexcept {return care_authorize;}
typed::CompositeValidator closed_fixture_validator() noexcept { return fixture_domain; }
bool StockBook::insert(Account a){
    if(!a.id||a.property.empty()||a.unit.empty()||a.min>a.value||a.value>a.max)return false;
    auto key=stock_key(a);return rows_.emplace(std::move(key),Row{std::move(a),0,0}).second;
}
const Account* StockBook::account(const StockKey& k)const noexcept{
    const auto i=rows_.find(k);return i==rows_.end()?nullptr:&i->second.account;
}
// A potential child has no identity or account yet. Its own debit is
// certified by the immutable template and schema. Only the service credit
// competes with already live accounts, other processes and material care.
bool StockBook::reserve_future(Owner owner,const Catalog& c,const Rule& rule,U count) {
    if(rule.modality>2||!count)return true;
    const auto* t=c.initial(rule.initial);
    if(!owner.id||!t||t->type!=rule.output||t->properties.size()!=1||future_.contains(owner))return false;
    const auto& x=t->properties.front();
    const StockKey key{c.source,x.name,x.unit};
    if(x.name!="stock"||x.scale||x.value.tag!=1||!x.value.bits||!hold(key,count,true))return false;
    return future_.emplace(owner,Future{key,t->id,t->type,x.value.bits,count}).second;
}
bool StockBook::settle_future(Owner owner,const Catalog& c,const Rule& rule,U count) {
    if(rule.modality>2)return true;
    auto i=future_.find(owner);
    if(i==future_.end())return !count&&std::ranges::none_of(rule.outcomes,[](const Outcome& o){return o.max!=0;});
    auto& f=i->second;
    const auto* t=c.initial(rule.initial);
    if(!t||t->id!=f.initial||t->type!=f.type||t->properties.size()!=1||f.count<count)return false;
    const auto& x=t->properties.front();
    if(x.value.bits!=f.debit_value||f.credit!=StockKey{c.source,x.name,x.unit})return false;
    auto& held=rows_.at(f.credit).credit;
    if(held<f.count)return false;
    held-=f.count-count;
    if(count)f.count=count;
    else future_.erase(i);
    return true;
}
bool StockBook::reserve(Owner owner,const StockRight& r){
    if(!owner.kind||!owner.id||!r.amount||r.debit==r.credit||rights_.contains(owner))return false;
    auto a=rows_.find(r.debit),b=rows_.find(r.credit);
    if(a==rows_.end()||b==rows_.end()||r.debit.unit!=r.credit.unit)return false;
    auto& x=a->second;auto& y=b->second;
    if(r.amount>x.account.value-x.account.min-x.debit||r.amount>y.account.max-y.account.value-y.credit)return false;
    rights_.emplace(owner,r);x.debit+=r.amount;y.credit+=r.amount;return true;
}
bool StockBook::release(Owner owner){
    const auto i=rights_.find(owner);if(i==rights_.end())return false;
    rows_.at(i->second.debit).debit-=i->second.amount;
    rows_.at(i->second.credit).credit-=i->second.amount;
    rights_.erase(i);return true;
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
ClosedAuthority::ClosedAuthority(Catalog c,Lineage l,U generation,std::vector<TypeBinding> types,
    const typed::detail::State& state,std::span<const B> prefix,const bonds::CoreVitalPolicy& vital,
    std::vector<development::Profile> profiles,std::vector<RateBinding> rates,Hash physiology,std::vector<CapacityGate> gates,std::vector<Segment> initial_segments,std::vector<Legacy> initial_legacy,std::vector<CohortTransition> transitions,std::vector<Member> initial_members,std::vector<PopulationMembership> initial_memberships)
    :catalog_(std::move(c)),lineage_(l),types_(std::move(types)),generation_(generation),
     descriptor_(*state.descriptor),profiles_(std::move(profiles)),rates_(std::move(rates)),physiology_(physiology),gates_(std::move(gates)),initial_segments_(std::move(initial_segments)),initial_legacy_(std::move(initial_legacy)),transitions_(std::move(transitions)),initial_members_(std::move(initial_members)),initial_memberships_(std::move(initial_memberships)){
    const auto require=[](bool pass){if(!pass)throw std::invalid_argument("unbound demography fixture");};
    const auto block=manifest_block(catalog_);
    const auto& schema=state.profile.schema;
    require(generation&&block&&shape(vital,catalog_)&&types_.size()==catalog_.types.size()&&
            types_.size()==schema.schema().types.size()&&prefix.size()<=MiB&&l!=Lineage{});
    for(auto marker:{"CRPGDEM","CRPGDEV","CRPGVIT"})
        require(std::ranges::search(prefix,std::string_view(marker)).empty());
    manifest_.assign(prefix.begin(),prefix.end());
    manifest_.insert(manifest_.end(),block->begin(),block->end());
    require(bool(catalog_.flags&8)==!profiles_.empty());
    if(!profiles_.empty()){
        const auto dev=development::binding(profiles_);require(!dev.empty());
        manifest_.insert(manifest_.end(),dev.begin(),dev.end());
    }
    const auto vit=vital.binding();manifest_.insert(manifest_.end(),vit.begin(),vit.end());
    const auto binding=manifest_binding(catalog_,manifest_);require(binding.has_value());
    Bytes proof(binding->begin(),binding->end());
    auto put=[&](U x){for(unsigned n=0;n<8;++n)proof.push_back(static_cast<B>(x>>(8*n)));};
    proof.insert(proof.end(),l.bytes.begin(),l.bytes.end());put(generation);
    put(descriptor_.size());proof.insert(proof.end(),descriptor_.begin(),descriptor_.end());
    for(std::size_t n=0;n<types_.size();++n){
        const auto& t=catalog_.types[n];const auto& k=types_[n].key;
        const auto* spec=schema.find_type(typed::TypeId{k});
        require(types_[n].ordinal==t.id&&spec&&std::ranges::count(types_,k,&TypeBinding::key)==1);
        put(t.id);put(k.size());proof.insert(proof.end(),k.begin(),k.end());
        require(spec->properties.size()==1&&spec->properties.front().id.value()=="stock");
        const auto& prop=spec->properties.front();
        const auto* scalar=std::get_if<typed::ScalarSpec>(&prop.value);
        const auto* stock=scalar?std::get_if<typed::UnsignedSpec>(scalar):nullptr;
        require(stock&&prop.presence==typed::Presence::required&&prop.mutability==typed::Mutability::effect_mutable);
        if(t.cls)require(t.vital==4&&t.vital_version==1);
        if(t.cls==2)require(std::ranges::any_of(profiles_,[&](const auto& p){
            return p.id==t.dev&&p.version==t.dev_version&&p.type==k;}));
        for(const auto& init:catalog_.templates)if(init.type==t.id){
            require(t.cls&&init.definition==k&&init.properties.size()==1);
            const auto& x=init.properties.front();
            require(x.name=="stock"&&x.unit==stock->unit.value()&&!x.scale&&x.value.tag==1&&
                    x.value.bits>stock->min.value()&&x.value.bits<=stock->max.value());
        }
    }
    for(const auto& profile:profiles_){
        require(development::valid(profile));
        const auto* t=classify(typed::TypeId{profile.type});
        require(t&&t->cls==2&&t->dev==profile.id&&t->dev_version==profile.version);
    }
    // A profile unsupported at resolution must never acquire a live
    // obligation. General interleaving with rates/gestation stays closed.
    for(const auto& rule:catalog_.rules)if(rule.modality<=2){
        const auto* output=catalog_.type(rule.output);
        const auto* init=catalog_.initial(rule.initial);
        const auto service=stock_account_for(state,catalog_.source,"stock");
        require(service&&init&&init->properties.size()==1&&init->properties.front().unit==service->unit);
        const auto profile=std::ranges::find(profiles_,output->dev,&development::Profile::id);
        require(profile!=profiles_.end()&&profile->version==output->dev_version);
        for(const auto& axis:profile->axes)require(axis.subsystem<0xd0000000U);
        const auto& maturity=profile->axes[1];
        require(!profile->axes[2].count&&(!maturity.count||
            (maturity.count==1&&maturity.rate==1&&maturity.thresholds[0]>=2&&
             rule.modality==2&&catalog_.rules.size()==1)));
    }
    const bool care_bound=std::ranges::any_of(catalog_.rules,[](const Rule& r){return !r.care.empty();});
    require(care_bound==(physiology_!=Hash{}));
    if(care_bound)proof.insert(proof.end(),physiology_.begin(),physiology_.end());
    require(gates_.empty()||care_bound);
    if(!gates_.empty()){put(0x47415445);put(gates_.size());}
    std::set<std::pair<U,W>> bound;
    for(const auto& g:gates_){
        const auto* r=catalog_.rule(g.rule);
        require(r&&g.measure==1&&!g.key.empty()&&g.key.size()<=128&&bound.emplace(g.rule,g.role).second&&
            (!g.role||std::ranges::find(r->roles,g.role,&Role::id)!=r->roles.end()));
        put(g.rule);put(g.role);put(g.measure);put(static_cast<U>(g.admission));put(static_cast<U>(g.completion));
        put(g.key.size());proof.insert(proof.end(),g.key.begin(),g.key.end());
    }
    // Closed test pack: cohort 1 at stage 1 or identified output, person roles,
    // exact rate bindings. Unsupported care/cost routes fail closed.
    for(const auto& r:catalog_.rules){
        require((r.modality<=2||(r.cohort==1&&r.stage==1))&&
          r.initial==catalog_.type(r.output)->initial&&r.changes<=16&&
          r.physical&&r.semantic&&r.steps>=r.physical+r.semantic);
        require(r.resources.size()<=8&&r.resources.size()<=r.physical&&r.outcomes.size()<=64);
        U parties=0;
        for(const auto& role:r.roles){
            require(role.kind==1||(role.kind==2&&r.modality>2&&r.care.empty()&&r.resources.empty()&&!role.parent));
            parties+=role.max;
        }
        require(parties<=16&&r.steps>=parties+r.resources.size()+3);
        const bool care=!r.care.empty()||!r.obligations_spec.empty()||r.obligations||r.care_max;
        if(care){
            require(r.modality%2&&r.care.size()==1&&r.obligations_spec.size()==1&&r.obligations==1&&
                r.changes>=1&&r.resources.size()==2&&r.physical>=CareCost::physical&&
                r.semantic>=CareCost::semantic&&r.steps>=CareCost::work);
            const auto& effect=r.care.front();const auto& ob=r.obligations_spec.front();
            require(effect.moment==4&&effect.role==ob.role&&effect.denominator==1&&effect.measure&&
              ob.mandatory&&ob.activity=="care"&&ob.effective&&ob.effective<r.duration_min&&ob.delay>ob.effective&&
              ob.delay<=r.duration_max&&effect.delay==ob.delay&&r.care_max>=ob.delay&&
              r.resources[0].operation==2&&r.resources[1].operation==2&&
              r.resources[0].direction==1&&r.resources[1].direction==2&&
              r.resources[0].amount==1&&r.resources[1].amount==1&&r.resources[1].account==catalog_.source&&
              r.resources[0].account==0&&r.resources[0].role==ob.role);
        }
        if(r.modality%2){
            require((care||r.resources.empty())&&!r.rates.empty());
            for(U key:r.rates)require(progress(r,key).has_value());
        } else require(!r.changes&&!r.loss_max);
        for(const auto& x:r.resources){
            const auto account=stock_account_for(state,x.account?x.account:catalog_.source,"stock");
            require(account&&x.operation==(care?2:1)&&x.property=="stock"&&x.unit==account->unit&&!x.refundable);
        }
    }
    for(const auto& r:catalog_.rules)if(r.modality>2)
        for(const auto& other:catalog_.rules)if(other.modality>2&&r.unit==other.unit&&r.cohort==other.cohort)
            require(r.output==other.output&&r.stage==other.stage);
    require(rates_.size()<=64&&std::ranges::is_sorted(rates_,{},&RateBinding::key)&&
        std::ranges::adjacent_find(rates_,{},&RateBinding::key)==rates_.end());
    for(const auto& rate:rates_){
        require(rate.key&&rate.numerator>=0&&rate.denominator&&std::ranges::any_of(catalog_.rules,[&](const Rule& r){
            return std::ranges::find(r.rates,rate.key)!=r.rates.end();}));
        put(rate.key);put(static_cast<U>(rate.numerator));put(rate.denominator);
    }
    for(const auto& e:state.entities){
        const auto* t=classify(e.type);require(t&&e.id.value()<=catalog_.max_id);
        require(owners_.emplace(e.id.value(),t->id).second);
        put(e.id.value());put(t->id);
    }
    const auto svc=owners_.find(catalog_.source);
    require(svc!=owners_.end()&&!catalog_.type(svc->second)->cls);
    require(initial_segments_.size()<=catalog_.segments&&initial_legacy_.size()<=catalog_.members);
    put(initial_segments_.size());
    for(const auto& row:initial_segments_)for(U v:{row.unit,row.profile,U(row.stage),U(row.cls),row.origin,U(row.ordinal),row.quantity})put(v);
    put(initial_legacy_.size());
    for(const auto& g:initial_legacy_)for(U v:{g.group,g.total,g.latent,g.issued,g.excluded})put(v);
    require(transitions_.size()<=catalog_.segments);
    std::set<std::tuple<U,B,W,W>> checked;
    put(transitions_.size());
    for(const auto& t:transitions_){
        require((catalog_.features&4)&&t.profile&&(t.cls==1||t.cls==2)&&t.from==1&&t.to==2&&
            checked.emplace(t.profile,t.cls,t.from,t.to).second&&
            (t.cls==1?catalog_.type(t.profile)!=nullptr:std::ranges::any_of(catalog_.rules,[&](const Rule& r){
                return r.modality>2&&r.cohort==t.profile;
            })));
        for(U v:{t.profile,U(t.cls),U(t.from),U(t.to)})put(v);
    }
    // Exact authority-owned activation photo. Presence in a historical
    // group is not current primary membership and cannot determine it.
    require(initial_members_.size()<=catalog_.members&&initial_memberships_.size()<=initial_members_.size());
    put(initial_members_.size());
    U previous=0;
    for(const auto& m:initial_members_){
        auto at=owners_.find(m.id);
        require(m.id>previous&&at!=owners_.end()&&at->second==m.type);
        previous=m.id;
        for(U v:{m.id,m.type,m.unit,U(m.life),m.source})put(v);
    }
    put(initial_memberships_.size());previous=0;
    std::map<U,U> issued;
    for(const auto& m:initial_memberships_){
        auto at=owners_.find(m.entity.value());
        const auto g=std::ranges::find(initial_legacy_,m.population.value(),&Legacy::group);
        require(m.entity.value()>previous&&at!=owners_.end()&&catalog_.type(at->second)->cls&&
                g!=initial_legacy_.end());
        previous=m.entity.value();++issued[g->group];
        put(m.entity.value());put(m.population.value());
    }
    for(const auto& g:initial_legacy_)require(issued[g.group]==g.issued);
    binding_bytes_=proof.size();digest_=sha256(proof);
}
bool ClosedAuthority::matches(const typed::detail::State& state)const noexcept{
    if(*state.descriptor!=descriptor_||state.entities.size()!=owners_.size())return false;
    for(const auto& e:state.entities){
        auto it=owners_.find(e.id.value());const auto* t=classify(e.type);
        if(!t||it==owners_.end()||it->second!=t->id)return false;
    }
    return true;
}
const Type* ClosedAuthority::classify(typed::TypeId type)const noexcept{
    const auto at=std::ranges::find(types_,type.value(),[](const TypeBinding& t)->std::string_view{return t.key;});
    return at==types_.end()?nullptr:catalog_.type(at->ordinal);
}
bool ClosedAuthority::member(EntityId id,typed::TypeId type)const noexcept{
    const auto* t=classify(type);return id.is_valid()&&id.value()!=catalog_.source&&id.value()<=catalog_.max_id&&t&&t->cls!=0;
}
bool ClosedAuthority::admit_development(Lineage l,const development::Admission& a)const noexcept{
    if(!available(l)||!a.owner.is_valid()||a.owner.value()==catalog_.source)return false;
    const auto at=owners_.find(a.owner.value());if(at==owners_.end())return false;
    const auto* t=catalog_.type(at->second);
    return t&&t->cls==2&&t->dev==a.profile&&std::ranges::any_of(profiles_,[&](const auto& p){
        return p.id==a.profile&&p.version==t->dev_version&&development::valid(p,a);});
}
static bool clean_profile_prefix(const TimelineSnapshot& s,bool independent) noexcept {
    return s.agenda&&s.independent_vital==independent&&
        (independent||(s.logistics&&s.production&&s.organizations))&&
        s.records.empty()&&!s.frontier&&!s.continuation&&
        s.pending.empty()&&s.terminal.empty()&&s.anchors.empty()&&!s.development_charge&&
        s.development_frozen.empty()&&s.evolution&&!s.evolution->inherited_terminals&&
        !s.evolution->propagation.event&&!s.evolution->propagation.recipient;
}
bool clean_cut(const TimelineSnapshot& s) noexcept {return clean_profile_prefix(s,true);}
Stage::Stage(std::unique_ptr<Campaign> core,std::shared_ptr<const ClosedAuthority> a,const bonds::Config& c,
    Balance b,Budget budget,StockBook stock,std::map<U,Vector> s,std::map<U,Vector> h):
    core_(std::move(core)),authority_(std::move(a)),profile_(c.profile),policy_(c.policy),initiatives_(c.initiatives),
    config_{profile_,policy_,initiatives_,c.lineage,authority_->manifest(),c.adaptation_cut,c.limits,nullptr,nullptr,c.independent_vital},balance_(std::move(b)),budget_(std::move(budget)),
    stock_(std::move(stock)),controls_(std::move(h)),sources_(std::move(s)){}
std::unique_ptr<Campaign> Stage::clone()const {
    if(process_mode_)return Root::demography_fork(*core_);
    Bytes bytes;auto cert=Root::checkpoint(*core_,bytes);if(!cert)return {};
    auto copy=std::make_unique<Campaign>();
    if(Root::restore_bonds(*copy,bytes,config_,cert)!=CampaignArchiveStatus::success)return {};
    return copy;
}
std::unique_ptr<Stage> Stage::open(std::unique_ptr<Campaign> core,std::shared_ptr<const ClosedAuthority> a,const bonds::Config& cfg,
    std::span<const Member> members,Vector cap,Vector used,U auth,std::shared_ptr<const ConsentRegistry> registry,std::span<const Segment> initial_segments,std::span<const Legacy> initial_legacy){
    if(!core||!a||auth!=64||cfg.publication||cfg.catalog||cfg.adaptation_cut||core->last_agenda_id())return {};
    const auto& root=Root::inspect(*core);const auto& cat=a->catalog();
    // A clean agenda does not imply a clean RNG prefix. Exclude both
    // purposes of every reachable event ID, retaining unrelated streams.
    const auto snapshot=root.timeline.snapshot();
    const auto& agenda=snapshot.agenda;
    if(!agenda||agenda->entry_bytes>16*MiB)return {};
    if(!cat.rules.empty()&&!Root::demography_streams_free(*core,process_stream_base+2,
            process_stream_base+2*(agenda->entry_bytes/81)+1))return {};
    const bool care=std::ranges::any_of(cat.rules,[](const Rule& r){return !r.care.empty();});
    const auto authorize=care?care_authorize:vital_authorize;
    if(care){
        if(!cfg.policy.body_rules||!root.policy().body_rules||
           root.policy().body_rules->manifest!=cfg.policy.body_rules->manifest||
           !std::ranges::binary_search(root.policy().descriptor.kinds,704U))return {};
        const auto& catalog=root.policy().body_rules->catalog;
        Bytes physiology;describe_body(physiology,root.policy());
        if(catalog.size()!=1||catalog.front().measures.size()!=1||sha256(physiology)!=a->physiology())return {};
        const auto& measure=catalog.front().measures.front();
        for(const auto& g:a->gates()){
            if(g.key!=measure.key||measure.rate||measure.max_rate||measure.scale||
                g.admission<measure.minimum||g.admission>measure.maximum||
                g.completion<measure.minimum||g.completion>measure.maximum)return {};
        }
        for(const auto& r:cat.rules)for(const auto& x:r.care){
            if(x.measure>catalog.front().measures.size())return {};
            const auto& m=catalog.front().measures[x.measure-1];
            if(x.cause!=m.key||m.scale||m.rate||m.max_rate||x.amount>static_cast<I>(m.maximum)-m.minimum)return {};
        }
    }
    // Only the closed fixture subset is supported here. Arbitrary callbacks,
    // missing custody, nonempty inherited work and unsupported anchor/DEV
    // shapes are rejected before exposing a demography balance.
    if(!root.domain_vital()||!root.seal||root.seal->independent_vital!=cfg.independent_vital||root.current()||
       !a->matches(root.state())||!std::ranges::equal(a->manifest(),cfg.manifest)||
       (cfg.independent_vital?a->manifest()!=root.seal->vital_manifest:
        (!root.adaptation||*root.adaptation!=a->manifest()||!root.initiative_rules||care))||cfg.policy.authorize!=authorize||
       cfg.profile.composite_validator!=fixture_domain||root.seal->authority!=a||!a->available(cfg.lineage)||
       root.seal->generation!=a->generation()||root.seal->lineage!=cfg.lineage||
       root.policy().authorize!=authorize||!shape(*root.seal->vital,cat)||
       bool(cat.flags&16)!=cfg.independent_vital||bool(cat.flags&8)!=bool(root.development_state)||
       root.development_pending||root.vital_pending()||root.blocked()||core->usage().pending||

       members.size()!=root.state().entities.size()||root.world.entity_count()>cat.max_id||
       root.state().profile.validator||root.state().profile.validator_id!=77||root.state().profile.validator_version!=1||
       root.state().profile.composite_validator!=fixture_domain||
       root.state().profile.admission||!root.state().profile.schema.schema().conservation.empty()||
       !root.seal->modes.empty())return {};
    const auto& schema=root.state().profile.schema.schema();
    if(schema.types.size()!=cat.types.size())return {};
    for(const auto& type:schema.types)if(!a->classify(type.id))return {};
    if(core->usage().crossing_reserve)return {};
    if(!root.development_state){
        if(!clean_profile_prefix(snapshot,cfg.independent_vital))return {};
    }else{
        // Closed DEV fixture: actual enrolled living rows, no inherited work,
        // no maturity crossings outstanding, no arbitrary anchors.
        auto prefix=snapshot;
        prefix.anchors.clear();prefix.development_frozen.clear();prefix.development_charge=0;

        if(!clean_profile_prefix(prefix,cfg.independent_vital)||!root.development_state->pending_generations.empty()||
           snapshot.development_frozen.size()!=snapshot.anchors.size()||
           std::ranges::any_of(snapshot.development_frozen,[](B n){return n!=0;}))return {};
        std::set<W> slots;
        for(const auto& [id,row]:root.development_state->rows){
            const auto* p=root.development_state->profile(row.profile);
            if(!p||row.death_tick||std::ranges::none_of(a->profiles(),[&](const auto& bound){return bound.id==p->id;}))return {};
            for(std::size_t n=0;n<3;++n){
                const W slot=row.slots[n];
                if(slot==UINT32_MAX){if(n||row.origin!=development::Origin::unknown)return {};continue;}
                if(slot>=snapshot.anchors.size()||!slots.emplace(slot).second)return {};
                const auto& anchor=snapshot.anchors[slot];
                if(anchor.definition.identity!=TemporalIdentity{id,p->axes[n].subsystem}||
                   !anchor.definition.rule.enabled||(anchor.definition.rule.threshold_count&&root.timeline.temporal_frontier(anchor.definition.identity))||
                   anchor.definition.identity.subsystem>=0xd0000000U)return {};
            }
        }
        if(slots.size()!=snapshot.anchors.size()||!root.development_state->covers(core->now()))return {};
    }
    auto effective=caps(cat,*snapshot.agenda,core->last_agenda_id(),root.world.revision());
    if(care||(cat.features&(64|2))){
        U debits=0,live=0;
        for(const auto& m:members)if(m.life!=3&&m.id!=cat.source){
            const auto* type=cat.type(m.type);
            if(!type)return {};
            if(!type->cls)continue; // technical entities owe no H1 credit
            auto row=stock_account_for(root.state(),m.id,"stock");
            if(!row||row->value<=row->min||row->value-row->min-1>infinite-debits)return {};
            debits+=row->value-row->min-1;++live;
        }
        const auto service=stock_account_for(root.state(),cat.source,"stock");
        if(!service||live>service->max-service->value)return {};
        effective[Dim::debit]=debits;effective[Dim::credit]=service->max-service->value-live;
    }
    for(std::size_t n=0;n<dimensions;++n)
        cap.values[n]=std::min(cap.values[n],effective.values[n]);
    cap[Dim::envelope]=std::min(cap[Dim::envelope],16*MiB);
    cap[Dim::root]=std::min(cap[Dim::root],64*MiB);
    const auto u0=core->usage();
    if(u0.root_charge>64*MiB||u0.origins>32*MiB)return {};
    // Baseline from the real legacy candidate, not an arbitrary zero.
    const auto encoded=encode(cat);if(!encoded)return {};
    // Fixed DMP framing + balances + metadata + Member. Custody conservatively
    // holds a separate framed snapshot, seal, descriptor, roster and catalog.
    const U d=212+76*(1+cat.units.size())+253+45+116*members.size()+46*initial_segments.size()+77*initial_legacy.size();
    // 4 KiB fixed custody envelope for TrustHeader2, policy, counts,
    // framing and checkpoint signature in addition to the concrete inputs.
    U q=4096+4+auth+32+a->binding_bytes()+encoded->size()+a->manifest().size();
    for(const auto& m:members){
        const auto row=stock_account_for(root.state(),m.id,"stock");if(!row)return {};
        q+=118+31+8+4+row->property.size()+4+row->unit.size()+1+9+6;
    }
    const U dev_rows=root.development_state?root.development_state->rows.size():0;
    const U dev_binding=root.development_state?development::binding(root.development_state->profiles).size():0;
    // External initial photo includes the packed DEV record and all
    // initial temporal anchors. Live F7 remains inside the agenda.
    q+=95*dev_rows+142*u0.anchors;
    auto base=layout({0,u0.root_charge,u0.origins,d,dev_rows,0,dev_binding,q,
       snapshot.agenda->reserved_streams,snapshot.agenda->entry_bytes,bool(root.development_state)});
    if(!base)return {};
    (*base)[Dim::streams]=u0.streams; // E and the reserved stream bytes are already charged in root
    for(auto dim:{Dim::typed_bytes,Dim::origin_bytes,Dim::root,Dim::generation,Dim::streams,Dim::extension,Dim::custody,Dim::envelope})
        used[dim]=std::max(used[dim],(*base)[dim]);
    used[Dim::canonical]=std::max<U>(used[Dim::canonical],encoded->size());
    used[Dim::metadata]=std::max<U>(used[Dim::metadata],d+q);
    used[Dim::entities]=std::max<U>(used[Dim::entities],root.world.entity_count());
    used[Dim::members]=std::max<U>(used[Dim::members],members.size());
    used[Dim::properties]=std::max<U>(used[Dim::properties],root.state().properties.size());
    used[Dim::collections]=std::max<U>(used[Dim::collections],root.state().collection_items);
    used[Dim::anchors]=std::max<U>(used[Dim::anchors],u0.anchors);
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
    if(!a->matches_population(initial_segments,initial_legacy,members,root.world.population_memberships())||
       initial_legacy.size()!=root.world.populations().size())return {};
    for(const auto& g:initial_legacy){
        const auto actual=root.world.population_of(EntityId{g.group});
        if(!actual||actual->total!=g.total||actual->latent!=g.latent||
           static_cast<U>(std::ranges::count(root.world.population_memberships(),EntityId{g.group},&PopulationMembership::population))!=g.issued)return {};
    }
    for(const auto& m:root.world.population_memberships()){
        const auto row=std::ranges::find(members,m.entity.value(),&Member::id);
        if(row==members.end()||!cat.type(row->type)||!cat.type(row->type)->cls)return {};
    }
    for(const auto& s:initial_segments){
        const auto* t=cat.type(s.profile);
        const auto row=std::ranges::find(members,s.origin,&Member::id);
        if(row==members.end()||!cat.type(row->type)||cat.type(row->type)->cls||row->life!=1||row->id==cat.source)return {};
        if(s.cls!=1||!t||!t->cls||!(t->admits&2)||s.stage!=1)return {};
    }
    auto balance=Balance::seal(cat,members,initial_segments,initial_legacy);if(!balance)return {};
    const auto counted=balance->counts(0)->i,latent=balance->counts(0)->l;
    if(used[Dim::living]>counted+latent||used[Dim::identified]>counted||used[Dim::latent]>latent||
       used[Dim::segments]>initial_segments.size())return {};
    used[Dim::living]=counted+latent;used[Dim::identified]=counted;used[Dim::latent]=latent;
    used[Dim::segments]=initial_segments.size();
    if(!fits(used,cap))return {};
    // First reconcile the caller's raw charge to the real ledger.
    // Replace the DEV floor already present, never add both encodings.
    const U actual=u0.agenda_charge;
    if(live>infinite/273||live*273>actual||used[Dim::agenda]!=actual-live*273||
       snapshot.development_charge>used[Dim::agenda]||snapshot.development_charge>(*base)[Dim::agenda])return {};
    used[Dim::agenda]+=(*base)[Dim::agenda]-snapshot.development_charge;
    if(!fits(used,cap))return {};
    Budget budget(cap,used);StockBook stock;std::map<U,Vector> source,control;
    const auto svc=stock_account_for(root.state(),cat.source,"stock");if(!svc||!stock.insert(*svc))return {};
    for(const auto& m:members){
        if(!cat.type(m.type)->cls||m.life==3)continue;
        const auto a0=stock_account_for(root.state(),m.id,"stock");if(!a0||!stock.insert(*a0)||!stock.reserve(holder(m.id),{stock_key(*a0),stock_key(*svc),1}))return {};
        const U witness=2*(8+4+a0->property.size()+4+a0->unit.size()+2+18+32);
        Leg s{};s.act=Act::source;s.selector=1;s.agenda=28+91+2*a0->property.size()+36;s.witness_bytes=witness;s.authentication=auth;s.direct=8;
        s.work=1;s.physical=1;s.revisions=1;s.terminal=1;s.ids=1;
        Leg h{};h.act=Act::control;h.selector=2;h.agenda=108;h.authentication=auth;h.work=root.development_state&&root.development_state->rows.contains(EntityId{m.id})?4:1;h.semantic=h.work;h.revisions=1;h.terminal=1;h.ids=1;h.deaths=m.unit?1:0;
        const auto sc=charge(s),hc=charge(h);const auto combined=sc&&hc?sequential(*sc,*hc):std::nullopt;
        if(!combined||!budget.reserve(holder(m.id),*combined))return {};
        source.emplace(m.id,*sc);control.emplace(m.id,*hc);
    }
    for(const auto& row:initial_segments)if(row.quantity){
        Vector right;right[Dim::deaths]=row.quantity;
        if(!budget.reserve(segment_owner(key_of(row)),right))return {};
    }
    auto result=std::unique_ptr<Stage>(new Stage(std::move(core),std::move(a),cfg,std::move(*balance),std::move(budget),
        std::move(stock),std::move(source),std::move(control)));
    result->registry_=std::move(registry);
    if(!result->clone())return {};
    return result;
}
namespace {
Vector literal_cuts(U);
// A sealed control commits one Core action, including its propagation.
// Bound the step before any provisioned DEV key can execute. A pause is
// valid only at the exact next crossing, never inside the control itself.
bool control_prefix(Campaign& c,U due,U id){
    const bool bounded=c.usage().crossing_reserve!=0;
    AgendaWorkBudget step;
    if(bounded)step.actions=1;
    const auto result=c.advance(due,step);
    const auto& root=Root::inspect(c);
    if(c.now()!=due||c.last_agenda_id()!=id||root.current()||root.vital_pending()||root.pending_choice)return false;
    const auto pending=root.timeline.continuation();
    if(result.status==TimelineStatus::completed)return !result.more&&!pending;
    return bounded&&result.status==TimelineStatus::action_limit&&result.processed==1&&
        result.more&&pending&&pending==result.continuation&&pending->horizon==due&&
        pending->next.due==due&&pending->next.priority==AgendaClass::temporal_crossing;
}
}
std::optional<U> Stage::move(const MembershipCommand& q) {
    const auto& cat=authority_->catalog();
    // Only the closed service with global scope can attest BOTH endpoints,
    // including outside. No implicit migration grant for a unit-local actor.
    if(!registry_||!(cat.features&8)||!q.principal||!q.serial||!q.person||q.from==q.to||
       q.actor!=cat.source||q.person==cat.source)return {};
    const auto key=std::pair{q.principal,q.serial};
    const auto* grant=registry_->membership(q.principal,q.serial);
    const bool read=registry_->read_membership(q,authority_->digest());
    const bool fresh=grant&&grant->command==q&&grant->binding==authority_->digest()&&
        grant->tick==now()&&grant->revision==revision()&&grant->epoch==epoch_;
    if(!read&&!fresh)return {};
    if(auto it=cycle_.membership_operations.find(key);it!=cycle_.membership_operations.end()){
        if(!read)return {};
        const auto row=cycle_.movements.find(it->second);
        if(row==cycle_.movements.end()||row->second.ordinal!=it->second||
           row->second.approval.command!=q||row->second.approval.binding!=authority_->digest())return {};
        return it->second;
    }
    if(!fresh||!cycle_.available(key,cat.dedup)||
       !permits(cat,q.principal,q.actor,q.authority,q.provenance,64,0,grant->type,false,false))return {};
    const auto person=q.person,unit=q.to;
    const auto* member=balance_.member(person);
    if(!member||member->type!=grant->type||member->unit!=q.from)return {};
    // Private membership only. The physical exit remains prepaid even
    // outside; the accrued demographic D reserve follows current membership.
    if(process_pending()||cycle_.total_pending||cycle_.affected.contains(person)||epoch_==infinite||Root::inspect(*core_).vital_pending())return {};
    try{
        const auto proof=*grant;
        auto candidate=balance_;if(!candidate.move(person,unit))return {};
        const auto s=sources_.find(person),h=controls_.find(person);
        if(s==sources_.end()||h==controls_.end())return {};
        auto control=h->second;control[Dim::deaths]=unit?1:0;
        auto total=sequential(s->second,control);auto budget=budget_;
        if(!total||!budget.replace(holder(person),*total))return {};
        auto write=literal_cuts(1);write[Dim::work]=1;write[Dim::semantic]=1;
        write[Dim::entries]=unit?1:0;write[Dim::exits]=balance_.member(person)->unit?1:0;
        const Owner op{3,epoch_+1,person};
        if(!budget.reserve(op,write)||!budget.consume(op,write,{})||
           !budget.recount(candidate.counts(0)->i,candidate.counts(0)->l))return {};
        // W18 is itself a protected nonterminal publication, not just a
        // counter. Retain the exact pre-cut and both local and global balances.
        const auto& timeline=Root::inspect(*core_).timeline;
        ProcessState::Movement cut;
        cut.prefix=timeline.terminal_count();
        const auto ordinal=cycle_.publication_ordinal(cut.prefix);if(!ordinal)return {};
        cut.ordinal=*ordinal;
        cut.frontier=timeline.snapshot().frontier;cut.previous_id=last();
        if(proof.prefix!=cut.prefix||proof.previous_id!=cut.previous_id||proof.frontier!=cut.frontier||
           proof.last_publication!=cut.ordinal-1)return {};
        cut.approval=proof;
        cut.tick=now();cut.revision=revision();cut.person=person;
        cut.type=balance_.member(person)->type;cut.binding=authority_->digest();
        cut.from=balance_.member(person)->unit;cut.to=unit;
        cut.global_before=*balance_.counts(0);cut.global_after=*candidate.counts(0);
        cut.from_before=*balance_.counts(cut.from);cut.from_after=*candidate.counts(cut.from);
        cut.to_before=*balance_.counts(unit);cut.to_after=*candidate.counts(unit);
        cut.owned_before=*budget_.reservation(holder(person));cut.owned_after=*budget.reservation(holder(person));
        cut.held_before=budget_.held();cut.held_after=budget.held();
        cut.used_before=budget_.used();cut.used_after=budget.used();
        auto cycle=cycle_;
        const auto* confirmed=registry_->membership(q.principal,q.serial);
        if(!confirmed||*confirmed!=proof||!cycle.membership_operations.emplace(key,*ordinal).second)return {};
        if(!cycle.movements.emplace(cut.ordinal,std::move(cut)).second)return {};
        ++cycle.nonterminal_publications;
        balance_.swap_same_catalog(candidate);budget_.swap(budget);h->second=control;cycle_.swap(cycle);++epoch_;return ordinal;
    }catch(const std::bad_alloc&){return {};}catch(const std::length_error&){return {};}
}
// Ordinary, reversible vital operations always buy their own source and
// control. Neither the physical transfer nor the held H1 budget is borrowed.
// Only a one-subject Core source and the actual following control are exposed.
bool Stage::reversible(const AgendaRequest& req) {
    const auto& root=Root::inspect(*core_);
    const auto origin=root.vital_intent(req);
    if(!origin||(origin->cause!=2&&origin->cause!=3)||epoch_==infinite||
       root.vital_pending()||!root.vital_eligible(*origin)||req.key.due!=now()||
       req.key.priority!=AgendaClass::autonomous||req.key.id!=last()+1||now()>=infinite-1||
       !req.causes.empty()||req.lifecycle||!process_horizon(*core_,cycle_,now()+1)||
       process_pending())return false;
    const U person=origin->subject.value(),service=authority_->catalog().source;
    const bool away=origin->cause==2;
    const auto* m=balance_.member(person);
    if(!m||m->life!=(away?1:2)||!sources_.contains(person)||!controls_.contains(person))return false;
    try{
        const auto subject=stock_account_for(root.state(),person,"stock");
        const auto svc=stock_account_for(root.state(),service,"stock");
        if(!subject||!svc)return false;
        auto candidate=clone();if(!candidate)return false;
        Population pop(*this);auto& b=pop.balance;auto budget=budget_;auto stock=stock_;auto cycle=cycle_;
        const Owner op{7,req.key.id,person};
        auto cost=literal_cuts(2);
        cost[Dim::source]=165;cost[Dim::control]=108;cost[Dim::agenda]=273;
        cost[Dim::pending]=1;cost[Dim::ids]=cost[Dim::terminal]=cost[Dim::revisions]=2;
        cost[Dim::work]=4;cost[Dim::physical]=1;cost[Dim::semantic]=controls_.at(person)[Dim::semantic];
        cost[Dim::participants]=2;
        if(away&&cycle.affected.contains(person)){
            if(!budget.reservation({6,person,0}))return false;
            const auto peak=loss_peak(cycle,person,true);if(!peak)return false;
            for(auto d:{Dim::physical,Dim::semantic,Dim::work,Dim::participants,
                        Dim::dependencies,Dim::candidates,Dim::origin_record})cost[d]=(*peak)[d];
        }
        if(!budget.reserve(op,cost))return false;
        const StockRight outgoing{stock_key(*subject),stock_key(*svc),1};
        const StockRight incoming{outgoing.credit,outgoing.debit,1};
        if(!stock.reserve(op,away?outgoing:incoming)||!stock.spend(op))return false;
        if(candidate->schedule(req)!=TimelineStatus::completed||
           candidate->advance(now(),{}).status!=TimelineStatus::completed)return false;
        const auto& next=Root::inspect(*candidate);
        const auto* source=next.vital_pending();
        if(!source||source->request.key!=req.key||!next.vital_origin(*source)||
           !control_prefix(*candidate,now()+1,req.key.id+1))return false;
        const auto* control=next.timeline.find(req.key.id+1);
        if(!control)return false;
        const auto* fact=corerpg::detail::i6::get<bonds::Fact>(control);
        const auto* entity=next.state().entity(EntityId{person});
        if(!fact||!(*fact)||control->receipt.state!=TimedState::accepted||
           !next.verifies_vital(control->request.key,control->request.actor,**fact,false)||
           (*fact)->cause!=origin->cause||(*fact)->evidence!=req.key.id||next.vital_pending()||
           !entity||entity->lifecycle!=origin->target()||candidate->revision()!=revision()+2||
           !b.reversible(person,static_cast<B>(origin->target())))return false;
        for(U id:{person,service}){
            const auto row=stock_account_for(next.state(),id,"stock");
            if(!row||!stock.account(stock_key(*row))||*stock.account(stock_key(*row))!=*row)return false;
        }
        cost[Dim::pending]=0;
        ++cycle.nonterminal_publications; // ordinary source scheduling
        if(!budget.consume(op,cost,{})||
           (away&&!process_loss(*candidate,pop,budget,stock,cycle,person,req.key.id+1))||
           !refresh_care_peak(cycle,budget))return false;
        core_.swap(candidate);pop.publish(*this);budget_.swap(budget);
        stock_.swap(stock);cycle_.swap(cycle);process_mode_=true;++epoch_;return true;
    }catch(const std::bad_alloc&){return false;}catch(const std::length_error&){return false;}
}
bool Stage::fatal_source(const AgendaRequest& req) {
    const auto& root=Root::inspect(*core_);const auto origin=root.vital_intent(req);
    if(process_pending())return false;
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
        auto row=stock_account_for(next.state(),account,"stock");
        if(!row||!stock.account(stock_key(*row))||stock.account(stock_key(*row))->value!=row->value)return false;
    }
    core_.swap(candidate);balance_.swap_same_catalog(b);budget_.swap(budget);stock_.swap(stock);sources_.erase(s);return true;
}
bool Stage::fatal_control(U person) {
    const auto* member=balance_.member(person);auto h=controls_.find(person);
    if(!member||member->life==3||!member->source||h==controls_.end()||sources_.contains(person)||core_->now()==infinite)return false;
    Population pop(*this);auto& b=pop.balance;auto budget=budget_;auto candidate=clone();
    if(!candidate||!b.control(person,member->source)||!budget.consume(holder(person),h->second,{})||!budget.recount(b.counts(0)->i,b.counts(0)->l))return false;
    // The source is already confirmed; no second authorization or ordinary
    // agenda budget is consumed. Check the real control in the resulting root.
    if(!control_prefix(*candidate,now()+1,member->source+1))return false;
    const auto& next=Root::inspect(*candidate);
    const auto* unit=next.state().entity(EntityId{person});
    if(budget.reservation({10,person,0})&&!budget.consume({10,person,0},{},{}))return false;
    const auto* event=next.timeline.find(member->source+1);
    if(!event||event->receipt.state!=TimedState::accepted||event->request.actor.value()!=authority_->catalog().source)return false;
    const auto* fact=corerpg::detail::i6::get<bonds::Fact>(event);
    if(!unit||unit->lifecycle!=typed::Lifecycle::deceased||!fact||!(*fact)||(*fact)->serial!=member->source||
        (*fact)->evidence!=member->source||(*fact)->authority!=4||(*fact)->cause!=1||(*fact)->subjects!=std::vector<U>{person}||event->request.key.priority!=AgendaClass::control||
        event->request.key.due!=core_->now()+1)return false;
    // Publish control and this subject's prepaid consequences together.
    // Unrelated deadlines cannot veto H1 or consume its execution window.
    auto cycle=cycle_;auto stock=stock_;
    if(process_mode_&&(!process_loss(*candidate,pop,budget,stock,cycle,person,member->source+1)||
       !refresh_care_peak(cycle,budget)))return false;
    pop.controls.erase(person);core_.swap(candidate);pop.publish(*this);budget_.swap(budget);stock_.swap(stock);cycle_.swap(cycle);return true;
}
bool Stage::ack(const AgendaRequest& req)const{
    auto candidate=clone();if(!candidate)return false;
    if(process_mode_){
        const auto id=candidate->last_agenda_id(), rev=Root::inspect(*candidate).world.revision(), tick=candidate->now();
        const auto answer=Root::confirm_terminal(*candidate,req,{});
        return answer.status==TimelineStatus::no_change&&candidate->last_agenda_id()==id&&
          Root::inspect(*candidate).world.revision()==rev&&candidate->now()==tick;
    }
    const auto before=candidate->serialize_once();
    const auto result=Root::confirm_terminal(*candidate,req,{});
    return result.status==TimelineStatus::no_change&&candidate->serialize_once()==before;
}
}

namespace corerpg::psych::detail::demography {
// REV-03 contrast profile only. The two 1 MiB supplements include the
// bounded literal process and provider, not a second copy of S or F7.
std::optional<Vector> scale_plan(const Catalog& c,const AgendaConfig& cfg,U population,U possible,U width,U binding){
    const auto cat=encode(c);
    if(!cat||c.flags!=30||c.units.size()!=1||c.types.size()!=2||c.rules.size()!=1||
       c.templates.size()!=1||c.templates.front().properties.size()!=1||c.source!=1||
       !population||population>65535||possible>65535-population||!possible||
       cfg.entry_bytes!=16*MiB||cfg.reserved_streams!=4096||binding!=207||width!=1||
       cat->size()>256*1024)return {};
    const auto& prop=c.templates.front().properties.front();
    const auto& unit=c.units.front();const auto& rule=c.rules.front();
    const U k=population+possible;
    if(prop.name!="stock"||prop.unit.size()!=width||prop.scale||prop.value.tag!=1||prop.value.bits!=2||
       rule.modality!=2||rule.children!=possible||rule.unit!=unit.id||!rule.resources.empty()||
       !rule.care.empty()||rule.changes||rule.obligations||!rule.obligations_spec.empty()||
       rule.roles.size()!=1||rule.roles.front().kind!=1||rule.roles.front().max>2||
       rule.outcomes.size()!=4||!std::ranges::any_of(rule.outcomes,[&](auto& o){return o.max==possible;})||
       k>unit.i||k>unit.living||k>unit.deaths||possible>unit.births||!c.open)return {};
    if(!rule.steps||!rule.physical||!rule.semantic||rule.steps<rule.roles.front().max+3||
       rule.roles.front().allowed!=std::vector<U>{rule.output}||rule.output!=c.types.back().id||
       c.types.front().cls||!permits(c,12,c.source,7,97,512,0,0,false,true))return {};
    auto cap=caps(c,cfg,0,0);
    cap[Dim::envelope]=std::min(cap[Dim::envelope],16*MiB);
    cap[Dim::custody]=std::min(cap[Dim::custody],16*MiB);
    cap[Dim::root]=std::min(cap[Dim::root],64*MiB);
    const std::array profiles{development::Profile{1,1,"human",{
        development::AxisRule{901,1,1,1000000000,{},0,"u"},
        development::AxisRule{902,1,1,1000000000,{50000},1,"u"},
        development::AxisRule{903,1,1,1000000000,{},0,"u"}},{}}};
    const auto& type=c.types.back();
    if(development::binding(profiles).size()!=binding||type.cls!=2||type.vital!=4||
       type.vital_version!=1||type.dev!=profiles[0].id||type.dev_version!=profiles[0].version||
       c.templates.front().definition!=profiles[0].type||prop.unit!="u"||
       !horizon(100,0,100000,999900100,population,possible))return {};
    const U fixed=212+76*(1+c.units.size())+253+45;
    const U photo=118+95+3*142+34+31;
    auto base=layout({4*MiB,16*MiB,2*MiB,fixed+MiB,k,0,binding,MiB+population*photo,
                      cfg.reserved_streams,cfg.entry_bytes,true});
    if(!base)return {};
    auto& v=*base;
    v[Dim::metadata]=v[Dim::extension]+v[Dim::custody];
    v[Dim::members]=v[Dim::entities]=v[Dim::properties]=1; // service
    v[Dim::ids]=v[Dim::terminal]=v[Dim::revisions]=4096;
    v[Dim::anchors]=v[Dim::crosses]=v[Dim::wakes]=4096;
    v[Dim::canonical]=cat->size();v[Dim::journal]=v[Dim::proof]=8;
    v[Dim::processes]=1;v[Dim::dedup]=3;v[Dim::work]=rule.steps;
    if(!fits(v,cap))return {};
    const auto exit=exit_cost(width,64,true,true);if(!exit)return {};
    StockBook accounts;
    const StockKey service{1,"stock","u"};
    if(!accounts.insert({1,"stock","u",10002,0,100000}))return {};
    Budget budget(cap,v);
    for(U n=0;n<k;++n){
        const development::Admission admission{EntityId{n+2},1,development::Origin::known,7,0,{0,0,0}};
        if(!development::valid(profiles.front(),admission)||
           !accounts.insert({n+2,"stock","u",prop.value.bits,0,3})||
           !accounts.reserve(holder(n+2),{{n+2,"stock","u"},service,1}))return {};
        Vector row;row[Dim::agenda]=3*136;
        row[Dim::extension]=row[Dim::metadata]=row[Dim::origin_bytes]=116;
        row[Dim::envelope]=row[Dim::root]=row[Dim::generation]=116;
        row[Dim::entities]=row[Dim::members]=row[Dim::properties]=1;
        row[Dim::identified]=row[Dim::living]=row[Dim::crosses]=row[Dim::wakes]=1;
        row[Dim::anchors]=3;row[Dim::births]=n>=population;
        const auto cost=sequential(row,*exit);
        if(!cost||!budget.reserve(holder(n+2),*cost))return {};
    }
    return sequential(budget.used(),budget.held());
}
}

namespace corerpg::psych::detail::demography {
bool StockBook::hold(const StockKey& k,U amount,bool credit){
    auto it=rows_.find(k);if(it==rows_.end()||!amount)return false;
    auto& r=it->second;
    auto& used=credit?r.credit:r.debit;
    const auto limit=credit?r.account.max-r.account.value:r.account.value-r.account.min;
    if(amount>limit-used)return false;
    used+=amount;return true;
}
namespace {
// Only the bounded immediate cohort pack has this producer. Reserve all
// literal slots even if a particular branch might compact or cancel.
Vector literal_cuts(U n){
    Vector v;
    v[Dim::journal]=v[Dim::proof]=v[Dim::dedup]=n;
    v[Dim::extension]=v[Dim::envelope]=n*(65536+124+2*4096);
    v[Dim::custody]=n*65536;
    v[Dim::metadata]=v[Dim::origin_bytes]=v[Dim::root]=v[Dim::generation]=v[Dim::extension]+v[Dim::custody];
    return v;
}
std::optional<Vector> proposal_cost(const Rule& r,U roles){
    if(r.modality!=4||!roles||roles>16||r.resources.size()>8||r.resources.size()>r.physical||
       r.outcomes.empty()||r.outcomes.size()>64||r.steps<roles+r.resources.size()+3)return {};
    // 3 cuts (proposal, start, resolution), 256 counters, two draws,
    // worst-case request/receipt and proof ceilings of REV-03.
    auto fixed=literal_cuts(3);
    fixed[Dim::agenda]=3*4096+136+106;
    fixed[Dim::ids]=fixed[Dim::terminal]=fixed[Dim::revisions]=3;
    fixed[Dim::pending]=fixed[Dim::anchors]=fixed[Dim::crosses]=fixed[Dim::wakes]=1;
    fixed[Dim::streams]=2;fixed[Dim::processes]=1;
    fixed[Dim::physical]=r.physical;fixed[Dim::semantic]=r.semantic;
    fixed[Dim::work]=r.steps;fixed[Dim::participants]=roles+1;
    fixed[Dim::dependencies]=roles;fixed[Dim::candidates]=r.children;
    std::vector<Branch> paths;
    for(const auto& o:r.outcomes){
        if(o.kind!=1&&o.kind!=2)return {};
        Vector extra;const U bytes=165+90*roles+256*28+2*24+(o.max?46:0);
        extra[Dim::extension]=extra[Dim::envelope]=extra[Dim::metadata]=bytes;
        extra[Dim::root]=extra[Dim::generation]=extra[Dim::origin_bytes]=bytes;
        extra[Dim::births]=extra[Dim::living]=extra[Dim::latent]=extra[Dim::deaths]=o.max;
        extra[Dim::segments]=o.max?1:0;
        paths.push_back({fixed,extra});
    }
    return maximum(paths);
}
}
AdmissionDecision Stage::assess(std::span<const Proposal> batch)const{
    const auto& cat=authority_->catalog();
    if(process_pending()||!registry_||batch.empty()||batch.size()>cat.open)return {};
    // First gate the entire batch on the trusted registry. Neither life nor
    // stock is queried for unauthorized intents.
    for(const auto& p:batch){
        if(!p.serial||p.roles.empty()||p.roles.size()>16||!p.unit||!p.rule||
           !permits(cat,p.principal,p.actor,p.authority,p.provenance,1,p.unit,p.rule,true,false)||
           !permits(cat,p.principal,p.actor,p.authority,p.provenance,2,p.unit,p.rule,true,false))return {};
        const auto* grant=registry_->lookup(p.principal,p.serial);
        if(!grant||grant->intent!=p||grant->authority!=authority_->digest()||
           grant->epoch!=epoch_||grant->tick!=now()||grant->revision!=revision())return {};
        std::size_t n=0;
        for(const auto& r:p.roles)if(!r.segment){
            if(!r.person||n>=grant->consenting.size()||grant->consenting[n++]!=r.person)return {};
        }
        if(n!=grant->consenting.size())return {};
    }
    if(Root::inspect(*core_).vital_pending()||!horizon(now(),0,now(),infinite,sources_.size(),0))return {};
    auto stock=stock_;auto budget=budget_;Vector total;
    std::map<std::pair<U,U>,U> concurrent;
    std::map<U,U> added;auto reserved=cycle_.segment_reserved;
    for(const auto& p:batch){
        const auto* rule=cat.rule(p.rule);
        const auto* unit=cat.unit(p.unit);
        const auto active=[&](U id){
            const auto* m=balance_.member(id);
            return m&&m->life==1&&!m->source&&m->unit==p.unit&&sources_.contains(id);
        };
        if(!rule||!unit||rule->unit!=p.unit||!active(p.actor))return {};
        std::vector<U> persons;
        std::size_t i=0;
        for(const auto& role:rule->roles){
            W n=0;
            while(i<p.roles.size()&&p.roles[i].role==role.id){
                const auto& part=p.roles[i++];
                if(part.ordinal!=n++||n>role.max)return {};
                if(role.kind==1){
                    if(part.segment||part.quantity||!active(part.person)||
                       std::ranges::find(persons,part.person)!=persons.end()||
                       std::ranges::find(role.allowed,balance_.member(part.person)->type)==role.allowed.end()||
                       ++concurrent[{p.rule,part.person}]>rule->concurrent)return {};
                    persons.push_back(part.person);
                }else{
                    if(!part.segment||part.person||!part.quantity||part.segment->unit!=p.unit||
                       std::ranges::find(role.allowed,part.segment->profile)==role.allowed.end())return {};
                    const auto* row=balance_.segment(*part.segment);
                    auto& held=reserved[*part.segment];
                    if(!row||held>row->quantity||part.quantity>row->quantity-held)return {};
                    held+=part.quantity;
                }
            }
            if(n<role.min)return {};
        }
        if(i!=p.roles.size())return {};
        const auto cost=proposal_cost(*rule,i);
        if(!cost||!budget.reserve({2,p.serial,p.principal},*cost))return {};
        const auto next=sequential(total,*cost);if(!next)return {};
        total=*next;
        const auto& x=*balance_.counts(p.unit);
        const U births=(added[p.unit]+=(*cost)[Dim::births]);
        if(births>unit->births-x.b||births>unit->l-x.l||births>unit->living-x.i-x.l||
           births>unit->deaths-x.d-x.reserved_d)return {};
        for(const auto& r:rule->resources)
            if((r.account!=cat.source&&!active(r.account))||!stock.hold({r.account,r.property,r.unit},r.amount,r.direction==2))return {};
    }
    return {true,false,total};
}
}
