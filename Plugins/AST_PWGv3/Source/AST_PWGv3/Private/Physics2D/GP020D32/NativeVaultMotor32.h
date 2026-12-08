#pragma once
#include "World32.h"
#include "Traversal/NativeAstVaultWarp.h"
#include "Traversal/GroundObstacleMeasure.h"
#include "Physics2D/GP020Terrain/J3ClientDomain32.h"

// CP124: scoped native Hurdle11 motor policy. Uses the existing action
// transaction and supported impulse owner. No native body/actor writes,
// no independent clock, no production catalogue registration.
namespace d32::vaultmotor {
namespace T=pwg::traversal;
struct Binding11 {
    T::Vec2 front,back,landing;
    int side=0;
};
// One deterministic proposal shared by the live motor and the frozen
// geometric witness. The witness never advances the native solver.
struct Proposal11 {double position=0;T::Vec2 delta{};bool gate=false;};
template<unsigned Type=11,class ClearInventory>
inline std::optional<Proposal11> Propose11(const T::vault11::Profile& P,const Binding11& Bind,
    const T::vault11::Targets& Targets,const FQuat& Facing,T::Vec2 Center,double Position,
    const T::View& V,const T::ClearanceGeometry& Geometry,const T::CapsuleProfile& Cap,
    ClearInventory&& clearInventory){
    static_assert(Type==11||Type==6);
    if(!Center.finite()||!std::isfinite(Position)||Position<0.||Position>P.length||!V.coherent||
       P.windows.Num()!=3||!Cap.valid()||Cap.revision!=V.profile)return {};
    const int Side=Bind.side;if(Side!=-1&&Side!=1)return {};
    const double BackX=Bind.back.x,TopCenter=Bind.front.z+Cap.halfHeightCm;
    const double CrossX=BackX-Side*(Cap.radiusCm+12.);
    // CP144: start clearance adaptation in the authored FrontLedge
    // window, not at the last frame before descent. Retiming the accepted
    // sample keeps the original montage moving during lift and cross.
    // The full-height native capsule, exact geometry and all checks below
    // are unchanged; no new writer, no altered asset or cosmetic time.
    // Vault6 authored prefix already collides at sample four, before FrontLedge.
    const bool Transit=Position>=(Type==6?0.:P.windows[0].begin)&&Position<P.windows[2].begin;
    Proposal11 out;out.position=std::min(P.length,Position+(Transit?0.5:1.)/60.);
    const bool Across=Side*(Center.x-BackX)<=-(Cap.radiusCm+5.);
    out.gate=Position<P.windows[2].begin&&out.position>=P.windows[2].begin&&!Across;
    if(out.gate)out.position=Position;
    auto& Delta=out.delta;
        if(Transit||out.gate){
            // Do not request horizontal motion into the solid column
            // before the full capsule has cleared its top. If already
            // above the column, never send a lagging pawn back to front.
            const bool Lifted=Center.z>=TopCenter+3.;
            const double ApproachX=Bind.front.x+Side*(Cap.radiusCm+2.);
            const bool StillOutside=Side*(Center.x-Bind.front.x)>=Cap.radiusCm+1.;
            const double GoalX=Lifted?CrossX:(StillOutside?ApproachX:Center.x);
            const T::Vec2 Goal{GoalX,TopCenter+8.};
            const T::Vec2 Error=Goal-Center;const double Dist=std::hypot(Error.x,Error.z);
            if(Dist>0.)Delta=Error*(std::min(Dist,std::min({420.,12.*Dist,std::sqrt(2.*981.*Dist)})/60.)/Dist);
        }else if(Position>=P.windows[2].begin&&Position<P.length){
            // CP146: approach the exact certified landing with a bounded
            // deceleration envelope. CP144's raw BackFloor skew reached
            // the floor with too much downward momentum; never drive
            // through the floor to meet an authored clip deadline.
            const T::Vec2 Error=Bind.landing-Center;
            const double Height=std::max(0.,-Error.z);
            const double Speed=std::min({240.,6.*Height,std::sqrt(2.*700.*Height)});
            Delta.x=std::clamp(Error.x*8./60.,-4.,4.);
            Delta.z=Error.z<0.?-Speed/60.:std::min(Error.z,2.);
        }else if(Position<P.length){
            FTransform Raw(Facing,FVector(Center.x,0,Center.z));
            if(!T::vault11::step(P,Targets,float(Position),float(out.position),Raw)||FMath::Abs(Raw.GetLocation().Y)>1.e-5||
               !Raw.GetRotation().Equals(Facing,1.e-4))return {};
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
            if(!Aok&&!Bok)return {};
            if(Aok&&Bok&&std::hypot(Front.delta.x-Back.delta.x,Front.delta.z-Back.delta.z)>1.e-6)return {};
            Delta=Aok?Front.delta:Back.delta;Status=Clear(Delta);
        }
        if(Status!=T::Availability::Valid||!clearInventory(Center,Center+Delta,V))return {};
    return out;
}
template<unsigned Type=11,class ClearInventory>
inline T::ActionStep Continue11(const T::ActionState& Old,const T::vault11::Profile& P,
    const Binding11& Bind,const Pose& Physical,const ContactView& Contact,Key Floor,
    const T::View& V,const T::Provider& Provider,const T::ClearanceGeometry& Geometry,
    const T::CapsuleProfile& Cap,ClearInventory&& clearInventory){
    constexpr uint8_t All=T::bit(T::Role::Front)|T::bit(T::Role::Back)|T::bit(T::Role::Landing);
    const auto& Def=Old.definition;const auto& Ticket=Old.ticket.plan;const int Side=Bind.side;
    static_assert(Type==11||Type==6);
    if(!IsInGameThread()||!P.asset.IsValid()||P.windows.Num()!=3||Def.asset!=Type||
       (Type==6&&(P.asset->GetPathName()!=T::vault11::AssetPath6||Side*(Bind.front.x-Bind.back.x)!=20.))||
       (Side!=-1&&Side!=1)||Def.id!=2*Type+uint64_t(Side>0)||Def.length!=P.length||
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
    const auto Proposal=Propose11<Type>(P,Bind,Targets,Facing,Center,Old.clip.position,V,Geometry,Cap,clearInventory);
    auto Next=Old.clip;Next.simTick=V.tick;
    if(Proposal)Next.position=Proposal->position;
    auto PhaseNow=Old.ticket.phase;
    if(PhaseNow==T::Phase::Approach&&Next.position>=P.windows[0].end)PhaseNow=T::Phase::Attached;
    else if(PhaseNow==T::Phase::Attached&&Next.position>=P.windows[1].end)PhaseNow=T::Phase::Transfer;
    else if(PhaseNow==T::Phase::Transfer&&Next.position>=Next.length)PhaseNow=T::Phase::Recovery;
    const bool Finish=Old.ticket.phase==T::Phase::Recovery&&Old.clip.position>=Old.clip.length&&
        Contact.support==Floor&&Contact.nz>=.9f&&std::abs(Contact.point.z-FloorZ)<2.&&
        std::abs(Center.x-Bind.landing.x)<5.&&std::abs(Center.z-Bind.landing.z)<3.&&std::hypot(Physical.v.x,Physical.v.z)<20.;
    if(Finish){
        if(!clearInventory(Center,Bind.landing,V)||
           T::sweepCapsulePath(V,Cap,{{Center,0},{Bind.landing,0}},Geometry,1).evidence.status!=T::Availability::Valid)return {};
        Next.phase=T::ClipPhase::Finished;
    }
    return T::advanceAction(Old,V,PhaseNow,Finish,Next,Provider,[&](const T::ClipSample& A,const T::ClipSample& B,const T::Decision& D,T::Vec2& Velocity){
        if(D.resolved!=All)return false;
        for(unsigned i=0;i<3;++i)if(!AnchorMatches(i,D.anchors[i]))return false;
        if(!Proposal||A.position!=Old.clip.position||B.position!=Proposal->position)return false;
        Velocity=Proposal->delta*60.;return true;
    });
}
// Pre-ACK frozen geometric witness only: use the same proposals and exact
// per-segment terrain/inventory checks, not a future physics prediction.
// Source contact and exact start must be independently captured by owner.
// Every actual interval still requires fresh inventory/geometry and native
// contact; this query cannot publish a plan, ACK or an action state.
template<unsigned Type=11,class ClearInventory>
inline bool RootWitness11(const T::vault11::Profile& P,const Binding11& Bind,
    const Pose& Source,const ContactView& Contact,Key SourceSupport,double InitialPosition,
    const T::View& V,const T::ClearanceGeometry& Geometry,const T::CapsuleProfile& Cap,
    ClearInventory&& clearInventory,unsigned& intervals,unsigned& holds){
    static_assert(Type==11||Type==6);
    intervals=holds=0;
    const int Side=Bind.side;
    if(!IsInGameThread()||!V.coherent||!V.receipt||!P.asset.IsValid()||P.windows.Num()!=3||
       (Side!=-1&&Side!=1)||!terrain::j3::vault11StartPosition(InitialPosition)||
       InitialPosition>=P.windows[0].begin||!Cap.valid()||Cap.revision!=V.profile||
       !SourceSupport.id||SourceSupport.epoch!=V.scope.domainEpoch||Contact.support!=SourceSupport||
       !std::isfinite(Source.angle)||std::abs(Source.angle)>1.e-5||Contact.nz<.9f||
       !std::isfinite(Contact.point.z)||!std::isfinite(Source.v.x)||!std::isfinite(Source.v.z)||
       std::hypot(Source.v.x,Source.v.z)>1.)return false;
    const double FloorZ=Bind.landing.z-Cap.halfHeightCm-2.*Cap.contactToleranceCm;
    const double Reach=Side*(Source.p.x-Bind.front.x);
    if(!Bind.front.finite()||!Bind.back.finite()||!Bind.landing.finite()||
       std::abs(Contact.point.z-FloorZ)>.05||std::abs(Source.p.z-FloorZ-Cap.halfHeightCm)>.05||
       Bind.front.z-FloorZ!=90.||Bind.front.z!=Bind.back.z||
       Side*(Bind.front.x-Bind.back.x)!=(Type==6?20.:50.)||Reach<49.99||Reach>75.01)return false;
    double Travel=0.;
    if(!(Type==6?T::vault11::terminalTravel6(P,Side,Travel):T::vault11::terminalTravel(P,Side,Travel))||
       std::abs(Bind.landing.x-(Bind.back.x-Side*Travel))>1.e-5)return false;
    const auto Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
    T::vault11::Targets Targets;
    if(!T::vault11::targets(P,{Bind.front.x,0,Bind.front.z},{Bind.back.x,0,Bind.back.z},FloorZ,Side,Targets))return false;
    T::Vec2 Center{Source.p.x,Source.p.z};double Position=InitialPosition;
    if(!Center.finite()||!clearInventory(Center,Center,V)||
       T::sweepCapsulePath(V,Cap,{{Center,0},{Center,0}},Geometry,1).evidence.status!=T::Availability::Valid)return false;
    for(;intervals<240;++intervals){
        const auto Error=std::hypot(Center.x-Bind.landing.x,Center.z-Bind.landing.z);
        if(Position==P.length&&Error<.1)
            return clearInventory(Center,Bind.landing,V)&&
                T::sweepCapsulePath(V,Cap,{{Center,0},{Bind.landing,0}},Geometry,1).evidence.status==T::Availability::Valid;
        const auto next=Propose11<Type>(P,Bind,Targets,Facing,Center,Position,V,Geometry,Cap,clearInventory);
        if(!next)return false;
        if(next->gate&&++holds>120)return false;
        const auto New=Center+next->delta;
        if(next->position==Position&&std::hypot(next->delta.x,next->delta.z)<1.e-6)return false;
        Center=New;Position=next->position;
    }
    return false;
}
} // namespace d32::vaultmotor
