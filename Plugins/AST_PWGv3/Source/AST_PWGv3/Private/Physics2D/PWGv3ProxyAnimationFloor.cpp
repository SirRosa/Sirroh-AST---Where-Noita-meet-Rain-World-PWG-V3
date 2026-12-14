#include "Physics2D/PWGv3ProxyAnimationFloor.h"
#include "Physics2D/PWGv3ContinuousStepPresentation.h"
#include "Physics2D/PWGv3ProxyAnimationFloorMath.h"
#include "Components/CapsuleComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/UnrealType.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "MoverComponent.h"
#include "MoverDataModelTypes.h"
#include "Backends/MoverNetworkPredictionLiaison.h"

FVector UPWGv3ProxyAnimationFloor::ResolveProxyGroundNormal(APawn* Pawn, FVector OriginalNormal)
{
    // Candidate remains explicitly opt-in until a scoped runtime acceptance.
#if UE_BUILD_DEVELOPMENT
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ProxyGroundNormal")))return OriginalNormal;
#else
    return OriginalNormal;
#endif
    // Do not change any original AST movement/stance, physics or terrain
    // state. Leave unsupported, airborne and locally owned paths untouched.
    if(!IsInGameThread()||!IsValid(Pawn)||!PWGv3ContinuousStep::NetworkRequested()||
       Pawn->GetLocalRole()!=ROLE_SimulatedProxy||Pawn->IsLocallyControlled())return OriginalNormal;
    FPWGv3ContinuousStepRead Sample;
    if(!PWGv3ContinuousStep::Read(*Pawn,Sample)||!Sample.bFloorOnly||Sample.bClearanceOnly)return OriginalNormal;
    const auto* Capsule=Pawn->FindComponentByClass<UCapsuleComponent>();
    const FVector Center=Pawn->GetActorLocation();
    if(!Capsule||Center.ContainsNaN()||!Center.Equals(Capsule->GetComponentLocation(),.1))return OriginalNormal;
    // Query a single exact installed native surface. At a cell edge or
    // discontinuity we retain the authored input rather than invent a slope.
    constexpr double DX=1.;
    double L=0.,C=0.,R=0.;
    uint64 LK=0,CK=0,RK=0;
    if(!PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Sample.Frame,Center.X-DX,L,LK)||
       !PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Sample.Frame,Center.X,C,CK)||
       !PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Sample.Frame,Center.X+DX,R,RK))return OriginalNormal;
    double NX=0.,NZ=0.;
    if(!PWGProxyAnimationFloor::Resolve(L,C,R,LK,CK,RK,Center.Z-Capsule->GetScaledCapsuleHalfHeight(),NX,NZ))return OriginalNormal;
    const FVector Normal(NX,0.,NZ);
    if(Normal.ContainsNaN()||!Normal.IsNormalized()||Normal.Z<=0.)return OriginalNormal;
#if UE_BUILD_DEVELOPMENT
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourse"))&&GFrameCounter%10==0)
    {
        const auto* PS=Pawn->GetPlayerState();
        UE_LOG(LogTemp,Display,TEXT("GP050_PROXY_ANIM_GROUND render=%llu frame=%llu player=%d key=%llu input=%s resolved=%s"),
            GFrameCounter,Sample.Frame,PS?PS->GetPlayerId():INDEX_NONE,CK,*OriginalNormal.ToString(),*Normal.ToString());
    }
#endif
    return Normal;
}

