#include "Traversal/NativeAstBlueprintBridge.h"
#include "Traversal/NativeActionAdapter.h"
#include "Animation/AnimInstance.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Pawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/UnrealType.h"
#include "UObject/EnumProperty.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/Stack.h"

namespace pwg::traversal {
namespace {
const void* OwnerToken=nullptr;
FNativeAstBlueprintHooks Hooks;
constexpr TCHAR BPCPath[]=TEXT("/AST_ParkourSystem/Blueprints/ActorComponent/BPC_ParkourSystem.BPC_ParkourSystem_C");

APawn* ParkourPawn(UActorComponent* C) {
    if(!IsInGameThread()||!IsValid(C))return nullptr;
    bool bOriginal=false;
    for(const UClass* Class=C->GetClass();Class;Class=Class->GetSuperClass())
        if(Class->GetPathName()==BPCPath){bOriginal=true;break;}
    if(!bOriginal)return nullptr;
    auto* P=Cast<APawn>(C->GetOwner());
    return IsValid(P)?P:nullptr;
}
bool Owned(const APawn* P) {
    return P&&OwnerToken&&Hooks.Owns&&Hooks.Owns(*P);
}
bool ValidTransform(const FTransform& T) {
    return !T.ContainsNaN()&&T.GetRotation().IsNormalized()&&T.GetScale3D().Equals(FVector::OneVector);
}
}
bool InstallAstBlueprintHooks(const void* Owner,const FNativeAstBlueprintHooks& NewHooks) {
    if(!IsInGameThread()||!Owner||OwnerToken||!NewHooks.Owns||!NewHooks.Route||!NewHooks.Visual)return false;
    Hooks=NewHooks;OwnerToken=Owner;return true;
}
bool RemoveAstBlueprintHooks(const void* Owner) {
    if(!IsInGameThread()||!Owner||OwnerToken!=Owner)return false;
    Hooks={};OwnerToken=nullptr;return true;
}
int32 InvokeOriginalAstAirCheck(APawn& Pawn){
    if(!IsInGameThread()||!Pawn.IsLocallyControlled()||!OwnerToken||
       !Hooks.InputOwns||!Hooks.InputOwns(Pawn,EPWGv3AstInput::AirParkourCheck))return 4;
    TArray<UActorComponent*> Components;Pawn.GetComponents(Components);
    UActorComponent* BPC=nullptr;
    for(auto* C:Components)if(ParkourPawn(C)==&Pawn){
        if(BPC)return 3;BPC=C;
    }
    if(!BPC)return 3;
    auto* Fn=BPC->FindFunction(TEXT("Air Parkour Check"));
    const auto* Can=FindFProperty<FBoolProperty>(BPC->GetClass(),TEXT("CanAirClimb"));
    if(!Fn||Fn->NumParms||Fn->ParmsSize||Fn->HasAnyFunctionFlags(FUNC_Net)||!Can)return 4;
    if(!Can->GetPropertyValue_InContainer(BPC))return 5;
    BPC->ProcessEvent(Fn,nullptr);
    return 0;
}
bool ProjectAstIKPoint(const FPresentedIK& IK,const FVector& Origin,
    const FNativeAstIKBinding& Binding,FTransform& Out) {
    const unsigned R=unsigned(Binding.SourceRole);
    if(!IsInGameThread()||R>=RoleCount||!(IK.Mask&(1u<<R))||
       !FMath::IsFinite(IK.Weight)||IK.Weight<0.f||IK.Weight>1.f||
       !IK.Targets[R].valid()||Origin.ContainsNaN()||Binding.LocalOffset.ContainsNaN()||
       Binding.Rotation.ContainsNaN()||!Binding.Rotation.IsNormalized())return false;
    const auto& A=IK.Targets[R];
    const FTransform T(Binding.Rotation,Origin+FVector(A.x,0,A.z)+Binding.Rotation.RotateVector(Binding.LocalOffset));
    if(!ValidTransform(T))return false;
    Out=T;return true;
}
}

