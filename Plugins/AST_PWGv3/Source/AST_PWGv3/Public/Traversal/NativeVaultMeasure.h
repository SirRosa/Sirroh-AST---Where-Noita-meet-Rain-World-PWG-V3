#pragma once
#include "Traversal/GroundObstacleMeasure.h"

// GP-040 W40-6: scoped static, planar Vault geometry evidence.
// The original AST trace measures front/back/landing before the chooser.
// These values are not an action, not a collision/transform writer, and
// cannot authorize a montage, ACK or an unverified full root trajectory.
namespace pwg::traversal {
struct VaultLandingMeasure {
    Availability status=Availability::Invalid;
    std::optional<TerrainTargetDescriptor> front,back,landing;
    Vec2 frontPoint{},backPoint{},floorPoint{},landingCenter{};
    double wallHeightCm=0,wallDepthCm=0,vaultHeightCm=0;
    int side=0;
    size_t measureEdges=0,descriptorRuns=0,clearanceEdges=0;
};
inline int vaultOutwardSide(const TerrainTargetDescriptor& d){
    const auto& r=d.run;
    if(r.direction!=2||r.a.z!=r.b.z||r.a.x<=r.b.x)return 0;
    if(d.parameter==0&&r.ghostBefore.x==r.a.x&&r.ghostBefore.z<r.a.z)return 1;
    if(d.parameter==ParameterOne&&r.ghostAfter.x==r.b.x&&r.ghostAfter.z<r.b.z)return -1;
    return 0;
}
inline VaultLandingMeasure measureNativeVaultLanding(const BoundFieldTraversal& frame,
    const TerrainTargetDescriptor& front,Vec2 center,const CapsuleProfile& capsule,
    size_t maxRuns=512,size_t maxMeasureEdges=512,size_t maxClearanceEdges=65536){
    VaultLandingMeasure out;
    const auto& view=frame.view();
    const auto& lease=frame.lease();
    const int side=vaultOutwardSide(front);
    if(!lease||!capsule.valid()||capsule.revision!=view.profile||!center.finite()||!side||
       !maxRuns||maxRuns>512||!maxMeasureEdges||maxMeasureEdges>512||
       !maxClearanceEdges||maxClearanceEdges>65536)return out;
    auto deny=[&](Availability status){
        out.status=status;out.front.reset();out.back.reset();out.landing.reset();return out;
    };
    const auto measured=measureGroundObstacle(frame,front,center,capsule,maxMeasureEdges);
    out.measureEdges=measured.visited;
    if(measured.status!=Availability::Valid)return deny(measured.status);
    // Original Select Parkour Type converts depth >60 to Mantle, not Vault.
    // Scope: approach from the actual outward side with feet below the front.
    if(side*(center.x-measured.front.x)<=0||
       center.z-capsule.halfHeightCm>=measured.front.z||measured.depthCm>60.)
        return deny(Availability::Removed);
    // Find Vault Location (archived graph 24F1F8B4, E0605DBE):
    // Front + normalized inward direction * 150 -> Front; sphere radius 35.
    // Require a genuine first hit on this exact canonical back corner;
    // an overlap, intervening obstacle or unsupported trace is not a target.
    const Vec2 backTraceStart{measured.front.x-side*150.,measured.front.z};
    const auto backHit=sweepGroundSphere(frame,backTraceStart,measured.front,35.);
    if(backHit.status!=Availability::Valid)return deny(backHit.status);
    if(!backHit.hit||backHit.time<=0.||
       std::hypot(backHit.impact.x-measured.back.x,backHit.impact.z-measured.back.z)>1.e-5)
        return deny(Availability::Removed);
    // Select Parkour Type 23562D0C: Back + outward normal *55, then
    // down 250, sphere radius35. This is not a nearest-floor lookup.
    const Vec2 floorFrom{measured.back.x-side*55.,measured.back.z};
    const Vec2 floorTo{floorFrom.x,floorFrom.z-250.};
    const auto floorHit=sweepGroundSphere(frame,floorFrom,floorTo,35.);
    if(floorHit.status!=Availability::Valid)return deny(floorHit.status);
    if(!floorHit.hit||floorHit.time<=0.||floorHit.impact.z>=measured.back.z||
       std::abs(floorHit.impact.x-floorFrom.x)>1.e-5)return deny(Availability::Removed);
    const auto& geom=frame.geometry();
    // Bind both measured points to exact canonical run identities on this
    // lease. The back is a convex top endpoint opposite the approach.
    // The landing is a single uninterrupted top run with full support
    // margin for this capsule. Ambiguous identity/seam is fail-closed.
    std::optional<TerrainTargetDescriptor> back,landing;
    const auto& owners=lease->source->owners;
    if(owners.empty()||owners.size()>4)return deny(Availability::Unavailable);
    for(size_t i=0;i<owners.size();++i){
        const auto& owner=owners[i];
        const auto contour=lease->finalRoot->derived(owner.key);
        if(!contour)return deny(Availability::Unavailable);
        for(size_t k=0;k<contour->runs.size();++k){
            if(out.descriptorRuns>=maxRuns)return deny(Availability::Unavailable);
            ++out.descriptorRuns;
            const auto& run=contour->runs[k];
            if(run.direction!=2||run.a.z!=run.b.z||run.a.x<=run.b.x)continue;
            Ref r{Source::Terrain,uint64_t(i+1),owner.owner.revision,uint64_t(k+1),view.receipt,0.};
            const auto a=frame.describe(r);r.parameter=1.;
            const auto b=frame.describe(r);
            if(!a||!b)return deny(Availability::Unavailable);
            const auto ea=frame.resolve(*a),eb=frame.resolve(*b);
            if(ea.status!=Availability::Valid||eb.status!=Availability::Valid||
               ea.anchor.nz!=1.||eb.anchor.nz!=1.||ea.anchor.x<=eb.anchor.x||
               ea.anchor.z!=eb.anchor.z)return deny(Availability::Unavailable);
            for(const auto* d:{&*a,&*b}){
                if(vaultOutwardSide(*d)!=-side)continue;
                const auto e=frame.resolve(*d);
                if(e.status!=Availability::Valid)return deny(e.status);
                if(e.anchor.x==measured.back.x&&e.anchor.z==measured.back.z){
                    if(back)return deny(Availability::Unavailable);
                    back=*d;
                }
            }
            if(ea.anchor.z!=floorHit.impact.z)continue;
            const auto x=floorHit.impact.x;
            const double margin=capsule.radiusCm;
            if(x<=eb.anchor.x||x>=ea.anchor.x||
               x-eb.anchor.x<margin||ea.anchor.x-x<margin)continue;
            r.parameter=(ea.anchor.x-x)/(ea.anchor.x-eb.anchor.x);
            const auto d=frame.describe(r);
            if(!d)return deny(Availability::Unavailable);
            const auto e=frame.resolve(*d);
            if(e.status!=Availability::Valid||e.anchor.nz!=1.||
               std::abs(e.anchor.x-x)>1.e-5||e.anchor.z!=floorHit.impact.z)
                return deny(Availability::Unavailable);
            if(landing)return deny(Availability::Unavailable);
            landing=*d;
        }
    }
    if(!back||!landing)return deny(Availability::Unavailable);
    // Exact upright capsule, on the real floor rather than the sphere
    // center. Unknown coverage is not free space, and the original full
    // root/warp path still needs its separate start and per-step witness.
    const Vec2 land{floorHit.impact.x,floorHit.impact.z+capsule.halfHeightCm+2.*capsule.contactToleranceCm};
    for(double dx:{-capsule.radiusCm,0.,capsule.radiusCm}){
        const Vec2 below{land.x+dx,floorHit.impact.z-.1};
        const Vec2 above{below.x,floorHit.impact.z+.1};
        const auto lo=geom.interior(below,view),hi=geom.interior(above,view);
        if(lo==Interior::Unknown||hi==Interior::Unknown)return deny(Availability::Unavailable);
        if(lo!=Interior::Solid||hi!=Interior::Air)return deny(Availability::Removed);
    }
    const auto clear=sweepCapsulePath(view,capsule,{{land,0},{land,0}},geom,1,maxClearanceEdges);
    out.clearanceEdges=clear.work.edgeVisits;
    if(clear.evidence.status!=Availability::Valid)return deny(clear.evidence.status);
    out.front=front;out.back=*back;out.landing=*landing;
    out.frontPoint=measured.front;out.backPoint=measured.back;out.floorPoint=floorHit.impact;out.landingCenter=land;
    out.wallHeightCm=measured.heightCm;out.wallDepthCm=measured.depthCm;
    out.vaultHeightCm=measured.back.z-floorHit.impact.z;out.side=side;
    out.status=Availability::Valid;return out;
}
} // namespace pwg::traversal
