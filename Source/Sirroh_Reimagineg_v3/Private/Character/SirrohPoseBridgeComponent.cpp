#include "Character/SirrohPoseBridgeComponent.h"
#include "Items/SirrohCarryProps.h"
#include "Combat/CombatVitalityComponent.h"
#include "Combat/CombatTrainingNPC.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Locomotion/PWGStepPoseSolver.h"
#include "Locomotion/PWGStepPoseContinuity.h"
#include "Locomotion/PWGStepLegBinding.h"
#include "Locomotion/PWGStepFloorTarget.h"
#include "Locomotion/PWGStepPhaseSync.h"
#include "Components/CapsuleComponent.h"
#include "Physics2D/PWGv3ContinuousStepPresentation.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimTypes.h"




#include "Combat/DirectionalCombatComponent.h"
#include "Placeholder/PlaceholderHandsComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/UnrealType.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Engine/EngineTypes.h"
#include "CollisionQueryParams.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    int32 StepVisualPlayer(const AActor* Owner)
    {
        const auto* Pawn=Cast<APawn>(Owner);
        const auto* PS=Pawn?Pawn->GetPlayerState():nullptr;
        return PS?PS->GetPlayerId():INDEX_NONE;
    }
    // The authored inventory backpack is a separate rendered component, not a
    // bone of the poseable mesh. Match its startup presentation without touching
    // inventory, attachment transforms, collision or an originally hidden pack.
    void SetStartupBackpackPending(AActor* Owner,USceneComponent* Source,USceneComponent* Visual,bool bPending)
    {
        if(!Owner)return;
        static const FName HiddenByGate(TEXT("PWGv3.StartupBackpackHidden"));
        for(UActorComponent* Component:Owner->GetComponents())
        {
            if(!Component||!Component->ComponentHasTag(TEXT("InventorySystem")))continue;
            const auto* Property=FindFProperty<FObjectPropertyBase>(Component->GetClass(),TEXT("Backpack"));
            auto* Pack=Property?Cast<USkeletalMeshComponent>(Property->GetObjectPropertyValue_InContainer(Component)):nullptr;
            if(!IsValid(Pack))continue;
            const bool bAttached=(Source&&Pack->GetAttachParent()==Source)||(Visual&&Pack->GetAttachParent()==Visual);
            if(bPending&&bAttached)
            {
                if(Pack->IsVisible())
                {
                    const bool bOwned=Pack->ComponentHasTag(HiddenByGate);
                    Pack->ComponentTags.AddUnique(HiddenByGate);
                    Pack->SetVisibility(false,false);
                    if(!bOwned)UE_LOG(LogTemp,Display,TEXT("GP050_STARTUP_BACKPACK_HIDDEN player=%d render=%llu"),StepVisualPlayer(Owner),GFrameCounter);
                }
            }
            else if(Pack->ComponentTags.Remove(HiddenByGate)>0)
            {
                Pack->SetVisibility(true,false);
                UE_LOG(LogTemp,Display,TEXT("GP050_STARTUP_BACKPACK_READY player=%d render=%llu"),StepVisualPlayer(Owner),GFrameCounter);
            }
        }
    }
    bool NormalizePoseTransform(FTransform& Transform)
    {
        const double Norm=Transform.GetRotation().SizeSquared();
        if (Transform.ContainsNaN() || !FMath::IsFinite(Norm) || Norm<=UE_SMALL_NUMBER) return false;
        Transform.NormalizeRotation();
        return Transform.IsRotationNormalized();
    }

    bool AcceptPose(const TMap<FName,FTransform>& Input,TMap<FName,FTransform>& Output,
        bool& bReported,const UObject* Owner,const TCHAR* Layer)
    {
        TMap<FName,FTransform> Normalized=Input;
        for (auto& Bone:Normalized)
        {
            if (NormalizePoseTransform(Bone.Value)) continue;
            if (!bReported)
                UE_LOG(LogTemp,Error,TEXT("PoseBridge %s rejected %s pose: invalid transform on bone %s (rotation norm squared %.9g)."),
                    *GetNameSafe(Owner),Layer,*Bone.Key.ToString(),Bone.Value.GetRotation().SizeSquared());
            bReported=true;
            return false; // Keep the last accepted layer; never publish a partial skeleton.
        }
        bReported=false;
        Output=MoveTemp(Normalized);
        return true;
    }
}




USirrohPoseBridgeComponent::USirrohPoseBridgeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}




USirrohPoseBridgeComponent* USirrohPoseBridgeComponent::FindOrCreate(AActor* Owner)
{
    if (!Owner)
    {
        return nullptr;
    }




    if (USirrohPoseBridgeComponent* Existing = Owner->FindComponentByClass<USirrohPoseBridgeComponent>())
    {
        Existing->InitializeFromOwner();
        return Existing;
    }




    USirrohPoseBridgeComponent* Bridge = NewObject<USirrohPoseBridgeComponent>(Owner, TEXT("SirrohPoseBridge"));
    if (!Bridge)
    {
        return nullptr;
    }




    Owner->AddInstanceComponent(Bridge);
    Bridge->RegisterComponent();
    Bridge->InitializeFromOwner();
    return Bridge;
}




void USirrohPoseBridgeComponent::BeginPlay()
{
    Super::BeginPlay();
    InitializeFromOwner();
    ResetStepPresentation();
}




void USirrohPoseBridgeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    HandPose.Reset();
    CombatPose.Reset();




    // Runtime visibility changes do not alter the Blueprint defaults, but restoring the source
    // also keeps hot-reload / component re-registration predictable while PIE is shutting down.
    if (SourceMesh)
    {
#if UE_BUILD_DEVELOPMENT
        if(bStepOwnsPostDisable)SourceMesh->SetDisablePostProcessBlueprint(false);
        bStepOwnsPostDisable=false;
        StepPostProcessReadback.Reset();
#endif
        SourceMesh->SetHiddenInGame(false, false);
        SourceMesh->SetVisibility(true, false);
    }




    if(bStartupContourWaitLogged)SetStartupBackpackPending(GetOwner(),SourceMesh,VisualMesh,false);
    Super::EndPlay(EndPlayReason);
}




void USirrohPoseBridgeComponent::InitializeFromOwner()
{
    if (!GetOwner())
    {
        return;
    }




    if (!SourceMesh)
    {
        SourceMesh = GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
        if (SourceMesh)
        {
            AddTickPrerequisiteComponent(SourceMesh);
            // The source may be hidden because the poseable mesh is what we render, but it must
            // still evaluate the AnimBP so locomotion remains the base pose every frame.
            SourceMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        }
    }




    if (UPlaceholderHandsComponent* Hands = GetOwner()->FindComponentByClass<UPlaceholderHandsComponent>())
    {
        AddTickPrerequisiteComponent(Hands);
    }
    if (UDirectionalCombatComponent* Combat = GetOwner()->FindComponentByClass<UDirectionalCombatComponent>())
    {
        AddTickPrerequisiteComponent(Combat);
    }




    EnsureVisualMesh();
}




void USirrohPoseBridgeComponent::EnsureVisualMesh()
{
    if ((GetOwner() && GetOwner()->GetNetMode() == NM_DedicatedServer) || !bCreateRuntime3DVisual || !SourceMesh || !SourceMesh->GetSkeletalMeshAsset())
    {
        return;
    }




    if (!VisualMesh)
    {
        VisualMesh = NewObject<UPoseableMeshComponent>(GetOwner(), TEXT("Sirroh3DVisualMesh"));
        if (!VisualMesh)
        {
            return;
        }




        GetOwner()->AddInstanceComponent(VisualMesh);




        if (USceneComponent* Parent = SourceMesh->GetAttachParent())
        {
            VisualMesh->SetupAttachment(Parent, SourceMesh->GetAttachSocketName());
            VisualMesh->SetRelativeTransform(SourceMesh->GetRelativeTransform());
        }
        else
        {
            // A root skeletal mesh cannot be attached beside itself. Attaching to it with identity
            // keeps the same component/world transform and does not participate in bone hierarchy.
            VisualMesh->SetupAttachment(SourceMesh);
            VisualMesh->SetRelativeTransform(FTransform::Identity);
        }




        VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        VisualMesh->SetGenerateOverlapEvents(false);
        VisualMesh->RegisterComponent();
    }




    if (VisualMesh->GetSkinnedAsset() != SourceMesh->GetSkeletalMeshAsset())
    {
        ResetStepPresentation();
        CachedSkeletalMesh = SourceMesh->GetSkeletalMeshAsset();
        VisualMesh->SetSkinnedAssetAndUpdate(CachedSkeletalMesh, true);
    }




    SyncMaterials();




    const bool bShow=StartupContourCanShow();
    VisualMesh->SetHiddenInGame(!bShow, false);
    VisualMesh->SetVisibility(bShow, false);
    if(bStartupContourWaitLogged&&!bStartupContourPresented)
        SetStartupBackpackPending(GetOwner(),SourceMesh,VisualMesh,!bShow);




    if (bHideAnimatedSourceMesh)
    {
        SourceMesh->SetHiddenInGame(true, false);
        SourceMesh->SetVisibility(false, false);
    }
}




bool USirrohPoseBridgeComponent::StartupContourCanShow()
{
    if(bStartupContourPresented||!bHideAnimatedSourceMesh)return true;
    const auto* Pawn=Cast<APawn>(GetOwner());
    if(!Pawn)return true;
    const auto State=PWGv3ContinuousStep::ContourStartupState(*Pawn);
    if(State==EPWGv3ContourStartup::NotRequired)return true;
    if(!bStartupContourWaitLogged)
    {
        bStartupContourWaitLogged=true;
        UE_LOG(LogTemp,Display,TEXT("GP050_STARTUP_VISUAL_PENDING player=%d role=%d render=%llu"),StepVisualPlayer(Pawn),int32(Pawn->GetLocalRole()),GFrameCounter);
    }
    if(State==EPWGv3ContourStartup::Waiting)bStartupContourObserved=false;
    else if(!bStartupContourObserved&&SourceMesh)
    {
        bStartupContourObserved=true;
        StartupContourBoneFrame=SourceMesh->GetCurrentBoneTransformFrame();
    }
    return false;
}