bool UPWGv3AstBlueprintBridge::IsNativeAstOwned(UActorComponent* Parkour) {
    using namespace pwg::traversal;
    return Owned(ParkourPawn(Parkour));
}
bool UPWGv3AstBlueprintBridge::RouteNativeAstInput(UActorComponent* Parkour,EPWGv3AstInput Intent,bool& bParkourSuccess) {
    using namespace pwg::traversal;
    bParkourSuccess=false;
    APawn* P=ParkourPawn(Parkour);
    const bool bOwned=Owned(P)||(P&&OwnerToken&&Hooks.InputOwns&&Hooks.InputOwns(*P,Intent));
    if(IsInGameThread()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstInput"))){
        // Bounded witness BEFORE the ownership branch. No gameplay change.
        static TSet<uint64> Seen;
        const uint64 Key=(uint64(P?P->GetUniqueID():0)<<8)|(uint64(unsigned(Intent))<<1)|uint64(bOwned);
        if(Seen.Num()<64&&!Seen.Contains(Key)){
            Seen.Add(Key);
            UE_LOG(LogTemp,Display,TEXT("GP040_AST_BPC_ENTRY intent=%u pawn=%s class=%s role=%d local=%d owned=%d stack=%s"),
                unsigned(Intent),*GetNameSafe(P),Parkour?*Parkour->GetClass()->GetPathName():TEXT("null"),
                P?int32(P->GetLocalRole()):-1,P?int32(P->IsLocallyControlled()):0,int32(bOwned),*FFrame::GetScriptCallstack());
        }
    }
    if(!bOwned)return false;
    // A remote/simulated proxy cannot initiate a second action. Fail closed
    // on invalid input/owner state. No direct RPC or physical mutation here.
    if(!P->IsLocallyControlled()||unsigned(Intent)>unsigned(EPWGv3AstInput::AirParkourCheck)){
        bParkourSuccess=true;return true;
    }
    if(Intent==EPWGv3AstInput::AirParkourCheck){
        const auto* Can=FindFProperty<FBoolProperty>(Parkour->GetClass(),TEXT("CanAirClimb"));
        // Preserve the actual authored air-climb enable switch, not the
        // legacy Chaos query. A disabled/missing switch cannot emit input.
        if(!Can||!Can->GetPropertyValue_InContainer(Parkour))return true;
    }
    const EAstInputRoute Route=Hooks.Route(*P,Intent);
    switch(Route){
    case EAstInputRoute::Legacy:return false; // explicit retained legacy POI decision
    case EAstInputRoute::NoAction:return true; // native jump/crouch fallback outside BPC
    case EAstInputRoute::Consumed:case EAstInputRoute::Suppressed:
    default:bParkourSuccess=true;return true;
    }
}
bool UPWGv3AstBlueprintBridge::ReadNativeAstVisual(UAnimInstance* Anim,FPWGv3AstVisual& Visual) {
    using namespace pwg::traversal;
    Visual={};
    if(!IsInGameThread()||!IsValid(Anim))return false;
    const APawn* P=Anim->TryGetPawnOwner();
    if(!Owned(P))return false;
    FPWGv3AstVisual Candidate;
    const auto* Mesh=Anim->GetSkelMeshComponent();
    if(!Mesh||Mesh->IsRunningParallelEvaluation()||!Hooks.Visual(*P,Candidate)||
       !Candidate.bValid||!FMath::IsFinite(Candidate.IKWeight)||Candidate.IKWeight<0.f||Candidate.IKWeight>1.f||
       !ValidTransform(Candidate.ClimbPoint)||!ValidTransform(Candidate.ClimbStartPoint))return true;
    Visual=Candidate;return true;
}

