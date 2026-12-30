#include "fixtures/bonds.hpp"
#include "fixtures/continuity_fixture.hpp"
#include "development_internal.hpp"
#include "persistence_internal.hpp"
#include "agenda_internal.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>
#include <iterator>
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
    bool disclosure = true, edits = true, self = false, institutional = false;
    EntityId denied_owner;
    U first_new{};
    bool available(Lineage l) const noexcept override { return l == branch; }
    bool member(EntityId actor, typed::TypeId type) const noexcept override {
        return actor == helper || actor == learner || actor == stranger || actor == buyer || (institutional && actor == continuity_fixture::reserve_supervisor) || (first_new && actor.value()>=first_new && type==person);
    }
    bool permits(Lineage, AgendaKey, EntityId, const b::Bond&, bool) const noexcept override { return true; }
    bool organization_allowed(Lineage, const AgendaRequest&, bool) const noexcept override { return true; }
    bool verifies(Lineage, AgendaKey, EntityId, const b::Vital&, bool) const noexcept override { return false; }
    bool admit_development(Lineage l, const d::Admission&) const noexcept override { return available(l); }
    bool read_development(Lineage l, EntityId principal, EntityId owner) const noexcept override {
        return available(l) && disclosure && owner != denied_owner && (institutional || principal == market || (self && principal == owner));
    }
    bool read_vital_receipt(Lineage l, const AgendaRequest& r) const noexcept override { return available(l) && r.actor == market; }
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
void save(const std::filesystem::path& path, std::span<const std::uint8_t> bytes) {
    std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
    check(out.good());
}
Bytes load(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary); check(in.good());
    return Bytes(std::istreambuf_iterator<char>(in),{});
}
void repair_crc(Bytes& bytes) {
    const auto crc=corerpg::detail::save_checksum(std::span{bytes}.first(bytes.size()-4));
    for(unsigned i=0;i<4;++i) bytes[bytes.size()-4+i]=static_cast<std::uint8_t>(crc>>(8*i));
}
void pending_prefix(Campaign& c, const b::Config& settings, const std::shared_ptr<const b::Seal>& seal) {
    const auto prefix=c.serialize_once();
    const auto tick=c.now(), revision=c.revision(), id=c.last_agenda_id();
    const auto charge=c.usage().agenda_charge;
    check(!prefix.empty() && c.capture().serialize()==prefix);
    check(Engine::inspect(c).development_pending);
    check(c.advance(tick+1,{}).status==authorization_required);
    check(c.schedule(change(c,tick+2,1))!=completed);
    check(c.open_stream(123)!=completed);
    check(c.enroll_temporal({{helper,9999},{1,0,1000},0,{}},consent)!=completed);
    const typed::LocalEntity local{1};
    const std::array<typed::EntityTarget,2> scope{helper,local};
    const std::array props{typed::CompositeProperty{personal_fixture::stock,
        typed::CompositeScalar{personal_fixture::amount(1000)}}};
    const std::array<typed::CompositeEffect,1> effects{typed::CreateEntity{local,person,typed::Lifecycle::active,props}};
    const typed::CompositeTransaction tx{1,personal_fixture::campaign,103,12,helper,
        7,15,revision,8,scope,{},effects};
    check(c.apply(tx).status==typed::StateStatus::invalid_transaction);
    const auto empty_catalog=ContentCatalog::create({});
    check(empty_catalog.succeeded() && c.admit(typed::AdmissionRequest{},typed::AdmissionCatalog{*empty_catalog.catalog(),{}}).status==typed::StateStatus::invalid_transaction);
    check(c.now()==tick && c.revision()==revision && c.last_agenda_id()==id && c.usage().agenda_charge==charge);
    Bytes saved;
    const auto custody=Engine::checkpoint(c,saved);
    check(custody && !custody->development_checkpoint && saved==prefix && c.serialize_once()==prefix);
    check(Engine::restore_bonds(c,saved,settings,custody)==ok &&
        Engine::inspect(c).development_pending && c.serialize_once()==prefix);
    check(Engine::restore_bonds(c,prefix,settings,seal)==ok && Engine::inspect(c).development_pending);
}
void runtime(const std::filesystem::path& output={},bool recovery=false) {
    auto p = project_policy();
    p.organization_rules.reset(); p.production_manifest.clear(); p.logistics_rules.reset(); p.autonomy_rules.reset();
    p.authorize = physiology_fixture::permit;
    auto profile=inventory_profile();
    corerpg::psych::initiative::Catalog no_initiatives{};
    auto authority=std::make_shared<Authority>();
    auto profiles=std::array{model(1,3),model(2,7)};
    profiles[1].axes[2].maximum=28;
    Bytes manifest(pack.begin(),pack.end());
    const auto dev=d::binding(profiles), v=vital.binding();
    manifest.insert(manifest.end(),dev.begin(),dev.end());
    manifest.insert(manifest.end(),v.begin(),v.end());
    b::Config settings{profile,p,no_initiatives,branch,manifest,0,config().limits,nullptr,nullptr,true};
    Campaign base,c;
    check(seed_inventory(base,p));
    // Keep the biological maximum of 28. The two owners reach their
    // own sealed control at 14. The member without a row reaches 31.
    for(auto actor:{helper,learner,stranger,buyer})
        check(base.enroll_temporal({{actor,mortality},{actor==helper?3:1,0,1000,1,true,1,{30}},
            (actor==learner || actor==stranger)?17:0,{}},consent)==completed);
    std::shared_ptr<const b::Seal> seal;
    check(Engine::activate(c,base.serialize_once(),settings,{},authority,1,seal,&vital)==ok);
    pending_prefix(c,settings,seal);
    const auto prefix=c.serialize_once();
    const auto charged=c.usage().agenda_charge;
    const auto id=c.last_agenda_id();
    const std::array rows{d::Admission{helper,1,d::Origin::known,7,0,{301,0,0}},
                          d::Admission{learner,2,d::Origin::unknown,0,0,{0,0,0}},
                          d::Admission{stranger,2,d::Origin::estimated,9,2,{20,0,0}}};
    if(recovery) {
        check(prefix==load(output/"prefix"));
        auto restore=[&](const char* name,Campaign& dest) {
            auto bytes=load(output/name);
            auto trust=std::make_shared<b::Seal>(*seal);
            auto digest=load(output/(std::string(name)+".trust"));
            check(digest.size()==HistoryHash{}.size());
            HistoryHash h{}; std::ranges::copy(digest,h.begin()); trust->development_checkpoint=h;
            auto admissions=load(output/(std::string(name)+".admission"));
            check(admissions.size()==h.size());
            std::ranges::copy(admissions,h.begin()); trust->development_admission=h;
            check(Engine::restore_bonds(dest,bytes,settings,trust)==ok);
            check(dest.serialize_once()==bytes);
        };
        Campaign resumed;
        restore("pending",resumed); until(resumed,3,1);
        check(resumed.schedule(change(resumed,4,3))==completed);
        until(resumed,12,1);
        check(resumed.serialize_once()==load(output/"final"));
        Campaign dead;
        restore("dead",dead); until(dead,12,1);
        check(dead.serialize_once()==load(output/"final"));
        std::cout<<"Development fresh-process recovery: PASS\n";
        return;
    }
    if(!output.empty()) {std::filesystem::create_directories(output); save(output/"prefix",prefix);}
    auto invalid=rows; invalid[1].initial[0]=1;
    check(Engine::activate_development(c,profiles,invalid)!=completed);
    check(c.serialize_once()==prefix && c.usage().agenda_charge==charged && c.last_agenda_id()==id);
    auto wrong=profiles; wrong[0].version=2;
    check(Engine::activate_development(c,wrong,rows)==authorization_required);
    check(c.serialize_once()==prefix);
    pending_prefix(c,settings,seal);
    check(Engine::activate_development(c,profiles,rows)==completed);
    // Exact aggregate enrollment charge and one-byte-under: identical P01
    // activation source, including its independent terminal reserves.
    const auto increment=c.usage().agenda_charge-charged;
    const auto expected=d::frame_charge+dev.size()+rows.size()*d::row_charge+8*136+12*106;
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
    check(!c.serialize_once().empty() && c.capture().serialize()==c.serialize_once());
    auto emit=[&](const char* name) {
        if(output.empty())return;
        Bytes bytes; const auto trust=Engine::checkpoint(c,bytes);
        check(trust && trust->development_checkpoint);
        save(output/name,bytes); save(output/(std::string(name)+".trust"),*trust->development_checkpoint);
        check(trust->development_admission.has_value());
        save(output/(std::string(name)+".admission"),*trust->development_admission);

    };
    auto roundtrip=[&] {
        Bytes bytes;
        auto checkpoint=Engine::checkpoint(c,bytes);
        check(checkpoint && bytes==c.serialize_once() && d::wrapped(bytes));
        Campaign restored;
        check(Engine::restore_bonds(restored,bytes,settings,checkpoint)==ok);
        check(restored.serialize_once()==bytes && restored.usage().agenda_charge==c.usage().agenda_charge);
        check(Engine::restore_bonds(restored,bytes,settings,seal)!=ok && restored.serialize_once()==bytes);
        auto decoded=d::unpack(bytes,bytes.size()); check(decoded.has_value());
        check(!d::unpack(bytes,bytes.size()-1));
        check(d::pack(decoded->inner,decoded->state,bytes.size())==bytes);
        check(d::pack(decoded->inner,decoded->state,bytes.size()-1).empty());
        auto marked=Bytes(bytes.end()-4-decoded->inner.size(),bytes.end()-4);
        Campaign legacy;
        check(legacy.restore(marked,profile,p,branch,config().limits)!=ok);
        for(const auto* raw:{&bytes,&marked}) {
            check(CampaignPersistence::deserialize(*raw,config().limits).status!=ok);
            check(CampaignPersistence::deserialize_typed(*raw,profile,config().limits).status!=ok);
            check(Persistence::deserialize(*raw,config().limits).status!=PersistenceStatus::success);
        }
        check(Engine::restore_bonds(restored,marked,settings,checkpoint)!=ok);
        check(Engine::restore_bonds(restored,decoded->inner,settings,checkpoint)!=ok);
        check(Engine::restore_bonds(restored,decoded->inner,settings,seal)!=ok);
        auto damaged=bytes; damaged.back()^=1;
        check(Engine::restore_bonds(restored,damaged,settings,checkpoint)!=ok && restored.serialize_once()==bytes);
        Campaign rejected;
        check(rejected.restore(bytes,profile,p,branch,config().limits)!=ok);
        auto other_manifest=manifest;
        other_manifest[pack.size()+10]^=1; // profile ID / configuration mismatch
        auto other_settings=settings;other_settings.manifest=other_manifest;
        check(Engine::restore_bonds(restored,bytes,other_settings,checkpoint)!=ok);
        auto stripped=std::make_shared<b::Seal>(*checkpoint);stripped->development_admission.reset();
        check(Engine::restore_bonds(restored,bytes,settings,stripped)!=ok);
        // CRC-valid and even custody-matched corruption must not bypass semantic replay.
        for(auto offset:{32+dev.size()+64,32+dev.size()+32,32+dev.size()+41}) {
            damaged=bytes; damaged[offset]^=1; repair_crc(damaged);
            auto forged=std::make_shared<b::Seal>(*checkpoint);
            forged->development_checkpoint=HistoryPersistence::hash(damaged);
            check(Engine::restore_bonds(restored,damaged,settings,forged)!=ok && restored.serialize_once()==bytes);
        }
    };
    roundtrip();
    const auto frozen_capture=c.capture();
    const auto initial_image=c.serialize_once();
    check(frozen_capture.serialize()==initial_image);
    // Independently restore the same initial prefix with different private coordinates.
    Campaign secret;
    check(Engine::restore_bonds(secret,prefix,settings,seal)==ok);
    auto different=rows; different[0].initial[0]+=9;
    check(Engine::activate_development(secret,profiles,different)==completed);
    const auto& secret_root=Engine::inspect(secret);
    check(secret_root.read_development(market,helper)->chronology!=read(helper)->chronology);
    check(!secret_root.read_development(stranger,helper) && !root.read_development(stranger,helper));
    check(!secret.decision_view(stranger,helper) && !c.decision_view(stranger,helper));
    // A generic shared-dependency writer cannot subscribe to or edit a private axis.
    auto shared=change(secret,2,99);
    auto& edit=std::get<AgendaTemporalChange>(shared.payload);
    edit.identity={};edit.dependency=777;
    const auto shared_result=secret.schedule(shared);
    check(shared_result==completed || shared_result==authorization_required || shared_result==invalid_request);
    until(secret,3);
    check(secret_root.read_development(market,helper)->maturation==d::Exact{3,0,3});
    check(read(helper)->chronology==d::Exact{100,1,3} && !read(learner)->chronology);
    check(read(stranger)->precision==2 && !read(buyer));
    check(!root.read_development(stranger,helper));
    check(!root.development_action_allowed(helper,42));
    check(c.enroll_temporal({{learner,901},{1,0,1000},0,{}},consent)==invalid_request);
    auto illegal=change(c,2,-1);
    check(c.schedule(illegal)==authorization_required);
    illegal=change(c,2,0); std::get<AgendaTemporalChange>(illegal.payload).identity={helper,901};
    check(c.schedule(illegal)==authorization_required);
    // Pause in the middle of coincident crossings, checkpoint and continue on a third root.
    const auto partial=c.advance(1,{1,64,64,64});
    check(partial.more);
    roundtrip();
    Bytes partial_image;
    auto partial_seal=Engine::checkpoint(c,partial_image);
    Campaign resumed; check(Engine::restore_bonds(resumed,partial_image,settings,partial_seal)==ok);
    advance_pair(1); until(resumed,1,1);
    check(resumed.serialize_once()==c.serialize_once() && frozen_capture.serialize()==initial_image);
    check(read(helper)->stage==2 && root.development_action_allowed(helper,42));
    check(read(helper)->maturation==d::Exact{1,0,3} && read(learner)->maturation==d::Exact{0,3,7});
    schedule_pair(change(c,2,0));
    const auto stale=change(c,3,1);
    schedule_pair(stale);
    roundtrip(); emit("pending");
    advance_pair(3);
    roundtrip();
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
    roundtrip(); emit("dead");
    advance_pair(12);
    roundtrip();
    check(read(helper)->chronology==dead->chronology && read(helper)->maturation==dead->maturation);
    check(read(learner)->maturation==d::Exact{5,1,7});
    check(root.development_measure({learner,903},12,"biology",2)==342);
    check(!root.development_measure({learner,903},12,"unrelated",0));
    emit("final");
    advance_pair(13); roundtrip(); advance_pair(14); roundtrip();
    for (auto owner : {learner,stranger}) {
        const auto frozen=read(owner);
        check(frozen && frozen->terminal && frozen->biology==d::Exact{4,0,7});
    }
    advance_pair(31); roundtrip();
    check(root.state().entity(buyer)->lifecycle==typed::Lifecycle::deceased);
    check(read(learner)->biology==d::Exact{4,0,7});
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
    pending_prefix(c,settings,seal);
    const auto prefix=c.serialize_once();
    check(Engine::activate_development(c,profiles,rows)==completed);
    Campaign absent;
    check(Engine::restore_bonds(absent,prefix,settings,seal)==ok);
    const std::array absent_rows{d::Admission{learner,1,d::Origin::known,7,0,{30,0,0}}};
    check(Engine::activate_development(absent,profiles,absent_rows)==completed);
    check(absent.decision_view(helper,helper).has_value());
    Campaign secret;
    check(Engine::restore_bonds(secret,prefix,settings,seal)==ok);
    auto hidden=rows;hidden[0].initial={33,3,6};
    check(Engine::activate_development(secret,profiles,hidden)==completed);
    check(secret.decision_view(helper,helper).has_value() && c.decision_view(helper,helper).has_value());
    const auto visible=secret.condition(helper,helper,physiology_fixture::fatigue,body::Use::self);
    check(visible && visible->value==20);
    check(Engine::inspect(secret).development_action_allowed(helper,6));
    authority->disclosure=false;
    check(!secret.decision_view(helper,helper) && !c.decision_view(helper,helper) && !absent.decision_view(helper,helper));
    check(!absent.intention(helper,helper) && !c.intention(helper,helper));
    check(!absent.capacity(helper,helper,physiology_fixture::attention,body::Use::self) &&
          !c.capacity(helper,helper,physiology_fixture::attention,body::Use::self));
    Bytes absent_bytes; auto absent_custody=Engine::checkpoint(absent,absent_bytes);
    check(absent_custody && Engine::restore_bonds(absent,absent_bytes,settings,absent_custody)==ok &&
          !absent.decision_view(helper,helper) && !absent.intention(helper,helper));
    check(!secret.condition(helper,helper,physiology_fixture::fatigue,body::Use::self) &&
          !c.condition(helper,helper,physiology_fixture::fatigue,body::Use::self));
    authority->disclosure=true;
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
    Bytes bytes; const auto checkpoint=Engine::checkpoint(c,bytes);
    Campaign restored;
    check(checkpoint && Engine::restore_bonds(restored,bytes,settings,checkpoint)==ok);
    check(restored.serialize_once()==bytes);
    const auto decoded=d::unpack(bytes,bytes.size());check(decoded.has_value() && decoded->inner[8]==19);
    const Bytes marked(bytes.end()-4-decoded->inner.size(),bytes.end()-4);
    check(CampaignPersistence::deserialize(marked,config().limits).status!=ok);
    Campaign wrong;
    check(wrong.restore(bytes,profile,p,branch,config().limits)!=ok);
    auto wrong_settings=settings;wrong_settings.independent_vital=true;
    check(Engine::restore_bonds(restored,bytes,wrong_settings,checkpoint)!=ok && restored.serialize_once()==bytes);
    check(Engine::restore_bonds(restored,decoded->inner,settings,seal)!=ok && restored.serialize_once()==bytes);
    check(restored.condition(helper,helper,physiology_fixture::fatigue,body::Use::self).has_value());
    authority->disclosure=false;
    check(!restored.decision_view(helper,helper) && !absent.decision_view(helper,helper));
    check(!restored.capacity(helper,helper,physiology_fixture::attention,body::Use::self) &&
          !absent.capacity(helper,helper,physiology_fixture::attention,body::Use::self));
    authority->disclosure=true;
}

