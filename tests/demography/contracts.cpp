#include "demography_stage.hpp"
#include "demography_checkpoint.hpp"
#include "cohort_cut.hpp"
#include "demography_view.hpp"
#include "fixtures/bonds.hpp"
#include "agenda_internal.hpp"
#include "persistence_internal.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <source_location>
#include <stdexcept>
namespace corerpg::psych::detail::demography {
struct ProcessProbe {
    static auto usage(const Stage& s){return s.core_->usage();}
    static auto authority(const Stage& s){return s.authority_;}

    static auto registry(const Stage& s){return s.registry_;}
    static auto binding(const Stage& s){return s.authority_->digest();}
    static const Root& root(const Stage& s){return Root::inspect(*s.core_);}
    static std::vector<U> sealed_direct(const Stage& s){
        Bytes image;
        const auto sealed=Root::checkpoint(*s.core_,image);
        if(!sealed||image.empty())throw std::runtime_error("missing direct checkpoint");
        return sealed->direct_origins;
    }
    // Make only the selected owner's settlement fail. The real Timeline
    // and all production code paths remain untouched by the probe.
    static Vector fault(Stage& s,Owner id){
        const auto* v=s.budget_.reservation(id);
        if(!v)throw std::runtime_error("missing owner");
        auto saved=*v,bad=saved;bad[Dim::agenda]=0;
        repair(s,id,bad);return saved;
    }
    static void repair(Stage& s,Owner id,const Vector& v){
        if(!s.budget_.replace(id,v))throw std::runtime_error("owner repair failed");
    }
    static void stale(Stage& s,Wake w){s.cycle_.wakes.insert(w);}
    static void remove_fault(Stage& s,Wake w){s.cycle_.wakes.erase(w);}
    static bool collision(Stage& s,U id){return s.stock_.insert({id,"stock","unit",2,0,100000});}
    static void restore(Stage& s,StockBook& stock){s.stock_.swap(stock);}
    static void saturate(Stage& s,Vector limit){
        const auto current=sequential(s.budget_.used(),s.budget_.held()).value();
        for(std::size_t i=0;i<dimensions;++i)limit.values[i]-=current.values[i];
        if(!s.budget_.reserve({9,1,0},limit))throw std::runtime_error("saturation failed");
    }
    static auto owners(const Stage& s){return std::pair{s.controls_,s.sources_};}
};
}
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
void count_pages(){
    struct Session final : CountSession {
        CountAccess access{77,42,20,127,{}};
        bool valid=true;
        std::optional<CountAccess> current(const Balance&,CountQuery)const noexcept override{
            if(!valid)return {};
            return access;
        }
    };
    std::ifstream in(std::string(CORERPG_SOURCE_DIR)+"/tests/demography/page_golden.txt");
    std::string hex;check(bool(in>>hex)&&hex.size()==362);
    const auto golden=unhex(hex);
    for(W flags:{1,5,9,13,10,14,11,15,17,21,25,29,26,30,27,31}){
        auto c=sample(flags);
        c.reads={{20,1,2,1,0,0}};
        const std::array<Member,3> rows{{{1,1,0,1,0},{2,2,1,1,0},{3,2,0,1,0}}};
        auto world=Balance::seal(c,rows,{},{});check(world.has_value());
        Session session;
        for(B i=0;i<32;++i)session.access.key[i]=i;
        const CountQuery q{1,1,127,2};
        const CountPage denied{};
        auto next=[&](const dm::Bytes& token){return CountView::read(*world,session,q,token);};
        auto page=CountView::read(*world,session,q);
        check(page.status==CountPage::Status::ok&&page.next==golden&&page.rows.size()==18);
        auto all=CountView::read(*world,session,{1,1,127,256});
        dm::Bytes expected;
        for(B i=1;i<=7;++i){
            expected.push_back(i);expected.push_back(i==1||i==3);expected.insert(expected.end(),7,0);
        }
        check(all.rows==expected&&all.next.empty());
        auto walk=page;
        auto joined=walk.rows;
        for(int i=0;i<3;++i){
            walk=next(walk.next);check(walk.status==CountPage::Status::ok);
            joined.insert(joined.end(),walk.rows.begin(),walk.rows.end());
        }
        check(joined==expected&&walk.next.empty()&&next(walk.next)==denied);
        for(std::size_t i=0;i<golden.size();++i){
            auto altered=golden;altered[i]^=1;check(next(altered)==denied);
            altered.resize(i);check(next(altered)==denied);
        }
        auto extra=golden;extra.push_back(0);check(next(extra)==denied);
        for(auto bad:{CountQuery{2,1,127,2},{0,1,127,2},{1,2,127,2},{1,3,127,2},
                      {1,1,0,2},{1,1,128,2},{1,1,127,0},{1,1,127,257}})
            check(CountView::read(*world,session,bad)==denied);
        check(CountView::read(*world,session,{1,1,127,1},golden)==denied);
        check(CountView::read(*world,session,{1,1,63,2},golden)==denied);
        auto other=c;other.reads.push_back({21,2,2,1,0,0});
        auto hidden=Balance::seal(other,rows,{},{});check(hidden&&hidden->move(3,2));
        check(CountView::read(*hidden,session,q)==page&&CountView::read(*hidden,session,q,golden)==next(golden));
        const CountQuery subset{1,1,10,1}; // L and births only
        auto fixed=CountView::read(*world,session,subset);
        check(fixed.next.size()==181&&world->move(3,1));
        check(CountView::read(*world,session,subset)==fixed);
        check(CountView::read(*world,session,subset,fixed.next).status==CountPage::Status::ok);
        check(next(golden)==CountPage{CountPage::Status::stale,{},{}});
        session.access.material=10;
        check(next(golden)==denied&&CountView::read(*world,session,q)==denied);
        check(CountView::read(*world,session,subset)==fixed);
        session.valid=false;check(CountView::read(*world,session,subset,fixed.next)==denied);
        session.access.key[0]^=1;session.valid=true;
        check(CountView::read(*world,session,subset,fixed.next)==denied);
        auto renewed=CountView::read(*world,session,subset);
        check(renewed.rows==fixed.rows&&renewed.next.size()==181&&renewed.next!=fixed.next);
        ++session.access.session;
        check(CountView::read(*world,session,subset,renewed.next)==denied);
        ++session.access.observer;check(CountView::read(*world,session,subset)==denied);
        std::cout<<"C1 private counts flags="<<flags<<" projection / cursor / revocation PASS\n";
    }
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
        const bool approved=w==1||w==4||w==8||w==15||w==16||w==17||w==18||w==19||w==20;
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
          (*plan)[Dim::births]==2&&(*plan)[Dim::deaths]==10002&&
          (*plan)[Dim::wakes]==14098&&(*plan)[Dim::crosses]==14098);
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
    auto huge=c;huge.max_living=huge.max_latent=1000000+2;
    for(auto& u:huge.units)u.l=u.i=u.living=u.births=u.deaths=u.entries=u.exits=huge.max_living;
    const std::array<Segment,1> many{{{1,2,1,1,11,0,1000000}}};
    const std::array<Legacy,1> g{{{11,1000000,1000000,0,0}}};
    auto million=Balance::seal(huge,rows,many,g);check(million&&million->counts(0)->l==1000000&&million->segments().size()==1);
    check(million->materialize(key_of(many[0]),4,1,2)&&million->counts(0)->l==999999&&million->counts(0)->i==2&&
        million->counts(0)->b==0&&million->legacy().at(11).issued==1&&million->segments().size()==1);
    std::cout<<"balance, outside, transfer reserve, legacy bridge, proposal gate: PASS\n";
}
struct Registry final : ConsentRegistry {
    std::map<std::pair<U,U>,Approval> grants;
    bool visible=true;
    mutable std::map<std::pair<U,U>,MembershipApproval> moves;
    const MembershipApproval* membership(U id,U serial)const noexcept override{
        const auto i=moves.find({id,serial});return i==moves.end()?nullptr:&i->second;
    }
    bool read_membership(const MembershipCommand& q,const Hash& auth)const noexcept override{
        const auto* row=membership(q.principal,q.serial);
        return visible&&row&&row->binding==auth&&row->command==q;
    }
    MembershipApproval& approve(const Stage& s,const MembershipCommand& q)const{
        const auto& t=s.process_timeline();
        const auto prefix=t.terminal_count();
        auto& row=moves[{q.principal,q.serial}];
        row={q,s.balance().member(q.person)->type,s.now(),s.revision(),s.epoch(),prefix,s.last(),
             prefix+s.processes().nonterminal_publications,t.snapshot().frontier,ProcessProbe::binding(s)};
        return row;
    }
    std::map<std::pair<U,U>,std::pair<ProcessCommand,Hash>> receipts;
    bool read_receipt(const ProcessCommand& q,const Hash& auth)const noexcept override{
        const auto i=receipts.find({q.intent.principal,q.intent.serial});
        return visible&&i!=receipts.end()&&i->second.first==q&&i->second.second==auth;
    }
    struct Admission {
        ProcessApproval approval;
        U prefix,last,publication;
        std::optional<AgendaKey> frontier;
    };
    bool observe{};
    std::vector<Admission> admissions;
    void approve(const Stage& s,const ProcessCommand& q,const Hash& auth){
        std::vector<U> persons;
        if(q.care)persons.push_back(q.intent.actor);
        else if(q.verb!=ProcessVerb::cancel)for(const auto& r:q.intent.roles)if(!r.segment)persons.push_back(r.person);
        const auto key=std::pair{q.intent.principal,q.intent.serial};
        process_grants[key]={q,persons,s.now(),s.revision(),s.epoch(),auth};
        if(observe){
            const auto& t=s.process_timeline();
            const auto n=t.terminal_count();
            admissions.push_back({process_grants.at(key),n,s.last(),n+s.processes().nonterminal_publications,t.snapshot().frontier});
        }
        receipts.try_emplace(key,q,auth);
    }
    std::map<std::pair<U,U>,CohortApproval> cohort_grants;
    std::map<std::pair<U,U>,std::pair<CohortCommand,Hash>> cohort_reads;
    const CohortApproval* cohort(U p,U s)const noexcept override{
        auto i=cohort_grants.find({p,s});return i==cohort_grants.end()?nullptr:&i->second;
    }
    bool read_cohort(const CohortCommand& q,const Hash& auth)const noexcept override{
        auto i=cohort_reads.find({q.principal,q.serial});
        return visible&&i!=cohort_reads.end()&&i->second.first==q&&i->second.second==auth;
    }
    void approve(const Stage& s,const CohortCommand& q,const Hash& auth){
        const auto key=std::pair{q.principal,q.serial};
        cohort_grants[key]={q,s.now(),s.revision(),s.epoch(),auth};
        cohort_reads.try_emplace(key,q,auth);
    }
    std::map<std::pair<U,U>,ProcessApproval> process_grants;
    const ProcessApproval* process(U id,U serial)const noexcept override{
        const auto i=process_grants.find({id,serial});return i==process_grants.end()?nullptr:&i->second;
    }
    const Approval* lookup(U id,U serial)const noexcept override{
        auto i=grants.find({id,serial});return i==grants.end()?nullptr:&i->second;
    }
};
bool relocate(Stage& stage,U person,U to){
    const auto* registry=dynamic_cast<const Registry*>(ProcessProbe::registry(stage).get());
    check(registry!=nullptr);
    const MembershipCommand cmd{12,1,7,97,100000+stage.epoch(),person,stage.balance().member(person)->unit,to};
    registry->approve(stage,cmd);
    return stage.move(cmd).has_value();
}
enum class Probe {
    baseline,credit_zero,credit_short,credit,credit_loss,two_credit,care_credit,care_short,
    low6,low7,low_work,low_physical,low_delay,exact_care,bad_hook,
    fan,fan_short,fan_work,mixed,split,fan_continue,many,away,back,absent_fatal,
    capability,waiting,high_gate,rng1,rng2,foreign,ack,stale,double_care,no_care_right,
    survivor,biological,dead_carer,revoked,return_carer,too_late,
    foreign_due,foreign_expiry,away_due,away_short,return_due,care_expiry,care_low,care_work
};
// Capture real world, streams, private ownership and all agenda receipts.
// A rejection must leave the published root in place, even on hook failure.
auto private_core(const Engine& r){
        std::vector<std::array<U,22>> cuts;
        for(const auto& a:r.admission_cuts)cuts.push_back({a.entity,a.tick,a.last,a.terminals,a.before,a.after,
            a.actor,a.request,a.principal,a.authority,a.provenance,a.action,a.used,a.bytes,a.slots,a.revisions,
            a.ordinary,a.anchors,a.crossings,a.group_index,a.group_count,a.development});
        std::vector<std::pair<U,U>> lives,sources,reserves;
        r.ledger.lives.each([&](U id,auto life){lives.emplace_back(id,static_cast<U>(life));});
        r.ledger.sources.each([&](U id,U value){sources.emplace_back(id,value);});
        r.ledger.source_reserves.each([&](U id,U value){reserves.emplace_back(id,value);});
        std::vector<std::array<U,3>> vital;
        r.ledger.vital_operations.each([&](U id,const auto& op){vital.push_back({id,op.id,op.cause});});
        using DevRow=std::tuple<U,U,U,U,U,B,std::array<W,3>,std::optional<U>,std::array<I,3>>;
        std::vector<DevRow> development;
        if(r.development_state)for(const auto& [id,row]:r.development_state->rows)
            development.emplace_back(id.value(),row.profile,row.source,row.precision,row.last_transition,
                static_cast<B>(row.origin),row.slots,row.death_tick,row.initial);
        return std::tuple{r.committed_origins,r.direct_origins,cuts,lives,sources,reserves,vital,
            r.state().save_base_bytes,r.state().property_bytes,r.state().accounted_streams,
            r.ledger.bytes,r.ledger.slots,r.ledger.revisions,r.development_pending,
            development,r.development_state?r.development_state->unclocked:0,
            r.development_state?r.development_state->last_sealed_control:0,
            r.development_state?r.development_state->pending_generations:std::map<U,U>{},
            r.development_state?r.development_state->deadlines:std::set<std::pair<U,W>>{}};
    }