void USirrohPoseBridgeComponent::UpdateStartupContourPresentation()
{
    if(bStartupContourPresented||!bStartupContourObserved||!SourceMesh||!VisualMesh||bReportedInvalidVisualPose)return;
    const auto* Pawn=Cast<APawn>(GetOwner());
    if(!Pawn||PWGv3ContinuousStep::ContourStartupState(*Pawn)!=EPWGv3ContourStartup::Ready)return;
    const uint32 Frame=SourceMesh->GetCurrentBoneTransformFrame();
    // Ensure the authored animation actually evaluated AFTER local contour readiness.
    if(Frame==StartupContourBoneFrame||Frame!=uint32(GFrameCounter)||SourceMesh->IsRunningParallelEvaluation()||!SourceMesh->GetAnimInstance())return;
    bStartupContourPresented=true;
    VisualMesh->SetHiddenInGame(false,false);VisualMesh->SetVisibility(true,false);
    SetStartupBackpackPending(GetOwner(),SourceMesh,VisualMesh,false);
    UE_LOG(LogTemp,Display,TEXT("GP050_STARTUP_VISUAL_READY player=%d role=%d render=%llu previous_bone=%u bone=%u"),StepVisualPlayer(Pawn),int32(Pawn->GetLocalRole()),GFrameCounter,StartupContourBoneFrame,Frame);
}

void USirrohPoseBridgeComponent::SyncMaterials()
{
    if (!bMirrorMaterials || !SourceMesh || !VisualMesh)
    {
        return;
    }




    const int32 NumMaterials = SourceMesh->GetNumMaterials();
    for (int32 Index = 0; Index < NumMaterials; ++Index)
    {
        if (VisualMesh->GetMaterial(Index) != SourceMesh->GetMaterial(Index))
        {
            VisualMesh->SetMaterial(Index, SourceMesh->GetMaterial(Index));
        }
    }
}




void USirrohPoseBridgeComponent::PublishHandPose(const TMap<FName, FTransform>& InPose)
{
    AcceptPose(InPose,HandPose,bReportedInvalidHandPose,GetOwner(),TEXT("hand"));
}




void USirrohPoseBridgeComponent::ClearHandPose()
{
    HandPose.Reset();
}




void USirrohPoseBridgeComponent::PublishCombatPose(const TMap<FName, FTransform>& InPose)
{
    AcceptPose(InPose,CombatPose,bReportedInvalidCombatPose,GetOwner(),TEXT("combat"));
}




void USirrohPoseBridgeComponent::ClearCombatPose()
{
    CombatPose.Reset();
}




bool USirrohPoseBridgeComponent::TryGetHandBoneTransform(FName BoneName, FTransform& OutTransform) const
{
    if (const FTransform* Override = HandPose.Find(BoneName))
    {
        OutTransform = *Override;
        return true;
    }
    return false;
}




bool USirrohPoseBridgeComponent::TryGetFinalBoneTransform(FName BoneName, FTransform& OutTransform) const
{
    if (VisualMesh && VisualMesh->ComponentHasTag(TEXT("PWGv3.DesignedRigPose71")))
    {
        if (VisualMesh->GetBoneIndex(BoneName)==INDEX_NONE) return false;
        OutTransform=VisualMesh->GetBoneTransform(BoneName);
        return !OutTransform.ContainsNaN();
    }
    if (const FTransform* Override = CombatPose.Find(BoneName))
    {
        OutTransform = *Override;
        return true;
    }
    if (CombatPose.IsEmpty())
        if (const FTransform* Override = HandPose.Find(BoneName))
        { OutTransform = *Override; return true; }
    if (SourceMesh && SourceMesh->GetBoneIndex(BoneName) != INDEX_NONE)
    {
        // A bone without its own override still inherits an overridden spine/root.
        // Resolve the current solver layer, not last frame's rendered socket cache.
        const auto& Layer=CombatPose.IsEmpty()?HandPose:CombatPose;
        const auto& Skeleton=SourceMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
        const auto& Locals=SourceMesh->GetBoneSpaceTransforms();
        TArray<int32,TInlineAllocator<16>> Chain;
        for (int32 Bone=SourceMesh->GetBoneIndex(BoneName);Bone!=INDEX_NONE;Bone=Skeleton.GetParentIndex(Bone))
            Chain.Add(Bone);
        OutTransform=SourceMesh->GetComponentTransform();
        for (int32 I=Chain.Num()-1;I>=0;--I)
        {
            const int32 Bone=Chain[I];
            if (const auto* Override=Layer.Find(Skeleton.GetBoneName(Bone))) OutTransform=*Override;
            else if (Locals.IsValidIndex(Bone)) OutTransform=Locals[Bone]*OutTransform;
            else {OutTransform=SourceMesh->GetSocketTransform(BoneName);break;}
        }
        return true;
    }
    return false;
}




FTransform USirrohPoseBridgeComponent::GetFinalBoneTransform(FName BoneName) const
{
    FTransform Result = FTransform::Identity;
    TryGetFinalBoneTransform(BoneName, Result);
    return Result;
}




