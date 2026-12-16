#pragma once
#include "WorldField/Persistence/F5RotationSupervisor.h"

namespace pwg::field::a2::f5::supervisorwire {
// Private local supervisor protocol. No network/game RPC, filesystem path,
// identity selection or provisioning operation is carried by this protocol.
// The independently configured service chooses the identity and store.
using Snapshot=IRotationTrustSupervisor::Snapshot;
using Reply=IRotationTrustSupervisor::Reply;
using Result=IRotationTrustSupervisor::Result;
enum class Op:uint8_t { Load=1, CAS=2 };
inline constexpr uint32_t Magic=0x34525053;
inline constexpr size_t Limit=2*RotationTrustLimit+128;
inline Digest identity(const W::Identity& id){
    W::Writer w;w.digest(W::identityHash(id.config,*id.registry));
    w.u(id.fieldEpoch,8);w.u(id.domainEpoch,8);
    w.key(id.origin.chunk);w.u(id.origin.revision,8);w.u(uint32_t(id.origin.radius),4);
    w.u(id.active.side(),2);w.u(id.generalizedMaterials,1);
    return W::hash(w.bytes);
}
inline void snapshot(W::Writer& w,const Snapshot& s){
    w.u(s.generation,8);w.u(s.canonical.size(),4);
    w.bytes.insert(w.bytes.end(),s.canonical.begin(),s.canonical.end());
}
inline std::optional<Snapshot> snapshot(W::Reader& r,const W::Identity& id){
    Snapshot s;s.generation=r.u(8);auto n=r.u(4);
    if(!r.ok||n>RotationTrustLimit||n>r.bytes.size()-r.pos)return {};
    s.canonical.assign(r.bytes.begin()+r.pos,r.bytes.begin()+r.pos+n);r.pos+=size_t(n);
    return DecodeSupervisorSnapshot(s,id)?std::optional<Snapshot>(std::move(s)):std::nullopt;
}
inline void header(W::Writer& w,Op op,const Digest& id){
    w.u(Magic,4);w.u(1,2);w.u(uint8_t(op),1);w.u(0,1);w.digest(id);
}
struct Request{Op op;Snapshot expected,next;};
inline std::optional<Bytes> encodeRequest(const W::Identity& id,const Request& v){
    if(!id.valid()||!id.generalizedMaterials)return {};
    W::Writer w;header(w,v.op,identity(id));
    if(v.op==Op::CAS){
        if(!DecodeSupervisorSnapshot(v.expected,id)||!DecodeSupervisorSnapshot(v.next,id)||
           v.expected.generation==UINT64_MAX||v.next.generation!=v.expected.generation+1)return {};
        snapshot(w,v.expected);snapshot(w,v.next);
    }else if(v.op!=Op::Load||v.expected!=Snapshot{}||v.next!=Snapshot{})return {};
    return w.bytes;
}
inline std::optional<Request> decodeRequest(const W::Identity& id,std::span<const uint8_t> bytes){
    if(!id.valid()||!id.generalizedMaterials||bytes.empty()||bytes.size()>Limit)return {};
    W::Reader r{bytes};
    if(r.u(4)!=Magic||r.u(2)!=1)return {};
    Request v{};v.op=Op(r.u(1));
    if(r.u(1)||r.digest()!=identity(id)||!r.ok)return {};
    if(v.op==Op::CAS){
        auto old=snapshot(r,id),next=snapshot(r,id);
        if(!old||!next)return {};
        v.expected=std::move(*old);v.next=std::move(*next);
    }
    auto canonical=encodeRequest(id,v);
    if(!r.ok||r.pos!=bytes.size()||!canonical||
       !std::equal(canonical->begin(),canonical->end(),bytes.begin(),bytes.end()))return {};
    return v;
}
inline Bytes encodeReply(const W::Identity& id,Op op,const Digest& requestHash,const Reply& reply){
    W::Writer w;header(w,op,identity(id));w.digest(requestHash);
    const bool verified=reply.result==Result::Verified&&bool(DecodeSupervisorSnapshot(reply.observed,id));
    w.u(verified?1:0,1);if(verified)snapshot(w,reply.observed);return std::move(w.bytes);
}
inline std::optional<Reply> decodeReply(const W::Identity& id,const Request& request,
                                       const Bytes& sent,std::span<const uint8_t> bytes){
    if(bytes.empty()||bytes.size()>Limit||!id.valid())return {};
    W::Reader r{bytes};
    if(r.u(4)!=Magic||r.u(2)!=1||r.u(1)!=uint8_t(request.op)||r.u(1)||
       r.digest()!=identity(id)||r.digest()!=W::hash(sent)||!r.ok)return {};
    const auto ok=r.u(1);Reply reply{Result::ConflictOrUnknown,{}};
    if(ok==1){
        auto s=snapshot(r,id);
        if(!s||(request.op==Op::CAS&&*s!=request.next))return {};
        reply={Result::Verified,std::move(*s)};
    }else if(ok!=0)return {};
    if(!r.ok||r.pos!=bytes.size())return {};
    return reply;
}
// Must be called only after local OS peer authorization by the separately
// provisioned service. The game has no path to invoke this handler directly.
inline std::optional<Bytes> dispatch(const W::Identity& configured,IRotationTrustSupervisor& store,
                                    const Bytes& bytes){
    auto r=decodeRequest(configured,bytes);if(!r)return {};
    Reply reply{Result::ConflictOrUnknown,{}};
    try{
        if(auto actual=store.Load(configured);actual&&DecodeSupervisorSnapshot(*actual,configured)){
            if(r->op==Op::Load)reply={Result::Verified,*actual};
            else if(*actual==r->expected&&store.SubmitCAS(configured,r->expected,r->next)){
                const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(30);
                while(std::chrono::steady_clock::now()<until){
                    auto v=store.PollCAS();
                    if(v.result!=Result::Pending){
                        if(v.result==Result::Verified&&v.observed==r->next)reply=std::move(v);
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
            }
        }
    }catch(...){}
    return encodeReply(configured,r->op,W::hash(bytes),reply);
}
}
