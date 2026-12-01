#pragma once
// H3 review oracle over existing GP030 canonical PREPARED content only.
// No field store ownership, lease minting, mutation, second clock or wire.
// D8 owns commit, atomic field+solver/history barrier, and final authorization.
// Historical independent H oracle ONLY; D8 CP86 owns canonical runtime
// classification. Never import this as a second field/anchor classifier.
// This scoped horizontal underside pilot policy is NOT a general POI policy.
#include "HybridPendulum.h"
#include "WorldField/JointFixtureA.h"
namespace d32::hybrid {
namespace hfield=pwg::field;
namespace prep=hfield::a2::j1prep;
enum class MountDisposition {Rejected,RetainedExact,RebindRequired,ChangedRunUnsupported,MountUnsupported};
struct MountWitness {
    std::shared_ptr<const hfield::Snapshot> base;
    prep::InvalidatedRun feature; // exact owner + nine dependencies + full run
    hfield::a1::Origin origin;
    XZ surface; // actual canonical contour point, separate from standoff
};
inline bool sameFeature(const prep::InvalidatedRun& a,const prep::InvalidatedRun& b){
    return a.owner==b.owner&&a.halo==b.halo&&prep::sameRun(a.descriptor,b.descriptor);
}
inline bool supportsPoint(const hfield::a1::MetreRun& r,XZ point){
    constexpr double eps=.01; // cm; finite strictly interior underside only
    const double ax=100*r.a.x,bx=100*r.b.x,az=100*r.a.z,bz=100*r.b.z;
    return r.direction==0&&std::abs(az-bz)<=eps&&std::abs(point.z-az)<=eps&&
           point.x>std::min(ax,bx)+eps&&point.x<std::max(ax,bx)-eps;
}
inline MountDisposition classifyPreparedMount(const MountWitness& old,const prep::Content& next,uint64_t job){
    using M=MountDisposition;
    if(!job||!old.base||next.base!=old.base||!old.origin.revision||!prep::validOrigin(old.origin)||
       !topology::bounded(old.surface)||old.feature.descriptor.direction!=0||
       old.base->transaction()==UINT64_MAX||old.base->tick()==UINT64_MAX)return M::Rejected;
    auto root=next.prepared.preview();
    if(!root||root->transaction()!=old.base->transaction()+1||root->tick()!=old.base->tick()+1||
       root->config().world!=old.base->config().world||&root->registry()!=&old.base->registry())return M::Rejected;
    hfield::Run before;
    if(!prep::resolveExact(*old.base,old.feature,before))return M::Rejected;
    const auto owner=old.feature.owner.key;
    auto oldGeom=hfield::a1::geometry(old.base,owner,old.origin,job,prep::MaxRuns);
    const auto oldContour=old.base->derived(owner);
    if(!oldGeom.value||!oldContour||oldGeom.value->runs.size()!=oldContour->runs.size())return M::Rejected;
    size_t matches=0;
    for(size_t i=0;i<oldContour->runs.size();++i)
        if(prep::sameRun(oldContour->runs[i],before)&&supportsPoint(oldGeom.value->runs[i],old.surface))++matches;
    if(matches!=1)return M::Rejected;
    const auto found=std::find_if(next.geometry.begin(),next.geometry.end(),[&](const auto& g){return g.version.owner==owner;});
    if(found==next.geometry.end()||std::count_if(next.geometry.begin(),next.geometry.end(),[&](const auto& g){return g.version.owner==owner;})!=1||
       !found->version.matches(root,job,old.origin))return M::Rejected;
    // Regenerate via the existing canonical consumer, never trust a stored
    // geometry packet by itself. Missing owner/halo is not proof of loss.
    auto geom=hfield::a1::geometry(root,owner,old.origin,job,prep::MaxRuns);
    if(!geom.value)return M::Rejected;
    const auto invalidated=std::count_if(next.invalidated.begin(),next.invalidated.end(),[&](const auto& f){return sameFeature(old.feature,f);});
    hfield::Run after;
    if(prep::resolveExact(*root,old.feature,after))return invalidated==0?M::RetainedExact:M::Rejected;
    if(invalidated!=1)return M::Rejected;
    const auto contour=root->derived(owner);
    if(!contour||geom.value->runs.size()!=contour->runs.size())return M::Rejected;
    size_t covering=0,exact=0;
    for(size_t i=0;i<geom.value->runs.size();++i){
        const auto& r=geom.value->runs[i];
        if(r.direction!=0||std::abs(100*r.a.z-old.surface.z)>.0001||
           std::abs(100*r.b.z-old.surface.z)>.0001||
           old.surface.x<std::min(100*r.a.x,100*r.b.x)-.0001||
           old.surface.x>std::max(100*r.a.x,100*r.b.x)+.0001)continue;
        ++covering;
        if(supportsPoint(r,old.surface)&&prep::sameRun(contour->runs[i],before))++exact;
    }
    // CP86 is deliberately stricter than the earlier H oracle: a split
    // or changed ghost/run is not an approved rebind, endpoint is ambiguous.
    if(covering)return covering==1&&exact==1?M::RebindRequired:M::ChangedRunUnsupported;
    // Independent material witness for this exact 10cm horizontal underside
    // fixture only. Missing contour alone never means lost support.
    const auto& cfg=old.base->config();
    if(cfg.side!=128||uint64_t(cfg.cellCmNumerator)!=10ULL*cfg.cellCmDenominator)return M::Rejected;
    const double x=double(old.surface.x)/10,z=double(old.surface.z)/10;
    if(std::abs(z-std::round(z))>1e-7)return M::Rejected;
    const auto row=int64_t(std::llround(z)),right=int64_t(std::floor(x));
    const auto left=std::abs(x-std::round(x))<=1e-7?int64_t(std::llround(x))-1:right;
    auto isSolid=[](const hfield::Snapshot& snap,int64_t x,int64_t z)->std::optional<bool>{
        auto cell=hfield::address(x,z,128);
        if(!cell||!snap.derivedReady(cell->chunk))return {};
        auto it=snap.chunks().find(cell->chunk);
        if(it==snap.chunks().end()||!it->second)return {};
        auto material=snap.registry().find(it->second->at(cell->x,cell->z));
        return material?std::optional<bool>(material->solid):std::nullopt;
    };
    for(auto col=left;col<=right;++col){
        auto oldAbove=isSolid(*old.base,col,row),oldBelow=isSolid(*old.base,col,row-1);
        auto newAbove=isSolid(*root,col,row),newBelow=isSolid(*root,col,row-1);
        if(!oldAbove||!oldBelow||!newAbove||!newBelow||!*oldAbove||*oldBelow||*newAbove||*newBelow)
            return M::ChangedRunUnsupported;
    }
    return M::MountUnsupported;
}
struct DetachLayoutReview {
    Key removedAnchor,removedUpper,rod,payload,lower;
};
// Pure target layout proposal, no commands queued or emitted. D8 must verify
// committed loss and choose a single common transaction + versioned 2/1
// receipt barrier. An uncertain/rebind result can never authorize removal.
inline std::optional<DetachLayoutReview> reviewDetachLayout(const Descriptor& d,const MountWitness& old,
        const prep::Content& next,uint64_t job){
    auto l=describe(d);
    const auto standoff=old.surface.z-d.anchor.z;
    // Explicit D8 CP81 horizontal underside placement policy; no arbitrary
    // descriptor selected merely because some other mount was lost.
    if(!l||!d.rodContact||!std::isfinite(standoff)||standoff<3||standoff>10||
       std::abs(d.anchor.x-old.surface.x)>.01f||
       classifyPreparedMount(old,next,job)!=MountDisposition::MountUnsupported)return {};
    return DetachLayoutReview{l->bodies[0].key,l->joints[0].key,l->bodies[1].key,l->bodies[2].key,l->joints[1].key};
}
}
