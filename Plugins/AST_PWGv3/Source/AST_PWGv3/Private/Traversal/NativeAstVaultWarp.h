#pragma once
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "AnimNotifyState_MotionWarping.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/MemStack.h"
#include "MotionWarpingComponent.h"
#include "RootMotionModifier_SkewWarp.h"
#include "UObject/UnrealType.h"
#include "UObject/Package.h"
#include "IO/IoHash.h"
#include "WorldField/Field.h"
#include "Traversal/NativeAstAirSelection.h"
#include <optional>

// CP117: read-only actual Hurdle11 profile and deterministic raw root
// evaluator. No action owner, no live pose write, no new Mover layer.
// Scope deliberately only the original stand Rfoot montage (three
// nonoverlapping windows, state Vault->Ground). Other variants fail closed.
namespace pwg::traversal::vault11 {
inline constexpr TCHAR AssetPath[]=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_stand_F_V2_Rfoot.AM_M_Neutral_Traversal_Hurdle_1_0_stand_F_V2_Rfoot");
inline constexpr TCHAR AssetPath6[]=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_stand_F_V2_Lfoot.AM_M_Neutral_Traversal_Hurdle_1_0_stand_F_V2_Lfoot");
struct Window {
    float begin=0,end=0;
    FName target;
    FTransform rootRelative=FTransform::Identity;
    bool rotation=false;
    FQuat additional=FQuat::Identity;
    double rotationMultiplier=1.;
};
struct Profile {
    TWeakObjectPtr<UAnimMontage> asset;
    TWeakObjectPtr<USkeletalMesh> meshAsset;
    FTransform visual=FTransform::Identity;
    TArray<Window> windows;
    double length=0,backDistance=0,floorDistance=0;
};
inline bool rigid(const FTransform& t){
    return !t.ContainsNaN()&&t.GetRotation().IsNormalized()&&t.GetScale3D().Equals(FVector::OneVector,1.e-5);
}
// Same montage-slot/segment/time extraction as original
// UAnimationWarpingLibrary::GetCurveValueFromAnimation, with an explicit
// single-slot guard and no fabricated zero when the curve is missing.
inline bool distanceCurve(UAnimMontage* m,float time,double& value){
    value=0.;
    if(!IsValid(m)||m->SlotAnimTracks.Num()!=1||!FMath::IsFinite(time))return false;
    const auto* segment=m->SlotAnimTracks[0].AnimTrack.GetSegmentAtTime(time);
    const FName name(TEXT("Distance_From_Ledge"));
    if(!segment||!segment->GetAnimReference()||!segment->GetAnimReference()->HasCurveData(name))return false;
    const float t=FMath::Clamp(segment->ConvertTrackPosToAnimPos(time),segment->AnimStartTime,segment->AnimEndTime);
    value=segment->GetAnimReference()->EvaluateCurveData(name,FAnimExtractContext(double(t)));
    return FMath::IsFinite(value);
}
// Exact authored three-window extraction. Callers must pin the original asset path.
// Type13's overlapping BackLedge/BackFloor is only admitted by the explicit
// physical-proof template. The live catalogue and all other assets retain
// the original strictly non-overlapping gate.
inline constexpr TCHAR AssetPath13[]=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_walk_F_V2_Rfoot.AM_M_Neutral_Traversal_Hurdle_1_0_walk_F_V2_Rfoot");
template<bool Walk13Proof=false>
inline bool captureThreeWindow(UAnimMontage* m,USkeletalMeshComponent* mesh,Profile& out,const TCHAR* expectedPath){
    out={};
    if constexpr(Walk13Proof){if(FString(expectedPath)!=AssetPath13)return false;}
    if(!IsInGameThread()||!IsValid(m)||m->GetPathName()!=expectedPath||
       !IsValid(mesh)||!mesh->GetSkeletalMeshAsset()||m->SlotAnimTracks.Num()!=1||
       m->CompositeSections.Num()!=1||m->RateScale!=1.)return false;
    Profile p;p.asset=m;p.meshAsset=mesh->GetSkeletalMeshAsset();p.length=m->GetPlayLength();
    p.visual=FTransform(mesh->GetRelativeRotation().Quaternion(),mesh->GetRelativeLocation());
    if(!rigid(p.visual)||!FMath::IsFinite(p.length)||p.length<=0)return false;
    TArray<FMotionWarpingWindowData> windows;
    UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(m,windows);
    if(windows.Num()!=3)return false;
    windows.Sort([](const auto& a,const auto& b){return a.StartTime<b.StartTime;});
    const FName names[]{TEXT("FrontLedge"),TEXT("BackLedge"),TEXT("BackFloor")};
    FMemMark mark(FMemStack::Get());
    for(int32 i=0;i<3;++i){
        const auto& w=windows[i];
        const auto* mod=w.AnimNotify?Cast<URootMotionModifier_SkewWarp>(w.AnimNotify->RootMotionModifier):nullptr;
        const auto* clamp=mod?FindFProperty<FFloatProperty>(mod->GetClass(),TEXT("MaxSpeedClampRatio")):nullptr;
        if(!mod||mod->GetClass()!=URootMotionModifier_SkewWarp::StaticClass()||
           mod->WarpTargetName!=names[i]||!mod->bWarpTranslation||mod->bWarpRotation!=(i==0)||
           !mod->bWarpToFeetLocation||mod->bIgnoreZAxis||mod->bSubtractRemainingRootMotion||
           !clamp||clamp->GetPropertyValue_InContainer(mod)!=0||
           !(w.StartTime>=0&&w.EndTime>w.StartTime&&w.EndTime<=p.length)||
           (i>0&&w.StartTime<windows[i-1].EndTime&&!(Walk13Proof&&i==2&&
                w.StartTime>windows[i-1].StartTime&&w.EndTime>windows[i-1].EndTime)))return false;
        Window spec;spec.begin=w.StartTime;spec.end=w.EndTime;spec.target=names[i];spec.rotation=i==0;
        if(i==0){
            if(mod->WarpPointAnimProvider!=EWarpPointAnimProvider::Bone||mod->WarpPointAnimBoneName!=TEXT("attach")||
               mod->RotationType!=EMotionWarpRotationType::Default||mod->RotationMethod!=EMotionWarpRotationMethod::Slerp||
               !FMath::IsFinite(mod->WarpRotationTimeMultiplier)||mod->WarpRotationTimeMultiplier<=0||
               mod->AdditionalRotationOffset.ContainsNaN())return false;
            spec.additional=mod->AdditionalRotationOffset.Quaternion();spec.rotationMultiplier=mod->WarpRotationTimeMultiplier;
            auto* asset=mesh->GetSkeletalMeshAsset();const auto& skeleton=asset->GetRefSkeleton();
            const int32 index=skeleton.FindBoneIndex(TEXT("attach"));if(index<=0)return false;
            TArray<FBoneIndexType> indices{0,FBoneIndexType(index)};
            skeleton.EnsureParentsExistAndSort(indices);
            if(indices.Num()!=2||indices[1]!=index)return false;
            FBoneContainer bones(indices,UE::Anim::FCurveFilterSettings(UE::Anim::ECurveFilterMode::DisallowAll),*asset);
            FCSPose<FCompactPose> pose;
            UMotionWarpingUtilities::ExtractComponentSpacePose(m,bones,w.EndTime,false,pose);
            const FTransform inv(p.visual.GetRotation().Inverse());
            spec.rootRelative=(inv*pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(0))).GetRelativeTransform(
                inv*pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(1)));
            if(!rigid(spec.rootRelative)||!spec.additional.IsNormalized())return false;
        }else if(mod->WarpPointAnimProvider!=EWarpPointAnimProvider::None)return false;
        const auto total=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(m,w.StartTime,w.EndTime);
        if(!rigid(total)||total.GetTranslation().IsNearlyZero(2.e-4))return false;
        p.windows.Add(spec);
    }
    if constexpr(Walk13Proof){if(!(p.windows[2].begin<p.windows[1].end))return false;}
    if(!distanceCurve(m,p.windows[1].end,p.backDistance)||!distanceCurve(m,p.windows[2].end,p.floorDistance)||
       !FMath::IsFinite(p.floorDistance-p.backDistance))return false;
    out=MoveTemp(p);return true;
}
inline bool capture(UAnimMontage* m,USkeletalMeshComponent* mesh,Profile& out){return captureThreeWindow(m,mesh,out,AssetPath);}
inline bool capture6(UAnimMontage* m,USkeletalMeshComponent* mesh,Profile& out){return captureThreeWindow(m,mesh,out,AssetPath6);}
// Raw audit only; neither moving variant is a trusted motor definition yet.
// Walk V2 left foot is only exercised by the development proof below; no live catalogue registration.
inline constexpr TCHAR AssetPath12[]=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_walk_F_V2_Lfoot.AM_M_Neutral_Traversal_Hurdle_1_0_walk_F_V2_Lfoot");
inline constexpr TCHAR AssetPath14[]=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_run_F_V2_Lfoot.AM_M_Neutral_Traversal_Hurdle_1_0_run_F_V2_Lfoot");
inline constexpr TCHAR AssetPath15[]=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_run_F_V2_Rfoot.AM_M_Neutral_Traversal_Hurdle_1_0_run_F_V2_Rfoot");
inline bool captureRunAudit(UAnimMontage* m,USkeletalMeshComponent* mesh,Profile& out,unsigned type){
    if(type!=14&&type!=15){out={};return false;}
    return captureThreeWindow(m,mesh,out,type==14?AssetPath14:AssetPath15);
}
inline double landingTravel(const Profile& p){return FMath::Abs(p.floorDistance-p.backDistance);}
// CP127: independently captured editor asset/mesh content revision and
// full three-window profile. This is a trusted local definition, not an
// identity inferred from a wire packet. No new catalogue registration.
inline const TCHAR* legacyHurdlePath(unsigned type);
// The two-window assets carry the original front-to-floor curve, but no
// BackLedge window. PWG adapts it to the measured 20 cm wall instead of
// importing a previous action's mutable curve. This is a separate policy.
inline bool thinDirectTravel(const Profile& p,unsigned type,double width,double& out){
    out=0.;const auto* path=legacyHurdlePath(type);
    if(!IsInGameThread()||(type!=7&&type!=9&&type!=10)||!path||!p.asset.IsValid()||p.asset->GetPathName()!=path||
       p.windows.Num()!=2||p.windows[0].target!=TEXT("FrontLedge")||p.windows[1].target!=TEXT("BackFloor")||
       !p.windows[1].rootRelative.Equals(FTransform::Identity,1.e-8)||width!=20.)return false;
    double floor=0.;if(!distanceCurve(p.asset.Get(),p.windows[1].end,floor)||floor!=p.floorDistance)return false;
    const double travel=floor-width;
    if(!FMath::IsFinite(travel)||travel<=42.||travel>300.)return false;
    out=travel;return true;
}
inline constexpr TCHAR AssetPath8[]=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_walk_F_Rfoot.AM_M_Neutral_Traversal_Hurdle_1_0_walk_F_Rfoot");
template<unsigned Type=11>
inline bool buildDefinition(const FNativeAstAirCandidate& candidate,const Profile& p,int side,
    double radius,double half,double mass,ActionDefinition& out){
    static_assert(Type==11||Type==6||Type==7||Type==8||Type==9||Type==10||Type==14||Type==15||Type==12||Type==13);
    constexpr bool ThinDirect=Type==7||Type==9||Type==10;
    out={};
#if !WITH_EDITOR
    return false;
#else
    auto* m=p.asset.Get();auto* mesh=p.meshAsset.Get();
    if(!IsInGameThread()||!IsValid(m)||!IsValid(mesh)||candidate.Montage.Get()!=m||
       m->GetPathName()!=(ThinDirect?legacyHurdlePath(Type):Type==14?AssetPath14:Type==15?AssetPath15:Type==12?AssetPath12:Type==13?AssetPath13:Type==8?AssetPath8:Type==6?AssetPath6:AssetPath)||candidate.ParkourType!=Type||candidate.InState!=1||candidate.OutState!=0||
       (side!=-1&&side!=1)||radius!=30.||half!=86.||mass!=80.||
       !rigid(p.visual)||p.windows.Num()!=(ThinDirect?2:3)||p.length!=m->GetPlayLength()||m->RateScale!=1.)return false;
    if constexpr(ThinDirect){double travel=0.;if(!thinDirectTravel(p,Type,20.,travel))return false;}
    if constexpr(Type==8){if(!p.windows[1].rootRelative.Equals(FTransform::Identity,1.e-8)||!p.windows[2].rootRelative.Equals(FTransform::Identity,1.e-8))return false;}
    uint64 assetRevision=14695981039346656037ULL;
    auto hashText=[&](const FString& s){
        FTCHARToUTF8 utf8(*s);pwg::field::hashWord(assetRevision,uint64(utf8.Length()));
        for(int32 i=0;i<utf8.Length();++i){assetRevision^=uint8(utf8.Get()[i]);assetRevision*=1099511628211ULL;}
    };
    auto hashAsset=[&](const UObject* a){
        if(!IsValid(a)||a->GetPackage()->GetSavedHash()==FIoHash::Zero)return false;
        hashText(a->GetPathName());hashText(LexToString(a->GetPackage()->GetSavedHash()));return true;
    };
    if(!hashAsset(m)||!hashAsset(m->GetSkeleton())||!hashAsset(mesh)||m->SlotAnimTracks.Num()!=1)return false;
    for(const auto& segment:m->SlotAnimTracks[0].AnimTrack.AnimSegments)if(!hashAsset(segment.GetAnimReference()))return false;
    ActionDefinition def;def.id=2*Type+uint64(side>0);def.asset=Type;def.assetRevision=assetRevision;
    uint64 revision=14695981039346656037ULL;
    // Motion policy is part of the trusted definition identity. Old peers must not
    // accept a new retimed trajectory under the former revision.
    for(auto n:{uint64(Type==10?641:Type==9?640:Type==7?637:Type==8?634:Type==13?630:Type==12?617:Type==14||Type==15?183:Type==6?167:146),assetRevision,def.id})pwg::field::hashWord(revision,n);
    auto hashNumber=[&](double v){
        if(!FMath::IsFinite(v)||FMath::Abs(v)>100000.)return false;
        pwg::field::hashWord(revision,uint64(FMath::RoundToInt64(v*1000000.)));return true;
    };
    auto hashQuat=[&](FQuat q){
        if(!q.IsNormalized())return false;
        if(q.W<0.)q=FQuat(-q.X,-q.Y,-q.Z,-q.W);
        return hashNumber(q.X)&&hashNumber(q.Y)&&hashNumber(q.Z)&&hashNumber(q.W);
    };
    auto hashTransform=[&](const FTransform& t){
        const auto v=t.GetLocation();
        return rigid(t)&&hashNumber(v.X)&&hashNumber(v.Y)&&hashNumber(v.Z)&&hashQuat(t.GetRotation());
    };
    if(!hashNumber(radius)||!hashNumber(half)||!hashNumber(mass)||!hashNumber(p.length))return false;
    if constexpr(ThinDirect){double travel=0.;if(!thinDirectTravel(p,Type,20.,travel)||!hashNumber(travel))return false;}
    else if(!hashNumber(p.backDistance))return false;
    if(!hashNumber(p.floorDistance)||!hashTransform(p.visual))return false;
    const FName names[]{TEXT("FrontLedge"),TEXT("BackLedge"),TEXT("BackFloor")};
    for(int32 i=0;i<p.windows.Num();++i){
        const auto& w=p.windows[i];
        if(w.target!=names[ThinDirect&&i==1?2:i]||w.rotation!=(i==0)||!(w.end>w.begin&&w.end<=p.length)||
           (i>0&&w.begin<p.windows[i-1].end&&!(Type==13&&i==2&&
                w.begin>p.windows[i-1].begin&&w.end>p.windows[i-1].end))||
           !hashNumber(w.begin)||!hashNumber(w.end)||!hashNumber(w.rotationMultiplier)||
           !hashTransform(w.rootRelative)||!hashQuat(w.additional))return false;
        pwg::field::hashWord(revision,uint64(w.rotation));
    }
    if constexpr(Type==13){if(!(p.windows[2].begin<p.windows[1].end))return false;}
    def.revision=revision;def.profile=revision;def.length=p.length;
    def.velocitySpace=RootVelocitySpace::World;
    def.modes.fill(DriveMode::Supported);def.supportRoles.fill(Role::Landing);
    def.limits.fill({600.,mass*981.*3.,20.,12.});
    if(!def.valid())return false;out=def;return true;
#endif
}

