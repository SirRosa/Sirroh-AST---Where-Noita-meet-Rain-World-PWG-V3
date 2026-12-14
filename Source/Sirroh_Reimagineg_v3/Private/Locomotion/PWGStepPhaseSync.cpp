#include "PWGStepPhaseSync.h"
#include "PWGStepPhaseAlignment.h"
#if UE_BUILD_DEVELOPMENT
#include "Animation/AnimInstance.h"
#include "Animation/AnimClassInterface.h"
#include "Animation/AnimSequence.h"
#include "BlendStack/AnimNode_BlendStack.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "PWGv3CosmeticPhase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "Physics2D/PWGv3ContinuousStepPresentation.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UnrealType.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/Skeleton.h"
#include "HAL/IConsoleManager.h"
#include "AnimNode_ControlRig.h"
#include "ControlRig.h"

namespace
{
FBlendStackAnimPlayer* ActiveSequence(UAnimInstance& Anim,UAnimSequence*& Sequence)
{
    const auto* Inputs=FindFProperty<FStructProperty>(Anim.GetClass(),TEXT("BlendStackInputs"));
    if(!Inputs)return nullptr;
    const void* Data=Inputs->ContainerPtrToValuePtr<void>(&Anim);
    UAnimSequence* Selected=nullptr;
    for(TFieldIterator<FObjectPropertyBase> It(Inputs->Struct);It;++It)
        if(It->GetName()==TEXT("Anim")||It->GetName().StartsWith(TEXT("Anim_")))
        { Selected=Cast<UAnimSequence>(It->GetObjectPropertyValue_InContainer(Data));break; }
    if(!Selected)return nullptr;
    const FString Path=Selected->GetPathName();
    if(!(Path.StartsWith(TEXT("/Game/Characters/UEFN_Mannequin/Animations/Walk/"))||
         Path.StartsWith(TEXT("/Game/Characters/UEFN_Mannequin/Animations/Run/"))))return nullptr;
    const auto* Class=IAnimClassInterface::GetFromClass(Anim.GetClass());
    if(!Class)return nullptr;
    FBlendStackAnimPlayer* Found=nullptr;
    for(const auto* Property:Class->GetAnimNodeProperties())
    {
        if(!Property||Property->Struct!=FAnimNode_BlendStack::StaticStruct())continue;
        auto* Node=Property->ContainerPtrToValuePtr<FAnimNode_BlendStack>(&Anim);
        if(Node->AnimPlayers.IsEmpty())continue;
        auto& Player=Node->AnimPlayers[0];
        if(Player.GetAnimationAsset()!=Selected||!Player.IsActive()||Player.IsLooping()||
           Player.IsPostponed()||Player.GetBlendInWeight()<.6f)continue;
        if(Found)return nullptr; // ambiguous active branch
        Found=&Player;
    }
    Sequence=Selected;return Found;
}


// CP215: defer the procedural foot rig's startup history initialization
// until its client pawn is bound, at rest and in the original grounded mode.
// Never restart an animation player or change gameplay/physics state.
void InitializeBoundClientFootRig(APawn* Pawn,USkeletalMeshComponent* Mesh)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050BoundFootRigInit"))||
       !IsInGameThread()||!PWGv3ContinuousStep::NetworkRequested()||!IsValid(Pawn)||!IsValid(Mesh)||
       Pawn->GetNetMode()!=NM_Client||
       (Pawn->GetLocalRole()!=ROLE_SimulatedProxy&&Pawn->GetLocalRole()!=ROLE_AutonomousProxy)||
       Mesh->GetOwner()!=Pawn||Mesh->IsRunningParallelEvaluation()||
       Mesh->GetCurrentBoneTransformFrame()!=uint32(GFrameCounter))return;
    const auto* PS=Pawn->GetPlayerState();
    auto* Anim=Mesh->GetAnimInstance();
    if(!PS||PS->GetPlayerId()<=0||PS->GetPawn()!=Pawn||!Anim||
       Anim->GetClass()->GetPathName()!=TEXT("/Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP_C"))return;
    static TSet<TWeakObjectPtr<USkeletalMeshComponent>> Completed;
    for(auto It=Completed.CreateIterator();It;++It)if(!It->IsValid())It.RemoveCurrent();
    const TWeakObjectPtr<USkeletalMeshComponent> Key(Mesh);
    if(Completed.Contains(Key))return;
    const FVector Velocity=Pawn->GetVelocity();
    if(Velocity.ContainsNaN())return;
    if(Velocity.SizeSquared()>25.||Anim->IsAnyMontagePlaying())
    {
        Completed.Add(Key); // Never defer initialization into a later gameplay stop.
        UE_LOG(LogTemp,Display,TEXT("GP050_BOUND_RIG_INIT_SKIPPED player=%d role=%d reason=already_moving_or_montage"),PS->GetPlayerId(),int32(Pawn->GetLocalRole()));
        return;
    }
    const auto* Mode=FindFProperty<FProperty>(Anim->GetClass(),TEXT("MovementMode"));
    FString ModeValue;
    if(!Mode)return;
    Mode->ExportTextItem_Direct(ModeValue,Mode->ContainerPtrToValuePtr<void>(Anim),nullptr,nullptr,PPF_None);
    if(ModeValue!=TEXT("NewEnumerator4"))return; // exact authored OnGround enum
    TArray<UControlRig*> Rigs;
    TArray<UAnimInstance*> Instances{Anim};
    for(auto* Linked:static_cast<const USkeletalMeshComponent*>(Mesh)->GetLinkedAnimInstances())
        if(IsValid(Linked))Instances.AddUnique(Linked);
    for(auto* Instance:Instances)
    {
        const auto* IC=IAnimClassInterface::GetFromClass(Instance->GetClass());
        if(!IC)continue;
        for(const auto* Property:IC->GetAnimNodeProperties())
        {
            if(!Property||Property->Struct!=FAnimNode_ControlRig::StaticStruct())continue;
            auto* Node=Property->ContainerPtrToValuePtr<FAnimNode_ControlRig>(Instance);
            auto* Rig=Node->GetControlRig();
            if(IsValid(Rig)&&Rig->GetClass()->GetName()==TEXT("CR_Biped_FootPlacement_C"))Rigs.AddUnique(Rig);
        }
    }
    if(Rigs.IsEmpty())return;
    Completed.Add(Key);
    const double Pelvis=Mesh->GetBoneLocation(TEXT("pelvis")).Z-Pawn->GetActorLocation().Z;
    for(auto* Rig:Rigs)Rig->RequestInit(); // native VM/construction request, consumed by its next evaluation
    UE_LOG(LogTemp,Display,TEXT("GP050_BOUND_RIG_INIT player=%d role=%d render=%llu rigs=%d pelvis_before=%.6f speed=%.6f mode=%s"),
        PS->GetPlayerId(),int32(Pawn->GetLocalRole()),GFrameCounter,Rigs.Num(),Pelvis,Velocity.Size(),*ModeValue);
}

