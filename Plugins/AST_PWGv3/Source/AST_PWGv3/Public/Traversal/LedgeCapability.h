#pragma once
#include "Traversal/GroundObstacleMeasure.h"

namespace pwg::traversal {
// Value projection of a trusted native catalogue row. No UObject, second
// progression system, guessed asset, or new motor policy. The row's profile
// revision already includes its asset/side/capsule/mass/authored grip offset.
struct LedgeCapability {
    ActionDefinition definition;
    CapsuleProfile capsule;
    std::array<uint8_t,PhaseCount> required{},grips{};
    int side=0,style=-1;
    bool valid()const{
        const auto asset=definition.asset;
        const bool hop=nativeVerticalHopAsset(asset),back=nativeBackHopAsset(asset),drop=nativeLowerDropAsset(asset);
        const auto front=bit(Role::Front),support=bit(Role::Support);
        if(!definition.valid()||!capsule.valid()||capsule.revision!=definition.profile||
           (side!=-1&&side!=1)||style<0||style>1||(!hop&&!back&&!drop)||
           definition.id!=asset*2+uint64_t(side>0)||
           (hop&&style!=nativeVerticalHopDestinationStyle(asset))||(back&&style!=int(asset>=82))||(drop&&asset!=uint64_t(78+style))||
           required!=std::array<uint8_t,PhaseCount>{uint8_t(front|((hop||back)?support:0)),front,0,0}||
           grips!=std::array<uint8_t,PhaseCount>{0,front,0,0}||
           definition.modes[0]!=DriveMode::Supported||definition.modes[1]!=DriveMode::Grip||
           definition.supportRoles[0]!=Role::Front||definition.supportRoles[1]!=Role::Front)return false;
        const auto offset=definition.gripOffsets[1];
        return side*offset.x>capsule.radiusCm&&offset.z<0;
    }
    LedgeProfile queryProfile()const{
        const double reach=nativeBackHopAsset(definition.asset)?300.:
                           nativeVerticalHopAsset(definition.asset)?56.:100.;
        return {{capsule.revision,1,reach,0,.99,{0,1}},capsule,
            std::abs(definition.gripOffsets[1].x),-definition.gripOffsets[1].z,side};
    }
};
inline std::optional<LedgeCapability> ledgeCapability(const ActionDefinition& definition,
    const CapsuleProfile& capsule,const std::array<uint8_t,PhaseCount>& required,
    const std::array<uint8_t,PhaseCount>& grips,int side,int style){
    LedgeCapability row{definition,capsule,required,grips,side,style};
    return row.valid()?std::optional<LedgeCapability>(row):std::nullopt;
}
// The catalogue revision encodes its captured capsule dimensions. A
// live stance/capsule mismatch must not borrow that profile revision.
inline std::optional<LedgeCapability> ledgeCapabilityForShape(const ActionDefinition& definition,
    const CapsuleProfile& capsule,const std::array<uint8_t,PhaseCount>& required,
    const std::array<uint8_t,PhaseCount>& grips,int side,int style,double capturedRadius,double capturedHalfHeight){
    if(!std::isfinite(capturedRadius)||!std::isfinite(capturedHalfHeight)||
       capturedRadius<=0||capturedHalfHeight<capturedRadius||
       std::abs(capsule.radiusCm-capturedRadius)>.01||
       std::abs(capsule.halfHeightCm-capturedHalfHeight)>.01)return {};
    return ledgeCapability(definition,capsule,required,grips,side,style);
}
inline bool exactTerrainTarget(const TerrainTargetDescriptor& a,const TerrainTargetDescriptor& b){
    return a.activation==b.activation&&a.feature==b.feature&&equalRun(a.run,b.run)&&a.parameter==b.parameter;
}
struct LowerDropGeometry {
    Availability status=Availability::Invalid;
    std::optional<LedgeTarget> target;
    GroundObstacleMeasure obstacle;
};
// Shared by the actual authority/AP start gate and the local capability
// graph. A candidate is NOT an action, full root witness, or future safety.
inline LowerDropGeometry lowerDropGeometry(const BoundFieldTraversal& frame,
    const LedgeCapability& row,Vec2 center,double supportZ){
    LowerDropGeometry out;
    if(!row.valid()||!nativeLowerDropAsset(row.definition.asset)||
       frame.view().profile!=row.capsule.revision||!center.finite()||!std::isfinite(supportZ))return out;
    const auto q=frame.lowerDropLedges(row.queryProfile(),center,75.,512,32,65536,row.style);
    if(q.status==LedgeStatus::NoTarget){out.status=Availability::Removed;return out;}
    if(q.status!=LedgeStatus::Ready||q.targets.empty()){
        out.status=q.status==LedgeStatus::Invalid?Availability::Invalid:Availability::Unavailable;return out;
    }
    const auto& t=q.targets.front();
    if(std::abs(supportZ-t.anchor.z)>3.){out.status=Availability::Removed;return out;}
    out.obstacle=measureGroundObstacle(frame,t.descriptor,center,row.capsule);
    if(out.obstacle.status!=Availability::Valid){out.status=out.obstacle.status;return out;}
    if(out.obstacle.depthCm<=60.){out.status=Availability::Removed;return out;}
    out.status=Availability::Valid;out.target=t;return out;
}
inline bool lowerDropTargetGeometry(const BoundFieldTraversal& frame,
    const LedgeCapability& row,const TerrainTargetDescriptor& expected,Vec2 center,double supportZ){
    const auto q=lowerDropGeometry(frame,row,center,supportZ);
    return q.status==Availability::Valid&&q.target&&exactTerrainTarget(q.target->descriptor,expected);
}
}
