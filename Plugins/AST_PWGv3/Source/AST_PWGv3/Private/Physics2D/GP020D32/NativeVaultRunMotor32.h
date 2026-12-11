#pragma once
#include "NativeVaultMotor32.h"

// CP184: isolated policy from CP183's actual native moving action.
// No live registration, RPC, clock, body writes or stationary policy changes.
namespace d32::vaultmotor {
struct RunTailGrid {
    T::vault11::Targets targets;
    FQuat facing;
    double begin=0.,step=0.,endX=0.,exitV=0.;
};
inline bool RunTailX(const T::vault11::Profile& p,const RunTailGrid& g,double pos,double& x){
    const int32 last=p.windows.Num()-1;if(last!=1&&last!=2)return false;
    FTransform a(g.facing,g.targets.feet[last].GetLocation()-g.facing.RotateVector(p.visual.GetLocation()));
    if(pos<g.begin||!(last==1?T::vault11::stepWindows<true>(p,g.targets,float(g.begin),float(pos),a):T::vault11::step(p,g.targets,float(g.begin),float(pos),a)))return false;
    x=a.GetLocation().X;return std::isfinite(x);
}
template<bool Walk12Proof=false,bool Walk13Proof=false,bool Walk8Proof=false,bool Walk7Proof=false,unsigned ThinRunProof=0>
inline std::optional<RunTailGrid> CaptureRunTail(const T::vault11::Profile& p,const Binding11& b,double floorZ){
    static_assert(ThinRunProof==0||ThinRunProof==9||ThinRunProof==10);
    static_assert(int(Walk12Proof)+int(Walk13Proof)+int(Walk8Proof)+int(Walk7Proof)+int(ThinRunProof!=0)<=1);
    constexpr bool ThinDirect=Walk7Proof||ThinRunProof!=0;
    constexpr unsigned ThinType=Walk7Proof?7:ThinRunProof;
    if(!IsInGameThread()||!p.asset.IsValid()||p.windows.Num()!=(ThinDirect?2:3)||(b.side!=-1&&b.side!=1)||
       (ThinDirect?p.asset->GetPathName()!=T::vault11::legacyHurdlePath(ThinType):Walk8Proof?p.asset->GetPathName()!=T::vault11::AssetPath8:Walk13Proof?p.asset->GetPathName()!=T::vault11::AssetPath13:Walk12Proof?p.asset->GetPathName()!=T::vault11::AssetPath12:
        (p.asset->GetPathName()!=T::vault11::AssetPath14&&p.asset->GetPathName()!=T::vault11::AssetPath15))||
       b.side*(b.front.x-b.back.x)!=((ThinDirect||Walk8Proof)?20.:50.)||b.front.z!=b.back.z||b.front.z-floorZ!=90.)return {};
    RunTailGrid g;g.facing=FRotationMatrix::MakeFromX(FVector(-b.side,0,0)).ToQuat();
    if(!(ThinDirect?T::vault11::thinDirectTargets(p,ThinType,{b.front.x,0,b.front.z},{b.back.x,0,b.back.z},floorZ,b.side,g.targets):
        T::vault11::targets(p,{b.front.x,0,b.front.z},{b.back.x,0,b.back.z},floorZ,b.side,g.targets)))return {};
    const int32 last=p.windows.Num()-1;
    // Type10's authored tail exceeds the native 600 cm/s cap (CP641 R2).
    // Use a fixed 120-tick grid, preserving the exact authored path and terminal pose.
    // CaptureRun certifies each interval at catalogue capture; no per-tick scan.
    g.begin=p.windows[last].end;const double frames=ThinRunProof==10?120.:std::ceil((p.length-g.begin)*60.);
    if(!std::isfinite(frames)||frames<1.||frames>(Walk13Proof?200.:(Walk12Proof||Walk8Proof||Walk7Proof)?180.:120.))return {};
    g.step=(p.length-g.begin)/frames;
    double prev=0.;
    if(!RunTailX(p,g,p.length,g.endX)||!RunTailX(p,g,p.length-g.step,prev))return {};
    g.exitV=(g.endX-prev)*60.;
    if(!std::isfinite(g.exitV)||b.side*g.exitV>=0.||std::abs(g.exitV)>600.||
       std::abs(g.targets.feet[last].GetLocation().X-b.landing.x)>1.e-5)return {};
    return g;
}
template<bool Walk12Proof=false,bool Walk13Proof=false,bool Walk8Proof=false,bool Walk7Proof=false,unsigned ThinRunProof=0,class ClearInventory>
inline T::ActionStep ContinueRunAudit(const T::ActionState& old,const T::vault11::Profile& p,const Binding11& b,
    const RunTailGrid& grid,double speed,const Pose& pose,const ContactView& ground,Key floor,
    const T::View& v,const T::Provider& provider,const T::ClearanceGeometry& geometry,
    const T::CapsuleProfile& cap,ClearInventory&& clearInventory,bool earlyWalk12=false){
    static_assert(ThinRunProof==0||ThinRunProof==9||ThinRunProof==10);
    static_assert(int(Walk12Proof)+int(Walk13Proof)+int(Walk8Proof)+int(Walk7Proof)+int(ThinRunProof!=0)<=1);
    constexpr bool ThinDirect=Walk7Proof||ThinRunProof!=0;
    constexpr unsigned ThinType=Walk7Proof?7:ThinRunProof;
    constexpr uint8_t All=T::bit(T::Role::Front)|T::bit(T::Role::Back)|T::bit(T::Role::Landing);
    const auto& def=old.definition;const auto& ticket=old.ticket.plan;const int side=b.side;
    if(!IsInGameThread()||!p.asset.IsValid()||p.windows.Num()!=(ThinDirect?2:3)||(side!=-1&&side!=1)||
       (ThinDirect?def.asset!=ThinType:Walk8Proof?def.asset!=8:Walk13Proof?def.asset!=13:Walk12Proof?def.asset!=12:(def.asset!=14&&def.asset!=15))||def.id!=2*def.asset+uint64_t(side>0)||
       p.asset->GetPathName()!=(ThinDirect?T::vault11::legacyHurdlePath(ThinType):Walk8Proof?T::vault11::AssetPath8:Walk13Proof?T::vault11::AssetPath13:Walk12Proof?T::vault11::AssetPath12:def.asset==14?T::vault11::AssetPath14:T::vault11::AssetPath15)||
       def.length!=p.length||old.clip.rate!=1.||ticket.predecessor||!cap.valid()||cap.revision!=v.profile||
       !b.front.finite()||!b.back.finite()||!b.landing.finite()||!floor.id||floor.epoch!=v.scope.domainEpoch||
       !(ticket.scope==v.scope)||ticket.profile!=v.profile||((Walk12Proof||Walk13Proof||Walk8Proof||Walk7Proof)?speed!=165.:(speed!=150.&&speed!=300.&&speed!=375.)))return {};
    // The owner resolves the exact immutable offer/asset/initial clip and
    // its measured gait before passing speed here. Both actual run assets
    // now have observed 375 gait; the current clip advances every tick.
    const int32 last=p.windows.Num()-1;
    const double floorZ=b.landing.z-cap.halfHeightCm-2.*cap.contactToleranceCm;
    for(unsigned i=0;i<T::PhaseCount;++i)
        if(ticket.required[i]!=All||ticket.grips[i]||def.modes[i]!=T::DriveMode::Supported||
           def.supportRoles[i]!=T::Role::Landing||def.limits[i].maxSpeedCmS!=600.)return {};
    for(unsigned i=0;i<3;++i){
        if(ticket.targets[i].source!=T::Source::Terrain)return {};
        const auto e=provider.resolve(ticket.targets[i],v);
        const auto expected=i==0?b.front:i==1?b.back:T::Vec2{b.landing.x,floorZ};
        if(e.status!=T::Availability::Valid||!T::sameView(e.tick,e.receipt,v)||!e.anchor.valid()||
           std::abs(e.anchor.x-expected.x)>1.e-5||std::abs(e.anchor.z-expected.z)>1.e-5||
           e.anchor.nx!=0.||e.anchor.nz!=1.||e.anchor.vx!=0.||e.anchor.vz!=0.)return {};
    }
    const T::Vec2 center{pose.p.x,pose.p.z};
    if(!center.finite()||!std::isfinite(pose.v.x)||!std::isfinite(pose.v.z)||!clearInventory(center,center,v))return {};
    auto next=old.clip;next.simTick=v.tick;const double pos=next.position;
    auto ph=old.ticket.phase;T::Vec2 delta{};bool finish=false;
    const bool across=side*(center.x-b.back.x)<=-(cap.radiusCm+5.);
    const bool grounded=ground.support==floor&&ground.nz>=.9f&&std::abs(center.z-b.landing.z)<3.;
    if(pos<p.windows[last].begin){
        const bool approach=side*(center.x-b.front.x)>110.&&center.z<floorZ+90.&&pos<p.windows[0].begin-.18;
        if(approach){delta={-side*speed/60.,0.};next.position=std::min(double(p.windows[last].begin),pos+1./60.);}
        else{
            const bool lifted=center.z>=b.front.z+cap.halfHeightCm+3.;
            const double goalX=lifted?b.back.x-side*(cap.radiusCm+12.):b.front.x+side*40.;
            const T::Vec2 error=T::Vec2{goalX,b.front.z+cap.halfHeightCm+8.}-center;const double dist=std::hypot(error.x,error.z);
            if(dist>0.)delta=error*(std::min(dist,std::min({(Walk13Proof||ThinDirect)?510.:420.,((Walk13Proof||ThinDirect)?15.:12.)*dist,std::sqrt(2.*((Walk13Proof||ThinDirect)?1250.:981.)*dist)})/60.)/dist);
            // Type12 may resume the authored unit clock after physical lift clearance.
            // Crossing still cannot enter landing until the capsule is actually across.
            const bool clearLiftClock=Walk12Proof&&earlyWalk12&&lifted;
            next.position=std::min(double(p.windows[last].begin),pos+((across||clearLiftClock)?1.:(ThinRunProof?.50:(Walk13Proof||Walk7Proof)?.92:(Walk12Proof||Walk8Proof)?.74:.5))/60.);
            if(next.position>=p.windows[last].begin&&!across)next.position=pos;
        }
    }else if(pos<grid.begin){
        const T::Vec2 error=b.landing-center;const double height=std::max(0.,-error.z);
        const double down=std::min({(Walk13Proof||ThinDirect)?360.:240.,((Walk13Proof||ThinDirect)?12.:6.)*height,std::sqrt(2.*((Walk13Proof||ThinDirect)?1250.:700.)*height)});
        delta={std::clamp(error.x*8./60.,-4.,4.),error.z<0.?-down/60.:std::min(error.z,2.)};
        next.position=std::min(grid.begin,pos+(ThinRunProof?.20:Walk7Proof?.4:Walk13Proof?.5:(Walk12Proof||Walk8Proof)?.34:.2)/60.);
        if(next.position>=grid.begin&&(!grounded||std::abs(error.x)>=5.))next.position=pos;
    }else if(pos<p.length){
        if(!grounded)return {};
        next.position=std::min(p.length,pos+grid.step);
        if(p.length-next.position<1.e-8)next.position=p.length;
        double a=0.,c=0.;if(!RunTailX(p,grid,pos,a)||!RunTailX(p,grid,next.position,c))return {};
        const double vx=std::clamp((c-a)*60.+std::clamp(8.*(a-center.x),-100.,100.),-600.,600.);
        delta={vx/60.,0.};
    }else{
        finish=grounded&&std::abs(center.x-grid.endX)<5.&&std::abs(pose.v.x-grid.exitV)<20.;
        if(!finish)return {};next.phase=T::ClipPhase::Finished;
    }
    if(ph==T::Phase::Approach&&next.position>=p.windows[0].end)ph=T::Phase::Attached;
    else if(ph==T::Phase::Attached&&next.position>=(ThinDirect?p.windows[last].begin:p.windows[1].end))ph=T::Phase::Transfer;
    else if(ph==T::Phase::Transfer&&next.position>=grid.begin)ph=T::Phase::Recovery;
    if(!finish&&(!clearInventory(center,center+delta,v)||
       T::sweepCapsulePath(v,cap,{{center,0},{center+delta,0}},geometry,1).evidence.status!=T::Availability::Valid))return {};
    return T::advanceAction(old,v,ph,finish,next,provider,[&](const T::ClipSample&,const T::ClipSample&,const T::Decision& decision,T::Vec2& velocity){
        if(decision.resolved!=All)return false;velocity=delta*60.;return true;});
}
} // namespace d32::vaultmotor
