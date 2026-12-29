#include "fixtures/bonds.hpp"
#include "development_internal.hpp"
#include "persistence_internal.hpp"
#include <iostream>
#include <source_location>
#include <stdexcept>
namespace {
using namespace bond_fixture;
using namespace corerpg::psych::detail;
namespace d = development;
using enum TimelineStatus;
void check(bool good, std::source_location where = std::source_location::current()) {
    if (!good) throw std::runtime_error("development invariant, line " + std::to_string(where.line()));
}
struct Authority final : b::Authority {
    bool disclosure = true, edits = true, self = false;
    bool available(Lineage l) const noexcept override { return l == branch; }
    bool member(EntityId actor, typed::TypeId) const noexcept override {
        return actor == helper || actor == learner || actor == stranger || actor == buyer;
    }
    bool permits(Lineage, AgendaKey, EntityId, const b::Bond&, bool) const noexcept override { return true; }
    bool organization_allowed(Lineage, const AgendaRequest&, bool) const noexcept override { return true; }
    bool verifies(Lineage, AgendaKey, EntityId, const b::Vital&, bool) const noexcept override { return false; }
    bool admit_development(Lineage l, const d::Admission&) const noexcept override { return available(l); }
    bool read_development(Lineage l, EntityId principal, EntityId owner) const noexcept override {
        return available(l) && disclosure && (principal == market || (self && principal == owner));
    }
    bool change_development(Lineage l, const AgendaRequest& r) const noexcept override {
        return available(l) && edits && r.actor == helper;
    }
};
constexpr std::uint32_t mortality = 707;
const b::CoreVitalPolicy vital{market, mortality, 30};
bool consent(const WorldState&, const TemporalEnrollment&) noexcept { return true; }
d::Profile model(U id, std::uint32_t denominator) {
    return {id,1,"person",{
        d::AxisRule{901,denominator,1,1000,{},0,"age"},
        d::AxisRule{902,denominator,3,1000,{2,3,21,27},4,"maturity"},
        d::AxisRule{903,denominator,2,1000,{},0,"biology"}},{{42,2,4}}};
}
AgendaRequest change(Campaign& c,U tick,std::int64_t rate) {
    auto r=physiology_fixture::effort(helper,c.last_agenda_id()+1,tick,rate,0);
    std::get<AgendaTemporalChange>(r.payload).identity={helper,902};
    return r;
}
void arithmetic() {
    check(d::project(INT64_MAX-2,2,INT64_MAX,1)==INT64_MAX);
    check(!d::project(INT64_MAX-2,2,INT64_MAX,2));
    check(d::project(1,0,10,UINT64_MAX)==1);
    check(!d::project(1,-1,10,1));
    check(d::safe_until(1,2,5,10)==12);
    check(d::safe_until(0,1,INT64_MAX,UINT64_MAX-10)==UINT64_MAX);
    for (U a=0;a<15;++a) for(U b=0;b<15;++b) {
        const auto whole=d::project(11,7,1000,a+b);
        const auto first=d::project(11,7,1000,a);
        check(whole==d::project(*first,7,1000,b));
        check(d::split(*whole,3)==d::Exact{static_cast<std::int64_t>((11+7*(a+b))/3),
            static_cast<std::uint32_t>((11+7*(a+b))%3),3});
    }
    auto p=model(1,3);
    check(d::valid(p));
    p.axes[1].count=5; check(!d::valid(p));
    p=model(1,3); p.axes[1].thresholds[1]=2; check(!d::valid(p));
    p=model(1,3); p.axes[0].rate=0; check(!d::valid(p));
    const std::array profiles{model(1,3),model(2,7)};
    check(!d::binding(profiles).empty());
    check(d::binding(std::array{profiles[1],profiles[0]}).empty());
}
void runtime() {
    auto p = project_policy();
    p.organization_rules.reset(); p.production_manifest.clear(); p.logistics_rules.reset(); p.autonomy_rules.reset();
    p.authorize = physiology_fixture::permit;
    auto profile=inventory_profile();
    corerpg::psych::initiative::Catalog no_initiatives{};
    auto authority=std::make_shared<Authority>();
    auto profiles=std::array{model(1,3),model(2,7)};
    profiles[1].axes[2].maximum=26;
    Bytes manifest(pack.begin(),pack.end());
    const auto dev=d::binding(profiles), v=vital.binding();
    manifest.insert(manifest.end(),dev.begin(),dev.end());
    manifest.insert(manifest.end(),v.begin(),v.end());
    b::Config settings{profile,p,no_initiatives,branch,manifest,0,config().limits,nullptr,nullptr,true};
    Campaign base,c;
    check(seed_inventory(base,p));
    for(auto actor:{helper,learner,stranger,buyer})
        check(base.enroll_temporal({{actor,mortality},{actor==helper?3:1,0,1000,1,true,1,{30}},0,{}},consent)==completed);
    std::shared_ptr<const b::Seal> seal;
    check(Engine::activate(c,base.serialize_once(),settings,{},authority,1,seal,&vital)==ok);
    const auto prefix=c.serialize_once();
    const auto charged=c.usage().agenda_charge;
    const auto id=c.last_agenda_id();
    const std::array rows{d::Admission{helper,1,d::Origin::known,7,0,{301,0,0}},
                          d::Admission{learner,2,d::Origin::unknown,0,0,{0,0,0}},
                          d::Admission{stranger,2,d::Origin::estimated,9,2,{20,0,0}}};
    auto invalid=rows; invalid[1].initial[0]=1;
    check(Engine::activate_development(c,profiles,invalid)!=completed);
    check(c.serialize_once()==prefix && c.usage().agenda_charge==charged && c.last_agenda_id()==id);
    auto wrong=profiles; wrong[0].version=2;
    check(Engine::activate_development(c,wrong,rows)==authorization_required);
    check(c.serialize_once()==prefix);
    check(Engine::activate_development(c,profiles,rows)==completed);
    // Exact aggregate enrollment charge and one-byte-under: identical P01
    // activation source, including its independent terminal reserves.
    const auto increment=c.usage().agenda_charge-charged;
    const auto expected=dev.size()+rows.size()*d::row_charge+8*136+12*106;
    check(increment==expected);
    for (U deficit : {0ULL,1ULL}) {
        auto image=base.serialize_once();
        const auto cap=charged+increment-deficit;
        for (unsigned n=0;n<8;++n) image[96+n]=static_cast<std::uint8_t>(cap>>(8*n));
        const auto checksum=corerpg::detail::save_checksum(std::span{image}.first(image.size()-4));
        for(unsigned n=0;n<4;++n) image[image.size()-4+n]=static_cast<std::uint8_t>(checksum>>(8*n));
        Campaign limited; std::shared_ptr<const b::Seal> certificate;
        check(Engine::activate(limited,image,settings,{},authority,1,certificate,&vital)==ok);
        const auto prior=limited.serialize_once();
        const auto result=Engine::activate_development(limited,profiles,rows);
        if (deficit) check(result==limit_exceeded && limited.serialize_once()==prior);
        else check(result==completed && limited.usage().agenda_charge==cap);
    }
    Campaign parallel;
    check(Engine::restore_bonds(parallel,prefix,settings,seal)==ok);
    check(Engine::activate_development(parallel,profiles,rows)==completed);
    const auto& root=Engine::inspect(c);
    auto read=[&](EntityId e){return root.read_development(market,e);};
    auto advance_pair=[&](U tick) {
        until(c,tick); until(parallel,tick,1);
        const auto& other=Engine::inspect(parallel);
        check(c.now()==parallel.now() && c.last_agenda_id()==parallel.last_agenda_id() &&
              c.revision()==parallel.revision() && c.usage().agenda_charge==parallel.usage().agenda_charge);
        for (const auto actor:{helper,learner,stranger}) {
            const auto v=read(actor), w=other.read_development(market,actor);
            check(v && w && v->chronology==w->chronology && v->maturation==w->maturation &&
                v->biology==w->biology && v->stage==w->stage && v->cause==w->cause && v->terminal==w->terminal);
        }
    };
    auto schedule_pair=[&](const AgendaRequest& r) {
        check(c.schedule(r)==completed && parallel.schedule(r)==completed);
    };
    check(c.serialize_once().empty() && c.capture().serialize().empty());
    check(read(helper)->chronology==d::Exact{100,1,3} && !read(learner)->chronology);
    check(read(stranger)->precision==2 && !read(buyer));
    check(!root.read_development(stranger,helper));
    check(!root.development_action_allowed(helper,42));
    check(c.enroll_temporal({{learner,901},{1,0,1000},0,{}},consent)==invalid_request);
    auto illegal=change(c,2,-1);
    check(c.schedule(illegal)==authorization_required);
    illegal=change(c,2,0); std::get<AgendaTemporalChange>(illegal.payload).identity={helper,901};
    check(c.schedule(illegal)==authorization_required);
    advance_pair(1);
    check(read(helper)->stage==2 && root.development_action_allowed(helper,42));
    check(read(helper)->maturation==d::Exact{1,0,3} && read(learner)->maturation==d::Exact{0,3,7});
    schedule_pair(change(c,2,0));
    const auto stale=change(c,3,1);
    schedule_pair(stale);
    advance_pair(3);
    check(root.timeline.find(stale.key.id)->receipt.state==TimedState::rejected);
    check(read(helper)->maturation==d::Exact{2,0,3});
    check(read(helper)->chronology==d::Exact{101,1,3});
    schedule_pair(change(c,4,3));
    advance_pair(10);
    check(read(helper)->maturation==d::Exact{8,0,3} && read(helper)->stage==3);
    authority->disclosure=false;
    check(!read(helper) && !root.read_development(market,buyer));
    authority->disclosure=true;
    advance_pair(11);
    const auto dead=read(helper);
    check(dead && dead->terminal && dead->stage==3 && !root.development_action_allowed(helper,42));
    check(dead->chronology==d::Exact{104,0,3});
    check(c.schedule(change(c,12,1))!=completed);
    advance_pair(12);
    check(read(helper)->chronology==dead->chronology && read(helper)->maturation==dead->maturation);
    check(read(learner)->maturation==d::Exact{5,1,7});
    check(root.development_measure({learner,903},12,"biology",2)==342);
    check(!root.development_measure({learner,903},12,"unrelated",0));
    advance_pair(13); // exact maximum, then the rejected frontier
    const auto before=c.last_agenda_id(), rev=c.revision(), charge=c.usage().agenda_charge;
    check(c.advance(14,{}).status==limit_exceeded && c.now()==13 &&
        c.last_agenda_id()==before && c.revision()==rev && c.usage().agenda_charge==charge);
}
void integration() {
    auto p=project_policy();
    auto profile=inventory_profile();
    auto catalog=two_sessions();
    auto authority=std::make_shared<Authority>();
    authority->self=true;
    auto model1=model(1,3);
    model1.gates={{6,2,4}};
    model1.axes[2].subsystem=physiology_fixture::subsystem;
    model1.axes[2].unit=physiology_fixture::unit;
    const std::array profiles{model1};
    const auto dev=d::binding(profiles), v=vital.binding();
    Bytes manifest(pack.begin(),pack.end());
    manifest.insert(manifest.end(),dev.begin(),dev.end());
    manifest.insert(manifest.end(),v.begin(),v.end());
    Campaign base,old,source,c;
    check(seed_inventory(base,p));
    for(auto actor:{helper,learner,stranger,buyer})
        check(base.enroll_temporal({{actor,mortality},{1,0,1000,1,true,1,{30}},0,{}},consent)==completed);
    auto enrollment=personal_fixture::gift(1,1,1,helper,false);
    enrollment.actor=seller;
    auto& t=std::get<AgendaTransfer>(enrollment.payload); t.source=seller; t.provenance=97;
    check(base.schedule(enrollment)==completed); until(base,1);
    Migration m{};
    check(old.enable_initiative(base.serialize_once(),profile,p,catalog,branch,m,config().limits)==ok);
    check(source.enable_adaptation(old.serialize_once(),profile,p,catalog,branch,manifest,m,config().limits)==ok);
    b::Config settings{profile,p,catalog,branch,manifest,m.activation_id,config().limits};
    std::shared_ptr<const b::Seal> seal;
    check(Engine::activate(c,source.serialize_once(),settings,{},authority,1,seal,&vital)==ok);
    const std::array rows{d::Admission{helper,1,d::Origin::known,7,0,{30,0,0}}};
    check(Engine::activate_development(c,profiles,rows)==completed);
    const auto& root=Engine::inspect(c);
    auto gate=[&] {
        const auto view=c.decision_view(helper,helper); check(view.has_value());
        const auto option=std::ranges::find_if(view->options(),[](const auto& x){return x.key.action==6;});
        check(option!=view->options().end()); return option->gates.capability;
    };
    check(!gate());
    auto premature=personal_fixture::gift(c.last_agenda_id()+1,2,6,learner,false);
    premature.actor=helper;
    auto& operation=std::get<AgendaTransfer>(premature.payload);
    operation.source=helper; operation.provenance=97;
    premature.lifecycle.reset();
    check(c.schedule(premature)==completed);
    const auto pre=c.condition(helper,helper,physiology_fixture::fatigue,body::Use::self);
    check(pre && pre->value==0);
    const auto* learner_before=root.block().row(helper);
    check(learner_before);
    const auto values=learner_before->values;
    until(c,2);
    check(root.timeline.find(premature.key.id)->receipt.state==TimedState::rejected);
    check(gate());
    const auto post=c.condition(helper,helper,physiology_fixture::fatigue,body::Use::self);
    check(post && post->value==6 && post->scale==1);
    const auto& after=root.block().row(helper)->values;
    check(values.size()==after.size());
    for (std::size_t n=0;n<values.size();++n) check(values[n].effective()==after[n].effective());
    authority->disclosure=false;
    check(!c.decision_view(helper,helper) && !c.condition(helper,helper,physiology_fixture::fatigue,body::Use::self));
    authority->disclosure=true;
    // A grant revoked after admission is checked again by the agenda writer.
    const auto edit=change(c,3,0);
    check(c.schedule(edit)==completed);
    authority->edits=false; until(c,3);
    check(root.timeline.find(edit.key.id)->receipt.state==TimedState::rejected);
    check(root.read_development(helper,helper)->maturation==d::Exact{2,0,3});
}

}
int main() {
    try { arithmetic(); runtime(); integration(); std::cout << "Development arithmetic and runtime: PASS\n"; }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