void domain_lifecycle() {
    auto p=project_policy();
    p.organization_rules.reset(); p.production_manifest.clear(); p.logistics_rules.reset(); p.autonomy_rules.reset();
    auto profile=inventory_profile();
    corerpg::psych::initiative::Catalog no_initiatives{};
    auto authority=std::make_shared<Authority>();
    const b::CoreVitalPolicy policy{market,0,0,{
        {701,12,7,97,1,"stock","stock",true,2},
        {702,12,7,97,1,"stock","stock",false,3},
        {703,12,7,97,1,"stock","stock",true,1}}};
    const std::array profiles{model(1,3)};
    Bytes manifest(pack.begin(),pack.end());
    const auto bind=d::binding(profiles), mortality_binding=policy.binding();
    manifest.insert(manifest.end(),bind.begin(),bind.end());manifest.insert(manifest.end(),mortality_binding.begin(),mortality_binding.end());
    b::Config settings{profile,p,no_initiatives,branch,manifest,0,config().limits,nullptr,nullptr,true};
    Campaign base,c;
    check(seed_inventory(base,p));
    authority->first_new=Engine::inspect(base).world.entity_count()+1;
    std::shared_ptr<const b::Seal> seal;
    check(Engine::activate(c,base.serialize_once(),settings,{},authority,1,seal,&policy)==ok);
    pending_prefix(c,settings,seal);
    const std::array rows{d::Admission{helper,1,d::Origin::known,7,0,{30,0,0}}};
    check(Engine::activate_development(c,profiles,rows)==completed);
    auto request=[&](Campaign& target,U tick,U action,bool from) {
        AgendaRequest r;
        r.key={tick,AgendaClass::autonomous,target.last_agenda_id()+1};r.actor=market;
        r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,action,{},from?helper:market,from?market:helper,{},"stock","stock",1};
        return r;
    };
    auto restore=[&]{
        Bytes bytes; auto custody=Engine::checkpoint(c,bytes);
        check(custody && custody->checkpoint && custody->development_checkpoint);
        check(Engine::restore_bonds(c,bytes,settings,custody)==ok && c.serialize_once()==bytes);
    };
    Campaign inactive;
    Bytes first;
    const auto first_seal=Engine::checkpoint(c,first);
    check(Engine::restore_bonds(inactive,first,settings,first_seal)==ok);
    check(inactive.schedule(request(inactive,2,701,true))==completed);until(inactive,3);
    check(inactive.schedule(request(inactive,6,703,true))==completed);until(inactive,7,1);
    const auto frozen=Engine::inspect(inactive).read_development(market,helper);
    check(frozen && frozen->terminal && frozen->stage==2 && frozen->maturation==d::Exact{7,0,3});
    Bytes inactive_bytes;
    const auto inactive_seal=Engine::checkpoint(inactive,inactive_bytes);
    check(Engine::restore_bonds(inactive,inactive_bytes,settings,inactive_seal)==ok);
    until(inactive,12,1);
    check(Engine::inspect(inactive).read_development(market,helper)->maturation==frozen->maturation);
    check(c.schedule(request(c,2,701,true))==completed);until(c,3);
    check(Engine::inspect(c).state().entity(helper)->lifecycle==typed::Lifecycle::inactive);
    check(Engine::inspect(c).read_development(market,helper)->chronology==d::Exact{11,0,3});
    restore();
    check(c.schedule(request(c,4,702,false))==completed);until(c,5);
    check(Engine::inspect(c).state().entity(helper)->lifecycle==typed::Lifecycle::active);
    check(Engine::inspect(c).read_development(market,helper)->chronology==d::Exact{11,2,3});
    restore();
    // Existing P01 admission remains recoverable with the additional developmental charge.
    const typed::LocalEntity local{1};
    const std::array<typed::EntityTarget,2> scope{helper,local};
    const std::array props{typed::CompositeProperty{personal_fixture::stock,
        typed::CompositeScalar{personal_fixture::amount(1000)}}};
    const std::array<typed::CompositeEffect,1> effects{typed::CreateEntity{local,person,typed::Lifecycle::active,props}};
    const typed::CompositeTransaction tx{1,personal_fixture::campaign,103,12,helper,
        7,15,c.revision(),8,scope,{},effects};
    check(c.apply(tx).status==typed::StateStatus::ok);
    restore();
    check(c.schedule(request(c,6,703,true))==completed);until(c,7);
    check(Engine::inspect(c).state().entity(helper)->lifecycle==typed::Lifecycle::deceased);
    const auto end=Engine::inspect(c).read_development(market,helper);
    check(end && end->terminal);
    restore(); until(c,12);
    check(Engine::inspect(c).read_development(market,helper)->chronology==end->chronology);
    restore();
}
void boundary(bool integrated, bool v2, const std::filesystem::path& output, bool recovery=false) {
    auto p=project_policy();
    if (!integrated) {
        p.organization_rules.reset(); p.production_manifest.clear(); p.logistics_rules.reset(); p.autonomy_rules.reset();
        if (!v2) p.authorize=physiology_fixture::permit;
    }
    const auto profile=inventory_profile();
    const auto catalog=integrated ? two_sessions() : corerpg::psych::initiative::Catalog{};
    auto authority=std::make_shared<Authority>();
    const b::CoreVitalPolicy original=v2 ? b::CoreVitalPolicy{market,0,0,{
        {701,12,7,97,1,"stock","stock",true,2},
        {702,12,7,97,1,"stock","stock",false,3},
        {703,12,7,97,1,"stock","stock",true,1}}} : vital;
    Campaign base, old, source;
    check(seed_inventory(base,p));
    authority->first_new=Engine::inspect(base).world.entity_count()+1;
    if (!v2) for (auto actor:{helper,learner,stranger,buyer})
        check(base.enroll_temporal({{actor,mortality},{actor==helper?3:1,0,1000,1,true,1,{30}},0,{}},consent)==completed);
    // Keep an identical starting tick across the two carriers.
    const std::array models{model(1,3),model(2,7)};
    const auto make_request=[&](Campaign& c, U tick, EntityId subject, U action=703) {
        AgendaRequest r;
        r.key={tick,AgendaClass::autonomous,c.last_agenda_id()+1}; r.actor=market;
        const bool from=action!=702;
        r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,action,{},from?subject:market,from?market:subject,{},"stock","stock",1};
        return r;
    };
    // V1: exact control, -1, short secondary axis, +1, unsafe rate,
    // and the original biological limit 28 with a control at 31.
    constexpr std::array<U,6> sealed_edges{11,10,1000,12,1000,1000};
    // V2: four unclocked members unless a mixed clock is specified.
    constexpr std::array<U,16> open_edges{4,1,5,7,4,1000,4,5,6,4,7,1000,14,13,15,6};
    for (unsigned scenario=0;scenario<(v2?open_edges.size():sealed_edges.size());++scenario) {
        if (recovery && scenario!=6 && scenario!=9) continue;
        std::cout << "H01 boundary carrier=" << integrated << " V2=" << v2 << " scenario=" << scenario << std::endl;
        auto profiles=models;
        auto policy=original;
        const bool mixed=v2 && scenario>=12 && scenario<=14;
        Campaign mixed_base;
        if (mixed) {
            policy.subsystem=mortality; policy.threshold=30;
            check(seed_inventory(mixed_base,p));
            check(mixed_base.enroll_temporal({{helper,mortality},{3,0,1000,1,true,1,{30}},0,{}},consent)==completed);
        }
        const U edge=v2 ? open_edges[scenario] : sealed_edges[scenario];
        profiles[0].axes[0].maximum=static_cast<std::int64_t>(edge);
        profiles[1].axes[0].maximum=static_cast<std::int64_t>(edge);
        if (!v2 && (scenario==2 || scenario==5)) profiles[1].axes[2].maximum=scenario==2?26:28;
        if (mixed) profiles[1].axes[0].maximum=11;
        Bytes manifest(pack.begin(),pack.end());
        const auto bind=d::binding(profiles), m=policy.binding();
        manifest.insert(manifest.end(),bind.begin(),bind.end());manifest.insert(manifest.end(),m.begin(),m.end());
        Migration migration{};
        Bytes raw=mixed?mixed_base.serialize_once():base.serialize_once();
        if (integrated) {
            check(old.enable_initiative(raw,profile,p,catalog,branch,migration,config().limits)==ok);
            check(source.enable_adaptation(old.serialize_once(),profile,p,catalog,branch,manifest,migration,config().limits)==ok);
            raw=source.serialize_once();
        }
        b::Config settings{profile,p,catalog,branch,manifest,migration.activation_id,config().limits,nullptr,nullptr,!integrated};
        const bool unprofiled=v2 && (scenario==1 || scenario==6 || scenario==9 || scenario==10);
        std::vector<d::Admission> rows{{unprofiled ? stranger : helper,1,d::Origin::known,7,0,{0,0,0}}};
        if (mixed) {
            rows[0].profile=2;
            rows.push_back({stranger,1,d::Origin::known,8,0,{0,0,0}});
        }
        if (v2 && (scenario==4 || scenario==7 || scenario==8))
            rows.push_back({stranger,2,d::Origin::known,8,0,{0,0,0}});
        if (!v2 && (scenario==2 || scenario==5)) {
            rows.push_back({learner,2,d::Origin::unknown,0,0,{0,0,0}});
            rows.push_back({stranger,2,d::Origin::known,8,0,{0,0,0}});
        }
        U cap{};
        if (v2 && (scenario==0 || scenario==4 || scenario==6 || scenario==9)) {
            Campaign probe;std::shared_ptr<const b::Seal> probe_seal;
            check(Engine::activate(probe,raw,settings,{},authority,1,probe_seal,&policy)==ok);
            check(Engine::activate_development(probe,profiles,rows)==completed);
            cap=probe.usage().agenda_charge;
            if (scenario==9) {
                check(probe.schedule(make_request(probe,0,helper))==completed);
                cap=probe.usage().agenda_charge;
            }
            for (unsigned n=0;n<8;++n) raw[96+n]=static_cast<std::uint8_t>(cap>>(8*n));
            repair_crc(raw);
        }
        Campaign c; std::shared_ptr<const b::Seal> seal;
        check(Engine::activate(c,raw,settings,{},authority,1,seal,&policy)==ok);
        pending_prefix(c,settings,seal);
        const auto prefix=c.serialize_once();
        const auto tag=std::string(integrated?"integrated":"independent")+(v2?"-v2-":"-v1-")+std::to_string(scenario);
        const auto emit=[&](std::string_view stage) {
            if(output.empty())return;
            Bytes bytes;auto trust=Engine::checkpoint(c,bytes);check(bool(trust));
            const auto name=tag+"-"+std::string(stage);
            save(output/name,bytes);
            save(output/(name+".trust"),trust->development_checkpoint.value_or(trust->migration.target));
            if(trust->development_admission)save(output/(name+".admission"),*trust->development_admission);
            if(trust->checkpoint)save(output/(name+".p01-checkpoint"),*trust->checkpoint);
            if(v2)save(output/(name+".origin"),trust->committed_origins);
            if (v2 && (scenario==6 || scenario==9)) {
                std::ofstream ids(output/(name+".direct"));
                for (auto id : trust->direct_origins) ids<<id<<'\n';
                check(ids.good() && trust->admissions.empty());
            }
        };
        if (recovery) {
            const auto name=tag+"-origin";
            auto trust=std::make_shared<b::Seal>(*seal);
            auto hash=[&](const char* suffix) {
                HistoryHash result{};
                const auto bytes=load(output/(name+suffix));
                check(bytes.size()==result.size());
                std::ranges::copy(bytes,result.begin());
                return result;
            };
            trust->checkpoint=hash(".p01-checkpoint");
            trust->development_checkpoint=hash(".trust");
            trust->development_admission=hash(".admission");
            trust->committed_origins=hash(".origin");
            std::ifstream ids(output/(name+".direct"));
            check(ids.good());
            U id{};
            while (ids>>id) trust->direct_origins.push_back(id);
            check(ids.eof() && trust->direct_origins.size()==U(scenario==6));
            const auto bytes=load(output/name);
            check(Engine::restore_bonds(c,bytes,settings,trust)==ok && c.serialize_once()==bytes);
            check(c.advance(1,{}).status==limit_exceeded && c.serialize_once()==load(output/(tag+"-terminal")));
            check(Engine::inspect(c).state().entity(helper)->lifecycle==typed::Lifecycle::deceased);
            check(Engine::confirm_terminal(c,make_request(c,1,stranger),{}).status==completed);
            until(c,2,1);
            check(c.serialize_once()==load(output/(tag+"-second")));
            std::cout<<"H01 fresh process without row, source/control and second exit PASS\n";
            continue;
        }
        if (scenario==0) emit("pending-activation");
        if (v2) {
            const auto direct=make_request(c,c.now(),helper);
            check(Engine::confirm_terminal(c,direct,{}).status!=completed && c.serialize_once()==prefix);
        }
        // Admission exactly at its limit is not a playable activation.
        auto bad=rows;bad[0].initial[0]=profiles[rows[0].profile-1].axes[0].maximum;
        check(Engine::activate_development(c,profiles,bad)==limit_exceeded && c.serialize_once()==prefix);
        if (scenario==1 || (!v2 && (scenario==2 || scenario==5)) || (mixed && scenario==13)) {
            // REV-02 accepted these configurations, then blocked a legal
            // source (V2 without a row, or V1 at 10/30). Reject before swap.
            const auto used=c.usage().agenda_charge, last=c.last_agenda_id(), rev=c.revision();
            check(Engine::activate_development(c,profiles,rows)==limit_exceeded);
            check(c.serialize_once()==prefix && c.usage().agenda_charge==used &&
                c.last_agenda_id()==last && c.revision()==rev && Engine::inspect(c).development_pending);
            pending_prefix(c,settings,seal);
            check(Engine::activate_development(c,profiles,rows)==limit_exceeded && c.serialize_once()==prefix);
            continue;
        }
        if (scenario==4 && v2) {
            for (auto used : {1,2,3}) {
                auto tied=rows;tied[0].initial[0]=used;tied[1].initial[0]=used;
                check(Engine::activate_development(c,profiles,tied)==limit_exceeded && c.serialize_once()==prefix);
            }
        }
        check(Engine::activate_development(c,profiles,rows)==completed);
        if (cap && scenario!=9) check(c.usage().agenda_charge==cap);
        auto roundtrip=[&](Campaign& target) {
            Bytes bytes; auto trust=Engine::checkpoint(target,bytes);
            check(trust && Engine::restore_bonds(target,bytes,settings,trust)==ok && target.serialize_once()==bytes);
        };
        roundtrip(c);
        if (scenario==0) {
            // A correctly re-framed checkpoint with one tick less headroom
            // must also fail semantic replay, even with matching custody.
            Bytes stable;
            auto trusted=Engine::checkpoint(c,stable);
            auto decoded=d::unpack(stable,stable.size());
            check(trusted && decoded.has_value());
            auto& row=decoded->state.rows.at(helper);
            row.initial[0]=1;
            auto& inner=decoded->inner;
            U save_size{};
            for (unsigned i=0;i<8;++i) save_size|=U(inner.at(24+i))<<(8*i);
            auto& low=inner.at(224+save_size+136*row.slots[0]+20);
            check(low==0);
            low=1;
            repair_crc(inner);
            const auto short_image=d::pack(inner,decoded->state,stable.size());
            check(short_image.size()==stable.size() && d::unpack(short_image,stable.size()));
            auto forged=std::make_shared<b::Seal>(*trusted);
            forged->development_checkpoint=HistoryPersistence::hash(short_image);
            forged->development_admission=HistoryPersistence::hash(d::admissions(decoded->state));
            if (v2) forged->checkpoint=forged->development_checkpoint;
            check(Engine::restore_bonds(c,short_image,settings,forged)!=ok && c.serialize_once()==stable);
        }
        if (!v2) {
            if (scenario==4) {
                const auto edit=change(c,1,300);
                check(c.schedule(edit)==completed); until(c,2);
                check(Engine::inspect(c).timeline.find(edit.key.id)->receipt.state==TimedState::rejected);
                roundtrip(c);
            }
            until(c,10); // authentic temporal source, not a synthetic death
            check(Engine::inspect(c).vital_pending());
            roundtrip(c); if (!scenario) emit("origin");
            check(c.advance(11,{0,64,64,64}).status==action_limit);
            until(c,11,1);
            const auto death=Engine::inspect(c).read_development(market,helper);
            check(death && death->terminal && death->chronology==d::Exact{3,2,3});
            roundtrip(c); if (!scenario) emit("terminal");
            until(c,31,1); roundtrip(c);
            for (auto actor : {helper,learner,stranger,buyer})
                check(Engine::inspect(c).state().entity(actor)->lifecycle==typed::Lifecycle::deceased);
            continue;
        }
        if (scenario==6 || scenario==9) {
            // Same helper/stranger as the failing REV-02 example. Neither
            // direct nor scheduled sources need the other subject to die.
            const auto request=make_request(c,0,helper);
            if (scenario==6) {
                check(Engine::confirm_terminal(c,request,{}).status==completed);
            } else {
                check(c.schedule(request)==completed && c.usage().agenda_charge==cap);
                until(c,0);
            }
            check(c.usage().agenda_charge==cap && Engine::inspect(c).vital_pending());
            emit("origin"); roundtrip(c);
            check(c.advance(1,{}).status==limit_exceeded && c.now()==1);
            const auto& root=Engine::inspect(c);
            check(root.state().entity(helper)->lifecycle==typed::Lifecycle::deceased &&
                root.state().entity(stranger)->lifecycle==typed::Lifecycle::active &&
                root.development_state->rows.size()==1 && !root.development_state->rows.contains(helper));
            emit("terminal"); roundtrip(c);
            check(Engine::confirm_terminal(c,make_request(c,1,stranger),{}).status==completed);
            until(c,2,1); emit("second"); roundtrip(c);
            check(Engine::inspect(c).read_development(market,stranger)->terminal);
            continue;
        }
        if (scenario==7 || scenario==8 || scenario==15) {
            const typed::LocalEntity first{1}, second{2};
            const std::array<typed::EntityTarget,3> scope{helper,first,second};
            const std::array props{typed::CompositeProperty{personal_fixture::stock,
                typed::CompositeScalar{personal_fixture::amount(1000)}}};
            const std::array<typed::CompositeEffect,2> effects{
                typed::CreateEntity{first,person,typed::Lifecycle::active,props},
                typed::CreateEntity{second,person,typed::Lifecycle::active,props}};
            const auto add=[&](std::size_t n) {
                const typed::CompositeTransaction tx{1,personal_fixture::campaign,103,12,helper,7,15,
                    c.revision(),8,std::span{scope}.first(n+1),{},std::span{effects}.first(n)};
                return c.apply(tx).status;
            };
            if (scenario==15) until(c,1); // later than autonomous, one key already gone
            const auto stable=c.serialize_once();
            const auto rev=c.revision(), last=c.last_agenda_id(), used=c.usage().agenda_charge;
            if (scenario!=8) {
                check(add(scenario==15?1:2)==typed::StateStatus::limit_exceeded);
                check(c.serialize_once()==stable && c.revision()==rev && c.last_agenda_id()==last &&
                    c.usage().agenda_charge==used && Engine::inspect(c).admission_cuts.empty());
                roundtrip(c);
                if (scenario==15) continue;
            }
            const unsigned n=scenario==7?1:2;
            check(add(n)==typed::StateStatus::ok);
            check(Engine::inspect(c).development_state->unclocked==4+n);
            roundtrip(c);
            const EntityId member{authority->first_new+n-1};
            check(!Engine::inspect(c).development_state->rows.contains(member));
            check(Engine::confirm_terminal(c,make_request(c,0,member),{}).status==completed);
            roundtrip(c);
            check(c.advance(1,{}).status==limit_exceeded);
            check(Engine::inspect(c).state().entity(member)->lifecycle==typed::Lifecycle::deceased);
            roundtrip(c);
            check(Engine::confirm_terminal(c,make_request(c,1,stranger),{}).status==completed);
            check(c.advance(2,{}).status==completed);
            roundtrip(c);
            continue;
        }
        if (scenario==10) {
            check(c.schedule(make_request(c,1,helper,701))==completed); until(c,2); roundtrip(c);
            check(Engine::inspect(c).state().entity(helper)->lifecycle==typed::Lifecycle::inactive &&
                Engine::inspect(c).development_state->unclocked==4);
            until(c,3);
            const auto stable=c.serialize_once();
            check(c.schedule(make_request(c,3,helper,702))==limit_exceeded && c.serialize_once()==stable);
            check(Engine::confirm_terminal(c,make_request(c,3,helper),{}).status==completed);
            roundtrip(c); until(c,4); roundtrip(c);
            check(Engine::inspect(c).state().entity(helper)->lifecycle==typed::Lifecycle::deceased);
            continue;
        }
        if (scenario==11) {
            // Edit fits exactly at source tick 2. A previously admitted
            // reversible operation must be rejected when it no longer fits.
            const auto reversible=make_request(c,2,stranger,701);
            check(c.schedule(reversible)==completed);
            const auto edit=change(c,1,180);
            check(c.schedule(edit)==completed); until(c,1);
            check(Engine::inspect(c).timeline.find(edit.key.id)->receipt.state==TimedState::accepted);
            roundtrip(c);
            check(c.advance(2,{}).status==limit_exceeded && c.now()==2);
            check(Engine::inspect(c).timeline.find(reversible.key.id)->receipt.state==TimedState::rejected &&
                  !Engine::inspect(c).vital_pending());
            check(Engine::confirm_terminal(c,make_request(c,2,stranger),{}).status==completed);
            roundtrip(c); until(c,3); roundtrip(c);
            continue;
        }
        if (mixed) {
            check(Engine::inspect(c).development_state->unclocked==3);
            until(c,10); roundtrip(c); until(c,11); roundtrip(c);
            check(Engine::inspect(c).state().entity(helper)->lifecycle==typed::Lifecycle::deceased);
            check(Engine::confirm_terminal(c,make_request(c,11,buyer),{}).status==completed);
            until(c,12,1); roundtrip(c);
            check(Engine::inspect(c).state().entity(buyer)->lifecycle==typed::Lifecycle::deceased);
            continue;
        }
        if (scenario==5) {
            // The original rate 300 would take the last key from three
            // members. Rejection preserves the previously scheduled source.
            const auto future=make_request(c,3,stranger);
            check(c.schedule(future)==completed);
            const auto edit=change(c,1,300);
            check(c.schedule(edit)==completed);
            until(c,2);
            check(Engine::inspect(c).timeline.find(edit.key.id)->receipt.state==TimedState::rejected);
            roundtrip(c); until(c,3);
            check(Engine::inspect(c).timeline.find(future.key.id)->receipt.state==TimedState::accepted);
            roundtrip(c); until(c,4); roundtrip(c);
            check(Engine::inspect(c).state().entity(stranger)->lifecycle==typed::Lifecycle::deceased);
            continue;
        }
        if (scenario==4) {
            // Two coincident axes and two further living members. At zero
            // ordinary capacity each permutation can begin with any member.
            const auto stable=c.serialize_once();
            check(c.advance(1,{}).status==limit_exceeded && c.serialize_once()==stable);
            Bytes first; const auto trust=Engine::checkpoint(c,first);
            std::array order{helper,learner,stranger,buyer};
            unsigned permutations=0;
            do {
                Campaign copy;
                check(Engine::restore_bonds(copy,first,settings,trust)==ok && copy.usage().agenda_charge==cap);
                for (auto subject:order) {
                    const auto tick=copy.now();
                    const auto request=make_request(copy,tick,subject);
                    check(Engine::confirm_terminal(copy,request,{}).status==completed);
                    roundtrip(copy);
                    check(Engine::confirm_terminal(copy,request,{}).status==no_change);
                    check(copy.advance(tick+1,{0,64,64,64}).status==action_limit);
                    const auto step=copy.advance(tick+1,{64,64,64,64});
                    const auto& root=Engine::inspect(copy);
                    check((step.status==completed || step.status==limit_exceeded) && copy.now()==tick+1 &&
                          root.state().entity(subject)->lifecycle==typed::Lifecycle::deceased);
                    check(root.development_state->unclocked==3-tick);
                    if (subject==helper || subject==stranger)
                        check(root.development_state->rows.at(subject).death_tick==tick+1);
                    roundtrip(copy);
                }
                check(copy.now()==4);
                until(copy,5,1);
                for (auto subject : {helper,stranger}) {
                    const auto value=Engine::inspect(copy).read_development(market,subject);
                    const auto due=std::ranges::find(order,subject)-order.begin()+1;
                    check(value && value->terminal && value->chronology==d::split(due,subject==helper?3:7));
                }
                ++permutations;
            } while (std::next_permutation(order.begin(),order.end()));
            check(permutations==24);
            std::cout<<"H01 exact quota: 24/24 independent orders, two rows + two without rows, roundtrip PASS\n";
            continue;
        }
        if (scenario==3) {
            check(c.schedule(make_request(c,1,helper,701))==completed);until(c,2);
            check(Engine::inspect(c).state().entity(helper)->lifecycle==typed::Lifecycle::inactive);
            until(c,3);
        }
        if (scenario==2) {
            // An earlier independent control ID at H1's due tick must not
            // strand the source. It may spend its own key, not H1's reserve.
            auto gift=personal_fixture::gift(c.last_agenda_id()+1,4,1,learner,false);
            std::get<AgendaTransfer>(gift.payload).provenance=97;
            check(c.schedule(gift)==completed);
            AgendaRequest stop;
            stop.key={2,AgendaClass::control,c.last_agenda_id()+1};stop.actor=gift.actor;
            stop.payload=AgendaControl{AgendaControlKind::cancel,gift.key.id,0,12,7,97};
            check(c.schedule(stop)==completed);
            check(c.schedule(make_request(c,1,helper))==completed);
            until(c,1);
        } else {
            const auto subject=helper;
            const auto stable=c.serialize_once();
            check(c.advance(edge,{}).status==limit_exceeded && c.now()<edge && c.serialize_once()==stable);
            const auto request=make_request(c,c.now(),subject);
            check(Engine::confirm_terminal(c,request,{0,64,64,64}).status==action_limit && c.serialize_once()==stable);
            const auto confirmed=Engine::confirm_terminal(c,request,{}).status;
            if(confirmed!=completed) std::cerr << "source status " << static_cast<unsigned>(confirmed) << " tick " << c.now() << std::endl;
            check(confirmed==completed);
            check(Engine::confirm_terminal(c,request,{}).status==no_change);
            roundtrip(c);
            if(scenario==0)emit("origin");
            check(Engine::confirm_terminal(c,request,{}).status==no_change);
        }
        const auto subject=helper;
        const auto due=Engine::inspect(c).vital_pending()->request.key.due+1;
        check(c.advance(due,{0,64,64,64}).status==action_limit);
        until(c,due,1);
        const auto death=Engine::inspect(c).read_development(market,subject);
        check(death && death->terminal && death->chronology==d::split(static_cast<std::int64_t>(due),3));
        roundtrip(c); if(scenario==0)emit("terminal"); until(c,edge+1,1);
        check(Engine::inspect(c).read_development(market,subject)->chronology==death->chronology);
    }
}

