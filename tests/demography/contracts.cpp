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
    c.templates={{1,2,"person",{{"stock","unit",0,{2,2,0,{}}}}}};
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
    Leg s{};s.selector=1;s.agenda=165;s.witness_bytes=148;s.authentication=64;s.direct=8;s.work=s.physical=s.revisions=s.terminal=s.ids=1;
    Leg h{};h.selector=2;h.agenda=108;h.authentication=64;h.work=h.semantic=h.revisions=h.terminal=h.ids=h.deaths=1;
    Leg x=h;x.selector=3;x.agenda=106;x.revisions=x.deaths=0;
    auto a=charge(s),b=charge(h),d=charge(x);check(a&&b&&d);
    check((*a)[Dim::extension]==390&&(*a)[Dim::custody]==269&&(*a)[Dim::origin_bytes]==659);
    check((*b)[Dim::extension]==242&&(*b)[Dim::custody]==261&&(*b)[Dim::origin_bytes]==503);
    check((*d)[Dim::origin_bytes]==503&&(*d)[Dim::revisions]==0);
    Leg literal=h;literal.selector=0;Shape v{};v.request=100;v.receipt=77;v.authority=108;v.authentication=64;v.vector_bytes[0]=72;
    literal.literal=v;auto l=charge(literal);check(l&&(*l)[Dim::extension]==473&&(*l)[Dim::custody]==646);
    auto merged=add(*a,*b);check(merged.has_value());
    const std::array<Branch,2> branches{{{a,b},{d,l}}};auto max=maximum(branches);check(max&&fits(*merged,*max)&&fits(*add(*d,*l),*max));
    auto unknown=branches;unknown[0].push_back({});check(!maximum(unknown));
    const auto owner=Owner{1,2,0};
    for(std::size_t i=0;i<dimensions;++i)if(merged->values[i]){
        auto cap=*merged; --cap.values[i];Budget too_small(cap);check(!too_small.reserve(owner,*merged)&&too_small.held()==Vector{});
    }
    Budget budget(*merged);check(budget.reserve(owner,*merged));check(!budget.reserve({1,3,0},*merged));
    check(!budget.consume(owner,*b,*merged));
    check(budget.consume(owner,*a,*b));check(budget.held()==*b&&budget.used()==*a);
    check(budget.consume(owner,*b,{}));check(budget.held()==Vector{}&&budget.used()==*merged);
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
    dm::Proposal p{10,1,13,2,7,97,{{1,0,2,true}}};const std::array<Branch,1> branch{{{Vector{}}}};
    auto d=assess(c,*fresh,p,{},{},full(),branch,0,0,100,1,0);check(d.eligible&&!d.may_start);
    p.roles[0].consent=false;check(!assess(c,*fresh,p,{},{},full(),branch,0,0,100,1,0).eligible);
    p.roles[0].consent=true;p.roles[0].person=3;check(!assess(c,*fresh,p,{},{},full(),branch,0,0,100,1,0).eligible);
    std::cout<<"balance, outside, transfer reserve, legacy bridge, proposal gate: PASS\n";
}
void real_source(){
    using namespace bond_fixture;
    auto c=sample(17);
    constexpr typed::TypeId service{"service"},resident{"person"};
    constexpr typed::UnitId unit{"unit"};
    constexpr typed::PropertyId prop{"stock"};
    const std::array props{typed::PropertySpec{prop,typed::ScalarSpec{typed::UnsignedSpec{typed::UnsignedInteger{U(0)},typed::UnsignedInteger{U(100)},unit}},typed::Presence::required,typed::Mutability::effect_mutable}};
    const std::array types{typed::TypeSpec{resident,props},typed::TypeSpec{service,props}};
    const auto built=typed::SchemaRegistry::build({typed::NamespaceId{"demography"},1,types,{}});
    check(built.registry.has_value());
    typed::Profile profile{personal_fixture::campaign,*built.registry};profile.save_budget=inventory_profile().save_budget;profile.validator_id=77;profile.validator_version=1;profile.composite_validator=closed_fixture_validator();
    auto policy=project_policy();policy.organization_rules.reset();policy.production_manifest.clear();policy.logistics_rules.reset();policy.autonomy_rules.reset();
    policy.authorize=closed_fixture_authorize();policy.descriptor.profiles.front().eligible_type="person"; // exact resident type
    const auto authority=std::make_shared<ClosedAuthority>(c,branch,1,std::vector<TypeBinding>{{1,"service"},{2,"person"}});
    const b::CoreVitalPolicy vital{EntityId{1},0,0,{
        {701,12,7,97,1,"stock","stock",true,2},{702,12,7,97,1,"stock","stock",false,3},{703,12,7,97,1,"stock","stock",true,1}}};
    dm::Bytes manifest(pack.begin(),pack.end());const auto binding=vital.binding();manifest.insert(manifest.end(),binding.begin(),binding.end());
    const corerpg::psych::initiative::Catalog no_initiatives{};
    auto cfg=config();cfg.entry_bytes=2*273;
    b::Config settings{profile,policy,no_initiatives,branch,manifest,0,cfg.limits,nullptr,nullptr,true};
    WorldState world;Timeline timeline;RandomStreams rng{3505};
    const std::array initial{typed::InitialProperty{prop,typed::ScalarValue{typed::UnsignedValue{typed::UnsignedInteger{U(2)},unit}}}};
    std::vector<typed::EntityEnrollment> residents;
    for(unsigned i=1;i<=3;++i)residents.push_back({world.create_entity(),i==1?service:resident,typed::Lifecycle::active,initial});
    check(typed::TypedState::activate(world,timeline,profile,residents)==typed::StateStatus::ok);
    Campaign base;check(base.create(Persistence::capture(world,rng),cfg,profile,policy,branch)==CampaignArchiveStatus::success);
    auto core=std::make_unique<Campaign>();std::shared_ptr<const b::Seal> seal;
    check(Engine::activate(*core,base.serialize_once(),settings,{},authority,1,seal,&vital)==CampaignArchiveStatus::success);
    check(core->advance(1,{}).status==TimelineStatus::completed);
    const std::array<dm::Member,3> rows{{{1,1,0,1,0},{2,2,1,1,0},{3,2,0,1,0}}};
    auto cap=full();cap[Dim::agenda]=cfg.entry_bytes;cap[Dim::origin_bytes]=32*MiB;cap[Dim::custody]=16*MiB;cap[Dim::typed_bytes]=64*MiB;cap[Dim::root]=cfg.limits.max_bytes;cap[Dim::generation]=128*MiB;
    Vector used;used[Dim::agenda]=core->usage().agenda_charge-2*273;
    dm::Bytes checkpoint;const auto cert=Engine::checkpoint(*core,checkpoint);check(bool(cert));
    auto rebuild=[&]{
        auto other=std::make_unique<Campaign>();
        check(Engine::restore_bonds(*other,checkpoint,settings,cert)==CampaignArchiveStatus::success);
        return other;
    };
    auto stage=Stage::open(std::move(core),authority,settings,rows,cap,used,64);check(bool(stage));
    const auto exact=add(stage->budget().used(),stage->budget().held());check(bool(exact));
    for(std::size_t i=0;i<dimensions;++i)if(exact->values[i]){
        auto smaller=*exact;--smaller.values[i];
        check(!Stage::open(rebuild(),authority,settings,rows,smaller,used,64));
    }
    stage=Stage::open(rebuild(),authority,settings,rows,*exact,used,64);check(bool(stage));
    check(stage->budget().held()[Dim::agenda]==546);check(stage->move(2,2));
    check(stage->move(2,0));check(stage->move(2,2));check(!stage->move(3,1)); // D capacity fully reserved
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
int main(){
    try{catalogs();sizing();balances();real_source();return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