// Read the native evaluated graph, not the chooser's requested asset.
// This is an opt-in measurement: no change to any pose, player, solver,
// CVar Enable, replication, input or animation update clock.
void ObserveWarp(APawn* Pawn,USkeletalMeshComponent* Mesh,float Dt)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050WarpReadback"))||
       !IsInGameThread()||!PWGv3ContinuousStep::NetworkRequested()||!IsValid(Pawn)||!IsValid(Mesh)||
       Mesh->GetOwner()!=Pawn||Mesh->IsRunningParallelEvaluation()||
       Mesh->GetCurrentBoneTransformFrame()!=uint32(GFrameCounter)||GFrameCounter%10!=0)return;
    const auto* PS=Pawn->GetPlayerState();
    auto* Anim=Mesh->GetAnimInstance();
    if(!PS||PS->GetPawn()!=Pawn||!Anim||Anim->GetClass()->GetPathName()!=TEXT("/Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP_C"))return;
    if(Pawn->GetLocalRole()!=ROLE_SimulatedProxy&&!(Pawn->HasAuthority()&&Pawn->IsLocallyControlled()))return;
    FPWGv3ContinuousStepRead Ground;
    if(!PWGv3ContinuousStep::Read(*Pawn,Ground)||Ground.bClearanceOnly)return;
    const double Pelvis=Mesh->GetBoneLocation(TEXT("pelvis")).Z-Pawn->GetActorLocation().Z;
    const auto* Class=IAnimClassInterface::GetFromClass(Anim->GetClass());
    if(!Class)return;
    for(const auto* Property:Class->GetAnimNodeProperties())
    {
        if(!Property||Property->Struct!=FAnimNode_BlendStack::StaticStruct())continue;
        auto* Node=Property->ContainerPtrToValuePtr<FAnimNode_BlendStack>(Anim);
        int32 Index=0;
        for(auto& Player:Node->AnimPlayers)
        {
            const auto* Seq=Cast<UAnimSequence>(Player.GetAnimationAsset());
            const double Time=Player.GetAccumulatedTime();
            double AuthoredPelvis=0;bool Valid=false;
            if(Seq&&Seq->GetSkeleton()&&!Seq->IsValidAdditive()&&FMath::IsFinite(Time)&&Time>=0&&Time<=Seq->GetPlayLength())
            {
                const auto& R=Seq->GetSkeleton()->GetReferenceSkeleton();
                const int32 P=R.FindBoneIndex(TEXT("pelvis"));
                if(P!=INDEX_NONE)
                {
                    FTransform Bone=FTransform::Identity;
                    Seq->GetBoneTransform(Bone,FSkeletonPoseBoneIndex(P),FAnimExtractContext(Time,false),false);
                    AuthoredPelvis=Bone.GetTranslation().Z;
                    Valid=!Bone.ContainsNaN();
                }
            }
            UE_LOG(LogTemp,Display,TEXT("GP050_WARP_PLAYER player=%d role=%d render=%llu frame=%llu node=%s index=%d active=%d looping=%d postponed=%d weight=%.6f time=%.6f rate=%.6f mirror=%d pelvis=%.6f raw_valid=%d raw_local_z=%.6f dt=%.6f asset=%s"),
                PS->GetPlayerId(),int32(Pawn->GetLocalRole()),GFrameCounter,Ground.Frame,*Property->GetName(),Index++,int32(Player.IsActive()),int32(Player.IsLooping()),int32(Player.IsPostponed()),Player.GetBlendInWeight(),Time,Player.GetPlayRate(),int32(Player.GetMirror()),Pelvis,int32(Valid),AuthoredPelvis,Dt,*GetNameSafe(Player.GetAnimationAsset()));
        }
    }
    // Ask the engine's own active-tree debug implementation for evaluated
    // stride scale and branch weight. Verbosity alone changes no solver.
    if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("a.AnimNode.StrideWarping.Verbose")))
    {
        if(C->GetInt()!=1)C->Set(1,ECVF_SetByCode);
    }
    // Linked functions inside the same generated class may not be walked
    // by GatherDebugData. Read their actual runtime node properties directly;
    // also include linked and post-process instances, without forcing evaluation.
    TArray<UAnimInstance*> Instances{Anim};
    for(auto* Linked:static_cast<const USkeletalMeshComponent*>(Mesh)->GetLinkedAnimInstances())
        if(IsValid(Linked))Instances.AddUnique(Linked);
    if(auto* Post=Mesh->GetPostProcessInstance())Instances.AddUnique(Post);
    for(auto* Instance:Instances)
    {
        const auto* IC=IAnimClassInterface::GetFromClass(Instance->GetClass());
        if(!IC)continue;
        for(const auto* Property:IC->GetAnimNodeProperties())
        {
            if(!Property||!Property->Struct)continue;
            const FString Type=Property->Struct->GetName();
            if(!Type.Contains(TEXT("StrideWarping"))&&!Type.Contains(TEXT("FootPlacement"))&&
               !Type.Contains(TEXT("ControlRig"))&&!Type.Contains(TEXT("OffsetRootBone")))continue;
            void* Node=Property->ContainerPtrToValuePtr<void>(Instance);
            auto Numeric=[&](const TCHAR* Name)
            {
                const auto* P=FindFProperty<FNumericProperty>(Property->Struct,Name);
                if(!P||!P->IsFloatingPoint())return -999.;
                return P->GetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(Node));
            };
            const double Alpha=Numeric(TEXT("ActualAlpha"));
            const double Speed=Numeric(TEXT("LocomotionSpeed"));
            UE_LOG(LogTemp,Display,TEXT("GP050_WARP_REFLECT player=%d role=%d render=%llu frame=%llu class=%s node=%s type=%s alpha=%.6f speed=%.6f stride_input=%.6f threshold=%.6f pelvis=%.6f"),
                PS->GetPlayerId(),int32(Pawn->GetLocalRole()),GFrameCounter,Ground.Frame,*Instance->GetClass()->GetName(),*Property->GetName(),*Type,Alpha,Speed,Numeric(TEXT("StrideScale")),Numeric(TEXT("MinRootMotionSpeedThreshold")),Pelvis);
            if(Type==TEXT("AnimNode_StrideWarping")&&Alpha>0.001&&FMath::IsFinite(Speed)&&
               Property->Struct->IsChildOf(FAnimNode_Base::StaticStruct()))
            {
                FNodeDebugData Direct(Instance);
                static_cast<FAnimNode_Base*>(Node)->GatherDebugData(Direct);
                for(const auto& Item:Direct.GetFlattenedDebugData())
                {
                    if(!Item.DebugLine.Contains(TEXT("StrideWarping")))continue;
                    FString Line=Item.DebugLine;
                    Line.ReplaceInline(TEXT("\r"),TEXT(" "));Line.ReplaceInline(TEXT("\n"),TEXT(" | "));
                    UE_LOG(LogTemp,Display,TEXT("GP050_WARP_DIRECT player=%d role=%d render=%llu frame=%llu class=%s node=%s alpha=%.6f pelvis=%.6f detail=%s"),
                        PS->GetPlayerId(),int32(Pawn->GetLocalRole()),GFrameCounter,Ground.Frame,*Instance->GetClass()->GetName(),*Property->GetName(),Alpha,Pelvis,*Line);
                    break;
                }
            }
        }
    }
    FNodeDebugData Data(Anim);
    Anim->GatherDebugData(Data);
    for(const auto& Item:Data.GetFlattenedDebugData())
    {
        FString Line=Item.DebugLine;
        if(!Line.Contains(TEXT("StrideWarping"))&&!Line.Contains(TEXT("FootPlacement"))&&
           !Line.Contains(TEXT("OffsetRootBone"))&&!Line.Contains(TEXT("Steering")))continue;
        Line.ReplaceInline(TEXT("\r"),TEXT(" "));Line.ReplaceInline(TEXT("\n"),TEXT(" | "));
        UE_LOG(LogTemp,Display,TEXT("GP050_WARP_NODE player=%d role=%d render=%llu frame=%llu weight=%.6f pelvis=%.6f node=%s"),
            PS->GetPlayerId(),int32(Pawn->GetLocalRole()),GFrameCounter,Ground.Frame,Item.AbsoluteWeight,Pelvis,*Line);
    }
}
}
#endif
void PWGStepPhase::Tick(APawn* Pawn,USkeletalMeshComponent* Mesh,float Dt)
{
#if UE_BUILD_DEVELOPMENT
    InitializeBoundClientFootRig(Pawn,Mesh);
    ObserveWarp(Pawn,Mesh,Dt);
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050PhaseSync"))||
       !IsInGameThread()||!PWGv3ContinuousStep::NetworkRequested()||!IsValid(Pawn)||!IsValid(Mesh)||
       Mesh->GetOwner()!=Pawn||Mesh->IsRunningParallelEvaluation()||
       Mesh->GetCurrentBoneTransformFrame()!=uint32(GFrameCounter))return;
    if(Pawn->GetNetMode()==NM_Standalone||
       (Pawn->GetLocalRole()!=ROLE_Authority&&Pawn->GetLocalRole()!=ROLE_SimulatedProxy))return;
    const auto* PS=Pawn->GetPlayerState();
    if(!PS||PS->GetPawn()!=Pawn)return;
    const auto* GS=Pawn->GetWorld()->GetGameState<AGameStateBase>();
    if(!GS)return;
    auto* Anim=Mesh->GetAnimInstance();
    if(!Anim||Anim->GetClass()->GetPathName()!=TEXT("/Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP_C"))return;
    FPWGv3ContinuousStepRead Ground;
    if(!PWGv3ContinuousStep::Read(*Pawn,Ground)||Ground.bClearanceOnly)return;
    const FVector P=Pawn->GetActorLocation(),V=Pawn->GetVelocity();
    if(P.ContainsNaN()||V.ContainsNaN()||FMath::Abs(V.X)<45||FMath::Abs(V.Z)>20)return;
    UAnimSequence* Seq=nullptr;
    auto* Player=ActiveSequence(*Anim,Seq);
    if(!Player||!Seq)return;
    const double Time=Player->GetAccumulatedTime(),Rate=Player->GetPlayRate(),Length=Seq->GetPlayLength();
    const double Now=GS->GetServerWorldTimeSeconds();
    if(!FMath::IsFinite(Now)||!FMath::IsFinite(Time)||!FMath::IsFinite(Rate)||Time<0||Time>Length||Rate<.25||Rate>3.)return;
    const FName Asset(*Seq->GetPathName());
    const uint8 Mirror=uint8(Player->GetMirror());
    if(Pawn->HasAuthority())
    {
        FPWGv3CosmeticPhase Sample;
        Sample.Asset=Asset;Sample.ServerTime=Now;
        Sample.Time=Time;Sample.Rate=Rate;Sample.X=P.X;Sample.VX=V.X;Sample.Mirror=Mirror;
        if(PWGv3CosmeticPhase::Publish(*Pawn,Sample))
            UE_LOG(LogTemp,Display,TEXT("GP050_PHASE_PUBLISH player=%d serial=%u epoch=%d render=%llu frame=%llu time=%.6f rate=%.6f server=%.6f x=%.4f vx=%.4f mirror=%u asset=%s"),PS->GetPlayerId(),Sample.Serial,Sample.Epoch,GFrameCounter,Ground.Frame,Sample.Time,Sample.Rate,Sample.ServerTime,Sample.X,Sample.VX,uint32(Sample.Mirror),*Asset.ToString());
        return;
    }
    FPWGv3CosmeticPhase Sample;
    if(!PWGv3CosmeticPhase::Read(*Pawn,Sample)||Sample.Asset!=Asset||Sample.Mirror!=Mirror)return;
    double Next=Time;
    if(!Resolve({Time,Sample.Time,Length,Sample.Rate,Rate,P.X,Sample.X,V.X,Sample.VX,Now-Sample.ServerTime,Dt},Next))return;
    // Never cross or approach any authored notify boundary when adjusting a
    // nonloop transition. Keep the original graph and sequence intact.
    const double Lo=FMath::Min(Time,Next)-.08,Hi=FMath::Max(Time,Next)+.08;
    for(const auto& Notify:Seq->Notifies)
        if(Notify.GetTriggerTime()<=Hi&&Notify.GetEndTriggerTime()>=Lo)return;
    auto* Node=Player->GetAssetPlayerNode();
    if(!Node)return;
    Node->SetAccumulatedTime(float(Next));
    UE_LOG(LogTemp,Display,TEXT("GP050_PHASE_APPLIED player=%d serial=%u epoch=%d render=%llu frame=%llu old=%.6f new=%.6f actual=%.6f length=%.6f rate=%.6f dt=%.6f age=%.6f x=%.4f vx=%.4f mirror=%u asset=%s"),PS->GetPlayerId(),Sample.Serial,Sample.Epoch,GFrameCounter,Ground.Frame,Time,Next,Player->GetAccumulatedTime(),Length,Rate,Dt,Now-Sample.ServerTime,P.X,V.X,uint32(Mirror),*Asset.ToString());
#endif
}