// Custody captured from the unmodified REV-04 or REV-05 engine. Only
// the two V2 carriers are used here (no sealed clocks, modes or inherited pairs).
// Keep the report separate from the image, just as the real reader does.
void legacy_activation_cut(bool parent, bool integrated, const Bytes& source,
                           const Bytes& prefix, const b::Config& settings,
                           const b::CoreVitalPolicy& policy, const std::shared_ptr<const Authority>& authority,
                           const std::shared_ptr<const b::Seal>& report, Campaign& dest,
                           bool residual=false) {
    const auto path=std::filesystem::path(CORERPG_SOURCE_DIR)/
        (residual?"tests/fixtures/development-h02-r1":"tests/fixtures/development-h02")/
        (integrated?"integrated.txt":"independent.txt");
    auto hex=[](const auto& bytes) {
        constexpr char digits[]="0123456789abcdef";
        std::string text;
        for (auto byte:bytes) { text+=digits[byte>>4]; text+=digits[byte&15]; }
        return text;
    };
    if (parent) {
        check(report && report->vital_anchors.empty() && report->modes.empty() && report->inherited.empty() &&
            !report->checkpoint && !report->development_checkpoint && !report->development_admission &&
            report->admissions.empty() && report->direct_origins.empty());
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out(path);
        out<<report->migration.source_size<<' '<<report->migration.target_size<<' '<<report->migration.activation_id<<' '
           <<report->tick<<' '<<report->revision<<' '<<report->terminals<<' '<<report->entities<<' '<<report->generation<<'\n'
           <<report->members.size()<<' '<<report->pending.size()<<'\n';
        for(const auto& [id,life]:report->members) out<<id<<' '<<static_cast<unsigned>(life)<<'\n';
        for(auto id:report->pending) out<<id<<'\n';
        for (const auto& hash:{report->migration.source,report->migration.target,report->prefix,report->descriptor})
            out<<hex(hash)<<'\n';
        out<<hex(report->annex)<<'\n'<<hex(prefix)<<'\n';
        if (residual) out<<hex(source)<<'\n';
        check(out.good());
    }
    std::ifstream in(path);
    check(in.good());
    auto trust=std::make_shared<b::Seal>();
    trust->vital=policy; trust->authority=authority; trust->lineage=branch;
    trust->independent_vital=!integrated;
    if (!integrated) trust->vital_manifest.assign(settings.manifest.begin(),settings.manifest.end());
    auto& migration=trust->migration;
    check(bool(in>>migration.source_size>>migration.target_size>>migration.activation_id>>
        trust->tick>>trust->revision>>trust->terminals>>trust->entities>>trust->generation));
    std::size_t members{},pending{};
    check(bool(in>>members>>pending) && members==4 && pending==(residual?4:1));
    for(std::size_t i=0;i<members;++i) {
        U id{}; unsigned life{};
        check(bool(in>>id>>life));
        trust->members.emplace_back(id,static_cast<typed::Lifecycle>(life));
    }
    for(std::size_t i=0;i<pending;++i) {U id{};check(bool(in>>id));trust->pending.insert(id);}
    auto bytes=[&] {
        std::string value; check(bool(in>>value) && value.size()%2==0);
        Bytes result;
        for(std::size_t i=0;i<value.size();i+=2)
            result.push_back(static_cast<std::uint8_t>(std::stoul(value.substr(i,2),nullptr,16)));
        return result;
    };
    for(auto* hash:{&migration.source,&migration.target,&trust->prefix,&trust->descriptor}) {
        auto value=bytes(); check(value.size()==hash->size()); std::ranges::copy(value,hash->begin());
    }
    trust->annex=bytes();
    const auto image=bytes();
    if (residual) check(bytes()==source);
    check(migration.source_size==source.size() && migration.source==HistoryPersistence::hash(source) &&
        migration.target_size==image.size() && migration.target==HistoryPersistence::hash(image));
    if(parent) check(image==prefix);
    const auto before=dest.serialize_once();
    const auto result=Engine::restore_bonds(dest,image,settings,trust);
    if (parent) check(result==ok && dest.serialize_once()==image);
    else {
        check(result==CampaignArchiveStatus::core_rejected && dest.serialize_once()==before);
        if (residual) {
            Campaign empty;
            check(Engine::restore_bonds(empty,image,settings,trust)==CampaignArchiveStatus::core_rejected &&
                empty.revision()==0 && empty.last_agenda_id()==0 && empty.usage().agenda_charge==0);
            check(Engine::restore_bonds(dest,image,settings,trust)==CampaignArchiveStatus::core_rejected &&
                dest.serialize_once()==before);
        }
    }
    std::cout<<(residual?"H02-R1 authentic REV05":"H02 authentic REV04")<<" sealed image "<<(parent?"accepted by parent":"rejected atomically")<<std::endl;
}

