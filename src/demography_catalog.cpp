#include "demography_internal.hpp"
#include <algorithm>
#include <bit>
#include <numeric>
#include <type_traits>
#include <utility>
namespace corerpg::psych::detail::demography {
namespace {
struct Bad {};
void require(bool v) { if(!v) throw Bad{}; }
bool key(const std::string& k) {
    return !k.empty() && k.size()<=128 && std::ranges::all_of(k,[](unsigned char c){
        return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='.'||c==':'||c=='-';
    });
}
bool rational(I n,W d) {
    const U mag=n<0 ? U(0)-static_cast<U>(n) : static_cast<U>(n);
    return d && std::gcd(mag,U(d))==1;
}
template<class T,class F> bool sorted(const std::vector<T>& v,F f) {
    if(v.size()>65536) return false;
    for(std::size_t n=1;n<v.size();++n) if(!(f(v[n-1])<f(v[n]))) return false;
    return true;
}
template<class T> const T* lookup(const std::vector<T>& v,U id) noexcept {
    const auto i=std::ranges::lower_bound(v,id,{},&T::id);
    return i!=v.end()&&i->id==id ? &*i : nullptr;
}
// Bounds checked before allocation, including nested record lengths. The same
// field list drives both writer and reader; the golden generator is independent.
struct Reader {
    static constexpr bool reading=true;
    std::span<const B> in;
    template<class T> requires std::is_integral_v<T> void field(T& v) {
        require(in.size()>=sizeof(T)); U x=0;
        for(unsigned j=0;j<sizeof(T);++j) x|=U(in[j])<<(8*j);
        if constexpr(std::is_signed_v<T>) v=std::bit_cast<T>(static_cast<std::make_unsigned_t<T>>(x));
        else v=static_cast<T>(x);
        in=in.subspan(sizeof(T));
    }
    void field(std::string& v) {
        W n{};field(n);require(n && n<=128 && n<=in.size());
        v.assign(reinterpret_cast<const char*>(in.data()),n);in=in.subspan(n);require(key(v));
    }
    template<class T> void vec(std::vector<T>& v,bool records=false);
    template<class... Ts> void operator()(Ts&... ts){(field(ts),...);}
};
struct WireWriter {
    static constexpr bool reading=false;
    Bytes out;
    void append(std::span<const B> b){require(b.size()<=16*MiB-out.size());out.insert(out.end(),b.begin(),b.end());}
    template<class T> requires std::is_integral_v<T> void field(T& v) {
        require(sizeof(T)<=16*MiB-out.size());const U x=static_cast<U>(v);
        for(unsigned j=0;j<sizeof(T);++j)out.push_back(static_cast<B>(x>>(8*j)));
    }
    void field(std::string& v) {
        require(key(v));W n=static_cast<W>(v.size());field(n);
        append({reinterpret_cast<const B*>(v.data()),v.size()});
    }
    template<class T> void vec(std::vector<T>& v,bool records=false);
    template<class... Ts> void operator()(Ts&... ts){(field(ts),...);}
};
template<class A> void row(A& a, Num& n) {
    a(n.tag);
    switch(n.tag){
    case 1:case 2:case 6:a(n.bits);break;
    case 3:{B bit=static_cast<B>(n.bits);require(A::reading || n.bits<=1);a(bit);require(bit<=1);n.bits=bit;break;}
    case 4:a(n.bits,n.denominator);require(rational(std::bit_cast<I>(n.bits),n.denominator));break;
    case 5:a(n.key);break;
    default:throw Bad{};
    }
}
template<class A> void row(A& a,Property& r){a(r.name,r.unit,r.scale);row(a,r.value);}
template<class A> void row(A& a,Unit& r){a(r.id,r.l,r.i,r.births,r.deaths,r.entries,r.exits,r.living);}
template<class A> void row(A& a,Type& r){a(r.id,r.cls,r.admits,r.reserved,r.dev,r.dev_version,r.vital,r.vital_version,r.initial,r.unit);}
template<class A> void row(A& a,Template& r){a(r.id,r.type,r.definition);a.vec(r.properties);}
template<class A> void row(A& a,Role& r){a(r.id,r.kind,r.optional,r.min,r.max);a.vec(r.allowed);a(r.parent);}
template<class A> void row(A& a,Outcome& r){a(r.trigger,r.id,r.kind,r.min,r.max,r.weight,r.continuation);}
template<class A> void row(A& a,Resource& r){a(r.id,r.operation,r.account,r.role,r.property,r.unit,r.direction,r.amount,r.refundable);}
template<class A> void row(A& a,Care& r){a(r.id,r.moment,r.role,r.measure,r.direction,r.amount,r.denominator,r.delay,r.cause);}
template<class A> void row(A& a,Obligation& r){a(r.kind,r.role,r.activity,r.reason,r.effective,r.delay,r.mandatory);}
template<class A> void row(A& a,Rule& r){
    a(r.id,r.version,r.modality,r.output,r.initial,r.unit,r.cohort,r.stage,r.duration_min,r.duration_max,r.loss_max,r.care_max,
      r.rate_min,r.rate_min_den,r.rate_max,r.rate_max_den,r.threshold,r.threshold_den,r.children,r.concurrent,r.changes,
      r.obligations,r.physical,r.semantic,r.steps);
    a.vec(r.roles);a.vec(r.outcomes);a.vec(r.resources);a.vec(r.care);a.vec(r.obligations_spec);a.vec(r.rates);
}
template<class A> void row(A& a,WriteGrant& r){a(r.principal,r.actor,r.authority,r.provenance,r.mask,r.scope,r.type_rule,r.structural,r.consent);}
template<class A> void row(A& a,ReadGrant& r){a(r.principal,r.scope,r.views,r.purposes,r.historical,r.own);}
template<class A> void row(A& a,U& r){a(r);}
template<class T> void Reader::vec(std::vector<T>& v,bool records) {
    W n{};field(n);require(n<=65536 && n<=in.size()/(records?4:1));
    v.clear(); // do not reserve untrusted counts ahead of record validation
    for(W i=0;i<n;++i){
        T t{};
        if(records){W len{};field(len);require(len&&len<=in.size()); Reader r{in.first(len)};row(r,t);require(r.in.empty());in=in.subspan(len);}
        else row(*this,t);
        v.push_back(std::move(t));
    }
}
template<class T> void WireWriter::vec(std::vector<T>& v,bool records) {
    require(v.size()<=65536);W n=static_cast<W>(v.size());field(n);
    for(auto& t:v) {
        if(records){WireWriter w;row(w,t);W len=static_cast<W>(w.out.size());field(len);append(w.out);}
        else row(*this,t);
    }
}
template<class A> void catalog(A& a,Catalog& c) {
    W version=1;a(version);require(version==1);
    a(c.flags,c.features,c.universe,c.source,c.policy,c.max_id,c.max_living,c.max_latent,
      c.open,c.members,c.segments,c.processes,c.journal,c.dedup,c.canonical,c.custody,c.steps);
    a.vec(c.units,true);a.vec(c.types,true);a.vec(c.templates,true);a.vec(c.rules,true);a.vec(c.writes,true);a.vec(c.reads,true);
}
bool in(B x,B a,B b){return x>=a&&x<=b;}
bool bools(B x){return x<=1;}
bool p2(U n){return n && !(n&(n-1));}
bool sum(U& a,U b){if(b>infinite-a)return false;a+=b;return true;}
bool property(const Property& p) {
    if(!key(p.name)||!key(p.unit)||p.scale>2)return false;
    const auto& n=p.value;
    if((n.tag!=4&&n.denominator)||(n.tag!=5&&!n.key.empty())||(n.tag==5&&n.bits)||!in(n.tag,1,6)|| (n.tag==3&&n.bits>1)||(n.tag==4&&!rational(std::bit_cast<I>(n.bits),n.denominator))||
       (n.tag==5&&!key(n.key))||(n.tag==6&&!n.bits))return false;
    return p.scale!=2||n.tag==4;
}
bool rule_valid(const Catalog& c,const Rule& r) {
    if(!r.id||!r.version||!in(r.modality,1,4)||!c.unit(r.unit)||!r.children||r.children>32||
       !r.concurrent||!r.steps||r.steps>c.steps||r.physical>64||r.semantic>64||r.physical+r.semantic>64||
       r.duration_min>r.duration_max||!rational(r.rate_min,r.rate_min_den)||
       !rational(r.rate_max,r.rate_max_den)||!rational(r.threshold,r.threshold_den)||
       r.rate_min<0||r.rate_max<0||r.threshold<0) return false;
    // Compare nonnegative fractions without nonportable 128-bit multiplication.
    auto fraction_le=[](U a,U b,U x,U y){
        if(a/b!=x/y)return a/b<x/y;
        return (a%b)*y<=(x%y)*b;
    };
    if(!fraction_le(static_cast<U>(r.rate_min),r.rate_min_den,static_cast<U>(r.rate_max),r.rate_max_den))return false;
    const bool individual=r.modality<=2, instant=r.modality%2==0;
    const auto* t=c.type(r.output);const auto* init=c.initial(r.initial);
    if(individual) {
        if(!(c.features&64)||!t||t->cls!=2||!(t->admits&8)||!init||init->type!=t->id||r.cohort||r.stage)return false;
    } else if(!(c.features&128)||!r.cohort||!t||!init||init->type!=t->id) return false;
    if(instant ? (r.duration_min||r.duration_max||r.threshold||r.rate_min||r.rate_max||
        r.threshold_den!=1||r.rate_min_den!=1||r.rate_max_den!=1||!r.rates.empty())
        : (!r.duration_min||!r.threshold||!r.rate_max||r.rates.empty())) return false;
    if(!sorted(r.roles,[](const Role& x){return x.id;})||r.roles.empty()||r.roles.size()>64||
       !sorted(r.outcomes,[](const Outcome& x){return std::pair{x.trigger,x.id};})||
       !sorted(r.resources,[](const Resource& x){return x.id;})||
       !sorted(r.care,[](const Care& x){return x.id;})||
       !sorted(r.obligations_spec,[](const Obligation& x){return std::pair{x.kind,x.role};})||
       !sorted(r.rates,[](U x){return x;})||r.obligations_spec.size()>r.obligations)return false;
    U roles=0;
    for(const auto& x:r.roles) {
        if(!x.id||!in(x.kind,1,2)||!bools(x.optional)||!bools(x.parent)||!x.max||x.max>64||
           x.min>x.max||(x.optional?x.min!=0:x.min==0)||!sum(roles,x.max)||roles>64||
           x.allowed.empty()||!sorted(x.allowed,[](U id){return id;})||
           (x.parent&&(!individual||x.kind!=1))) return false;
        for(U id:x.allowed)if(!id||(x.kind==1&&(!c.type(id)||c.type(id)->cls==0)))return false;
    }
    for(B trigger=1;trigger<=4;++trigger){
        U weights=0;unsigned count=0,continues=0;
        for(const auto& o:r.outcomes)if(o.trigger==trigger){
            ++count;if(!o.id||!in(o.kind,1,3)||!o.weight||!sum(weights,o.weight)||o.min>o.max||o.max>r.children)return false;
            if(o.kind==1){if(!o.min||o.continuation||!p2(U(o.max)-o.min+1))return false;}
            else if(o.min||o.max)return false;
            if(o.kind==3){++continues;if((trigger!=2&&trigger!=3)||!o.continuation||o.continuation>r.loss_max||!r.changes)return false;}
            else if(o.continuation)return false;
        }
        if(!count||!p2(weights)||(continues&&count!=1))return false;
    }
    if(std::ranges::any_of(r.outcomes,[](const Outcome& o){return !in(o.trigger,1,4);}))return false;
    const auto role=[&](W id){return std::ranges::any_of(r.roles,[&](const Role& x){return x.id==id;});};
    for(const auto& x:r.resources)if(!x.id||!in(x.operation,1,5)||!in(x.direction,1,2)||!x.amount||!bools(x.refundable)||
       (x.account?x.role!=0:!role(x.role))||!key(x.property)||!key(x.unit))return false;
    for(const auto& x:r.care)if(!x.id||!in(x.moment,1,5)||!role(x.role)||!x.measure||!in(x.direction,1,2)||
        x.amount<=0||!rational(x.amount,x.denominator)||x.delay>r.care_max||!key(x.cause))return false;
    for(const auto& x:r.obligations_spec)if(!x.kind||!role(x.role)||!x.effective||x.delay>r.care_max||
        !bools(x.mandatory)||!key(x.activity)||!key(x.reason))return false;
    return std::ranges::none_of(r.rates,[](U n){return !n;});
}
}
W features(W flags) noexcept {
    if(flags&~31U)return 0;
    const W mode=flags&3, repro=flags&4, dev=flags&8;
    if(mode==1)return repro?0xbf:0x3f;
    if(!dev)return 0;
    if(mode==2)return repro?0x49:0x09;
    if(mode==3)return repro?0xff:0x3f;
    return 0;
}
const Unit* Catalog::unit(U id)const noexcept{return lookup(units,id);}
const Type* Catalog::type(U id)const noexcept{return lookup(types,id);}
const Template* Catalog::initial(U id)const noexcept{return lookup(templates,id);}
const Rule* Catalog::rule(U id)const noexcept{return lookup(rules,id);}
bool valid(const Catalog& c) noexcept {
    if(!features(c.flags)||c.features!=features(c.flags)||!c.universe||!c.source||!c.policy||!c.max_id||c.max_id>65536||
       c.source>c.max_id||!c.max_living||c.max_latent>c.max_living||(!(c.features&32)&&c.max_latent)||
       !c.members||c.members>65536||c.open>65536||c.segments>65536||c.processes>65536||
       c.open>c.processes||!c.journal||c.journal>65536||c.dedup>65536||!c.canonical||c.canonical>16*MiB||
       !c.custody||c.custody>32*MiB||!c.steps||(!(c.flags&4)&&(!c.rules.empty()||c.open)))return false;
    if(c.units.empty()||c.types.empty()||!sorted(c.units,[](auto& x){return x.id;})||
       !sorted(c.types,[](auto& x){return x.id;})||!sorted(c.templates,[](auto& x){return x.id;})||
       !sorted(c.rules,[](auto& x){return x.id;})||
       !sorted(c.writes,[](auto& x){return std::tuple{x.principal,x.actor,x.authority,x.provenance,x.scope,x.type_rule};})||
       !sorted(c.reads,[](auto& x){return std::pair{x.principal,x.scope};}))return false;
    Unit total{};
    for(const auto& u:c.units)if(!u.id||u.l>c.max_latent||u.i>u.living||u.l>u.living||u.living>c.max_living||
        !sum(total.births,u.births)||!sum(total.deaths,u.deaths)||!sum(total.entries,u.entries)||!sum(total.exits,u.exits))return false;
    for(const auto& t:c.types){
        if(!t.id||t.cls>2||!t.admits||(t.admits&~31U)||t.reserved|| (t.unit&&!c.unit(t.unit)))return false;
        if(!t.cls){if(t.initial||t.dev||t.dev_version||t.vital||t.vital_version||t.unit||t.admits!=16)return false;}
        else {
            if(!t.vital||!t.vital_version||!t.initial||!c.initial(t.initial)||c.initial(t.initial)->type!=t.id)return false;
            if(t.cls==1){if((c.flags&3)!=1||t.dev||t.dev_version||(t.admits&8))return false;}
            else if(!(c.flags&8)||!t.dev||!t.dev_version)return false;
            if((t.admits&8)&&!(c.features&64))return false;
            if((t.admits&6)&&!(c.features&2))return false;
        }
    }
    for(const auto& t:c.templates) {
        if(!t.id||!c.type(t.type)||!key(t.definition)||t.properties.size()>64||
           !sorted(t.properties,[](auto& p)->const std::string&{return p.name;}))return false;
        for(const auto& p:t.properties)if(!property(p)||p.value.tag==6)return false;
    }
    for(const auto& r:c.rules)if(!rule_valid(c,r))return false;
    bool structural=false;
    for(const auto& g:c.writes){
        if(!g.principal||!g.actor||g.actor>c.max_id||!g.authority||!g.provenance||!g.mask||(g.mask&~1023U)||
           !bools(g.structural)||!bools(g.consent)||(g.scope&&!c.unit(g.scope))||
           (g.type_rule&&!c.type(g.type_rule)&&!c.rule(g.type_rule)))return false;
        if(g.structural){if(g.mask!=512||g.actor!=c.source||g.scope||g.type_rule||g.consent)return false;structural=true;}
        else if(g.mask&512)return false;
    }
    for(const auto& g:c.reads)if(!g.principal||(g.scope&&!c.unit(g.scope))||!g.views||(g.views&~255U)||
        !g.purposes||(g.purposes&~15U)||!bools(g.historical)||!bools(g.own))return false;
    return structural;
}
std::optional<Bytes> encode(const Catalog& c) {
    if(!valid(c))return {};
    try{WireWriter w;const std::string magic="CRPGCAT1";w.append({reinterpret_cast<const B*>(magic.data()),magic.size()});
        auto copy=c;catalog(w,copy);require(w.out.size()<=c.canonical);return std::move(w.out);}
    catch(const Bad&){return {};}catch(const std::bad_alloc&){return {};}
}
std::optional<Catalog> decode(std::span<const B> bytes) {
    try{require(bytes.size()>=8&&bytes.size()<=16*MiB&&std::ranges::equal(bytes.first(8),std::string_view("CRPGCAT1")));
        Reader r{bytes.subspan(8)};Catalog c;catalog(r,c);require(r.in.empty()&&valid(c)&&bytes.size()<=c.canonical);
        const auto canonical=encode(c);require(canonical&&std::ranges::equal(*canonical,bytes));return c;}
    catch(const Bad&){return {};}catch(const std::bad_alloc&){return {};}
}
bool permits(const Catalog& c,U principal,U actor,U authority,U provenance,W op,U scope,U type_rule,bool consent,bool structural) noexcept {
    if(!op||!p2(op)||(op&~1023U)|| (scope&&!c.unit(scope))|| (type_rule&&!c.type(type_rule)&&!c.rule(type_rule)))return false;
    for(const auto& g:c.writes)if(g.principal==principal&&g.actor==actor&&g.authority==authority&&g.provenance==provenance&&
      (g.mask&op)&&(!g.scope||g.scope==scope)&&(!g.type_rule||g.type_rule==type_rule)&&
      bool(g.structural)==structural&&(!g.consent||consent))return true;
    return false;
}
Hash sha256(std::span<const B> bytes) {
    // FIPS 180-4, fixed-width arithmetic; no host-endian dependencies.
    constexpr std::array<W,64> k{
      0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
      0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
      0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
      0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
      0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
      0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
      0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
      0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    std::array<W,8> h{0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    const auto block=[&](std::span<const B> b){
        std::array<W,64> w{};for(unsigned i=0;i<16;++i)for(unsigned j=0;j<4;++j)w[i]=(w[i]<<8)|b[4*i+j];
        for(unsigned i=16;i<64;++i){const W x=w[i-15],y=w[i-2];w[i]=w[i-16]+(std::rotr(x,7)^std::rotr(x,18)^(x>>3))+w[i-7]+(std::rotr(y,17)^std::rotr(y,19)^(y>>10));}
        auto [a,b0,c,d,e,f,g,z]=h;
        for(unsigned i=0;i<64;++i){W t1=z+(std::rotr(e,6)^std::rotr(e,11)^std::rotr(e,25))+((e&f)^(~e&g))+k[i]+w[i];
            W t2=(std::rotr(a,2)^std::rotr(a,13)^std::rotr(a,22))+((a&b0)^(a&c)^(b0&c));
            z=g;g=f;f=e;e=d+t1;d=c;c=b0;b0=a;a=t1+t2;}
        const std::array v{a,b0,c,d,e,f,g,z};for(unsigned i=0;i<8;++i)h[i]+=v[i];
    };
    const U bits=static_cast<U>(bytes.size())*8;
    while(bytes.size()>=64){block(bytes.first(64));bytes=bytes.subspan(64);}
    std::array<B,128> end{};std::ranges::copy(bytes,end.begin());end[bytes.size()]=0x80;
    const unsigned size=bytes.size()<56?64:128;
    for(unsigned i=0;i<8;++i)end[size-1-i]=static_cast<B>(bits>>(8*i));
    block(std::span{end}.first(64));if(size==128)block(std::span{end}.last(64));
    Hash result{};for(unsigned i=0;i<8;++i)for(unsigned j=0;j<4;++j)result[4*i+j]=static_cast<B>(h[i]>>(24-8*j));
    return result;
}
std::optional<Bytes> manifest_block(const Catalog& c) {
    const auto bytes=encode(c);if(!bytes)return {};
    WireWriter w;w.out={'C','R','P','G','D','E','M',2};W len=40,schema=2,flags=c.flags;
    w(len,schema,flags);w.append(sha256(*bytes));return std::move(w.out);
}
std::optional<Hash> manifest_binding(const Catalog& c,std::span<const B> manifest) {
    // This is the digest calculation, not activation/validation of an arbitrary manifest.
    // The full manifest is assembled by a caller from the known legacy, DEM,
    // DEV and VIT fields in that order. Never locate a block by scanning magic.
    const auto code=encode(c);if(!code||manifest.size()>16*MiB-64)return {};
    WireWriter w;const std::string_view domain="CRPGDEM-BIND-v2";
    w.append({reinterpret_cast<const B*>(domain.data()),domain.size()});W n=static_cast<W>(manifest.size());
    w(n);w.append(manifest);w.append(sha256(*code));return sha256(w.out);
}
} // namespace
