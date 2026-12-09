// NP10 successor-only transport projection. Omit only the exact static
// segment shape bytes regenerated from the independently verified field.
// Native key identity/order, all bodies/inputs/actions and whole canonical
// receipt digest are preserved. No new topology or authority admission.
#pragma once
#include "J3GripCutover32.h"
#include "WorldField/J3FieldWireA.h"
namespace d32::terrain::j3::projectedcutover {
inline constexpr auto Profile=wire::Profile::Legacy;
inline constexpr auto Transport=transport::Profile::Scaled;
inline constexpr auto Mode=wire::TraversalReceipt::Version2Owners;
inline constexpr size_t Cap=transport::cutover(Transport);
inline constexpr size_t MapBytes=10,HashBytes=32;
struct ShapeSet {
    uint64_t epoch=0,tx=0;
    std::vector<topology::Segment> runs;
};
inline std::optional<ShapeSet> shapes(const j::Root& root,const j::Origin& origin,uint64_t job,uint64_t epoch,
                                      const f::a2::ActiveSet& active){
    try{
        if(!root||!epoch||!job||!root->transaction()||active.isLegacy())return {};
        ShapeSet out{epoch,root->transaction(),{}};
        for(auto key:active.owners()){
            auto g=f::a1::geometry(root,key,origin,job,active.maxRuns()-out.runs.size());
            if(!g.value)return {};
            for(const auto& r:g.value->runs){
                auto cmOf=[](f::a1::Metres p){return cm({float(p.x),float(p.z)});};
                topology::Segment s;s.oneSided=true;s.friction=.7f;
                s.a=cmOf(r.a);s.b=cmOf(r.b);s.ghostBefore=cmOf(r.ghostBefore);s.ghostAfter=cmOf(r.ghostAfter);
                out.runs.push_back(s);
            }
            if(out.runs.size()>active.maxRuns())return {};
        }
        if(out.runs.empty()||out.runs.size()>512)return {};
        return out;
    }catch(...){return {};}
}
inline void segment(wire::Writer& w,const topology::Segment& s,Key k){
    w.key(k);w.xz(s.a);w.xz(s.b);w.flag(s.oneSided);w.xz(s.ghostBefore);w.xz(s.ghostAfter);w.f(s.friction);
}
// Header is identical to canonical wire, not a new game-state schema.
// Counts read with the same caps before any allocation or geometry access.
struct Header {uint64_t tx=0,job=0,epoch=0;size_t count=0;};
inline std::optional<Header> header(std::span<const uint8_t> in){
    if(in.size()<wire::HeaderBytes||in.size()>Cap)return {};
    wire::Reader r(in.first(wire::HeaderBytes));
    if(r.u(4)!=wire::Magic||r.u(4)!=wire::wireTag(Profile,Transport,Mode))return {};
    (void)r.u(8);(void)r.u(8);
    Header h;h.tx=r.u(8);h.job=r.u(8);
    for(int i=0;i<3;++i)(void)r.u(8);
    for(int i=0;i<4;++i)(void)r.u(8);
    h.epoch=r.u(8);
    for(int i=0;i<7;++i)(void)r.u(8);
    h.count=size_t(r.u(4));
    const auto bodies=r.u(4),joints=r.u(4),groups=r.u(4),members=r.u(4);
    if(!r.done()||!h.tx||!h.job||!h.epoch||!h.count||h.count>512||
       !bodies||bodies>64||joints||groups||members!=2||bodies<members)return {};
    return h;
}
inline std::optional<wire::Bytes> projectPacket(std::span<const uint8_t> raw,const j::Root& root,
        const j::Origin& origin,const f::a2::ActiveSet& active){
    const auto h=header(raw);if(!h||!root||root->transaction()!=h->tx)return {};
    const auto parsed=wire::detail::parseEnvelope(raw,Profile,Transport,Mode);
    const auto set=shapes(root,origin,h->job,h->epoch,active);
    if(!parsed||!set||set->runs.size()!=h->count)return {};
    try{
        wire::Writer out(raw.size());out.b.insert(out.b.end(),raw.begin(),raw.begin()+wire::HeaderBytes);
        std::array<bool,512> seen{};
        for(size_t i=0;i<h->count;++i){
            const auto& actual=parsed->topology.seed.segments[i];
            const auto bytes=raw.subspan(wire::HeaderBytes+i*wire::SegmentBytes,wire::SegmentBytes);
            size_t found=h->count;
            for(size_t k=0;k<h->count;++k){
                if(seen[k])continue;
                const auto& expected=set->runs[k];
                if(!wire::eq(expected.a,actual.a)||!wire::eq(expected.b,actual.b))continue;
                wire::Writer w(wire::SegmentBytes);segment(w,expected,actual.key);
                if(std::equal(w.b.begin(),w.b.end(),bytes.begin())){
                    if(found!=h->count)return {};
                    found=k;
                }
            }
            if(found==h->count||actual.key.epoch!=h->epoch)return {};
            seen[found]=true;out.u(found,2);out.u(actual.key.id,8);
        }
        out.b.insert(out.b.end(),raw.begin()+wire::HeaderBytes+h->count*wire::SegmentBytes,raw.end());
        const auto hash=f::a2::j3wire::hash(raw);out.b.insert(out.b.end(),hash.begin(),hash.end());
        return out.b.size()<raw.size()?std::optional<wire::Bytes>(std::move(out.b)):std::nullopt;
    }catch(...){return {};}
}
inline std::optional<wire::Bytes> expandPacket(std::span<const uint8_t> in,const j::Root& root,
        const j::Origin& origin,const f::a2::ActiveSet& active){
    const auto h=header(in);if(!h||!root||root->transaction()!=h->tx)return {};
    const size_t tail=wire::HeaderBytes+h->count*MapBytes;
    if(in.size()<=tail+HashBytes||in.size()-HashBytes+h->count*(wire::SegmentBytes-MapBytes)>Cap)return {};
    const auto set=shapes(root,origin,h->job,h->epoch,active);
    if(!set||set->runs.size()!=h->count)return {};
    try{
        wire::Writer out(in.size()-HashBytes+h->count*(wire::SegmentBytes-MapBytes));
        out.b.insert(out.b.end(),in.begin(),in.begin()+wire::HeaderBytes);
        wire::Reader ids(in.subspan(wire::HeaderBytes,h->count*MapBytes));
        std::array<bool,512> seen{};
        for(size_t i=0;i<h->count;++i){
            const auto index=ids.u(2),id=ids.u(8);
            if(!ids.ok()||index>=h->count||seen[size_t(index)]||!id)return {};
            seen[size_t(index)]=true;segment(out,set->runs[size_t(index)],{h->epoch,id});
        }
        if(!ids.done())return {};
        out.b.insert(out.b.end(),in.begin()+tail,in.end()-HashBytes);
        const auto hash=f::a2::j3wire::hash(out.b);
        if(!std::equal(hash.begin(),hash.end(),in.end()-HashBytes)||
           !wire::detail::parseEnvelope(out.b,Profile,Transport,Mode))return {};
        return std::move(out.b);
    }catch(...){return {};}
}
// One ordinary receipt or two exact consecutive receipts for a held grip.
inline std::optional<wire::Bytes> project(std::span<const uint8_t> raw,const j::BoundLease& b,const f::a2::ActiveSet& active){
    if(!b||!b->source||!b->source->base||!b->finalRoot||b->id.content.nextTx<=1||raw.size()>Cap)return {};
    try{
        const auto& origin=b->id.content.origin;
        wire::Writer w(raw.size());auto append=[&](const wire::Bytes& a){w.u(a.size(),4);w.b.insert(w.b.end(),a.begin(),a.end());};
        if(gripcutover::isNativeEnvelope(raw)){
            const auto e=gripcutover::decodeNative(raw,Profile,Transport,Mode);if(!e)return {};
            auto old=projectPacket(e->completed,b->source->base,origin,active);
            auto next=projectPacket(e->topology,b->finalRoot,origin,active);
            if(!old||!next)return {};
            w.u(2,1);append(*old);append(*next);
        }else{
            auto next=projectPacket(raw,b->finalRoot,origin,active);if(!next)return {};
            w.u(1,1);append(*next);
        }
        return w.b.size()<raw.size()?std::optional<wire::Bytes>(std::move(w.b)):std::nullopt;
    }catch(...){return {};}
}
inline std::optional<wire::Bytes> expand(std::span<const uint8_t> in,const j::BoundLease& b,const f::a2::ActiveSet& active){
    if(!b||!b->source||!b->source->base||!b->finalRoot||b->id.content.nextTx<=1||in.size()<5||in.size()>Cap)return {};
    try{
        size_t pos=0;const uint8_t count=in[pos++];if(count!=1&&count!=2)return {};
        auto take=[&]()->std::optional<std::span<const uint8_t>>{
            if(in.size()-pos<4)return {};
            wire::Reader r(in.subspan(pos,4));const size_t n=size_t(r.u(4));pos+=4;
            if(n<wire::HeaderBytes||n>in.size()-pos)return {};
            auto span=in.subspan(pos,n);pos+=n;return span;
        };
        const auto& origin=b->id.content.origin;
        if(count==1){
            auto next=take();if(!next||pos!=in.size())return {};
            return expandPacket(*next,b->finalRoot,origin,active);
        }
        auto old=take();auto next=take();if(!old||!next||pos!=in.size())return {};
        auto a=expandPacket(*old,b->source->base,origin,active);
        auto z=expandPacket(*next,b->finalRoot,origin,active);
        if(!a||!z)return {};
        return gripcutover::encodeNative({std::move(*a),std::move(*z)},Profile,Transport,Mode);
    }catch(...){return {};}
}
}