// H02: real public scheduling/propagation cuts, not edited timeline bytes.
void activation_cut(bool parent=false) {
    for (bool integrated : {false,true}) for (bool v2 : {false,true}) {
        auto p=project_policy();
        if (!integrated) {
            p.organization_rules.reset(); p.production_manifest.clear();
            p.logistics_rules.reset(); p.autonomy_rules.reset();
        }
        const auto profile=inventory_profile();
        const auto catalog=integrated ? two_sessions() : corerpg::psych::initiative::Catalog{};
        auto authority=std::make_shared<Authority>();
        const b::CoreVitalPolicy policy=v2 ? b::CoreVitalPolicy{market,0,0,{
            {701,12,7,97,1,"stock","stock",true,2},
            {702,12,7,97,1,"stock","stock",false,3},
            {703,12,7,97,1,"stock","stock",true,1}}} : vital;
        const std::array profiles{model(1,3)};
        const std::array rows{d::Admission{helper,1,d::Origin::known,7,0,{0,0,0}}};
        const auto bind=d::binding(profiles), m=policy.binding();
        for (unsigned scenario=0;scenario<6;++scenario) {
            Bytes manifest(pack.begin(),pack.end());
            if (scenario!=5) manifest.insert(manifest.end(),bind.begin(),bind.end());
            manifest.insert(manifest.end(),m.begin(),m.end());
            std::cout<<"H02 carrier="<<integrated<<" V2="<<v2<<" scenario="<<scenario<<std::endl;
            Campaign base,old,source,dest;
            check(seed_inventory(base,p));
            if (!v2) for (auto actor:{helper,learner,stranger,buyer})
                check(base.enroll_temporal({{actor,mortality},{1,0,1000,1,true,1,{30}},0,{}},consent)==completed);
            Migration migration{};
            Campaign* original=&base;
            if (integrated) {
                check(old.enable_initiative(base.serialize_once(),profile,p,catalog,branch,migration,config().limits)==ok);
                check(source.enable_adaptation(old.serialize_once(),profile,p,catalog,branch,manifest,migration,config().limits)==ok);
                original=&source;
            }
            auto event=personal_fixture::gift(original->last_agenda_id()+1,
                (scenario==0 || scenario==5) ? original->now() : original->now()+1, scenario==3?777:1, buyer,false);
            std::get<AgendaTransfer>(event.payload).provenance=97;
            if (scenario<2 || scenario>=4) event.lifecycle.reset();
            check(original->schedule(event)==completed);
            if (scenario==1) {
                check(original->advance(event.key.due,{0,64,64,64}).status==action_limit);
                check(Engine::inspect(*original).timeline.continuation().has_value() && original->now()<event.key.due);
                check(!Engine::inspect(*original).current());
            } else if (scenario==2 || scenario==3) {
                const auto paused=original->advance(event.key.due,{1,64,64,64});
                check(paused.status==action_limit || (scenario==3 && paused.status==completed));
                check(original->pending().has_value() && Engine::inspect(*original).current());
                check(!Engine::inspect(*original).timeline.continuation());
            }
            const auto raw=original->serialize_once();
            check(!raw.empty());
            const auto cut=integrated?migration.activation_id:original->last_agenda_id();
            b::Config settings{profile,p,catalog,branch,manifest,cut,config().limits,nullptr,nullptr,!integrated};
            // Reopen the original source through its own authorized reader.
            Campaign reopened;
            const auto restore_source=[&](Campaign& target,const Bytes& bytes) {
                return integrated ? target.restore_adaptation(bytes,profile,p,catalog,branch,manifest,migration.activation_id,config().limits)
                                  : target.restore(bytes,profile,p,branch,config().limits);
            };
            check(restore_source(reopened,raw)==ok && reopened.serialize_once()==raw);
            check(seed_inventory(dest,p));
            const auto before=dest.serialize_once();
            auto sentinel=std::make_shared<const b::Seal>();
            std::shared_ptr<const b::Seal> seal=sentinel;
            const auto result=Engine::activate(dest,raw,settings,{},authority,1,seal,&policy);
            if (scenario==5) {
                // P01 without CRPGDEV retains its existing scheduling contract.
                check(result==ok && seal!=sentinel && !Engine::inspect(dest).development_pending);
                until(dest,event.key.due);
                check(Engine::inspect(dest).timeline.find(event.key.id)->receipt.state==TimedState::accepted);
            } else if (scenario==4) {
                check(result==ok && seal!=sentinel);
                check(Engine::activate_development(dest,profiles,rows)==completed);
                until(dest,event.key.due);
                check(Engine::inspect(dest).timeline.find(event.key.id)->receipt.state==TimedState::accepted);
            } else if (parent) {
                std::cout<<"parent seal status="<<static_cast<unsigned>(result)<<std::endl;
                check(result==ok);
                {
                    const auto prefix=dest.serialize_once();
                    check(Engine::activate_development(dest,profiles,rows)==authorization_required);
                    check(dest.advance(event.key.due,{}).status==authorization_required);
                    Campaign reloaded;
                    check(Engine::restore_bonds(reloaded,prefix,settings,seal)==ok);
                    check(Engine::activate_development(reloaded,profiles,rows)==authorization_required);
                    std::cout<<"parent deadlock reproduced"<<std::endl;
                    if (v2 && scenario==0) {
                        Campaign legacy; check(seed_inventory(legacy,p));
                        legacy_activation_cut(true,integrated,raw,prefix,settings,policy,authority,seal,legacy);
                    }
                }
                continue;
            } else {
                check(result==CampaignArchiveStatus::profile_incompatible && dest.serialize_once()==before && seal==sentinel);
                if (v2 && scenario==0)
                    legacy_activation_cut(false,integrated,raw,{},settings,policy,authority,seal,dest);
                check(original->serialize_once()==raw && reopened.serialize_once()==raw);
                Campaign empty;
                check(Engine::activate(empty,raw,settings,{},authority,1,seal,&policy)==
                    CampaignArchiveStatus::profile_incompatible && seal==sentinel);
                // Repeated refusal must remain atomic.
                check(Engine::activate(dest,raw,settings,{},authority,1,seal,&policy)!=ok &&
                    dest.serialize_once()==before && seal==sentinel);
                // Drain only the original authorized reader, never unfreeze a sealed prefix.
                if (scenario==3) {
                    const auto owed=reopened.pending(); check(owed.has_value());
                    check(reopened.acknowledge(*owed)==completed);
                }
                until(reopened,event.key.due);
                check(!reopened.pending() && !Engine::inspect(reopened).current() &&
                    !Engine::inspect(reopened).timeline.continuation());
                check(Engine::inspect(reopened).timeline.find(event.key.id)->receipt.state==TimedState::accepted);
                const auto clean=reopened.serialize_once();
                if (!integrated) settings.adaptation_cut=reopened.last_agenda_id();
                check(Engine::activate(dest,clean,settings,{},authority,1,seal,&policy)==ok && seal!=sentinel);
                pending_prefix(dest,settings,seal);
                check(Engine::activate_development(dest,profiles,rows)==completed);
            }
            Bytes played;
            const auto custody=Engine::checkpoint(dest,played);
            Campaign restored;
            check(custody && Engine::restore_bonds(restored,played,settings,custody)==ok &&
                restored.serialize_once()==played);
            std::cout<<"H02 PASS"<<std::endl;
        }
    }
}