struct Image {
    const Engine* root;
    CampaignSnapshot world;
    TimelineSnapshot time;
    ProcessState cycle;
    StockBook stock;
    Budget budget;
    Balance balance;
    std::pair<std::map<U,Vector>,std::map<U,Vector>> owners;
    U epoch;
    using PrivateCore=decltype(private_core(std::declval<const Engine&>()));
    PrivateCore private_prefix;
    explicit Image(const Stage& s):root(&ProcessProbe::root(s)),world(Persistence::capture(root->world,root->rng)),
        time(root->timeline.snapshot()),cycle(s.processes()),stock(s.stock()),budget(s.budget()),
        balance(s.balance()),owners(ProcessProbe::owners(s)),epoch(s.epoch()),private_prefix(private_core(*root)){}
    void verify(const Stage& s,bool unchanged=true)const{
        const auto& r=ProcessProbe::root(s);
        if(unchanged)check(root==&r);
        check(epoch==s.epoch()&&private_prefix==private_core(r));
        check(world==Persistence::capture(r.world,r.rng)&&cycle==s.processes()&&stock==s.stock()&&
              budget==s.budget()&&owners==ProcessProbe::owners(s));
        check(std::ranges::equal(balance.segments(),s.balance().segments())&&balance.legacy()==s.balance().legacy());
        for(U i:{0,1,2}){
            const auto *a=balance.counts(i),*b=s.balance().counts(i);
            check((!a&&!b)||(a&&b&&*a==*b));
        }
        for(U i=1;i<=world.last_entity_id;++i)check(*balance.member(i)==*s.balance().member(i));
        const auto snap=r.timeline.snapshot();
        check(time.now==snap.now&&time.agenda==snap.agenda&&time.anchors==snap.anchors&&time.frontier==snap.frontier&&
              time.temporal_version==snap.temporal_version&&time.commitments==snap.commitments&&
              time.organizations==snap.organizations&&time.production==snap.production&&time.logistics==snap.logistics&&
              time.independent_vital==snap.independent_vital&&time.continuation==snap.continuation&&time.evolution==snap.evolution&&
              time.development_charge==snap.development_charge&&time.development_frozen==snap.development_frozen);
        auto records=[](const auto& a,const auto& b){
            check(a.size()==b.size());
            for(std::size_t n=0;n<a.size();++n)
                check(corerpg::detail::same_request(a[n].request,b[n].request)&&a[n].receipt==b[n].receipt);
        };
        records(time.pending,snap.pending);records(time.terminal,snap.terminal);
    }
};
std::optional<Vector> owner_value(const Budget& budget,Owner owner){
    if(const auto* held=budget.reservation(owner))return *held;
    return {};
}
std::optional<Vector> care_value(const std::optional<ProcessState::CohortBirth::CarePeak>& image){
    if(image)return image->vector();
    return {};
}
void aggregate_after(const ProcessState::CohortBirth& cut,const Budget& budget){
    check(cut.held_after==budget.held()&&cut.used_after==budget.used());
    check(cut.reserved_after==owner_value(budget,{2,cut.terms.serial,cut.terms.principal}).value_or(Vector{}));
    check(care_value(cut.care_after)==owner_value(budget,{8,1,0}));
    if(cut.quantity)check(owner_value(budget,segment_owner(key_of(cut.segment)))==std::optional{cut.death_right});
}
void aggregate_before(const ProcessState::CohortBirth& cut,const Budget& budget){
    check(cut.held_before==budget.held()&&cut.used_before==budget.used());
    check(owner_value(budget,{2,cut.terms.serial,cut.terms.principal})==std::optional{cut.reserved_before});
    check(care_value(cut.care_before)==owner_value(budget,{8,1,0}));
}
template<class Reset>
void revision_cases(Probe mode,Stage& stage,Registry& reg,const Hash& auth,Reset reset){
    using enum Probe;
    const StockKey service{1,"stock","unit"};
    auto credit_of=[&]{return stage.stock().reserved_credit(service);};
    auto issue=[&](Stage& s,const ProcessCommand& q){
        reg.approve(s,q,auth);return s.process(q);
    };
    auto propose=[](U serial,U participant=3,U rule=10){
        return ProcessCommand{ProcessVerb::propose,{rule,1,rule==11?14U:13U,rule==11?3U:2U,7,97,{{1,0,participant}},serial}};
    };
    auto begin=[&](Stage& s,ProcessCommand cmd,U rate=1){
        auto first=issue(s,cmd);check(bool(first));
        cmd.verb=ProcessVerb::start;cmd.attempt=first->event;++cmd.intent.serial;cmd.rate=rate;
        const auto started=issue(s,cmd);check(bool(started));return cmd;
    };
    auto deny=[&](Stage& s,const ProcessCommand& q){
        const Image prefix(s);check(!issue(s,q));prefix.verify(s);
    };
    auto request=[](const Stage& s,U person,U kind){
        AgendaRequest r;r.key={s.now(),AgendaClass::autonomous,s.last()+1};r.actor=EntityId{1};
        r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,kind,{},EntityId{kind==702?1:person},
            EntityId{kind==702?person:1},{},"stock","stock",1};
        return r;
    };
    auto kill=[&](Stage& s,U person){
        auto r=request(s,person,703);
        check(s.fatal_source(r)&&s.ack(r)&&s.fatal_control(person)&&s.ack(r));
        check(s.balance().member(person)->life==3&&s.balance().counts(0)->d==1);
    };
    if(mode==credit_zero||mode==credit_short||mode==care_short){
        check(credit_of()==2);deny(stage,propose(1,mode==care_short?2:3));return;
    }
    if(mode==credit||mode==two_credit||mode==credit_loss){
        auto cmd=propose(1);const auto first=issue(stage,cmd);
        check(first&&credit_of()==4);
        auto cancel=cmd;cancel.verb=ProcessVerb::cancel;cancel.attempt=first->event;cancel.intent.serial=2;
        check(issue(stage,cancel)&&credit_of()==2);
        check(issue(stage,propose(3))&&stage.advance_process(2)&&credit_of()==2);
        begin(stage,propose(4));const U id=stage.last();
        if(mode==credit_loss){
            kill(stage,3);
            check(credit_of()==1&&stage.processes().total_pending==0&&stage.process_row(id)->phase==ProcessPhase::resolved_none);
            return;
        }
        if(mode==two_credit){begin(stage,propose(6));check(credit_of()==6);}
        else deny(stage,propose(6));
        check(stage.advance_process(8));
        U births=0;
        for(const auto& [_,p]:stage.processes().processes){check(p.count&&p.capacity==p.count);births+=p.count;}
        check(stage.processes().total_pending==0&&stage.balance().counts(0)->b==births&&credit_of()==2+births&&stage.budget().held()[Dim::credit]==births);
        return;
    }
    if(mode==ack||mode==foreign){
        const auto cmd=begin(stage,propose(1),0);
        const auto receipt=stage.processes().dedup.at({13,2}).second;
        const Image saved(stage);check(stage.process(cmd)==receipt);
        reg.process_grants.clear();check(stage.process(cmd)==receipt);
        reg.visible=false;check(!stage.process(cmd));reg.visible=true;
        auto conflict=cmd;conflict.intent.roles[0].person=2;
        check(!issue(stage,conflict)&&stage.process(cmd)==receipt);
        saved.verify(stage);
        if(mode==foreign){
            RandomStreams reference(3505);(void)reference.stream(42).next();
            check(ProcessProbe::root(stage).rng.find_stream(42)->state()==reference.stream(42).state());
        }
        return;
    }
    if(mode==away||mode==back||mode==absent_fatal){
        begin(stage,propose(1));check(stage.advance_process(4));
        auto absent=request(stage,3,701);
        auto invalid=absent;std::get<AgendaTransfer>(invalid.payload).authority=8;
        const Image before(stage);check(!stage.reversible(invalid));before.verify(stage);
        check(stage.reversible(absent)&&stage.now()==5&&stage.balance().member(3)->life==2);
        const auto& row=*stage.process_row(2);
        check(row.generation==2&&row.continued&&row.due==8&&row.draws.size()==1);
        deny(stage,propose(3));
        if(mode==back){
            check(stage.reversible(request(stage,3,702))&&stage.balance().member(3)->life==1);
            check(stage.advance_process(8)&&stage.process_row(2)->phase==ProcessPhase::resolved_alive);
        }else if(mode==absent_fatal){
            check(stage.advance_process(7));kill(stage,3);
            check(stage.process_row(2)->losses==2&&stage.advance_process(11));
            check(stage.process_row(2)->phase==ProcessPhase::resolved_alive);
        }else{
            check(stage.advance_process(8)&&stage.process_row(2)->trigger==3&&
                  stage.process_row(2)->phase==ProcessPhase::resolved_none);
        }
        return;
    }
    if(mode>=survivor&&mode<=too_late){
        auto q=propose(1,2);q.intent.roles.push_back({2,0,3});
        auto cmd=begin(stage,q);
        const auto initial=stage.processes().history.at({13,2});
        check(initial.consenting==std::vector<U>({2,3})&&stage.process_row(2)->due==7);
        const auto held=stage.stock().reserved_credit(service);
        cmd.verb=ProcessVerb::change;cmd.process=2;cmd.generation=2;cmd.rate=0;cmd.care=true;cmd.intent.serial=3;
        if(mode==return_carer){
            check(stage.reversible(request(stage,2,701)));deny(stage,cmd);
            check(stage.reversible(request(stage,2,702))&&stage.now()==3);
        }else{
            check(stage.advance_process(mode==too_late?4:2));kill(stage,mode==dead_carer?2:3);
            check(stage.stock().reserved_credit(service)==held-1);
            const auto& continuation=stage.processes().aggregate_nonbirths.at(stage.last());
            aggregate_after(continuation,stage.budget());
            check(continuation.care_before&&continuation.care_after&&
                  !stage.budget().reservation({6,mode==dead_carer?2U:3U,0}));
        }
        const auto& row=*stage.process_row(2);
        const U due=row.due;
        check(row.continued&&row.generation==2&&!row.care_completed&&row.care_deadline==6);
        if(mode==dead_carer||mode==too_late||mode==revoked){
            if(mode==revoked){
                reg.process_grants.clear();
                const Image denied(stage);check(!stage.process(cmd));denied.verify(stage);
                reg.approve(stage,cmd,auth);
                reg.process_grants.at({13,3}).consenting.clear();
                const Image prefix(stage);check(!stage.process(cmd));prefix.verify(stage);
            }else deny(stage,cmd);
            check(stage.advance_process(due)&&stage.process_row(2)->trigger==3&&!stage.process_row(2)->care_units);
            return;
        }
        check(stage.now()==3&&due==(mode==biological?6U:7U));
        auto changed=cmd;changed.intent.serial=4;changed.intent.roles.pop_back();deny(stage,changed);
        changed=cmd;changed.intent.serial=5;--changed.generation;deny(stage,changed);
        changed=cmd;changed.intent.serial=6;++changed.process;deny(stage,changed);
        reg.approve(stage,cmd,auth);reg.process_grants.at({13,3}).consenting={2,3};
        const Image prefix(stage);check(!stage.process(cmd));prefix.verify(stage);
        const auto before=stage.stock().reserved_credit(service);
        const auto receipt=issue(stage,cmd);check(receipt&&stage.now()==5);
        check(stage.processes().history.at({13,2})==initial&&stage.processes().history.at({13,3}).consenting==std::vector<U>{2});
        const auto& cared=*stage.process_row(2);
        check(cared.roles==q.intent.roles&&cared.care_units==2&&cared.care_completed==receipt->event);
        const auto* proof=stage.process_timeline().find(cared.care_checkpoint);
        check(proof&&proof->receipt.state==TimedState::accepted&&proof->request.key.due==5&&
              corerpg::psych::detail::transfer(proof->request)&&
              corerpg::psych::detail::transfer(proof->request)->action_kind==704);
        check(stage.stock().reserved_credit(service)==before-1);
        check(stage.advance_process(due));
        const auto& resolved=*stage.process_row(2);
        check(resolved.phase!=ProcessPhase::running&&resolved.trigger==(mode==biological?4:1));
        check((resolved.count!=0)==(mode!=biological));
        reg.process_grants.clear();const Image closed(stage);check(stage.process(cmd)==receipt);closed.verify(stage);
        return;
    }
    if(mode>=foreign_due&&mode<=return_due){
        auto other=propose(127,5);other.intent.actor=4;other.intent.principal=14;
        auto setup=[&](Stage& s){
            if(mode!=return_due)for(U i=1;i<=63;++i)begin(s,propose(2*i-1));
            if(mode!=foreign_expiry)begin(s,other);
            if(mode==return_due)check(s.advance_process(5)&&s.reversible(request(s,2,701)));
            check(s.advance_process(6));
            if(mode==foreign_expiry)check(bool(issue(s,other)));
        };
        setup(stage);
        auto limit=sequential(stage.budget().used(),stage.budget().held());check(bool(limit));
        std::unique_ptr<Stage> exact;
        if(mode==foreign_due||mode==foreign_expiry){
            check((*limit)[Dim::semantic]==64);
            exact=reset(*limit);check(bool(exact));setup(*exact);
        }
        auto& s=exact?*exact:stage;
        const U before=s.last(),id=mode==return_due?2:128;
        // A malformed independent wake must not roll back the already
        // funded control. Remove only this injected fault after the retry.
        const Wake fault{7,0,1};
        if(mode==foreign_due)ProcessProbe::stale(s,fault);
        if(mode==away_short){
            const Image unchanged(s);check(!s.reversible(request(s,2,701)));unchanged.verify(s);
        }
        if(mode==away_due||mode==return_due)check(s.reversible(request(s,2,mode==away_due?701:702)));
        else kill(s,2);
        const U after=s.last();
        check(after==before+(mode==return_due?2:65)&&s.now()==7&&s.process_pending());
        if(mode!=return_due)for(U i=1;i<=63;++i)check(s.process_row(i*2)->terminal==before+2+i);
        if(mode==foreign_expiry)check(!s.processes().attempts.at(127).cancelled);
        else check(!s.process_row(id)->terminal&&s.process_row(id)->draws.empty());
        const Image prefix(s);check(!s.fatal_source(request(s,4,703))&&!s.reversible(request(s,4,701))&&
            !relocate(s,4,2)&&!s.advance_process(6));prefix.verify(s);
        auto fresh=other;fresh.intent.serial=130;deny(s,fresh);
        if(mode==foreign_due){
            check(!s.advance_process(7));prefix.verify(s);
            ProcessProbe::remove_fault(s,fault);
        }
        check(s.advance_process(7)&&!s.process_pending()&&s.last()==after+1);
        if(mode==foreign_expiry)check(s.processes().attempts.at(127).cancelled);
        else check(s.process_row(id)->terminal==after+1&&s.process_row(id)->count);
        check(s.advance_process(7)&&s.last()==after+1);
        return;
    }
    if(mode>=care_expiry&&mode<=care_work){
        auto cmd=begin(stage,propose(1,2));
        auto other=propose(4,4,11);
        if(mode!=care_expiry){deny(stage,other);return;}
        // This profile already admits two rules and a foreign proposal.
        // On H1, the care owner is settled but the unrelated attempt survives.
        auto loss_stage=reset(stage.budget().limit());check(bool(loss_stage));
        auto loss_cmd=begin(*loss_stage,propose(1,2));
        auto pending=issue(*loss_stage,other);check(bool(pending));
        const Budget held_before=loss_stage->budget();
        const auto pending_right=owner_value(held_before,{2,other.intent.serial,other.intent.principal});
        check(pending_right&&held_before.reservation({8,1,0}));
        kill(*loss_stage,2);
        const auto& loss_cut=loss_stage->processes().aggregate_nonbirths.at(loss_stage->last());
        check(care_value(loss_cut.care_before)==owner_value(held_before,{8,1,0})&&!loss_cut.care_after);
        aggregate_after(loss_cut,loss_stage->budget());
        check(owner_value(loss_stage->budget(),{2,other.intent.serial,other.intent.principal})==pending_right&&
              !loss_stage->processes().attempts.at(pending->event).cancelled);
        const Image after_loss(*loss_stage);
        check(loss_stage->process(loss_cmd)==loss_stage->processes().dedup.at({13,2}).second);
        after_loss.verify(*loss_stage);
        const auto foreign_attempt=issue(stage,other);check(bool(foreign_attempt));
        check(stage.budget().held()[Dim::semantic]==9&&stage.budget().held()[Dim::work]==26);
        cmd.verb=ProcessVerb::change;cmd.process=2;cmd.generation=1;cmd.rate=0;cmd.care=true;cmd.intent.serial=3;
        const auto ack=issue(stage,cmd);
        check(ack&&stage.processes().attempts.at(foreign_attempt->event).cancelled);
        const Image complete(stage);
        reg.process_grants.clear();
        check(stage.process(cmd)==ack&&stage.process(other)==foreign_attempt);
        complete.verify(stage);
        check(stage.process_row(2)->care_units==2&&stage.advance_process(7)&&stage.process_row(2)->count);
        return;
    }
    if(mode==many){
        for(U i=1;i<=63;++i)begin(stage,propose(2*i-1));
        check(stage.budget().held()[Dim::semantic]==64);
        deny(stage,propose(127));deny(stage,propose(129));
        kill(stage,2);
        check(stage.last()==191&&stage.processes().affected.empty()&&stage.processes().total_pending==0);
        return;
    }
    if(mode==fan||mode==fan_short||mode==fan_work||mode==mixed||mode==split||mode==fan_continue){
        auto second=propose(3,4,11);second.intent.actor=2;second.intent.principal=13;
        begin(stage,propose(1));
        if(mode==fan_short||mode==fan_work){deny(stage,second);return;}
        if(mode==mixed){
            check(bool(issue(stage,second)));kill(stage,2);
            check(stage.processes().attempts.at(3).cancelled&&stage.processes().affected.empty());return;
        }
        begin(stage,second);
        const auto limit=sequential(stage.budget().used(),stage.budget().held());check(bool(limit));
        auto tight=reset(mode==split?full():*limit);check(bool(tight));
        begin(*tight,propose(1));begin(*tight,second);
        if(mode==split){
            check(stage.advance_process(7)&&tight->advance_process(3)&&tight->advance_process(6)&&tight->advance_process(7));
            Image(stage).verify(*tight,false);
            check(stage.process_row(2)->draws[0].stream!=stage.process_row(4)->draws[0].stream);
            return;
        }
        check(tight->advance_process(6));
        kill(*tight,2);
        const auto& first=tight->processes().aggregate_nonbirths.at(7);
        const auto& second_cut=tight->processes().aggregate_nonbirths.at(8);
        check(first.key.id+1==second_cut.key.id&&first.ordinal+1==second_cut.ordinal&&
              first.held_after==second_cut.held_before&&first.used_after==second_cut.used_before);
        check(first.process!=second_cut.process&&first.held_after!=second_cut.held_after&&
              first.reserved_after==owner_value(tight->budget(),{2,first.terms.serial,first.terms.principal}).value_or(Vector{}));
        aggregate_after(second_cut,tight->budget());check(!tight->budget().reservation({6,2,0}));
        if(mode==fan_continue)check(tight->advance_process(10));
        check(tight->processes().affected.empty());
        const auto& a=*tight->process_row(2);const auto& b=*tight->process_row(4);
        check(a.terminal+1==b.terminal&&a.losses==1&&b.losses==1);
        if(mode==fan)check(a.terminal==7&&b.terminal==8&&tight->processes().total_pending==0);
        return;
    }
    if(mode==stale){
        auto cmd=begin(stage,propose(1));
        cmd.verb=ProcessVerb::change;cmd.intent.serial=3;cmd.process=2;cmd.generation=1;cmd.rate=3;
        check(bool(issue(stage,cmd)));
        ProcessProbe::stale(stage,{7,2,1});
        check(stage.advance_process(7)&&stage.last()==3&&stage.process_row(2)->draws.empty());
        check(stage.advance_process(13)&&stage.last()==4&&stage.process_row(2)->draws.size()==1);
        return;
    }
    if(mode==no_care_right){deny(stage,propose(1,2));return;}
    if(mode==double_care){
        auto first=begin(stage,propose(1,2)),second=begin(stage,propose(4,2));
        for(auto* q:{&first,&second}){
            q->verb=ProcessVerb::change;q->process=q->attempt+1;q->generation=1;
            q->rate=0;q->care=true;++q->intent.serial;
            check(bool(issue(stage,*q)));
        }
        check(stage.now()==5&&stage.advance_process(7)&&stage.process_row(2)->count&&stage.process_row(4)->count);
        return;
    }
    if(mode==high_gate){deny(stage,propose(1,2,11));return;}
    if(mode==waiting||mode==capability)begin(stage,propose(1,2,11));
    if(mode==waiting){
        check(stage.advance_process(7)&&stage.process_row(2)->trigger==3&&stage.process_row(2)->count==0);return;
    }
    const auto q=propose(5,2);
    auto cmd=begin(stage,q);const U id=stage.last();
    if(mode==exact_care){
        auto limit=sequential(stage.budget().used(),stage.budget().held());check(bool(limit));
        auto exact=reset(*limit);check(bool(exact));
        auto care=begin(*exact,q);
        care.verb=ProcessVerb::change;care.process=id;care.generation=1;care.rate=0;care.care=true;++care.intent.serial;
        check((*limit)[Dim::wakes]==2&&exact->processes().wakes.size()==2);
        check(issue(*exact,care)&&exact->budget().held()[Dim::wakes]==1&&exact->processes().wakes.size()==1);
        check(exact->advance_process(7)&&exact->process_row(id)->count&&
              !exact->budget().held()[Dim::wakes]&&!exact->budget().used()[Dim::wakes]);
        for(auto d:{Dim::physical,Dim::semantic,Dim::work,Dim::wakes,Dim::pending,Dim::revisions,Dim::ids,
                    Dim::agenda,Dim::journal,Dim::proof,Dim::debit,Dim::credit,Dim::terminal}){
            auto smaller=*limit;check(smaller[d]);--smaller[d];
            auto trial=reset(smaller);if(trial)deny(*trial,q);
        }
    }
    if(mode==care_credit)check(credit_of()==5);
    cmd.verb=ProcessVerb::change;cmd.process=id;cmd.generation=1;cmd.rate=0;cmd.care=true;++cmd.intent.serial;
    if(mode==bad_hook){deny(stage,cmd);check(stage.advance_process(7)&&stage.process_row(id)->trigger==3);return;}
    check(bool(issue(stage,cmd)));
    check(stage.process_row(id)->care_units==2&&stage.advance_process(7));
    check(stage.process_row(id)->phase==ProcessPhase::resolved_alive);
    if(mode==care_credit)check(credit_of()==2+stage.process_row(id)->count);
    if(mode==capability)check(stage.process_row(2)->phase==ProcessPhase::resolved_alive);
}

