// Existing J3 cutover attachment, not a second RPC, input or correction.
#pragma once
#include "J3TraversalDependency32.h"
namespace d32::terrain::j3::gripcutover {
namespace tw=traversalwire;
inline constexpr uint32_t Magic=0x31434750u; // PGC1
inline constexpr size_t Header=10,WitnessHeader=2+wire::ActionStampBytes+8;
struct Witness {
    tw::StaticGripTransfer transfer;
    wire::ActionStamp previous;
    XZ center;
};
struct Envelope {
    wire::Bytes topology;
    std::vector<Witness> grips;
};
inline bool matches(const Envelope& value,wire::Profile p,transport::Profile tp,wire::TraversalReceipt trv){
    if(p!=wire::Profile::Legacy||trv!=wire::TraversalReceipt::Version1||value.grips.empty()||value.grips.size()>2)return false;
    const auto parsed=wire::detail::parseEnvelope(value.topology,p,tp,trv);
    if(!parsed)return false;
    const auto& g=parsed->topology.geometry;const auto& s=parsed->topology.seed;
    if(s.members.size()!=2||s.frame!=g.activationTick)return false;
    std::array<bool,2> seen{};
    for(const auto& item:value.grips){
        const auto& t=item.transfer;
        if(!tw::transferSyntax(t)||!topology::bounded(item.center))return false;
        const auto& a=t.next.targets[0]->activation;const auto& c=a.content;
        if(c.request.world!=g.world||c.request.fieldEpoch!=g.fieldEpoch||c.request.domainEpoch!=s.epoch||
           c.nextTx!=g.transaction||c.job!=g.job||c.digest!=g.digest||c.geometryRevision!=s.geometryRevision||
           c.origin.chunk.x!=g.originChunkX||c.origin.chunk.z!=g.originChunkZ||c.origin.revision!=s.originId||
           a.activationTick!=g.activationTick||a.completedDomainTick+1!=s.frame)return false;
        const auto valid=[&](const wire::ActionStamp& q,uint64_t tick){
            return q.valid(tick)&&q.active&&!q.suspended&&q.phase==tr::Phase::Attached&&q.held==tr::bit(tr::Role::Front)&&
                q.sequence==t.next.sequence&&q.start==t.next.start&&q.expires==t.next.expires&&
                q.definition==t.next.definition&&q.definitionRevision==t.next.definitionRevision&&q.asset==t.next.asset&&
                q.assetRevision==t.next.assetRevision&&q.profile==t.next.profile;
        };
        if(!valid(item.previous,a.completedDomainTick))return false;
        size_t i=0;
        for(;i<s.members.size();++i)if(s.members[i].player==t.next.scope.pawn&&s.members[i].generation==t.next.scope.pawnEpoch)break;
        if(i==s.members.size()||seen[i]||!parsed->actions[i]||!valid(*parsed->actions[i],s.frame))return false;
        seen[i]=true;
    }
    // A cutover must not smuggle any unaccounted action reference.
    for(size_t i=0;i<seen.size();++i)if(bool(parsed->actions[i])!=seen[i])return false;
    return true;
}
inline std::optional<wire::Bytes> encode(const Envelope& value,wire::Profile p,transport::Profile tp,wire::TraversalReceipt trv){
    if(value.topology.size()>transport::cutover(tp)||!matches(value,p,tp,trv))return {};
    std::array<wire::Bytes,2> transfers;
    size_t n=Header+value.topology.size();
    for(size_t i=0;i<value.grips.size();++i){
        auto t=tw::encodeTransfer(value.grips[i].transfer);if(!t)return {};
        n+=WitnessHeader+t->size();transfers[i]=std::move(*t);
    }
    if(n>transport::cutover(tp))return {};
    wire::Writer w(n);
    w.u(Magic,4);w.u(1,1);w.u(value.grips.size(),1);w.u(value.topology.size(),4);
    w.b.insert(w.b.end(),value.topology.begin(),value.topology.end());
    for(size_t i=0;i<value.grips.size();++i){
        w.u(transfers[i].size(),2);wire::writeAction(w,value.grips[i].previous);w.xz(value.grips[i].center);
        w.b.insert(w.b.end(),transfers[i].begin(),transfers[i].end());
    }
    return std::move(w.b);
}
inline std::optional<Envelope> decode(std::span<const uint8_t> bytes,wire::Profile p,transport::Profile tp,wire::TraversalReceipt trv){
    if(bytes.size()<Header||bytes.size()>transport::cutover(tp))return {};
    wire::Reader h(bytes.first(Header));
    if(h.u(4)!=Magic||h.u(1)!=1)return {};
    const auto count=h.u(1),size=h.u(4);
    if(!h.done()||!count||count>2||size>bytes.size()-Header||size<wire::HeaderBytes)return {};
    Envelope value;
    auto payload=bytes.subspan(Header,size_t(size));
    const auto parsed=wire::detail::parseEnvelope(payload,p,tp,trv);
    if(!parsed||!parsed->topology.seed.frame)return {};
    value.topology.assign(payload.begin(),payload.end());
    auto rest=bytes.subspan(Header+size_t(size));
    for(uint64_t i=0;i<count;++i){
        if(rest.size()<WitnessHeader)return {};
        wire::Reader r(rest.first(WitnessHeader));
        const auto len=r.u(2);
        auto stamp=wire::readAction(r,parsed->topology.seed.frame-1);
        auto center=r.xz();
        if(!r.done()||!stamp||len>tw::TransferMax||len>rest.size()-WitnessHeader)return {};
        auto t=tw::decodeTransfer(rest.subspan(WitnessHeader,size_t(len)));if(!t)return {};
        value.grips.push_back({std::move(*t),*stamp,center});
        rest=rest.subspan(WitnessHeader+size_t(len));
    }
    if(!rest.empty()||!matches(value,p,tp,trv))return {};
    return value;
}
}