// H02-R1: a legal future direct edit can reserve the very identity
// needed by development admission. Exercise both carriers and vital policies.
void activation_edit_cut(bool parent=false) {
    for (bool integrated : {false,true}) for (bool v2 : {false,true}) {
        auto p=project_policy();
        if (!integrated) {
            p.organization_rules.reset(); p.production_manifest.clear();
            p.logistics_rules.reset(); p.autonomy_rules.reset();
        }
        const auto profile=inventory_profile();
        const auto catalog=integrated ? two_sessions() : corerpg::psych::initiative::Catalog{};
        auto authority=std::make_shared<Authority>();
        const b::CoreVitalPolicy policy=v2 ? b::CoreVitalPolicy{market,0,0,{
            {701,12,7,97,1,"stock","stock",true,2},
            {702,12,7,97,1,"stock","stock",false,3},
            {703,12,7,97,1,"stock","stock",true,1}}} : vital;
        const std::array profiles{model(1,3)};
        const auto bind=d::binding(profiles), m=policy.binding();
        for (unsigned scenario=0;scenario<5;++scenario) {
            // Existing P01 V2 policy rejects dependency selectors (subsystem 0);
            // that independent contract is not changed by H02-R1.
            if (v2 && scenario==4) continue;
            const bool conflict=scenario==0, p01=scenario==3;
            Bytes manifest(pack.begin(),pack.end());
            if (!p01) manifest.insert(manifest.end(),bind.begin(),bind.end());
            manifest.insert(manifest.end(),m.begin(),m.end());
            std::cout<<"H02-R1 carrier="<<integrated<<" V2="<<v2<<" scenario="<<scenario<<std::endl;
            Campaign base,old,source,dest;
            check(seed_inventory(base,p));
            if (!v2) for (auto actor:{helper,learner,stranger,buyer})
                check(base.enroll_temporal({{actor,mortality},{1,0,1000,1,true,1,{30}},0,{}},consent)==completed);
            // Positive controls: an unrelated axis, a same-axis non-member,
            // and the dependency selector of an unrelated pre-existing anchor.
            if (scenario==1 || scenario==2 || scenario==4) {
                const auto owner=scenario==2?seller:helper;
                const auto axis=scenario==2?902U:904U;
                check(base.enroll_temporal({{owner,axis},{1,0,1000,1,true,0,{}},0,
                    scenario==4?TemporalDependencies{81}:TemporalDependencies{}},consent)==completed);
            }
            Migration migration{};
            Campaign* original=&base;
            if (integrated) {
                check(old.enable_initiative(base.serialize_once(),profile,p,catalog,branch,migration,config().limits)==ok);
                check(source.enable_adaptation(old.serialize_once(),profile,p,catalog,branch,manifest,migration,config().limits)==ok);
                original=&source;
            }
            std::vector<AgendaRequest> edits;
            auto queue=[&](EntityId owner, std::uint32_t axis, U dependency=0) {
                auto event=physiology_fixture::effort(owner,original->last_agenda_id()+1,1,2,dependency);
                if (!dependency) std::get<AgendaTemporalChange>(event.payload).identity={owner,axis};
                check(original->schedule(event)==completed);
                edits.push_back(event);
            };
            if (conflict || p01) for (auto owner:{helper,learner,stranger,buyer}) queue(owner,902);
            else if (scenario==2) queue(seller,902);
            else queue(helper,904,scenario==4?81:0);
            check(original->now()==0 && !Engine::inspect(*original).current() &&
                !Engine::inspect(*original).timeline.continuation());
            const auto raw=original->serialize_once();
            const auto cut=integrated?migration.activation_id:original->last_agenda_id();
            b::Config settings{profile,p,catalog,branch,manifest,cut,config().limits,nullptr,nullptr,!integrated};
            Campaign reopened;
            const auto restore_source=[&](Campaign& target,const Bytes& bytes) {
                return integrated ? target.restore_adaptation(bytes,profile,p,catalog,branch,manifest,migration.activation_id,config().limits)
                                  : target.restore(bytes,profile,p,branch,config().limits);
            };
            check(!raw.empty() && restore_source(reopened,raw)==ok && reopened.serialize_once()==raw);
            check(seed_inventory(dest,p));
            const auto before=dest.serialize_once();
            auto sentinel=std::make_shared<const b::Seal>();
            std::shared_ptr<const b::Seal> seal=sentinel;
            const auto result=Engine::activate(dest,raw,settings,{},authority,1,seal,&policy);
            const std::array rows{d::Admission{helper,1,d::Origin::known,7,0,{0,0,0}}};
            if (conflict && parent) {
                check(result==ok && seal!=sentinel);
                const auto prefix=dest.serialize_once();
                pending_prefix(dest,settings,seal);
                for (auto owner:{helper,learner,stranger,buyer}) {
                    const std::array candidate{d::Admission{owner,1,d::Origin::known,7,0,{0,0,0}}};
                    check(Engine::activate_development(dest,profiles,candidate)==key_conflict &&
                          dest.serialize_once()==prefix);
                }
                check(Engine::activate_development(dest,profiles,{})==authorization_required &&
                    dest.advance(1,{}).status==authorization_required && dest.serialize_once()==prefix);
                if (v2) {
                    Campaign legacy; check(seed_inventory(legacy,p));
                    legacy_activation_cut(true,integrated,raw,prefix,settings,policy,authority,seal,legacy,true);
                }
                std::cout<<"H02-R1 parent: all four admissions blocked after restore"<<std::endl;
                continue;
            }
            if (conflict) {
                check(result==CampaignArchiveStatus::profile_incompatible && dest.serialize_once()==before && seal==sentinel);
                if (v2) legacy_activation_cut(false,integrated,raw,{},settings,policy,authority,seal,dest,true);
                Campaign empty;
                check(Engine::activate(empty,raw,settings,{},authority,1,seal,&policy)==
                    CampaignArchiveStatus::profile_incompatible && seal==sentinel &&
                    empty.revision()==0 && empty.last_agenda_id()==0 && empty.usage().agenda_charge==0);
                check(Engine::activate(dest,raw,settings,{},authority,1,seal,&policy)==
                    CampaignArchiveStatus::profile_incompatible && dest.serialize_once()==before && seal==sentinel);
                check(original->serialize_once()==raw && reopened.serialize_once()==raw);
                // No anchor exists: execute the original edits under the
                // original reader and preserve their genuine rejected receipts.
                until(reopened,1);
                for (const auto& event:edits) {
                    const auto* receipt=Engine::inspect(reopened).timeline.find(event.key.id);
                    check(receipt && corerpg::detail::same_request(receipt->request,event) && receipt->receipt.state==TimedState::rejected);
                }
                const auto clean=reopened.serialize_once();
                if (!integrated) settings.adaptation_cut=reopened.last_agenda_id();
                check(Engine::activate(dest,clean,settings,{},authority,1,seal,&policy)==ok && seal!=sentinel);
                pending_prefix(dest,settings,seal);
                check(Engine::activate_development(dest,profiles,rows)==completed);
            } else {
                check(result==ok && seal!=sentinel);
                if (!p01) {
                    pending_prefix(dest,settings,seal);
                    check(Engine::activate_development(dest,profiles,rows)==completed);
                } else check(!Engine::inspect(dest).development_pending);
                until(dest,1);
            }
            for (const auto& event:edits) {
                const auto* receipt=Engine::inspect(dest).timeline.find(event.key.id);
                check(receipt && corerpg::detail::same_request(receipt->request,event) &&
                    receipt->receipt.state==(conflict||p01?TimedState::rejected:TimedState::accepted));
            }
            Bytes played;
            const auto custody=Engine::checkpoint(dest,played);
            Campaign restored;
            check(custody && Engine::restore_bonds(restored,played,settings,custody)==ok &&
                restored.serialize_once()==played);
            std::cout<<"H02-R1 PASS"<<std::endl;
        }
    }
}

