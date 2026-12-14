#include "PWGStepPhaseSync.h"
#include "PWGStepPhaseAlignment.h"
#if UE_BUILD_DEVELOPMENT
#include "Animation/AnimInstance.h"
#include "Animation/AnimClassInterface.h"
#include "Animation/AnimSequence.h"
#include "BlendStack/AnimNode_BlendStack.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "PWGv3SandboxGameMode.h"
#include "Physics2D/PWGv3ContinuousStepPresentation.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UnrealType.h"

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
}
#endif
void PWGStepPhase::Tick(APawn* Pawn,USkeletalMeshComponent* Mesh,float Dt)
{
#if UE_BUILD_DEVELOPMENT
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050PhaseSync"))||
       !IsInGameThread()||!PWGv3ContinuousStep::NetworkRequested()||!IsValid(Pawn)||!IsValid(Mesh)||
       Mesh->GetOwner()!=Pawn||Mesh->IsRunningParallelEvaluation()||
       Mesh->GetCurrentBoneTransformFrame()!=uint32(GFrameCounter))return;
    if(Pawn->GetNetMode()==NM_Standalone||
       (Pawn->GetLocalRole()!=ROLE_Authority&&Pawn->GetLocalRole()!=ROLE_SimulatedProxy))return;
    auto* PS=Pawn->GetPlayerState<APWGv3SandboxPlayerState>();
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
        auto& Sample=PS->CosmeticPhase;
        if(Sample.Serial&&Now-Sample.ServerTime<.125)return;
        if(Sample.Serial==MAX_uint32)return;
        ++Sample.Serial;Sample.Epoch=PS->PawnEpoch;Sample.Asset=Asset;Sample.ServerTime=Now;
        Sample.Time=Time;Sample.Rate=Rate;Sample.X=P.X;Sample.VX=V.X;Sample.Mirror=Mirror;
        PS->ForceNetUpdate(); // at most 8Hz, only opt-in trial, no protected/NP payload
        if(GFrameCounter%10==0)UE_LOG(LogTemp,Display,TEXT("GP050_PHASE_PUBLISH player=%d serial=%u time=%.4f rate=%.3f asset=%s"),PS->GetPlayerId(),Sample.Serial,Time,Rate,*Asset.ToString());
        return;
    }
    if(Pawn->IsLocallyControlled())return;
    const auto& Sample=PS->CosmeticPhase;
    if(!Sample.Serial||Sample.Epoch!=PS->PawnEpoch||Sample.Asset!=Asset||Sample.Mirror!=Mirror)return;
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
    UE_LOG(LogTemp,Display,TEXT("GP050_PHASE_APPLIED player=%d serial=%u render=%llu old=%.4f new=%.4f actual=%.4f asset=%s"),PS->GetPlayerId(),Sample.Serial,GFrameCounter,Time,Next,Player->GetAccumulatedTime(),*Asset.ToString());
#endif
}
