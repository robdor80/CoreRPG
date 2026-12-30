#include "fixtures/bonds.hpp"
#include "fixtures/continuity_fixture.hpp"
#include "development_internal.hpp"
#include "persistence_internal.hpp"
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
    for(auto actor:{helper,learner,stranger,buyer})
        check(base.enroll_temporal({{actor,mortality},{actor==helper?3:1,0,1000,1,true,1,{30}},0,{}},consent)==completed);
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
    emit("final"); // two live rows retain two ticks (13 and 14) for independent controls
    const auto before=c.last_agenda_id(), rev=c.revision(), charge=c.usage().agenda_charge;
    const auto stable=c.serialize_once();
    check(c.advance(13,{}).status==limit_exceeded && c.now()==12 &&
        c.last_agenda_id()==before && c.revision()==rev && c.usage().agenda_charge==charge);
    check(c.serialize_once()==stable && c.advance(14,{}).status==limit_exceeded && c.serialize_once()==stable);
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
void boundary(bool integrated, bool v2, const std::filesystem::path& output) {
    auto p=project_policy();
    if (!integrated) {
        p.organization_rules.reset(); p.production_manifest.clear(); p.logistics_rules.reset(); p.autonomy_rules.reset();
        if (!v2) p.authorize=physiology_fixture::permit;
    }
    const auto profile=inventory_profile();
    const auto catalog=integrated ? two_sessions() : corerpg::psych::initiative::Catalog{};
    auto authority=std::make_shared<Authority>();
    const b::CoreVitalPolicy policy=v2 ? b::CoreVitalPolicy{market,0,0,{
        {701,12,7,97,1,"stock","stock",true,2},
        {702,12,7,97,1,"stock","stock",false,3},
        {703,12,7,97,1,"stock","stock",true,1}}} : vital;
    Campaign base, old, source;
    check(seed_inventory(base,p));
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
    for (unsigned scenario=0;scenario<(v2?6U:3U);++scenario) {
        std::cout << "REV02 boundary carrier=" << integrated << " V2=" << v2 << " scenario=" << scenario << std::endl;
        auto profiles=models;
        // V1 mortality at 10 -> control 11; V2 source at 0/1/3 -> next tick.
        const U edge=v2 ? (scenario==5?1000:scenario==2?2:scenario==3?4:scenario==4?2:1) : (scenario==2?1000:scenario?10:11);
        profiles[0].axes[0].maximum=static_cast<std::int64_t>(edge);
        profiles[1].axes[0].maximum=static_cast<std::int64_t>(edge);
        if (!v2 && scenario==2) profiles[1].axes[2].maximum=26;
        Bytes manifest(pack.begin(),pack.end());
        const auto bind=d::binding(profiles), m=policy.binding();
        manifest.insert(manifest.end(),bind.begin(),bind.end());manifest.insert(manifest.end(),m.begin(),m.end());
        Migration migration{};
        Bytes raw=base.serialize_once();
        if (integrated) {
            check(old.enable_initiative(raw,profile,p,catalog,branch,migration,config().limits)==ok);
            check(source.enable_adaptation(old.serialize_once(),profile,p,catalog,branch,manifest,migration,config().limits)==ok);
            raw=source.serialize_once();
        }
        b::Config settings{profile,p,catalog,branch,manifest,migration.activation_id,config().limits,nullptr,nullptr,!integrated};
        std::vector<d::Admission> rows{{(v2 && scenario==1) ? stranger : helper,1,d::Origin::known,7,0,{0,0,0}}};
        if (v2 && scenario==4) rows.push_back({stranger,2,d::Origin::known,8,0,{0,0,0}});
        if (!v2 && scenario==2) {
            rows.push_back({learner,2,d::Origin::unknown,0,0,{0,0,0}});
            rows.push_back({stranger,2,d::Origin::known,8,0,{0,0,0}});
        }
        U cap{};
        if (v2 && scenario==0) {
            Campaign probe;std::shared_ptr<const b::Seal> probe_seal;
            check(Engine::activate(probe,raw,settings,{},authority,1,probe_seal,&policy)==ok);
            check(Engine::activate_development(probe,profiles,rows)==completed);
            cap=probe.usage().agenda_charge;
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
        };
        if (scenario==0) emit("pending-activation");
        if (v2) {
            const auto direct=make_request(c,c.now(),helper);
            check(Engine::confirm_terminal(c,direct,{}).status!=completed && c.serialize_once()==prefix);
        }
        // Admission exactly at its limit is not a playable activation.
        auto bad=rows;bad[0].initial[0]=static_cast<std::int64_t>(edge);
        check(Engine::activate_development(c,profiles,bad)==limit_exceeded && c.serialize_once()==prefix);
        if (scenario==4 && v2) {
            auto tied=rows;tied[0].initial[0]=1;tied[1].initial[0]=1;
            check(Engine::activate_development(c,profiles,tied)==limit_exceeded && c.serialize_once()==prefix);
        }
        check(Engine::activate_development(c,profiles,rows)==completed);
        if (cap) check(c.usage().agenda_charge==cap);
        auto roundtrip=[&](Campaign& target) {
            Bytes bytes; auto trust=Engine::checkpoint(target,bytes);
            check(trust && Engine::restore_bonds(target,bytes,settings,trust)==ok && target.serialize_once()==bytes);
        };
        roundtrip(c);
        if (!v2) {
            if (scenario==2) {
                until(c,10);roundtrip(c);until(c,11);
                auto stable=c.serialize_once();
                check(c.advance(12,{}).status==limit_exceeded && c.serialize_once()==stable);
                roundtrip(c);
                continue;
            }
            if (scenario) {
                until(c,9);
                auto stable=c.serialize_once();
                check(c.advance(10,{}).status==limit_exceeded && c.serialize_once()==stable);
                roundtrip(c);
                check(c.advance(11,{}).status==limit_exceeded && c.serialize_once()==stable);
            } else {
                until(c,10); // authentic temporal source, not a synthetic death
                check(Engine::inspect(c).vital_pending());
                roundtrip(c);emit("origin");
                check(c.advance(11,{0,64,64,64}).status==action_limit);
                until(c,11,1);
                const auto death=Engine::inspect(c).read_development(market,helper);
                check(death && death->terminal && death->chronology==d::Exact{3,2,3});
                roundtrip(c);emit("terminal"); until(c,12,1);
            }
            continue;
        }
        if (scenario==5) {
            auto future=make_request(c,3,stranger);
            check(c.schedule(future)==completed);
            const auto edit=change(c,1,300);
            check(c.schedule(edit)==completed);
            until(c,2);
            check(Engine::inspect(c).timeline.find(edit.key.id)->receipt.state==TimedState::accepted);
            until(c,3);
            check(Engine::inspect(c).timeline.find(future.key.id)->receipt.state==TimedState::rejected &&
                  !Engine::inspect(c).vital_pending());
            roundtrip(c);
            const auto source=make_request(c,3,helper);
            check(Engine::confirm_terminal(c,source,{}).status==completed);
            until(c,4);roundtrip(c);
            check(Engine::inspect(c).read_development(market,helper)->terminal);
            continue;
        }
        if (scenario==4) {
            // Two coincident deadlines require two independent terminal slots.
            // A one-tick activation was rejected above. With two ticks they
            // can be spent in either order, without manufacturing group death.
            const auto stable=c.serialize_once();
            check(c.advance(1,{}).status==limit_exceeded && c.serialize_once()==stable);
            for (auto subject:{helper,stranger}) {
                const auto request=make_request(c,c.now(),subject);
                check(Engine::confirm_terminal(c,request,{}).status==completed);
                roundtrip(c);
                const auto next=c.now()+1;
                // The first H1 lands at the last ordinary key of the
                // survivor. The later crossing must wait for his source.
                const auto step=c.advance(next,{64,64,64,64});
                check((step.status==completed || step.status==limit_exceeded) && c.now()==next &&
                    Engine::inspect(c).state().entity(subject)->lifecycle==typed::Lifecycle::deceased);
                roundtrip(c);
            }
            until(c,3);
            continue;
        }
        if (scenario==1) {
            // A second subject's private axis blocks this origin, but his own
            // authentic terminal source can still consume its guarantee.
            const auto stable=c.serialize_once();
            check(Engine::confirm_terminal(c,make_request(c,0,helper),{}).status==limit_exceeded);
            check(c.schedule(make_request(c,0,helper))==limit_exceeded && c.serialize_once()==stable);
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
            const auto subject=scenario==1?stranger:helper;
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
        const auto subject=scenario==1?stranger:helper;
        const auto due=Engine::inspect(c).vital_pending()->request.key.due+1;
        check(c.advance(due,{0,64,64,64}).status==action_limit);
        until(c,due,1);
        const auto death=Engine::inspect(c).read_development(market,subject);
        check(death && death->terminal && death->chronology==d::split(static_cast<std::int64_t>(due),3));
        roundtrip(c); if(scenario==0)emit("terminal"); until(c,edge+1,1);
        check(Engine::inspect(c).read_development(market,subject)->chronology==death->chronology);
    }
}

void staffing_privacy() {
    namespace cf=continuity_fixture;
    auto p=project_policy();
    auto& configuration=p.organization_rules->continuity.front();
    configuration.provisional_qualification=cf::provisional;
    configuration.emergency_supervisor=cf::reserve_supervisor;
    configuration.emergency_ticks=2;
    configuration.supervised_action=6;
    configuration.minimum_qualified=1;
    configuration.automatic=false;
    const auto profile=inventory_profile();
    const auto catalog=two_sessions();
    auto authority=std::make_shared<Authority>();
    authority->institutional=true;
    const b::CoreVitalPolicy policy{market,0,0,{
        {701,12,7,97,1,"stock","stock",true,2},
        {702,12,7,97,1,"stock","stock",false,3},
        {703,12,7,97,1,"stock","stock",true,1}}};
    const std::array profiles{model(1,3)};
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
    const std::array private_rows{d::Admission{helper,1,d::Origin::known,7,0,{30,0,0}},
                                  d::Admission{cf::reserve_supervisor,1,d::Origin::known,8,0,{30,0,0}}};
    const std::array no_rows{d::Admission{stranger,1,d::Origin::known,7,0,{30,0,0}}};
    check(Engine::activate_development(present,profiles,private_rows)==completed);
    check(Engine::activate_development(absent,profiles,no_rows)==completed);
    std::map<Campaign*,U> public_acts;
    for (Campaign* c:{&present,&absent}) {
        for (auto actor:{helper,learner,cf::reserve_supervisor}) {
            cf::queue(*c,2,buyer,{org::Operation::affiliate,cf::workshop_unit,actor,{},0,0,1});
            const auto evaluation=cf::queue(*c,2,buyer,{org::Operation::assess,cf::workshop_unit,actor,{},evidence.at(actor),0,8});
            cf::queue(*c,2,buyer,{org::Operation::certify,cf::workshop_unit,actor,{},evaluation,0,
                                 actor==learner?cf::provisional:cf::qualification});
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
    authority->denied_owner=cf::reserve_supervisor;
    for (Campaign* c:{&present,&absent}) {
        check(!c->coverage(buyer,cf::lead_post) && !c->staffing_report(buyer,cf::lead_post));
        Bytes bytes;const auto trust=Engine::checkpoint(*c,bytes);
        check(trust && Engine::restore_bonds(*c,bytes,settings,trust)==ok &&
            !c->coverage(buyer,cf::lead_post) && !c->staffing_report(buyer,cf::lead_post));
    }
    authority->denied_owner={};
    for (Campaign* c:{&present,&absent}) {
        const auto coverage=c->coverage(buyer,cf::lead_post);
        check(coverage && coverage->mode==org::CoverageMode::supervised &&
              c->staffing_report(buyer,cf::lead_post).has_value());
    }
}

}
int main(int argc,char** argv) {
    try {
        if(argc==3 && std::string_view(argv[1])=="read") {runtime(argv[2],true); return 0;}
        arithmetic(); runtime(argc==3 ? std::filesystem::path(argv[2]):std::filesystem::path{}); integration(); domain_lifecycle();
        for (bool integrated : {false,true}) for (bool v2 : {false,true})
            boundary(integrated,v2,argc==3 ? std::filesystem::path(argv[2]):std::filesystem::path{});
        staffing_privacy();
        std::cout << "Development arithmetic, runtime, persistence and lifecycle: PASS\n";
    }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