void historical_frontier(const std::filesystem::path& directory, bool write_parent=false) {
    for (bool integrated : {false,true}) {
        auto p=project_policy();
        if (!integrated) {
            p.organization_rules.reset(); p.production_manifest.clear();
            p.logistics_rules.reset(); p.autonomy_rules.reset();
        }
        const auto profile=inventory_profile();
        const auto catalog=integrated ? two_sessions() : corerpg::psych::initiative::Catalog{};
        auto authority=std::make_shared<Authority>();
        const b::CoreVitalPolicy policy{market,0,0,{
            {701,12,7,97,1,"stock","stock",true,2},
            {702,12,7,97,1,"stock","stock",false,3},
            {703,12,7,97,1,"stock","stock",true,1}}};
        auto profiles=std::array{model(1,3)};
        profiles[0].axes[1].maximum=42;
        profiles[0].axes[2].maximum=28;
        Bytes manifest(pack.begin(),pack.end());
        const auto bind=d::binding(profiles), m=policy.binding();
        manifest.insert(manifest.end(),bind.begin(),bind.end());manifest.insert(manifest.end(),m.begin(),m.end());
        Campaign base, old, source, c;
        check(seed_inventory(base,p));
        authority->first_new=Engine::inspect(base).world.entity_count()+1;
        Migration migration{};
        auto raw=base.serialize_once();
        if (integrated) {
            check(old.enable_initiative(raw,profile,p,catalog,branch,migration,config().limits)==ok);
            check(source.enable_adaptation(old.serialize_once(),profile,p,catalog,branch,manifest,migration,config().limits)==ok);
            raw=source.serialize_once();
        }
        const b::Config settings{profile,p,catalog,branch,manifest,migration.activation_id,config().limits,
            nullptr,nullptr,!integrated};
        std::shared_ptr<const b::Seal> seal;
        check(Engine::activate(c,raw,settings,{},authority,1,seal,&policy)==ok);
        const std::array rows{d::Admission{helper,1,d::Origin::known,7,0,{0,0,0}}};
        check(Engine::activate_development(c,profiles,rows)==completed);
        Bytes initial;
        const auto initial_trust=Engine::checkpoint(c,initial);
        check(bool(initial_trust));
        const auto edits=[&](U tick) {
            auto a=physiology_fixture::effort(helper,c.last_agenda_id()+1,tick,0,0,42);
            std::get<AgendaTemporalChange>(a.payload).identity={helper,902};
            auto b=physiology_fixture::effort(helper,a.key.id+1,tick,0,0,28);
            std::get<AgendaTemporalChange>(b.payload).identity={helper,903};
            check(c.schedule(a)==completed && c.schedule(b)==completed);
            return std::array{a,b};
        };
        const auto accepted=[&](const auto& pair) {
            for (const auto& r:pair)
                check(Engine::inspect(c).timeline.find(r.key.id)->receipt.state==TimedState::accepted);
        };
        const auto reload=[&] {
            Bytes bytes;
            const auto trust=Engine::checkpoint(c,bytes);
            Campaign other;
            check(trust && Engine::restore_bonds(other,bytes,settings,trust)==ok &&
                other.serialize_once()==bytes);
        };
        const auto stem=integrated?"integrated":"independent";
        const auto image_path=directory/(std::string(stem)+".bin");
        const auto custody_path=directory/(std::string(stem)+".custody");
        if (write_parent) {
            auto pair=edits(10);
            until(c,10); accepted(pair);
            until(c,12); reload();
            Bytes image;
            const auto trusted=Engine::checkpoint(c,image);
            check(trusted && trusted->checkpoint && trusted->development_checkpoint &&
                trusted->development_admission && trusted->admissions.empty() && trusted->direct_origins.empty());
            Bytes custody;
            for (const auto& digest:{*trusted->checkpoint,*trusted->development_checkpoint,
                                      *trusted->development_admission,trusted->committed_origins})
                custody.insert(custody.end(),digest.begin(),digest.end());
            save(image_path,image); save(custody_path,custody);
            std::cout<<"H01-R1 REV-02 genuine accepted double edit, checkpoint + restore PASS "<<stem<<std::endl;
            continue;
        }
        // The previous writer confirmed both edits. A final image with both
        // rates zero fits, but passing the first late key required an
        // unavailable next source opportunity.
        auto trusted=std::make_shared<b::Seal>(*seal);
        const auto custody=load(custody_path);
        check(custody.size()==4*HistoryHash{}.size());
        auto digest=[&](std::size_t n) {
            HistoryHash h{};
            std::ranges::copy(std::span{custody}.subspan(n*h.size(),h.size()),h.begin());
            return h;
        };
        trusted->checkpoint=digest(0);
        trusted->development_checkpoint=digest(1);
        trusted->development_admission=digest(2);
        trusted->committed_origins=digest(3);
        const auto image=load(image_path);
        check(HistoryPersistence::hash(image)==digest(0) && digest(1)==digest(0));
        const auto status=Engine::restore_bonds(c,image,settings,trusted);
        std::cout<<"H01-R1 predecessor restore "<<stem<<" status="<<static_cast<unsigned>(status)<<std::endl;
        check(status==CampaignArchiveStatus::core_rejected && c.serialize_once()==initial);

        // One tick earlier both changes are valid and round-trip.
        auto early=edits(9);
        until(c,9); accepted(early); until(c,12); reload();
        check(Engine::restore_bonds(c,initial,settings,initial_trust)==ok);
        // At the exact frontier the first later key must wait. A real
        // terminal proof at this tick makes both edits and control reachable.
        auto late=edits(10);
        check(c.advance(10,{}).status==limit_exceeded && c.now()==10);
        for (const auto& r:late)
            check(Engine::inspect(c).timeline.find(r.key.id)->receipt.state==TimedState::pending);
        reload();
        AgendaRequest terminal;
        terminal.key={10,AgendaClass::autonomous,c.last_agenda_id()+1};terminal.actor=market;
        terminal.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},learner,market,{},"stock","stock",1};
        check(Engine::confirm_terminal(c,terminal,{}).status==completed);
        reload();
        until(c,10); accepted(late); reload();
        until(c,11); reload();
        check(Engine::inspect(c).state().entity(learner)->lifecycle==typed::Lifecycle::deceased);
        until(c,12); reload();
        std::cout<<"H01-R1 earlier + exact frontier with authentic proof PASS "<<stem<<std::endl;
    }
}

