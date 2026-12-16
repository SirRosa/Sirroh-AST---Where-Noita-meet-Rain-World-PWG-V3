// W40-4 native admission seam. Read-only calls on the existing domain thread.
#pragma once
#include "NativeStandingSupport32.h"
#include "Traversal/BoundFieldTraversal.h"

namespace pwg::field::traversal32 {
namespace T=pwg::traversal;
struct FieldFrame {
    std::shared_ptr<const T::BoundFieldTraversal> field;
    T::Vec2 capsuleCenter;
};
inline FieldFrame hostField(const FrameRequest& q,const d::terrain::JointRuntime& runtime,
                            d::Key pawn,T::Scope scope,const T::CapsuleProfile& profile,
                            T::FeatureCoverage coverage,T::MaterialCapabilityMap materials,bool guidedBasinLocal=false){
    auto bundle=runtime.bundle();const auto* world=runtime.authorityWorld();
    if(!bundle||!world||!runtime.interactive()||!profile.valid()||
       pawn.epoch!=scope.domainEpoch||!world->bindingValid(pawn))return {};
    // The historic exactView includes the ordinary whole-field wire size
    // profile. The standalone projection instead validates the exact same
    // live lease/frame/stamp here and its full inventory in buildView below.
    const auto& lease=bundle->bound;
    if(guidedBasinLocal){
        if(!lease||!lease->source||q.expected!=lease||q.frame!=world->tick()||
           q.frame<lease->id.activationTick||q.stamp!=stampOf(lease))return {};
    }else if(exactView(q,lease,world->tick())!=Status::Ready)return {};
    const auto body=world->nativeBody(pawn);
    b2ShapeId shape{};
    if(!b2Body_IsValid(body)||b2Body_GetShapeCount(body)!=1||
       b2Body_GetShapes(body,&shape,1)!=1||!b2Shape_IsValid(shape)||
       b2Shape_GetType(shape)!=b2_capsuleShape)return {};
    const auto c=b2Shape_GetCapsule(shape);
    if(!sameCapsule({double(c.radius)*100.,double(c.radius)*100.+50.*std::abs(c.center2.y-c.center1.y)},
                    {profile.radiusCm,profile.halfHeightCm}))return {};
    const auto pose=world->pose(pawn).p;
    const auto b=bundle->bound;
    const T::View view{scope,q.frame,profile.revision,b->id.content.job,true};
    auto f=guidedBasinLocal?
        T::BoundFieldTraversal::buildGuidedBasinLocal(view,q.expected,b,world->tick(),coverage,std::move(materials)):
        T::BoundFieldTraversal::build(view,q.expected,b,world->tick(),coverage,std::move(materials));
    if(!f||runtime.bundle()!=bundle||world->tick()!=q.frame||!runtime.interactive())return {};
    return {std::move(f),{pose.x,pose.z}};
}
// Call from already admitted current or restored historical seed. The caller
// must use the existing frame->BoundLease lookup, NOT Replica.Bound() on replay.
template<class Binding>
FieldFrame seedField(const FrameRequest& q,const j::BoundLease& local,const d::topology::Seed& seed,
                    d::Key pawn,T::Scope scope,const T::CapsuleProfile& profile,
                    T::FeatureCoverage coverage,T::MaterialCapabilityMap materials,Binding&& binding){
    if(exactView(q,local,seed.frame)!=Status::Ready||!profile.valid()||pawn.epoch!=scope.domainEpoch)return {};
    const auto& id=local->id.content;
    if(seed.epoch!=id.request.domainEpoch||seed.geometryRevision!=id.geometryRevision||
       seed.originId!=id.origin.revision||seed.bodies.size()>64||!binding(pawn))return {};
    auto body=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& b){return b.key==pawn;});
    if(body==seed.bodies.end()||body->shape!=d::topology::Shape::Capsule||
       !sameCapsule({body->half.x,body->half.z},{profile.radiusCm,profile.halfHeightCm}))return {};
    auto f=T::BoundFieldTraversal::build({scope,q.frame,profile.revision,id.job,true},
        q.expected,local,seed.frame,coverage,std::move(materials));
    return f?FieldFrame{std::move(f),{body->pose.p.x,body->pose.p.z}}:FieldFrame{};
}
template<class Replica,class Roster,class Binding>
FieldFrame clientField(const FrameRequest& q,Replica& replica,const Roster& roster,
                       d::Key pawn,T::Scope scope,const T::CapsuleProfile& profile,
                       T::FeatureCoverage coverage,T::MaterialCapabilityMap materials,Binding&& binding){
    if(!replica.Interactive())return {};
    const auto b=replica.Bound();const auto* seed=replica.Gameplay(roster);
    if(!seed)return {};
    auto frame=seedField(q,b,*seed,pawn,scope,profile,coverage,std::move(materials),std::forward<Binding>(binding));
    return replica.Bound()==b&&replica.Interactive()?frame:FieldFrame{};
}
// The local motor support must be the exact native segment. No nearest-edge
// fallback. Native Key is not the serialized target identity.
inline std::optional<d::Key> hostFieldSupport(const T::BoundFieldTraversal& frame,
        const T::TerrainTargetDescriptor& target,const d::terrain::JointRuntime& runtime){
    auto b=runtime.bundle();auto* w=runtime.authorityWorld();
    if(!b||!w||!runtime.interactive()||b->bound!=frame.lease()||w->tick()!=frame.view().tick||
       frame.resolve(target).status!=T::Availability::Valid)return {};
    auto k=runtime.support(target.feature,b);
    return k&&w->bindingValid(*k)?k:std::nullopt;
}
template<class Binding>
std::optional<d::Key> seedFieldSupport(const T::BoundFieldTraversal& frame,const T::TerrainTargetDescriptor& target,
                                     const d::topology::Seed& seed,Binding&& binding){
    const auto& b=frame.lease();const auto& id=b->id.content;
    if(frame.resolve(target).status!=T::Availability::Valid||seed.frame!=frame.view().tick||
       seed.epoch!=id.request.domainEpoch||seed.geometryRevision!=id.geometryRevision||
       seed.originId!=id.origin.revision||seed.segments.size()>512)return {};
    auto ref=frame.localRef(target);
    auto g=a1::geometry(b->finalRoot,target.feature.owner,id.origin,id.job,512);
    if(!ref||!g.value||ref->feature>g.value->runs.size())return {};
    const auto& run=g.value->runs[size_t(ref->feature-1)];
    std::optional<d::Key> result;
    for(const auto& s:seed.segments)if(matchesShape(s,run)){
        if(result||!binding(s.key))return {};
        result=s.key;
    }
    return result;
}
}
