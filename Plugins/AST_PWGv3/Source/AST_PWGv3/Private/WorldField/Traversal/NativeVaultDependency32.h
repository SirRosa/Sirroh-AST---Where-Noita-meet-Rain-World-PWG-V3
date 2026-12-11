#pragma once
#include "Traversal/NativeVaultMeasure.h"
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"

// CP126: exact static Hurdle11 geometry/dependency adapter. Query-only;
// no input request, acknowledgement, native owner or live admission.
// CP124 validated the 90/50/90 cm stationary source envelope and zero
// selected clip start only. Other rows/heights/speeds require new proof.
namespace pwg::field::traversal32::vault11 {
namespace T=pwg::traversal;
namespace J=d32::terrain::j3;
namespace W=J::traversalwire;
inline constexpr uint8_t Roles=T::bit(T::Role::Front)|T::bit(T::Role::Back)|T::bit(T::Role::Landing);
struct Geometry {
    T::VaultLandingMeasure measured;
    T::VaultWarpFloor warp,terminal;
};
template<unsigned Type=11>
inline std::optional<Geometry> measure(const T::BoundFieldTraversal& frame,
        const T::TerrainTargetDescriptor& front,T::Vec2 center,const T::CapsuleProfile& cap,
        double warpTravel,double terminalTravel){
    auto m=T::measureNativeVaultLanding(frame,front,center,cap);
    if(m.status!=T::Availability::Valid||!m.front||!m.back||!m.landing||
       std::abs(m.wallHeightCm-90.)>.05||m.wallDepthCm!=(Type==6?20.:50.)||m.vaultHeightCm!=90.||
       !std::isfinite(warpTravel)||!std::isfinite(terminalTravel)||terminalTravel<=warpTravel)return {};
    const double reach=m.side*(center.x-m.frontPoint.x);
    if(reach<49.99||reach>75.01||std::abs(center.z-m.floorPoint.z-cap.halfHeightCm)>0.05)return {};
    const auto warp=T::bindNativeVaultWarpFloor(frame,m,warpTravel,cap);
    const auto terminal=T::bindNativeVaultWarpFloor(frame,m,terminalTravel,cap);
    if(warp.status!=T::Availability::Valid||terminal.status!=T::Availability::Valid||
       !warp.descriptor||!terminal.descriptor||warp.descriptor->feature!=terminal.descriptor->feature||
       !T::equalRun(warp.descriptor->run,terminal.descriptor->run))return {};
    return Geometry{std::move(m),warp,terminal};
}
template<unsigned Type=11>
inline bool definition(const W::Definition& def,int side,const T::CapsuleProfile& cap){
    const auto& a=def.action;
    if((side!=-1&&side!=1)||!cap.valid()||!a.valid()||a.asset!=Type||a.id!=2*Type+uint64_t(side>0)||
       a.profile!=cap.revision||a.velocitySpace!=T::RootVelocitySpace::World)return false;
    for(unsigned i=0;i<T::PhaseCount;++i)
        if(def.required[i]!=Roles||def.grips[i]||a.modes[i]!=T::DriveMode::Supported||
           a.supportRoles[i]!=T::Role::Landing||a.limits[i].maxSpeedCmS!=600.||
           a.gripOffsets[i].x!=0.||a.gripOffsets[i].z!=0.)return false;
    return true;
}
inline bool sameTarget(const T::TerrainTargetDescriptor& a,const T::TerrainTargetDescriptor& b){
    return a.activation==b.activation&&a.feature==b.feature&&T::equalRun(a.run,b.run)&&a.parameter==b.parameter;
}
// The caller must separately authenticate the actual request, validate
// ground contact, pose, full physical path and inventory before scheduling.
template<unsigned Type=11>
inline std::optional<J::TerrainActionDependency> dependency(const T::BoundFieldTraversal& frame,
        const T::TerrainTargetDescriptor& front,T::Vec2 center,const T::CapsuleProfile& cap,
        double warpTravel,double terminalTravel,const W::Definition& def,
        uint64_t sequence,uint64_t start,uint64_t expires,double initialPosition=0.){
    const auto g=measure<Type>(frame,front,center,cap,warpTravel,terminalTravel);
    if(!g||!definition<Type>(def,g->measured.side,cap)||!sequence||start<=frame.view().tick||
       expires<=start||expires-start>300||expires-start<180)return {};
    const auto& a=def.action;J::TerrainActionDependency out;
    out.scope=frame.view().scope;out.sequence=sequence;out.start=start;out.expires=expires;
    out.definition=a.id;out.definitionRevision=a.revision;out.asset=a.asset;out.assetRevision=a.assetRevision;out.profile=a.profile;
    out.targets[0]=g->measured.front;out.targets[1]=g->measured.back;out.targets[2]=g->terminal.descriptor;
    out.initial=J::TerrainStartClip{1,initialPosition,1.};
    return W::encode(out)?std::optional<J::TerrainActionDependency>(out):std::nullopt;
}
// Reconstruct from exactly the received front, historical local field,
// local actual asset profile and actual source pose. Never trust a merely
// syntactically valid triple of existing target refs.
template<unsigned Type=11>
inline std::optional<d32::wire::ActionDependency> (verify)(const J::TerrainActionDependency& incoming,
        const J::GeometryClosure& closure,const T::BoundFieldTraversal& frame,T::Vec2 center,
        const T::CapsuleProfile& cap,double warpTravel,double terminalTravel,const W::Definition& def){
    if(closure.bound()!=frame.lease()||incoming.scope!=frame.view().scope||
       !incoming.targets[0]||!incoming.targets[1]||!incoming.targets[2]||incoming.targets[3]||
       incoming.predecessor||!incoming.initial||incoming.initial->section!=1||
       !J::vault11StartPosition(incoming.initial->position)||incoming.initial->rate!=1.)return {};
    const auto expected=dependency<Type>(frame,*incoming.targets[0],center,cap,warpTravel,terminalTravel,def,
        incoming.sequence,incoming.start,incoming.expires,incoming.initial->position);
    if(!expected)return {};
    const auto a=W::encode(*expected),b=W::encode(incoming);
    if(!a||!b||*a!=*b)return {};
    return J::bindTerrainAction(incoming,def.action,def.required,def.grips,closure);
}
} // namespace pwg::field::traversal32::vault11
