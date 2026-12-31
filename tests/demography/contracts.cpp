#include "demography_stage.hpp"
#include "fixtures/bonds.hpp"
#include "persistence_internal.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <source_location>
#include <stdexcept>
namespace {
namespace dm=corerpg::psych::detail::demography;
using namespace dm;
using namespace corerpg;
using namespace corerpg::psych;
namespace b=corerpg::psych::detail::bonds;
using Engine=corerpg::psych::detail::Root;
void check(bool v,std::source_location where=std::source_location::current()){
    if(!v)throw std::runtime_error("demography contract at line "+std::to_string(where.line()));
}
Catalog sample(W flags){
    Catalog c{};c.flags=flags;c.features=features(flags);c.universe=77;c.source=1;c.policy=1;
    c.max_id=65536;c.max_living=10002;c.max_latent=c.features&32?10000:0;
    c.open=flags&4?8:0;c.members=10003;c.segments=32;c.processes=32;c.journal=65536;c.dedup=32;
    c.canonical=16*MiB;c.custody=16*MiB;c.steps=65536;
    for(U i:{1,2})c.units.push_back({i,c.max_latent,10002,10002,10002,10002,10002,10002});
    const B dev=bool(flags&8),adm=static_cast<B>(17|(c.features&2?6:0)|(c.features&64?8:0));
    c.types={{1,0,16,0,0,0,0,0,0,0},{2,static_cast<B>(dev?2:1),adm,0,dev,dev,4,1,1,1}};
    c.templates={{1,2,"person",{{"stock","unit",0,{1,2,0,{}}}}}};
    if(flags&4){
        const bool ind=c.features&64;Rule r{};
        r.id=10;r.version=1;r.modality=ind?2:4;r.output=2;r.initial=1;r.unit=1;r.cohort=ind?0:1;r.stage=ind?0:1;
        r.children=2;r.concurrent=1;r.physical=1;r.semantic=1;r.steps=8;
        r.roles={{1,1,0,1,2,{2},static_cast<B>(ind)}};
        for(B t=1;t<=4;++t)r.outcomes.push_back({t,1,static_cast<B>(t==1?1:2),t==1?1U:0U,t==1?2U:0U,1,0});
        c.rules.push_back(r);
    }
    c.writes={{12,1,7,97,512,0,0,1,0}};
    if(flags&4)c.writes.push_back({13,2,7,97,3,1,10,0,1});
    c.reads={{20,1,1,1,0,1}};return c;
}
dm::Bytes unhex(const std::string& str){
    dm::Bytes b;for(std::size_t n=0;n<str.size();n+=2)b.push_back(static_cast<B>(std::stoul(str.substr(n,2),nullptr,16)));return b;
}
void catalogs(){
    std::ifstream in(std::string(CORERPG_SOURCE_DIR)+"/tests/demography/catalog_golden.txt");
    W flags;std::string bytes,block,bind;unsigned n=0;
    while(in>>flags>>bytes>>block>>bind){
        auto c=sample(flags);auto expected=unhex(bytes),b=unhex(block),d=unhex(bind);
        check(valid(c)); auto data=encode(c);check(data&&*data==expected);
        auto parsed=decode(expected);check(parsed&&encode(*parsed)==data);
        check(manifest_block(c)==std::optional{b});
        dm::Bytes manifest{'s','e','e','d'};manifest.insert(manifest.end(),b.begin(),b.end());
        auto digest=manifest_binding(c,manifest);check(digest&&std::ranges::equal(*digest,d));
        for(std::size_t i=0;i<expected.size();++i)check(!decode(std::span(expected).first(i)));
        auto dirty=expected;dirty.push_back(0);check(!decode(dirty));
        dirty=expected;dirty[11]^=1;check(!decode(dirty));
        dirty=expected;dirty[15]|=128;check(!decode(dirty));
        auto invalid=c;invalid.types[1].reserved=1;check(!encode(invalid));
        invalid=c;invalid.types[0].initial=999;check(!encode(invalid));
        invalid=c;invalid.units.push_back(c.units.back());check(!encode(invalid));
        invalid=c;invalid.writes.front().consent=1;check(!encode(invalid));
        check(permits(c,12,1,7,97,512,0,0,false,true));
        check(!permits(c,12,1,7,97,512,0,0,false,false));
        check(!permits(c,12,1,7,97,8,1,10,true,false));
        ++n;
    }
    check(n==16);const dm::Bytes abc{'a','b','c'};
    check(std::ranges::equal(sha256(abc),unhex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")));
    for(W i=0;i<32;++i)check(!production_ready(i));
    for(unsigned w=1;w<=22;++w){
        const bool approved=w==1||w==8||w==18||w==20;
        check(fixture_writer(static_cast<Writer>(w))==approved);
    }
    std::cout<<"16 catalog/manifest goldens, truncations, authority, writer fence: PASS\n";
}
Vector full(){Vector v;v.values.fill(infinite);return v;}
void sizing(){
    Leg s{};s.act=Act::source;s.selector=1;s.agenda=165;s.witness_bytes=148;s.authentication=64;s.direct=8;s.work=s.physical=s.revisions=s.terminal=s.ids=1;
    Leg h{};h.act=Act::control;h.selector=2;h.agenda=108;h.authentication=64;h.work=h.semantic=h.revisions=h.terminal=h.ids=h.deaths=1;
    Leg x=h;x.act=Act::crossing;x.selector=3;x.agenda=106;x.revisions=x.deaths=0;
    auto a=charge(s),b=charge(h),d=charge(x);check(a&&b&&d);
    check((*a)[Dim::extension]==390&&(*a)[Dim::custody]==269&&(*a)[Dim::origin_bytes]==659);
    check((*b)[Dim::extension]==242&&(*b)[Dim::custody]==261&&(*b)[Dim::origin_bytes]==503);
    check((*d)[Dim::origin_bytes]==503&&(*d)[Dim::revisions]==0);
    Leg literal=h;literal.selector=0;Shape v{};v.request=100;v.receipt=77;v.authority=108;v.authentication=64;v.vector_bytes[0]=72;
    literal.literal=v;auto l=charge(literal);check(l&&(*l)[Dim::extension]==473&&(*l)[Dim::custody]==646);
    check((*l)[Dim::control]==108);
    Leg ls=s;ls.selector=0;v.direct=8;v.vector_bytes[3]=v.witnesses=148;ls.literal=v;
    auto expanded=charge(ls);check(expanded&&(*expanded)[Dim::source]==165&&(*expanded)[Dim::direct]==1);
    auto bad=ls;bad.direct=0;check(!charge(bad));bad=ls;bad.literal->direct=0;check(!charge(bad));
    bad=ls;bad.literal->vector_bytes[3]=0;check(!charge(bad));bad=s;bad.revisions=0;check(!charge(bad));
    bad=s;bad.ids=0;check(!charge(bad));bad=s;bad.terminal=0;check(!charge(bad));
    bad=s;bad.physical=65;check(!charge(bad));bad=s;bad.pending=1;check(!charge(bad));
    Budget no_space(*a);check(no_space.reserve({1,1,1},*a)&&!no_space.replace({1,1,1},*expanded));
    Budget covered(*expanded);check(covered.reserve({1,1,1},*a)&&covered.replace({1,1,1},*expanded));
    auto narrow=*expanded;--narrow[Dim::direct];check(!Budget(narrow).reserve({1,1,1},*expanded));
    auto merged=sequential(*a,*b);check(merged.has_value());
    const std::array<Branch,2> branches{{{a,b},{d,l}}};auto max=maximum(branches);check(max&&fits(*merged,*max)&&fits(*sequential(*d,*l),*max));
    auto unknown=branches;unknown[0].push_back({});check(!maximum(unknown));
    const auto owner=Owner{1,2,0};
    for(std::size_t i=0;i<dimensions;++i)if(merged->values[i]){
        auto cap=*merged; --cap.values[i];Budget too_small(cap);check(!too_small.reserve(owner,*merged)&&too_small.held()==Vector{});
    }
    Budget budget(*merged);check(budget.reserve(owner,*merged));check(!budget.reserve({1,3,0},*merged));
    check(!budget.consume(owner,*b,*merged));
    check(budget.consume(owner,*a,*b));auto paid=*a;paid[Dim::physical]=paid[Dim::work]=0;check(budget.held()==*b&&budget.used()==paid);
    check(budget.consume(owner,*b,{}));paid=*merged;paid[Dim::physical]=paid[Dim::semantic]=paid[Dim::work]=0;check(budget.held()==Vector{}&&budget.used()==paid);
    Vector exec=full();exec[Dim::physical]=exec[Dim::semantic]=64;exec[Dim::work]=1;
    Budget series(exec);
    for(U i=1;i<=65;++i)check(series.reserve({1,i,0},*merged));
    check(!fits(*multiply(*merged,65),exec));
    for(U i=1;i<=65;++i)check(series.consume({1,i,0},*a,*b)&&series.consume({1,i,0},*b,{}));
    check(series.used()[Dim::agenda]==17745&&series.used()[Dim::ids]==130&&
          !series.used()[Dim::work]&&!series.used()[Dim::physical]&&series.held()==Vector{});
    auto contrast=sample(30);contrast.units.resize(1);contrast.templates[0].definition="human";contrast.templates[0].properties[0].unit="u";
    AgendaConfig config;const auto plan=scale_plan(contrast,config,10000,2,1,207);
    check(plan&&(*plan)[Dim::agenda]==12996064&&(*plan)[Dim::envelope]==11881404&&
          (*plan)[Dim::custody]==16000158&&(*plan)[Dim::origin_bytes]==29048528&&
          (*plan)[Dim::root]==60571572&&(*plan)[Dim::generation]==60571572&&
          (*plan)[Dim::births]==2&&(*plan)[Dim::deaths]==10002);
    std::cout<<"10000+2 contractual A F Q OR root G:";
    for(auto dim:{Dim::agenda,Dim::envelope,Dim::custody,Dim::origin_bytes,Dim::root,Dim::generation})
        std::cout<<" "<<(*plan)[dim];
    std::cout<<" PASS\n";
    contrast.custody=16000157;check(!scale_plan(contrast,config,10000,2,1,207));
    contrast.custody++;check(scale_plan(contrast,config,10000,2,1,207).has_value());
    contrast.units[0].deaths--;check(!scale_plan(contrast,config,10000,2,1,207));
    config.reserved_streams=0;contrast.dedup=contrast.segments=0;
    const auto zero=caps(contrast,config,config.entry_bytes/81,infinite);
    for(auto dim:{Dim::streams,Dim::ids,Dim::terminal,Dim::dedup,Dim::segments,Dim::revisions})check(!zero[dim]);
    check(!add(full(),*merged)&&!multiply(full(),2));
    check(horizon(10,9,10,12,1,1)&&!horizon(10,9,10,11,1,1));
    Layout base{100,1000,20,10,1,1,0,20,1,1000,true};
    auto sz=layout(base);check(sz&&(*sz)[Dim::agenda]==240&&(*sz)[Dim::root]==2274&&(*sz)[Dim::origin_bytes]==50);
    base.entry_limit=239;check(!layout(base));
    StockBook stock;check(stock.insert({2,"stock","u",2,0,2})&&stock.insert({1,"stock","u",0,0,2})&&stock.insert({3,"stock","u",1,0,2}));
    StockKey person{2,"stock","u"},svc{1,"stock","u"},outside{3,"stock","u"};
    check(stock.reserve(owner,{person,svc,1})&&stock.reserve({1,3,0},{outside,svc,1}));
    check(!stock.edit(person,0)&&!stock.edit(svc,1)&&!stock.edit(outside,0));
    check(stock.spend(owner)&&stock.account(person)->value==1&&stock.account(svc)->value==1);
    check(!stock.spend(owner)&&!stock.edit(svc,2));
    std::cout<<"physical charges, branch peaks, per-dimension exact/-1, independent stock: PASS\n";
}
void balances(){
    auto c=sample(29);const std::array<Member,3> rows{{{1,1,0,1,0},{2,2,1,1,0},{3,2,0,1,0}}};
    const std::array<Segment,2> segments{{{1,1,1,1,11,0,2},{2,1,1,1,11,1,3}}};
    const std::array<Legacy,1> legacy{{{11,8,6,2,1}}};
    auto sealed=Balance::seal(c,rows,segments,legacy);check(sealed.has_value());auto& b=*sealed;
    check(b.counts(0)->l==5&&b.counts(0)->i==1&&b.counts(0)->reserved_d==6);
    check(b.move(2,2)&&b.counts(0)->e==0&&b.counts(2)->e==1&&b.counts(1)->s==1);
    check(b.move(3,1)&&b.counts(0)->e==1&&b.counts(0)->reserved_d==7);
    check(b.move(3,0)&&b.counts(0)->s==1&&b.counts(0)->reserved_d==6);
    check(b.reversible(2,2)&&b.reversible(2,1));
    check(b.source(2,9)&&!b.move(2,0)&&!b.control(2,10)&&b.control(2,9)&&!b.control(2,9));
    check(b.counts(0)->d==1&&b.counts(0)->reserved_d==5);
    check(b.source(3,12)&&b.control(3,12)&&b.counts(0)->d==1);
    auto broken=legacy;broken[0].excluded=2;check(!Balance::seal(c,rows,segments,broken));
    auto narrow=c;narrow.units[0].deaths=2;check(!Balance::seal(narrow,rows,segments,legacy));
    auto fresh=Balance::seal(c,rows,{},{});check(fresh.has_value());
    std::cout<<"balance, outside, transfer reserve, legacy bridge, proposal gate: PASS\n";
}
struct Registry final : ConsentRegistry {
    std::map<std::pair<U,U>,Approval> grants;
    std::map<std::pair<U,U>,ProcessApproval> process_grants;
    const ProcessApproval* process(U id,U serial)const noexcept override{
        const auto i=process_grants.find({id,serial});return i==process_grants.end()?nullptr:&i->second;
    }
    const Approval* lookup(U id,U serial)const noexcept override{
        auto i=grants.find({id,serial});return i==grants.end()?nullptr:&i->second;
    }
};
void real_source(U count=2,bool proposals=false,int cycle=0){
    using namespace bond_fixture;
    auto c=sample((cycle==5||cycle==6)?30:proposals||cycle?21:17);
    if(proposals&&!cycle)c.rules[0].resources.push_back({1,1,2,0,"stock","unit",1,1,0});
    std::vector<RateBinding> rates;
    std::vector<corerpg::psych::detail::development::Profile> dev_profiles;
    if(cycle){
        c.writes[1].mask=23;
        c.rules[0].concurrent=2;
        if(cycle!=1&&cycle!=5&&cycle!=10){
            auto& r=c.rules[0];r.modality=cycle==6?1:3;r.duration_min=2;r.duration_max=12;r.loss_max=3;
            r.rate_min=0;r.rate_max=2;r.threshold=6;r.changes=3;r.rates={1,2,3,4};
            rates={{1,1,1},{2,2,1},{3,0,1},{4,1,2}};
            if(cycle==3)r.outcomes[1]={2,1,3,0,0,1,3};
        }
        if(cycle==5||cycle==6){
            using namespace corerpg::psych::detail::development;
            dev_profiles={{1,1,"person",{
                AxisRule{901,1,1,100000,{},0,"age"},
                AxisRule{902,1,1,100000,{},0,"maturity"},
                AxisRule{903,1,1,100000,{},0,"biology"}},{{10,0,0}}}};
        }
        if(cycle==10)c.rules[0].outcomes[0]={1,1,2,0,0,1,0};
        if((cycle>=7&&cycle<=9)){
            auto& r=c.rules[0];r.duration_min=3;r.care_max=5;r.obligations=1;r.physical=32;r.semantic=16;r.steps=64;
            r.care={{1,4,1,1,2,20,1,5,"test.pack:condition"}};
            r.obligations_spec={{1,1,"care","test.care",2,5,1}};
            r.resources={{1,2,0,1,"stock","unit",1,1,0},{2,2,1,0,"stock","unit",2,1,0}};
            c.writes[1].mask|=256;
        }
    }
    constexpr typed::TypeId service{"service"},resident{"person"};
    constexpr typed::UnitId unit{"unit"};
    constexpr typed::PropertyId prop{"stock"};
    const std::array props{typed::PropertySpec{prop,typed::ScalarSpec{typed::UnsignedSpec{typed::UnsignedInteger{U(0)},typed::UnsignedInteger{U(100000)},unit}},typed::Presence::required,typed::Mutability::effect_mutable}};
    const std::array types{typed::TypeSpec{resident,props},typed::TypeSpec{service,props}};
    const auto built=typed::SchemaRegistry::build({typed::NamespaceId{"demography"},1,types,{}});
    check(built.registry.has_value());
    typed::Profile profile{personal_fixture::campaign,*built.registry};profile.save_budget=inventory_profile().save_budget;profile.validator_id=77;profile.validator_version=1;profile.composite_validator=closed_fixture_validator();
    auto policy=project_policy();policy.organization_rules.reset();policy.production_manifest.clear();policy.logistics_rules.reset();policy.autonomy_rules.reset();
    policy.authorize=(cycle>=7&&cycle<=9)?closed_care_authorize():closed_fixture_authorize();
    policy.descriptor.profiles.front().eligible_type="person"; // exact resident type
    if((cycle>=7&&cycle<=9)){
        policy.descriptor.kinds.push_back(704);
        policy.select=[](const AgendaRequest& r,EntityId)noexcept->std::optional<Selection>{
            const auto* t=corerpg::psych::detail::transfer(r);
            return Selection{{1},t&&t->action_kind==704,true};
        };
        policy.propose=[](const Input& in,corerpg::psych::Proposal& q)noexcept{
            if(in.previous)return true;
            q.enrollment=true;
            for(std::uint16_t i=1;i<=9;++i)q.values[q.count++]={{i},i==1?0:i};
            q.interests[q.scores++]={{1},-8};q.interests[q.scores++]={{2},0};return true;
        };
        policy.receive=[](const WorldState&,const AgendaRecord&,EntityId)noexcept{return Permission::allow;};
        auto& body=*policy.body_rules;
        body.manifest={'D','M','C',static_cast<B>(cycle==9)};
        body.catalog={{"test.pack:bio",1,1,{{"test.pack:condition","test.pack:unit",0,0,100,10,0,0}},{{"test.pack:care-task",5,0,1,{1,0,0,0,0},0,1}},0,"","",0}};
        body.enroll=[](const AgendaRequest& req,EntityId)noexcept->body::Key{
            const auto* t=corerpg::psych::detail::transfer(req);return t&&t->action_kind==704?1:0;
        };
        body.apply=[](const AgendaRecord& event,EntityId,body::Key,body::Effects& effects)noexcept{
            const auto* t=corerpg::psych::detail::transfer(event.request);
            if(!t||t->action_kind!=704||event.receipt.state!=TimedState::accepted)return false;
            effects.entries[effects.count++]={1,20};return true;
        };
        if(cycle==9)body.apply=[](const AgendaRecord&,EntityId,body::Key,body::Effects&)noexcept{return false;};
        body.grant=[](const WorldState&,EntityId principal,EntityId who,body::Use,std::string_view,U)noexcept{return principal==who;};
    }

    const b::CoreVitalPolicy vital{EntityId{1},0,0,{
        {701,12,7,97,1,"stock","stock",true,2},{702,12,7,97,1,"stock","stock",false,3},{703,12,7,97,1,"stock","stock",true,1}}};
    const corerpg::psych::initiative::Catalog no_initiatives{};
    auto cfg=config();cfg.entry_bytes=cycle?262144:proposals?65536:count*273;
    WorldState world;Timeline timeline;RandomStreams rng{3505};
    const std::array initial{typed::InitialProperty{prop,typed::ScalarValue{typed::UnsignedValue{typed::UnsignedInteger{U(2)},unit}}}};
    std::vector<typed::EntityEnrollment> residents;
    for(U i=1;i<=count+1;++i)residents.push_back({world.create_entity(),i==1?service:resident,typed::Lifecycle::active,initial});
    check(typed::TypedState::activate(world,timeline,profile,residents)==typed::StateStatus::ok);
    Campaign base;check(base.create(Persistence::capture(world,rng),cfg,profile,policy,branch)==CampaignArchiveStatus::success);
    const std::vector<TypeBinding> keys{{1,"service"},{2,"person"}};
    const auto& state=Engine::inspect(base).state();
    dm::Bytes physiology;if(cycle>=7&&cycle<=9)corerpg::psych::detail::describe_body(physiology,Engine::inspect(base).policy());
    const auto authority=std::make_shared<ClosedAuthority>(c,branch,1,keys,state,pack,vital,dev_profiles,rates,physiology.empty()?Hash{}:sha256(physiology));
    b::Config settings{profile,policy,no_initiatives,branch,authority->manifest(),0,cfg.limits,nullptr,nullptr,true};
    check(!authority->member(EntityId{1},resident)&&!authority->member(EntityId{1},service));
    check(authority->member(EntityId{65536},resident)&&!authority->member(EntityId{65537},resident));
    auto core=std::make_unique<Campaign>();std::shared_ptr<const b::Seal> seal;
    check(Engine::activate(*core,base.serialize_once(),settings,{},authority,1,seal,&vital)==CampaignArchiveStatus::success);
    if(cycle==5||cycle==6){
        using namespace corerpg::psych::detail::development;
        const std::array dev_rows{Admission{EntityId{2},1,Origin::known,7,0,{20,20,20}},
                                  Admission{EntityId{3},1,Origin::known,8,0,{21,20,20}}};
        check(Engine::activate_development(*core,dev_profiles,dev_rows)==TimelineStatus::completed);
    }
    check(core->advance(1,{}).status==TimelineStatus::completed);
    std::vector<dm::Member> rows{{1,1,0,1,0}};
    for(U i=2;i<=count+1;++i)rows.push_back({i,2,i==3&&!proposals&&!cycle?0U:1U,1,0});
    auto cap=full();cap[Dim::agenda]=cfg.entry_bytes;cap[Dim::origin_bytes]=32*MiB;cap[Dim::custody]=16*MiB;cap[Dim::typed_bytes]=64*MiB;cap[Dim::root]=cfg.limits.max_bytes;cap[Dim::generation]=128*MiB;
    Vector used;used[Dim::agenda]=core->usage().agenda_charge-count*273;
    dm::Bytes checkpoint;const auto cert=Engine::checkpoint(*core,checkpoint);check(bool(cert));
    auto rebuild=[&]{
        auto other=std::make_unique<Campaign>();
        check(Engine::restore_bonds(*other,checkpoint,settings,cert)==CampaignArchiveStatus::success);
        return other;
    };
    auto registry=std::make_shared<Registry>();
    auto stage=Stage::open(std::move(core),authority,settings,rows,cap,used,64,registry);check(bool(stage));
    if(cycle){
        auto grant=[&](const ProcessCommand& cmd){
            std::vector<U> persons;
            if(cmd.verb!=ProcessVerb::cancel)for(const auto& r:cmd.intent.roles)persons.push_back(r.person);
            registry->process_grants[{cmd.intent.principal,cmd.intent.serial}]={cmd,persons,stage->now(),
                stage->revision(),stage->epoch(),authority->digest()};
        };
        auto cmd=ProcessCommand{ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,(cycle>=7&&cycle<=9)?2U:3U}},1}};
        const auto initial=stage->core_digest();check(!stage->process(cmd)&&stage->core_digest()==initial);
        grant(cmd);auto proposal=stage->process(cmd);check(bool(proposal)&&proposal->event==1&&stage->last()==1);
        grant(cmd);check(stage->process(cmd)==proposal&&stage->last()==1);
        auto conflict=cmd;conflict.intent.roles[0].person=(cycle>=7&&cycle<=9)?3:2;grant(conflict);check(!stage->process(conflict)&&stage->last()==1);
        cmd.verb=ProcessVerb::start;cmd.attempt=proposal->event;cmd.intent.serial=2;cmd.rate=(cycle==1||cycle==5||cycle==10)?0:cycle==11?3:1;
        const auto before=stage->core_digest();check(!stage->process(cmd)&&stage->core_digest()==before);
        grant(cmd);auto start=stage->process(cmd);check(bool(start)&&start->process==2&&stage->last()==2);
        const auto id=start->process;
        const auto* p=stage->process_row(id);check(p&&p->generation==1&&stage->balance().counts(0)->b==0);
        const auto* record=stage->process_timeline().find(id);
        check(record&&record->request.key.priority==AgendaClass::autonomous&&record->request.key.due==1);
        if((cycle>=7&&cycle<=9)){
            check(p->phase==ProcessPhase::running&&p->care_deadline==6&&stage->last()==2);
            check(stage->advance_process(2));
            cmd.verb=ProcessVerb::change;cmd.process=id;cmd.generation=1;cmd.rate=0;cmd.care=true;cmd.intent.serial=3;
            const auto before_care=stage->core_digest();const auto before_rev=stage->revision();
            if(cycle==7){
                grant(cmd);auto care=stage->process(cmd);check(bool(care));
                p=stage->process_row(id);
                check(p->care_units==2&&p->care_checkpoint&&p->care_completed&&p->generation==2);
                check(stage->now()==4&&stage->revision()==before_rev+2);
                const auto* proof=stage->process_timeline().find(p->care_checkpoint);
                check(proof&&proof->receipt.state==TimedState::accepted&&proof->request.key.due==4);
                check(stage->advance_process(7)&&stage->process_row(id)->phase==ProcessPhase::resolved_alive);
            }else{
                if(cycle==9){grant(cmd);check(!stage->process(cmd)&&stage->core_digest()==before_care);}
                check(stage->advance_process(7)&&stage->process_row(id)->phase==ProcessPhase::resolved_none);
                p=stage->process_row(id);check(p->trigger==3&&!p->care_completed&&!p->care_units&&stage->process_timeline().find(p->terminal)->request.key.due==6);
            }
        }else if(cycle==10){
            check(p->phase==ProcessPhase::resolved_none&&p->terminal==id&&p->draws.size()==1&&p->count==0);
            check(stage->processes().total_pending==0&&stage->processes().children.empty());
        }else if(cycle==11){
            check(p->due==13&&p->draws.empty()&&stage->advance_process(12));
            check(stage->process_row(id)->draws.empty()&&stage->advance_process(13));
            check(stage->process_row(id)->phase==ProcessPhase::resolved_none&&stage->process_row(id)->trigger==4);
        }else if(cycle==1||cycle==5){
            check(p->phase==ProcessPhase::resolved_alive&&p->terminal==id&&p->count>=1&&p->count<=2&&p->draws.size()==2);
            check(stage->process_timeline().snapshot().anchors.size()==(cycle==5?6U:0U)&&stage->processes().children.contains(id));
            if(cycle==1){
                auto original=std::make_unique<Process>(*p);
                auto fresh=Stage::open(rebuild(),authority,settings,rows,cap,used,64,registry);check(bool(fresh));
                auto initial_held=fresh->budget().held();
                auto issue=[&](Stage& other,const ProcessCommand& q){
                    std::vector<U> persons;
                    if(q.verb!=ProcessVerb::cancel)for(const auto& r:q.intent.roles)persons.push_back(r.person);
                    registry->process_grants[{q.intent.principal,q.intent.serial}]={q,persons,other.now(),other.revision(),other.epoch(),authority->digest()};
                    return other.process(q);
                };
                auto first=cmd;first.verb=ProcessVerb::propose;first.intent.serial=1;first.attempt=0;first.rate=0;
                check(bool(issue(*fresh,first)));
                auto exact=sequential(fresh->budget().used(),fresh->budget().held());check(bool(exact));
                for(std::size_t n=0;n<dimensions;++n)if(exact->values[n]){
                    auto smaller=*exact;--smaller.values[n];
                    auto probe=Stage::open(rebuild(),authority,settings,rows,smaller,used,64,registry);
                    if(probe){auto digest=probe->core_digest();check(!issue(*probe,first)&&probe->core_digest()==digest);}
                }
                check(bool(issue(*fresh,cmd))&&*fresh->process_row(id)==*original);
                fresh=Stage::open(rebuild(),authority,settings,rows,cap,used,64,registry);check(bool(fresh)&&bool(issue(*fresh,first)));
                auto cancel=cmd;cancel.verb=ProcessVerb::cancel;
                check(bool(issue(*fresh,cancel))&&fresh->processes().attempts.at(1).cancelled&&fresh->budget().held()==initial_held);
                check(fresh->last()==2&&fresh->processes().processes.empty());
                fresh=Stage::open(rebuild(),authority,settings,rows,cap,used,64,registry);check(bool(fresh)&&bool(issue(*fresh,first)));
                check(fresh->advance_process(2)&&fresh->last()==2&&fresh->processes().attempts.at(1).cancelled);
                std::cout<<"P03.3 deterministic retry, cancellation, expiry, exact cap/-1: PASS\n";
            }
        }else{
            check(p->phase==ProcessPhase::running&&p->due==7&&p->slot==(cycle==6?6U:0U));
            const auto subsystem=p->subsystem;
            auto shot=stage->process_timeline().snapshot();check(shot.anchors.size()==(cycle==6?7U:1U)&&shot.anchors[p->slot].definition.identity.owner==EntityId{1});
            check(stage->advance_process(2));
            if(cycle==2||cycle==6){
                cmd.verb=ProcessVerb::change;cmd.process=id;cmd.generation=1;cmd.rate=3;cmd.intent.serial=3;
                grant(cmd);check(bool(stage->process(cmd)));check(stage->process_row(id)->due==13);
                check(stage->advance_process(4));auto value=stage->process_timeline().temporal_value({EntityId{1},subsystem},4);
                check(value==2);
                cmd.generation=2;cmd.intent.serial=4;cmd.rate=2;grant(cmd);check(bool(stage->process(cmd)));
                check(stage->process_row(id)->due==7);
                check(stage->advance_process(7));p=stage->process_row(id);
                check(p->phase==ProcessPhase::resolved_alive&&p->generation==3&&p->terminal==5&&p->draws.size()==2);
                check(!stage->process_timeline().snapshot().anchors[p->slot].definition.rule.enabled);
                const auto digest=stage->core_digest();check(!stage->advance_process(6)&&stage->core_digest()==digest);
            }else{
                check(stage->advance_process(6));
                AgendaRequest r;r.key={stage->now(),AgendaClass::autonomous,stage->last()+1};r.actor=EntityId{1};
                r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{3},EntityId{1},{},"stock","stock",1};
                check(stage->fatal_source(r)&&stage->ack(r)&&stage->fatal_control(3)&&stage->ack(r));
                p=stage->process_row(id);
                check(stage->balance().member(3)->life==3&&stage->balance().counts(0)->d==1);
                const auto* control=stage->process_timeline().find(r.key.id+1);
                check(control&&control->request.key.priority==AgendaClass::control&&control->request.key.due==7);
                if(cycle==3){
                    check(p->phase==ProcessPhase::running&&p->generation==2&&p->due==10&&p->losses==1&&p->draws.size()==1);
                    check(stage->advance_process(10)&&stage->process_row(id)->phase==ProcessPhase::resolved_alive);
                }else{
                    check(p->phase==ProcessPhase::resolved_none&&p->terminal==r.key.id+2&&p->count==0&&p->draws.size()==1);
                    check(stage->processes().total_pending==0&&stage->processes().children.empty());
                    check(!stage->process_timeline().snapshot().anchors[p->slot].definition.rule.enabled);
                }
            }
        }
        check(stage->balance().counts(0)->b==0&&!production_ready(c.flags));
        std::cout<<"P03.3 private real Timeline cycle "<<cycle<<": PASS\n";
        return;
    }
    if(count>2){
        check(stage->budget().held()[Dim::physical]==1&&stage->budget().held()[Dim::semantic]==1);
        check(stage->budget().held()[Dim::agenda]==count*273);
        std::cout<<count<<" real owners, independent prepayment: PASS\n";
        if(count==65){
            for(U id=2;id<=count+1;++id){
                AgendaRequest request;request.actor=EntityId{1};
                request.key={stage->now(),AgendaClass::autonomous,stage->last()+1};
                request.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{id},EntityId{1},{},"stock","stock",1};
                check(stage->fatal_source(request)&&stage->fatal_control(id));
            }
            check(stage->budget().held()==Vector{}&&stage->last()==130&&
                  stage->budget().used()[Dim::agenda]==17745&&stage->balance().counts(0)->d==64);
            std::cout<<"65 sequential Core exits, 130 agenda IDs, 64 counted and one outside: PASS\n";
        }
        return;
    }
    if(proposals){
        auto rejects=[&](Catalog candidate,const std::vector<TypeBinding>& table){
            try{ClosedAuthority invalid(candidate,branch,1,table,state,pack,vital);}
            catch(const std::invalid_argument&){return true;}
            return false;
        };
        auto invalid=c;invalid.templates[0].properties[0].value.tag=2;
        check(encode(invalid).has_value()&&rejects(invalid,keys));
        invalid=c;invalid.templates[0].properties[0].value.bits=100001;check(rejects(invalid,keys));
        invalid=c;invalid.templates[0].properties[0].scale=1;check(rejects(invalid,keys));
        invalid=c;invalid.templates[0].properties[0].unit="other";check(rejects(invalid,keys));
        invalid=c;invalid.templates[0].definition="service";check(rejects(invalid,keys));
        invalid=c;invalid.rules[0].cohort=9;check(rejects(invalid,keys));
        invalid=c;invalid.rules[0].resources[0].account=4;check(rejects(invalid,keys));
        invalid=c;invalid.rules[0].roles[0].kind=2;check(rejects(invalid,keys));
        invalid=c;invalid.rules[0].outcomes.pop_back();check(!encode(invalid));
        invalid=c;invalid.rules[0].rates={77};check(!encode(invalid));
        invalid=c;invalid.rules[0].care={{1,1,1,42,1,1,1,0,"care"}};check(rejects(invalid,keys));
        check(rejects(c,{{1,"person"},{2,"service"}}));
        check(!authority->member(EntityId{2},service)&&!authority->member(EntityId{2},typed::TypeId{"other"}));
        auto other=branch;other.bytes[0]^=1;
        check(!authority->available(other)&&ClosedAuthority(c,other,1,keys,state,pack,vital).digest()!=authority->digest());
        check(ClosedAuthority(c,branch,2,keys,state,pack,vital).digest()!=authority->digest());
        const dm::Bytes changed{'n','e','w'};
        check(ClosedAuthority(c,branch,1,keys,state,changed,vital).digest()!=authority->digest());
        namespace dev=corerpg::psych::detail::development;
        const std::vector<dev::Profile> profiles{{1,1,"person",{
            dev::AxisRule{901,3,1,100000,{},0,"age"},
            dev::AxisRule{902,3,3,100000,{2,3,21,27},4,"maturity"},
            dev::AxisRule{903,3,2,100000,{},0,"biology"}},{{42,2,4}}}};
        auto da=std::make_shared<ClosedAuthority>(sample(26),branch,1,keys,state,pack,vital,profiles);
        const std::array admissions{dev::Admission{EntityId{2},1,dev::Origin::known,7,0,{0,0,0}},
            dev::Admission{EntityId{3},1,dev::Origin::known,7,0,{0,0,0}}};
        check(da->admit_development(branch,admissions[0])&&!da->admit_development(other,admissions[0]));
        auto denied=admissions[0];denied.profile=2;check(!da->admit_development(branch,denied));
        denied=admissions[0];denied.owner=EntityId{1};check(!da->admit_development(branch,denied));
        denied.owner=EntityId{4};check(!da->admit_development(branch,denied));
        auto dc=std::make_unique<Campaign>();auto ds=settings;ds.manifest=da->manifest();
        std::shared_ptr<const b::Seal> devseal;
        check(Engine::activate(*dc,base.serialize_once(),ds,{},da,1,devseal,&vital)==CampaignArchiveStatus::success);
        check(Engine::activate_development(*dc,profiles,admissions)==TimelineStatus::completed);
        check(!Stage::open(std::move(dc),da,ds,rows,cap,used,64));
        std::cout<<"service, schema, DEV activation and exact owner, closed pack: PASS\n";
        auto integrated=settings;integrated.independent_vital=false;
        check(!Stage::open(rebuild(),authority,integrated,rows,cap,used,64));
        check(!Stage::open(rebuild(),authority,ds,rows,cap,used,64));
        auto queued=rebuild();
        auto shot=Engine::inspect(*queued).timeline.snapshot();check(clean_cut(shot));
        auto dirty=shot;dirty.frontier.emplace();check(!clean_cut(dirty));
        dirty=shot;dirty.continuation.emplace();check(!clean_cut(dirty));
        dirty=shot;dirty.terminal.emplace_back();check(!clean_cut(dirty));
        dirty=shot;dirty.evolution->inherited_terminals=1;check(!clean_cut(dirty));
        dirty=shot;dirty.evolution->propagation.event=1;check(!clean_cut(dirty));
        dirty=shot;dirty.independent_vital=false;check(!clean_cut(dirty));
        AgendaRequest r;r.key={4,AgendaClass::autonomous,1};r.actor=EntityId{1};
        r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,701,{},EntityId{2},EntityId{1},{},"stock","stock",1};
        check(queued->schedule(r)==TimelineStatus::completed);
        check(!queued->usage().pending&&!clean_cut(Engine::inspect(*queued).timeline.snapshot()));
        check(!Stage::open(std::move(queued),authority,settings,rows,cap,used,64));
        auto wake=rebuild();
        check(wake->enroll_temporal({{EntityId{3},707},{3,0,1000,1,true,1,{3}},0,{}},
            [](const WorldState&,const TemporalEnrollment&)noexcept{return true;})==TimelineStatus::completed);
        check(!clean_cut(Engine::inspect(*wake).timeline.snapshot()));
        check(!Stage::open(std::move(wake),authority,settings,rows,cap,used,64));
        std::cout<<"future request with usage.pending=0, ordinary wake, continuation and prefix rejected: PASS\n";
        auto grant=[&](const dm::Proposal& p){
            std::vector<U> persons;for(const auto& part:p.roles)persons.push_back(part.person);
            registry->grants[{p.principal,p.serial}]={p,persons,stage->now(),stage->revision(),stage->epoch(),authority->digest()};
        };
        const dm::Proposal p{10,1,13,2,7,97,{{1,0,3}},1};
        auto decide=[&](const dm::Proposal& intent){return stage->assess(std::span(&intent,1));};
        check(!decide(p).eligible);grant(p);
        auto ok=decide(p);check(ok.eligible&&!ok.may_start&&ok.maximum[Dim::births]==2&&ok.maximum[Dim::journal]==3);
        check(ok.maximum[Dim::custody]&&ok.maximum[Dim::processes]&&ok.maximum[Dim::deaths]==2);
        const auto coverage=sequential(*sequential(stage->budget().used(),stage->budget().held()),ok.maximum);
        check(bool(coverage));
        auto exact_stage=Stage::open(rebuild(),authority,settings,rows,*coverage,used,64,registry);
        check(exact_stage&&exact_stage->assess(std::span(&p,1)).eligible);
        for(auto dim:{Dim::dedup,Dim::processes,Dim::segments,Dim::custody,Dim::agenda,Dim::deaths,Dim::latent,Dim::streams}){
            auto tight=*coverage;--tight[dim];
            auto attempt=Stage::open(rebuild(),authority,settings,rows,tight,used,64,registry);
            check(attempt&&!attempt->assess(std::span(&p,1)).eligible);
        }
        registry->grants.clear();check(!decide(p).eligible);grant(p);
        auto q=p;q.roles[0].person=2;check(!decide(q).eligible);
        q=p;q.serial=2;grant(q);check(!stage->assess(std::array{p,q}).eligible); // concurrency
        q.roles[0].person=2;grant(q);check(decide(q).eligible&&!stage->assess(std::array{p,q}).eligible); // shared debit
        q.roles[0].ordinal=2;grant(q);check(!decide(q).eligible);
        q=p;q.authority=8;grant(q);check(!decide(q).eligible);
        grant(p);check(stage->move(3,2));check(!decide(p).eligible);grant(p);check(!decide(p).eligible);
        check(stage->move(3,1));check(!decide(p).eligible);grant(p);check(decide(p).eligible);
        r.key={stage->now(),AgendaClass::autonomous,1};std::get<AgendaTransfer>(r.payload).action_kind=703;
        check(stage->fatal_source(r));grant(p);check(!decide(p).eligible&&!stage->move(3,2));
        check(stage->fatal_control(2));grant(p);check(!decide(p).eligible&&stage->balance().member(3)->life==1);
        std::cout<<"actor distinct from role, revocation, contention, branch cost and terminal actor: PASS\n";
        return;
    }
    const U photo=118+31+8+4+5+4+4+1+9+6;
    const U baseline_q=4096+4+64+32+authority->binding_bytes()+encode(c)->size()+authority->manifest().size()+3*photo;
    check(stage->budget().used()[Dim::extension]==212+3*76+253+45+3*116&&
          stage->budget().used()[Dim::custody]==baseline_q&&stage->budget().held()[Dim::custody]==2*(269+261)&&
          stage->budget().held()[Dim::extension]==2*(396+242));
    const auto exact=add(stage->budget().used(),stage->budget().held());check(bool(exact));
    for(std::size_t i=0;i<dimensions;++i)if(exact->values[i]){
        auto smaller=*exact;--smaller.values[i];
        check(!Stage::open(rebuild(),authority,settings,rows,smaller,used,64));
    }
    stage=Stage::open(rebuild(),authority,settings,rows,*exact,used,64);check(bool(stage));
    check(stage->budget().held()[Dim::agenda]==546);check(!stage->move(2,2));
    auto moves=Stage::open(rebuild(),authority,settings,rows,cap,used,64);
    check(moves&&moves->move(2,2));
    check(moves->move(2,0));check(moves->move(2,2));check(moves->budget().used()[Dim::journal]==3);
    for(U subject:{2,3}){
        AgendaRequest r;r.key={stage->now(),AgendaClass::autonomous,stage->last()+1};r.actor=EntityId{1};
        r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{subject},EntityId{1},{},"stock","stock",1};
        auto denied=r;std::get<AgendaTransfer>(denied.payload).provenance=7;
        auto before=stage->core_digest();check(!stage->fatal_source(denied)&&stage->core_digest()==before);
        check(stage->fatal_source(r));check(stage->balance().member(subject)->life==1);
        check(stage->ack(r));check(stage->fatal_control(subject));
        check(stage->balance().member(subject)->life==3&&stage->ack(r));
    }
    check(stage->balance().counts(0)->d==1&&stage->budget().held()==Vector{});
    check(stage->budget().used()[Dim::agenda]==546);
    std::cout<<"real Core H1 source/control, counted + outside, zero free agenda, ACK: PASS\n";
}
}
int main(int argc,char** argv){
    try{if(argc==2){real_source(2,false,std::stoi(argv[1]));return 0;}catalogs();sizing();balances();real_source();real_source(64);real_source(65);real_source(2,true);for(int cycle=1;cycle<=11;++cycle)real_source(2,false,cycle);real_source(10002);return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