void UPWGv3ProxyAnimationFloor::UpdateProxyGroundNormal(UAnimInstance* Anim)
{
#if UE_BUILD_DEVELOPMENT
    if(!IsInGameThread()||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ProxyGroundNormal"))||!IsValid(Anim))return;
    if(Anim->GetClass()->GetPathName()!=TEXT("/Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP_C"))return;
    auto* Pawn=Anim->TryGetPawnOwner();
    const auto* Mesh=Anim->GetSkelMeshComponent();
    if(!IsValid(Pawn)||!IsValid(Mesh)||Mesh->GetOwner()!=Pawn||Mesh->GetAnimInstance()!=Anim||
       Pawn->GetLocalRole()!=ROLE_SimulatedProxy||Pawn->IsLocallyControlled())return;
    const auto* Properties=FindFProperty<FStructProperty>(Anim->GetClass(),TEXT("CharacterProperties"));
    if(!Properties||Properties->Struct->GetPathName()!=TEXT("/Game/Blueprints/Data/S_CharacterPropertiesForAnimation.S_CharacterPropertiesForAnimation"))return;
    const auto* Ground=FindFProperty<FStructProperty>(Properties->Struct,TEXT("GroundNormal_58_F7B6873B4C61B0EC85BAA2B8F1340DDA"));
    if(!Ground||Ground->Struct!=TBaseStructure<FVector>::Get())return;
    void* Data=Properties->ContainerPtrToValuePtr<void>(Anim);
    FVector* Normal=Ground->ContainerPtrToValuePtr<FVector>(Data);
    *Normal=ResolveProxyGroundNormal(Pawn,*Normal);
#endif
}

void UPWGv3ProxyAnimationFloor::UpdateProxyDirectionalInput(UAnimInstance* Anim)
{
#if UE_BUILD_DEVELOPMENT
    if(!IsInGameThread()||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ProxyDirectionalInput"))||
       !PWGv3ContinuousStep::NetworkRequested()||!IsValid(Anim))return;
    if(Anim->GetClass()->GetPathName()!=TEXT("/Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP_C"))return;
    auto* Pawn=Anim->TryGetPawnOwner();
    const auto* Mesh=Anim->GetSkelMeshComponent();
    if(!IsValid(Pawn)||!IsValid(Mesh)||Mesh->GetOwner()!=Pawn||Mesh->GetAnimInstance()!=Anim)return;
    const bool Proxy=Pawn->GetLocalRole()==ROLE_SimulatedProxy&&!Pawn->IsLocallyControlled();
    const bool Owner=Pawn->HasAuthority()&&Pawn->IsLocallyControlled();
    if(!Proxy&&!Owner)return;
    FPWGv3ContinuousStepRead Ground;
    if(!PWGv3ContinuousStep::Read(*Pawn,Ground)||Ground.bClearanceOnly)return;
    const auto* Properties=FindFProperty<FStructProperty>(Anim->GetClass(),TEXT("CharacterProperties"));
    if(!Properties||Properties->Struct->GetPathName()!=TEXT("/Game/Blueprints/Data/S_CharacterPropertiesForAnimation.S_CharacterPropertiesForAnimation"))return;
    const auto* Input=FindFProperty<FStructProperty>(Properties->Struct,TEXT("InputAcceleration_21_5C93A8BB46763C31AC835FA9A3C9FE88"));
    if(!Input||Input->Struct!=TBaseStructure<FVector>::Get())return;
    auto* Value=Input->ContainerPtrToValuePtr<FVector>(Properties->ContainerPtrToValuePtr<void>(Anim));
    const auto* Mover=Pawn->FindComponentByClass<UMoverComponent>();
    if(!Mover)return;
    FMoverSyncState Presented;
    if(Proxy)
    {
        auto* Liaison=Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
        if(!Liaison||!Liaison->ReadPresentationSyncState(Presented))return;
    }
    else Presented=Mover->GetSyncState();
    const auto* Root=Presented.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    if(!Root||Root->GetMovementBase()||!Pawn->GetActorLocation().Equals(Root->GetLocation_WorldSpace(),.5))return;
    const FVector Direction=Root->GetIntent_WorldSpace(),Original=*Value;
    if(Direction.ContainsNaN()||Original.ContainsNaN()||Direction.SizeSquared()>1.001||
       FMath::Abs(Direction.Y)>.01||FMath::Abs(Direction.Z)>.01||Original.SizeSquared()>1.01)return;
    const auto* Cmd=Mover->GetLastInputCmd().InputCollection.FindDataByType<FCharacterDefaultInputs>();
    const int32 Type=Cmd?int32(Cmd->GetMoveInputType()):-1;
    const FVector Raw=Cmd?Cmd->GetMoveInput_WorldSpace():FVector::ZeroVector;
    const bool Directional=Type==int32(EMoveInputType::DirectionalIntent);
    // The existing source property is a direction-sized raw MoveInput,
    // not physical acceleration in cm/s^2. The native Commit publishes
    // ProposedMove.DirectionIntent in the exact root sync. Never derive
    // intent from velocity or invent it for a missing presentation.
    const bool Mismatch=FMath::Abs(Direction.X)>=.05&&
        (FMath::Abs(Original.X)<.01||Direction.X*Original.X<0.);
    const bool Apply=Proxy&&Mismatch&&(!Cmd||Type==int32(EMoveInputType::None)||
        Type==int32(EMoveInputType::Invalid)||Directional)&&FMath::Abs(Original.Y)<.01&&FMath::Abs(Original.Z)<.01;
    if(Apply)*Value=Direction;
    if(Apply||GFrameCounter%10==0)
    {
        const auto* PS=Pawn->GetPlayerState();
        UE_LOG(LogTemp,Display,TEXT("GP050_ANIM_DIRECTION render=%llu frame=%llu player=%d role=%d type=%d raw_x=%.6f original_x=%.6f intent_x=%.6f result_x=%.6f mismatch=%d applied=%d"),
            GFrameCounter,Ground.Frame,PS?PS->GetPlayerId():INDEX_NONE,int32(Pawn->GetLocalRole()),Type,Raw.X,Original.X,Direction.X,Value->X,int32(Mismatch),int32(Apply));
    }
#endif
}

void UPWGv3ProxyAnimationFloor::UpdateProxyGroundLocation(UAnimInstance* Anim)
{
#if UE_BUILD_DEVELOPMENT
    if(!IsInGameThread()||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ProxyGroundLocation"))||
       !PWGv3ContinuousStep::NetworkRequested()||!IsValid(Anim))return;
    if(Anim->GetClass()->GetPathName()!=TEXT("/Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP_C"))return;
    auto* Pawn=Anim->TryGetPawnOwner();
    const auto* Mesh=Anim->GetSkelMeshComponent();
    if(!IsValid(Pawn)||!IsValid(Mesh)||Mesh->GetOwner()!=Pawn||Mesh->GetAnimInstance()!=Anim)return;
    const bool Proxy=Pawn->GetLocalRole()==ROLE_SimulatedProxy&&!Pawn->IsLocallyControlled();
    const bool Owner=Pawn->HasAuthority()&&Pawn->IsLocallyControlled();
    if(!Proxy&&!Owner)return;
    FPWGv3ContinuousStepRead Ground;
    if(!PWGv3ContinuousStep::Read(*Pawn,Ground)||!Ground.bFloorOnly||Ground.bClearanceOnly)return;
    const auto* Capsule=Pawn->FindComponentByClass<UCapsuleComponent>();
    const FVector Center=Pawn->GetActorLocation();
    if(!Capsule||Center.ContainsNaN()||!Center.Equals(Capsule->GetComponentLocation(),.1))return;
    const auto* Properties=FindFProperty<FStructProperty>(Anim->GetClass(),TEXT("CharacterProperties"));
    if(!Properties||Properties->Struct->GetPathName()!=TEXT("/Game/Blueprints/Data/S_CharacterPropertiesForAnimation.S_CharacterPropertiesForAnimation"))return;
    const auto* Location=FindFProperty<FStructProperty>(Properties->Struct,TEXT("GroundLocation_62_08A0EA404C60B46793D1378218DC1180"));
    if(!Location||Location->Struct!=TBaseStructure<FVector>::Get())return;
    auto* Value=Location->ContainerPtrToValuePtr<FVector>(Properties->ContainerPtrToValuePtr<void>(Anim));
    const FVector Original=*Value;
    const double Half=Capsule->GetScaledCapsuleHalfHeight();
    double L=0.,C=0.,R=0.;
    uint64 LK=0,CK=0,RK=0;
    if(!PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Ground.Frame,Center.X-1.,L,LK)||
       !PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Ground.Frame,Center.X,C,CK)||
       !PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Ground.Frame,Center.X+1.,R,RK))return;
    double NX=0.,NZ=0.;
    if(!PWGProxyAnimationFloor::Resolve(L,C,R,LK,CK,RK,Center.Z-Half,NX,NZ))return;
    PWGProxyAnimationFloor::Point Result{};
    const bool Mismatch=PWGProxyAnimationFloor::ResolveLocation({Original.X,Original.Y,Original.Z},
        {Center.X,Center.Y,Center.Z},Half,C,CK,Result);
    const bool Apply=Proxy&&Mismatch;
    if(Apply)*Value=FVector(Result.X,Result.Y,Result.Z);
    if(Apply||GFrameCounter%10==0)
    {
        const auto* PS=Pawn->GetPlayerState();
        UE_LOG(LogTemp,Display,TEXT("GP050_ANIM_FLOOR_LOCATION render=%llu frame=%llu player=%d role=%d key=%llu original_x=%.6f original_y=%.6f original_z=%.6f floor_x=%.6f floor_y=%.6f floor_z=%.6f result_z=%.6f mismatch=%d applied=%d"),
            GFrameCounter,Ground.Frame,PS?PS->GetPlayerId():INDEX_NONE,int32(Pawn->GetLocalRole()),CK,Original.X,Original.Y,Original.Z,Center.X,Center.Y,C,Value->Z,int32(Mismatch),int32(Apply));
    }
#endif
}
