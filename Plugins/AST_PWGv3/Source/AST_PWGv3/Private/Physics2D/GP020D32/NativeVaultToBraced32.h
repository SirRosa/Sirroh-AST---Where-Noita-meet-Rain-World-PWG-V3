#pragma once
#include "NativeVaultMotor32.h"

// CP645: canonical type5 definition and bounded native continuation.
// Front denotes the DESTINATION grip (opposite side of the obstacle).
// Support denotes the original approach ledge. No catalogue/RPC registration.
namespace d32::vaultbraced {
namespace T=pwg::traversal;
constexpr auto Front=T::bit(T::Role::Front),Source=T::bit(T::Role::Support);
constexpr std::array<uint8_t,T::PhaseCount> Required{uint8_t(Front|Source),Front,0,0};
constexpr std::array<uint8_t,T::PhaseCount> Grips{0,Front,0,0};
// DEC064: retain the original montage's authored/warped orientation,
// sampled on the same fixed clip clock as the terminal root proof.
struct FacingSample5 {float clip=0.f;FQuat rotation=FQuat::Identity;};
struct Definition5 {
    T::vault11::VaultToBracedProfile warp;
    T::ActionDefinition action;
    int side=0; // final outward side; original approach is -side
    std::array<TArray<FacingSample5>,2> facing;
};
inline std::optional<Definition5> Capture5(const T::FNativeAstAirCandidate& candidate,USkeletalMeshComponent* mesh,
    int side,double radius,double half,double mass){
#if !WITH_EDITOR
    return {};
#else
    Definition5 out;out.side=side;
    auto* m=candidate.Montage.Get();
    if(!IsInGameThread()||(side!=-1&&side!=1)||radius!=30.||half!=86.||mass!=80.||
       candidate.ParkourType!=5||candidate.InState!=4||candidate.OutState!=3||candidate.ClimbStyle!=1||
       !T::vault11::captureVaultToBraced(m,mesh,out.warp))return {};
    const auto& p=out.warp.active;
    // Measure the exact authored terminal center relative to the rear ledge,
    // with three independent legal widths and both exact supported starts.
    // Capture only when the observed nonzero sample reaches the same terminal
    // authored offset; never substitute zero for a real PoseSearch start.
    std::optional<T::Vec2> offset;
    for(double width:{20.,50.,60.})for(double initial:{0.,d32::terrain::j3::Vault5ObservedStart}){
        T::vault11::Targets targets;
        const FVector front(0,0,90),rear(side*width,0,90);
        if(!T::vault11::vaultToBracedTargets(out.warp,front,rear,-side,targets))return {};
        const auto facing=FRotationMatrix::MakeFromX(FVector(side,0,0)).ToQuat();
        if(initial>=p.windows[0].end||m->GetSectionIndexFromPosition(float(initial))!=0)return {};
        FTransform actor(facing,FVector(-side*50.,0,half));float from=float(initial);
        TArray<FacingSample5> curve;
        curve.Add({from,facing});
        for(unsigned n=1;from<float(p.length)&&n<=300;++n){
            const float to=FMath::Min(float(p.length),float(initial+double(n)/60.));
            if(to<=from||!T::vault11::stepVaultToBraced(out.warp,targets,from,to,actor))return {};from=to;
            const auto forward=actor.GetRotation().GetForwardVector();
            // Same upright native capsule policy as ordinary Mover output.
            if(forward.ContainsNaN()||FVector(forward.X,forward.Y,0).SizeSquared()<.01)return {};
            const auto upright=FRotationMatrix::MakeFromZX(FVector::UpVector,forward).ToQuat();
            if(!upright.IsNormalized())return {};
            curve.Add({from,upright});
        }
        const auto end=actor.GetLocation()-rear;
        if(from!=float(p.length)||!actor.GetRotation().GetForwardVector().Equals(FVector(-side,0,0),1.e-4)||
           !actor.GetRotation().GetUpVector().Equals(FVector::UpVector,1.e-4)||
           side*end.X<=radius||side*end.X>200.||end.Z>=0.||end.Z<-200.||std::abs(end.Y)>.5)return {};
        // Rotation targets are independent of width. Prove that for every
        // admitted geometry, rather than choosing an unverified curve.
        auto& stored=out.facing[initial==0.?0:1];
        if(stored.IsEmpty())stored=MoveTemp(curve);
        else{
            if(stored.Num()!=curve.Num())return {};
            for(int32 i=0;i<stored.Num();++i)
                if(stored[i].clip!=curve[i].clip||stored[i].rotation.AngularDistance(curve[i].rotation)>1.e-4)return {};
        }
        const T::Vec2 next{double(FMath::RoundToInt64(end.X*100.))*.01,double(FMath::RoundToInt64(end.Z*100.))*.01};
        if(offset&&!sameVec(*offset,next))return {};offset=next;
    }
    if(!offset)return {};
    uint64 assetRevision=14695981039346656037ULL;
    auto hashText=[&](const FString& s){
        FTCHARToUTF8 utf8(*s);pwg::field::hashWord(assetRevision,uint64(utf8.Length()));
        for(int32 i=0;i<utf8.Length();++i){assetRevision^=uint8(utf8.Get()[i]);assetRevision*=1099511628211ULL;}
    };
    auto hashAsset=[&](const UObject* a){
        if(!IsValid(a)||a->GetPackage()->GetSavedHash()==FIoHash::Zero)return false;
        hashText(a->GetPathName());hashText(LexToString(a->GetPackage()->GetSavedHash()));return true;
    };
    if(!hashAsset(m)||!hashAsset(m->GetSkeleton())||!hashAsset(p.meshAsset.Get())||m->SlotAnimTracks.Num()!=1)return {};
    for(const auto& segment:m->SlotAnimTracks[0].AnimTrack.AnimSegments)if(!hashAsset(segment.GetAnimReference()))return {};
    auto& a=out.action;a.id=10+uint64(side>0);a.asset=5;a.assetRevision=assetRevision;a.length=p.length;
    a.velocitySpace=T::RootVelocitySpace::World;
    a.modes={T::DriveMode::Supported,T::DriveMode::Grip,T::DriveMode::None,T::DriveMode::None};
    a.supportRoles[0]=T::Role::Support;a.supportRoles[1]=T::Role::Front;
    a.limits[0]={600.,mass*981.*3.,20.,12.};a.limits[1]=a.limits[0];a.gripOffsets[1]=*offset;
    uint64 revision=14695981039346656037ULL;
    for(auto n:{uint64(887),assetRevision,a.id})pwg::field::hashWord(revision,n);
    auto hashNumber=[&](double v){
        if(!std::isfinite(v)||std::abs(v)>100000.)return false;
        pwg::field::hashWord(revision,uint64(FMath::RoundToInt64(v*1000000.)));return true;
    };
    auto hashTransform=[&](const FTransform& t){
        if(!T::vault11::rigid(t))return false;
        const auto v=t.GetLocation();auto q=t.GetRotation();if(q.W<0.)q=FQuat(-q.X,-q.Y,-q.Z,-q.W);
        return hashNumber(v.X)&&hashNumber(v.Y)&&hashNumber(v.Z)&&hashNumber(q.X)&&hashNumber(q.Y)&&hashNumber(q.Z)&&hashNumber(q.W);
    };
    if(!hashNumber(radius)||!hashNumber(half)||!hashNumber(mass)||!hashNumber(p.length)||
       !hashNumber(offset->x)||!hashNumber(offset->z)||!hashNumber(d32::terrain::j3::Vault5ObservedStart)||!hashTransform(p.visual))return {};
    for(const auto& w:p.windows){
        if(!hashNumber(w.begin)||!hashNumber(w.end)||!hashNumber(w.rotationMultiplier)||
           !hashTransform(w.rootRelative)||!hashTransform(FTransform(w.additional)))return {};
        pwg::field::hashWord(revision,uint64(w.rotation));
    }
    if(!hashNumber(out.warp.inactiveBack.begin)||!hashNumber(out.warp.inactiveBack.end))return {};
    for(const auto& curve:out.facing){
        if(curve.Num()<2||!curve.Last().rotation.GetForwardVector().Equals(FVector(-side,0,0),1.e-4))return {};
        pwg::field::hashWord(revision,uint64(curve.Num()));
        for(const auto& sample:curve)if(!hashNumber(sample.clip)||!hashTransform(FTransform(sample.rotation)))return {};
    }
    a.revision=revision;a.profile=revision;if(!a.valid())return {};
    return out;
#endif
}
// Stateless absolute orientation; correction/replay and a stalled clip
// consume the same sample, never integrate a second rotation clock.
inline std::optional<FQuat> Facing5(const Definition5& d,const T::ActionState& s,
    const d32::terrain::j3::TerrainActionDependency& offer){
    const auto& a=d.action;const auto& p=s.ticket.plan;
    if(!s.ticket.active||s.suspended||s.definition.asset!=5||s.definition.id!=a.id||
       s.definition.revision!=a.revision||s.definition.profile!=a.profile||s.definition.assetRevision!=a.assetRevision||
       !d32::terrain::j3::vault5DependencyShape(offer)||offer.scope!=p.scope||offer.sequence!=p.sequence||
       offer.start!=p.startTick||offer.expires!=p.expiresTick||offer.profile!=p.profile||offer.definition!=a.id||
       offer.definitionRevision!=a.revision||offer.assetRevision!=a.assetRevision||s.clip.section!=1||s.clip.rate!=1.)return {};
    const auto& curve=d.facing[offer.initial->position==0.?0:1];
    const double position=s.clip.position;
    if(curve.Num()<2||!std::isfinite(position)||position<double(curve[0].clip)-1.e-6||position>double(curve.Last().clip)+1.e-6)return {};
    if(position<=curve[0].clip)return curve[0].rotation;
    for(int32 i=1;i<curve.Num();++i)if(position<=curve[i].clip){
        const auto& lo=curve[i-1];const auto& hi=curve[i];
        return FQuat::Slerp(lo.rotation,hi.rotation,FMath::Clamp((position-lo.clip)/(hi.clip-lo.clip),0.,1.)).GetNormalized();
    }
    return curve.Last().rotation;
}
struct Binding5 {T::Vec2 source,rear;};
inline bool geometry5(const Definition5& d,const Binding5& b,const T::CapsuleProfile& cap){
    const auto& a=d.action;
    if(!IsInGameThread()||!d.warp.active.asset.IsValid()||d.warp.active.asset->GetPathName()!=T::vault11::AssetPath5||
       d.warp.active.windows.Num()!=2||(d.side!=-1&&d.side!=1)||!a.valid()||a.asset!=5||a.id!=10+uint64(d.side>0)||
       !cap.valid()||cap.radiusCm!=30.||cap.halfHeightCm!=86.||cap.revision!=a.profile||
       !b.source.finite()||!b.rear.finite()||b.source.z!=b.rear.z)return false;
    const auto width=d.side*(b.rear.x-b.source.x);
    return width==20.||width==50.||width==60.;
}
template<class ClearInventory>
inline T::ActionStep Continue5(const Definition5& d,const Binding5& b,const T::ActionState& old,const Pose& pose,
    const T::View& v,const T::Provider& provider,const T::ClearanceGeometry& geometry,const T::CapsuleProfile& cap,
    ClearInventory&& inventory){
    const auto& a=d.action;const auto& p=old.ticket.plan;
    if(!geometry5(d,b,cap)||!old.ticket.active||old.suspended||
       p.scope!=v.scope||p.profile!=v.profile||p.profile!=a.profile||p.predecessor||
       p.required!=Required||p.grips!=Grips||p.targets[1].valid()||p.targets[2].valid()||
       p.targets[0].source!=T::Source::Terrain||p.targets[3].source!=T::Source::Terrain||
       p.targets[0].bundle!=p.targets[3].bundle||sameRef(p.targets[0],p.targets[3])||
       old.definition.asset!=5||old.definition.revision!=a.revision||old.definition.id!=a.id||
       old.clip.rate!=1.||old.clip.section!=1||unsigned(old.ticket.phase)>unsigned(T::Phase::Attached))return {};
    auto canonical=old;canonical.definition=a;if(!sameAction(canonical,old))return {};
    const T::Vec2 center{pose.p.x,pose.p.z},goal=b.rear+a.gripOffsets[1];
    if(!center.finite()||!std::isfinite(pose.v.x)||!std::isfinite(pose.v.z)||!inventory(center,center,v))return {};
    auto sample=old.clip;sample.simTick=v.tick;
    // Resolve only the current phase's dependencies. On coherent removal,
    // let ActionRuntime publish its normal abort (never reuse old anchors).
    for(auto role:{T::Role::Front,T::Role::Support}){
        if(role==T::Role::Support&&old.ticket.phase==T::Phase::Attached)continue;
        const auto e=provider.resolve(p.targets[unsigned(role)],v);
        if(e.status!=T::Availability::Valid||!T::sameView(e.tick,e.receipt,v))
            return T::advanceAction(old,v,old.ticket.phase,false,sample,provider,
                [](const T::ClipSample&,const T::ClipSample&,const T::Decision&,T::Vec2&){return false;});
        const auto expected=role==T::Role::Front?b.rear:b.source;
        if(!e.anchor.valid()||!sameVec(expected,{e.anchor.x,e.anchor.z})||e.anchor.nx!=0.||e.anchor.nz!=1.||
           e.anchor.vx!=0.||e.anchor.vz!=0.)return {};
    }
    const auto& w=d.warp.active;const double pos=sample.position,top=b.source.z+cap.halfHeightCm+8.;
    const bool across=std::abs(center.x-goal.x)<3.,lifted=center.z>=b.source.z+cap.halfHeightCm+3.;
    const bool descend=pos>=w.windows[1].begin;
    const T::Vec2 target=descend?goal:T::Vec2{lifted?goal.x:center.x,top};
    const auto error=target-center;const double dist=std::hypot(error.x,error.z);
    const double speed=std::min({descend?240.:420.,(descend?8.:12.)*dist,std::sqrt(2.*981.*dist)});
    T::Vec2 velocity=dist>1.e-6?error*(speed/dist):T::Vec2{};
    sample.position=std::min(w.length,pos+1./60.);
    if(!descend){sample.position=std::min(sample.position,double(w.windows[1].begin));
        if(sample.position>=w.windows[1].begin&&(!across||!lifted))sample.position=pos;}
    const bool grip=old.ticket.phase==T::Phase::Attached||(pos>=w.length&&std::hypot(center.x-goal.x,center.z-goal.z)<3.&&
        std::hypot(pose.v.x,pose.v.z)<20.);
    if(grip)velocity={};
    const auto next=center+velocity*(1./60.);
    if(!inventory(center,next,v)||T::sweepCapsulePath(v,cap,{{center,0},{next,0}},geometry,1).evidence.status!=T::Availability::Valid)return {};
    return T::advanceAction(old,v,grip?T::Phase::Attached:T::Phase::Approach,false,sample,provider,
        [&](const T::ClipSample&,const T::ClipSample&,const T::Decision& decision,T::Vec2& out){
            if(decision.resolved!=(grip?Front:uint8_t(Front|Source)))return false;out=velocity;return true;});
}
} // namespace d32::vaultbraced