struct Targets {FTransform feet[3];};
inline bool targets(const Profile& p,const FVector& front,const FVector& back,double floorZ,int side,Targets& out){
    out={};
    if(!IsInGameThread()||!p.asset.IsValid()||p.windows.Num()!=3||front.ContainsNaN()||back.ContainsNaN()||
       (side!=-1&&side!=1)||FMath::Abs(front.Y-back.Y)>1.e-5||front.Z!=back.Z||
       (front.X-back.X)*side<=0||(front.X-back.X)*side>60.||!FMath::IsFinite(floorZ)||floorZ>=back.Z)return false;
    const double dist=landingTravel(p);
    if(!FMath::IsFinite(dist)||dist<=0||dist>300.)return false;
    // Original SetWarpTargets: front + .5 Z, inward facing; BackLedge
    // exact hit, zero rotation; BackFloor XY = BackLedge + back normal *
    // abs(animated front->back - animated front->floor), Z from floor trace.
    const FQuat facing=FRotationMatrix::MakeFromX(FVector(-side,0,0)).ToQuat();
    out.feet[0]=p.windows[0].rootRelative*FTransform(facing,front+FVector(0,0,.5));
    out.feet[1]=FTransform(back);
    out.feet[2]=FTransform(FVector(back.X-side*dist,back.Y,floorZ));
    return rigid(out.feet[0])&&rigid(out.feet[1])&&rigid(out.feet[2]);
}
// Raw native window math. No planar projection or velocity cap here:
// first measure authored motion and collisions, then choose explicit
// adaptation if required. Actor is passed by value; no side effects.
template<bool LegacyHurdle=false,bool VaultToBracedProof=false>
inline bool stepWindows(const Profile& p,const Targets& t,float from,float to,FTransform& actor){
    static_assert(!VaultToBracedProof||LegacyHurdle);
    auto* m=p.asset.Get();
    if(!IsInGameThread()||!IsValid(m)||(LegacyHurdle?(p.windows.Num()<2||p.windows.Num()>3):p.windows.Num()!=3)||p.length!=m->GetPlayLength()||
       !FMath::IsFinite(from)||!FMath::IsFinite(to)||from<0||to<from||to>p.length||!rigid(actor))return false;
    // This evaluator does not model concurrent modifiers. The Type13
    // physical proof may use the exact non-overlapping tail only; refuse
    // any requested interval that actually intersects its overlap.
    if constexpr(LegacyHurdle){
        for(int32 i=1;i<p.windows.Num();++i)if(p.windows[i].begin<p.windows[i-1].end)return false;
    }else if(p.windows[2].begin<p.windows[1].end&&from<p.windows[1].end&&to>p.windows[2].begin)return false;
    FTransform current=actor;
    auto advance=[&](float f,float end,int32 index){
        if(f==end)return true;
        const auto mesh=p.visual*current;
        auto delta=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(m,f,end);
        const auto inspect=[&](const FTransform& T,const TCHAR* Stage){
            const bool Good=rigid(T);
            if constexpr(VaultToBracedProof){
                if(!Good)UE_LOG(LogTemp,Display,TEXT("VAULT5_RIGID_DENY stage=%s f=%.9f end=%.9f index=%d qnorm=%.17g scale=%.17g,%.17g,%.17g nan=%d"),Stage,f,end,index,T.GetRotation().SizeSquared(),T.GetScale3D().X,T.GetScale3D().Y,T.GetScale3D().Z,int32(T.ContainsNaN()));
            }
            return Good;
        };
        if(!inspect(delta,TEXT("raw_delta")))return false;
        if(index>=0){
            const auto& w=p.windows[index];
            const auto total=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(m,f,w.end);
            if(!inspect(total,TEXT("raw_total"))||!inspect(t.feet[index],TEXT("target")))return false;
            if(!delta.GetTranslation().IsNearlyZero(2.e-4)){
                if(total.GetTranslation().IsNearlyZero(2.e-4))return false;
                delta.SetTranslation(URootMotionModifier_SkewWarp::WarpTranslation(FTransform::Identity,
                    delta.GetTranslation(),total.GetTranslation(),mesh.InverseTransformPositionNoScale(t.feet[index].GetLocation())));
            }
            if(w.rotation){
                const auto target=mesh.GetRotation().Inverse()*(w.additional*t.feet[index].GetRotation()*p.visual.GetRotation());
                const double alpha=FMath::Clamp(double(end-f)/((w.end-f)*w.rotationMultiplier),0.,1.);
                const auto remaining=total.GetRotation();
                delta.SetRotation((FQuat::Slerp(remaining,target,alpha)*remaining.Inverse()*delta.GetRotation()).GetNormalized());
            }
        }
        if(!inspect(delta,TEXT("warped_delta")))return false;
        if constexpr(VaultToBracedProof){
            // All source transforms have passed rigid() above. Normalize each
            // intermediate composition rather than accumulating tolerated error.
            // Keep the relative translation/rotation composition and unit scale.
            auto relative=current.GetRelativeTransform(mesh);
            auto moved=delta*mesh;
            if(relative.ContainsNaN()||moved.ContainsNaN()||
               !relative.GetScale3D().Equals(FVector::OneVector,1.e-5)||
               !moved.GetScale3D().Equals(FVector::OneVector,1.e-5)||
               relative.GetRotation().SizeSquared()<.98||relative.GetRotation().SizeSquared()>1.02||
               moved.GetRotation().SizeSquared()<.98||moved.GetRotation().SizeSquared()>1.02)return false;
            relative.NormalizeRotation();moved.NormalizeRotation();
            current=relative*moved;
            current.NormalizeRotation();
        }else current=current.GetRelativeTransform(mesh)*(delta*mesh);
        return inspect(current,TEXT("composed"));
    };
    float pos=from;
    for(int32 i=0;i<p.windows.Num()&&pos<to;++i){
        const auto& w=p.windows[i];if(pos>=w.end)continue;
        if(pos<w.begin){
            const float end=FMath::Min(to,w.begin);
            if(!advance(pos,end,-1))return false;pos=end;
        }
        if(pos<to&&pos<w.end){
            const float end=FMath::Min(to,w.end);
            if(!advance(pos,end,i))return false;pos=end;
        }
    }
    if(pos<to&&!advance(pos,to,-1))return false;
    actor=current;return true;
}
inline bool step(const Profile& p,const Targets& t,float from,float to,FTransform& actor){return stepWindows(p,t,from,to,actor);}
// Derive the terminal X from the actual tail of the captured montage,
// not a diagnostic constant or the initial 55 cm floor trace.
inline bool terminalTravelForWidth(const Profile& p,int side,double width,double& out){
    out=0.;
    Targets t;
    if(!targets(p,{0,0,90},{-side*width,0,90},0.,side,t))return false;
    const auto facing=FRotationMatrix::MakeFromX(FVector(-side,0,0)).ToQuat();
    FTransform tail(facing,t.feet[2].GetLocation()-facing.RotateVector(p.visual.GetLocation()));
    if(!step(p,t,p.windows[2].end,float(p.length),tail)||
       !tail.GetRotation().Equals(facing,1.e-4)||FMath::Abs(tail.GetLocation().Y)>1.e-5)return false;
    const double dist=-side*tail.GetLocation().X-width;
    if(!FMath::IsFinite(dist)||dist<=landingTravel(p)||dist>300.)return false;
    out=dist;return true;
}
inline bool terminalTravel(const Profile& p,int side,double& out){return terminalTravelForWidth(p,side,50.,out);}
inline bool terminalTravel6(const Profile& p,int side,double& out){
    return p.asset.IsValid()&&p.asset->GetPathName()==AssetPath6&&terminalTravelForWidth(p,side,20.,out);
}

 // CP633: the original thin hurdle family is not the V2 three-window
 // contract. Keep its missing BackLedge curve explicit and separate from
 // all admitted live definitions. No synthetic third modifier.