void staffing_privacy(bool competing=false, bool parent=false, const std::filesystem::path& frames={}) {
    namespace cf=continuity_fixture;
    auto p=project_policy();
    auto& configuration=p.organization_rules->continuity.front();
    configuration.provisional_qualification=cf::provisional;
    configuration.emergency_supervisor=cf::reserve_supervisor;
    configuration.emergency_ticks=2;
    configuration.supervised_action=6;
    configuration.minimum_qualified=1;
    configuration.automatic=false;
    if (competing) {
        // The helper is eligible by appointment alone, outside BOTH lists.
        configuration.competing_posts={cf::support_post};
        p.organization_rules->posts[1].action=6;
        p.organization_rules->posts[0].candidates={learner};
        p.organization_rules->posts[1].candidates={learner};
    }
    const auto profile=inventory_profile();
    const auto catalog=two_sessions();
    auto authority=std::make_shared<Authority>();
    authority->institutional=true;
    const b::CoreVitalPolicy policy{market,0,0,{
        {701,12,7,97,1,"stock","stock",true,2},
        {702,12,7,97,1,"stock","stock",false,3},
        {703,12,7,97,1,"stock","stock",true,1}}};
    std::array profiles{model(1,3)};
    if (competing) profiles.front().gates={{6,0,2}};
    Bytes manifest(pack.begin(),pack.end());
    const auto bind=d::binding(profiles), m=policy.binding();
    manifest.insert(manifest.end(),bind.begin(),bind.end());manifest.insert(manifest.end(),m.begin(),m.end());
    Campaign base,old,source;
    check(seed_inventory(base,p));
    std::map<EntityId,U> evidence;
    for (auto actor:{helper,learner,cf::reserve_supervisor}) {
        auto event=personal_fixture::gift(base.last_agenda_id()+1,1,1,actor,false);
        if (actor==helper) {event.actor=seller;std::get<AgendaTransfer>(event.payload).source=seller;}
        std::get<AgendaTransfer>(event.payload).provenance=97;
        check(base.schedule(event)==completed);
        evidence.emplace(actor,event.key.id);
    }
    until(base,1);
    Migration migration{};
    check(old.enable_initiative(base.serialize_once(),profile,p,catalog,branch,migration,config().limits)==ok);
    check(source.enable_adaptation(old.serialize_once(),profile,p,catalog,branch,manifest,migration,config().limits)==ok);
    b::Config settings{profile,p,catalog,branch,manifest,migration.activation_id,config().limits};
    Campaign present,absent;
    std::shared_ptr<const b::Seal> seal;
    check(Engine::activate(present,source.serialize_once(),settings,{},authority,1,seal,&policy)==ok);
    const auto prefix=present.serialize_once();
    check(Engine::restore_bonds(absent,prefix,settings,seal)==ok);
    // At tick 3 the unlisted nominal is eligible. At 4 maturity reaches
    // 21, closing action 6 only in the world with the helper's row.
    const std::array private_rows{d::Admission{helper,1,d::Origin::known,7,0,{30,competing?12:0,0}},
                                  d::Admission{learner,1,d::Origin::known,9,0,{30,0,0}},
                                  d::Admission{cf::reserve_supervisor,1,d::Origin::known,8,0,{30,0,0}}};
    const std::array no_rows{d::Admission{stranger,1,d::Origin::known,7,0,{30,0,0}}};
    check(Engine::activate_development(present,profiles,private_rows)==completed);
    if (competing)
        check(Engine::activate_development(absent,profiles,std::span{private_rows}.subspan(1))==completed);
    else check(Engine::activate_development(absent,profiles,no_rows)==completed);
    std::map<Campaign*,U> public_acts;
    for (Campaign* c:{&present,&absent}) {
        for (auto actor:{helper,learner,cf::reserve_supervisor}) {
            cf::queue(*c,2,buyer,{org::Operation::affiliate,cf::workshop_unit,actor,{},0,0,1});
            const auto evaluation=cf::queue(*c,2,buyer,{org::Operation::assess,cf::workshop_unit,actor,{},evidence.at(actor),0,8});
            cf::queue(*c,2,buyer,{org::Operation::certify,cf::workshop_unit,actor,{},evaluation,0,
                                 !competing && actor==learner?cf::provisional:cf::qualification});
        }
        if (competing) {
            using Op=org::Operation;
            const auto appointment=cf::queue(*c,3,buyer,{Op::appoint,cf::support_post,helper,{},0,0,0,{3,20}});
            const auto first=cf::queue(*c,4,buyer,{Op::audit_staff,cf::lead_post});
            const auto release=cf::queue(*c,5,buyer,{Op::release,cf::support_post,{},{},appointment});
            const auto replacement=cf::queue(*c,5,buyer,{Op::appoint,cf::support_post,learner,{},0,0,0,{5,20}});
            until(*c,5);
            for (auto event:{appointment,first,release,replacement})
                check(c->organization_result(buyer,event)==TimedState::accepted);
            const auto old=c->staffing_report(buyer,cf::lead_post);
            check(old && old->id==first && old->tick==4 && old->qualified==1 && old->available==unsigned(c==&absent));
            const std::string world=c==&present?"profile":"no-profile";
            // Optional cross-build check. Read the actual parent bytes with
            // independently regenerated, identical scenario custody.
            const auto compare_frame=[&](Bytes& bytes,const std::string& suffix) {
                if (frames.empty()) return;
                const auto file=frames/(world+"-"+suffix);
                if (parent) save(file,bytes);
                else {
                    auto legacy=load(file);
                    check(legacy==bytes);
                    bytes=std::move(legacy);
                }
            };
            // Two branches of the same authenticated state. One retains a
            // correction whose requested count came from the earlier audit.
            Bytes frame;
            const auto trust=Engine::checkpoint(*c,frame);
            check(trust && !frame.empty());
            compare_frame(frame,"old");
            for (bool retain_order:{false,true}) {
                Campaign fork;
                check(Engine::restore_bonds(fork,frame,settings,trust)==ok && fork.serialize_once()==frame);
                auto report=[&] { return fork.staffing_report(buyer,cf::lead_post); };
                auto check_visibility=[&](EntityId owner,bool visible) {
                    authority->denied_owner=owner;
                    check(report().has_value()==visible);
                    check(fork.organization_result(buyer,first)==TimedState::accepted);
                    authority->denied_owner={};
                };
                if (!retain_order) {
                    authority->denied_owner=helper;
                    const auto denied=c->staffing_report(buyer,cf::lead_post);
                    check(denied.has_value()==parent);
                    if (denied) check(denied->id==first && denied->available==old->available);
                    check(c->serialize_once()==frame);
                    authority->denied_owner={};
                }
                check_visibility(helper,parent);
                check_visibility(learner,false);
                check_visibility(stranger,true);
                check(report() && report()->id==first && report()->available==old->available &&
                      report()->issues==old->issues && fork.serialize_once()==frame);
                U order=0;
                if (retain_order) {
                    order=cf::queue(fork,6,buyer,{Op::correct_staff,cf::lead_post,configuration.responsible,{},
                        first,0,(U{1}<<16)|configuration.priority,{6,40}});
                    until(fork,6);
                    check(fork.organization_result(buyer,order)==TimedState::accepted);
                }
                const auto next=cf::queue(fork,7,buyer,{Op::audit_staff,cf::lead_post});
                until(fork,7);
                const auto fresh=report();
                check(fresh && fresh->id==next && fresh->tick==7 && fresh->available==0 &&
                      fresh->qualified==1 && fresh->correction==order && fresh->additional==unsigned(retain_order));
                check_visibility(helper,!retain_order || parent);
                check_visibility(learner,false);
                Bytes saved;
                const auto custody=Engine::checkpoint(fork,saved);
                check(custody && !saved.empty());
                compare_frame(saved,retain_order?"order":"fresh");
                authority->denied_owner=helper;
                check(Engine::restore_bonds(fork,saved,settings,custody)==ok &&
                    fork.serialize_once()==saved && report().has_value()==(!retain_order || parent));
                authority->denied_owner={};
                check(report() && report()->id==next && report()->available==0 && report()->correction==order);
                std::cout<<"H03 peer "<<world<<" correction="<<retain_order<<" available="<<old->available<<"->0"
                         <<" revoked-old="<<(parent?"visible":"hidden")
                         <<" refreshed="<<(retain_order && !parent?"hidden":"visible")<<" restore OK\n";
            }
            continue;
        }
        cf::queue(*c,3,buyer,{org::Operation::appoint,cf::lead_post,helper,{},0,0,0,{3,20}});
        cf::queue(*c,3,buyer,{org::Operation::review,cf::lead_post,{},{},0,0,0,{3,20}});
        until(*c,3);
        const auto coverage=c->coverage(buyer,cf::lead_post);
        check(coverage && coverage->on_duty==helper);
        public_acts[c]=cf::queue(*c,4,buyer,{org::Operation::audit_staff,cf::lead_post,{},{},0,0,0,{}});
        until(*c,4);
        check(c->staffing_report(buyer,cf::lead_post).has_value());
    }
    if (competing) return;
    authority->denied_owner=helper;
    for (Campaign* c:{&present,&absent}) {
        check(!c->coverage(buyer,cf::lead_post) && !c->staffing_report(buyer,cf::lead_post));
        // Revocation hides the private projection, not the public event.
        check(c->organization_result(buyer,public_acts.at(c))==TimedState::accepted);
    }
    authority->denied_owner={};
    for (Campaign* c:{&present,&absent}) {
        cf::queue(*c,5,helper,{org::Operation::absence,cf::workshop_unit,helper,{},0,0,9,{5,10}});
        cf::queue(*c,5,buyer,{org::Operation::review,cf::lead_post,{},{},0,0,0,{5,20}});
        until(*c,5);
        const auto result=c->coverage(buyer,cf::lead_post);
        check(result && result->mode==org::CoverageMode::supervised &&
            result->on_duty==learner && result->supervisor==cf::reserve_supervisor);
        check(c->staffing_report(buyer,cf::lead_post).has_value());
    }
    for (const auto owner:{helper,learner,cf::reserve_supervisor}) {
        authority->denied_owner=owner;
        for (Campaign* c:{&present,&absent}) {
            const bool exposed=parent && owner==helper;
            check(c->coverage(buyer,cf::lead_post).has_value()==exposed && !c->staffing_report(buyer,cf::lead_post));
            Bytes image;
            const auto proof=Engine::checkpoint(*c,image);
            check(proof && Engine::restore_bonds(*c,image,settings,proof)==ok && c->serialize_once()==image);
            check(c->coverage(buyer,cf::lead_post).has_value()==exposed && !c->staffing_report(buyer,cf::lead_post));
            check(c->organization_result(buyer,public_acts.at(c))==TimedState::accepted);
            std::cout<<"H03 supervised "<<(c==&present?"profile":"no-profile")<<" denied="
                     <<(owner==helper?"titular":owner==learner?"assignee":"supervisor")
                     <<" coverage="<<(exposed?"visible":"hidden")<<" report=hidden restore OK\n";
        }
    }
    authority->denied_owner={};
    for (Campaign* c:{&present,&absent}) {
        const auto coverage=c->coverage(buyer,cf::lead_post);
        check(coverage && coverage->mode==org::CoverageMode::supervised &&
              c->staffing_report(buyer,cf::lead_post).has_value());
    }
}