void USirrohPoseBridgeComponent::ResetStepPresentation()
{
    StepSourceLeg=INDEX_NONE;StepEpoch=StepGeometry=StepSourceKey=StepTargetKey=StepFrame=0;
    bStepTransferred=false;bStepPoseApplied=false;bStepClearanceOnly=false;bStepWasCandidate=false;StepTransferProgress=.45;
    StepReadbackFoot=NAME_None;StepLastContactFrame=StepLastBlendFrame=StepVisibleFrame=MAX_uint64;
    if(StepHistory)StepHistory->Reset();
    if(StepContinuity)StepContinuity->Reset();
    StepFloorLeg=INDEX_NONE;StepFloorFrame=StepFloorLockId=StepFloorKey=0;
    StepFloorRenderFrame=MAX_uint64;
    StepFloorAnchor=FVector::ZeroVector;StepFloorDirection=0.;
}
void USirrohPoseBridgeComponent::BlendStepPresentation(const TArray<FTransform>& Base,TArray<FTransform>& Locals,float DeltaTime)
{
    if(!PWGv3ContinuousStep::Requested())return;
    const auto* Pawn=Cast<APawn>(GetOwner());
    const auto* Anim=SourceMesh?SourceMesh->GetAnimInstance():nullptr;
    const auto* Mode=Anim?FindFProperty<FIntProperty>(Anim->GetClass(),TEXT("FootPlacementMode")):nullptr;
    if(!Pawn||(Pawn->GetNetMode()!=NM_Standalone&&!PWGv3ContinuousStep::NetworkRequested())||!CombatPose.IsEmpty()||!Mode||Mode->GetPropertyValue_InContainer(Anim)==2)
    {ResetStepPresentation();Locals=Base;return;}
    if(!StepContinuity)StepContinuity=MakeShared<PWGStepPose::FPoseContinuity>();
    const bool bWasCorrecting=!StepContinuity->IsNeutral();
    if(!bStepPoseApplied&&!bWasCorrecting&&!bStepWasCandidate)return;
    const auto& Ref=SourceMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
    TArray<int32> Joints;
    for(const TCHAR* Name:{TEXT("pelvis"),TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l"),TEXT("ball_l"),TEXT("thigh_r"),TEXT("calf_r"),TEXT("foot_r"),TEXT("ball_r")})
        Joints.Add(Ref.FindBoneIndex(Name));
    const bool bNewRender=!StepContinuity->Clock.HasFrame||GFrameCounter>StepContinuity->Clock.Frame;
    TArray<FTransform> Blended;
    if(!StepContinuity->Apply(GFrameCounter,DeltaTime,Joints,Base,bStepPoseApplied?&Locals:nullptr,Blended))
    {ResetStepPresentation();Locals=Base;return;}
    // Local angular interpolation alone does not preserve a Cartesian support point.
    // Constrain the stance leg after blending, using the last rendered world foot.
    const bool bFloor=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FloorPose"));
    if(bStepPoseApplied&&(bStepClearanceOnly||!StepReadbackFoot.IsNone())&&VisualMesh)
    {
        using namespace PWGStepPose;
        FBinding B;B.Pelvis=Ref.FindBoneIndex(TEXT("pelvis"));
        TArray<FTransform> Pose,Reference,CandidatePose;
        for(int32 I=0;I<Ref.GetNum();++I)
        {
            const int32 P=Ref.GetParentIndex(I);B.Parents.Add(P);
            const auto& R=Ref.GetRefBonePose()[I];
            Reference.Add(P==INDEX_NONE?R:R*Reference[P]);
            Pose.Add(P==INDEX_NONE?Blended[I]:Blended[I]*Pose[P]);
            CandidatePose.Add(P==INDEX_NONE?Locals[I]:Locals[I]*CandidatePose[P]);
        }
        bool bBound=true;
        for(int32 Side=0;Side<2;++Side)
        {
            auto& L=B.Legs[Side];
            L.Thigh=Ref.FindBoneIndex(Side==0?TEXT("thigh_l"):TEXT("thigh_r"));
            L.Calf=Ref.FindBoneIndex(Side==0?TEXT("calf_l"):TEXT("calf_r"));
            L.Foot=Ref.FindBoneIndex(Side==0?TEXT("foot_l"):TEXT("foot_r"));
            if(!Reference.IsValidIndex(L.Foot)){bBound=false;break;}
            L.AnkleHeightCm=Reference[L.Foot].GetLocation().Z;
        }
        const int32 Side=StepReadbackFoot==TEXT("foot_l")?0:1;
        if(bBound&&Pose.IsValidIndex(B.Legs[Side].Foot))
        {
            const auto MeshToWorld=VisualMesh->GetComponentTransform();
            const bool bFresh=StepVisibleFrame!=MAX_uint64&&StepVisibleFrame<=GFrameCounter&&GFrameCounter-StepVisibleFrame<=1;
            const double Dt=bNewRender&&FMath::IsFinite(DeltaTime)?FMath::Clamp(double(DeltaTime),0.,1./30.):0.;
            auto ProjectLeg=[&](int32 Leg,const FVector& Target,double Travel,bool bSupport,bool bFromCurrent=false,bool bClearance=false){
                const auto& L=B.Legs[Leg];
                const FVector Previous=bFresh&&!bFromCurrent?StepVisibleFeet[Leg]:MeshToWorld.TransformPosition(Pose[L.Foot].GetLocation());
                FContactProjection Projected;
                bool bProjected=bClearance?ProjectClearance(B,MeshToWorld,Leg,Travel,Pose,Projected):
                    ProjectStance(B,MeshToWorld,Leg,Previous,Target,Travel,Pose,Projected);
                if(bProjected)
                {
                    auto Corrected=Blended;
                    for(int32 I:{L.Thigh,L.Calf,L.Foot})
                    {
                        if(!Pose.IsValidIndex(I)||!Pose.IsValidIndex(B.Parents[I])){bProjected=false;break;}
                        Corrected[I]=Pose[I].GetRelativeTransform(Pose[B.Parents[I]]);
                        if(!NormalizePoseTransform(Corrected[I])){bProjected=false;break;}
                    }
                    if(bProjected)
                    {
                        Blended=MoveTemp(Corrected);
                        for(int32 I:{L.Thigh,L.Calf,L.Foot})
                            StepContinuity->AdoptFinal(Joints.IndexOfByKey(I),Base[I],Blended[I]);
                    }
                }
                const double Before=FVector::Distance(Projected.BeforeWorld,Target);
                const double After=bProjected?FVector::Distance(Projected.SolvedWorld,Target):Before;
                const double Moved=bProjected?FVector::Distance(Projected.SolvedWorld,Previous):0.;
                if(bNewRender&&bSupport)UE_LOG(LogTemp,Display,TEXT("GP050_STEP_CONTACT_PROJECT render=%llu native=%llu side=%d ok=%d reach=%d fresh=%d budget=%.4f before=%.4f after=%.4f travel=%.4f anchor_x=%.4f anchor_z=%.4f"),
                    GFrameCounter,StepFrame,Leg,int32(bProjected),int32(Projected.bReachLimited),int32(bFresh),Travel,Before,After,Moved,Target.X,Target.Z);
                if(bNewRender&&!bSupport&&!bFloor)UE_LOG(LogTemp,Display,TEXT("GP050_STEP_PREPLANT render=%llu native=%llu side=%d ok=%d reach=%d budget=%.4f before=%.4f after=%.4f travel=%.4f"),
                    GFrameCounter,StepFrame,Leg,int32(bProjected),int32(Projected.bReachLimited),Travel,Before,After,Moved);
                return bProjected;
            };
            // Prepare the swing from the candidate's existing authored/IK
            // trajectory before native transfer; never seek another clip.
            // Stance remains bounded from the actual visible foot.
            if(bFloor)
            {
                // Local interpolation is not a Cartesian contact constraint.
                // Keep its pelvis continuity; correct both actual rendered
                // legs once, after blending, with a bounded vertical lift.
                for(int32 Leg=0;Leg<2;++Leg)
                {
                    const auto& L=B.Legs[Leg];
                    const int32 Ball=Ref.FindBoneIndex(Leg==0?TEXT("ball_l"):TEXT("ball_r"));
                    if(!Pose.IsValidIndex(Ball))continue;
                    const FVector Foot=MeshToWorld.TransformPosition(Pose[L.Foot].GetLocation());
                    const FVector Toe=MeshToWorld.TransformPosition(Pose[Ball].GetLocation());
                    double FootFloor=0.,BallFloor=0.;uint64 FootKey=0,BallKey=0;
                    const bool bFoot=PWGv3ContinuousStep::ReadStaticFloor(*Pawn,StepFrame,Foot.X,FootFloor,FootKey);
                    const bool bToe=PWGv3ContinuousStep::ReadStaticFloor(*Pawn,StepFrame,Toe.X,BallFloor,BallKey);
                    if((!bFoot&&!bToe)||(!PWGv3ContinuousStep::NetworkRequested()&&(!bFoot||!bToe)))continue;
                    const double Gap=bFoot?Foot.Z-FootFloor-L.AnkleHeightCm:0.;
                    const double ToeGap=bToe?Toe.Z-BallFloor-Reference[Ball].GetLocation().Z:0.;
                    const double Lift=FootFloorLift(Gap,ToeGap);
                    if(bStepClearanceOnly)
                    {
                        // This root is between treads, not a supported
                        // capsule. No downward target, plant or anticipation.
                        const double Residual=FMath::Max(0.,FMath::Max(-Gap,-ToeGap));
                        const bool Ok=FMath::IsFinite(Residual)&&(Residual<=.25||
                            (Residual<=40.&&ProjectLeg(Leg,Foot+FVector(0,0,Residual),Residual,false,true,true)));
                        if(bNewRender)UE_LOG(LogTemp,Display,TEXT("GP050_STEP_REMOTE_CLEARANCE render=%llu native=%llu side=%d lift=%.4f solved=%d player=%d role=%d"),GFrameCounter,StepFrame,Leg,Residual,int32(Ok),StepVisualPlayer(GetOwner()),int32(GetOwner()->GetLocalRole()));
                        continue;
                    }
                    const bool bPlant=StepFloorLeg==Leg;
                    double AheadLift=0.;
                    if(!bPlant&&bFresh)
                    {
                        const double DX=Foot.X-StepVisibleFeet[Leg].X;
                        if(FMath::Abs(DX)>.2)
                        {
                            const double Dir=FMath::Sign(DX);
                            for(double Distance:{4.,8.,12.,16.,20.,24.})
                            {
                                double NextZ=0.;uint64 NextKey=0;
                                if(bFoot&&PWGv3ContinuousStep::ReadStaticFloor(*Pawn,StepFrame,Foot.X+Dir*Distance,NextZ,NextKey))
                                    AheadLift=FMath::Max(AheadLift,AnticipatoryLift(Gap,NextZ-FootFloor,Distance));
                                if(bToe&&PWGv3ContinuousStep::ReadStaticFloor(*Pawn,StepFrame,Toe.X+Dir*Distance,NextZ,NextKey))
                                    AheadLift=FMath::Max(AheadLift,AnticipatoryLift(ToeGap,NextZ-BallFloor,Distance));
                            }
                        }
                    }
                    const double Needed=FMath::Max(Lift,AheadLift);
                    FVector Goal=bPlant?StepReadbackTarget:Foot;
                    // Do not chase an old swing foot in world space. Only
                    // remove penetration, keep the current authored stride.
                    if(Needed>.05)Goal.Z=FMath::Max(Goal.Z,Foot.Z+Needed);
                    if(!bPlant&&Needed<=.05)continue;
                    const double Budget=FMath::Min(12.,720.*Dt);
                    // Reuse the current blended pose as the swing origin.
                    // For a genuine plant retain the previous visible point.
                    const bool bSolved=ProjectLeg(Leg,Goal,Budget,bPlant,!bPlant);
                    // MP presentation may arrive several native ticks late.
                    // Enforce actual remaining vertical clearance after the
                    // bounded continuity solve, without chasing an old X/Y.
                    if(PWGv3ContinuousStep::NetworkRequested())
                    {
                        const FVector F=MeshToWorld.TransformPosition(Pose[L.Foot].GetLocation());
                        const FVector T=MeshToWorld.TransformPosition(Pose[Ball].GetLocation());
                        double Fz=0.,Tz=0.;uint64 Fk=0,Tk=0;
                        const bool bF=PWGv3ContinuousStep::ReadStaticFloor(*Pawn,StepFrame,F.X,Fz,Fk);
                        const bool bT=PWGv3ContinuousStep::ReadStaticFloor(*Pawn,StepFrame,T.X,Tz,Tk);
                        const double Residual=FMath::Max(bF?Fz+L.AnkleHeightCm-F.Z:0.,bT?Tz+Reference[Ball].GetLocation().Z-T.Z:0.);
                        if(FMath::IsFinite(Residual)&&Residual>.25&&Residual<=40.)
                        {
                            // This is a geometric minimum, not a new
                            // continuity/plant travel budget. The pose
                            // solver checks vertical-only movement.
                            const bool Ok=ProjectLeg(Leg,F+FVector(0,0,Residual),Residual,false,true,true);
                            if(bNewRender)UE_LOG(LogTemp,Display,TEXT("GP050_STEP_MP_CLEARANCE render=%llu native=%llu side=%d residual=%.4f solved=%d player=%d role=%d"),GFrameCounter,StepFrame,Leg,Residual,int32(Ok),StepVisualPlayer(GetOwner()),int32(GetOwner()->GetLocalRole()));
                        }
                    }
                    if(bNewRender)UE_LOG(LogTemp,Display,TEXT("GP050_STEP_FLOOR_GUARD render=%llu native=%llu side=%d plant=%d ankle_gap=%.4f ball_gap=%.4f lift=%.4f solved=%d ahead=%.4f"),
                        GFrameCounter,StepFrame,Leg,int32(bPlant),Gap,ToeGap,Lift,int32(bSolved),AheadLift);
                }
            }
            else if(ProjectLeg(Side,StepReadbackTarget,360.*Dt,true)&&!bStepTransferred)
            {
                const int32 Free=1-Side;
                const FVector Goal=MeshToWorld.TransformPosition(CandidatePose[B.Legs[Free].Foot].GetLocation());
                ProjectLeg(Free,Goal,FMath::Min(12.,720.*Dt),false);
            }
        }
    }
    Locals=MoveTemp(Blended);
    if(StepLastBlendFrame!=GFrameCounter&&(bStepPoseApplied!=bStepWasCandidate||GFrameCounter%15==0||StepContinuity->MaxOutputDegrees>30.||StepContinuity->MaxOutputCm>4.))
    {
        double MaxTranslation=0.,MaxRotation=0.;
        for(const auto& C:StepContinuity->Corrections){MaxTranslation=FMath::Max(MaxTranslation,C.Translation.Size());MaxRotation=FMath::Max(MaxRotation,FMath::RadiansToDegrees(C.Rotation.AngularDistance(FQuat::Identity)));}
        UE_LOG(LogTemp,Display,TEXT("GP050_STEP_BLEND render=%llu native=%llu candidate=%d previous=%d neutral=%d correction_cm=%.3f correction_deg=%.3f dt=%.4f base_delta_deg=%.3f output_delta_deg=%.3f output_delta_cm=%.3f correction_delta_deg=%.3f correction_delta_cm=%.3f"),GFrameCounter,StepFrame,int32(bStepPoseApplied),int32(bStepWasCandidate),int32(StepContinuity->IsNeutral()),MaxTranslation,MaxRotation,DeltaTime,StepContinuity->MaxBaseDegrees,StepContinuity->MaxOutputDegrees,StepContinuity->MaxOutputCm,StepContinuity->MaxCorrectionDegrees,StepContinuity->MaxCorrectionCm);
    }
    StepLastBlendFrame=GFrameCounter;bStepWasCandidate=bStepPoseApplied;
}
void USirrohPoseBridgeComponent::ApplyContinuousStepPose(TArray<FTransform>& Locals)
{
    bStepPoseApplied=false;bStepClearanceOnly=false;StepReadbackFoot=NAME_None;
    if(!PWGv3ContinuousStep::Requested())return;
    const auto* Pawn=Cast<APawn>(GetOwner());
    FPWGv3ContinuousStepRead Sample;
    auto Clear=[&](){StepSourceLeg=INDEX_NONE;StepEpoch=StepGeometry=StepSourceKey=StepTargetKey=StepFrame=0;bStepTransferred=false;StepTransferProgress=.45;if(StepHistory)StepHistory->Reset();};
    if(!Pawn||!CombatPose.IsEmpty()||!SourceMesh||!VisualMesh||!SourceMesh->GetSkeletalMeshAsset()){Clear();return;}
    // Do not apply a stale plan. Keep its identity across a short publication gap.
    if(!PWGv3ContinuousStep::Read(*Pawn,Sample))return;
    if(Sample.bFloorOnly&&!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FloorPose")))return;
    // Do not stack the active trace-based biped Control Rig with direct
    // targets. This experiment uses the existing authored pose as input;
    // explicit target solve is the sole final locomotion correction.
    const auto* Anim=SourceMesh->GetAnimInstance();
    const auto* Mode=Anim?FindFProperty<FIntProperty>(Anim->GetClass(),TEXT("FootPlacementMode")):nullptr;
    if(!Mode||Mode->GetPropertyValue_InContainer(Anim)==2){Clear();return;}
    using namespace PWGStepPose;
    const auto& Ref=SourceMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
    if(Ref.GetNum()!=Locals.Num()){Clear();return;}
    FBinding Binding;Binding.Pelvis=Ref.FindBoneIndex(TEXT("pelvis"));
    TArray<FTransform> Reference,Pose;
    for(int32 I=0;I<Ref.GetNum();++I)
    {
        const int32 P=Ref.GetParentIndex(I);Binding.Parents.Add(P);
        const auto& R=Ref.GetRefBonePose()[I];
        Reference.Add(P==INDEX_NONE?R:R*Reference[P]);
        Pose.Add(P==INDEX_NONE?Locals[I]:Locals[I]*Pose[P]);
    }
    const FTransform MeshToWorld=VisualMesh->GetComponentTransform();
    for(int32 Side=0;Side<2;++Side)
    {
        auto& L=Binding.Legs[Side];
        L.Thigh=Ref.FindBoneIndex(Side==0?TEXT("thigh_l"):TEXT("thigh_r"));
        L.Calf=Ref.FindBoneIndex(Side==0?TEXT("calf_l"):TEXT("calf_r"));
        L.Foot=Ref.FindBoneIndex(Side==0?TEXT("foot_l"):TEXT("foot_r"));
        if(!Reference.IsValidIndex(L.Foot)){Clear();return;}
        L.AnkleHeightCm=Reference[L.Foot].GetLocation().Z;
    }
    if(Sample.bClearanceOnly)
    {
        if(!PWGv3ContinuousStep::NetworkRequested()||Pawn->GetLocalRole()!=ROLE_SimulatedProxy||!Sample.bFloorOnly)return;
        // Only a valid current authenticated descent receipt can select
        // this path. Blend the authored pose, then lift penetrating joints
        // in BlendStepPresentation; never invent a supported pose.
        StepFloorLeg=INDEX_NONE;StepFloorFrame=StepFloorLockId=StepFloorKey=0;StepFloorRenderFrame=MAX_uint64;
        StepFloorAnchor=FVector::ZeroVector;StepFloorDirection=0.;
        StepFrame=Sample.Frame;StepEpoch=Sample.Epoch;StepGeometry=Sample.Geometry;
        StepSourceLeg=INDEX_NONE;StepSourceKey=StepTargetKey=0;bStepTransferred=false;
        if(StepHistory)StepHistory->Reset();
        bStepClearanceOnly=true;bStepPoseApplied=true;
        return;
    }
    // Alternative isolated visual baseline: follow the actual terrain under
    // the authored feet, not the native solver's mathematical support point.
    // Keep authored horizontal stride, swing clearance, pelvis and gait phase.
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FloorPose")))
    {
        const auto* Capsule=Pawn->FindComponentByClass<UCapsuleComponent>();
        if(!Capsule)return;
        const double RootBase=Capsule->GetComponentLocation().Z-Capsule->GetScaledCapsuleHalfHeight();
        FVector Goals[2],Authored[2];double Clearances[2],Floors[2];uint64 Keys[2]={0,0};
        FContactProjection Projected[2];
        for(int32 Side=0;Side<2;++Side)
        {
            const auto& L=Binding.Legs[Side];
            Authored[Side]=MeshToWorld.TransformPosition(Pose[L.Foot].GetLocation());
            double Floor=0.;
            if(!PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Sample.Frame,Authored[Side].X,Floor,Keys[Side]))return;
            FFloorTarget Target;
            if(!FloorTarget(Authored[Side].Z,RootBase,Floor,L.AnkleHeightCm,Target))return;
            Clearances[Side]=Target.Clearance;Floors[Side]=Floor;
            Goals[Side]=FVector(Authored[Side].X,Authored[Side].Y,Target.Z);
        }
        // Acquire a visual plant at the authored foot, not the distant
        // physical plan anchor. Retain the same static point through the
        // low-foot phase, release on gait transfer, flight, owner change
        // or excessive divergence from the authored trajectory.
        const double Direction=Sample.bFloorOnly?Sample.FloorDirection:FMath::Sign(Sample.TargetXZ.X-Sample.SourceXZ.X);
        const bool bPrior=StepFloorLeg!=INDEX_NONE&&StepEpoch==Sample.Epoch&&StepGeometry==Sample.Geometry&&
            FloorPlantHistoryCompatible(PWGv3ContinuousStep::NetworkRequested(),StepFloorFrame,Sample.Frame,
                StepFloorRenderFrame,GFrameCounter)&&StepFloorDirection==Direction;
        const int32 Previous=bPrior?StepFloorLeg:INDEX_NONE;
        int32 Plant=SelectFloorPlant(Clearances[0],Clearances[1],Previous);
        uint64 LockId=0,LockKey=0;
        FVector Lock=FVector::ZeroVector;
        if(Plant!=INDEX_NONE)
        {
            const auto& L=Binding.Legs[Plant];
            double Z=0.;uint64 Key=0;
            const bool bRetain=Previous==Plant&&FMath::Abs(Authored[Plant].X-StepFloorAnchor.X)<=30.&&
                PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Sample.Frame,StepFloorAnchor.X,Z,Key)&&
                Key==StepFloorKey&&FMath::Abs(Z+L.AnkleHeightCm-StepFloorAnchor.Z)<=.1;
            if(bRetain){Lock=StepFloorAnchor;LockId=StepFloorLockId;LockKey=StepFloorKey;}
            else
            {
                // Capture an actually near-floor rendered foot, not an
                // authored foot already crossing the next tread in midair.
                const bool bFresh=StepVisibleFrame!=MAX_uint64&&StepVisibleFrame<=GFrameCounter&&GFrameCounter-StepVisibleFrame<=1;
                const FVector Visible=bFresh?StepVisibleFeet[Plant]:Authored[Plant];
                if(bFresh&&PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Sample.Frame,Visible.X,Z,Key)&&
                   CanAcquirePlant(Visible.Z-Z-L.AnkleHeightCm,FMath::Abs(Visible.X-Authored[Plant].X)))
                {
                    Lock=FVector(Visible.X,Visible.Y,Z+L.AnkleHeightCm);
                    LockId=Sample.Frame;LockKey=Key;
                }
                else Plant=INDEX_NONE;
            }
            if(Plant!=INDEX_NONE)Goals[Plant]=Lock;
        }
        FReachRange Ranges[2];
        FVector Hips[2];double Lengths[2];
        for(int32 Side=0;Side<2;++Side)
        {
            const auto& L=Binding.Legs[Side];
            if(!Pose.IsValidIndex(L.Thigh)||!Pose.IsValidIndex(L.Calf)||!Pose.IsValidIndex(L.Foot))return;
            Hips[Side]=MeshToWorld.TransformPosition(Pose[L.Thigh].GetLocation());
            Lengths[Side]=.979*(FVector::Distance(Pose[L.Thigh].GetLocation(),Pose[L.Calf].GetLocation())+
                FVector::Distance(Pose[L.Calf].GetLocation(),Pose[L.Foot].GetLocation()));
            Ranges[Side]=VerticalReach(Hips[Side].Z,Goals[Side].Z,FVector::Dist2D(Hips[Side],Goals[Side]),Lengths[Side]);
        }
        // A retained visual anchor can become unreachable as the root
        // advances or the authored hip rises (actual CP146 frame 1697).
        // Release that visual lock rather than drag a shortened leg
        // toward an impossible point. Preserve the authored swing and
        // use the actual floor under it; native support is unchanged.
        if(Plant!=INDEX_NONE&&!Ranges[Plant].Valid)
        {
            UE_LOG(LogTemp,Display,TEXT("GP050_STEP_PLANT_RELEASE frame=%llu side=%d lock_id=%llu key=%llu reason=unreachable player=%d role=%d"),
                Sample.Frame,Plant,LockId,LockKey,StepVisualPlayer(GetOwner()),int32(Pawn->GetLocalRole()));
            const auto& L=Binding.Legs[Plant];
            Goals[Plant]=FVector(Authored[Plant].X,Authored[Plant].Y,Floors[Plant]+L.AnkleHeightCm+Clearances[Plant]);
            Ranges[Plant]=VerticalReach(Hips[Plant].Z,Goals[Plant].Z,FVector::Dist2D(Hips[Plant],Goals[Plant]),Lengths[Plant]);
            Plant=INDEX_NONE;LockId=LockKey=0;Lock=FVector::ZeroVector;
        }
        const int32 Support=Plant!=INDEX_NONE?Plant:(Clearances[0]<=Clearances[1]?0:1);
        const double Shift=PelvisShift(Ranges[Support],Ranges[1-Support]);
        if(!Pose.IsValidIndex(Binding.Pelvis))return;
        const FVector Offset=MeshToWorld.InverseTransformVectorNoScale(FVector(0,0,Shift));
        for(int32 I=0;I<Pose.Num();++I)
            for(int32 Ancestor=I;Ancestor!=INDEX_NONE;Ancestor=Binding.Parents[Ancestor])
                if(Ancestor==Binding.Pelvis){Pose[I].AddToTranslation(Offset);break;}
        for(int32 Side=0;Side<2;++Side)
        {
            // Preserve authored foot rotation and swing trajectory, but
            // also test the translated ball point against its own tread.
            const auto& L=Binding.Legs[Side];
            const int32 Ball=Ref.FindBoneIndex(Side==0?TEXT("ball_l"):TEXT("ball_r"));
            if(!Pose.IsValidIndex(Ball))return;
            const FVector BallOffset=MeshToWorld.TransformVectorNoScale(Pose[Ball].GetLocation()-Pose[L.Foot].GetLocation());
            double BallFloor=0.;uint64 BallKey=0;
            if(PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Sample.Frame,Goals[Side].X+BallOffset.X,BallFloor,BallKey))
            {
                const double Lift=FootFloorLift(0.,Goals[Side].Z+BallOffset.Z-BallFloor-Reference[Ball].GetLocation().Z);
                Goals[Side].Z+=Lift;
            }
            if(!ProjectStance(Binding,MeshToWorld,Side,Goals[Side],Goals[Side],0.,Pose,Projected[Side]))return;
        }
        TArray<FTransform> Candidate;Candidate.Reserve(Locals.Num());
        for(int32 I=0;I<Pose.Num();++I)
        {
            const int32 P=Binding.Parents[I];
            FTransform Local=P==INDEX_NONE?Pose[I]:Pose[I].GetRelativeTransform(Pose[P]);
            if(!NormalizePoseTransform(Local))return;
            Candidate.Add(Local);
        }
        Locals=MoveTemp(Candidate);bStepPoseApplied=true;
        StepFloorLeg=Plant;StepFloorFrame=Sample.Frame;StepFloorRenderFrame=GFrameCounter;StepFloorDirection=Direction;
        StepFloorLockId=LockId;StepFloorKey=LockKey;StepFloorAnchor=Lock;
        StepFrame=Sample.Frame;StepEpoch=Sample.Epoch;StepGeometry=Sample.Geometry;
        StepSourceKey=Sample.SourceKey;StepTargetKey=Sample.TargetKey;bStepTransferred=Sample.bTargetStance;
        StepReadbackFoot=Ref.GetBoneName(Binding.Legs[Support].Foot);
        StepReadbackTarget=Goals[Support];
        if(StepLastContactFrame!=StepFrame)
            for(int32 Side=0;Side<2;++Side)
                UE_LOG(LogTemp,Display,TEXT("GP050_STEP_FLOOR_TARGET frame=%llu side=%d lower=%d key=%llu floor=%.4f clearance=%.4f target=%s reach=%d candidate_error=%.4f locked=%d lock_id=%llu lock_key=%llu pelvis_shift=%.4f"),
                    StepFrame,Side,int32(Side==Support),Keys[Side],Floors[Side],Clearances[Side],*Goals[Side].ToString(),
                    int32(Projected[Side].bReachLimited),FVector::Distance(Projected[Side].SolvedWorld,Goals[Side]),
                    int32(Side==Plant),Side==Plant?LockId:0,Side==Plant?LockKey:0,Shift);
        return;
    }
    const bool bNew=StepSourceLeg==INDEX_NONE||StepEpoch!=Sample.Epoch||StepGeometry!=Sample.Geometry||
        StepSourceKey!=Sample.SourceKey||StepTargetKey!=Sample.TargetKey||StepFrame>Sample.Frame||
        (Sample.Frame>=StepFrame&&Sample.Frame-StepFrame>4)||
        !StepSourceXZ.Equals(Sample.SourceXZ,.01)||!StepTargetXZ.Equals(Sample.TargetXZ,.01);
    if(bNew)
    {
        const bool bSameOwner=StepSourceLeg!=INDEX_NONE&&StepEpoch==Sample.Epoch&&StepGeometry==Sample.Geometry&&StepFrame<=Sample.Frame&&Sample.Frame-StepFrame<=4;
        const int32 PreviousLeg=bSameOwner?(bStepTransferred?1-StepSourceLeg:StepSourceLeg):INDEX_NONE;
        const uint64 PreviousKey=bStepTransferred?StepTargetKey:StepSourceKey;
        const FVector2D PreviousAnchor=bStepTransferred?StepTargetXZ:StepSourceXZ;
        const bool bSameContact=bSameOwner&&PreviousKey==Sample.SourceKey&&FVector2D::Distance(PreviousAnchor,Sample.SourceXZ)<=12.;
        const bool bFreshVisible=StepVisibleFrame!=MAX_uint64&&StepVisibleFrame<=GFrameCounter&&GFrameCounter-StepVisibleFrame<=1;
        double Distance[2]={MAX_dbl,MAX_dbl};
        for(int32 Side=0;Side<2;++Side)
        {
            const auto World=Pose[Binding.Legs[Side].Foot]*MeshToWorld;
            const auto Rest=Reference[Binding.Legs[Side].Foot]*MeshToWorld;
            const FVector Point=bFreshVisible?StepVisibleFeet[Side]:World.GetLocation();
            const FVector2D Foot(Point.X,Point.Z-Binding.Legs[Side].AnkleHeightCm);
            Distance[Side]=FVector2D::Distance(Foot,Sample.SourceXZ);
            StepFootY[Side]=Rest.GetLocation().Y;
            StepFootRotation[Side]=Rest.GetRotation().GetNormalized();
        }
        StepSourceLeg=SelectSourceLeg(Distance[0],Distance[1],PreviousLeg,bSameContact);
        if(StepSourceLeg==INDEX_NONE){Clear();return;}
        UE_LOG(LogTemp,Display,TEXT("GP050_STEP_LEG_BIND frame=%llu source=%llu leg=%d previous=%d same_contact=%d visible=%d left=%.3f right=%.3f"),
            Sample.Frame,Sample.SourceKey,StepSourceLeg,PreviousLeg,int32(bSameContact),int32(bFreshVisible),Distance[0],Distance[1]);
        StepEpoch=Sample.Epoch;StepGeometry=Sample.Geometry;StepSourceKey=Sample.SourceKey;StepTargetKey=Sample.TargetKey;
        StepSourceXZ=Sample.SourceXZ;StepTargetXZ=Sample.TargetXZ;
        bStepRun=FMath::Abs(Pawn->GetVelocity().X)>200.;
        bStepTransferred=false;StepTransferProgress=.45;
        if(StepHistory&&!bSameOwner)StepHistory->Reset();
    }
    if(Sample.bTargetStance&&!bStepTransferred){StepTransferProgress=Sample.Progress;bStepTransferred=true;}
    if(!Sample.bTargetStance&&bStepTransferred){Clear();return;}
    StepFrame=Sample.Frame;
    // The existing AnimBP owns gait phase and the entire authored pose.
    // Native step progress only parameterizes the IK goals; it must not
    // seek the animation to a new clip/midstance on every terrain step.
    FRequest Request;Request.MeshToWorld=MeshToWorld;Request.SourceXZ=StepSourceXZ;Request.TargetXZ=StepTargetXZ;
    Request.Progress=Sample.Progress;Request.SourceLeg=StepSourceLeg;Request.bTargetStance=Sample.bTargetStance;
    Request.TransferProgress=StepTransferProgress;
    for(int32 Side=0;Side<2;++Side){Request.FootWorldY[Side]=StepFootY[Side];Request.FootWorldRotation[Side]=StepFootRotation[Side];}
    if(!StepHistory)StepHistory=MakeShared<FFrameHistory>();
    if(!StepHistory->Prepare(Sample.Frame,Request)){Clear();return;}
    FResult Result;
    if(!Solve(Binding,Request,Pose,Result))
    {
        if(bNew||Sample.Frame%30==0)UE_LOG(LogTemp,Warning,TEXT("GP050_STEP_POSE_REJECT frame=%llu kind=%d progress=%.3f"),Sample.Frame,Sample.Kind,Sample.Progress);
        return;
    }
    TArray<FTransform> Candidate;Candidate.Reserve(Locals.Num());
    for(int32 I=0;I<Pose.Num();++I)
    {
        const int32 P=Binding.Parents[I];
        FTransform Local=P==INDEX_NONE?Pose[I]:Pose[I].GetRelativeTransform(Pose[P]);
        if(!NormalizePoseTransform(Local))return;
        Candidate.Add(Local);
    }
    Locals=MoveTemp(Candidate);bStepPoseApplied=true;
    // Commit history only after the actual rendered pose has been refreshed.
    if(Result.bContinuityInfeasible)UE_LOG(LogTemp,Warning,TEXT("GP050_STEP_CONTINUITY_CONFLICT frame=%llu progress=%.3f"),Sample.Frame,Sample.Progress);
    StepReadbackFoot=Ref.GetBoneName(Binding.Legs[Result.StanceLeg].Foot);
    StepReadbackTarget=Result.RequestedWorld;
    if(bNew||Sample.Frame%15==0)UE_LOG(LogTemp,Display,TEXT("GP050_STEP_POSE_APPLIED frame=%llu kind=%d stance=%d progress=%.3f transfer=%.3f run=%d error=%.3f dip=%.3f shift=%.3f"),Sample.Frame,Sample.Kind,Result.StanceLeg,Sample.Progress,StepTransferProgress,int32(bStepRun),Result.StanceErrorCm,Result.PelvisDipCm,Result.PelvisShiftCm);
}
void USirrohPoseBridgeComponent::SyncVisualPose(float DeltaTime)
{
    // A validated active PWG rig owns this exact existing render sink.
    // Keep material/visibility/held-item ticks; only suppress competing pose writes.
    if (VisualMesh && VisualMesh->ComponentHasTag(TEXT("PWGv3.DesignedRigPose71"))) {ResetStepPresentation();return;}
    if (!SourceMesh || !VisualMesh || !SourceMesh->GetSkeletalMeshAsset())
    {
        return;
    }




    if (VisualMesh->GetSkinnedAsset() != SourceMesh->GetSkeletalMeshAsset())
    {
        EnsureVisualMesh();
        if (!VisualMesh || VisualMesh->GetSkinnedAsset() != SourceMesh->GetSkeletalMeshAsset())
        {
            return;
        }
    }




    if (auto* H=GetOwner()->FindComponentByClass<UCombatVitalityComponent>(); H && H->UsesRagdollPose())
    {
        ResetStepPresentation();
        VisualMesh->SetWorldTransform(SourceMesh->GetComponentTransform());
        // BoneSpaceTransforms are pre-physics animation; ComponentSpaceTransforms contain the physical result.
        const auto& Physical=SourceMesh->GetComponentSpaceTransforms();
        const auto& Ref=SourceMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
        if (Physical.Num()==VisualMesh->BoneSpaceTransforms.Num())
        {
            TArray<FTransform> World;World.SetNum(Physical.Num());
            for (int32 I=0;I<Physical.Num();++I)
            {
                const int32 Parent=Ref.GetParentIndex(I);
                FTransform Local=Parent==INDEX_NONE?Physical[I]:Physical[I].GetRelativeTransform(Physical[Parent]);
                const FTransform ParentWorld=Parent==INDEX_NONE?VisualMesh->GetComponentTransform():World[Parent];
                World[I]=Local*ParentWorld;
                // Chaos bodies are authoritative even when a single-node animation source has
                // not blended its physical pose into ComponentSpaceTransforms this frame.
                if(auto* Body=SourceMesh->GetBodyInstance(Ref.GetBoneName(I));Body && Body->IsInstanceSimulatingPhysics())
                    World[I]=Body->GetUnrealWorldTransform();
                Local=World[I].GetRelativeTransform(ParentWorld);
                if (NormalizePoseTransform(Local)) VisualMesh->BoneSpaceTransforms[I]=Local;
            }
        }
        H->ApplyNetworkRagdoll(*VisualMesh);
        H->BlendDeathPose(*VisualMesh);
        VisualMesh->RefreshBoneTransforms();
        return;
    }
    // Keep component placement synchronized if the character Blueprint adjusts the source mesh.
    if (SourceMesh->GetAttachParent())
    {
        VisualMesh->SetWorldTransform(SourceMesh->GetComponentTransform());
    }




    // A disarmed training pawn has no locomotion AnimBP. Do not replace its last
    // valid composed idle with the reference A-pose when the combat layer is cleared.
    if(GetOwner()->IsA<ACombatTrainingNPC>() && bHasComposedNPCPose && CombatPose.IsEmpty() && HandPose.IsEmpty()
        && SourceMesh->GetAnimationMode()==EAnimationMode::AnimationSingleNode && !SourceMesh->AnimationData.AnimToPlay)
        return;
    // First mirror the normal AnimBP/locomotion pose. Then apply only the procedural
    // overrides. Skeleton bone arrays are parent-first, so world-space child overrides see
    // already-updated parents when several bones from the same chain are overridden.
    // Retain the previous actual output for a final-pose witness, including
    // entry/release frames. The pre-projection blend metric alone cannot
    // attest that the final composed skeleton stayed continuous.
    const bool bAdjacentStepRender=PWGv3ContinuousStep::Requested()&&
        StepVisibleFrame!=MAX_uint64&&GFrameCounter>StepVisibleFrame&&GFrameCounter-StepVisibleFrame==1;
    TArray<FTransform> PreviousStepLocals;
    if(bAdjacentStepRender)PreviousStepLocals=VisualMesh->BoneSpaceTransforms;
#if UE_BUILD_DEVELOPMENT
    // CP200: isolate the source mesh's actual post-process AnimBP only on
    // simulated proxies in an explicit ordinary native diagnostic course.
    // No asset, base Mover, ragdoll, authoritative motion or default change.
    const TCHAR* Cmd=FCommandLine::Get();
    const bool bCourse=FParse::Param(Cmd,TEXT("PWGv3GP050StepCourse"))&&
        FParse::Param(Cmd,TEXT("PWGv3GP050StepCourseAuto"))&&
        FParse::Param(Cmd,TEXT("PWGv3GP050StepCourseTemporal"))&&
        FParse::Param(Cmd,TEXT("PWGv3GP050ContinuousStepMP"))&&
        FParse::Param(Cmd,TEXT("PWGv3Harness"))&&
        !FParse::Param(Cmd,TEXT("PWGv3GP050StepCourseMutation"))&&
        !FParse::Param(Cmd,TEXT("PWGv3GP050ManualR3"));
    if(bCourse)
    {
        const auto* Pawn=Cast<APawn>(GetOwner());
        const bool bTrial=FParse::Param(Cmd,TEXT("PWGv3GP050SourcePostProcessOff"));
        const bool bWantOff=Pawn&&Pawn->GetNetMode()!=NM_Standalone&&
            Pawn->GetLocalRole()==ROLE_SimulatedProxy&&bTrial&&SourceMesh->GetPostProcessInstance();
        // Own only an actual flag change. Restore it on role loss/end play;
        // never treat a pre-disabled default as the experimental intervention.
        if(bStepOwnsPostDisable&&!bWantOff)
        {
            SourceMesh->SetDisablePostProcessBlueprint(false);
            bStepOwnsPostDisable=false;
            StepPostProcessReadback.Reset();
        }
        if(bWantOff&&!SourceMesh->GetDisablePostProcessBlueprint())
        {
            SourceMesh->SetDisablePostProcessBlueprint(true);
            bStepOwnsPostDisable=true;
            StepPostProcessReadback.Reset();
        }
        const auto* Anim=SourceMesh->GetAnimInstance();
        const auto* Post=SourceMesh->GetPostProcessInstance();
        if(Pawn&&Pawn->GetNetMode()!=NM_Standalone)
        {
            PWGStepPose::FPostProcessSample W;
            W.Frame=GFrameCounter;
            W.BoneFrame=SourceMesh->GetCurrentBoneTransformFrame();
            W.BoneRevision=SourceMesh->GetBoneTransformRevisionNumber();
            W.Anim=reinterpret_cast<std::uintptr_t>(Anim);
            W.Post=reinterpret_cast<std::uintptr_t>(Post);
            W.AnimUpdate=Anim?Anim->GetUpdateCounter().Get():-1;
            W.PostUpdate=Post?Post->GetUpdateCounter().Get():-1;
            W.Role=int32(Pawn->GetLocalRole());W.Trial=bTrial;
            W.Disabled=SourceMesh->GetDisablePostProcessBlueprint();
            W.Eligible=SourceMesh->ShouldEvaluatePostProcessInstance();
            W.OwnsDisable=bStepOwnsPostDisable;
            const bool bFresh=StepPostProcessReadback.Observe(W);
            if(GFrameCounter%10==0)
                UE_LOG(LogTemp,Display,TEXT("GP050_SOURCE_POST_PROCESS render=%llu player=%d role=%d trial=%d present=%d disabled=%d class=%s fresh=%d bone_frame=%u bone_rev=%u anim_update=%d post_update=%d eligible=%d owns_disable=%d"),
                    GFrameCounter,StepVisualPlayer(Pawn),W.Role,int32(W.Trial),int32(Post!=nullptr),
                    int32(W.Disabled),*GetNameSafe(Post?Post->GetClass():nullptr),int32(bFresh),
                    W.BoneFrame,W.BoneRevision,int32(W.AnimUpdate),int32(W.PostUpdate),int32(W.Eligible),int32(W.OwnsDisable));
        }
        else StepPostProcessReadback.Reset();
    }
#endif
    VisualMesh->CopyPoseFromSkeletalComponent(SourceMesh);




    const int32 BoneCount = SourceMesh->GetNumBones();
    if (VisualMesh->BoneSpaceTransforms.Num()!=BoneCount) return;
    const auto& Reference=SourceMesh->GetSkeletalMeshAsset()->GetRefSkeleton().GetRefBonePose();
    bool bInvalidVisual=false;
    // SetBoneTransformByName converts world -> component -> parent-local without
    // normalization. Its next call reconstructs the parent from these locals;
    // normalize each result BEFORE a descendant can consume it.
    for (int32 BoneIndex=0; BoneIndex<BoneCount; ++BoneIndex)
    {
        if (!NormalizePoseTransform(VisualMesh->BoneSpaceTransforms[BoneIndex]))
        {
            VisualMesh->BoneSpaceTransforms[BoneIndex]=Reference[BoneIndex];
            bInvalidVisual=true;
        }
    }
    // Assemble one complete pose parent-first, then commit once. A combat frame never
    // borrows a missing joint from the inventory solver's previous world-space frame.
    const auto& Layer=CombatPose.IsEmpty()?HandPose:CombatPose;
    TArray<FTransform> Locals=VisualMesh->BoneSpaceTransforms;
    if(!bInvalidVisual && PWGv3ContinuousStep::Requested())
    {
        const TArray<FTransform> Base=Locals;
        ApplyContinuousStepPose(Locals);
        BlendStepPresentation(Base,Locals,DeltaTime);
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourse"))&&GFrameCounter%10==0)
        {
            // Compare the same authored and composed pose, not two different
            // animation phases or speeds. Read-only witness, no graph mutation.
            const auto& R=SourceMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
            auto Position=[&](const TArray<FTransform>& Pose,FName Bone){
                FTransform T=FTransform::Identity;
                for(int32 I=R.FindBoneIndex(Bone);I!=INDEX_NONE;I=R.GetParentIndex(I))T=T*Pose[I];
                return VisualMesh->GetComponentTransform().TransformPosition(T.GetLocation());
            };
            auto Lean=[&](const TArray<FTransform>& Pose){
                const FVector V=Position(Pose,TEXT("head"))-Position(Pose,TEXT("pelvis"));
                return FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(V.X),FMath::Max(.01,V.Z)));
            };
            const auto* Anim=SourceMesh->GetAnimInstance();
            const auto* Pawn=Cast<APawn>(GetOwner());
            UE_LOG(LogTemp,Display,TEXT("GP050_STEP_GAIT render=%llu native=%llu active=%d vx=%.4f base_lean=%.4f final_lean=%.4f class=%s"),
                GFrameCounter,StepFrame,int32(bStepPoseApplied),Pawn?Pawn->GetVelocity().X:0.,Lean(Base),Lean(Locals),*GetNameSafe(Anim?Anim->GetClass():nullptr));
            if(Anim&&Pawn)
            {
                const FProperty* Gait=FindFProperty<FProperty>(Anim->GetClass(),TEXT("Gait"));
                const FProperty* Speed=FindFProperty<FProperty>(Anim->GetClass(),TEXT("Speed2D"));
                if(Gait&&Speed)
                {
                    FString GaitValue,SpeedValue;
                    Gait->ExportTextItem_Direct(GaitValue,Gait->ContainerPtrToValuePtr<void>(Anim),nullptr,nullptr,PPF_None);
                    Speed->ExportTextItem_Direct(SpeedValue,Speed->ContainerPtrToValuePtr<void>(Anim),nullptr,nullptr,PPF_None);
                    const double ActorZ=Pawn->GetActorLocation().Z;
                    const auto* StepCapsule=Pawn->FindComponentByClass<UCapsuleComponent>();
                    auto AnimValue=[&](const TCHAR* Name){
                        const FProperty* Prop=FindFProperty<FProperty>(Anim->GetClass(),Name);
                        FString Value=TEXT("missing");
                        if(Prop&&(CastField<FNumericProperty>(Prop)||CastField<FEnumProperty>(Prop)||CastField<FBoolProperty>(Prop)||CastField<FNameProperty>(Prop)))
                        {
                            Value.Reset();Prop->ExportTextItem_Direct(Value,Prop->ContainerPtrToValuePtr<void>(Anim),nullptr,nullptr,PPF_None);
                            if(Value.IsEmpty()||Value.Contains(TEXT(" ")))Value=TEXT("unavailable");
                        }
                        return Value;
                    };
                    auto SelectedPath=[&](const TCHAR* Name){
                        const auto* Prop=FindFProperty<FObjectPropertyBase>(Anim->GetClass(),Name);
                        const UObject* Obj=Prop?Prop->GetObjectPropertyValue_InContainer(Anim):nullptr;
                        return Obj?Obj->GetPathName():Prop?FString(TEXT("none")):FString(TEXT("missing"));
                    };
                    // Setup 1 is the authored state-machine/Blend Stack branch.
                    // Read the chooser output struct, not the inactive MM selection.
                    FString BlendAnim=TEXT("missing");
                    const auto* Inputs=FindFProperty<FStructProperty>(Anim->GetClass(),TEXT("BlendStackInputs"));
                    if(Inputs)
                    {
                        const void* Data=Inputs->ContainerPtrToValuePtr<void>(Anim);
                        for(TFieldIterator<FObjectPropertyBase> It(Inputs->Struct);It;++It)
                        {
                            if(It->GetName()==TEXT("Anim")||It->GetName().StartsWith(TEXT("Anim_")))
                            {
                                const UObject* Asset=It->GetObjectPropertyValue_InContainer(Data);
                                BlendAnim=Asset?Asset->GetPathName():TEXT("none");
                                break;
                            }
                        }
                    }
                    UE_LOG(LogTemp,Display,TEXT("GP050_STEP_SELECTED render=%llu native=%llu player=%d role=%d setup=%s anim=%s database=%s blend_anim=%s state=%s"),
                        GFrameCounter,StepFrame,StepVisualPlayer(GetOwner()),int32(Pawn->GetLocalRole()),
                        *AnimValue(TEXT("LocomotionSetup")),*SelectedPath(TEXT("CurrentSelectedAnim")),*SelectedPath(TEXT("CurrentSelectedDatabase")),
                        *BlendAnim,*AnimValue(TEXT("StateName")));
                    const double SourcePelvisZ=SourceMesh->GetBoneLocation(TEXT("pelvis")).Z-ActorZ;
                    UE_LOG(LogTemp,Display,TEXT("GP050_STEP_GAIT_SELECTION render=%llu native=%llu player=%d role=%d gait=%s speed=%s vx=%.4f base_lean=%.4f final_lean=%.4f source_mesh_actor_z=%.4f visual_mesh_actor_z=%.4f base_pelvis_actor_z=%.4f composed_pelvis_actor_z=%.4f capsule_half=%.4f source_pelvis_actor_z=%.4f base_root_local_z=%.4f stance=%s movement_state=%s movement_mode=%s foot_mode=%s"),
                        GFrameCounter,StepFrame,StepVisualPlayer(GetOwner()),int32(Pawn->GetLocalRole()),*GaitValue,*SpeedValue,Pawn->GetVelocity().X,Lean(Base),Lean(Locals),
                        SourceMesh->GetComponentLocation().Z-ActorZ,VisualMesh->GetComponentLocation().Z-ActorZ,
                        Position(Base,TEXT("pelvis")).Z-ActorZ,Position(Locals,TEXT("pelvis")).Z-ActorZ,
                        StepCapsule?StepCapsule->GetScaledCapsuleHalfHeight():-1.,SourcePelvisZ,Base.IsValidIndex(0)?Base[0].GetTranslation().Z:0.,
                        *AnimValue(TEXT("Stance")),*AnimValue(TEXT("MovementState")),*AnimValue(TEXT("MovementMode")),*AnimValue(TEXT("FootPlacementMode")));
                }
            }
            if(Anim&&GFrameCounter%60==0)
            {
                FString Fields;
                for(TFieldIterator<FProperty> It(Anim->GetClass());It;++It)
                {
                    const FString Name=It->GetName();
                    if(!Name.Contains(TEXT("Gait"))&&!Name.Contains(TEXT("Speed"))&&!Name.Contains(TEXT("Locomotion"))&&!Name.Contains(TEXT("MovementMode"))&&!Name.Contains(TEXT("Crouch")))continue;
                    if(!CastField<FNumericProperty>(*It)&&!CastField<FBoolProperty>(*It)&&!CastField<FEnumProperty>(*It)&&!CastField<FNameProperty>(*It))continue;
                    FString Value;It->ExportTextItem_Direct(Value,It->ContainerPtrToValuePtr<void>(Anim),nullptr,nullptr,PPF_None);
                    Fields+=Name+TEXT("=")+Value+TEXT(" ");
                }
                UE_LOG(LogTemp,Display,TEXT("GP050_STEP_GAIT_FIELDS render=%llu %s"),GFrameCounter,*Fields);
            }
        }
    }
    else if(bInvalidVisual)ResetStepPresentation();
    TArray<FTransform> World;
    World.SetNum(BoneCount);
    const auto& Skeleton=SourceMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
    for (int32 I=0;I<BoneCount;++I)
    {
        const int32 Parent=Skeleton.GetParentIndex(I);
        const FTransform ParentWorld=Parent==INDEX_NONE?VisualMesh->GetComponentTransform():World[Parent];
        World[I]=Locals[I]*ParentWorld;
        if (const FTransform* Override=Layer.Find(Skeleton.GetBoneName(I))) World[I]=*Override;
        Locals[I]=World[I].GetRelativeTransform(ParentWorld);
        if (!NormalizePoseTransform(Locals[I])) { bInvalidVisual=true; break; }
    }
    if (!bInvalidVisual) { VisualMesh->BoneSpaceTransforms=MoveTemp(Locals);if(!Layer.IsEmpty())bHasComposedNPCPose=true; }
    if (bInvalidVisual && !bReportedInvalidVisualPose)
        UE_LOG(LogTemp,Error,TEXT("PoseBridge %s rejected invalid local bone transforms before rendering."),*GetNameSafe(GetOwner()));
    bReportedInvalidVisualPose=bInvalidVisual;




    VisualMesh->RefreshBoneTransforms();
    if(!bInvalidVisual&&CombatPose.IsEmpty()&&PWGv3ContinuousStep::Requested()&&
       VisualMesh->GetBoneIndex(TEXT("foot_l"))!=INDEX_NONE&&VisualMesh->GetBoneIndex(TEXT("foot_r"))!=INDEX_NONE)
    {
        const FVector NewFeet[2]={VisualMesh->GetBoneTransformByName(TEXT("foot_l"),EBoneSpaces::WorldSpace).GetLocation(),
            VisualMesh->GetBoneTransformByName(TEXT("foot_r"),EBoneSpaces::WorldSpace).GetLocation()};
        if(bAdjacentStepRender&&PreviousStepLocals.Num()==VisualMesh->BoneSpaceTransforms.Num()&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourse")))
        {
            double MaxDegrees=0.,MaxTranslation=0.;
            for(const TCHAR* Name:{TEXT("pelvis"),TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l"),TEXT("ball_l"),TEXT("thigh_r"),TEXT("calf_r"),TEXT("foot_r"),TEXT("ball_r")})
            {
                const int32 I=Skeleton.FindBoneIndex(Name);
                if(!PreviousStepLocals.IsValidIndex(I))continue;
                const auto& A=PreviousStepLocals[I];const auto& B=VisualMesh->BoneSpaceTransforms[I];
                MaxDegrees=FMath::Max(MaxDegrees,FMath::RadiansToDegrees(A.GetRotation().AngularDistance(B.GetRotation())));
                MaxTranslation=FMath::Max(MaxTranslation,FVector::Distance(A.GetTranslation(),B.GetTranslation()));
            }
            UE_LOG(LogTemp,Display,TEXT("GP050_STEP_FINAL_DELTA render=%llu native=%llu active=%d stance=%s max_deg=%.4f max_cm=%.4f left_cm=%.4f right_cm=%.4f dt=%.5f player=%d role=%d"),
                GFrameCounter,StepFrame,int32(bStepPoseApplied),*StepReadbackFoot.ToString(),MaxDegrees,MaxTranslation,
                FVector::Distance(NewFeet[0],StepVisibleFeet[0]),FVector::Distance(NewFeet[1],StepVisibleFeet[1]),DeltaTime,
                StepVisualPlayer(GetOwner()),int32(GetOwner()->GetLocalRole()));
        }
        StepVisibleFeet[0]=NewFeet[0];StepVisibleFeet[1]=NewFeet[1];
        StepVisibleFrame=GFrameCounter;
    }
    else StepVisibleFrame=MAX_uint64;
    if(bStepPoseApplied&&bStepClearanceOnly&&!bInvalidVisual&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourse")))
    {
        if(const auto* Pawn=Cast<APawn>(GetOwner()))
            for(const FName Bone:{FName(TEXT("foot_l")),FName(TEXT("foot_r")),FName(TEXT("ball_l")),FName(TEXT("ball_r"))})
            {
                const int32 Index=Skeleton.FindBoneIndex(Bone);
                if(Index==INDEX_NONE)continue;
                const FVector P=VisualMesh->GetBoneTransformByName(Bone,EBoneSpaces::WorldSpace).GetLocation();
                FTransform RefWorld=FTransform::Identity;
                for(int32 I=Index;I!=INDEX_NONE;I=Skeleton.GetParentIndex(I))RefWorld=RefWorld*Reference[I];
                double Floor=0.;uint64 Key=0;
                const bool Hit=PWGv3ContinuousStep::ReadStaticFloor(*Pawn,StepFrame,P.X,Floor,Key);
                UE_LOG(LogTemp,Display,TEXT("GP050_STEP_REMOTE_CLEARANCE_WITNESS render=%llu native=%llu bone=%s hit=%d key=%llu gap=%.4f player=%d role=%d"),
                    GFrameCounter,StepFrame,*Bone.ToString(),int32(Hit),Key,Hit?P.Z-RefWorld.GetLocation().Z-Floor:0.,StepVisualPlayer(GetOwner()),int32(GetOwner()->GetLocalRole()));
            }
    }
    if(bStepPoseApplied&&!bInvalidVisual&&!StepReadbackFoot.IsNone())
    {
        // The next solve must constrain the visible pelvis, not the
        // unsmoothed candidate. Same-native-frame commits preserve the
        // previous tick's history base (FFrameHistory).
        if(StepHistory&&VisualMesh->GetBoneIndex(TEXT("pelvis"))!=INDEX_NONE)
        {
            const FVector VisibleRelative=VisualMesh->GetBoneTransformByName(TEXT("pelvis"),EBoneSpaces::WorldSpace).GetLocation()-VisualMesh->GetComponentLocation();
            if(!VisibleRelative.ContainsNaN())
            {
                PWGStepPose::FResult Rendered;
                Rendered.PelvisRelativeXZ=FVector2D(VisibleRelative.X,VisibleRelative.Z);
                StepHistory->Commit(StepFrame,Rendered);
            }
        }
        const FVector Actual=VisualMesh->GetBoneTransformByName(StepReadbackFoot,EBoneSpaces::WorldSpace).GetLocation();
        const double Error=FVector::Distance(Actual,StepReadbackTarget);
        if(Error>.2||StepFrame%15==0)
            UE_LOG(LogTemp,Display,TEXT("GP050_STEP_RENDER_READBACK frame=%llu foot=%s error=%.4f valid=%d"),StepFrame,*StepReadbackFoot.ToString(),Error,int32(Error<=.2));
        if(StepFrame!=StepLastContactFrame && FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourse")) && GetWorld())
        {
            StepLastContactFrame=StepFrame;
            const FVector Pelvis=VisualMesh->GetBoneTransformByName(TEXT("pelvis"),EBoneSpaces::WorldSpace).GetLocation();
            const FVector Root=GetOwner()->GetActorLocation();
            UE_LOG(LogTemp,Display,TEXT("GP050_STEP_RENDER_FRAME frame=%llu stance=%s error=%.4f pelvis=%s actor=%s visible=%d player=%d role=%d"),StepFrame,*StepReadbackFoot.ToString(),Error,*Pelvis.ToString(),*Root.ToString(),int32(VisualMesh->IsVisible()),StepVisualPlayer(GetOwner()),int32(GetOwner()->GetLocalRole()));
            FCollisionQueryParams Params(SCENE_QUERY_STAT(PWGv3StepRenderWitness),true,GetOwner());
            for(const FName Bone : {FName(TEXT("foot_l")),FName(TEXT("foot_r")),FName(TEXT("ball_l")),FName(TEXT("ball_r"))})
            {
                if(VisualMesh->GetBoneIndex(Bone)==INDEX_NONE)continue;
                const FVector P=VisualMesh->GetBoneTransformByName(Bone,EBoneSpaces::WorldSpace).GetLocation();
                FHitResult Hit;
                const bool bHit=GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,60),P-FVector(0,0,80),UEngineTypes::ConvertToCollisionChannel(TraceTypeQuery1),Params);
                UE_LOG(LogTemp,Display,TEXT("GP050_STEP_RENDER_CONTACT frame=%llu bone=%s point=%s hit=%d ground=%s normal_z=%.4f gap=%.4f"),StepFrame,*Bone.ToString(),*P.ToString(),int32(bHit),*Hit.ImpactPoint.ToString(),Hit.ImpactNormal.Z,bHit?P.Z-Hit.ImpactPoint.Z:0.0);
                if(const auto* Pawn=Cast<APawn>(GetOwner()))
                {
                    double FloorZ=0.;uint64 SurfaceKey=0;
                    const bool bNative=PWGv3ContinuousStep::ReadStaticFloor(*Pawn,StepFrame,P.X,FloorZ,SurfaceKey);
                    const int32 Index=Skeleton.FindBoneIndex(Bone);
                    FTransform RefWorld=FTransform::Identity;
                    for(int32 I=Index;I!=INDEX_NONE;I=Skeleton.GetParentIndex(I))
                        RefWorld=RefWorld*Reference[I];
                    const double RefZ=RefWorld.GetLocation().Z;
                    const uint64 ExpectedKey=!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FloorPose"))&&Bone==StepReadbackFoot?(bStepTransferred?StepTargetKey:StepSourceKey):0;
                    UE_LOG(LogTemp,Display,TEXT("GP050_STEP_NATIVE_CONTACT frame=%llu bone=%s hit=%d key=%llu expected=%llu x=%.4f floor=%.4f ref_z=%.4f gap=%.4f player=%d role=%d"),
                        StepFrame,*Bone.ToString(),int32(bNative),SurfaceKey,ExpectedKey,P.X,FloorZ,RefZ,bNative?P.Z-RefZ-FloorZ:0.,StepVisualPlayer(GetOwner()),int32(GetOwner()->GetLocalRole()));
                }
            }
        }
    }
}




void USirrohPoseBridgeComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);




    if (!SourceMesh || SourceMesh->GetSkeletalMeshAsset() != CachedSkeletalMesh || !VisualMesh)
    {
        InitializeFromOwner();
    }




    if (!bCreateRuntime3DVisual)
    {
        if(bStartupContourWaitLogged)SetStartupBackpackPending(GetOwner(),SourceMesh,VisualMesh,false);
        if (SourceMesh)
        {
            SourceMesh->SetHiddenInGame(false, false);
            SourceMesh->SetVisibility(true, false);
        }
        if (VisualMesh)
        {
            VisualMesh->SetHiddenInGame(true, false);
            VisualMesh->SetVisibility(false, false);
        }
        return;
    }




    EnsureVisualMesh();
    SyncMaterials();
    SyncVisualPose(DeltaTime);
    UpdateStartupContourPresentation();
    PWGStepPhase::Tick(Cast<APawn>(GetOwner()),SourceMesh,DeltaTime);
    if(auto* Hands=GetOwner()->FindComponentByClass<UPlaceholderHandsComponent>();Hands && !Hands->IsASTPickupActive())
        for(int32 Slot=0;Slot<2;++Slot)
            if(auto* Item=Hands->GetItem(Slot))
                if(auto* Carry=Item->FindComponentByClass<USirrohCarryPoseComponent>())
                {
                    const auto* Combat=GetOwner()->FindComponentByClass<UDirectionalCombatComponent>();
                    if(Slot==0 && Combat && Combat->OwnsMotionCoreWeapon())continue;
                    FTransform Hand;
                    if(TryGetFinalBoneTransform(Carry->GripBone,Hand))
                    {
                        Item->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                        Item->SetHeldTransform(Hand);
                        if(auto* Torch=Cast<ASirrohTorch>(Item))
                        {
                            // The model's handle grip is its local origin. Centre it in the
                            // rendered palm, not at the wrist/forearm bone origin.
                            FTransform Index,Middle,Pinky;
                            if(TryGetFinalBoneTransform(Slot==0?TEXT("index_01_r"):TEXT("index_01_l"),Index)
                                && TryGetFinalBoneTransform(Slot==0?TEXT("middle_02_r"):TEXT("middle_02_l"),Middle)
                                && TryGetFinalBoneTransform(Slot==0?TEXT("pinky_01_r"):TEXT("pinky_01_l"),Pinky))
                                Torch->SetActorLocation((Index.GetLocation()+Middle.GetLocation()+Pinky.GetLocation())/3.0);
                        }
                    }
                }

    // AST's backpack was attached to the hidden animation source, which has no
    // procedural combat layer. Keep its authored socket offset on the final pose.
    for (UActorComponent* Component : GetOwner()->GetComponents())
    {
        if (!Component || !Component->ComponentHasTag(TEXT("InventorySystem"))) continue;
        const auto* Property=FindFProperty<FObjectPropertyBase>(Component->GetClass(),TEXT("Backpack"));
        auto* Backpack=Property?Cast<USkeletalMeshComponent>(Property->GetObjectPropertyValue_InContainer(Component)):nullptr;
        if (!Backpack || Backpack->GetAttachParent()!=SourceMesh || Backpack->GetAttachSocketName().IsNone()) continue;
        const FName Socket=Backpack->GetAttachSocketName();
        if (!VisualMesh->DoesSocketExist(Socket)) continue;
        Backpack->AttachToComponent(VisualMesh,FAttachmentTransformRules::KeepRelativeTransform,Socket);
        Backpack->AddTickPrerequisiteComponent(this);
        Backpack->PrimaryComponentTick.TickGroup=TG_PostPhysics;
    }
}