namespace {
bool IsAstAnimClass(const UAnimInstance* Anim,const TCHAR* ClassPath) {
    if(!IsInGameThread()||!IsValid(Anim))return false;
    for(const UClass* C=Anim->GetClass();C;C=C->GetSuperClass())
        if(C->GetPathName()==ClassPath)return true;
    return false;
}
FStructProperty* TransformField(UAnimInstance* Anim,const TCHAR* Name) {
    auto* P=FindFProperty<FStructProperty>(Anim->GetClass(),FName(Name));
    return P&&P->Struct==TBaseStructure<FTransform>::Get()?P:nullptr;
}
FNumericProperty* WeightField(UAnimInstance* Anim) {
    auto* P=FindFProperty<FNumericProperty>(Anim->GetClass(),TEXT("PWGv3NativeIKWeight"));
    return P&&P->IsFloatingPoint()?P:nullptr;
}
bool CanSetEnum(FProperty* Prop,uint8 Value) {
    if(auto* E=CastField<FEnumProperty>(Prop))return E->GetEnum()&&E->GetEnum()->IsValidEnumValue(Value);
    if(auto* B=CastField<FByteProperty>(Prop))return B->Enum&&B->Enum->IsValidEnumValue(Value);
    return false;
}
void SetEnum(FProperty* Prop,UAnimInstance* Anim,uint8 Value) {
    if(auto* E=CastField<FEnumProperty>(Prop))
        E->GetUnderlyingProperty()->SetIntPropertyValue(E->ContainerPtrToValuePtr<void>(Anim),uint64(Value));
    else if(auto* B=CastField<FByteProperty>(Prop))B->SetPropertyValue_InContainer(Anim,Value);
}
}

bool UPWGv3AstBlueprintBridge::UpdateNativeAstIK(UAnimInstance* Anim) {
    constexpr TCHAR ClassPath[]=TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourIK.ABP_ParkourIK_C");
    if(!IsAstAnimClass(Anim,ClassPath))return false;
    if(auto* Mesh=Anim->GetSkelMeshComponent();!Mesh||Mesh->IsRunningParallelEvaluation())
        return pwg::traversal::Owned(Anim->TryGetPawnOwner());
    FPWGv3AstVisual Visual;
    const bool bOwned=ReadNativeAstVisual(Anim,Visual);
    auto* Weight=WeightField(Anim);
    if(!Weight){
        // No validated asset delta: refuse legacy target projection for an
        // owned pawn. Owner must not enable the action until wiring verified.
        return bOwned;
    }
    auto SetWeight=[&](float Value){
        Weight->SetFloatingPointPropertyValue(Weight->ContainerPtrToValuePtr<void>(Anim),Value);
    };
    if(!bOwned){SetWeight(1.f);return false;}
    auto* Point=TransformField(Anim,TEXT("Climb Point Transform"));
    auto* Start=TransformField(Anim,TEXT("Climb Start Point Transform"));
    auto* State=FindFProperty<FProperty>(Anim->GetClass(),TEXT("Parkour State"));
    if(!Point||!Start||!Visual.bValid||!CanSetEnum(State,Visual.ParkourState)){
        SetWeight(0.f);
        return true;
    }
    // Existing Control Rig reads the two world-space transforms, authored
    // hand/foot and offset curves, and IK type indices from this instance.
    // Update before animation evaluation, not during worker execution.
    *Point->ContainerPtrToValuePtr<FTransform>(Anim)=Visual.ClimbPoint;
    *Start->ContainerPtrToValuePtr<FTransform>(Anim)=Visual.ClimbStartPoint;
    SetEnum(State,Anim,Visual.ParkourState);
    SetWeight(Visual.IKWeight);
    return true;
}
void UPWGv3AstBlueprintBridge::UpdateNativeAstLayer(UAnimInstance* Anim) {
    constexpr TCHAR ClassPath[]=TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourSystemLayer.ABP_ParkourSystemLayer_C");
    if(!IsAstAnimClass(Anim,ClassPath))return;
    FPWGv3AstVisual Visual;
    if(!ReadNativeAstVisual(Anim,Visual)||!Visual.bValid)return;
    auto* State=FindFProperty<FProperty>(Anim->GetClass(),TEXT("ParkourState"));
    auto* Style=FindFProperty<FProperty>(Anim->GetClass(),TEXT("Climb Style"));
    if(!CanSetEnum(State,Visual.ParkourState)||!CanSetEnum(Style,Visual.ClimbStyle))return;
    SetEnum(State,Anim,Visual.ParkourState);
    SetEnum(Style,Anim,Visual.ClimbStyle);
}