// Unlike REV-07's already-supervised fixture, the selected outcome itself
// differs. Each pair changes only one private admission; DVP stays active.
void coverage_privacy_differential(bool parent=false) {
    namespace cf=continuity_fixture;
    using Op=org::Operation;
    for (bool emergency:{false,true}) {
        auto p=project_policy();
        auto& seat=p.organization_rules->posts.front();
        auto& c=p.organization_rules->continuity.front();
        seat.candidates={learner};
        c.provisional_qualification=emergency?cf::provisional:0;
        c.emergency_supervisor=emergency?cf::reserve_supervisor:EntityId{};
        c.emergency_ticks=emergency?2:0;
        c.supervised_action=emergency?6:0;
        c.secondary_post={};
        c.minimum_qualified=1;
        c.automatic=false;
        const EntityId protected_owner=emergency?cf::reserve_supervisor:learner;
        const auto profile=inventory_profile();
        const auto catalog=two_sessions();
        auto authority=std::make_shared<Authority>();
        authority->institutional=true;
        const b::CoreVitalPolicy policy{market,0,0,{
            {701,12,7,97,1,"stock","stock",true,2},
            {702,12,7,97,1,"stock","stock",false,3},
            {703,12,7,97,1,"stock","stock",true,1}}};
        std::array profiles{model(1,3)};
        profiles.front().gates={{seat.action,0,2}};
        Bytes manifest(pack.begin(),pack.end());
        const auto bind=d::binding(profiles), m=policy.binding();
        manifest.insert(manifest.end(),bind.begin(),bind.end());
        manifest.insert(manifest.end(),m.begin(),m.end());
        Campaign base,old,source;
        check(seed_inventory(base,p));
        const std::array actors{helper,learner,cf::reserve_supervisor};
        std::map<EntityId,U> evidence;
        for (auto actor:actors) {
            auto event=personal_fixture::gift(base.last_agenda_id()+1,1,1,actor,false);
            if (actor==helper) {event.actor=seller;std::get<AgendaTransfer>(event.payload).source=seller;}
            std::get<AgendaTransfer>(event.payload).provenance=97;
            check(base.schedule(event)==completed);
            evidence.emplace(actor,event.key.id);
        }
        until(base,1);
        Migration migration{};
        check(old.enable_initiative(base.serialize_once(),profile,p,catalog,branch,migration,config().limits)==ok);
        check(source.enable_adaptation(old.serialize_once(),profile,p,catalog,branch,manifest,migration,config().limits)==ok);
        b::Config settings{profile,p,catalog,branch,manifest,migration.activation_id,config().limits};
        Campaign sealed;
        std::shared_ptr<const b::Seal> seal;
        check(Engine::activate(sealed,source.serialize_once(),settings,{},authority,1,seal,&policy)==ok);
        const auto prefix=sealed.serialize_once();
        for (bool has_row:{false,true}) {
            Campaign world;
            check(Engine::restore_bonds(world,prefix,settings,seal)==ok);
            std::vector<d::Admission> rows;
            for (auto actor:actors) {
                if (actor==protected_owner && !has_row) continue;
                // At tick 5 only this owner's maturity reaches 21.
                rows.push_back({actor,1,d::Origin::known,7,0,{30,actor==protected_owner?9:0,0}});
            }
            check(Engine::activate_development(world,profiles,rows)==completed);
            for (auto actor:actors) {
                cf::queue(world,2,buyer,{Op::affiliate,cf::workshop_unit,actor,{},0,0,1});
                const auto assessment=cf::queue(world,2,buyer,{Op::assess,cf::workshop_unit,actor,{},evidence.at(actor),0,8});
                cf::queue(world,2,buyer,{Op::certify,cf::workshop_unit,actor,{},assessment,0,
                    emergency && actor==learner?cf::provisional:cf::qualification});
            }
            cf::queue(world,3,buyer,{Op::appoint,cf::lead_post,helper,{},0,0,0,{3,20}});
            cf::queue(world,3,buyer,{Op::review,cf::lead_post,{},{},0,0,0,{3,20}});
            until(world,3);
            // The configured alternative matters even while the titular
            // covers the seat. The unrelated stranger must never block it.
            auto initial=world.coverage(buyer,cf::lead_post);
            check(initial && initial->on_duty==helper);
            authority->denied_owner=protected_owner;
            check(world.coverage(buyer,cf::lead_post).has_value()==parent);
            authority->denied_owner={};

            cf::queue(world,5,helper,{Op::absence,cf::workshop_unit,helper,{},0,0,9,{5,10}});
            const auto review=cf::queue(world,5,buyer,{Op::review,cf::lead_post,{},{},0,0,0,{5,20}});
            until(world,5);
            check(world.organization_result(buyer,review)==TimedState::accepted);
            const auto visible=world.coverage(buyer,cf::lead_post);
            check(visible && visible->titular==helper && visible->required);
            check(visible->on_duty==(has_row?EntityId{}:learner));
            if (!has_row && emergency)
                check(visible->mode==org::CoverageMode::supervised && visible->supervisor==cf::reserve_supervisor);

            Bytes image;
            const auto proof=Engine::checkpoint(world,image);
            check(proof && !image.empty());
            const auto check_denied=[&] {
                const auto denied=world.coverage(buyer,cf::lead_post);
                check(denied.has_value()==(parent && has_row));
                if (denied) check(!denied->on_duty.is_valid());
                check(world.organization_result(buyer,review)==TimedState::accepted);
                check(world.serialize_once()==image);
            };
            authority->denied_owner=protected_owner;
            check_denied();
            check(Engine::restore_bonds(world,image,settings,proof)==ok);
            check_denied();
            authority->denied_owner=stranger;
            auto recovered=world.coverage(buyer,cf::lead_post);
            check(recovered && recovered->on_duty==visible->on_duty &&
                  recovered->mode==visible->mode && recovered->substitution==visible->substitution);
            authority->denied_owner={};
            recovered=world.coverage(buyer,cf::lead_post);
            check(recovered && recovered->on_duty==visible->on_duty &&
                  recovered->mode==visible->mode && recovered->substitution==visible->substitution);
            check(world.serialize_once()==image);
            std::cout<<"H03-R1 "<<(emergency?"supervisor":"candidate")
                     <<" profile="<<has_row<<" selected="<<!has_row
                     <<" revoked="<<(parent && has_row?"visible":"hidden")
                     <<" restored; unrelated/regrant OK; review accepted\n";
        }
    }
}

}
int main(int argc,char** argv) {
    try {
        if(argc==2 && (std::string_view(argv[1])=="h03-r1" || std::string_view(argv[1])=="h03-r1-parent")) {
            coverage_privacy_differential(std::string_view(argv[1])=="h03-r1-parent");
            return 0;
        }
        if((argc==2 || argc==3) && (std::string_view(argv[1])=="h03" || std::string_view(argv[1])=="h03-parent")) {
            const bool parent=std::string_view(argv[1])=="h03-parent";
            staffing_privacy(true,parent,argc==3 ? std::filesystem::path(argv[2]) : std::filesystem::path{});
            staffing_privacy(false,parent);
            return 0;
        }
        if(argc==2 && std::string_view(argv[1])=="h02-r1-parent") { activation_edit_cut(true); return 0; }
        if(argc==2 && std::string_view(argv[1])=="h02-r1") { activation_edit_cut(); return 0; }
        if(argc==2 && std::string_view(argv[1])=="h02-parent") { activation_cut(true); return 0; }
        if(argc==2 && std::string_view(argv[1])=="h02") { activation_cut(); return 0; }
        if(argc==3 && std::string_view(argv[1])=="write-parent-h01-r1") {
            historical_frontier(argv[2],true); return 0;
        }
        if(argc==3 && std::string_view(argv[1])=="h01-r1") {
            historical_frontier(argv[2]); return 0;
        }
        if(argc==3 && std::string_view(argv[1])=="read") {
            runtime(argv[2],true);
            for (bool integrated : {false,true}) boundary(integrated,true,argv[2],true);
            return 0;
        }
        if(argc==1) { activation_cut(); activation_edit_cut(); }
        arithmetic(); runtime(argc==3 ? std::filesystem::path(argv[2]):std::filesystem::path{}); integration(); domain_lifecycle();
        for (bool integrated : {false,true}) for (bool v2 : {false,true})
            boundary(integrated,v2,argc==3 ? std::filesystem::path(argv[2]):std::filesystem::path{});
        staffing_privacy();
        if(argc==1) { staffing_privacy(true); coverage_privacy_differential(); }
        historical_frontier(std::filesystem::path(CORERPG_SOURCE_DIR)/"docs/evidence/ud-03-07-i1/p02-rev04-h01/parent");
        std::cout << "Development arithmetic, runtime, persistence and lifecycle: PASS\n";
    }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
