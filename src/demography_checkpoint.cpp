#include "demography_checkpoint.hpp"
#include "persistence_internal.hpp"
#include "development_internal.hpp"

namespace corerpg::psych::detail::demography {
namespace {
constexpr W page_size = 4096;
constexpr U object_limit = 16*MiB, archive_limit = 128*MiB;
constexpr Hash grammar{
    0x94,0x74,0xea,0xde,0xdc,0x2e,0x32,0x7c,0x62,0x44,0x06,0x16,0xb6,0xda,0x2a,0x26,
    0xf3,0x09,0x26,0x6f,0x25,0x07,0x03,0xad,0x5b,0xcb,0x44,0x3e,0xd9,0xd2,0x59,0x14};
constexpr std::array<std::string_view,7> roles{
    "header","policy","descriptor","initial","cohort-authority-v1","catalog","direct_origins"};
using corerpg::detail::save_checksum;
bool equal_bytes(View a, View b) { return std::ranges::equal(a,b); }
View ascii(std::string_view s) { return {reinterpret_cast<const B*>(s.data()),s.size()}; }

struct Out {
    Bytes data;
    Out& raw(View v) {
        if (!v.empty()) data.insert(data.end(),v.begin(),v.end());
        return *this;
    }
    Out& text(std::string_view s) { return raw(ascii(s)); }
    Out& put(U x,unsigned width) {
        for (unsigned i=0;i<width;++i) { data.push_back(static_cast<B>(x)); x>>=8; }
        require(!x);
        return *this;
    }
    Out& b(U n) { return put(n,1); }
    Out& q(U n) { return put(n,2); }
    Out& w(U n) { return put(n,4); }
    Out& u(U n) { return put(n,8); }
    Out& record(View bytes) { return w(bytes.size()).raw(bytes); }
    Out& crc() { return w(save_checksum(data)); }
};
struct In {
    View left;
    View take(U n) {
        require(n<=left.size());
        const auto part=left.first(static_cast<std::size_t>(n));
        left=left.subspan(part.size());
        return part;
    }
    void expect(View v) { require(equal_bytes(take(v.size()),v)); }
    void magic(std::string_view s) { expect(ascii(s)); }
    U get(unsigned width) {
        const auto v=take(width);
        U result=0;
        for (unsigned i=0;i<width;++i) result|=U(v[i])<<(8*i);
        return result;
    }
    U w() { return get(4); }
    U u() { return get(8); }
    View record(U limit) { const auto n=w(); require(n<=limit); return take(n); }
    void end() const { require(left.empty()); }
};
View checked(View v) {
    require(v.size()>=4);
    const auto body=v.first(v.size()-4);
    require(In{v.last(4)}.w()==save_checksum(body));
    return body;
}
Hash digest(std::string_view domain,View first={},View second={}) {
    Out out;
    out.data.reserve(domain.size()+first.size()+second.size());
    return sha256(out.text(domain).raw(first).raw(second).data);
}
Hash node(const Hash& l,const Hash& r) { return digest("CRPG-P03-NODE-v1",l,r); }
// Checkpoint-only bottom-up sparse reduction. Each level holds at most one
// node per input leaf. Siblings are adjacent in big-endian digest order.
struct Leaf { Hash key,value; };
Hash trie(std::vector<Leaf> level) {
    std::ranges::sort(level,{},&Leaf::key);
    for (std::size_t i=1;i<level.size();++i) require(level[i-1].key!=level[i].key);
    auto empty=digest("CRPG-P03-EMPTY-v1");
    for (unsigned d=256;d;--d) {
        const auto octet=(d-1)/8;
        const B mask=static_cast<B>(128U>>((d-1)%8));
        std::size_t out=0;
        for (std::size_t i=0;i<level.size();) {
            auto [key,value]=level[i++];
            if (key[octet]&mask) {
                key[octet]^=mask;
                value=node(empty,value);
            } else {
                auto sibling=key;
                sibling[octet]|=mask;
                const bool pair=i<level.size()&&level[i].key==sibling;
                value=node(value,pair?level[i++].value:empty);
            }
            level[out++]={key,value};
        }
        level.resize(out);
        empty=node(empty,empty);
    }
    return level.empty()?empty:level.front().value;
}
struct Projection {
    std::array<Out,10> sections;
    std::array<W,10> counts{};
    std::vector<Leaf> all,rights,derived;
    std::vector<Out> pages;
    void physical(Q tag,View payload) {
        require(counts[tag]<65536);
        ++counts[tag];
        sections[tag].record(payload);
    }
    // Callers iterate typed keys in B3 order. LE octets are for hashing only.
    void row(Q tag,View key,View body,bool implicit=false) {
        const auto k=digest("CRPG-P03-KEY-v1",Out{}.q(tag).raw(key).data);
        Leaf leaf{k,digest("CRPG-P03-LEAF-v1",k,sha256(body))};
        if (all.size()%page_size==0) pages.emplace_back();
        pages.back().w(2+body.size()).q(tag).raw(body);
        all.push_back(leaf);
        if (tag==9) {
            rights.push_back(leaf);
            if (implicit) derived.push_back(leaf);
        }
        if (tag<=9&&!implicit) physical(tag,body);
    }
    Bytes initial() const {
        Out out;
        out.w(pages.size());
        U left=all.size();
        for (const auto& page:pages) {
            const U n=std::min<U>(page_size,left);
            out.w(n).raw(page.data);
            left-=n;
        }
        require(!left);
        return std::move(out.data);
    }
};
// The logical order is typed, not lexicographic on LE bytes. Keep the
// predecessor across page boundaries. No reserve() from an on-disk count.
using PhotoKey=std::array<U,8>;
PhotoKey key_of_row(Q tag,View payload) {
    In row{payload};
    PhotoKey key{tag};
    switch (tag) {
    case 1:
        require(payload.size()==72);
        row.u();
        key[1]=row.u();
        break;
    case 2:
        require(payload.size()==112);
        key[1]=row.u();
        break;
    case 3:
        key[1]=row.get(1);
        key[2]=row.u();
        if (key[1]==1) {
            require(payload.size()==42);
            key[3]=row.u(); key[4]=row.w(); key[5]=row.get(1);
            key[6]=row.u(); key[7]=row.w();
        } else require(key[1]==2&&payload.size()==73);
        break;
    case 7:
        require(payload.size()==89&&row.get(1)==1);
        key[1]=1; key[2]=row.u();
        break;
    case 9:
        require(payload.size()==29&&row.get(1)==4);
        key[1]=4; key[2]=row.w(); key[3]=row.u(); key[4]=row.u();
        break;
    case 10: {
        key[1]=row.u();
        const auto name=row.record(128);
        if (equal_bytes(name,ascii("lifecycle"))) {
            require(payload.size()==25);
            key[2]=1;
        } else {
            require(equal_bytes(name,ascii("stock"))&&payload.size()==28);
            key[2]=2;
        }
        break;
    }
    case 11:
        require(payload.size()==136);
        key[1]=row.u(); key[2]=row.w();
        break;
    default: throw Invalid{};
    }
    return key;
}
void validate_photo(View bytes,U expected) {
    In photo{bytes};
    require(expected&&expected<=8192&&photo.w()==(expected+page_size-1)/page_size);
    PhotoKey previous{};
    while (expected) {
        const U batch=std::min<U>(expected,page_size);
        require(photo.w()==batch);
        for (U i=0;i<batch;++i) {
            In item{photo.record(138)};
            const auto tag=static_cast<Q>(item.get(2));
            const auto key=key_of_row(tag,item.left);
            require(previous<key);
            previous=key;
        }
        expected-=batch;
    }
    photo.end();
}
using CounterKey=std::tuple<W,U,U>;
using Counters=std::map<CounterKey,U>;
void obligations(Counters& counters,U id,U unit,U service,const Vector& v) {
    const auto add=[&](W kind,U scope,U amount) {
        if (amount) require(counters.emplace(CounterKey{kind,scope,id},amount).second);
    };
    for (W kind=1;kind<=39;++kind)
        if (kind!=7) add(kind,0,v.values[kind-1]);
    add(7,1,v[Dim::extension]);
    add(7,2,v[Dim::custody]);
    if (unit) add(24,unit,v[Dim::deaths]);
    add(30,id,1);
    add(31,service,1);
}
Bytes policy(View descriptor) {
    // The only descriptor with a ratified physical layout for this adapter.
    const auto fixed=Out{}.text("FIXTURE-HMAC-v1").b(0).w(32).w(48).w(64).data;
    require(equal_bytes(descriptor,fixed));
    return Out{}.w(2).w(1).raw(sha256(descriptor)).u(object_limit).u(object_limit)
                .u(archive_limit).w(64).w(1).raw(grammar).data;
}
Bytes index_of(const std::array<View,7>& objects,U limit) {
    Out index;
    index.w(roles.size());
    for (std::size_t i=0;i<roles.size();++i) {
        require(objects[i].size()<=limit);
        Out entry;
        entry.record(ascii(roles[i])).w(1).u(i+1).u(objects[i].size()).raw(sha256(objects[i]));
        index.record(entry.data);
    }
    return std::move(index.data);
}
Bytes signing(Lineage native,View index) {
    return Out{}.text("CHECKPOINT").raw(native.bytes).raw(index).data;
}
Bytes pointer_to(View signed_index) { return Out{}.u(1).raw(sha256(signed_index)).data; }
Bytes retag(View bytes,U from,U to) {
    const auto body=checked(bytes);
    In in{body};
    in.magic("CRPGTIME");
    require(in.w()==from&&body.size()>=224);
    return Out{}.text("CRPGTIME").w(to).raw(in.left).crc().data;
}
// The seal has no agenda records or unbound anchors. Only this narrow shape
// has a lossless inverse to Core's private pre-publication checkpoint.
View anchors(View time,U count) {
    In in{checked(time)};
    in.take(24);
    const U size=in.u();
    in.take(8);
    require(!in.u()&&!in.u()&&!in.u());
    in.take(156);
    require(in.w()==count&&count<=65536);
    In save{checked(in.take(size))};
    save.magic("CRPGSAVE");
    require(save.w()==12&&in.left.size()==136*count);
    return in.left;
}
// Initial cut only. All sizes below are bounded BEFORE multiplication:
// <=256 members, <=64 segments and groups, <=768 anchors, <=16 MiB CAT.
// Every eligible subject is counted and has the 19 standard H1 counters.
struct Plan {
    U photo{},index{},custody{},d{},f7{},inner{},save{},largest{};
};
Plan preflight(const Budget& budget,const Usage& core,const Catalog& catalog,
               U members,U segments,U groups,U live,U e,U reserved_streams,
               U catalog_bytes,U descriptor_bytes,const SealBounds& bounds) {
    const auto& limit=budget.limit();
    const auto& held=budget.held();
    const auto& used=budget.used();
    const U dev=(catalog.flags&8)?live:0;
    require(live<=members&&members<=256&&segments<=64&&groups<=64&&
            core.anchors<=3*dev&&catalog_bytes<=object_limit&&descriptor_bytes<=128&&
            core.root_charge<=64*MiB&&core.origins<=32*MiB&&core.reserved==0&&
            !core.crossing_reserve&&used[Dim::members]==members&&used[Dim::identified]==live&&
            admissible(used,held,{},limit)&&reserved_streams>=core.streams);
    const U slots=reserved_streams-core.streams;
    require(e<=object_limit&&slots<=core.root_charge/16&&core.root_charge>=228+e+16*slots);
    Plan plan;
    plan.save=core.root_charge-228-e-16*slots;
    plan.inner=228+plan.save+136*core.anchors;
    plan.d=212+2*76+116*members+46*segments+77*groups+253+45+66*segments;
    plan.f7=93*dev;
    const U rights=19*live+2*segments;
    const U rows=2+3*members+segments+groups+dev+rights+core.anchors;
    plan.photo=4+4*((rows+page_size-1)/page_size)+2*78+183*members+
               48*segments+79*groups+95*dev+35*rights+142*core.anchors;
    plan.index=4;
    for (auto role:roles) plan.index+=60+role.size();
    plan.custody=36+372+104+descriptor_bytes+plan.photo+80+4+plan.index+64+40+catalog_bytes;
    plan.largest=std::max({plan.photo,plan.index+64,catalog_bytes,U{372},U{104},descriptor_bytes,U{80},U{40},U{4}});
    // Each holder is checked separately during projection. Cap the sum
    // independently, including Proof slots and Direct IDs, before trie construction.
    require(held[Dim::agenda]==273*live&&held[Dim::extension]==638*live&&
            held[Dim::custody]==530*live&&held[Dim::proof]==2*live&&
            held[Dim::journal]==2*live&&held[Dim::direct]==live);
    const U d=plan.d+held[Dim::extension],q=plan.custody+held[Dim::custody];
    const U f=d+plan.f7;
    const auto fits_total=[](U bound,std::initializer_list<U> parts) {
        for (U n:parts) { require(n<=bound); bound-=n; }
    };
    fits_total(std::min(limit[Dim::canonical],bounds.object),{plan.largest});
    fits_total(std::min(limit[Dim::typed_bytes],bounds.save),{plan.save});
    fits_total(std::min(limit[Dim::agenda],bounds.agenda),{used[Dim::agenda],held[Dim::agenda]});
    fits_total(std::min({object_limit,limit[Dim::extension],bounds.extension}),{d});
    fits_total(std::min(limit[Dim::envelope],bounds.envelope),{f});
    fits_total(std::min({object_limit,limit[Dim::custody],bounds.custody}),{q});
    fits_total(std::min(limit[Dim::origin_bytes],bounds.origins),{core.origins,d,q});
    fits_total(std::min(limit[Dim::root],bounds.root),{core.root_charge,d,q});
    fits_total(std::min({archive_limit,limit[Dim::generation],bounds.archive}),
               {plan.inner,f,q,held[Dim::agenda]});
    return plan;
}
bool same_core(const Usage& a,const Usage& b) {
    return a.root_charge==b.root_charge&&a.origins==b.origins&&a.anchors==b.anchors&&
           a.streams==b.streams&&a.agenda_charge==b.agenda_charge&&a.reserved==b.reserved&&
           a.crossing_reserve==b.crossing_reserve;
}
} // namespace

struct SealCodec::Draft {
    SealedImage result;
    Bytes index,preimage;
    SealedImage attach(View signature) {
        require(signature.size()==64);
        Out block;
        block.raw(index).raw(signature);
        Out tail;
        tail.record(block.data).record(pointer_to(block.data));
        result.custody.insert(result.custody.end(),tail.data.begin(),tail.data.end());
        return std::move(result);
    }
};
SealCodec::Draft SealCodec::project(const Stage& s,const CheckpointProvider& provider) {
    const auto& a=*s.authority_;
    const auto& c=a.catalog();
    const auto& root=Root::inspect(*s.core_);
    const auto native=s.config_.lineage;
    const auto lineage=provider.registry_id(native);
    const auto descriptor=provider.descriptor();
    const auto pol=policy(descriptor);
    const auto pd=digest("CRPGDMP2-POLICY-v2",pol);
    const auto& limit=s.budget().limit();
    const auto& held=s.budget().held();
    const auto& used=s.budget().used();
    const bool independent=c.flags&16,dev=c.flags&8;
    const auto usage=s.core_->usage();
    // Bound workspace before expanding the private small-population profile.
    require(lineage&&a.generation()==1&&a.available(native)&&!s.last()&&!s.epoch_&&
            !s.process_mode_&&root.direct_origins.empty()&&!usage.reserved&&!usage.crossing_reserve&&
            s.config_.independent_vital==independent&&dev==bool(root.development_state)&&
            c.units.size()==1&&a.initial_members_.size()<=256&&a.initial_segments_.size()<=64&&
            a.initial_legacy_.size()<=64&&a.initial_memberships_.empty()&&
            a.initial_members_.size()==root.world.entity_count()&&
            root.state().properties.size()==a.initial_members_.size()&&
            usage.anchors<=3*a.initial_members_.size()&&usage.root_charge<=limit[Dim::root]&&
            s.balance_.segments().size()==a.initial_segments_.size()&&
            s.balance_.legacy().size()==a.initial_legacy_.size()&&admissible(used,held,{},limit));
    const auto catalog=encode(c);
    const auto binding=manifest_binding(c,a.manifest());
    require(catalog&&binding);
    require(used[Dim::members]==a.initial_members_.size()&&s.processes()==ProcessState{});
    const auto snapshot=s.process_timeline().snapshot();
    require(bool(snapshot.agenda));
    const auto plan=preflight(s.budget(),usage,c,used[Dim::members],s.balance().segments().size(),
        s.balance().legacy().size(),s.balance().counts(0)->i,snapshot.agenda->entry_bytes,
        snapshot.agenda->reserved_streams,catalog->size(),descriptor.size(),provider.bounds());
    const auto cat_hash=sha256(*catalog);
    Bytes legacy;
    const auto cert=Root::checkpoint(*s.core_,legacy);
    require(cert&&cert->authority==s.authority_&&cert->direct_origins.empty()&&
            legacy.size()<=s.config_.limits.max_bytes&&cert->checkpoint);
    const auto* profile=provider.initial_profile(native,*cert->checkpoint,a.digest());
    require(profile&&profile->budget==s.budget()&&fits(profile->budget.limit(),profile->cap)&&
            same_core(profile->core,usage)&&profile->entry_bytes==snapshot.agenda->entry_bytes&&
            profile->reserved_streams==snapshot.agenda->reserved_streams);
    Projection p;
    Counters counters;
    Budget owners(limit,used);
    StockBook stock;
    const auto account=[&](U id) {
        const auto row=stock_account_for(root.state(),id,"stock");
        require(row&&row->unit=="unit"&&row->property=="stock");
        return *row;
    };
    require(stock.insert(account(c.source)));
    for (U id:{U{0},c.units.front().id}) {
        const auto* x=s.balance().counts(id);
        require(x&&!x->b&&!x->d&&!x->e&&!x->s&&x->v0==x->i+x->l&&x->reserved_d==x->v0);
        Out body;
        body.u(c.universe).u(id).u(x->l).u(x->i).u(x->b).u(x->d).u(x->e).u(x->s).u(x->v0);
        p.row(1,View(body.data).subspan(8,8),body.data);
    }
    U previous=0,living=0;
    for (const Member& m:a.initial_members_) {
        const auto* live=s.balance().member(m.id);
        const auto* type=c.type(m.type);
        require(live&&*live==m&&m.id>previous&&type&&m.life==1&&!m.source);
        previous=m.id;
        Out body;
        body.u(m.id).u(m.type).u(m.unit).b(type->cls).b(type->cls?m.life:4).b(1)
            .u(0).w(0).u(0).raw(std::array<B,33>{}).raw(a.digest());
        p.row(2,View(body.data).first(8),body.data);
        if (!type->cls) continue;
        require(m.unit==c.units.front().id&&type->cls==(dev?2:1));
        ++living;
        const Owner owner{1,m.id,0};
        const auto* right=s.budget().reservation(owner);
        const auto src=s.sources_.find(m.id),ctl=s.controls_.find(m.id);
        require(right&&src!=s.sources_.end()&&ctl!=s.controls_.end()&&
                src->second[Dim::extension]==396&&src->second[Dim::custody]==269&&
                ctl->second[Dim::extension]==242&&ctl->second[Dim::custody]==261&&
                sequential(src->second,ctl->second)==*right&&owners.reserve(owner,*right)&&
                stock.insert(account(m.id))&&stock.reserve(owner,{{m.id,"stock","unit"},{c.source,"stock","unit"},1}));
        obligations(counters,m.id,m.unit,c.source,*right);
    }
    require(living==s.balance().counts(0)->i&&s.sources_.size()==living&&s.controls_.size()==living&&s.stock()==stock);
    const auto segments=s.balance().segments();
    U ordinal=0;
    for (const auto& seg:segments) {
        require(seg==a.initial_segments_[ordinal]&&seg.quantity&&seg.cls==1&&
                (!ordinal||key_of(segments[ordinal-1])<key_of(seg)));
        ++ordinal;
        auto owner=segment_owner(key_of(seg));
        Vector right;
        right[Dim::deaths]=seg.quantity;
        require(owners.reserve(owner,right));
        for (U scope:{U{0},seg.unit})
            require(counters.emplace(CounterKey{(1U<<29)|24,scope,ordinal},seg.quantity).second);
        Out body;
        body.b(1).u(seg.unit).u(seg.profile).w(seg.stage).b(seg.cls).u(seg.origin).w(seg.ordinal).u(seg.quantity);
        p.row(3,View(body.data).first(34),body.data);
    }
    require(owners==s.budget());
    const auto empty=sha256(Out{}.w(0).data);
    for (const auto& [id,g]:s.balance().legacy()) {
        require(!g.issued&&g.group==id&&std::ranges::find(a.initial_legacy_,g)!=a.initial_legacy_.end());
        Out body;
        body.b(2).u(id).u(g.total).u(g.latent).u(g.excluded).u(g.issued).raw(empty);
        p.row(3,View(body.data).first(9),body.data);
    }
    View time=legacy;
    U floor=0;
    if (dev) {
        const auto bind=development::binding(a.profiles());
        In wrapper{checked(time)};
        wrapper.magic("CRPGDVP1");
        const auto len=wrapper.u();
        require(wrapper.w()==bind.size());
        const auto n=wrapper.w();
        require(n&&n<=living&&!wrapper.w()&&!wrapper.w());
        wrapper.expect(bind);
        for (U i=0;i<n;++i) {
            Out body;
            body.b(1).raw(wrapper.take(88));
            p.row(7,View(body.data).first(9),body.data);
        }
        time=wrapper.take(len);
        wrapper.end();
        floor=legacy.size()-len;
    }
    const auto inner=retag(time,19+U(independent)+2*U(dev),23+U(independent));
    const auto f7=p.sections[7].data.size();
    require(usage.agenda_charge==136*usage.anchors+floor+held[Dim::agenda]&&
            used[Dim::agenda]==136*usage.anchors+std::max<U>(floor,f7));
    // Metadata precedes literal counters physically, but is never a trie leaf.
    for (const auto& [key,amount]:counters) {
        const auto [kind,scope,owner]=key;
        Out body;
        body.b(4).w(kind).u(scope).u(owner).u(amount);
        p.row(9,View(body.data).first(21),body.data,kind<(1U<<29));
    }
    for (const Member& m:a.initial_members_) {
        Out life,prop;
        life.u(m.id).record(ascii("lifecycle")).b(m.life).b(3).b(0).b(0);
        prop.u(m.id).record(ascii("stock")).b(m.life).b(1).u(account(m.id).value).b(1);
        p.row(10,View(life.data).first(21),life.data);
        p.row(10,View(prop.data).first(17),prop.data);
    }
    In stored{anchors(inner,usage.anchors)};
    std::pair<U,U> last{};
    while (!stored.left.empty()) {
        const auto anchor=stored.take(136);
        In fields{anchor};
        const std::pair<U,U> key{fields.u(),fields.w()};
        require(last<key);
        last=key;
        p.row(11,anchor.first(12),anchor);
    }
    const auto photo=p.initial();
    require(photo.size()==plan.photo&&inner.size()==plan.inner&&plan.f7==f7&&
            In{View(inner).subspan(24)}.u()==plan.save);
    const auto initial_root=trie(std::move(p.all));
    const auto balance_hash=sha256(Out{}.w(p.counts[1]).raw(p.sections[1].data).data);
    Out meta,summary;
    meta.b(1).u(1).u(1).u(0).raw(a.digest()).raw(empty).raw(balance_hash).raw(empty)
        .raw(empty).raw(trie(std::move(p.rights))).raw(cat_hash);
    summary.b(5).u(p.derived.size());
    summary.raw(trie(std::move(p.derived)));
    Out nine;
    nine.record(meta.data).raw(p.sections[9].data).record(summary.data);
    p.counts[9]+=2;
    p.sections[9]=std::move(nine);
    Out image;
    image.text("CRPGDMP2").w(2).w(c.flags).u(inner.size()).raw(*binding).w(9).w(0);
    for (Q tag=1;tag<=9;++tag) {
        const auto& bytes=p.sections[tag].data;
        image.q(tag).q(tag==5||tag==9?2:1).w(p.counts[tag]).u(bytes.size()).raw(bytes);
    }
    image.raw(inner).crc();
    Out header,bundle,direct;
    header.text("CRPGDCT2").w(2).u(lineage).u(1).u(1).raw(*binding).raw(cat_hash).raw(sha256(photo))
          .raw(initial_root).raw(sha256(inner)).raw(sha256(image.data)).raw(empty).raw(empty)
          .u(0).u(0).u(0).u(s.revision()).raw(native.bytes).raw(pd);
    bundle.text("CRPGC15A").w(1).u(lineage).raw(native.bytes).u(1).raw(pd).w(0);
    direct.w(0);
    Draft draft;
    draft.index=index_of({header.data,pol,descriptor,photo,bundle.data,*catalog,direct.data},limit[Dim::canonical]);
    draft.preimage=signing(native,draft.index);
    Out custody;
    custody.w(8).record(header.data).record(pol).record(descriptor).record(photo).record(bundle.data).record(direct.data);
    const auto q=custody.data.size()+4+draft.index.size()+64+4+40+catalog->size();
    require(draft.index.size()+64<=limit[Dim::canonical]);
    require(q==plan.custody&&draft.index.size()==plan.index&&
            image.data.size()==plan.inner+plan.d+plan.f7);
    draft.result={std::move(image.data),std::move(custody.data),*catalog};
    return draft;
}
std::optional<Bytes> SealCodec::message(const Stage& s,const CheckpointProvider& provider) {
    try { return project(s,provider).preimage; }
    catch (...) { return {}; }
}
std::optional<SealedImage> SealCodec::finish(const Stage& s,const CheckpointProvider& provider,View sig) {
    try {
        auto draft=project(s,provider);
        require(sig.size()==64&&provider.verify(draft.preimage,sig));
        return draft.attach(sig);
    } catch (...) { return {}; }
}
std::unique_ptr<Stage> SealCodec::restore(const SealedImage& input,const SealContext& ctx,
                                          const CheckpointProvider& provider,RestoreTrace* trace) {
    if (trace) *trace={};
    try {
        const auto& cfg=ctx.config;
        const auto native=cfg.lineage;
        const auto lineage=provider.registry_id(native);
        const auto& cert=ctx.certificate;
        require(ctx.authority&&cert&&cert->authority==ctx.authority&&cert->lineage==native&&
                cert->generation==1&&cert->checkpoint&&cert->direct_origins.empty()&&
                cert->admissions.empty()&&lineage&&
                ctx.authority->available(native)&&ctx.authority->generation()==1);
        const auto& a=*ctx.authority;
        const auto& c=a.catalog();
        const auto* profile=provider.initial_profile(native,*cert->checkpoint,a.digest());
        require(profile&&ctx.cap==profile->cap&&fits(profile->budget.limit(),profile->cap));
        const auto bounds=provider.bounds();
        const auto limit=std::min({ctx.cap[Dim::canonical],c.canonical,object_limit,bounds.object});
        const auto max_q=std::min({ctx.cap[Dim::custody],c.custody,object_limit,bounds.custody});
        const auto max_archive=std::min({ctx.cap[Dim::generation],archive_limit,bounds.archive});
        require(input.catalog.size()<=std::min(limit,max_q)&&input.custody.size()<=max_q-input.catalog.size());
        const U q=input.catalog.size()+input.custody.size();
        require(q<=max_archive&&input.image.size()<=max_archive-q&&
                equal_bytes(cfg.manifest,a.manifest())&&bool(c.flags&16)==cfg.independent_vital&&
                a.initial_members_.size()<=256&&a.initial_segments_.size()<=64&&
                a.initial_legacy_.size()<=64&&a.initial_memberships_.empty()&&c.units.size()==1);
        const auto expected=encode(c);
        require(expected&&input.catalog==*expected);
        const auto binding=manifest_binding(c,cfg.manifest);
        require(bool(binding));
        In objects{input.custody};
        require(objects.w()==8);
        std::array<View,7> parts;
        for (std::size_t i=0;i<parts.size();++i)
            parts[i]=i==5?View(input.catalog):objects.record(limit);
        const auto signed_index=objects.record(limit),pointer=objects.record(40);
        objects.end();
        require(signed_index.size()>=64&&equal_bytes(pointer,pointer_to(signed_index))&&
                provider.current(native,pointer));
        const auto index=index_of(parts,limit);
        const auto signature=signed_index.last(64);
        require(equal_bytes(signed_index.first(signed_index.size()-64),index)&&
                provider.verify(signing(native,index),signature));
        const auto descriptor=provider.descriptor();
        require(equal_bytes(parts[2],descriptor)&&equal_bytes(parts[1],policy(descriptor)));
        const auto pd=digest("CRPGDMP2-POLICY-v2",parts[1]);
        const auto empty=sha256(Out{}.w(0).data);
        In header{parts[0]};
        header.magic("CRPGDCT2");
        require(header.w()==2&&header.u()==lineage&&header.u()==1&&header.u()==1);
        header.expect(*binding);
        header.expect(sha256(input.catalog));
        header.expect(sha256(parts[3]));
        header.take(32); // Rebuilt from the independently restored root below.
        const auto inner_hash=header.take(32);
        header.expect(sha256(input.image));
        header.expect(empty);
        header.expect(empty);
        require(!header.u()&&!header.u()&&!header.u());
        const auto revision=header.u();
        header.expect(native.bytes);
        header.expect(pd);
        header.end();
        require(equal_bytes(parts[4],Out{}.text("CRPGC15A").w(1).u(lineage).raw(native.bytes).u(1).raw(pd).w(0).data));
        require(equal_bytes(parts[6],Out{}.w(0).data));
        // No allocation from an untrusted count. Only the DEV rows are
        // needed as inputs. Compare ALL other bytes with the unique encoding
        // derived from the authority, the restored Core and the new budget.
        In file{checked(input.image)};
        file.magic("CRPGDMP2");
        require(file.w()==2&&file.w()==c.flags);
        const auto size=file.u();
        require(size<=std::min(cfg.limits.max_bytes,ctx.cap[Dim::root])&&size<=input.image.size()&&
                input.image.size()-size<=std::min(object_limit,ctx.cap[Dim::envelope]));
        file.expect(*binding);
        require(file.w()==9&&!file.w());
        const U members=a.initial_members_.size(),segments=a.initial_segments_.size();
        const bool dev=c.flags&8;
        const auto live=static_cast<U>(std::ranges::count_if(a.initial_members_,[&](const Member& m) {
            const auto* t=c.type(m.type);
            require(t&&m.life==1);
            return t->cls!=0;
        }));
        const auto n=static_cast<U>(std::ranges::count_if(a.initial_members_,[&](const Member& m) {
            return c.type(m.type)->cls==2;
        }));
        require(dev==bool(n)&&n==(dev?live:0));
        // Trusted, independently pinned context gives all costs before even
        // allocating inverse TIME/DVP buffers. Check the incoming dimensions
        // against the same physical plan used for writing, including H1.
        const auto plan=preflight(profile->budget,profile->core,c,members,segments,
            a.initial_legacy_.size(),live,profile->entry_bytes,profile->reserved_streams,
            input.catalog.size(),descriptor.size(),bounds);
        require(size==plan.inner&&input.image.size()==plan.inner+plan.d+plan.f7&&
                q==plan.custody&&parts[3].size()==plan.photo&&index.size()==plan.index);
        const std::array<U,10> counts{0,2,members,segments+a.initial_legacy_.size(),0,0,0,n,0,2+2*segments};
        const auto bind=dev?development::binding(a.profiles()):Bytes{};
        // Retain a bounded view of the DEV section; do not build the inverse
        // checkpoint until the authentic layout, photo and counts are checked.
        View dev_section;
        for (Q tag=1;tag<=9;++tag) {
            require(file.get(2)==tag&&file.get(2)==(tag==5||tag==9?2U:1U)&&file.w()==counts[tag]);
            In section{file.take(file.u())};
            if (tag==7) dev_section=section.left;
            for (U i=0;i<counts[tag];++i) {
                const auto row=section.record(limit);
                switch (tag) {
                case 1: require(row.size()==72); break;
                case 2: require(row.size()==112); break;
                case 3: require(i<segments?(row.size()==42&&row[0]==1):(row.size()==73&&row[0]==2)); break;
                case 7:
                    require(row.size()==89&&row[0]==1);
                    break;
                case 9:
                    if (!i) require(row.size()==249&&row[0]==1);
                    else if (i+1==counts[tag]) require(row.size()==41&&row[0]==5);
                    else require(row.size()==29&&row[0]==4);
                    break;
                default: return {};
                }
            }
            section.end();
        }
        const auto inner=file.take(size);
        file.end();
        require(equal_bytes(inner_hash,sha256(inner)));
        const auto port=U(cfg.independent_vital);
        require(inner.size()>=228);
        const auto count=In{inner.subspan(220)}.w();
        require(count==profile->core.anchors&&count<=3*n&&In{inner.subspan(24)}.u()==plan.save);
        require(size<=bounds.root&&input.image.size()-size<=bounds.envelope);
        (void)anchors(inner,count);
        validate_photo(parts[3],2+3*members+3*segments+a.initial_legacy_.size()+n+19*live+count);
        require(bool(cert->development_checkpoint)==dev&&bool(cert->development_admission)==dev);
        const U extra=dev?36+bind.size()+88*n:0;
        require(extra<=cfg.limits.max_bytes-size&&
                profile->core.agenda_charge==136*count+extra+273*live&&
                profile->budget.used()[Dim::agenda]==136*count+std::max(extra,plan.f7));
        if (trace) ++trace->legacy_image;
        // Only after envelope, policy, trust, dispatch, and inner checks.
        // Project the known layout privately. No public historical fallback.
        auto core_image=retag(inner,23+port,19+port+2*U(dev));
        if (dev) {
            Out wrapper;
            wrapper.text("CRPGDVP1").u(size).w(bind.size()).w(n).w(0).w(0).raw(bind);
            In records{dev_section};
            for (U i=0;i<n;++i) wrapper.raw(records.record(89).subspan(1));
            records.end();
            wrapper.raw(core_image).crc();
            core_image.swap(wrapper.data);
        }
        // Require an exact, independently issued P01/P02 checkpoint before
        // asking the private adapter to rebuild its legacy portion.
        require(HistoryPersistence::hash(core_image)==*cert->checkpoint);
        if (trace) ++trace->root;
        auto core=std::make_unique<Campaign>();
        require(Root::restore_bonds(*core,core_image,cfg,cert)==CampaignArchiveStatus::success);
        const auto usage=core->usage();
        require(same_core(profile->core,usage)&&usage.agenda_charge>=273*live);
        Vector used;
        used[Dim::agenda]=usage.agenda_charge-273*live;
        if (trace) ++trace->stage;
        auto candidate=Stage::open(std::move(core),ctx.authority,cfg,a.initial_members_,ctx.cap,used,
                                   64,ctx.registry,a.initial_segments_,a.initial_legacy_);
        require(candidate&&candidate->revision()==revision&&candidate->budget()==profile->budget);
        auto draft=project(*candidate,provider);
        require(draft.attach(signature)==input&&provider.registry_id(native)==lineage&&
                provider.current(native,pointer));
        if (trace) ++trace->result;
        return candidate;
    } catch (...) { return {}; }
}
} // namespace corerpg::psych::detail::demography
