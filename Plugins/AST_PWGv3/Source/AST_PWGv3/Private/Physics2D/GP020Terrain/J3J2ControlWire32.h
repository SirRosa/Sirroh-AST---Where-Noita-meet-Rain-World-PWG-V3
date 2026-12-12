// B's existing J2 control messages over the authenticated owner channel.
// No new grant, registry, field owner, clock or gameplay authorization.
// Pin is resolved by the local caller; native connection/principal never serialized.
#pragma once
#include "J3GP050JoinTransport32.h"
namespace d32::terrain::j3::gp050join::control {
inline constexpr uint32_t Magic=0x434a3250u; // P2JC
inline constexpr uint16_t Version=1;
inline constexpr size_t MaxBytes=4096;
enum class Kind:uint8_t { Ready=1,Barrier=2,PartAck=3,CompactBarrier=4 };
struct PartAck {
    uint64_t serial=0;
    uint16_t index=0;
    bool operator==(const PartAck&)const=default;
};
inline bool serialValid(const Pin& p,uint64_t serial)noexcept{
    return serial>=p.firstWireSerial&&serial-p.firstWireSerial<=F::MaxTransactions+1;
}
inline bool readyValid(const Ready& r,const W::Identity& id){
    return r.pin.matches(id)&&serialValid(r.pin,r.wireSerial)&&contentMatches(r.pin,r.content,r.head)&&
        r.head.tx<=F::MaxTransactions&&W::validId(r.content,id,r.content.completedDomainTick)&&
        r.content.content.digest!=J::Digest{}&&r.head.record!=J::Digest{}&&r.head.root!=J::Digest{};
}
inline void prefix(W::Writer& w,const Pin& p,Kind k){
    w.u(Magic,4);w.u(Version,2);w.u(uint8_t(k),1);w.u(0,1);
    w.u(p.scope.session.bytes,1);
    for(size_t n=0;n<p.scope.session.bytes;++n)w.u(uint8_t(p.scope.session.value[n]),1);
    for(auto x:{p.world,p.scope.domain,p.scope.field,p.scope.generation,p.scope.serial,p.player,p.pawnGeneration,p.firstWireSerial})w.u(x,8);
}
// observed is supplied by the actual local owner-channel adapter, not parsed
// from payload, not a client assertion. The complete pin remains local.
template<class Observed> inline bool prefix(W::Reader& r,const Pin& expected,const Observed& observed,Kind kind)noexcept{
    if(!expected.valid()||!expected.observes(observed)||r.bytes.empty()||r.bytes.size()>MaxBytes||
       r.u(4)!=Magic||r.u(2)!=Version||r.u(1)!=uint8_t(kind)||r.u(1)||
       r.u(1)!=expected.scope.session.bytes)return false;
    for(size_t n=0;n<expected.scope.session.bytes;++n)
        if(r.u(1)!=uint8_t(expected.scope.session.value[n]))return false;
    for(auto x:{expected.world,expected.scope.domain,expected.scope.field,expected.scope.generation,
        expected.scope.serial,expected.player,expected.pawnGeneration,expected.firstWireSerial})
        if(r.u(8)!=x)return false;
    return r.ok;
}
inline bool readyBody(W::Writer& w,const Ready& r,const W::Identity& id){
    if(!readyValid(r,id))return false;
    auto receipt=F::encodeWitnessV2(r.head,*id.registry);
    if(!receipt||receipt->empty()||receipt->size()>F::ProductMarkerBytes)return false;
    w.u(r.wireSerial,8);W::activation(w,r.content);w.u(receipt->size(),2);
    w.bytes.insert(w.bytes.end(),receipt->begin(),receipt->end());return w.bytes.size()<=MaxBytes;
}
inline std::optional<Ready> readyBody(W::Reader& r,const Pin& p,const W::Identity& id){
    if(!p.matches(id))return {};
    Ready result;result.pin=p;result.wireSerial=r.u(8);result.content=W::activation(r);
    const auto n=r.u(2);
    if(!r.ok||!n||n>F::ProductMarkerBytes||n>r.bytes.size()-r.pos)return {};
    auto receipt=F::decodeWitnessV2(r.bytes.subspan(r.pos,size_t(n)),*id.registry);
    if(!receipt)return {};
    r.pos+=size_t(n);result.head=*receipt;
    if(!readyValid(result,id))return {};
    return result;
}
inline std::optional<Bytes> encodeReady(const Ready& r,const W::Identity& id){
    try{
        if(!readyValid(r,id))return {};
        W::Writer w;prefix(w,r.pin,Kind::Ready);
        if(!readyBody(w,r,id))return {};return std::move(w.bytes);
    }catch(...){return {};}
}
template<class Observed> inline std::optional<Ready> decodeReady(std::span<const uint8_t> bytes,const Pin& p,const Observed& observed,const W::Identity& id){
    try{
        W::Reader r{bytes};if(!prefix(r,p,observed,Kind::Ready))return {};
        auto result=readyBody(r,p,id);if(!result||!r.ok||r.pos!=bytes.size())return {};
        return result;
    }catch(...){return {};}
}
inline bool barrierValid(const Barrier& b,const W::Identity& id){
    return b.valid()&&readyValid(b.ready,id)&&b.ready.wireSerial<MaxSerial&&
        serialValid(b.ready.pin,b.ready.wireSerial+1)&&b.nativeOutputFrame<=INT32_MAX&&
        b.domainTick<=uint64_t(INT32_MAX)&&b.domainTick>=b.ready.content.activationTick&&
        b.nativeOutputFrame>=b.ready.content.nativeOutputFrame;
}
inline std::optional<Bytes> encodeBarrier(const Barrier& b,const W::Identity& id){
    try{
        if(!barrierValid(b,id))return {};
        W::Writer w;prefix(w,b.ready.pin,Kind::Barrier);
        if(!readyBody(w,b.ready,id))return {};
        w.u(b.domainTick,8);w.u(b.rosterRevision,8);w.u(uint64_t(b.nativeOutputFrame),8);w.digest(b.nativeDigest);
        if(w.bytes.size()>MaxBytes)return {};
        return std::move(w.bytes);
    }catch(...){return {};}
}
template<class Observed> inline std::optional<Barrier> decodeBarrier(std::span<const uint8_t> bytes,const Pin& p,const Observed& observed,const W::Identity& id){
    try{
        W::Reader r{bytes};if(!prefix(r,p,observed,Kind::Barrier))return {};
        auto ready=readyBody(r,p,id);if(!ready)return {};
        Barrier b{*ready,r.u(8),r.u(8),std::bit_cast<int64_t>(r.u(8)),r.digest()};
        if(!r.ok||r.pos!=bytes.size()||!barrierValid(b,id))return {};
        return b;
    }catch(...){return {};}
}
// Compact barrier binds the exact canonical READY already sent by AP.
// The local READY is not supplied or reconstructed by the remote message.
inline std::optional<Bytes> encodeCompactBarrier(const Barrier& b,const W::Identity& id){
    try{
        if(!barrierValid(b,id))return {};
        const auto ready=encodeReady(b.ready,id);if(!ready)return {};
        W::Writer w;prefix(w,b.ready.pin,Kind::CompactBarrier);
        w.digest(payloadHash(*ready));
        w.u(b.domainTick,8);w.u(b.rosterRevision,8);w.u(uint64_t(b.nativeOutputFrame),8);w.digest(b.nativeDigest);
        if(w.bytes.size()>MaxBytes)return {};
        return std::move(w.bytes);
    }catch(...){return {};}
}
template<class Observed> inline std::optional<Barrier> decodeCompactBarrier(std::span<const uint8_t> bytes,const Pin& p,
        const Observed& observed,const W::Identity& id,const Ready& local){
    try{
        W::Reader r{bytes};if(!prefix(r,p,observed,Kind::CompactBarrier)||local.pin!=p)return {};
        const auto ready=encodeReady(local,id);if(!ready||r.digest()!=payloadHash(*ready))return {};
        Barrier b{local,r.u(8),r.u(8),std::bit_cast<int64_t>(r.u(8)),r.digest()};
        if(!r.ok||r.pos!=bytes.size()||!barrierValid(b,id))return {};
        return b;
    }catch(...){return {};}
}
inline std::optional<Bytes> encodePartAck(const Pin& p,PartAck a){
    try{
        if(!p.valid()||!serialValid(p,a.serial)||a.index>=transport::parts(Profile))return {};
        W::Writer w;prefix(w,p,Kind::PartAck);w.u(a.serial,8);w.u(a.index,2);return std::move(w.bytes);
    }catch(...){return {};}
}
template<class Observed> inline std::optional<PartAck> decodePartAck(std::span<const uint8_t> bytes,const Pin& p,const Observed& observed){
    W::Reader r{bytes};if(!prefix(r,p,observed,Kind::PartAck))return {};
    PartAck a{r.u(8),uint16_t(r.u(2))};
    if(!r.ok||r.pos!=bytes.size()||!serialValid(p,a.serial)||a.index>=transport::parts(Profile))return {};
    return a;
}
}