inline const TCHAR* legacyHurdlePath(unsigned type){
    switch(type){
    case 7:return TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_walk_F_Lfoot.AM_M_Neutral_Traversal_Hurdle_1_0_walk_F_Lfoot");
    case 8:return AssetPath8;
    case 9:return TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_run_F_Lfoot.AM_M_Neutral_Traversal_Hurdle_1_0_run_F_Lfoot");
    case 10:return TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_run_F_Rfoot.AM_M_Neutral_Traversal_Hurdle_1_0_run_F_Rfoot");
    default:return nullptr;
    }
}
struct LegacyHurdleProfile {
    unsigned type=0;
    Profile warp;
    std::optional<double> backCurve;
};
inline bool captureLegacyHurdle(UAnimMontage* m,USkeletalMeshComponent* mesh,unsigned type,
        LegacyHurdleProfile& out,const TCHAR** why=nullptr){
    out={};auto deny=[&](const TCHAR* w){if(why)*why=w;return false;};
    const auto* path=legacyHurdlePath(type);
    if(!IsInGameThread()||!path||!IsValid(m)||m->GetPathName()!=path||
       !IsValid(mesh)||!mesh->GetSkeletalMeshAsset()||m->SlotAnimTracks.Num()!=1||
       m->CompositeSections.Num()!=1||m->RateScale!=1.)return deny(TEXT("identity"));
    LegacyHurdleProfile result;result.type=type;auto& p=result.warp;
    p.asset=m;p.meshAsset=mesh->GetSkeletalMeshAsset();p.length=m->GetPlayLength();
    p.visual=FTransform(mesh->GetRelativeRotation().Quaternion(),mesh->GetRelativeLocation());
    if(!rigid(p.visual)||!FMath::IsFinite(p.length)||p.length<=0)return deny(TEXT("basis"));
    TArray<FMotionWarpingWindowData> windows;
    UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(m,windows);
    const int32 count=type==8?3:2;
    if(windows.Num()!=count)return deny(TEXT("count"));
    windows.Sort([](const auto& a,const auto& b){return a.StartTime<b.StartTime;});
    FMemMark mark(FMemStack::Get());
    for(int32 i=0;i<count;++i){
        const auto& w=windows[i];const bool front=i==0,landing=i==count-1;
        const FName name=front?FName(TEXT("FrontLedge")):landing?FName(TEXT("BackFloor")):FName(TEXT("BackLedge"));
        const auto* mod=w.AnimNotify?Cast<URootMotionModifier_SkewWarp>(w.AnimNotify->RootMotionModifier):nullptr;
        const auto* clamp=mod?FindFProperty<FFloatProperty>(mod->GetClass(),TEXT("MaxSpeedClampRatio")):nullptr;
        if(!mod||mod->GetClass()!=URootMotionModifier_SkewWarp::StaticClass()||
           mod->WarpTargetName!=name||!mod->bWarpTranslation||mod->bWarpRotation!=front||
           !mod->bWarpToFeetLocation||mod->bIgnoreZAxis||mod->bSubtractRemainingRootMotion||
           !clamp||clamp->GetPropertyValue_InContainer(mod)!=0||
           !(w.StartTime>=0&&w.EndTime>w.StartTime&&w.EndTime<=p.length)||
           (i>0&&w.StartTime<windows[i-1].EndTime))return deny(TEXT("modifier"));
        Window spec;spec.begin=w.StartTime;spec.end=w.EndTime;spec.target=name;spec.rotation=front;
        if(front&&(mod->RotationType!=EMotionWarpRotationType::Default||mod->RotationMethod!=EMotionWarpRotationMethod::Slerp||
           !FMath::IsFinite(mod->WarpRotationTimeMultiplier)||mod->WarpRotationTimeMultiplier<=0||
           mod->AdditionalRotationOffset.ContainsNaN()))return deny(TEXT("rotation"));
        if(front){spec.additional=mod->AdditionalRotationOffset.Quaternion();spec.rotationMultiplier=mod->WarpRotationTimeMultiplier;}
        if(mod->WarpPointAnimProvider==EWarpPointAnimProvider::Bone){
            if(!(front&&mod->WarpPointAnimBoneName==TEXT("attach"))&&
               !(landing&&type<=8&&mod->WarpPointAnimBoneName==TEXT("interaction")))return deny(TEXT("bone"));
            auto* asset=mesh->GetSkeletalMeshAsset();const auto& skeleton=asset->GetRefSkeleton();
            const int32 index=skeleton.FindBoneIndex(mod->WarpPointAnimBoneName);if(index<=0)return deny(TEXT("bone_index"));
            TArray<FBoneIndexType> indices{0,FBoneIndexType(index)};skeleton.EnsureParentsExistAndSort(indices);
            // Match the native limited-bone extractor (root, direct child).
            // Do not substitute an unrelated compact bone if the asset changes.
            if(indices.Num()!=2||indices[1]!=index)return deny(TEXT("bone_parent"));
            FBoneContainer bones(indices,UE::Anim::FCurveFilterSettings(UE::Anim::ECurveFilterMode::DisallowAll),*asset);
            FCSPose<FCompactPose> pose;
            UMotionWarpingUtilities::ExtractComponentSpacePose(m,bones,w.EndTime,false,pose);
            const FTransform inv(p.visual.GetRotation().Inverse());
            spec.rootRelative=(inv*pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(0))).GetRelativeTransform(
                inv*pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(1)));
        }else if(front||mod->WarpPointAnimProvider!=EWarpPointAnimProvider::None)return deny(TEXT("provider"));
        if(!rigid(spec.rootRelative)||!spec.additional.IsNormalized())return deny(TEXT("offset"));
        const auto total=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(m,w.StartTime,w.EndTime);
        if(!rigid(total)||total.GetTranslation().IsNearlyZero(2.e-4))return deny(TEXT("root"));
        p.windows.Add(spec);
    }
    if(type==8){
        double back=0.;if(!distanceCurve(m,p.windows[1].end,back))return deny(TEXT("back_curve"));
        result.backCurve=back;p.backDistance=back;
    }
    if(!distanceCurve(m,p.windows.Last().end,p.floorDistance))return deny(TEXT("floor_curve"));
    out=MoveTemp(result);if(why)*why=TEXT("pass");return true;
}
// Original SetWarpTargets updates AnimatedDistanceFromFrontLedgeToBackLedge
// only if a real BackLedge window exists. Missing state is not zero. An
// explicit previous value is allowed here solely for diagnostic comparisons;
// it is not an authoritative PWG offer or a new gameplay history dependency.
inline bool legacyHurdleTargets(const LegacyHurdleProfile& legacy,const FVector& front,const FVector& back,
        double floorZ,int side,std::optional<double> previousBackCurve,Targets& out){
    out={};const auto& p=legacy.warp;const auto* path=legacyHurdlePath(legacy.type);
    if(!IsInGameThread()||!path||!p.asset.IsValid()||p.asset->GetPathName()!=path||
       p.windows.Num()!=(legacy.type==8?3:2)||bool(legacy.backCurve)!=(legacy.type==8)||
       (side!=-1&&side!=1)||front.ContainsNaN()||back.ContainsNaN()||
       front.Y!=back.Y||front.Z!=back.Z||side*(front.X-back.X)!=20.||
       !FMath::IsFinite(floorZ)||floorZ>=back.Z)return false;
    const auto curve=legacy.backCurve?legacy.backCurve:previousBackCurve;
    if(!curve||!FMath::IsFinite(*curve))return false;
    const auto travel=FMath::Abs(p.floorDistance-*curve);
    if(!FMath::IsFinite(travel)||travel<=0.||travel>300.)return false;
    const FQuat facing=FRotationMatrix::MakeFromX(FVector(-side,0,0)).ToQuat();
    out.feet[0]=p.windows[0].rootRelative*FTransform(facing,front+FVector(0,0,.5));
    if(legacy.type==8)out.feet[1]=FTransform(back);
    const int32 last=p.windows.Num()-1;
    // Original floor warp target has zero rotation. Apply the actual
    // interaction-bone offset without silently mirroring it.
    out.feet[last]=p.windows[last].rootRelative*FTransform(FVector(back.X-side*travel,back.Y,floorZ));
    return rigid(out.feet[0])&&rigid(out.feet[last]);
}
// Native thin policy uses only actual windows: feet[1] is the BackFloor
// target and feet[2] is unused. It never synthesizes a BackLedge modifier.
inline bool thinDirectTargets(const Profile& p,unsigned type,const FVector& front,const FVector& back,
        double floorZ,int side,Targets& out){
    out={};double travel=0.;
    if((side!=-1&&side!=1)||front.ContainsNaN()||back.ContainsNaN()||front.Y!=back.Y||front.Z!=back.Z||
       !FMath::IsFinite(floorZ)||floorZ>=back.Z||!thinDirectTravel(p,type,side*(front.X-back.X),travel))return false;
    const auto facing=FRotationMatrix::MakeFromX(FVector(-side,0,0)).ToQuat();
    out.feet[0]=p.windows[0].rootRelative*FTransform(facing,front+FVector(0,0,.5));
    out.feet[1]=p.windows[1].rootRelative*FTransform(FVector(back.X-side*travel,back.Y,floorZ));
    return rigid(out.feet[0])&&rigid(out.feet[1]);
}
inline bool stepLegacyHurdle(const LegacyHurdleProfile& p,const Targets& t,float from,float to,FTransform& actor){
    const auto* path=legacyHurdlePath(p.type);
    return path&&p.warp.asset.IsValid()&&p.warp.asset->GetPathName()==path&&
        p.warp.windows.Num()==(p.type==8?3:2)&&stepWindows<true>(p.warp,t,from,to,actor);
}
// CP643: independent VaultToBraced contract, not a grounded hurdle.
// The overlapping BackLedge modifier is authored with both operations
// disabled; retain its interval as evidence but do not apply a fake warp.
inline constexpr TCHAR AssetPath5[]=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/ToClimb/M_Neutral_Traversal_VaultToBraced_1_0_stand_F_Lfoot_Montage.M_Neutral_Traversal_VaultToBraced_1_0_stand_F_Lfoot_Montage");
struct VaultToBracedProfile {
    Profile active;
    Window inactiveBack;
};
inline bool captureVaultToBraced(UAnimMontage* m,USkeletalMeshComponent* mesh,VaultToBracedProfile& out,const TCHAR** why=nullptr){
    out={};auto deny=[&](const TCHAR* w){if(why)*why=w;return false;};
    if(!IsInGameThread()||!IsValid(m)||m->GetPathName()!=AssetPath5||
       !IsValid(mesh)||!mesh->GetSkeletalMeshAsset()||m->SlotAnimTracks.Num()!=1||
       m->CompositeSections.Num()!=1||m->RateScale!=1.)return deny(TEXT("identity"));
    VaultToBracedProfile result;auto& p=result.active;
    p.asset=m;p.meshAsset=mesh->GetSkeletalMeshAsset();p.length=m->GetPlayLength();
    p.visual=FTransform(mesh->GetRelativeRotation().Quaternion(),mesh->GetRelativeLocation());
    if(!rigid(p.visual)||!FMath::IsFinite(p.length)||p.length<=0)return deny(TEXT("basis"));
    TArray<FMotionWarpingWindowData> windows;
    UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(m,windows);
    if(windows.Num()!=3)return deny(TEXT("count"));
    windows.Sort([](const auto& a,const auto& b){return a.StartTime<b.StartTime;});
    const FName names[]{TEXT("FrontLedge"),TEXT("BackLedge"),TEXT("VaultLedge")};
    FMemMark mark(FMemStack::Get());
    for(int32 i=0;i<3;++i){
        const auto& w=windows[i];const auto* mod=w.AnimNotify?Cast<URootMotionModifier_SkewWarp>(w.AnimNotify->RootMotionModifier):nullptr;
        const auto* clamp=mod?FindFProperty<FFloatProperty>(mod->GetClass(),TEXT("MaxSpeedClampRatio")):nullptr;
        if(!mod||mod->GetClass()!=URootMotionModifier_SkewWarp::StaticClass()||
           mod->WarpTargetName!=names[i]||mod->bWarpTranslation!=(i!=1)||mod->bWarpRotation!=(i==0)||
           !mod->bWarpToFeetLocation||mod->bIgnoreZAxis||mod->bSubtractRemainingRootMotion||
           !clamp||clamp->GetPropertyValue_InContainer(mod)!=0||
           !(w.StartTime>=0&&w.EndTime>w.StartTime&&w.EndTime<=p.length))return deny(TEXT("modifier"));
        Window spec;spec.begin=w.StartTime;spec.end=w.EndTime;spec.target=names[i];spec.rotation=i==0;
        if(i==1){result.inactiveBack=spec;continue;}
        if(i==0){
            if(mod->RotationType!=EMotionWarpRotationType::Default||mod->RotationMethod!=EMotionWarpRotationMethod::Slerp||
               !FMath::IsFinite(mod->WarpRotationTimeMultiplier)||mod->WarpRotationTimeMultiplier<=0||
               mod->AdditionalRotationOffset.ContainsNaN())return deny(TEXT("rotation"));
            spec.additional=mod->AdditionalRotationOffset.Quaternion();spec.rotationMultiplier=mod->WarpRotationTimeMultiplier;
        }
        if(mod->WarpPointAnimProvider==EWarpPointAnimProvider::Bone){
            if(mod->WarpPointAnimBoneName!=TEXT("attach"))return deny(TEXT("bone"));
            auto* asset=mesh->GetSkeletalMeshAsset();const auto& skeleton=asset->GetRefSkeleton();
            const int32 index=skeleton.FindBoneIndex(TEXT("attach"));if(index<=0)return deny(TEXT("bone_index"));
            TArray<FBoneIndexType> indices{0,FBoneIndexType(index)};skeleton.EnsureParentsExistAndSort(indices);
            if(indices.Num()!=2||indices[1]!=index)return deny(TEXT("bone_parent"));
            FBoneContainer bones(indices,UE::Anim::FCurveFilterSettings(UE::Anim::ECurveFilterMode::DisallowAll),*asset);
            FCSPose<FCompactPose> pose;
            UMotionWarpingUtilities::ExtractComponentSpacePose(m,bones,w.EndTime,false,pose);
            const FTransform inv(p.visual.GetRotation().Inverse());
            spec.rootRelative=(inv*pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(0))).GetRelativeTransform(
                inv*pose.GetComponentSpaceTransform(FCompactPoseBoneIndex(1)));
        }else if(i==0||mod->WarpPointAnimProvider!=EWarpPointAnimProvider::None)return deny(TEXT("provider"));
        if(!rigid(spec.rootRelative)||!spec.additional.IsNormalized())return deny(TEXT("offset"));
        const auto total=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(m,w.StartTime,w.EndTime);
        if(!rigid(total)||total.GetTranslation().IsNearlyZero(2.e-4))return deny(TEXT("root"));
        p.windows.Add(spec);
    }
    if(p.windows.Num()!=2||p.windows[0].end>result.inactiveBack.begin||
       result.inactiveBack.begin>=p.windows[1].begin||result.inactiveBack.end<=p.windows[1].begin||
       result.inactiveBack.end>=p.windows[1].end)return deny(TEXT("overlap"));
    out=MoveTemp(result);if(why)*why=TEXT("pass");return true;
}
inline bool vaultToBracedTargets(const VaultToBracedProfile& profile,const FVector& front,const FVector& back,int side,Targets& out){
    out={};const auto& p=profile.active;
    if(!IsInGameThread()||!p.asset.IsValid()||p.asset->GetPathName()!=AssetPath5||p.windows.Num()!=2||
       p.windows[0].target!=TEXT("FrontLedge")||p.windows[1].target!=TEXT("VaultLedge")||
       profile.inactiveBack.target!=TEXT("BackLedge")||front.ContainsNaN()||back.ContainsNaN()||
       (side!=-1&&side!=1)||front.Y!=back.Y||front.Z!=back.Z||
       (side*(front.X-back.X)!=20.&&side*(front.X-back.X)!=50.&&side*(front.X-back.X)!=60.))return false;
    const auto facing=FRotationMatrix::MakeFromX(FVector(-side,0,0)).ToQuat();
    out.feet[0]=p.windows[0].rootRelative*FTransform(facing,front+FVector(0,0,.5));
    // Original SetWarpTargets graph: BackLedge + outward normal * 50, Z -160, zero rotation.
    out.feet[1]=p.windows[1].rootRelative*FTransform(back+FVector(-side*50.,0,-160.));
    return rigid(out.feet[0])&&rigid(out.feet[1]);
}
inline bool stepVaultToBraced(const VaultToBracedProfile& profile,const Targets& targets,float from,float to,FTransform& actor){
    const auto& p=profile.active;
    return p.asset.IsValid()&&p.asset->GetPathName()==AssetPath5&&p.windows.Num()==2&&
        profile.inactiveBack.target==TEXT("BackLedge")&&stepWindows<true,true>(p,targets,from,to,actor);
}
}