enum class BirthTest { none,single,twins,limit,over,permission,admission,unit,work,physical,window,
                       loss,crossing,role,freeze,none_alive,delayed,scale,outside,parallel,
                       boundary,compound,dual,empty_loss,continued,wake_dev,wake_process,away_cross };
template<class Reset>
void births(BirthTest mode,Stage& initial,Registry& registry,const Hash& auth,Reset reset,bool gestated){
    using enum BirthTest;
    namespace dev=corerpg::psych::detail::development;
    auto issue=[&](Stage& s,const ProcessCommand& q){
        registry.approve(s,q,auth);return s.process(q);
    };
    ProcessCommand propose{ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,3}},1}};
    if(mode==role)propose.intent.roles.push_back({1,1,2});
    const U first=ProcessProbe::root(initial).world.entity_count()+1;
    const auto request=[](const Stage& s,U person,U kind=703){
        AgendaRequest r;r.key={s.now(),AgendaClass::autonomous,s.last()+1};r.actor=EntityId{1};
        r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,kind,{},EntityId{kind==702?1:person},
            EntityId{kind==702?person:1},{},"stock","stock",1};
        return r;
    };
    if(mode>=boundary){
        auto begin=[&](Stage& s,U serial){
            auto q=propose;q.intent.serial=serial;
            auto receipt=issue(s,q);check(bool(receipt));
            q.verb=ProcessVerb::start;q.attempt=receipt->event;++q.intent.serial;q.rate=gestated;
            check(bool(issue(s,q)));return q;
        };
        auto limited=[&](Dim d,U n){
            auto cap=full();cap[d]=n;
            auto s=reset(cap);check(bool(s));return s;
        };
        if(mode==wake_dev||mode==wake_process){
            const U need=gestated?1:2;
            for(U n=0;n<need;++n){
                auto low=limited(Dim::wakes,n);const Image before(*low);
                const auto admitted=issue(*low,propose);
                if(admitted)std::cerr<<" unexpected admission with wakes cap="<<n
                    <<" held="<<low->budget().held()[Dim::wakes]<<" required="<<need<<"\n";
                check(!admitted);before.verify(*low);
            }
            auto expire=limited(Dim::wakes,need);
            check(issue(*expire,propose)&&expire->advance_process(2)&&expire->processes().attempts.at(1).cancelled&&
                  !expire->budget().held()[Dim::wakes]&&!expire->budget().used()[Dim::wakes]);
            auto exact=limited(Dim::wakes,need);
            auto& s=*exact;
            check(bool(issue(s,propose)));
            const auto& held=s.processes().attempts.at(1).held;
            check(held[Dim::wakes]==need&&held[Dim::pending]>=need&&held[Dim::crosses]==(gestated?0:2));
            auto q=propose;q.verb=ProcessVerb::start;q.attempt=1;q.intent.serial=2;q.rate=gestated;
            check(bool(issue(s,q))&&s.budget().held()[Dim::wakes]==need);
            auto competing=propose;competing.intent.serial=3;
            const Image full_slots(s);check(!issue(s,competing));full_slots.verify(s);
            if(gestated){
                check(s.processes().wakes.size()==1&&s.processes().wakes.contains({7,2,1}));
                q.verb=ProcessVerb::change;q.intent.serial=3;q.process=2;q.generation=1;q.rate=3;
                check(bool(issue(s,q))&&s.processes().wakes.size()==1&&s.processes().wakes.contains({13,2,2}));
                check(s.advance_process(7)&&s.process_row(2)->draws.empty()&&s.budget().held()[Dim::wakes]==1);
                check(s.advance_process(13)&&s.processes().wakes.empty()&&s.process_row(2)->draws.size()==1);
            }else{
                for(U id:{first,first+1}){
                    const auto* v=s.budget().reservation({10,id,0});
                    check(v&&(*v)[Dim::wakes]==1&&(*v)[Dim::pending]==1&&(*v)[Dim::crosses]==1);
                }
                check(s.advance_process(5)&&s.last()==4);
            }
            check(!s.budget().held()[Dim::wakes]&&!s.budget().used()[Dim::wakes]);
            return;
        }
        if(mode==boundary||mode==away_cross){
            check(bool(issue(initial,propose)));
            const auto initial_limit=sequential(initial.budget().used(),initial.budget().held()).value();
            auto target=reset(mode==boundary?initial_limit:full());check(bool(target));
            auto& s=*target;
            auto cmd=begin(s,1);check(s.advance_process(4));
            const bool fatal=mode==boundary;
            const auto r=request(s,first,fatal?703:701);
            if(fatal){
                ProcessProbe::saturate(s,initial_limit);
                check(s.fatal_source(r));
                auto own=ProcessProbe::fault(s,{1,first,0});
                const Image failed(s);check(!s.fatal_control(first));failed.verify(s);
                ProcessProbe::repair(s,{1,first,0},own);
            }
            const auto stock=s.stock();
            const Owner sibling{10,first+1,0};
            const auto saved=ProcessProbe::fault(s,sibling);
            const bool published=fatal?s.fatal_control(first):s.reversible(r);
            if(!published)std::cerr<<" control unpublished after sibling fault, tick="<<s.now()
                <<" D="<<s.balance().counts(0)->d<<" last="<<s.last()<<" expected="<<r.key.id+1<<"\n";
            check(published);
            const auto& root=ProcessProbe::root(s);
            const auto control=r.key.id+1;
            const auto next=s.process_timeline().continuation();
            const auto& rows=root.development_state->rows;
            check(s.now()==5&&s.last()==control&&next&&next->horizon==5&&
                  next->next==AgendaKey{5,AgendaClass::temporal_crossing,rows.at(EntityId{first+U(fatal)}).slots[1]+1ULL});
            check(s.balance().member(first)->life==(fatal?3:2)&&s.balance().counts(0)->d==U(fatal)&&
                  s.balance().counts(0)->i==4-U(fatal)&&s.balance().counts(0)->b==2);
            if(fatal)check(s.stock()==stock&&rows.at(EntityId{first}).last_transition==control&&
                !s.budget().reservation({10,first,0})&&!s.budget().reservation({1,first,0}));
            check(rows.at(EntityId{first+1}).last_transition!=control+1&&s.budget().reservation(sibling));
            const Image prefix(s);
            check(!s.advance_process(5)&&!s.advance_process(6)&&!s.fatal_source(request(s,3))&&
                  !s.reversible(request(s,3,701))&&!s.fatal_control(first));
            auto fresh=propose;fresh.intent.serial=3;
            check(!issue(s,fresh)&&s.process(cmd).has_value()&&s.ack(r)==fatal);prefix.verify(s);
            ProcessProbe::repair(s,sibling,saved);
            check(s.budget().held()[Dim::wakes]==2-U(fatal));
            check(s.advance_process(5)&&s.last()==control+2-U(fatal)&&!s.process_timeline().continuation());
            check(!s.budget().reservation(sibling)&&!s.budget().held()[Dim::wakes]&&!s.budget().used()[Dim::wakes]&&
                  ProcessProbe::root(s).development_state->rows.at(EntityId{first+1}).last_transition==s.last());
            const Image drained(s);check(s.advance_process(5)&&s.ack(r)==fatal&&s.process(cmd).has_value());drained.verify(s);
            check(s.advance_process(6));return;
        }
        const bool two=mode==dual;
        const U kids=mode==empty_loss||mode==continued?0:2;
        if(mode==compound){
            auto open=limited(Dim::physical,2);
            check(issue(*open,propose)&&open->reversible(request(*open,3,701))&&
                  open->processes().attempts.at(1).cancelled&&!open->balance().counts(0)->b);
        }
        if(two){
            // Two simultaneous W15 groups, one role and one child each.
            for(auto [dim,n]:{std::pair{Dim::participants,8U},{Dim::dependencies,2U},
                              {Dim::candidates,2U},{Dim::wakes,2U}}){
                auto low=limited(dim,n-1);
                if(dim==Dim::candidates){
                    const Image before(*low);check(!issue(*low,propose));before.verify(*low);
                }else{
                    begin(*low,1);
                    auto other=propose;other.intent.serial=3;
                    const Image one(*low);check(!issue(*low,other));one.verify(*low);
                }
            }
        }
        for(bool fatal:{true,false}){
            auto cap=full();cap[Dim::physical]=kids?2+U(!fatal):2;
            if(two){
                cap[Dim::participants]=8;cap[Dim::dependencies]=2;
                cap[Dim::candidates]=2;cap[Dim::wakes]=2;
            }
            auto exact=reset(cap);check(bool(exact));
            auto& s=*exact;begin(s,1);if(two)begin(s,3);
            check(s.advance_process(4));
            const auto rev=s.revision();
            if(fatal&&kids){
                const Image before(s);
                const bool published=s.reversible(request(s,3,701));
                if(published)std::cerr<<" 701 published with physical cap=2 B="<<s.balance().counts(0)->b
                    <<" delta-revision="<<s.revision()-rev<<"\n";
                check(!published);before.verify(s);
            }
            if(kids){
                const auto* joint=s.budget().reservation({6,3,0});
                check(joint&&(*joint)[Dim::physical]==2&&(*joint)[Dim::candidates]==2&&
                      (*joint)[Dim::participants]==(two?8:6)&&(*joint)[Dim::dependencies]==(two?2:1));
            }
            if(fatal){
                auto death=request(s,3);
                check(s.fatal_source(death));
                if(kids){
                    // Force a failure in the last child of the *own* loss
                    // after the control. Only the source may survive here.
                    auto stock=s.stock();check(ProcessProbe::collision(s,first+1));
                    const Image source(s);check(!s.fatal_control(3));source.verify(s);
                    ProcessProbe::restore(s,stock);
                }
                check(s.fatal_control(3)&&s.ack(death));
            }else check(s.reversible(request(s,3,701)));
            check(s.revision()==rev+2+kids&&s.balance().counts(0)->b==kids&&s.balance().counts(0)->d==U(fatal));
            check(s.balance().member(3)->life==(fatal?3:2)&&s.processes().births.size()==(two?2:U(kids!=0)));
            for(U id=2;id<=(two?4U:2U);id+=2){
                const auto& p=*s.process_row(id);
                check(p.trigger==2&&p.losses==1&&p.draws.size()==1&&p.count==(two?1:kids));
            }
            if(!fatal)check(s.reversible(request(s,3,702))&&s.balance().member(3)->life==1);
            if(mode==continued){
                check(s.process_row(2)->continued&&s.budget().held()[Dim::wakes]==1);
                check(s.advance_process(8)&&s.process_row(2)->count==2);
            }
            check(!s.processes().total_pending&&!s.budget().held()[Dim::wakes]);
        }
        return;
    }
    const Image before(initial);
    check(!initial.fatal_source(request(initial,first)));
    auto forged=propose;forged.intent.roles[0].person=first;
    check(!issue(initial,forged));before.verify(initial);
    if(mode==over||mode==permission||mode==admission||mode==unit||mode==work||mode==physical||mode==window){
        check(!issue(initial,propose));before.verify(initial);return;
    }
    const U n=mode==single?1:mode==limit?4:mode==none_alive?0:2;
    check(bool(issue(initial,propose)));
    if(mode==parallel){
        ProcessCommand start=propose;start.verb=ProcessVerb::start;
        start.intent.serial=2;start.attempt=1;start.rate=1;
        check(bool(issue(initial,start)));
        propose.intent.serial=3;check(bool(issue(initial,propose)));
        start.intent.serial=4;start.attempt=3;check(bool(issue(initial,start)));
        check(initial.processes().total_pending==4&&initial.advance_process(7));
        const auto& cuts=initial.processes().births;
        check(cuts.size()==2&&cuts.at(5).p_before==4&&cuts.at(5).p_after==2&&
              cuts.at(6).p_before==2&&cuts.at(6).p_after==0&&cuts.at(6).frontier==cuts.at(5).key&&
              cuts.at(6).before==cuts.at(5).after&&cuts.at(5).siblings[0].id==first&&
              cuts.at(6).siblings[0].id==first+2&&cuts.at(5).receipt!=cuts.at(6).receipt&&
              cuts.at(5).n_before==2&&cuts.at(6).n_after==6);
        check(initial.balance().counts(0)->b==4&&initial.stock().reserved_credit({1,"stock","unit"})==6);
        return;
    }
    const auto exact=sequential(initial.budget().used(),initial.budget().held());check(bool(exact));
    if(mode==twins||mode==crossing){
        // Independent expected mask for this closed fixture. A missing
        // positive charge must fail even before iterating the reductions.
        for(std::size_t k=0;k<dimensions;++k){
            const auto d=static_cast<Dim>(k);
            const bool absent=d==Dim::collections||d==Dim::entries||d==Dim::exits||d==Dim::latent||
                d==Dim::debit||d==Dim::segments||(d==Dim::crosses&&mode!=crossing)||
                ((d==Dim::wakes||d==Dim::pending)&&!gestated&&mode!=crossing);
            check(bool(exact->values[k])!=absent);
        }
        unsigned tested=0;
        for(std::size_t k=0;k<dimensions;++k)if(exact->values[k]){
            auto cap=*exact;--cap.values[k];
            auto small=reset(cap);
            if(small){const Image image(*small);check(!issue(*small,propose));image.verify(*small);}
            ++tested;
        }
        check(tested==(gestated?39U:mode==crossing?40U:37U));
        std::cout<<" cap-minus-one="<<tested;
    }
    auto attempt=propose;attempt.verb=ProcessVerb::start;attempt.attempt=1;attempt.intent.serial=2;attempt.rate=gestated;
    auto tight=reset(*exact);check(bool(tight)&&bool(issue(*tight,propose)));
    const auto start_rev=tight->revision();
    if(mode==twins&&!gestated){
        auto stock=tight->stock();
        check(ProcessProbe::collision(*tight,first+1));
        const Image failed(*tight);
        check(!issue(*tight,attempt));failed.verify(*tight);
        ProcessProbe::restore(*tight,stock);
    }
    auto start=issue(*tight,attempt);check(start&&start->event==2);
    if(gestated){
        check(start->created.empty()&&!tight->balance().member(first)&&tight->revision()==start_rev);
        check(tight->advance_process(6));
        if(mode==loss){
            auto fatal=request(*tight,3);
            check(tight->fatal_source(fatal)&&tight->fatal_control(3));
        }else{
            if(mode==twins){
                auto stock=tight->stock();check(ProcessProbe::collision(*tight,first+1));
                const Image failed(*tight);
                check(!tight->advance_process(7));failed.verify(*tight);
                ProcessProbe::restore(*tight,stock);
            }
            check(tight->advance_process(7));
        }
    }
    const auto& s=*tight;
    const auto& proc=*s.process_row(2);const auto& root=ProcessProbe::root(s);
    check(proc.count==n&&!s.processes().total_pending&&s.processes().cohorts.empty());
    if(!n){check(s.processes().births.empty()&&s.revision()==start_rev&&root.world.entity_count()==first-1);return;}
    const auto cut=s.processes().births.at(proc.terminal);
    const auto* event=root.timeline.find(proc.terminal);
    const U tick=gestated?7:1;
    check(event&&event->request.key==cut.key&&cut.key.due==tick&&cut.key.priority==AgendaClass::autonomous&&
          cut.siblings.size()==n&&cut.binding==auth&&cut.receipt!=Hash{}&&cut.process==2&&cut.attempt==1&&
          cut.ordinal==cut.prefix+1&&cut.frontier&&*cut.frontier<cut.key&&cut.previous_id+1==cut.key.id&&
          cut.prefix+1==root.timeline.terminal_count()&&cut.after==s.revision()&&cut.before+n==cut.after&&
          event->receipt.revision_before==cut.before&&event->receipt.revision_after==cut.after);
    check(cut.n_before==(mode==loss?1U:2U)&&cut.n_after==cut.n_before+n&&cut.p_before==n&&!cut.p_after);
    check(cut.global_before.b==0&&cut.global_after.b==n&&cut.local_after==cut.global_after&&
          cut.global_after.i==cut.n_after&&cut.global_after.reserved_d==cut.n_after&&
          cut.global_after.e==0&&cut.global_after.l==0&&cut.global_after.d==(mode==loss));
    check(root.admission_cuts.size()==n&&root.development_state->unclocked==cut.n_after&&
          root.development_state->deadlines.size()==3*cut.n_after&&s.stock().reserved_credit({1,"stock","unit"})==cut.n_after);
    const auto time=root.timeline.snapshot();
    for(W i=0;i<n;++i){
        const auto& child=cut.siblings[i];const auto who=first+i;
        const auto& row=root.development_state->rows.at(EntityId{who});
        check(child.id==who&&child.ordinal==i&&child.type==2&&child.profile==1&&child.initial==1&&
              child.source==proc.terminal&&child.tick==tick&&child.unit==1&&child.proof!=Hash{}&&
              row.origin==dev::Origin::known&&!row.precision&&row.source==proc.terminal&&row.slots==child.slots&&
              row.initial==std::array<I,3>{}&&!row.death_tick);
        check(child.parents==std::vector<ParentSlot>{{1,0,3},{1,1,mode==role?2U:0U}});
        check(root.world.contains(EntityId{who})&&s.balance().member(who)->life==1&&
              s.stock().account({who,"stock","unit"})->value==2&&s.budget().reservation({1,who,0}));
        if(!gestated)check(start->created.at(i)==who);
        for(unsigned k=0;k<3;++k){
            const auto& anchor=time.anchors.at(child.slots[k]);
            check(child.slots[k]==6+unsigned(gestated)+3*i+k&&anchor.tick==tick&&anchor.generation==1&&
                  anchor.definition.identity==TemporalIdentity{EntityId{who},901+k}&&anchor.definition.value==0&&
                  !time.development_frozen.at(child.slots[k]));
        }
    }
    const Image saved(s);check(tight->process(attempt)==start);
    registry.visible=false;check(!tight->process(attempt));registry.visible=true;saved.verify(s);
    if(mode!=loss){
        check(bool(issue(initial,attempt)));
        if(gestated)check(initial.advance_process(7));
        check(initial.processes().births==s.processes().births&&*initial.process_row(2)==proc);
        check(Persistence::capture(ProcessProbe::root(initial).world,ProcessProbe::root(initial).rng)==saved.world);
    }
    if(mode==outside){
        check(relocate(initial,first,0)&&initial.balance().counts(0)->reserved_d==3);
        const auto r=request(initial,first);
        check(initial.fatal_source(r)&&initial.fatal_control(first)&&!relocate(initial,first,1));
        check(initial.balance().counts(0)->b==2&&initial.balance().counts(0)->d==0&&
              initial.balance().counts(0)->s==1&&initial.balance().counts(0)->i==3&&
              initial.processes().births.at(cut.key.id)==cut);
    }
    if(mode==crossing||mode==freeze){
        check(s.budget().held()[Dim::crosses]==2&&s.process_timeline().temporal_frontier({EntityId{first},902})==5);
        check(!root.development_action_allowed(EntityId{first},10));
        check(tight->advance_process(4));
        if(mode==freeze){
            const auto r=request(s,first);
            check(tight->fatal_source(r)&&tight->fatal_control(first)&&tight->now()==5);
            check(s.balance().member(first)->life==3&&s.budget().held()[Dim::crosses]==1&&
                  s.last()==r.key.id+1&&s.budget().held()[Dim::wakes]==1);
            check(tight->advance_process(5)&&!s.budget().held()[Dim::crosses]&&!s.budget().held()[Dim::wakes]);
            const auto& after=ProcessProbe::root(s);
            check(after.development_state->rows.at(EntityId{first}).last_transition==r.key.id+1);
            check(after.development_state->rows.at(EntityId{first+1}).last_transition==r.key.id+2);
            check(s.processes().births.at(cut.key.id)==cut);return;
        }
        check(tight->advance_process(5)&&s.budget().held()[Dim::crosses]==0);
        const auto& after=ProcessProbe::root(s);
        check(after.development_action_allowed(EntityId{first},10)&&s.last()==4);
        check(after.development_state->rows.at(EntityId{first}).last_transition==3&&
              after.development_state->rows.at(EntityId{first+1}).last_transition==4);
        check(s.process_timeline().temporal_value({EntityId{first},903},5)==12);
        check(tight->advance_process(6));
    }
    if(mode==delayed){
        check(tight->advance_process(tick+3));
        check(tight->process_timeline().temporal_value({EntityId{first},901},tick+3)==3);
    }
    ProcessProbe::saturate(*tight,*exact);
    for(const auto& child:cut.siblings){
        const auto r=request(s,child.id);
        check(tight->fatal_source(r)&&tight->ack(r)&&tight->fatal_control(child.id)&&tight->ack(r));
        check(s.balance().member(child.id)->life==3&&!s.budget().reservation({1,child.id,0}));
        const auto frozen=s.process_timeline().snapshot();
        for(W slot:child.slots)check(frozen.development_frozen.at(slot));
        check(s.processes().births.at(cut.key.id)==cut);
    }
    check(s.balance().counts(0)->d==n+(mode==loss)&&s.balance().counts(0)->i==cut.n_before);
    check(tight->process(attempt)==start);
}

