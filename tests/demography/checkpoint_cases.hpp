// Included in contracts.cpp after the private fixture helpers.
namespace checkpoint_cases {
using Buffer=dm::Bytes;
void print(std::span<const B> bytes) {
    constexpr char digits[]="0123456789abcdef";
    std::string hex;
    hex.reserve(bytes.size()*2);
    for (B x:bytes) { hex+=digits[x>>4]; hex+=digits[x&15]; }
    std::cout<<' '<<hex;
}
Buffer read() {
    std::string hex;
    check(bool(std::cin>>hex)&&hex.size()<1024*1024&&hex.size()%2==0);
    Buffer bytes;
    const auto digit=[](char x) {
        if (x>='0'&&x<='9') return x-'0';
        check(x>='a'&&x<='f');
        return x-'a'+10;
    };
    for (std::size_t i=0;i<hex.size();i+=2)
        bytes.push_back(static_cast<B>(16*digit(hex[i])+digit(hex[i+1])));
    return bytes;
}
// Only Python holds the test signing key and the independent current pointer.
struct Provider final:CheckpointProvider {
    Lineage native{};
    Buffer desc;
    SealBounds ceiling;
    Hash checkpoint{}, authority{};
    std::optional<SealProfile> profile;
    const SealProfile* initial_profile(Lineage l,const Hash& c,const Hash& a) const noexcept override {
        return l==native&&c==checkpoint&&a==authority&&profile?&*profile:nullptr;
    }
    void pin(const SealContext& ctx,const Stage& independent) {
        native=ctx.config.lineage;
        checkpoint=*ctx.certificate->checkpoint;
        authority=ctx.authority->digest();
        const auto snapshot=independent.process_timeline().snapshot();
        check(bool(snapshot.agenda));
        profile.emplace(SealProfile{ctx.cap,independent.budget(),ProcessProbe::usage(independent),
            snapshot.agenda->entry_bytes,snapshot.agenda->reserved_streams});
    }
    SealBounds bounds() const noexcept override {return ceiling;}
    bool revoked=false;
    mutable bool change_pointer=false;
    mutable unsigned reads=0;
    U registry_id(Lineage l) const noexcept override { return l==native&&!revoked?9:0; }
    Buffer descriptor() const override { return desc; }
    bool verify(std::span<const B> input,std::span<const B> sig) const override {
        std::cout<<"VERIFY";print(input);print(sig);std::cout<<std::endl;
        return read()==Buffer{1};
    }
    bool current(Lineage l,std::span<const B> pointer) const override {
        if (l!=native||revoked||(change_pointer&&++reads==2)) return false;
        std::cout<<"CURRENT";print(pointer);std::cout<<std::endl;
        return read()==Buffer{1};
    }
};
// Diagnostic trace across executables, independent of the DMP bytes.
// The caller compares each cut before and after the writer process exits.
Buffer exercise(Stage& original,Stage* replay,Registry& reg,const Provider& provider) {
    const auto flags=ProcessProbe::authority(original)->catalog().flags;
    const auto binding=ProcessProbe::binding(original);
    Buffer trace;
    auto put=[&](U x){for (unsigned n=0;n<8;++n) trace.push_back(static_cast<B>(x>>(8*n)));};
    const auto cut=[&]{
        if (replay) Image(original).verify(*replay,false);
        const Stage& s=replay?*replay:original;
        const auto digest=s.core_digest();
        trace.insert(trace.end(),digest.begin(),digest.end());
        put(s.now());put(s.last());put(s.revision());put(s.epoch());
        const auto& root=ProcessProbe::root(s);
        put(root.world.entity_count());put(root.timeline.terminal_count());
        put(root.direct_origins.size());
        for (auto id:root.direct_origins) put(id);
        for (U id:{0,1}) {
            const auto& x=*s.balance().counts(id);
            for (auto v:{x.v0,x.b,x.d,x.e,x.s,x.l,x.i,x.reserved_d}) put(v);
        }
        for (auto v:s.budget().held().values) put(v);
        for (auto v:s.budget().used().values) put(v);
        for (U id=1;id<=root.world.entity_count();++id) {
            const auto* member=s.balance().member(id);
            check(member);
            for (auto v:{id,member->type,member->unit,U(member->life),member->source}) put(v);
            put(stock_account_for(root.state(),id,"stock").value().value);
        }
    };
    cut();
    if (flags&4) {
        const bool aggregate=(flags&3)==1;
        ProcessCommand q{ProcessVerb::propose,{10,1,13,2,7,97,{{1,0,3}},1}};
        if (aggregate) q.intent.roles.push_back({2,0,0,key_of(original.balance().segments().front()),2});
        for (auto verb:{ProcessVerb::propose,ProcessVerb::start}) {
            if (verb==ProcessVerb::start) { q.verb=verb; q.attempt=1; q.intent.serial=2; }
            reg.approve(original,q,binding);
            const auto outcome=original.process(q);
            check(outcome&&(!replay||replay->process(q)==outcome));
            put(outcome->event);put(outcome->process);put(outcome->generation);
            put(outcome->created.size());
            for (auto id:outcome->created) put(id);
            cut();
            Stage& target=replay?*replay:original;
            const Image prior(target);
            check(target.process(q)==outcome);
            reg.visible=false;
            auto unknown=q;
            unknown.intent.serial=999;
            check(!target.process(q)&&!target.process(unknown));
            reg.visible=true;
            prior.verify(target);
        }
        check(original.balance().counts(0)->b>0);
    } else if ((flags&3)!=2) {
        CohortCommand cmd{CohortVerb::materialize,key_of(original.balance().segments()[0]),12,1,7,97,100,2,2,0};
        reg.approve(original,cmd,binding);
        const auto result=original.cohort(cmd);
        check(result&&result->created.size()==2&&(!replay||replay->cohort(cmd)==result));
        put(result->event);put(result->ordinal);
        for (auto id:result->created) put(id);
        cut();
        Stage& target=replay?*replay:original;
        const Image prior(target);
        check(target.cohort(cmd)==result);
        reg.visible=false;
        auto unknown=cmd;
        unknown.serial=999;
        check(!target.cohort(cmd)&&!target.cohort(unknown));
        prior.verify(target);
        reg.visible=true;
    }
    for (U id:{2,3}) {
        AgendaRequest r;
        r.key={original.now(),AgendaClass::autonomous,original.last()+1};
        r.actor=EntityId{1};
        r.payload=AgendaTransfer{personal_fixture::campaign,12,7,97,703,{},EntityId{id},EntityId{1},{},"stock","stock",1};
        check(original.fatal_source(r)&&(!replay||replay->fatal_source(r)));
        cut();
        Stage& target=replay?*replay:original;
        check(!SealCodec::message(target,provider));
        check(original.fatal_control(id)&&(!replay||replay->fatal_control(id)));
        cut();
        const Image after(target);
        check(target.ack(r));
        after.verify(target);
    }
    check(original.balance().counts(0)->d==2);
    return trace;
}
constexpr std::array fields{&SealBounds::save,&SealBounds::agenda,&SealBounds::extension,
    &SealBounds::envelope,&SealBounds::custody,&SealBounds::origins,&SealBounds::root,
    &SealBounds::archive,&SealBounds::object};
#ifdef CORERPG_REV08_PARENT
constexpr bool parent_probe=true;
#else
constexpr bool parent_probe=false;
#endif
void report(RestoreTrace trace) {
    std::cout<<" "<<trace.legacy_image<<" "<<trace.root<<" "<<trace.stage<<" "<<trace.result;
}
// Exact and -1 for each of the nine independent physical dimensions.
// The trace counts actual entries into inverse buffer construction, Core
// creation/restore, Stage::open (which clones), and returning the result.
void fence(const SealedImage& data,const SealContext& ctx,Provider& provider,const Stage& reference) {
    const Image before(reference);
    RestoreTrace exact;
    const auto yes=SealCodec::restore(data,ctx,provider,&exact);
    check(yes&&exact==RestoreTrace{1,1,1,1});
    before.verify(*yes,false);
    std::array<RestoreTrace,fields.size()> rejects{};
    for (std::size_t i=0;i<fields.size();++i) {
        --(provider.ceiling.*fields[i]);
        check(!SealCodec::restore(data,ctx,provider,&rejects[i]));
        ++(provider.ceiling.*fields[i]);
        if (!parent_probe) check(rejects[i]==RestoreTrace{});
        else if (i==2||i==7) check(rejects[i]==RestoreTrace{1,1,1,0});
        before.verify(reference);
    }
    std::cout<<"FENCE";report(exact);
    for (auto trace:rejects) report(trace);
    std::cout<<std::endl;
}
void logical(const SealedImage& data,const SealContext& ctx,Provider& provider,const Stage& reference) {
    if (!(ctx.authority->catalog().flags&4)) return;
    const auto cap=reference.budget().limit()[Dim::processes];
    check(cap>1);
    const Image before(reference);
    std::array<RestoreTrace,2> hits{};
    for (unsigned i=0;i<2;++i) {
        auto wrong=ctx;
        wrong.cap[Dim::processes]=i?cap-1:0;
        auto out=SealCodec::restore(data,wrong,provider,&hits[i]);
        if (parent_probe) {
            check(out&&out->budget().limit()[Dim::processes]==wrong.cap[Dim::processes]&&
                  out->budget()!=reference.budget()&&hits[i]==RestoreTrace{1,1,1,1});
        } else check(!out&&hits[i]==RestoreTrace{});
        before.verify(reference);
    }
    std::cout<<"LOGICAL";for (auto trace:hits) report(trace);
    std::cout<<std::endl;
}
// Additional private profile: 160 lives, 480 anchors, one technical
// service and a single legitimate observer. The split falls inside tag 11.
void pages(Stage& stage,const SealContext& ctx,const Stage& independent) {
    Provider provider;
    provider.pin(ctx,independent);
    provider.desc=read();
    provider.ceiling={64*MiB,16*MiB,16*MiB,16*MiB,16*MiB,32*MiB,64*MiB,128*MiB,16*MiB};
    const auto preimage=SealCodec::message(stage,provider);
    check(bool(preimage));
    std::cout<<"SIGN";print(*preimage);std::cout<<std::endl;
    const auto signature=read();
    const auto saved=SealCodec::finish(stage,provider,signature);
    check(bool(saved));
    std::cout<<"WRITE";print(saved->image);print(saved->custody);print(saved->catalog);std::cout<<std::endl;
    const Image before(stage);
    for (unsigned i=0;i<4;++i) {
        auto wrong=*saved;
        wrong.custody=read();
        check(!SealCodec::restore(wrong,ctx,provider));
        before.verify(stage);
        std::cout<<"REJECT"<<std::endl;
    }
    for (auto field:fields) check(bool(std::cin>>(provider.ceiling.*field))&&provider.ceiling.*field>0);
    fence(*saved,ctx,provider,stage);
    auto restored=SealCodec::restore(*saved,ctx,provider);
    check(bool(restored));
    before.verify(*restored,false);
    struct Session final:CountSession {
        CountAccess access{9,42,20,127,{}};
        bool valid=true;
        std::optional<CountAccess> current(const Balance&,CountQuery) const noexcept override {
            if (!valid) return {};
            return access;
        }
    } session;
    session.access.key[0]=1;
    const CountQuery query{1,1,127,2};
    const auto prior=CountView::read(stage.balance(),session,query);
    check(prior.next.size()==181);
    session.valid=false;
    const auto& balance=restored->balance();
    check(CountView::read(balance,session,query,prior.next)==CountPage{});
    session.access.key[0]=2;
    session.valid=true;
    check(CountView::read(balance,session,query,prior.next)==CountPage{});
    const auto renewed=CountView::read(balance,session,query);
    check(renewed.rows==prior.rows&&renewed.next.size()==181&&renewed.next!=prior.next);
    check(CountView::read(balance,session,query,renewed.next).status==CountPage::Status::ok);
    ++session.access.observer;
    check(CountView::read(balance,session,query)==CountPage{});
    before.verify(*restored,false);
    std::cout<<"PAGES"<<std::endl;
}
void run(Stage& stage,const SealContext& ctx,Registry& registry,bool writing,const Stage& independent,
         const Stage* altered_limit,const Stage* altered_used) {
    const auto flags=ctx.authority->catalog().flags;
    Provider provider;
    provider.pin(ctx,independent);
    std::cout<<"PROFILE "<<flags<<std::endl;
    provider.desc=read();
    for (auto field:fields) check(bool(std::cin>>(provider.ceiling.*field))&&provider.ceiling.*field>0);
    const Image before(stage);
    if (writing) {
        for (auto field:fields) {
            --(provider.ceiling.*field);
            check(!SealCodec::message(stage,provider));
            ++(provider.ceiling.*field);
        }
        const auto preimage=SealCodec::message(stage,provider);
        check(bool(preimage));
        if (flags&4) {
            check(altered_limit&&altered_used&&altered_limit->budget()!=stage.budget()&&
                  altered_used->budget().used()!=stage.budget().used());
            const auto limited=SealCodec::message(*altered_limit,provider);
            const auto inflated=SealCodec::message(*altered_used,provider);
            if (parent_probe) check(limited==preimage&&inflated==preimage);
            else check(!limited&&!inflated);
            std::cout<<"WRITER "<<bool(limited)<<" "<<bool(inflated)<<std::endl;
        }
        std::cout<<"SIGN";print(*preimage);std::cout<<std::endl;
        auto signature=read();
        auto saved=SealCodec::finish(stage,provider,signature);
        check(bool(saved));
        before.verify(stage);
        const auto trace=exercise(stage,nullptr,registry,provider);
        std::cout<<"TRACE";print(trace);std::cout<<std::endl;
        std::cout<<"WRITE";print(saved->image);print(saved->custody);print(saved->catalog);std::cout<<std::endl;
        return;
    }
    unsigned negatives=0;
    for (;;) {
        std::string action;
        check(bool(std::cin>>action));
        SealedImage data{read(),read(),read()};
        auto loaded=SealCodec::restore(data,ctx,provider);
        before.verify(stage);
        if (action=="BAD") {
            check(!loaded);
            ++negatives;
            std::cout<<"REJECT"<<std::endl;
            continue;
        }
        check(action=="GOOD"&&loaded);
        fence(data,ctx,provider,stage);
        logical(data,ctx,provider,stage);
        provider.change_pointer=true;
        check(!SealCodec::restore(data,ctx,provider)&&provider.reads==2);
        provider.change_pointer=false;
        before.verify(stage);
        provider.revoked=true;
        check(!SealCodec::restore(data,ctx,provider)&&!SealCodec::message(*loaded,provider));
        provider.revoked=false;
        auto missing=ctx;
        missing.certificate.reset();
        check(!SealCodec::restore(data,missing,provider));
        auto limited=ctx;
        limited.cap[Dim::custody]=data.catalog.size()+data.custody.size()-1;
        check(!SealCodec::restore(data,limited,provider));
        provider.desc.back()^=1;
        check(!SealCodec::restore(data,ctx,provider));
        provider.desc.back()^=1;
        const auto again=SealCodec::message(*loaded,provider);
        check(bool(again));
        std::cout<<"SIGN";print(*again);std::cout<<std::endl;
        const auto sig=read();
        const auto saved=SealCodec::finish(*loaded,provider,sig);
        check(saved&&*saved==data);
        const auto trace=exercise(stage,loaded.get(),registry,provider);
        std::cout<<"TRACE";print(trace);std::cout<<std::endl;
        std::cout<<"PASS "<<flags<<" "<<negatives+5+2*fields.size()<<std::endl;
        return;
    }
}
}
