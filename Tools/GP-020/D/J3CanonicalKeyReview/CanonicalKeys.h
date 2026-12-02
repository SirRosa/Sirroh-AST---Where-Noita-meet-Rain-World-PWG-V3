// Design-only canonical run identity review. Not a new wire profile,
// network decoder, registry, authority, field owner, or runtime path.
#pragma once
#include "J3ClientDomain32.h"
#include "JointBoundary32.h"
namespace d32::terrain::j3::keyreview {
struct Row {j::FeatureKey feature;f::Run run;topology::Segment shape;};
struct Plan {
    std::shared_ptr<const GeometryClosure> closure;
    std::vector<Row> rows;
};
inline bool sameRun(const f::Run& a,const f::Run& b){
    return a.a==b.a&&a.b==b.b&&a.ghostBefore==b.ghostBefore&&a.ghostAfter==b.ghostAfter&&a.direction==b.direction;
}
inline bool sameShape(const topology::Segment& a,const topology::Segment& b){
    return a.oneSided&&b.oneSided&&a.friction==b.friction&&wire::eq(a.a,b.a)&&wire::eq(a.b,b.b)&&
           wire::eq(a.ghostBefore,b.ghostBefore)&&wire::eq(a.ghostAfter,b.ghostAfter);
}
inline std::optional<Plan> derive(const j::BoundLease& bound){
    try{
        auto closure=GeometryClosure::deriveVerified(bound);
        if(!closure)return {};
        Plan out{closure,{}};const auto& id=bound->id.content;
        auto cmOf=[](f::a1::Metres p){return cm({float(p.x),float(p.z)});};
        for(const auto& [key,chunk]:bound->finalRoot->chunks()){
            auto contour=bound->finalRoot->derived(key);if(!contour)continue;
            auto geometry=f::a1::geometry(bound->finalRoot,key,id.origin,id.job,128-out.rows.size());
            if(!geometry.value||geometry.value->runs.size()!=contour->runs.size())return {};
            for(size_t i=0;i<contour->runs.size();++i){
                const auto& d=contour->runs[i];const auto& g=geometry.value->runs[i];
                topology::Segment s;s.oneSided=true;s.friction=.7f;s.a=cmOf(g.a);s.b=cmOf(g.b);
                s.ghostBefore=cmOf(g.ghostBefore);s.ghostAfter=cmOf(g.ghostAfter);
                Row row{{id.request.fieldEpoch,key,contour->dependencies,d.a,d.direction,id.origin.revision},d,s};
                if(std::any_of(out.rows.begin(),out.rows.end(),[&](const auto& x){return x.feature==row.feature||sameShape(x.shape,s);}))return {};
                out.rows.push_back(std::move(row));
            }
        }
        if(out.rows.empty()||out.rows.size()!=bound->source->totalRuns||out.rows.size()>128)return {};
        return out;
    }catch(...){return {};}
}
// Experiment uses the already existing exact-width Writer and Reader only.
// Epoch/count/stamp are supplied externally from independently verified
// closure and owner. No message framing or network protocol assigned.
inline std::optional<wire::Bytes> packIDs(std::span<const uint64_t> ids,uint64_t high){
    if(ids.empty()||ids.size()>128||!high)return {};
    wire::Writer w(ids.size()*8);std::set<uint64_t> seen;
    for(auto id:ids){if(!id||id>high||id==UINT64_MAX||!seen.insert(id).second)return {};w.u(id,8);}
    return w.b;
}
inline std::optional<std::vector<uint64_t>> readIDs(std::span<const uint8_t> bytes,size_t count,uint64_t high){
    if(!count||count>128||bytes.size()!=count*8||!high)return {};
    wire::Reader r(bytes);std::vector<uint64_t> ids;ids.reserve(count);
    std::set<uint64_t> seen;
    for(size_t i=0;i<count;++i){auto id=r.u(8);if(!id||id>high||id==UINT64_MAX||!seen.insert(id).second)return {};ids.push_back(id);}
    if(!r.ok())return {};return ids;
}
// Only the current authenticated authority can provide actual key mapping.
// The independent receiver reconstructs shapes from canonical geometry, not
// from the packet. IDs for initial mapping still require authenticated owner.
inline std::optional<wire::Bytes> capture(const Plan& plan,const std::shared_ptr<const ActiveBundle>& bundle,const wire::Packet& receipt){
    if(!bundle||!plan.closure||plan.closure->bound()!=bundle->bound||
       !plan.closure->matches(receipt)||!topology::valid(receipt.seed)||
       bundle->features.size()!=plan.rows.size())return {};
    std::vector<uint64_t> ids;
    for(const auto& row:plan.rows){
        auto it=std::find_if(bundle->features.begin(),bundle->features.end(),[&](const auto& f){return f.feature==row.feature;});
        if(it==bundle->features.end()||!sameRun(it->descriptor,row.run)||it->key.epoch!=receipt.seed.epoch)return {};
        auto s=std::find_if(receipt.seed.segments.begin(),receipt.seed.segments.end(),[&](const auto& x){return x.key==it->key;});
        if(s==receipt.seed.segments.end()||!sameShape(*s,row.shape))return {};
        ids.push_back(it->key.id);
    }
    return packIDs(ids,receipt.seed.high);
}
inline std::optional<std::vector<topology::Segment>> expand(const Plan& plan,std::span<const uint8_t> bytes,uint64_t high){
    if(!plan.closure)return {};
    auto ids=readIDs(bytes,plan.rows.size(),high);if(!ids)return {};
    std::vector<topology::Segment> out;
    for(size_t i=0;i<ids->size();++i){
        auto s=plan.rows[i].shape;s.key={plan.closure->bound()->id.content.request.domainEpoch,(*ids)[i]};out.push_back(s);
    }
    std::sort(out.begin(),out.end(),[](auto& a,auto& b){return a.key.id<b.key.id;});return out;
}
// Exact contiguous successor only. Gap/snapshot recovery cannot infer
// historical assignment or retired IDs; a future contract must address it
// separately. Full FeatureKey includes halo, not just physical shape.
inline bool transition(const Plan& old,std::span<const uint8_t> oldBytes,uint64_t oldHigh,
                       const Plan& next,std::span<const uint8_t> nextBytes,uint64_t nextHigh){
    if(!old.closure||!next.closure||nextHigh<oldHigh)return false;
    const auto& a=old.closure->bound()->id.content;const auto& b=next.closure->bound()->id.content;
    if(a.nextTx==UINT64_MAX||a.geometryRevision==UINT64_MAX||
       b.baseTx!=a.nextTx||b.nextTx!=a.nextTx+1||b.geometryRevision!=a.geometryRevision+1||
       b.job<=a.job||b.request.world!=a.request.world||b.request.fieldEpoch!=a.request.fieldEpoch||
       b.request.domainEpoch!=a.request.domainEpoch||!(a.origin==b.origin)||
       next.closure->bound()->id.activationTick<=old.closure->bound()->id.activationTick)return false;
    auto x=readIDs(oldBytes,old.rows.size(),oldHigh),y=readIDs(nextBytes,next.rows.size(),nextHigh);
    if(!x||!y)return false;
    for(size_t i=0;i<next.rows.size();++i){
        const auto& row=next.rows[i];
        auto p=std::find_if(old.rows.begin(),old.rows.end(),[&](const auto& q){return q.feature==row.feature;});
        if(p==old.rows.end()){if((*y)[i]<=oldHigh)return false;continue;}
        if(!sameRun(p->run,row.run)||!sameShape(p->shape,row.shape)||(*y)[i]!=(*x)[size_t(p-old.rows.begin())])return false;
    }
    return true;
}
}
