#include "demography_internal.hpp"
#include <algorithm>
#include <stdexcept>
namespace corerpg::psych::detail::demography {
namespace {
bool sum(U& a,U b) noexcept {if(b>infinite-a)return false;a+=b;return true;}
bool product(U a,U b,U& out) noexcept {if(a&&b>infinite/a)return false;out=a*b;return true;}
constexpr std::array peaks{Dim::physical,Dim::semantic,Dim::work,Dim::participants,
    Dim::dependencies,Dim::candidates,Dim::origin_record};
Vector persistent(Vector v) noexcept {
    for(auto d:peaks)v[d]=0;
    return v;
}
Vector difference(const Vector& a,const Vector& b) noexcept {
    Vector out;for(std::size_t i=0;i<dimensions;++i)out.values[i]=a.values[i]-b.values[i];return out;
}
}
std::optional<Vector> add(const Vector& a,const Vector& b) noexcept {
    Vector v=a;for(std::size_t i=0;i<dimensions;++i)if(!sum(v.values[i],b.values[i]))return {};return v;
}
std::optional<Vector> multiply(const Vector& a,U n) noexcept {
    Vector v;for(std::size_t i=0;i<dimensions;++i)if(!product(a.values[i],n,v.values[i]))return {};return v;
}
std::optional<Vector> sequential(const Vector& a,const Vector& b) noexcept {
    auto v=add(persistent(a),persistent(b));
    if(v)for(auto d:peaks)(*v)[d]=std::max(a[d],b[d]);
    return v;
}
bool fits(const Vector& v,const Vector& c) noexcept {
    for(std::size_t i=0;i<dimensions;++i)if(v.values[i]>c.values[i])return false;
    return true;
}
bool admissible(const Vector& u,const Vector& h,const Vector& n,const Vector& c) noexcept {
    const auto prior=sequential(u,h);
    const auto total=prior?sequential(*prior,n):std::nullopt;
    return total&&fits(*total,c);
}
std::optional<Vector> layout(const Layout& l) noexcept {
    if(l.entry_limit>16*MiB||l.legacy_origin>l.save||(!l.dev&&(l.dev_rows||l.dev_pending||l.dev_binding)))return {};
    U f7=0,p=0,floor=0,streams=0;
    if(l.dev){
        floor=36;if(!sum(floor,l.dev_binding)||!product(88,l.dev_rows,p)||!sum(floor,p)||
            !product(16,l.dev_pending,p)||!sum(floor,p)||!product(93,l.dev_rows,f7)||
            !product(21,l.dev_pending,p)||!sum(f7,p))return {};
    }
    Vector v;v[Dim::agenda]=l.agenda;v[Dim::typed_bytes]=l.save;
    v[Dim::extension]=l.extension;v[Dim::custody]=l.custody;v[Dim::origin_bytes]=l.legacy_origin;
    v[Dim::envelope]=l.extension;v[Dim::root]=l.save;v[Dim::streams]=l.streams;
    if(!sum(v[Dim::agenda],std::max(f7,floor))||v[Dim::agenda]>l.entry_limit||
       !sum(v[Dim::envelope],f7)||!sum(v[Dim::origin_bytes],l.extension)||!sum(v[Dim::origin_bytes],l.custody)||
       !product(l.streams,16,streams)||!sum(v[Dim::root],228)||!sum(v[Dim::root],l.entry_limit)||
       !sum(v[Dim::root],streams)||!sum(v[Dim::root],l.extension)||!sum(v[Dim::root],l.custody))return {};
    v[Dim::generation]=v[Dim::root];return v;
}
Vector caps(const Catalog& c,const AgendaConfig& a,U last,U rev,U file_limit) noexcept {
    Vector v; // Unknown limits remain zero: callers must explicitly bound each supported dimension.
    const auto set=[&](Dim d,U n){v[d]=n;};
    const auto arch=archive_ceilings(a.storage);
    const U e=std::min({a.entry_bytes,arch.agenda_bytes,16*MiB});
    set(Dim::agenda,e);set(Dim::source,e);set(Dim::control,e);set(Dim::typed_bytes,arch.typed_bytes);
    set(Dim::origin_bytes,arch.origin_bytes);set(Dim::extension,arch.origin_bytes);set(Dim::metadata,arch.origin_bytes);
    set(Dim::custody,std::min(c.custody,arch.origin_bytes));set(Dim::envelope,arch.origin_bytes);
    set(Dim::root,std::min(arch.root_bytes,a.limits.max_bytes));set(Dim::generation,std::min(file_limit,128*MiB));
    set(Dim::entities,c.max_id);set(Dim::ids,last<=e/81?e/81-last:0);set(Dim::terminal,v[Dim::ids]);
    set(Dim::revisions,infinite-rev);set(Dim::pending,std::min<U>(a.max_pending,65536));set(Dim::wakes,65536);
    set(Dim::anchors,65536);set(Dim::crosses,65536);set(Dim::streams,std::min(a.reserved_streams,a.limits.max_streams));
    set(Dim::properties,262144);set(Dim::collections,262144);set(Dim::physical,64);set(Dim::semantic,64);
    set(Dim::participants,193);set(Dim::dependencies,64);set(Dim::candidates,32);
    set(Dim::members,c.members);set(Dim::journal,c.journal);set(Dim::proof,c.journal);set(Dim::direct,c.journal);
    set(Dim::dedup,c.dedup);set(Dim::processes,c.processes);set(Dim::segments,c.segments);
    set(Dim::canonical,c.canonical);set(Dim::origin_record,16*1024);set(Dim::work,c.steps);
    set(Dim::latent,c.max_latent);set(Dim::living,c.max_living);set(Dim::identified,c.max_living);
    // Aggregate limits never replace unit and account checks. Unsupported
    // resources stay at zero, even when the caller provides a larger cap.
    for(const auto& unit:c.units){
        if(!sum(v[Dim::births],unit.births)||!sum(v[Dim::deaths],unit.deaths)||
           !sum(v[Dim::entries],unit.entries)||!sum(v[Dim::exits],unit.exits))return {};
    }
    return v;
}
std::optional<Vector> charge(const Leg& l) noexcept {
    const bool source=l.act==Act::source, control=l.act==Act::control;
    if((!source&&!control&&l.act!=Act::crossing)||(l.selector&&l.selector!=static_cast<B>(l.act))||
       !l.agenda||l.pending||(source&&(l.agenda<165||l.witness_bytes<148||l.witness_bytes%2))||l.ids!=1||l.terminal!=1||!l.authentication||!l.work||
       l.revisions!=U(source||control)||l.direct!=(source?8U:0U)||
       l.deaths>U(control)||l.physical>64||l.semantic>64||
       (source?(!l.physical||!l.witness_bytes):(!l.semantic||l.witness_bytes))||
       (control&&l.agenda!=108)||(l.act==Act::crossing&&l.agenda!=106))return {};
    U d=0,q=0;
    if(l.selector==0){
        if(!l.literal)return {};
        const auto& s=*l.literal;
        if(!s.request||s.receipt<77||s.authority<108||s.authentication!=l.authentication||
           s.direct!=l.direct||s.witnesses!=l.witness_bytes||s.vector_bytes[3]!=s.witnesses||
           s.vector_bytes[1]!=s.proof_before||s.vector_bytes[2]!=s.proof_after||
           s.vector_bytes[7]!=s.linked)return {};
        d=401;for(U n:s.vector_bytes)if(!sum(d,n))return {};
        q=297;
        for(U n:{s.request,s.receipt,s.authority,s.authentication,s.external_framing,s.direct,s.proof_before,s.proof_after,s.witnesses,s.linked})
            if(!sum(q,n))return {};
    }else{
        if(l.literal||(l.selector==1?(!l.witness_bytes||l.direct!=8):(l.witness_bytes||l.direct)))return {};
        d=242;if(!sum(d,l.witness_bytes))return {};
        q=197;if(!sum(q,l.authentication)||!sum(q,l.direct))return {};
    }
    Vector v;v[Dim::agenda]=l.agenda;
    if(source)v[Dim::source]=l.agenda;
    if(control)v[Dim::control]=l.agenda;
    v[Dim::extension]=d;v[Dim::custody]=q;
    U x=d;if(!sum(x,q))return {};
    v[Dim::origin_bytes]=x;v[Dim::metadata]=x;v[Dim::envelope]=d;v[Dim::root]=x;v[Dim::generation]=x;
    v[Dim::work]=l.work;v[Dim::physical]=l.physical;v[Dim::semantic]=l.semantic;
    v[Dim::revisions]=l.revisions;v[Dim::terminal]=l.terminal;v[Dim::ids]=l.ids;v[Dim::pending]=l.pending;
    v[Dim::journal]=1;v[Dim::proof]=1;v[Dim::direct]=l.direct?1:0;v[Dim::deaths]=l.deaths;
    return v;
}
std::optional<Vector> maximum(std::span<const Branch> branches) noexcept {
    if(branches.empty())return {};
    Vector out;
    for(const auto& branch:branches){
        if(branch.empty())return {};
        Vector path;
        for(const auto& n:branch){if(!n)return {};auto p=sequential(path,*n);if(!p)return {};path=*p;}
        for(std::size_t i=0;i<dimensions;++i)out.values[i]=std::max(out.values[i],path.values[i]);
    }
    return out;
}
Budget::Budget(Vector cap,Vector used):cap_(cap),used_(used) {
    if(!fits(used,cap))throw std::invalid_argument("demography initial budget");
}
const Vector* Budget::reservation(Owner owner)const noexcept{
    const auto i=owners_.find(owner);return i==owners_.end()?nullptr:&i->second;
}
bool Budget::reserve(Owner owner,const Vector& v){
    if(!owner.kind||!owner.id||owners_.contains(owner)||!admissible(used_,held_,v,cap_))return false;
    auto next=sequential(held_,v);if(!next)return false;
    owners_.emplace(owner,v);held_=*next;return true;
}
Vector Budget::without(Owner owner)const noexcept {
    Vector other=difference(held_,owners_.find(owner)->second);
    for(auto d:peaks)other[d]=0;
    for(const auto& [id,cost]:owners_)if(id!=owner)
        for(auto d:peaks)other[d]=std::max(other[d],cost[d]);
    return other;
}
bool Budget::replace(Owner owner,const Vector& v){
    const auto at=owners_.find(owner);if(at==owners_.end())return false;
    const auto other=without(owner);
    if(!admissible(used_,other,v,cap_))return false;
    const auto next=sequential(other,v);if(!next)return false;
    at->second=v;held_=*next;return true;
}
bool Budget::consume(Owner owner,const Vector& spent,const Vector& still){
    const auto at=owners_.find(owner);if(at==owners_.end())return false;
    const auto total=sequential(spent,still);if(!total||!fits(*total,at->second))return false;
    const auto next_used=add(used_,persistent(spent));
    const auto next_held=sequential(without(owner),still);
    if(!next_used||!next_held||!admissible(*next_used,*next_held,{},cap_))return false;
    // no allocation after validating. A spent ID or historical byte stays used.
    used_=*next_used;held_=*next_held;
    if(still==Vector{})owners_.erase(at);else at->second=still;
    return true;
}
bool horizon(U e,U h,U z,U d,U n,U p) noexcept {
    const U s=std::max({e,h,z});return s<=d&&n<=d-s&&p<=d-s-n;
}
bool fixture_writer(Writer w) noexcept {
    switch(w){
    case Writer::activate:case Writer::vital:case Writer::birth:case Writer::cohort_birth:case Writer::new_member:case Writer::legacy:case Writer::cohort:case Writer::membership:case Writer::ack: return true;
    default:return false;
    }
}
bool production_ready(W) noexcept {return false;}
}

namespace corerpg::psych::detail::demography {
std::optional<Vector> exit_cost(U unit_bytes,U auth,bool counted,bool crossing) noexcept {
    if(!unit_bytes||unit_bytes>255)return {};
    Leg s{};s.act=Act::source;s.selector=1;s.agenda=165;s.witness_bytes=2*(73+unit_bytes);
    s.authentication=auth;s.direct=8;s.work=s.physical=s.revisions=s.terminal=s.ids=1;
    Leg h{};h.act=Act::control;h.selector=2;h.agenda=108;h.authentication=auth;
    h.work=h.semantic=h.revisions=h.terminal=h.ids=1;h.deaths=counted;
    const auto a=charge(s),b=charge(h);
    auto cost=a&&b?sequential(*a,*b):std::nullopt;
    if(!cost||!crossing)return cost;
    h.act=Act::crossing;h.selector=3;h.agenda=106;h.revisions=h.deaths=0;
    const auto x=charge(h);
    return x?sequential(*x,*cost):std::nullopt;
}
}