#include "writer_witness.hpp"

// Export the live, independently charged legs. Equality of both private
// books includes all keys, amounts, accounts, peaks and zero-valued owners.
void seed_witness(const Stage& s,U count,U streams){
    const auto u=ProcessProbe::usage(s);
    const auto& b=s.budget();
    const auto& balance=s.balance();
    const auto [controls,sources]=ProcessProbe::owners(s);
    check(sources.size()==2&&controls.size()==2);
    Budget rebuilt(b.limit(),b.used());
    StockBook stock;
    auto vec=[](const Vector& v){
        std::cout<<" ";
        for(auto n:v.values)std::cout<<n<<",";
    };
    std::cout<<" "<<u.typed_core<<","<<u.origins<<","<<u.block<<","<<u.reserved<<","<<u.root_charge
             <<","<<u.agenda_charge<<","<<u.streams<<","<<streams<<","<<u.anchors<<","<<u.crossing_reserve;
    vec(b.used());vec(b.held());vec(b.limit());
    for(U unit:{0,1}){
        const auto& r=*balance.counts(unit);
        std::cout<<" "<<unit<<","<<r.v0<<","<<r.b<<","<<r.d<<","<<r.e<<","<<r.s<<","<<r.l<<","<<r.i<<","<<r.reserved_d;
    }
    for(U id=1;id<=count;++id){
        const auto& m=*balance.member(id);
        std::cout<<" "<<m.id<<","<<m.type<<","<<m.unit<<","<<unsigned(m.life)<<","<<m.source;
    }
    const StockKey service{1,"stock","unit"};
    for(U id:{1,2,3}){
        const StockKey key{id,"stock","unit"};
        const auto& a=*s.stock().account(key);
        check(stock.insert(a));
        std::cout<<" "<<a.id<<","<<a.value<<","<<a.min<<","<<a.max<<","<<s.stock().reserved_credit(key);
        if(id==1)continue;
        const Owner owner{1,id,0};
        const StockRight right{key,service,1};
        check(stock.reserve(owner,right));
        const auto& held=*b.reservation(owner);
        check(rebuilt.reserve(owner,held));
        auto paid=b;
        check(paid.consume(owner,sources.at(id),controls.at(id))&&paid.consume(owner,controls.at(id),{}));
        check(!paid.reservation(owner)&&*paid.reservation({1,5-id,0})==*b.reservation({1,5-id,0}));
        for(std::size_t k=0;k<dimensions;++k)if(held.values[k]){
            auto trial=b;
            auto short_one=held;
            --short_one.values[k];
            check(trial.replace(owner,short_one));
            const Budget before=trial;
            check(!trial.consume(owner,sources.at(id),controls.at(id))&&trial==before);
        }
        std::cout<<" "<<unsigned(owner.kind)<<","<<owner.id<<","<<owner.scope<<","<<right.debit.id<<","<<right.credit.id<<","<<right.amount;
        vec(sources.at(id));vec(controls.at(id));vec(held);
    }
    for(const auto& r:balance.segments()){
        const auto key=segment_owner(key_of(r));
        const auto& held=*b.reservation(key);
        check(rebuilt.reserve(key,held));
        auto trial=b;
        auto short_one=held;
        --short_one[Dim::deaths];
        check(trial.replace(key,short_one));
        const Budget before=trial;
        check(!trial.consume(key,held,{})&&trial==before);
        auto paid=b;check(paid.consume(key,held,{}));
        std::cout<<" "<<unsigned(key.kind)<<","<<key.id<<","<<key.scope<<","<<r.unit<<","<<r.profile<<","<<r.stage
                 <<","<<unsigned(r.cls)<<","<<r.origin<<","<<r.ordinal<<","<<r.quantity;
        vec(held);
    }
    check(rebuilt==b&&stock==s.stock());
    const auto exact=sequential(b.used(),b.held()).value();
    check(admissible(b.used(),b.held(),{},exact));
    for(std::size_t k=0;k<dimensions;++k)if(exact.values[k]){
        auto short_one=exact;
        --short_one.values[k];
        check(!admissible(b.used(),b.held(),{},short_one));
    }
}
void trace_events(const Stage& s,int cycle){
    const auto& state=s.processes();
    const auto time=s.process_timeline().snapshot();
    U matched=0;
    for(const auto& record:time.terminal){
        const auto* mark=corerpg::detail::i6::demography_cut(record.request);
        if(!mark||mark->kind>7)continue;
        ++matched;
        const auto& cut=state.events.at(record.request.key.id);
        check(cut.key==record.request.key&&cut.actor==record.request.actor.value()&&
              cut.key.priority==AgendaClass::autonomous&&cut.previous_id+1==cut.key.id&&
              cut.binding==ProcessProbe::binding(s)&&cut.version==1&&cut.rule==10&&
              cut.revision==record.receipt.revision_before&&record.receipt.state==TimedState::accepted);
        check(cut.cause==mark->cause&&static_cast<B>(cut.marker)==mark->kind&&cut.process==mark->process);
        if(cut.cause)check(record.request.causes==std::vector<AgendaCause>{{cut.cause,CauseKind::association}});
        else check(record.request.causes.empty());
        const auto& attempt=state.attempts.at(cut.attempt);
        check(attempt.terms.rule==cut.rule);
        if(cut.actor!=1){
            auto key=std::pair{cut.principal,cut.serial};
            const auto& grant=state.history.at(key);
            const auto& [cmd,receipt]=state.dedup.at(key);
            check(grant.command==cmd&&grant.authority==cut.binding&&grant.revision==cut.revision&&
                  grant.tick==cut.key.due&&cmd.intent.actor==cut.actor&&cmd.intent.authority==cut.authority&&
                  cmd.intent.provenance==cut.provenance&&cmd.intent.roles==attempt.terms.roles&&
                  cmd.verb==cut.marker&&receipt.request_event==cut.key.id&&
                  receipt.event==(cmd.care?cut.completed:cut.key.id)&&cmd.generation==cut.generation);
            check(cmd.rate==(cut.rate?cut.rate->key:0));
            if(cut.change==3){
                const auto& p=state.processes.at(cut.process);
                check(cut.completed==p.care_completed&&cut.checkpoint==p.care_checkpoint&&
                      cut.key.id<cut.checkpoint&&cut.checkpoint<cut.completed);
            }
        }else check(cut.principal==12&&cut.serial==cut.key.id&&cut.kind==4);
        if(cut.effective_trigger){
            const auto& p=state.processes.at(cut.process);
            check(!cut.draws.empty()&&cut.draws.size()<=2&&cut.outcome);
            for(const auto& draw:cut.draws)check(std::ranges::count(p.draws,draw)==1);
        }
        std::cout<<"ACT "<<cycle<<" "<<cut.key.id<<" "<<cut.key.due<<" "<<cut.ordinal<<" "
            <<cut.prefix<<" "<<unsigned(cut.kind)<<" "<<unsigned(cut.change)<<" "
            <<cut.process<<" "<<cut.generation<<" "<<cut.next_generation<<" "<<cut.cause<<" "
            <<cut.serial<<" "<<(cut.rate?cut.rate->key:0)<<" "<<(cut.rate?cut.rate->numerator:0)
            <<" "<<(cut.rate?cut.rate->denominator:1)<<" "<<unsigned(cut.observed_trigger)<<" "
            <<unsigned(cut.effective_trigger)<<" "<<cut.draws.size()<<" "<<cut.checkpoint<<" "<<cut.completed<<"\n";
    }
    check(matched==state.events.size());
}
template<class Reset>
void writer_cases(Stage& s,Registry& reg,const Hash& auth,Reset reset){
    const auto limit=s.budget().limit();
    const MembershipCommand q{12,1,7,97,51,2,1,2};
    const Image initial(s);
    check(!s.move(q));
    for(unsigned n=0;n<10;++n){
        auto& proof=reg.approve(s,q);
        switch(n){
        case 0:++proof.epoch;break;
        case 1:++proof.tick;break;
        case 2:++proof.revision;break;
        case 3:++proof.prefix;break;
        case 4:++proof.previous_id;break;
        case 5:++proof.last_publication;break;
        case 6:proof.frontier=AgendaKey{};break;
        case 7:proof.binding[0]^=1;break;
        case 8:++proof.type;break;
        case 9:++proof.command.person;break;
        }
        check(!s.move(q));initial.verify(s);
    }
    for(unsigned n=0;n<6;++n){
        auto bad=q;
        switch(n){
        case 0:++bad.authority;break;
        case 1:++bad.provenance;break;
        case 2:++bad.principal;break;
        case 3:++bad.actor;break;
        case 4:bad.from=0;break;
        case 5:bad.serial=0;break;
        }
        reg.approve(s,bad);check(!s.move(bad));initial.verify(s);
    }
    reg.approve(s,q);
    check(s.move(q)==1&&s.last()==0&&s.revision()==initial.world.revision);
    const auto& row=s.processes().movements.at(1);
    check(row.approval.command==q&&row.global_before==row.global_after&&
          row.from_before.reserved_d==row.from_after.reserved_d+1&&
          row.to_before.reserved_d+1==row.to_after.reserved_d);
    const Image after(s);
    auto conflict=q;conflict.to=0;reg.approve(s,conflict);
    check(!s.move(conflict));after.verify(s);
    reg.approve(s,q);reg.visible=false;check(!s.move(q));after.verify(s);
    reg.visible=true;check(s.move(q)==1);after.verify(s);
    auto out=q;out.serial=52;out.from=2;out.to=0;reg.approve(s,out);
    check(s.move(out)==2&&s.processes().movements.at(2).owned_after[Dim::deaths]==0);
    auto back=q;back.serial=53;back.from=0;back.to=1;reg.approve(s,back);
    check(s.move(back)==3&&s.processes().movements.at(3).owned_after[Dim::deaths]==1);
    writer_witness(s,reg,18);
    const Image roundtrip(s);check(s.move(q)==1);roundtrip.verify(s);
    auto exact=sequential(after.budget.used(),after.budget.held()).value();
    unsigned checked=0;
    for(auto dim:{Dim::journal,Dim::dedup,Dim::proof,Dim::extension,Dim::envelope,Dim::custody,
                  Dim::metadata,Dim::origin_bytes,Dim::root,Dim::generation,Dim::entries,Dim::exits}){
        auto bound=limit;bound[dim]=exact[dim];
        auto same=reset(bound);check(bool(same));reg.approve(*same,q);check(same->move(q)==1);
        --bound[dim];auto short_one=reset(bound);check(bool(short_one));
        const Image frozen(*short_one);reg.approve(*short_one,q);
        check(!short_one->move(q));frozen.verify(*short_one);++checked;
    }
    std::cout<<"W18 16 denials, retry, conflict, revocation, exit/reentry, exact/-1 "<<checked<<" PASS\n";
    // Replay the real requests on a second activation, from the unchanged
    // legacy seed. The second pass gets only historical approvals and inputs.
    auto other=reset(limit);check(bool(other));
    for(const auto& [id,move]:s.processes().movements){
        const auto& p=move.approval;
        reg.moves[{p.command.principal,p.command.serial}]=p;
        check(other->move(p.command)==id);
    }
    roundtrip.verify(*other,false);
    auto issue=[&](Stage& stage,const ProcessCommand& cmd){
        reg.approve(stage,cmd,auth);return stage.process(cmd);
    };
    ProcessCommand cmd{ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,3}},1}};
    check(issue(s,cmd).has_value());cmd.verb=ProcessVerb::start;cmd.attempt=1;cmd.intent.serial=2;cmd.rate=1;
    const Image before_start(s);
    reg.approve(s,cmd,auth);
    auto changed=cmd;changed.rate=2;check(!s.process(changed));before_start.verify(s);
    reg.process_grants.at({13,2}).consenting.clear();check(!s.process(cmd));before_start.verify(s);
    check(issue(s,cmd).has_value()&&s.advance_process(2));
    cmd.verb=ProcessVerb::change;cmd.intent.serial=3;cmd.process=2;cmd.generation=1;cmd.rate=2;
    check(issue(s,cmd).has_value());
    const auto& events=s.processes().events;
    check(events.at(2).rate==RateBinding{1,1,1}&&events.at(3).rate==RateBinding{2,2,1}&&
          events.at(2).ordinal==5&&events.at(3).ordinal==6);
    check(s.advance_process(7));
    const Image final(s);
    for(U serial:{1,2,3}){
        const auto key=std::pair{U(13),serial};
        const auto& grant=final.cycle.history.at(key);
        if(serial==3)check(other->advance_process(2));
        reg.process_grants[key]=grant;
        check(other->process(grant.command)==final.cycle.dedup.at(key).second);
    }
    check(other->advance_process(7));final.verify(*other,false);
    std::cout<<"W18 + W14 sealed inputs, old rate and consent, second activation image PASS\n";
    reg.receipts.clear();reg.admissions.clear();
    auto expired=reset(limit),split=reset(limit),cancelled=reset(limit);
    const auto first=final.cycle.history.at({13,1}).command;
    check(issue(*expired,first)&&issue(*split,first)&&issue(*cancelled,first));
    check(expired->advance_process(5)&&split->advance_process(2)&&split->advance_process(5));
    const auto& expiry=expired->processes().events.at(2);
    check(expiry.cancellation==Cancellation::horizon&&expiry.through==2&&
          expiry==split->processes().events.at(2));
    auto cancel=first;cancel.verb=ProcessVerb::cancel;cancel.attempt=1;cancel.intent.serial=2;
    check(issue(*cancelled,cancel)&&cancelled->processes().events.at(2).cancellation==Cancellation::voluntary);
    writer_witness(*cancelled,reg,12);writer_witness(*expired,reg,13);
    const Image done(*cancelled);check(cancelled->process(cancel)==cancelled->processes().dedup.at({13,2}).second);
    done.verify(*cancelled);
    auto stopped=reset(limit);check(stopped&&issue(*stopped,first));
    AgendaRequest r;r.key={stopped->now(),AgendaClass::autonomous,2};r.actor=EntityId{1};
    r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{3},EntityId{1},{},"stock","stock",1};
    check(stopped->fatal_source(r)&&stopped->fatal_control(3)&&stopped->ack(r));
    check(stopped->processes().events.rbegin()->second.cancellation==Cancellation::control);
    writer_witness(*stopped,reg,14);
    std::cout<<"W14 voluntary cancel and split expiry PASS\n";
}
#include "checkpoint_cases.hpp"
void real_source(U count=2,bool proposals=false,int cycle=0,Probe probe=Probe::baseline,bool integrated=false,bool mixed_mode=false,BirthTest test=BirthTest::none,U membership_cap=0,bool trace_cuts=false,bool writers=false,W seed_flags=0,std::string_view checkpoint_mode={}){
    using namespace bond_fixture;
    const bool care=(cycle>=7&&cycle<=9);
    const bool cohort_test=cycle>=12,legacy_test=cycle>=14;
    const bool photo_test=cycle==20||cycle==21,gestated_test=cycle>=22&&cycle<=24;
    const bool individual=cycle==5||cycle==6||cycle==13||cycle==15||cycle==17||cycle==25||probe==Probe::care_credit||probe==Probe::care_short;
    const bool dev_mode=individual||cycle==18||cycle==19||cycle==21;
    const bool reproductive_off=(seed_flags&&!(seed_flags&4))||cycle==16||cycle==17||cycle==19||photo_test;
    auto c=sample(individual?static_cast<W>((integrated?14:30)+(mixed_mode||cycle==25)):dev_mode?(integrated?13:29):
        proposals||cycle?(integrated?5:21):17);
    if(proposals&&!cycle)c.rules[0].resources.push_back({1,1,2,0,"stock","unit",1,1,0});
    std::vector<RateBinding> rates;
    std::vector<corerpg::psych::detail::development::Profile> dev_profiles;
    if(cycle){
        c.writes[1].mask=23;
        c.writes.insert(c.writes.begin()+1,{12,1,7,97,40,1,0,0,0});
        if(dev_mode){
            c.rules[0].physical=4;c.rules[0].semantic=48;c.rules[0].steps=2048;
        }
        c.rules[0].concurrent=2;
        if(cycle<12&&cycle!=1&&cycle!=5&&cycle!=10){
            auto& r=c.rules[0];r.modality=individual?1:3;r.duration_min=2;r.duration_max=12;r.loss_max=3;
            r.rate_min=0;r.rate_max=2;r.threshold=6;r.changes=3;r.rates={1,2,3,4};
            rates={{1,1,1},{2,2,1},{3,0,1},{4,1,2}};
            if(cycle==3)r.outcomes[1]={2,1,3,0,0,1,3};
        }
        if(dev_mode){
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
            c.writes.back().mask|=256;
        }
    }
    if(cohort_test){
        c.writes[1].mask|=128;
        c.rules[0].children=2;c.rules[0].outcomes[0].min=c.rules[0].outcomes[0].max=2;
        if(individual){
            auto aggregate=c.rules[0];aggregate.id=11;aggregate.modality=4;aggregate.cohort=1;aggregate.stage=1;
            aggregate.roles[0].parent=0;
            c.rules.push_back(aggregate);c.writes.push_back({13,2,7,97,23,1,11,0,1});
        }
        if(legacy_test){
            auto& aggregate=c.rules.back();
            aggregate.roles.push_back({2,2,0,1,2,{2},0});
        }
    }
    if(cycle==25){
        c.max_living=12;c.max_latent=10;
        for(auto& u:c.units){u.l=10;u.living=12;u.i=7;}
    }
    if(gestated_test){
        auto& r=c.rules.back();r.modality=3;r.duration_min=2;r.duration_max=12;r.loss_max=3;
        r.rate_min=0;r.rate_max=2;r.threshold=6;r.changes=3;r.rates={1,2,3,4};
        rates={{1,1,1},{2,2,1},{3,0,1},{4,1,2}};
        if(cycle==23)r.outcomes[1]={2,1,1,2,2,1,0};
        if(cycle==24)r.outcomes[1]={2,1,3,0,0,1,3};
    }
    if(reproductive_off){
        c.flags&=~4U;c.features=features(c.flags);c.open=0;c.rules.clear();
        c.writes.resize(2);c.writes[1].mask=160;
        for(auto& t:c.types)t.admits&=~8U;
    }
    if(test!=BirthTest::none){
        using enum BirthTest;
        auto& r=c.rules.front();
        const W n=test==single?1:test==limit?4:test==over?5:2;
        r.children=n;r.outcomes[0].min=r.outcomes[0].max=n;
        if(test==none_alive)r.outcomes[0]={1,1,2,0,0,1,0};
        if(test>=compound&&test<=continued){
            r.physical=2;
            if(test==compound)r.outcomes[1]={2,1,1,2,2,1,0};
            if(test==dual)r.outcomes[1]={2,1,1,1,1,1,0};
            if(test==continued)r.outcomes[1]={2,1,3,0,0,1,3};
        }
        if(test==loss)r.outcomes[1]={2,1,1,2,2,1,0};
        if(test==permission)c.writes[1].mask=32;
        if(test==admission)c.writes[1].mask=8;
        if(test==unit)c.units[0].deaths=3;
        if(test==physical)r.physical=1;
        if(test==work)r.steps=64;
        if(test==crossing||test==freeze||test==boundary||test==wake_dev||test==away_cross){
            auto& profile=dev_profiles[0];
            profile.axes[1].thresholds[0]=4;profile.axes[1].count=1;
            profile.axes[2].rate=3;profile.axes[2].denominator=2;
            profile.gates[0].first=profile.gates[0].last=1;
        }
        if(test==window)dev_profiles[0].axes[0].maximum=37;
        if(test==limit||test==over){r.physical=5;r.semantic=49;}
    }
    std::vector<CapacityGate> gates;
    U service_value=2;
    if(probe!=Probe::baseline){
        auto& r=c.rules.front();
        if(individual){
            const U margin=probe==Probe::credit_zero?2:probe==Probe::credit_short?3:
                probe==Probe::care_credit?5:probe==Probe::two_credit?6:4;
            service_value=100000-margin;
        }
        if(care){
            r.physical=14;r.semantic=8;r.steps=22;
            gates={{10,0,1,10,30,"test.pack:condition"},{10,1,1,10,30,"test.pack:condition"}};
            if(probe==Probe::no_care_right)c.writes[1].mask=23;
            if(individual){r.semantic=48;r.steps=2048;}
            if(probe==Probe::double_care)c.dedup=128;
            if(probe==Probe::low6||probe==Probe::low7){r.physical=32;r.steps=64;}
            if(probe==Probe::low6)r.semantic=6;
            if(probe==Probe::low7)r.semantic=7;
            if(probe==Probe::low_work)--r.steps;
            if(probe==Probe::low_physical)--r.physical;
            if(probe==Probe::low_delay)r.care[0].delay=r.obligations_spec[0].delay=2;
            if(probe>=Probe::survivor&&probe<=Probe::too_late){
                r.roles.push_back({2,1,0,1,1,{2},0});
                r.loss_max=probe==Probe::biological?3:probe==Probe::return_carer?5:4;
                r.outcomes[1]={2,1,3,0,0,1,r.loss_max};
            }
            if(probe==Probe::capability||probe==Probe::waiting||probe==Probe::high_gate||probe>=Probe::care_expiry){
                c.dedup=128;
                Rule other=r;other.id=11;other.care.clear();other.obligations_spec.clear();other.resources.clear();
                other.care_max=other.obligations=0;
                c.rules.push_back(other);c.writes.push_back({14,3,7,97,23,1,11,0,1});
                gates.push_back({11,1,1,probe==Probe::high_gate?11:10,30,"test.pack:condition"});
            }
        }
        if(probe==Probe::split||probe==Probe::fan||probe==Probe::fan_short||probe==Probe::fan_work||
           probe==Probe::fan_continue||probe==Probe::mixed){
            c.dedup=128;
            auto other=r;other.id=11;c.rules.push_back(other);
            c.writes.push_back({13,2,7,97,23,1,11,0,1});
        }
        if(probe>=Probe::foreign_due&&probe<=Probe::return_due)c.writes.push_back({14,4,7,97,23,1,10,0,1});
        if(probe==Probe::many||(probe>=Probe::foreign_due&&probe<=Probe::return_due)){
            c.segments=c.open=c.processes=72;c.dedup=2048;r.concurrent=72;
        }
    }
    if(seed_flags){
        check(c.flags==seed_flags);
        if(checkpoint_mode=="checkpoint-pages") c.reads={{20,1,2,1,0,0}};
        c.units.resize(1);
        if((seed_flags&3)==2)c.writes[1].mask=(seed_flags&4)?40:32;
    }
    if(cycle&&(c.flags&4))c.writes[1].mask|=16;
    c.writes.insert(c.writes.begin()+1,{12,1,7,97,64,0,2,0,0});
    if(writers&&!seed_flags&&cycle==3){
        c.rules[0].rates.push_back(5);rates.push_back({5,1,1});
    }
    if(writers&&!seed_flags&&cycle==15)c.writes.insert(c.writes.begin()+3,{12,2,7,97,23,1,10,0,1});
    constexpr typed::TypeId service{"service"},resident{"person"};
    constexpr typed::UnitId unit{"unit"};
    constexpr typed::PropertyId prop{"stock"};
    const std::array props{typed::PropertySpec{prop,typed::ScalarSpec{typed::UnsignedSpec{typed::UnsignedInteger{U(0)},typed::UnsignedInteger{U(100000)},unit}},typed::Presence::required,typed::Mutability::effect_mutable}};
    const std::array types{typed::TypeSpec{resident,props},typed::TypeSpec{service,props}};
    const auto built=typed::SchemaRegistry::build({typed::NamespaceId{"demography"},1,types,{}});
    check(built.registry.has_value());
    typed::Profile profile{personal_fixture::campaign,*built.registry};profile.save_budget=inventory_profile().save_budget;profile.validator_id=77;profile.validator_version=1;profile.composite_validator=closed_fixture_validator();
    if(membership_cap)profile.save_budget.limits.max_memberships=membership_cap;
    auto policy=project_policy();
    if(!integrated){
        policy.organization_rules.reset();policy.production_manifest.clear();policy.logistics_rules.reset();policy.autonomy_rules.reset();
    }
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
            const auto* t=corerpg::psych::detail::transfer(req);// Only the first checkpoint enrolls. Later checkpoints require
            // the previously accepted body event as a causal predecessor.
            return t&&t->action_kind==704&&std::ranges::none_of(req.causes,[](const auto& c){
                return c.kind==CauseKind::requires_success;
            })?1:0;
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
    corerpg::psych::initiative::Catalog fixture_initiatives{};
    if(integrated){
        fixture_initiatives=two_sessions();
        fixture_initiatives.rules[0].scope=EntityId{2};fixture_initiatives.rules[0].object=EntityId{3};
    }
    auto cfg=config();cfg.entry_bytes=(probe==Probe::many||(probe>=Probe::foreign_due&&probe<=Probe::return_due))?4*MiB:cycle?262144:proposals?65536:count*273;
    if(test==BirthTest::scale)cfg.entry_bytes=16*MiB;
    if(membership_cap)cfg.limits.max_memberships=membership_cap;
    WorldState world;Timeline timeline;RandomStreams rng{3505};
    const std::array initial{typed::InitialProperty{prop,typed::ScalarValue{typed::UnsignedValue{typed::UnsignedInteger{(probe==Probe::double_care||probe==Probe::return_carer)?U(3):U(2)},unit}}}};
    const std::array svc{typed::InitialProperty{prop,typed::ScalarValue{typed::UnsignedValue{typed::UnsignedInteger{service_value},unit}}}};
    if(probe==Probe::rng1||probe==Probe::rng2||probe==Probe::foreign)
        (void)rng.stream(probe==Probe::foreign?42:process_stream_base+4+(probe==Probe::rng2)).next();
    std::vector<typed::EntityEnrollment> residents;
    for(U i=1;i<=count+1;++i)residents.push_back({world.create_entity(),i==1?service:resident,typed::Lifecycle::active,i==1?svc:initial});
    if(legacy_test&&!integrated)residents.push_back({world.create_entity(),service,typed::Lifecycle::active,svc});
    if(integrated)while(residents.size()<23)residents.push_back({world.create_entity(),service,typed::Lifecycle::active,svc});
    if(photo_test&&!integrated)residents.push_back({world.create_entity(),service,typed::Lifecycle::active,svc});
    U preissued=0;
    std::vector<Segment> initial_segments;std::vector<Legacy> initial_legacy;
    if(legacy_test){
        check(world.declare_population(EntityId{4},photo_test?29:9)==PopulationChange::applied);
        initial_segments={{1,2,1,1,4,0,photo_test?24U:5U},{1,2,1,1,4,1,3}};
        initial_legacy={{4,9,9,0,1}};
        if(photo_test){
            check(world.declare_population(EntityId{5},1)==PopulationChange::applied);
            preissued=world.entity_count()+1;
            for(U group:{4,5}){
                const auto issued=world.materialize_population(EntityId{group},1);
                check(issued.status==MaterializationStatus::applied);
                residents.push_back({EntityId{world.entity_count()},resident,typed::Lifecycle::active,initial});
            }
            initial_legacy={{4,29,28,1,1},{5,1,0,1,0}};
        }
    }
    check(typed::TypedState::activate(world,timeline,profile,residents)==typed::StateStatus::ok);
    Campaign base;check(base.create(Persistence::capture(world,rng),cfg,profile,policy,branch)==CampaignArchiveStatus::success);
    const std::vector<TypeBinding> keys{{1,"service"},{2,"person"}};
    const auto& state=Engine::inspect(base).state();
    dm::Bytes physiology;if(cycle>=7&&cycle<=9)corerpg::psych::detail::describe_body(physiology,Engine::inspect(base).policy());
    const bool invalid=probe==Probe::low6||probe==Probe::low7||probe==Probe::low_physical||probe==Probe::low_work||probe==Probe::low_delay;
    std::vector<dm::Member> rows{{1,1,0,1,0}};
    for(U i=2;i<=count+1;++i)rows.push_back({i,2,i==3&&!proposals&&!cycle?0U:1U,1,0});
    if(legacy_test&&!integrated)rows.push_back({4,1,0,1,0});
    if(integrated)while(rows.size()<23)rows.push_back({rows.size()+1,1,0,1,0});
    if(photo_test){
        if(!integrated)rows.push_back({5,1,0,1,0});
        rows.push_back({preissued,2,1,1,0});rows.push_back({preissued+1,2,0,1,0});
    }
    std::shared_ptr<ClosedAuthority> authority;
    try{authority=std::make_shared<ClosedAuthority>(c,branch,1,keys,state,pack,vital,dev_profiles,rates,
        physiology.empty()?Hash{}:sha256(physiology),gates,initial_segments,initial_legacy,
        cohort_test? (reproductive_off?std::vector<CohortTransition>{{2,1,1,2}}:
        std::vector<CohortTransition>{{1,2,1,2},{2,1,1,2}}):std::vector<CohortTransition>{},rows,
        std::vector<PopulationMembership>(world.population_memberships().begin(),world.population_memberships().end()));}
    catch(const std::invalid_argument&){check(invalid&&valid(c));return;}
    check(!invalid);
    b::Config settings{profile,policy,fixture_initiatives,branch,authority->manifest(),0,cfg.limits,nullptr,nullptr,!integrated};
    check(!authority->member(EntityId{1},resident)&&!authority->member(EntityId{1},service));
    check(authority->member(EntityId{65536},resident)&&!authority->member(EntityId{65537},resident));
    auto core=std::make_unique<Campaign>();std::shared_ptr<const b::Seal> seal;
    auto prefix=base.serialize_once();
    if(integrated){
        Campaign legacy,adapted;Migration report{};
        check(legacy.enable_initiative(prefix,profile,policy,fixture_initiatives,branch,report,cfg.limits)==CampaignArchiveStatus::success);
        check(adapted.enable_adaptation(legacy.serialize_once(),profile,policy,fixture_initiatives,branch,
             authority->manifest(),report,cfg.limits)==CampaignArchiveStatus::success);
        prefix=adapted.serialize_once();
    }
    check(Engine::activate(*core,prefix,settings,{},authority,1,seal,&vital)==CampaignArchiveStatus::success);
    if(dev_mode){
        using namespace corerpg::psych::detail::development;
        std::vector<Admission> dev_rows;
        for(U i=2;i<=count+1;++i)dev_rows.push_back({EntityId{i},1,Origin::known,i+5,0,{i==3?21:20,20,20}});
        if(photo_test)for(U i:{preissued,preissued+1})dev_rows.push_back({EntityId{i},1,Origin::known,i+5,0,{20,20,20}});
        check(Engine::activate_development(*core,dev_profiles,dev_rows)==TimelineStatus::completed);
    }
    check(core->advance(1,{}).status==TimelineStatus::completed);
    auto cap=full();cap[Dim::agenda]=cfg.entry_bytes;cap[Dim::origin_bytes]=32*MiB;cap[Dim::custody]=16*MiB;cap[Dim::typed_bytes]=64*MiB;cap[Dim::root]=cfg.limits.max_bytes;cap[Dim::generation]=128*MiB;
    Vector used;used[Dim::agenda]=core->usage().agenda_charge-(count+2*U(photo_test))*273;
    dm::Bytes checkpoint;const auto cert=Engine::checkpoint(*core,checkpoint);check(bool(cert));
    auto rebuild=[&]{
        auto other=std::make_unique<Campaign>();
        check(Engine::restore_bonds(*other,checkpoint,settings,cert)==CampaignArchiveStatus::success);
        return other;
    };
    auto registry=std::make_shared<Registry>();registry->observe=writers;
    if(probe==Probe::away_due||probe==Probe::away_short)
        cap[Dim::work]=probe==Probe::away_due?256:255;
    if(probe>=Probe::care_expiry){
        cap[Dim::semantic]=probe==Probe::care_low?8:9;
        cap[Dim::work]=probe==Probe::care_work?25:26;
    }
    if(probe==Probe::fan_short)cap[Dim::semantic]=2;
    if(probe==Probe::fan_work)cap[Dim::work]=8;
    if(probe==Probe::fan){cap[Dim::semantic]=3;cap[Dim::work]=9;}
    auto stage=Stage::open(std::move(core),authority,settings,rows,cap,used,64,registry,initial_segments,initial_legacy);
    if(probe==Probe::rng1||probe==Probe::rng2){check(!stage);return;}
    check(bool(stage));
    if(seed_flags){
        if(!checkpoint_mode.empty()){
            // Independently restore the certified initial Core and derive the full
            // trusted profile from the fixture's original context, not the DMP.
            auto independent=Stage::open(rebuild(),authority,settings,rows,cap,used,64,registry,initial_segments,initial_legacy);
            check(bool(independent));
            Image(*stage).verify(*independent,false);
            if(checkpoint_mode=="checkpoint-pages"){
                checkpoint_cases::pages(*stage,{settings,authority,cert,registry,cap},*independent);
                return;
            }
            std::unique_ptr<Stage> altered_limit,altered_used;
            if((c.flags&4)&&checkpoint_mode=="checkpoint-write"){
                auto wrong_cap=cap;
                wrong_cap[Dim::processes]=stage->budget().limit()[Dim::processes]-1;
                altered_limit=Stage::open(rebuild(),authority,settings,rows,wrong_cap,used,64,registry,initial_segments,initial_legacy);
                auto wrong_used=used;
                wrong_used[Dim::processes]=1;
                altered_used=Stage::open(rebuild(),authority,settings,rows,cap,wrong_used,64,registry,initial_segments,initial_legacy);
            }
            checkpoint_cases::run(*stage,{settings,authority,cert,registry,cap},*registry,
                                  checkpoint_mode=="checkpoint-write",*independent,altered_limit.get(),altered_used.get());
            return;
        }
        if(writers){
            auto original=rebuild();
            for(unsigned n=0;n<2;++n){
                std::string hex;check(bool(std::cin>>hex)&&hex.size()<128*1024&&hex.size()%2==0);
                const auto bytes=unhex(hex);
                check(Engine::restore_bonds(*original,bytes,settings,cert)!=CampaignArchiveStatus::success);
                dm::Bytes retained;
                check(Engine::checkpoint(*original,retained)&&retained==checkpoint);
            }
            return;
        }
        auto hex=[](const auto& data){
            constexpr char digits[]="0123456789abcdef";
            std::cout<<" ";
            for(const auto b:data)std::cout<<digits[b>>4]<<digits[b&15];
        };
        check(!production_ready(c.flags)&&stage->last()==0&&stage->processes().events.empty());
        const auto* balance=stage->balance().counts(0);
        check(balance->i==2&&balance->l==(legacy_test?8U:0U)&&balance->reserved_d==balance->i+balance->l);
        std::cout<<"SEED "<<seed_flags<<" "<<stage->revision()<<" "<<rows.size();
        const auto catalog=encode(c);check(bool(catalog));
        hex(*catalog);hex(authority->manifest());hex(branch.bytes);hex(authority->digest());hex(checkpoint);
        seed_witness(*stage,rows.size(),cfg.reserved_streams);
        std::cout<<"\n";
        // Observe the actual Core direct-origin list before/after each H1 leg.
        const auto direct=[&]{
            const auto& live=ProcessProbe::root(*stage).direct_origins;
            check(ProcessProbe::sealed_direct(*stage)==live);
            return live;
        };
        const auto emit=[&](const auto& ids){
            std::cout<<" "<<ids.size();
            for(auto id:ids)std::cout<<","<<id;
        };
        std::vector<U> expected;
        check(direct()==expected);
        std::cout<<"DIRECT "<<seed_flags;emit(direct());
        for(U person:{2,3}){
            AgendaRequest r;r.key={stage->now(),AgendaClass::autonomous,stage->last()+1};r.actor=EntityId{1};
            r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{person},EntityId{1},{},"stock","stock",1};
            check(stage->fatal_source(r)&&stage->ack(r));
            expected.push_back(r.key.id);check(direct()==expected);
            emit(direct());
            check(stage->fatal_control(person)&&stage->ack(r)&&stage->last()==r.key.id+1&&direct()==expected);
            emit(direct());
        }
        check(stage->balance().member(2)->life==3&&stage->balance().member(3)->life==3);
        std::cout<<" "<<stage->last()<<"\n";
        return;
    }
    if(writers&&cycle==15){
        auto reset=[&]{return Stage::open(rebuild(),authority,settings,rows,cap,used,64,registry,initial_segments,initial_legacy);};
        cross_writer(reset,key_of(initial_segments[0]),*registry,authority->digest());return;
    }
    if(writers&&cycle==3){
        auto reset=[&]{return Stage::open(rebuild(),authority,settings,rows,cap,used,64,registry);};
        alternate_starts(reset,*registry,authority->digest());
    }
    if(writers&&cycle==1){
        const auto cmd=ProcessCommand{ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,3}},1}};
        check(permits(c,12,1,7,97,16,1,10,false,false));
        auto without=c;
        without.writes[2].mask&=~16U;
        check(!permits(without,12,1,7,97,16,1,10,false,false));
        auto denied=std::make_shared<ClosedAuthority>(without,branch,1,keys,state,pack,vital,dev_profiles,rates,
            Hash{},gates,initial_segments,initial_legacy,std::vector<CohortTransition>{},rows);
        auto conf=settings;conf.manifest=denied->manifest();
        auto isolated=std::make_unique<Campaign>();std::shared_ptr<const b::Seal> closed;
        check(Engine::activate(*isolated,prefix,conf,{},denied,1,closed,&vital)==CampaignArchiveStatus::success);
        check(isolated->advance(1,{}).status==TimelineStatus::completed);
        auto candidate=Stage::open(std::move(isolated),denied,conf,rows,cap,used,64,registry);
        check(bool(candidate));const Image frozen(*candidate);
        registry->approve(*candidate,cmd,denied->digest());
        check(!candidate->process(cmd));frozen.verify(*candidate);
        registry->receipts.clear();registry->process_grants.clear();
        std::cout<<"W14 no standing cancellation grant, no proposal PASS\n";
    }
    if(writers&&cycle==2){
        auto reset=[&](Vector bounds){return Stage::open(rebuild(),authority,settings,rows,bounds,used,64,registry);};
        auto extra=reset(cap);check(bool(extra));
        writer_cases(*extra,*registry,authority->digest(),reset);
        registry->receipts.clear();registry->process_grants.clear();registry->moves.clear();
    }
    if(cohort_test){
        auto reset=[&](Vector limit){return Stage::open(rebuild(),authority,settings,rows,limit,used,64,registry,initial_segments,initial_legacy);};
        auto issue=[&](Stage& s,const ProcessCommand& q){registry->approve(s,q,authority->digest());return s.process(q);};
        auto act=[&](Stage& s,const CohortCommand& q){
            registry->approve(s,q,authority->digest());
            if(!trace_cuts || &s!=stage.get())return s.cohort(q);
            const auto previous=s.last(),prefix=U(ProcessProbe::root(s).timeline.terminal_count());
            auto receipt=s.cohort(q);
            if(receipt){
                dm::test::observe_cut(ProcessProbe::root(s).timeline,q,*receipt,c.flags,cycle,previous,prefix);
                const Image after(s);
                check(s.cohort(q)==receipt);
                after.verify(s);
            }else check(s.last()==previous&&ProcessProbe::root(s).timeline.terminal_count()==prefix);
            return receipt;
        };
        if(photo_test){
            const auto links=std::vector<PopulationMembership>(world.population_memberships().begin(),world.population_memberships().end());
            check(links.size()==2&&stage->balance().member(preissued)->unit==1&&stage->balance().member(preissued+1)->unit==0);
            auto altered=rows;altered[preissued-1].unit=0;
            check(!Stage::open(rebuild(),authority,settings,altered,cap,used,64,registry,initial_segments,initial_legacy));
            auto swapped=links;std::swap(swapped[0].population,swapped[1].population);
            check(!authority->matches_population(initial_segments,initial_legacy,rows,swapped));
            auto other_binding=std::make_shared<ClosedAuthority>(c,branch,1,keys,state,pack,vital,dev_profiles,rates,
                Hash{},gates,initial_segments,initial_legacy,std::vector<CohortTransition>{{2,1,1,2}},rows,swapped);
            check(other_binding->digest()!=authority->digest());
            // Authentic alternate Core root, same IDs and counts but
            // different historical memberships, with original authority.
            auto altered_snapshot=Persistence::capture(world,rng);
            altered_snapshot.population_memberships=swapped;
            Campaign alternate;check(alternate.create(altered_snapshot,cfg,profile,policy,branch)==CampaignArchiveStatus::success);
            auto alternate_prefix=alternate.serialize_once();
            if(integrated){
                Campaign legacy,adapted;Migration report{};
                check(legacy.enable_initiative(alternate_prefix,profile,policy,fixture_initiatives,branch,report,cfg.limits)==CampaignArchiveStatus::success);
                check(adapted.enable_adaptation(legacy.serialize_once(),profile,policy,fixture_initiatives,branch,authority->manifest(),report,cfg.limits)==CampaignArchiveStatus::success);
                alternate_prefix=adapted.serialize_once();
            }
            auto wrong_core=std::make_unique<Campaign>();std::shared_ptr<const b::Seal> wrong_seal;
            check(Engine::activate(*wrong_core,alternate_prefix,settings,{},authority,1,wrong_seal,&vital)==CampaignArchiveStatus::success);
            if(dev_mode){
                using namespace corerpg::psych::detail::development;
                std::vector<Admission> dev_rows;
                for(U i:{2U,3U})dev_rows.push_back({EntityId{i},1,Origin::known,i+5,0,{i==3?21:20,20,20}});
                for(U i:{preissued,preissued+1})dev_rows.push_back({EntityId{i},1,Origin::known,i+5,0,{20,20,20}});
                check(Engine::activate_development(*wrong_core,dev_profiles,dev_rows)==TimelineStatus::completed);
            }
            check(wrong_core->advance(1,{}).status==TimelineStatus::completed);
            check(!Stage::open(std::move(wrong_core),authority,settings,rows,cap,used,64,registry,initial_segments,initial_legacy));
            check(stage->balance().counts(0)->i==3&&stage->balance().counts(0)->l==27);
            check(relocate(*stage,preissued,2)&&relocate(*stage,preissued+1,1));
            const auto before=stage->balance().counts(0)->d;
            AgendaRequest death;death.key={stage->now(),AgendaClass::autonomous,stage->last()+1};death.actor=EntityId{1};
            death.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{preissued},EntityId{1},{},"stock","stock",1};
            check(stage->fatal_source(death)&&stage->fatal_control(preissued)&&stage->ack(death));
            check(stage->balance().counts(0)->d==before+1&&stage->balance().counts(2)->d==1);
            check(ProcessProbe::root(*stage).world.population_origin(EntityId{preissued})==EntityId{4});
            // Independently bound combined physical + semantic vertex.
            const U maximum=dev_mode?7:12;
            auto batch=CohortCommand{CohortVerb::materialize,key_of(initial_segments[0]),12,1,7,97,201,maximum,2,0};
            auto trial=reset(cap);check(bool(trial));
            auto too_many=batch;too_many.quantity=maximum+1;too_many.serial=202;
            Image untouched(*trial);check(!act(*trial,too_many));untouched.verify(*trial);
            if(membership_cap&&membership_cap<maximum+2){
                check(!act(*trial,batch));untouched.verify(*trial);
                --batch.quantity;batch.serial=203;check(bool(act(*trial,batch)));
            }else{
                const auto base_bytes=ProcessProbe::root(*trial).state().save_base_bytes;
                auto receipt=act(*trial,batch);check(receipt&&receipt->created.size()==maximum);
                check(ProcessProbe::root(*trial).state().save_base_bytes==base_bytes+16*maximum);
                check(ProcessProbe::root(*trial).world.population_memberships().size()==maximum+2);
                check(trial->cohort(batch)==receipt);
                if(!membership_cap){
                    auto exact=sequential(trial->budget().used(),trial->budget().held()).value();
                    for(auto dim:{Dim::physical,Dim::semantic,Dim::participants,Dim::work,Dim::candidates})
                        exact[dim]=std::max(exact[dim],receipt->charged[dim]);
                    unsigned checked=0;
                    for(auto dim:{Dim::physical,Dim::semantic,Dim::participants,Dim::work,Dim::candidates,
                                  Dim::ids,Dim::terminal,Dim::revisions,Dim::anchors,Dim::typed_bytes,Dim::entities,Dim::members}){
                        if(!exact[dim])continue;
                        auto limit=cap;limit[dim]=exact[dim];
                        auto edge=reset(limit);check(edge&&bool(act(*edge,batch)));
                        --limit[dim];edge=reset(limit);check(bool(edge));
                        const Image image(*edge);check(!act(*edge,batch));image.verify(*edge);++checked;
                    }
                    std::cout<<"P03.5 REV02 H03 independent materialization vertices "<<checked<<" PASS\n";
                }
                if(membership_cap){
                    auto extra=batch;extra.quantity=1;extra.serial=204;
                    Image filled(*trial);check(!act(*trial,extra));filled.verify(*trial);
                }
            }
            std::cout<<"P03.5 REV02 H01/H03 photo + batch "<<(integrated?"integrated":"independent")<<
                (dev_mode?" DEV":" no-DEV")<<" membership cap="<<membership_cap<<" PASS\n";
            return;
        }
        if(cycle==25){
            auto pending=ProcessCommand{ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,3}},401}};
            const auto planned=issue(*stage,pending);check(planned&&stage->processes().total_pending==2);
            const auto before=stage->balance().counts(0);check(before->i+before->l==10);
            auto another=pending;another.intent.serial=402;
            const Image full_population(*stage);check(!issue(*stage,another));full_population.verify(*stage);
            CohortCommand material{CohortVerb::materialize,key_of(initial_segments[0]),12,1,7,97,403,4,2,0};
            check(!act(*stage,material));full_population.verify(*stage);
            --material.quantity;material.serial=404;auto made=act(*stage,material);
            check(made&&made->created.size()==3&&stage->balance().counts(1)->i==5&&stage->processes().total_pending==2);
            pending.verb=ProcessVerb::start;pending.intent.serial=405;pending.attempt=planned->event;
            auto born=issue(*stage,pending);check(born&&born->created.size()==2&&stage->balance().counts(1)->i==7&&
                stage->balance().counts(0)->i+stage->balance().counts(0)->l==12&&stage->processes().total_pending==0);
            std::cout<<"P03.5 REV02 H03 local/global pending identified "<<(integrated?"integrated":"independent")<<" PASS\n";
            return;
        }
        if(gestated_test){
            auto run=[&](Stage& s,bool split,bool loss){
                registry->cohort_reads.clear();registry->cohort_grants.clear();
                registry->receipts.clear();registry->process_grants.clear();
                auto q=ProcessCommand{ProcessVerb::propose,{10,1,13,2,7,97,
                    {{1,0,3},{2,0,0,key_of(initial_segments[0]),2}},301}};
                auto first=issue(s,q);check(bool(first));
                auto other=q;other.intent.serial=302;other.intent.roles.back().segment=key_of(initial_segments[1]);
                auto second=issue(s,other);check(bool(second));
                check(s.processes().segment_reserved.size()==2&&s.processes().total_pending==4);
                auto cancel=other;cancel.verb=ProcessVerb::cancel;cancel.intent.serial=303;cancel.attempt=second->event;
                check(bool(issue(s,cancel))&&s.processes().segment_reserved.size()==1&&s.processes().total_pending==2);
                // Between proposal and start, only the unheld part of the role segment.
                auto mat=CohortCommand{CohortVerb::materialize,key_of(initial_segments[0]),12,1,7,97,304,4,2,0};
                const Image pre(s);check(!act(s,mat));pre.verify(s);
                mat.quantity=3;mat.serial=305;auto free=act(s,mat);check(free&&free->created.size()==3);
                check(s.processes().segment_reserved.at(mat.segment)==2&&s.balance().segment(mat.segment)->quantity==2);
                q.verb=ProcessVerb::start;q.intent.serial=306;q.attempt=first->event;q.rate=1;
                auto started=issue(s,q);check(started&&s.process_row(started->process)->phase==ProcessPhase::running);
                auto free_other=mat;free_other.segment=key_of(initial_segments[1]);free_other.quantity=1;free_other.serial=307;
                auto issued=act(s,free_other);check(issued&&issued->created.size()==1);
                const U process=started->process;
                if(loss){
                    check(s.advance_process(3));
                    AgendaRequest fatal;fatal.key={s.now(),AgendaClass::autonomous,s.last()+1};fatal.actor=EntityId{1};
                    fatal.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{2},EntityId{1},{},"stock","stock",1};
                    check(s.fatal_source(fatal)&&s.fatal_control(2)&&s.ack(fatal));
                    check(s.balance().member(2)->life==3&&s.balance().counts(0)->d==1);
                    const auto& p=*s.process_row(process);
                    if(cycle==23)check(p.phase==ProcessPhase::resolved_alive&&p.count==2);
                    else if(cycle==24)check(p.phase==ProcessPhase::running&&p.continued);
                    else check(p.phase==ProcessPhase::resolved_none&&p.count==0);
                }
                if(split)check(s.advance_process(5)&&s.advance_process(6));
                check(s.advance_process(8));
                const auto p=*s.process_row(process);
                check(p.phase!=ProcessPhase::running&&s.processes().segment_reserved.empty()&&s.processes().total_pending==0);
                const auto end=p.count?s.processes().cohorts.at(p.terminal):s.processes().aggregate_nonbirths.at(p.terminal);
                check(end.key.id==p.terminal&&end.prefix+1==end.ordinal&&end.previous_id+1==p.terminal&&
                      end.frontier&&*end.frontier<end.key&&end.terms.roles==q.intent.roles&&
                      end.quantity==p.count&&end.pending_after==0&&end.reserved_after==Vector{});
                if(loss&&cycle==24)check(s.processes().aggregate_nonbirths.size()==1&&
                    s.processes().aggregate_nonbirths.begin()->second.generation_after==2);
                check(relocate(s,free->created.front(),2)&&relocate(s,free->created.front(),0));
                if(p.count){
                    auto born=mat;born.segment=key_of(end.segment);born.serial=308;born.quantity=1;
                    auto receipt=act(s,born);check(receipt&&receipt->ordinal>s.processes().movements.rbegin()->first);
                    const Image observation(s);check(s.cohort(born)==receipt);registry->visible=false;
                    check(!s.cohort(born));registry->visible=true;observation.verify(s);
                }
                // Compare exact protected historical query and observation.
                const Image read(s);
                check(s.process(q)==started&&s.cohort(free_other)==issued);
                registry->visible=false;check(!s.process(q)&&!s.cohort(free_other));registry->visible=true;read.verify(s);
            };
            for(bool loss:{false,true}){
                auto continuous=reset(cap),split=reset(cap);check(continuous&&split);
                run(*continuous,false,loss);run(*split,true,loss);Image(*continuous).verify(*split,false);
                std::cout<<"P03.5 REV02 H02/H03 gestated "<<(integrated?"integrated":"independent")<<
                    " cycle="<<cycle<<" loss="<<loss<<" split oracle PASS\n";
            }
            return;
        }
        const U base=legacy_test?8:0,initial_id=ProcessProbe::root(*stage).world.entity_count();
        auto attach=[&](ProcessCommand& q){
            if(legacy_test)q.intent.roles.push_back({2,0,0,key_of(initial_segments[0]),2});
        };
        auto counts=[&](Stage& s,U l,U i,U births,U deaths,U entries,U exits){
            const auto x=*s.balance().counts(0);
            check(x.v0==base+2&&x.l==l&&x.i==i&&x.b==births&&x.d==deaths&&x.e==entries&&x.s==exits&&x.reserved_d==l+i);
            check(s.budget().used()[Dim::latent]==l&&s.budget().used()[Dim::identified]==i&&s.budget().used()[Dim::living]==l+i&&
                s.budget().held()[Dim::deaths]==l+i);
        };
        counts(*stage,base,2,0,0,0,0);
        if(reproductive_off){
            const auto key=key_of(initial_segments[0]);
            CohortCommand q{CohortVerb::materialize,key,12,1,7,97,100,2,2,0};
            auto issued=act(*stage,q);check(issued&&issued->created.size()==2);
            counts(*stage,6,4,0,0,0,0);
            check(ProcessProbe::root(*stage).world.population_of(EntityId{4})->latent==7);
            CohortCommand shift{CohortVerb::shift,key,12,1,7,97,101,1,0,2};
            auto shifted=act(*stage,shift);check(shifted&&shifted->shifted&&shifted->shifted->quantity==1);
            CohortCommand death{CohortVerb::death,key_of(*shifted->shifted),12,1,7,97,102,1,0,0};
            check(bool(act(*stage,death)));counts(*stage,5,4,0,1,0,0);
            ProcessCommand forbidden{ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,3}},1}};
            check(!issue(*stage,forbidden)&&!production_ready(c.flags));
            std::cout<<"P03.5 "<<(integrated?"integrated":"independent")<<(individual?" M":dev_mode?" A+DEV":" A")<<" reproduction OFF legacy PASS\n";
            return;
        }
        ProcessCommand q{ProcessVerb::propose,{individual?11U:10U,1,13,2,7,97,{{1,0,3}},1}};
        attach(q);
        if(legacy_test){
            auto bad=q;bad.intent.roles.back().quantity=6;
            check(!issue(*stage,bad));
            // An overlapping reservation cannot count the same latent twice.
            // The grant is supplied for the correct serial only after this failure.
            registry->receipts.clear();
        }
        check(bool(issue(*stage,q)));
        if(legacy_test){
            check(stage->processes().segment_reserved.at(key_of(initial_segments[0]))==2);
            auto another=q;another.intent.serial=91;another.intent.roles.back().quantity=4;
            const Image prior(*stage);check(!issue(*stage,another));prior.verify(*stage);
        }
        q.verb=ProcessVerb::start;q.intent.serial=2;q.attempt=1;
        const auto proposed=stage->budget().held();
        if(legacy_test){
            CohortCommand pending{CohortVerb::death,key_of(initial_segments[0]),12,1,7,97,100,4,0,0};
            const Image image(*stage);check(!act(*stage,pending));image.verify(*stage);
        }
        auto start=issue(*stage,q);check(start&&start->created.empty()&&stage->last()==2&&stage->process(q)==start);
        counts(*stage,base+2,2,2,0,0,0);
        check(ProcessProbe::root(*stage).world.entity_count()==initial_id&&stage->processes().total_pending==0&&stage->processes().segment_reserved.empty()&&
              stage->processes().cohorts.at(2).segment.quantity==2&&stage->processes().attempts.at(1).held==Vector{});
        const auto& witness=stage->processes().cohorts.at(2);
        check(witness.prefix==1&&witness.previous_id==1&&witness.ordinal==2&&witness.key.id==2&&
              witness.frontier&&witness.frontier->id==1);
        check(witness.terms.roles==q.intent.roles&&witness.terms.serial==1&&witness.quantity==2&&
              witness.pending_before==2&&witness.pending_after==0&&witness.death_right[Dim::deaths]==2&&
              witness.revision_before==witness.revision_after&&witness.reserved_before[Dim::births]==2);
        const auto cohort=key_of(witness.segment);
        auto material=CohortCommand{CohortVerb::materialize,cohort,12,1,7,97,101,1,2,0};
        const Image before(*stage);
        check(!stage->cohort(material));before.verify(*stage);
        auto wrong=material;wrong.segment.ordinal=1;check(!act(*stage,wrong));before.verify(*stage);
        wrong=material;wrong.quantity=3;check(!act(*stage,wrong));before.verify(*stage);
        wrong=material;wrong.type=1;check(!act(*stage,wrong));before.verify(*stage);
        wrong=material;wrong.authority=8;check(!act(*stage,wrong));before.verify(*stage);
        registry->cohort_reads.clear();
        // Inject a late account collision *after* candidate typed enrollment;
        // the live root, RNG, segment, reservation and identity stay intact.
        const auto stock=stage->stock();check(ProcessProbe::collision(*stage,initial_id+1));
        const Image fault(*stage);
        check(!act(*stage,material));fault.verify(*stage);
        auto restore_stock=stock;ProcessProbe::restore(*stage,restore_stock);
        auto got=act(*stage,material);check(got&&got->created==std::vector<U>{initial_id+1});
        check(stage->cohort(material)==got&&got->identities.front().profile==U(dev_mode));
        auto conflict=material;conflict.quantity=2;check(!act(*stage,conflict));
        registry->visible=false;check(!stage->cohort(material));registry->visible=true;
        counts(*stage,base+1,3,2,0,0,0);
        check(!ProcessProbe::root(*stage).world.population_origin(EntityId{initial_id+1}));
        if(dev_mode){
            const auto& row=ProcessProbe::root(*stage).development_state->rows.at(EntityId{initial_id+1});
            check(row.origin==corerpg::psych::detail::development::Origin::unknown&&row.source==0&&row.slots[0]==UINT32_MAX);
        }
        // Move and actual H1 affect an identified resident, never the
        // remaining cohort or its historical origin.
        check(relocate(*stage,initial_id+1,2));counts(*stage,base+1,3,2,0,0,0);
        check(relocate(*stage,initial_id+1,0));counts(*stage,base+1,2,2,0,0,1);
        check(relocate(*stage,initial_id+1,1));counts(*stage,base+1,3,2,0,1,1);
        const Image same_unit(*stage);check(!relocate(*stage,initial_id+1,1));same_unit.verify(*stage);
        const auto& moves=stage->processes().movements;
        check(moves.size()==3&&moves.begin()->first==got->ordinal+1&&moves.rbegin()->first==got->ordinal+3);
        check(moves.begin()->second.from==1&&moves.begin()->second.to==2&&
              moves.begin()->second.global_before==moves.begin()->second.global_after&&
              moves.rbegin()->second.global_after.e==1&&moves.rbegin()->second.global_before.i==2);
        for(const auto& [ordinal,move]:moves)check(ordinal==move.ordinal&&move.prefix==got->prefix+1&&
            move.frontier&&move.frontier->id==got->event&&move.revision==got->after);
        AgendaRequest fatal;fatal.key={stage->now(),AgendaClass::autonomous,stage->last()+1};fatal.actor=EntityId{1};
        fatal.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{initial_id+1},EntityId{1},{},"stock","stock",1};
        check(stage->fatal_source(fatal)&&stage->fatal_control(initial_id+1)&&stage->ack(fatal));counts(*stage,base+1,2,2,1,1,1);
        CohortCommand shift{CohortVerb::shift,cohort,12,1,7,97,102,1,0,2};
        auto shifted=act(*stage,shift);check(shifted&&shifted->shifted&&shifted->shifted->origin==cohort.origin&&
            shifted->shifted->ordinal==1&&shifted->after_segment.quantity==0&&stage->cohort(shift)==shifted);
        counts(*stage,base+1,2,2,1,1,1);
        CohortCommand death{CohortVerb::death,key_of(*shifted->shifted),12,1,7,97,103,1,0,0};
        auto died=act(*stage,death);check(died&&died->after_segment.quantity==0&&stage->cohort(death)==died);
        counts(*stage,base,2,2,2,1,1);
        check(!act(*stage,CohortCommand{CohortVerb::death,cohort,12,1,7,97,104,1,0,0}));
        if(legacy_test){
            const auto legacy=key_of(initial_segments[0]);auto request=material;
            request.segment=legacy;request.serial=105;request.quantity=2;
            auto issued=act(*stage,request);check(issued&&issued->created.size()==2);
            counts(*stage,base-2,4,2,2,1,1);
            const auto& w=ProcessProbe::root(*stage).world;
            check(w.population_of(EntityId{4})->total==9&&w.population_of(EntityId{4})->latent==7&&
                w.population_memberships().size()==2&&stage->balance().segment(key_of(initial_segments[1]))->quantity==3);
            for(auto id:issued->created)check(w.population_origin(EntityId{id})==EntityId{4});
            auto loss=death;loss.segment=legacy;loss.serial=106;loss.quantity=3;
            auto removed=act(*stage,loss);check(removed&&removed->after_segment.quantity==0&&ProcessProbe::root(*stage).world.population_of(EntityId{4})->latent==7);
            counts(*stage,base-5,4,2,5,1,1);
            check(stage->balance().legacy().at(4).excluded==4);
        }
        if(individual){
            const U n=stage->balance().counts(0)->i,l=stage->balance().counts(0)->l,d=stage->balance().counts(0)->d;
            q={ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,3}},31}};
            auto p=issue(*stage,q);check(bool(p));q.verb=ProcessVerb::start;q.intent.serial=32;q.attempt=p->event;
            auto born=issue(*stage,q);check(born&&born->created.size()==2);
            counts(*stage,l,n+2,4,d,1,1);
            const auto& cut=stage->processes().births.at(born->event);
            check(cut.siblings[0].parents[0].person==3);
        }
        // Discarded candidate under every deficient persistent dimension.
        auto fresh=reset(cap);check(bool(fresh));q={ProcessVerb::propose,{individual?11U:10U,1,13,2,7,97,{{1,0,3}},1}};attach(q);
        check(bool(issue(*fresh,q)));q.verb=ProcessVerb::start;q.intent.serial=2;q.attempt=1;
        check(bool(issue(*fresh,q)));
        registry->cohort_reads.clear();
        auto exact_receipt=act(*fresh,material);check(bool(exact_receipt));
        auto exact=sequential(fresh->budget().used(),fresh->budget().held()).value();
        for(auto dim:{Dim::physical,Dim::semantic,Dim::participants,Dim::work,Dim::candidates})
            exact[dim]=std::max(exact[dim],exact_receipt->charged[dim]);
        unsigned rejected=0;
        for(auto dim:{Dim::agenda,Dim::origin_bytes,Dim::entities,Dim::members,Dim::typed_bytes,Dim::root,Dim::journal,Dim::dedup,Dim::credit,Dim::identified,Dim::ids,Dim::terminal,Dim::revisions,Dim::anchors}){
            if(!exact[dim])continue;
            auto p=q;p.verb=ProcessVerb::propose;p.intent.serial=1;p.attempt=0;
            auto boundary=cap;boundary[dim]=exact[dim];
            auto trial=reset(boundary);
            // Prior reservation may dominate final occupancy. Find the
            // actual pre-materialization peak for this independent axis.
            if(!trial||!issue(*trial,p)||!issue(*trial,q)){
                auto probe=reset(cap);check(bool(probe)&&bool(issue(*probe,p)));
                boundary[dim]=std::max(boundary[dim],(*sequential(probe->budget().used(),probe->budget().held()))[dim]);
                check(bool(issue(*probe,q)));
                trial=reset(boundary);check(bool(trial)&&bool(issue(*trial,p))&&bool(issue(*trial,q)));
            }
            registry->cohort_reads.clear();check(bool(act(*trial,material)));
            --boundary[dim];
            trial=reset(boundary);if(!trial){++rejected;continue;}
            if(!issue(*trial,p)||!issue(*trial,q)){++rejected;continue;}
            const Image image(*trial);registry->cohort_reads.clear();
            check(!act(*trial,material));image.verify(*trial);++rejected;
        }
        if(legacy_test){
            // A simultaneous operation may use only the free portion of a
            // segment. The held portion and future birth remain funded.
            auto live=reset(cap);check(bool(live));
            auto p=q;p.verb=ProcessVerb::propose;p.intent.serial=1;p.attempt=0;
            check(bool(issue(*live,p)));
            auto free=material;free.segment=key_of(initial_segments[0]);free.serial=120;free.quantity=3;
            registry->cohort_reads.clear();auto admission=act(*live,free);
            check(admission&&admission->created.size()==3&&live->processes().segment_reserved.at(free.segment)==2);
            const auto started=issue(*live,q);check(started&&live->processes().segment_reserved.empty()&&
                live->balance().segment(free.segment)->quantity==2);
        }
        // Saturate all persistent dimensions while the new H1 guarantee
        // is held. The materialized individual must still exit authentically.
        ProcessProbe::saturate(*fresh,fresh->budget().limit());
        const auto paid=fresh->budget().held()[Dim::deaths];
        AgendaRequest exit;exit.key={fresh->now(),AgendaClass::autonomous,fresh->last()+1};exit.actor=EntityId{1};
        exit.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{exact_receipt->created.front()},EntityId{1},{},"stock","stock",1};
        check(fresh->fatal_source(exit)&&fresh->fatal_control(exact_receipt->created.front())&&fresh->ack(exit)&&
            fresh->budget().held()[Dim::deaths]+1==paid);
        std::cout<<"P03.5 "<<(integrated?"integrated":"independent")<<(individual?" M":dev_mode?" A+DEV":" A")<<(legacy_test?" legacy":" new")
            <<" exact ancestry / segments / H1 / rollback ("<<rejected<<" boundaries) PASS\n";
        (void)proposed;return;
    }
    if(test==BirthTest::scale){
        const auto issue=[&](const ProcessCommand& q){
            registry->approve(*stage,q,authority->digest());return stage->process(q);
        };
        ProcessCommand q{ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,3}},1}};
        check(bool(issue(q)));q.verb=ProcessVerb::start;q.intent.serial=2;q.attempt=1;
        const auto receipt=issue(q);
        check(receipt&&receipt->created==std::vector<U>{10002,10003}&&stage->process(q)==receipt);
        const auto& r=ProcessProbe::root(*stage);
        check(r.development_state->rows.size()==10002&&r.development_state->unclocked==10002&&
              r.development_state->deadlines.size()==30006&&stage->balance().counts(0)->i==10002&&
              stage->balance().counts(0)->b==2&&stage->balance().counts(0)->reserved_d==10002&&
              stage->stock().reserved_credit({1,"stock","unit"})==10002);
        const auto total=sequential(stage->budget().used(),stage->budget().held()).value();
        std::cout<<"10000+2 real rows=10002 deadlines=30006 agenda="<<total[Dim::agenda]
                 <<" root="<<total[Dim::root]<<" OR="<<total[Dim::origin_bytes]<<"\n";
        check(total[Dim::agenda]==30006*136+10002*(273+93)+2*(1024+90));
        for(U id:receipt->created){
            AgendaRequest req;req.key={stage->now(),AgendaClass::autonomous,stage->last()+1};req.actor=EntityId{1};
            req.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{id},EntityId{1},{},"stock","stock",1};
            check(stage->fatal_source(req)&&stage->fatal_control(id)&&stage->ack(req));
        }
        check(stage->balance().counts(0)->i==10000&&stage->balance().counts(0)->d==2);
        std::cout<<"P03.4 10000+2 H1 x2 PASS\n";return;
    }
    if(test!=BirthTest::none){
        auto reset=[&](Vector limit){return Stage::open(rebuild(),authority,settings,rows,limit,used,64,registry);};
        births(test,*stage,*registry,authority->digest(),reset,cycle==6);
        return;
    }
    if(probe!=Probe::baseline){
        auto reset=[&](Vector limit){return Stage::open(rebuild(),authority,settings,rows,limit,used,64,registry);};
        revision_cases(probe,*stage,*registry,authority->digest(),reset);
        if(writers)writer_witness(*stage,*registry,15);
        return;
    }
    if(cycle){
        auto grant=[&](const ProcessCommand& cmd){registry->approve(*stage,cmd,authority->digest());};
        auto cmd=ProcessCommand{ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,(cycle>=7&&cycle<=9)?2U:3U}},1}};
        const auto initial=stage->core_digest();const auto baseline_held=stage->budget().held();
        const auto proposal_command=cmd;
        check(!stage->process(cmd)&&stage->core_digest()==initial);
        grant(cmd);auto proposal=stage->process(cmd);check(bool(proposal)&&proposal->event==1&&stage->last()==1);
        check(stage->process(cmd)==proposal&&stage->last()==1);
        auto conflict=cmd;conflict.intent.roles[0].person=(cycle>=7&&cycle<=9)?3:2;grant(conflict);check(!stage->process(conflict)&&stage->last()==1);
        cmd.verb=ProcessVerb::start;cmd.attempt=proposal->event;cmd.intent.serial=2;cmd.rate=(cycle==1||cycle==5||cycle==10)?0:cycle==11?3:1;
        const auto before=stage->core_digest();check(!stage->process(cmd)&&stage->core_digest()==before);
        grant(cmd);auto start=stage->process(cmd);check(bool(start)&&start->process==2&&stage->last()==2);
        const auto start_command=cmd;
        const auto id=start->process;
        const auto* p=stage->process_row(id);check(p&&p->generation==1&&stage->balance().counts(0)->b==(p->count));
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
                check(stage->advance_process(6));
                const Budget before_resolution=stage->budget();
                check(!before_resolution.reservation({8,1,0}));
                check(stage->advance_process(7)&&stage->process_row(id)->phase==ProcessPhase::resolved_alive);
                const auto& cut=stage->processes().cohorts.at(stage->process_row(id)->terminal);
                aggregate_before(cut,before_resolution);aggregate_after(cut,stage->budget());
            }else{
                if(cycle==9){grant(cmd);check(!stage->process(cmd)&&stage->core_digest()==before_care);}
                check(stage->advance_process(5));
                const Budget before_deadline=stage->budget();
                // Force settlement rejection without disturbing the live Timeline:
                // the candidate must not publish a cut or lose the shared owner.
                const Owner attempt_owner{2,1,13};
                const auto saved=ProcessProbe::fault(*stage,attempt_owner);
                const Image blocked(*stage);
                check(!stage->advance_process(6));blocked.verify(*stage);
                ProcessProbe::repair(*stage,attempt_owner,saved);
                check(stage->budget()==before_deadline);
                check(stage->advance_process(6)&&stage->process_row(id)->phase==ProcessPhase::resolved_none);
                p=stage->process_row(id);
                const auto& cut=stage->processes().aggregate_nonbirths.at(p->terminal);
                const auto* joint=before_deadline.reservation({8,1,0});
                check(joint&&(*joint)[Dim::work]==22&&(*joint)[Dim::semantic]==8);
                aggregate_before(cut,before_deadline);aggregate_after(cut,stage->budget());
                check(!stage->budget().reservation({8,1,0})&&stage->budget().held()==baseline_held);
                const auto immutable=cut;
                check(stage->advance_process(7)&&stage->processes().aggregate_nonbirths.at(immutable.key.id)==immutable);
                p=stage->process_row(id);check(p->trigger==3&&!p->care_completed&&!p->care_units&&stage->process_timeline().find(p->terminal)->request.key.due==6);
            }
            const Image sealed(*stage);
            check(stage->process(start_command)==start&&stage->process(proposal_command)==proposal);
            check(stage->advance_process(7));sealed.verify(*stage);
            // Same genuine fixture, no injected fault or intermediate advance
            // to the resolution/deadline. Compare every published value.
            auto continuous=Stage::open(rebuild(),authority,settings,rows,cap,used,64,registry);
            check(bool(continuous));
            auto issue=[&](const ProcessCommand& q){
                registry->approve(*continuous,q,authority->digest());return continuous->process(q);
            };
            check(issue(proposal_command)==proposal&&issue(start_command)==start&&continuous->advance_process(2));
            if(cycle==7)check(bool(issue(cmd)));
            if(cycle==9){const Image unchanged(*continuous);check(!issue(cmd));unchanged.verify(*continuous);}
            check(continuous->advance_process(7));sealed.verify(*continuous,false);
            std::cout<<"P03.5 REV03 H02-R1 care cycle "<<cycle<<" exact owners / retry / split PASS\n";
        }else if(cycle==10){
            check(p->phase==ProcessPhase::resolved_none&&p->terminal==id&&p->draws.size()==1&&p->count==0);
            check(stage->processes().total_pending==0&&stage->processes().cohorts.empty());
        }else if(cycle==11){
            check(p->due==13&&p->draws.empty()&&stage->advance_process(12));
            check(stage->process_row(id)->draws.empty()&&stage->advance_process(13));
            check(stage->process_row(id)->phase==ProcessPhase::resolved_none&&stage->process_row(id)->trigger==4);
        }else if(cycle==1||cycle==5){
            check(p->phase==ProcessPhase::resolved_alive&&p->terminal==id&&p->count>=1&&p->count<=2&&p->draws.size()==2);
            check(stage->process_timeline().snapshot().anchors.size()==(cycle==5?6U+3*p->count:0U)&&(cycle==5?stage->processes().births.contains(id):stage->processes().cohorts.contains(id)));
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
                    check(stage->processes().total_pending==0&&stage->processes().cohorts.empty());
                    check(!stage->process_timeline().snapshot().anchors[p->slot].definition.rule.enabled);
                }
            }
        }
        check(stage->balance().counts(0)->b==stage->process_row(id)->count&&!production_ready(c.flags));
        if(writers){trace_events(*stage,cycle);writer_witness(*stage,*registry,cycle);}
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
        grant(p);check(relocate(*stage,3,2));check(!decide(p).eligible);grant(p);check(!decide(p).eligible);
        check(relocate(*stage,3,1));check(!decide(p).eligible);grant(p);check(decide(p).eligible);
        r.key={stage->now(),AgendaClass::autonomous,1};std::get<AgendaTransfer>(r.payload).action_kind=703;
        check(stage->fatal_source(r));grant(p);check(!decide(p).eligible&&!relocate(*stage,3,2));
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
    stage=Stage::open(rebuild(),authority,settings,rows,*exact,used,64,registry);check(bool(stage));
    check(stage->budget().held()[Dim::agenda]==546);check(!relocate(*stage,2,2));
    auto moves=Stage::open(rebuild(),authority,settings,rows,cap,used,64,registry);
    check(moves&&relocate(*moves,2,2));
    check(relocate(*moves,2,0));check(relocate(*moves,2,2));check(moves->budget().used()[Dim::journal]==3);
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
namespace {
void run_residuals(){
    using enum Probe;
    auto run=[](Probe p,const char* label,int cycle,U n){
        std::cout<<"REV-03 "<<label<<std::flush;
        real_source(n,false,cycle,p);
        std::cout<<" PASS\n";
    };
    run(survivor,"H04-R1 surviving caregiver / material recovery / immutable roster / retry",7,2);
    run(biological,"H04-R1 t3 to t5 care / t6 biological threshold",7,2);
    run(dead_carer,"H04-R1 caregiver deceased",7,2);
    run(revoked,"H04-R1 current consent revoked",7,2);
    run(return_carer,"H04-R1 caregiver absent then returned",7,2);
    run(too_late,"H04-R1 insufficient time",7,2);
    run(foreign_due,"H03-R1 prepaid 64 plus independent due / failed drain and retry",2,4);
    run(foreign_expiry,"H03-R1 prepaid 64 plus independent expiry",2,4);
    run(away_due,"H03-R1 701 plus 63 losses and independent due",2,4);
    run(away_short,"H03-R1 701 work minus one / H1 still funded",2,4);
    run(return_due,"H03-R1 702 plus independent due",2,4);
    run(care_expiry,"H03-R1 care and independent expiry at 9/26",7,3);
    run(care_low,"H03-R1 care and expiry semantic minus one",7,3);
    run(care_work,"H03-R1 care and expiry work minus one",7,3);
}
void birth_revision(std::string_view focus={}){
    using enum BirthTest;
    for(auto [test,label]:{std::pair{boundary,"H01"}, {compound,"H02"}, {wake_dev,"H03-dev"},
            {wake_process,"H03-process"}, {dual,"dual"}, {empty_loss,"empty-loss"},
            {continued,"continued"}, {away_cross,"away-cross"}}){
        if(!focus.empty()&&focus!=label)continue;
        for(bool integrated:{false,true})for(bool mixed:{false,true}){
            std::cout<<"P03.4 REV-02 "<<label<<(integrated?" integrated":" independent")<<(mixed?" M":" I")<<std::flush;
            real_source(2,false,test==boundary||test==away_cross||test==wake_dev?5:6,Probe::baseline,integrated,mixed,test);
            std::cout<<" PASS\n";
        }
    }
}
void run_births(){
    using enum BirthTest;
    unsigned cases=0;
    auto run=[&](BirthTest test,int cycle,bool integrated,bool mixed_mode){
        static constexpr const char* labels[]={"none","single","twins","max4","over5","resolve-authority",
            "admit-authority","local-D","work","physical","horizon","H1-parent","maturity","two-parents",
            "freeze","no-live","time","scale","outside","parallel"};
        std::cout<<"P03.4 "<<++cases<<" "<<labels[int(test)]<<(cycle==5?" instant":" gestated")
                 <<(integrated?" integrated":" independent")<<(mixed_mode?" M":" I");
        real_source(2,false,cycle,Probe::baseline,integrated,mixed_mode,test);
        std::cout<<" PASS\n";
    };
    for(bool integrated:{false,true})for(bool mixed_mode:{false,true})
        for(int cycle:{5,6})for(auto test:{single,twins})run(test,cycle,integrated,mixed_mode);
    for(bool integrated:{false,true})for(auto test:{crossing,freeze})run(test,5,integrated,false);
    for(auto test:{limit,over,permission,admission,unit,work,physical,window,loss,role,none_alive,delayed,outside,parallel})
        run(test,6,false,false);
}
void run_revision(){
    using enum Probe;
    auto run=[](Probe p,int cycle,U n=2){
        static constexpr const char* labels[]={
            "baseline","credit_zero","credit_short","credit","credit_loss","two_credit",
            "care_credit","care_short","low6","low7","low_work","low_physical",
            "low_delay","exact_care","bad_hook","fan","fan_short","fan_work",
            "mixed","split","fan_continue","many","away","back",
            "absent_fatal","capability","waiting","high_gate","rng1","rng2",
            "foreign","ack","stale","double_care","no_care_right",
        };
        real_source(n,false,cycle,p);
        std::cout<<"REV-02 case "<<int(p)<<" "<<labels[int(p)]<<" PASS\n";
    };
    for(auto p:{credit_zero,credit_short,credit,credit_loss,two_credit})run(p,6);
    for(auto p:{care_credit,care_short,low6,low7,low_work,low_physical,low_delay,exact_care})run(p,7);
    run(bad_hook,9);
    for(auto p:{fan,fan_short,fan_work,mixed,split})run(p,2,3);
    run(fan_continue,3,3);run(many,2);
    for(auto p:{away,back,absent_fatal})run(p,3);
    for(auto p:{capability,waiting,high_gate})run(p,7);
    for(auto p:{rng1,rng2,foreign,ack})run(p,1);
    run(stale,2);run(double_care,7);run(no_care_right,7);
}
}
int main(int argc,char** argv){
    try{
        if(argc==2){
            const std::string mode(argv[1]);
            if(mode=="checkpoint-pages")real_source(160,false,5,Probe::baseline,false,false,
                BirthTest::none,0,false,false,26,mode);
            else if(mode=="seeds"||mode=="reject-seeds"||mode=="checkpoint-write"||mode=="checkpoint-read"){
                for(auto [cycle,flags]:{std::pair{16,1},{14,5},{19,9},{18,13},{5,10},{5,14},{17,11},{15,15}})
                    for(bool integrated:{true,false})
                        real_source(2,false,cycle,Probe::baseline,integrated,cycle==15||cycle==17,
                                    BirthTest::none,0,false,mode=="reject-seeds",flags+(integrated?0:16),
                                    mode.starts_with("checkpoint-")?std::string_view(mode):std::string_view{});
            }
            else if(mode=="writers"){
                real_source(3,false,7,Probe::care_expiry,false,false,BirthTest::none,0,false,true);
                for(int n=1;n<=11;++n)real_source(2,false,n,Probe::baseline,false,false,BirthTest::none,0,false,true);
                real_source(2,false,15,Probe::baseline,false,true,BirthTest::none,0,false,true);
            }
            else if(mode=="count-pages")count_pages();
            else if(mode=="cohort"||mode=="cohort-cuts"){
                for(bool integrated:{false,true})for(int cycle:{12,13,14,15,16,17,18,19})
                    real_source(2,false,cycle,Probe::baseline,integrated,cycle==13||cycle==15||cycle==17,BirthTest::none,0,mode=="cohort-cuts");
            }
            else if(mode=="cohort-rev02"){
                for(bool integrated:{false,true})for(int cycle:{20,21})
                    for(U limit:{U(0),U(cycle==21?9:14),U(cycle==21?8:13)})
                        real_source(2,false,cycle,Probe::baseline,integrated,false,BirthTest::none,limit);
            }
            else if(mode=="cohort-gestated"){
                for(bool integrated:{false,true})for(int cycle:{22,23,24,25})
                    real_source(2,false,cycle,Probe::baseline,integrated);
            }
            else if(mode=="p03-5-rev03"){
                for(int cycle:{7,8,9})real_source(2,false,cycle);
                for(auto [probe,cycle,n]:{std::tuple{Probe::fan,2,3U},
                                         {Probe::fan_continue,3,3U},{Probe::survivor,7,2U},
                                         {Probe::dead_carer,7,2U},{Probe::care_expiry,7,3U}}){
                    real_source(n,false,cycle,probe);
                    std::cout<<"P03.5 REV03 H02-R1 probe "<<int(probe)<<" exact cut PASS\n";
                }
            }
            else if(mode=="birth-scale")real_source(10000,false,5,Probe::baseline,false,false,BirthTest::scale);
            else if(mode=="birth")run_births();
            else if(mode=="birth-rev02")birth_revision();
            else if(mode=="H01"||mode=="H02"||mode=="H03-dev"||mode=="H03-process")birth_revision(mode);
            else if(mode=="rev03")run_residuals();
            else if(mode=="rev02")run_revision();
            else real_source(2,false,std::stoi(mode));
            return 0;
        }
        catalogs();sizing();balances();
        real_source();real_source(64);real_source(65);real_source(2,true);
        for(int cycle=1;cycle<=11;++cycle)real_source(2,false,cycle);
        real_source(10002);run_revision();run_residuals();run_births();birth_revision();
        for(bool integrated:{false,true})for(int cycle:{12,13,14,15,16,17,18,19})
            real_source(2,false,cycle,Probe::baseline,integrated,cycle==13||cycle==15||cycle==17);
        for(bool integrated:{false,true}){
            for(int cycle:{20,21})for(U limit:{U(0),U(cycle==21?9:14),U(cycle==21?8:13)})
                real_source(2,false,cycle,Probe::baseline,integrated,false,BirthTest::none,limit);
            for(int cycle:{22,23,24,25})real_source(2,false,cycle,Probe::baseline,integrated);
        }
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
