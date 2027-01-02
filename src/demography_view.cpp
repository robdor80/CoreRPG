#include "demography_view.hpp"
#include <algorithm>
#include <string_view>

namespace corerpg::psych::detail::demography {
namespace {
constexpr W count_view=2;
constexpr std::size_t cursor_offset=137, body_size=149, token_size=181;
void put(Bytes& out,U value,unsigned width){
    for(unsigned i=0;i<width;++i){
        out.push_back(static_cast<B>(value));
        value>>=8;
    }
}
void append(Bytes& out,std::span<const B> bytes){
    out.insert(out.end(),bytes.begin(),bytes.end());
}
Hash digest(std::string_view domain,const Bytes& bytes){
    Bytes input(domain.begin(),domain.end());
    append(input,bytes);
    return sha256(input);
}
// HMAC-SHA256 with a fixed 32-byte session key, RFC 2104.
Hash authenticate(const Hash& key,std::span<const B> input){
    Bytes inner(64,0x36), outer(64,0x5c);
    for(std::size_t i=0;i<key.size();++i){inner[i]^=key[i];outer[i]^=key[i];}
    constexpr std::string_view domain="P03-PAGE-v1";
    inner.insert(inner.end(),domain.begin(),domain.end());
    append(inner,input);
    append(outer,sha256(inner));
    return sha256(outer);
}
bool valid_mac(const Hash& key,std::span<const B> token){
    if(token.size()!=token_size)return false;
    const auto expected=authenticate(key,token.first(body_size));
    unsigned diff=0;
    for(std::size_t i=0;i<expected.size();++i)diff|=expected[i]^token[body_size+i];
    return diff==0;
}
Bytes selector(const CountAccess& a,CountQuery q){
    Bytes out{1};
    for(U v:{a.lineage,a.session,a.observer,q.unit})put(out,v,8);
    put(out,q.purpose,4);put(out,count_view,4);
    Bytes filter;put(filter,q.metrics,4);
    append(out,sha256(filter));
    Bytes effective;
    put(effective,a.observer,8);put(effective,q.unit,8);
    put(effective,count_view,4);put(effective,q.purpose,4);put(effective,q.metrics,4);
    append(out,digest("P03-PERM-v1",effective));
    return out;
}
}
CountPage CountView::read(const Balance& b,const CountSession& session,CountQuery q,
                          std::optional<std::span<const B>> token){
    if(!q.unit||!q.size||q.size>256||!q.metrics||q.metrics>127||
       !q.purpose||q.purpose>8||(q.purpose&(q.purpose-1)))return {};
    const auto a=session.current(b,q);
    if(!a||!a->lineage||!a->session||!a->observer||a->key==Hash{}||
       (a->material&q.metrics)!=q.metrics)return {};
    const auto& grants=b.catalog_.reads;
    const auto key=std::pair{a->observer,q.unit};
    const auto it=std::lower_bound(grants.begin(),grants.end(),key,[](const ReadGrant& g,auto k){
        return std::pair{g.principal,g.scope}<k;
    });
    if(it==grants.end()||it->principal!=a->observer||it->scope!=q.unit||
       !(it->views&count_view)||!(it->purposes&q.purpose))return {};

    auto header=selector(*a,q);
    U cursor=0;
    if(token){
        if(!valid_mac(a->key,*token)||!std::ranges::equal(header,token->first(header.size())))return {};
        Bytes size;put(size,q.size,4);
        if(!std::ranges::equal(size,token->subspan(body_size-4,4)))return {};
        for(unsigned i=0;i<8;++i)cursor|=U((*token)[cursor_offset+i])<<(8*i);
    }
    const auto* x=b.counts(q.unit);
    if(!x)return {};
    // The sealed balance guarantees L+I <= living. No global, V0 or reserved D.
    const std::array<U,7> values{x->l+x->i,x->l,x->i,x->b,x->d,x->e,x->s};
    Bytes rows;
    for(unsigned i=0;i<values.size();++i)if(q.metrics&(1U<<i)){
        rows.push_back(static_cast<B>(i+1));put(rows,values[i],8);
    }
    const auto count=rows.size()/9;
    if(token&&(!cursor||cursor>=count||cursor%q.size))return {};
    Bytes projection{1};
    put(projection,count_view,4);put(projection,q.unit,8);put(projection,q.metrics,4);
    put(projection,count,4);append(projection,rows);
    const auto revision=digest("P03-VIEW-v1",projection);
    if(token&&!std::ranges::equal(revision,token->subspan(header.size(),revision.size())))
        return {CountPage::Status::stale,{},{}};
    const auto first=static_cast<std::size_t>(cursor);
    const auto end=std::min(count,first+q.size);
    CountPage page{CountPage::Status::ok,{},{}};
    append(page.rows,std::span<const B>(rows).subspan(first*9,(end-first)*9));
    if(end<count){
        append(header,revision);put(header,end,8);put(header,q.size,4);
        const auto mac=authenticate(a->key,header);
        append(header,mac);page.next=std::move(header);
    }
    return page;
}
}
