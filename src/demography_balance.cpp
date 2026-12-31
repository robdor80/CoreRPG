#include "demography_internal.hpp"
#include <algorithm>
#include <set>
namespace corerpg::psych::detail::demography {
namespace {
bool sum(U& a,U b) noexcept {if(b>infinite-a)return false;a+=b;return true;}
bool zero_sum(std::array<U,4> left,std::array<U,4> right) noexcept {
    // Cancel magnitudes directly. V0+B+E and V+D+S can exceed u64 even
    // when all persisted fields are representable.
    for(auto& a:left)for(auto& b:right){const auto n=std::min(a,b);a-=n;b-=n;}
    return left==std::array<U,4>{}&&right==std::array<U,4>{};
}
bool bounded(const Counts& x,const Unit& u) noexcept {
    return x.l<=u.l&&x.i<=u.i&&x.b<=u.births&&x.d<=u.deaths&&x.e<=u.entries&&x.s<=u.exits&&
       x.l<=u.living&&x.i<=u.living-x.l&&x.reserved_d<=u.deaths-x.d&&
       x.reserved_d==x.l+x.i&&zero_sum({x.v0,x.b,x.e,0},{x.l,x.i,x.d,x.s});
}
auto segkey(const Segment& s){return std::tuple{s.unit,s.profile,s.stage,s.cls,s.origin,s.ordinal};}
}
const Counts* Balance::counts(U id)const noexcept {auto i=units_.find(id);return i==units_.end()?nullptr:&i->second;}
const Member* Balance::member(U id)const noexcept {auto i=members_.find(id);return i==members_.end()?nullptr:&i->second;}
bool Balance::valid()const noexcept {
    Unit g{0,catalog_.max_latent,catalog_.max_living,0,0,0,0,catalog_.max_living};
    for(const auto& u:catalog_.units)
        if(!sum(g.births,u.births)||!sum(g.deaths,u.deaths)||!sum(g.entries,u.entries)||!sum(g.exits,u.exits))return false;
    if(!counts(0)||!bounded(*counts(0),g))return false;
    Counts combined;
    for(const auto& [id,x]:units_)if(id){
        const auto* u=catalog_.unit(id);if(!u||!bounded(x,*u)||!sum(combined.v0,x.v0)||
            !sum(combined.l,x.l)||!sum(combined.i,x.i)||!sum(combined.b,x.b)||!sum(combined.d,x.d)||
            !sum(combined.reserved_d,x.reserved_d))return false;
    }
    const auto& global=*counts(0);
    if(combined.v0!=global.v0||combined.l!=global.l||combined.i!=global.i||combined.b!=global.b||
       combined.d!=global.d||combined.reserved_d!=global.reserved_d)return false;
    // Reconcile authoritative identities with *current* membership, not origin.
    U individuals=0;
    for(const auto& [id,m]:members_) {
        const auto* t=catalog_.type(m.type);
        if(!id||id!=m.id||id>catalog_.max_id||!t||m.life<1||m.life>3||
           (t->cls==0&&(m.unit||m.life!=1||m.source))||(m.unit&&!counts(m.unit))||
           (m.life==3&&!t->cls))return false;
        if(t->cls&&m.life!=3&&m.unit&&!sum(individuals,1))return false;
    }
    if(individuals!=global.i)return false;
    // Private fixture path. Product writer will maintain sparse indices rather
    // than scan all identities on every cut.
    for(const auto& [id,x]:units_)if(id){
        U n=0,l=0;for(const auto& [_,m]:members_)if(m.unit==id&&m.life!=3&&!sum(n,1))return false;
        for(const auto& s:segments_)if(s.unit==id&&!sum(l,s.quantity))return false;
        if(n!=x.i||l!=x.l)return false;
    }
    return true;
}
std::optional<Balance> Balance::seal(const Catalog& c,std::span<const Member> members,
      std::span<const Segment> segments,std::span<const Legacy> legacy) {
    if(!demography::valid(c)||members.size()>c.members||segments.size()>c.segments||(!(c.features&32)&&!segments.empty()))return {};
    Balance b;b.catalog_=c;b.units_.emplace(0,Counts{});
    for(const auto& u:c.units)b.units_.emplace(u.id,Counts{});
    U previous=0;
    for(const auto& m:members) {
        const auto* type=c.type(m.type);
        if(m.id<=previous||!type||m.source||!b.units_.contains(m.unit))return {};
        previous=m.id;
        b.members_.emplace(m.id,m);
        if(m.life!=3&&m.unit){
            for(U id:{U(0),m.unit}){auto& x=b.units_.at(id);if(!sum(x.i,1)||!sum(x.v0,1)||!sum(x.reserved_d,1))return {};}
        }
    }
    const auto* service=b.member(c.source);
    if(!service||c.type(service->type)->cls||service->life!=1||service->unit)return {};
    std::map<U,U> quantities,groups;
    for(const auto& g:legacy) {
        if(!g.group||groups.contains(g.group)||g.latent>g.total||g.issued!=g.total-g.latent||g.excluded>g.latent)return {};
        groups.emplace(g.group,g.latent-g.excluded);quantities.emplace(g.group,0);
    }
    for(const auto& s:segments) {
        if(!s.unit||!c.unit(s.unit)||!s.profile||!s.origin||s.cls!=1||!groups.contains(s.origin)||
           (!b.segments_.empty()&&!(segkey(b.segments_.back())<segkey(s))))return {};
        b.segments_.push_back(s);if(!sum(quantities.at(s.origin),s.quantity))return {};
        for(U id:{U(0),s.unit}){auto& x=b.units_.at(id);if(!sum(x.l,s.quantity)||!sum(x.v0,s.quantity)||!sum(x.reserved_d,s.quantity))return {};}
    }
    if(groups!=quantities||!b.valid())return {};
    return b;
}
bool Balance::birth(U first,U count,U type,U unit){
    const auto* t=catalog_.type(type);
    if(!t||t->cls!=2||!(t->admits&8)||!unit||!counts(unit)||!first||
       !count||count>32||count>catalog_.members-members_.size()||
       first>catalog_.max_id||count-1>catalog_.max_id-first||
       (!members_.empty()&&first<=members_.rbegin()->first))return false;
    auto b=*this;
    for(U n=0;n<count;++n)
        if(!b.members_.emplace(first+n,Member{first+n,type,unit,1,0}).second)return false;
    for(U id:{U(0),unit}){
        auto& row=b.units_.at(id);
        if(!sum(row.b,count)||!sum(row.i,count)||!sum(row.reserved_d,count))return false;
    }
    if(!b.valid())return false;
    swap_same_catalog(b);return true;
}
bool Balance::move(U id,U to){
    const auto* found=member(id);
    if(!found||found->life==3||found->source||!catalog_.type(found->type)->cls||
       !counts(to)||found->unit==to||!(catalog_.features&8))return false;
    auto b=*this;auto& m=b.members_.at(id);const U from=m.unit;
    if(from){auto& x=b.units_.at(from);--x.i;--x.reserved_d;if(!sum(x.s,1))return false;}
    if(to){auto& x=b.units_.at(to);if(!sum(x.i,1)||!sum(x.reserved_d,1)||!sum(x.e,1))return false;}
    auto& glob=b.units_.at(0);
    if(!from){if(!sum(glob.i,1)||!sum(glob.reserved_d,1)||!sum(glob.e,1))return false;}
    else if(!to){--glob.i;--glob.reserved_d;if(!sum(glob.s,1))return false;}
    m.unit=to;
    if(!b.valid())return false;
    units_.swap(b.units_);members_.swap(b.members_);return true;
}
bool Balance::source(U id,U event){
    const auto* m=member(id);
    if(!m||m->life==3||!catalog_.type(m->type)->cls||m->source||!event)return false;
    members_.at(id).source=event;return true;
}
bool Balance::control(U id,U event){
    const auto* m=member(id);
    if(!m||m->life==3||!event||m->source!=event||!catalog_.type(m->type)->cls)return false;
    auto b=*this;auto& next=b.members_.at(id);next.life=3;
    if(next.unit)for(U u:{U(0),next.unit}){auto& x=b.units_.at(u);if(!x.i||!x.reserved_d||!sum(x.d,1))return false;--x.i;--x.reserved_d;}
    if(!b.valid())return false;
    units_.swap(b.units_);members_.swap(b.members_);return true;
}
bool Balance::reversible(U id,B next) {
    auto i=members_.find(id);if(i==members_.end()||i->second.source||i->second.life==3||next<1||next>2||
       next==i->second.life||!catalog_.type(i->second.type)->cls)return false;
    i->second.life=next;return true;
}
}
