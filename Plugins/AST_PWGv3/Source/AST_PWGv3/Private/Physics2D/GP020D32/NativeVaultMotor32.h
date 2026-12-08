#pragma once
#include "World32.h"
#include "Traversal/NativeAstVaultWarp.h"
#include "Traversal/GroundObstacleMeasure.h"

// CP124: scoped native Hurdle11 motor policy. Uses the existing action
// transaction and supported impulse owner. No native body/actor writes,
// no independent clock, no production catalogue registration.
namespace d32::vaultmotor {
namespace T=pwg::traversal;
struct Binding11 {
    T::Vec2 front,back,landing;
    int side=0;
};
template<class ClearInventory>
inline T::ActionStep Continue11(const T::ActionState& Old,const T::vault11::Profile& P,
    const Binding11& Bind,const Pose& Physical,const ContactView& Contact,Key Floor,
    const T::View& V,const T::Provider& Provider,const T::ClearanceGeometry& Geometry,
    const T::CapsuleProfile& Cap,ClearInventory&& clearInventory){
    constexpr uint8_t All=T::bit(T::Role::Front)|T::bit(T::Role::Back)|T::bit(T::Role::Landing);
    const auto& Def=Old.definition;const auto& Ticket=Old.ticket.plan;const int Side=Bind.side;
    if(!IsInGameThread()||!P.asset.IsValid()||P.windows.Num()!=3||Def.asset!=11||
       (Side!=-1&&Side!=1)||Def.id!=22+uint64_t(Side>0)||Def.length!=P.length||
       Old.clip.rate!=1.||Ticket.predecessor||!Cap.valid()||Cap.revision!=V.profile||
       !Bind.front.finite()||!Bind.back.finite()||!Bind.landing.finite()||
       Bind.front.z!=Bind.back.z||!Floor.id||Floor.epoch!=V.scope.domainEpoch||
       !(Ticket.scope==V.scope)||Ticket.profile!=V.profile)return {};
    for(unsigned i=0;i<T::PhaseCount;++i)
        if(Ticket.required[i]!=All||Ticket.grips[i]||Def.modes[i]!=T::DriveMode::Supported||
           Def.supportRoles[i]!=T::Role::Landing||Def.limits[i].maxSpeedCmS!=600.)return {};
    const double FloorZ=Bind.landing.z-Cap.halfHeightCm-2.*Cap.contactToleranceCm;
    auto AnchorMatches=[&](unsigned i,const T::Anchor& A){
        const T::Vec2 Expect=i==0?Bind.front:i==1?Bind.back:T::Vec2{Bind.landing.x,FloorZ};
        return A.valid()&&std::abs(A.x-Expect.x)<1.e-5&&std::abs(A.z-Expect.z)<1.e-5&&
            A.nx==0.&&A.nz==1.&&A.vx==0.&&A.vz==0.;
    };
    // Finish has no RootEvaluator callback; validate all immutable
    // canonical anchors up front as well. This pilot is STATIC terrain.
    for(unsigned i=0;i<3;++i){
        if(Ticket.targets[i].source!=T::Source::Terrain)return {};
        const auto E=Provider.resolve(Ticket.targets[i],V);
        if(E.status!=T::Availability::Valid||!T::sameView(E.tick,E.receipt,V)||!AnchorMatches(i,E.anchor))return {};
    }
    const T::Vec2 Center{Physical.p.x,Physical.p.z};
    if(!Center.finite()||!std::isfinite(Physical.v.x)||!std::isfinite(Physical.v.z)||
       !clearInventory(Center,Center,V))return {};
    const auto Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
    T::vault11::Targets Targets;
    if(!T::vault11::targets(P,{Bind.front.x,0,Bind.front.z},{Bind.back.x,0,Bind.back.z},FloorZ,Side,Targets))return {};
    auto Next=Old.clip;Next.simTick=V.tick;Next.position=std::min(Next.length,Next.position+1./60.);
    const double BackX=Bind.back.x;
    const double TopCenter=Bind.front.z+Cap.halfHeightCm;
    const double CrossX=BackX-Side*(Cap.radiusCm+12.);
    const bool Across=Side*(Center.x-BackX)<=-(Cap.radiusCm+5.);
    const bool Gate=Old.clip.position<P.windows[2].begin&&Next.position>=P.windows[2].begin&&!Across;
    if(Gate)Next.position=Old.clip.position;
    auto PhaseNow=Old.ticket.phase;
    if(PhaseNow==T::Phase::Approach&&Next.position>=P.windows[0].end)PhaseNow=T::Phase::Attached;
    else if(PhaseNow==T::Phase::Attached&&Next.position>=P.windows[1].end)PhaseNow=T::Phase::Transfer;
    else if(PhaseNow==T::Phase::Transfer&&Next.position>=Next.length)PhaseNow=T::Phase::Recovery;
    const bool Finish=Old.ticket.phase==T::Phase::Recovery&&Old.clip.position>=Old.clip.length&&
        Contact.support==Floor&&Contact.nz>=.9f&&std::abs(Contact.point.z-FloorZ)<2.&&
        std::abs(Center.x-Bind.landing.x)<5.&&std::abs(Center.z-Bind.landing.z)<3.&&std::hypot(Physical.v.x,Physical.v.z)<20.;
    if(Finish){
        if(!clearInventory(Center,Bind.landing,V))return {};
        Next.phase=T::ClipPhase::Finished;
    }
    return T::advanceAction(Old,V,PhaseNow,Finish,Next,Provider,[&](const T::ClipSample& A,const T::ClipSample& B,const T::Decision& D,T::Vec2& Velocity){
        if(D.resolved!=All)return false;
        for(unsigned i=0;i<3;++i)if(!AnchorMatches(i,D.anchors[i]))return false;
        T::Vec2 Delta;
        if(Gate){
            const T::Vec2 Goal{Center.z<TopCenter+3.?Center.x:CrossX,TopCenter+8.};
            const T::Vec2 Error=Goal-Center;const double Dist=std::hypot(Error.x,Error.z);
            if(Dist>0.)Delta=Error*(std::min(Dist,std::min({240.,8.*Dist,std::sqrt(2.*981.*Dist)})/60.)/Dist);
        }else if(A.position<A.length){
            FTransform Raw(Facing,FVector(Center.x,0,Center.z));
            if(!T::vault11::step(P,Targets,float(A.position),float(B.position),Raw)||FMath::Abs(Raw.GetLocation().Y)>1.e-5||
               !Raw.GetRotation().Equals(Facing,1.e-4))return false;
            Delta={Raw.GetLocation().X-Center.x,Raw.GetLocation().Z-Center.z};
            const double Len=std::hypot(Delta.x,Delta.z);if(Len>10.)Delta=Delta*(10./Len);
        }else{
            const T::Vec2 Error=Bind.landing-Center;const double Dist=std::hypot(Error.x,Error.z);
            if(Dist>0.)Delta=Error*(std::min(Dist,std::min({600.,12.*Dist,std::sqrt(2.*981.*Dist)})/60.)/Dist);
        }
        auto Clear=[&](T::Vec2 Dv){return T::sweepCapsulePath(V,Cap,{{Center,0},{Center+Dv,0}},Geometry,1).evidence.status;};
        auto Status=Clear(Delta);
        if(Status==T::Availability::Removed){
            const auto Front=T::constrainGroundApproach(V,Cap,Geometry,Center,Delta,Bind.front,Side,true,false);
            const auto Back=T::constrainLowerDrop(V,Cap,Geometry,Center,Delta,Bind.back,-Side);
            const bool Aok=Front.status==T::Availability::Valid,Bok=Back.status==T::Availability::Valid;
            if(!Aok&&!Bok)return false;
            if(Aok&&Bok&&std::hypot(Front.delta.x-Back.delta.x,Front.delta.z-Back.delta.z)>1.e-6)return false;
            Delta=Aok?Front.delta:Back.delta;Status=Clear(Delta);
        }
        if(Status!=T::Availability::Valid||!clearInventory(Center,Center+Delta,V))return false;
        Velocity=Delta*60.;return true;
    });
}
} // namespace d32::vaultmotor
