#include "Traversal/NativeAstBlueprintBridge.h"
#include "Traversal/NativeActionAdapter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/ActorComponent.h"
#include "Components/CapsuleComponent.h"
#include "Templates/UnrealTemplate.h"
#include "GameFramework/Pawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/EngineTypes.h"
#include "CollisionQueryParams.h"
#include "UObject/UnrealType.h"
#include "UObject/EnumProperty.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/Stack.h"
#include "UObject/StructOnScope.h"

namespace { void ResetNativeRigWitness(); }
namespace pwg::traversal {
namespace {
const void* OwnerToken=nullptr;
FNativeAstBlueprintHooks Hooks;
// Provenance of a synchronous native producer call to the existing ledge
// bridge, distinct from an actual Blueprint LedgeMovement graph invocation.
UActorComponent* ScheduledLedgeIngress=nullptr;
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
bool MatchesNativeVisualMontage(const UAnimInstance& Anim,const APawn& Pawn,const FPWGv3AstVisual& V){
    // Pawn ownership alone is insufficient during mesh replacement or
    // linked graph reinitialization. UE assigns each montage a unique
    // local instance ID; verify the current main/linked consumer, not asset.
    const auto* Mesh=Anim.GetSkelMeshComponent();
    if(!IsInGameThread()||!V.bValid||V.MontageInstanceId<0||!FMath::IsFinite(V.MontagePosition)||V.MontagePosition<0.||
       !IsValid(Mesh)||Mesh->GetOwner()!=&Pawn||Anim.TryGetPawnOwner()!=&Pawn||
       Mesh->IsRunningParallelEvaluation()||!Anim.IsInitialized())return false;
    auto* Main=Mesh->GetAnimInstance();
    if(!IsValid(Main)||!Main->IsInitialized()||Main->GetSkelMeshComponent()!=Mesh||
       (&Anim!=Main&&!Mesh->GetLinkedAnimInstances().Contains(&Anim)))return false;
    const auto* Instance=Main->GetMontageInstanceForID(V.MontageInstanceId);
    return Instance&&IsValid(Instance->Montage.Get())&&!Instance->IsPlaying()&&Instance->IsRootMotionDisabled()&&
        FMath::IsNearlyEqual(double(Instance->GetPosition()),V.MontagePosition,1.e-5)&&
        FMath::IsNearlyEqual(Instance->GetWeight(),1.f,1.e-5f);
}
}
bool InstallAstBlueprintHooks(const void* Owner,const FNativeAstBlueprintHooks& NewHooks) {
    if(!IsInGameThread()||!Owner||OwnerToken||!NewHooks.Owns||!NewHooks.Route||!NewHooks.Visual)return false;
    Hooks=NewHooks;OwnerToken=Owner;return true;
}
bool RemoveAstBlueprintHooks(const void* Owner) {
    if(!IsInGameThread()||!Owner||OwnerToken!=Owner)return false;
    ResetNativeRigWitness();Hooks={};OwnerToken=nullptr;return true;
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
int32 InvokeOriginalAstDropCheck(APawn& Pawn){
    if(!IsInGameThread()||!Pawn.IsLocallyControlled()||!OwnerToken||
       !Hooks.InputOwns||!Hooks.InputOwns(Pawn,EPWGv3AstInput::CheckParkourDrop))return 4;
    TArray<UActorComponent*> Components;Pawn.GetComponents(Components);
    UActorComponent* BPC=nullptr;
    for(auto* C:Components)if(ParkourPawn(C)==&Pawn){
        if(BPC)return 3;BPC=C;
    }
    if(!BPC)return 3;
    auto* Fn=BPC->FindFunction(TEXT("Check Parkour Drop"));
    if(!Fn||Fn->NumParms||Fn->ParmsSize||Fn->HasAnyFunctionFlags(FUNC_Net))return 4;
    BPC->ProcessEvent(Fn,nullptr);
    return 0;
}
int32 InvokeOriginalAstHangCheck(APawn& Pawn){
    if(!IsInGameThread()||!Pawn.IsLocallyControlled()||!OwnerToken||
       !Hooks.InputOwns||!Hooks.InputOwns(Pawn,EPWGv3AstInput::CheckParkour))return 4;
    TArray<UActorComponent*> Components;Pawn.GetComponents(Components);
    UActorComponent* BPC=nullptr;
    for(auto* C:Components)if(ParkourPawn(C)==&Pawn){if(BPC)return 3;BPC=C;}
    if(!BPC)return 3;
    auto* Fn=BPC->FindFunction(TEXT("Check Parkour"));
    if(!Fn||Fn->NumParms!=1||Fn->HasAnyFunctionFlags(FUNC_Net))return 4;
    const FBoolProperty* Output=nullptr;
    for(TFieldIterator<FProperty> It(Fn);It;++It)if(It->HasAnyPropertyFlags(CPF_Parm)){
        if(Output||!It->HasAnyPropertyFlags(CPF_OutParm|CPF_ReturnParm))return 4;
        Output=CastField<FBoolProperty>(*It);if(!Output)return 4;
    }
    if(!Output)return 4;
    FStructOnScope Args(Fn);BPC->ProcessEvent(Fn,Args.GetStructMemory());
    return Output->GetPropertyValue_InContainer(Args.GetStructMemory())?0:5;
}
int32 InvokeOriginalAstBeamCheck(APawn& Pawn){
    if(!IsInGameThread()||!Pawn.IsLocallyControlled()||!OwnerToken||!Hooks.Beam)return 4;
    FPWGv3AstBeamRead Scope;
    if(!Hooks.Beam(Pawn,0.,0.,Scope))return 4;
    TArray<UActorComponent*> Components;Pawn.GetComponents(Components);
    UActorComponent* BPC=nullptr;
    for(auto* C:Components)if(ParkourPawn(C)==&Pawn){if(BPC)return 3;BPC=C;}
    if(!BPC)return 3;
    auto* Fn=BPC->FindFunction(TEXT("Check Beam Walk"));
    if(!Fn||Fn->NumParms!=1||Fn->HasAnyFunctionFlags(FUNC_Net))return 4;
    const FBoolProperty* Output=nullptr;
    for(TFieldIterator<FProperty> It(Fn);It;++It)if(It->HasAnyPropertyFlags(CPF_Parm)){
        if(Output||!It->HasAnyPropertyFlags(CPF_OutParm|CPF_ReturnParm))return 4;
        Output=CastField<FBoolProperty>(*It);if(!Output)return 4;
    }
    if(!Output)return 4;
    FStructOnScope Args(Fn);BPC->ProcessEvent(Fn,Args.GetStructMemory());
    return 0;
}
bool OriginalAstReachReady(APawn& Pawn,double ExpectedDegree){
    if(!IsInGameThread()||!Pawn.IsLocallyControlled()||!FMath::IsFinite(ExpectedDegree))return false;
    TArray<UActorComponent*> Components;Pawn.GetComponents(Components);
    UActorComponent* BPC=nullptr;
    for(auto* C:Components)if(ParkourPawn(C)==&Pawn){if(BPC)return false;BPC=C;}
    if(!BPC)return false;
    auto* Doing=FindFProperty<FBoolProperty>(BPC->GetClass(),TEXT("DoingTraversalAction"));
    auto* Instance=FindFProperty<FObjectPropertyBase>(BPC->GetClass(),TEXT("ParkourAnimInstance"));
    if(!Doing||Doing->GetPropertyValue_InContainer(BPC)||!Instance)return false;
    auto* Anim=Cast<UAnimInstance>(Instance->GetObjectPropertyValue_InContainer(BPC));
    if(!IsValid(Anim)||Anim->TryGetPawnOwner()!=&Pawn||!Anim->GetSkelMeshComponent()||
       Anim->GetSkelMeshComponent()->IsRunningParallelEvaluation())return false;
    bool Exact=false;
    for(const UClass* C=Anim->GetClass();C;C=C->GetSuperClass())
        if(C->GetPathName()==TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourSystemLayer.ABP_ParkourSystemLayer_C")){Exact=true;break;}
    if(!Exact)return false;
    // The exported original Get Reach Ledge returns this exact property.
    const auto* Alpha=FindFProperty<FNumericProperty>(Anim->GetClass(),TEXT("Reach Alpha"));
    const auto* Try=FindFProperty<FBoolProperty>(Anim->GetClass(),TEXT("Try Reach Ledge"));
    const auto* Degree=FindFProperty<FNumericProperty>(Anim->GetClass(),TEXT("Reach Degree"));
    if(!Alpha||!Alpha->IsFloatingPoint()||!Try||!Try->GetPropertyValue_InContainer(Anim)||!Degree||!Degree->IsFloatingPoint())return false;
    const double ActualDegree=Degree->GetFloatingPointPropertyValue(Degree->ContainerPtrToValuePtr<void>(Anim));
    if(!FMath::IsFinite(ActualDegree)||!FMath::IsNearlyEqual(ActualDegree,ExpectedDegree,.001))return false;
    const double Value=Alpha->GetFloatingPointPropertyValue(Alpha->ContainerPtrToValuePtr<void>(Anim));
    if(!FMath::IsFinite(Value)||Value<=.95||Value>1.)return false;
    UE_LOG(LogTemp,Display,TEXT("GP040_FAR_HOP_LAYER_READY pawn=%s alpha=%.6f degree=%.6f"),*GetNameSafe(&Pawn),Value,ActualDegree);
    return true;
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
    if(IsInGameThread()&&(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstInput"))||
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040LegacyGameplayWitness")))){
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
    // Legacy witness: explicit original BPC entry calls, not every automatic
    // air probe. Keep the existing first-entry stack marker unchanged.
    if(IsInGameThread()&&P&&P->IsLocallyControlled()&&P->HasActorBegunPlay()&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040LegacyGameplayWitness"))&&
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))&&
       (Intent==EPWGv3AstInput::CheckParkour||Intent==EPWGv3AstInput::CheckParkourDrop)){
        static unsigned LegacyEntry=0;
        if(LegacyEntry<512){
            UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_BPC_EVENT event=%u frame=%llu pawn_id=%s intent=%u owned=%d"),
                ++LegacyEntry,(unsigned long long)GFrameCounter,*P->GetPathName(),unsigned(Intent),int32(bOwned));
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
    // Original attached drop disables automatic air re-catch until the
    // next authored Check Parkour (normal jump). Local flag only, no RPC,
    // movement mode or replicated StateManager mutation.
    if(Intent==EPWGv3AstInput::CheckParkourDrop&&Route==EAstInputRoute::AttachedRelease)
        if(auto* Can=FindFProperty<FBoolProperty>(Parkour->GetClass(),TEXT("CanAirClimb")))
            Can->SetPropertyValue_InContainer(Parkour,false);
    if(Intent==EPWGv3AstInput::CheckParkour&&Route==EAstInputRoute::NoAction)
        if(auto* Can=FindFProperty<FBoolProperty>(Parkour->GetClass(),TEXT("CanAirClimb")))
            Can->SetPropertyValue_InContainer(Parkour,true);
    switch(Route){
    case EAstInputRoute::Legacy:return false; // explicit retained legacy POI decision
    case EAstInputRoute::NoAction:return true; // native jump/crouch fallback outside BPC
    case EAstInputRoute::AttachedRelease:case EAstInputRoute::Consumed:case EAstInputRoute::Suppressed:
    default:bParkourSuccess=true;return true;
    }
}
bool UPWGv3AstBlueprintBridge::RouteNativeAstLedgeMovement(UActorComponent* Parkour,double Horizontal,double Vertical,bool bAim,bool bWeaponAllowed){
    using namespace pwg::traversal;
    APawn* P=ParkourPawn(Parkour);
    const bool bInputOwned=P&&OwnerToken&&Hooks.InputOwns&&Hooks.InputOwns(*P,EPWGv3AstInput::LedgeMovement);
    // Native producer recovery samples the authored pins and enters the
    // same route; it is not evidence that the legacy graph was invoked.
    if(P&&P->IsLocallyControlled()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHopWitness"))&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))){
        UE_LOG(LogTemp,Display,TEXT("GP040_BACKHOP_LEDGE_BRIDGE pawn=%s role=%d engine=%llu owned=%d hook=%d horizontal=%.6f vertical=%.6f aim=%d weapon_allowed=%d scheduled=%d"),
            *GetNameSafe(P),int32(P->GetLocalRole()),(unsigned long long)GFrameCounter,int32(bInputOwned),int32(Hooks.LedgeIntent!=nullptr),
            Horizontal,Vertical,int32(bAim),int32(bWeaponAllowed),int32(ScheduledLedgeIngress==Parkour));
    }
    if(!bInputOwned)return false;
    // Original LedgeMovement B38AF3E1/F7DA20C0 tests Abs(Vertical),
    // then Ledge Montage Control B456A519 uses signed Vertical * 90.
    // Only the same-side vertical intent crosses this existing hook.
    const int8 Direction=FMath::IsFinite(Horizontal)&&FMath::IsFinite(Vertical)&&
        FMath::Abs(Horizontal)<.25&&FMath::Abs(Vertical)>.25&&FMath::Abs(Vertical)<=1.&&!bAim&&bWeaponAllowed?(Vertical>0?1:-1):0;
    const double BackAxis=FMath::IsFinite(Horizontal)&&FMath::Abs(Horizontal)<=1.&&
        FMath::IsFinite(Vertical)&&FMath::Abs(Vertical)<=1.&&!bAim&&bWeaponAllowed?Horizontal:0.;
    if(Hooks.LedgeIntent&&P->IsLocallyControlled())Hooks.LedgeIntent(*P,Direction,BackAxis);
    return true;
}
bool UPWGv3AstBlueprintBridge::ReadNativeAstBeam(UActorComponent* Parkour,double Right,double Forward,FPWGv3AstBeamRead& Result){
    using namespace pwg::traversal;
    Result={};auto* Pawn=ParkourPawn(Parkour);
    return Pawn&&OwnerToken&&Hooks.Beam&&Hooks.Beam(*Pawn,Right,Forward,Result);
}
namespace {
constexpr TCHAR NativeBeamStateManagerPath[]=TEXT("/AST_StateManager/Blueprints/ActorComponent/BPC_StateManager.BPC_StateManager_C");
UActorComponent* BeamRadiusGuard=nullptr;
bool IsBeamStateManager(const UActorComponent* C){
    if(!IsInGameThread()||!IsValid(C))return false;
    for(const UClass* Class=C->GetClass();Class;Class=Class->GetSuperClass())
        if(Class->GetPathName()==NativeBeamStateManagerPath)return true;
    return false;
}
UEnum* BeamEnum(const FProperty* P){
    if(const auto* E=CastField<FEnumProperty>(P))return E->GetEnum();
    if(const auto* B=CastField<FByteProperty>(P))return B->Enum;
    return nullptr;
}
int64 BeamEnumValue(const FProperty* P,void* Args){
    if(const auto* E=CastField<FEnumProperty>(P))return E->GetUnderlyingProperty()->GetSignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(Args));
    if(const auto* B=CastField<FByteProperty>(P))return B->GetPropertyValue_InContainer(Args);
    return INDEX_NONE;
}
bool ReadBeamAxis(UObject& Object,const TCHAR* Name,double& Value){
    auto* Fn=Object.FindFunction(Name);
    if(!Fn||Fn->NumParms!=1||Fn->HasAnyFunctionFlags(FUNC_Net))return false;
    const FNumericProperty* Out=nullptr;
    for(TFieldIterator<FProperty> It(Fn);It;++It)if(It->HasAnyPropertyFlags(CPF_Parm)){
        if(Out||!It->HasAnyPropertyFlags(CPF_OutParm|CPF_ReturnParm))return false;
        Out=CastField<FNumericProperty>(*It);if(!Out||!Out->IsFloatingPoint())return false;
    }
    if(!Out)return false;
    FStructOnScope Args(Fn);Object.ProcessEvent(Fn,Args.GetStructMemory());
    Value=Out->GetFloatingPointPropertyValue(Out->ContainerPtrToValuePtr<void>(Args.GetStructMemory()));
    return FMath::IsFinite(Value)&&FMath::Abs(Value)<=1.;
}
bool ReadBeamState(UActorComponent& C,int64& State,UEnum*& Enum){
    auto* Fn=C.FindFunction(TEXT("Get Parkour State"));
    if(!Fn||Fn->NumParms!=1||Fn->HasAnyFunctionFlags(FUNC_Net))return false;
    const FProperty* Out=nullptr;
    for(TFieldIterator<FProperty> It(Fn);It;++It)if(It->HasAnyPropertyFlags(CPF_Parm)){
        if(Out||!It->HasAnyPropertyFlags(CPF_OutParm|CPF_ReturnParm)||!BeamEnum(*It))return false;
        Out=*It;
    }
    if(!Out)return false;
    Enum=BeamEnum(Out);
    FStructOnScope Args(Fn);C.ProcessEvent(Fn,Args.GetStructMemory());State=BeamEnumValue(Out,Args.GetStructMemory());
    return Enum&&Enum->IsValidEnumValue(State)&&
        Enum->GetValueByNameString(TEXT("NewEnumerator0"))!=INDEX_NONE&&
        Enum->GetValueByNameString(TEXT("NewEnumerator14"))!=INDEX_NONE&&
        Enum->GetValueByNameString(TEXT("NewEnumerator0"))!=Enum->GetValueByNameString(TEXT("NewEnumerator14"));
}
bool SetVerifiedBeamState(UActorComponent& C,UEnum* Enum,int64 Before,int64 Next){
    if(!IsBeamStateManager(&C)||!Enum||BeamRadiusGuard)return false;
    const auto Ground=Enum->GetValueByNameString(TEXT("NewEnumerator0"));
    const auto Beam=Enum->GetValueByNameString(TEXT("NewEnumerator14"));
    if(Ground==INDEX_NONE||Beam==INDEX_NONE||Ground==Beam||
       !((Before==Ground&&Next==Beam)||(Before==Beam&&Next==Ground)))return false;
    auto* Fn=C.FindFunction(TEXT("Set Parkour State"));
    if(!Fn||Fn->NumParms!=2||Fn->HasAnyFunctionFlags(FUNC_Net))return false;
    const FProperty* Input=nullptr;const FBoolProperty* Output=nullptr;
    for(TFieldIterator<FProperty> It(Fn);It;++It)if(It->HasAnyPropertyFlags(CPF_Parm)){
        if(It->HasAnyPropertyFlags(CPF_OutParm|CPF_ReturnParm)){
            if(Output)return false;Output=CastField<FBoolProperty>(*It);if(!Output)return false;
        }else{if(Input||BeamEnum(*It)!=Enum)return false;Input=*It;}
    }
    if(!Input||!Output)return false;
    auto* Pawn=Cast<APawn>(C.GetOwner());
    auto* Capsule=Pawn?Pawn->FindComponentByClass<UCapsuleComponent>():nullptr;
    if(!Capsule||!FMath::IsNearlyEqual(Capsule->GetScaledCapsuleRadius(),30.f,.01f)||
       !FMath::IsNearlyEqual(Capsule->GetScaledCapsuleHalfHeight(),86.f,.01f))return false;
    FStructOnScope Args(Fn);
    if(const auto* E=CastField<FEnumProperty>(Input))E->GetUnderlyingProperty()->SetIntPropertyValue(E->ContainerPtrToValuePtr<void>(Args.GetStructMemory()),uint64(Next));
    else if(const auto* B=CastField<FByteProperty>(Input))B->SetPropertyValue_InContainer(Args.GetStructMemory(),uint8(Next));
    else return false;
    // The existing original setter still executes parent, state, ground flag
    // and notifications. Only its exact 35cm write consults this local guard.
    {TGuardValue<UActorComponent*> Guard(BeamRadiusGuard,&C);C.ProcessEvent(Fn,Args.GetStructMemory());}
    int64 After=INDEX_NONE;UEnum* AfterEnum=nullptr;
    const bool Ok=ReadBeamState(C,After,AfterEnum)&&AfterEnum==Enum&&After==Next&&
        FMath::IsNearlyEqual(Capsule->GetScaledCapsuleRadius(),30.f,.01f)&&
        FMath::IsNearlyEqual(Capsule->GetScaledCapsuleHalfHeight(),86.f,.01f);
    UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_STATE pawn=%s role=%d frame=%llu before=%lld next=%lld after=%lld radius=%.3f half=%.3f ok=%d"),
        *GetNameSafe(Pawn),int32(Pawn->GetLocalRole()),(unsigned long long)GFrameCounter,(long long)Before,(long long)Next,(long long)After,
        double(Capsule->GetScaledCapsuleRadius()),double(Capsule->GetScaledCapsuleHalfHeight()),int32(Ok));
    return Ok;
}
}
int32 pwg::traversal::ScheduleOriginalAstLedgeInput(APawn& Pawn){
    if(!IsInGameThread()||!Pawn.IsLocallyControlled()||!OwnerToken||ScheduledLedgeIngress||
       !Hooks.InputOwns||!Hooks.LedgeIntent||!Hooks.InputOwns(Pawn,EPWGv3AstInput::LedgeMovement))return 4;
    TArray<UActorComponent*> Components;Pawn.GetComponents(Components);
    UActorComponent* BPC=nullptr;
    for(auto* C:Components)if(ParkourPawn(C)==&Pawn){if(BPC)return 3;BPC=C;}
    if(!BPC)return 3;
    // CP810 did not establish that the legacy LedgeMovement function is
    // guarded before its spline writes. Never ProcessEvent that function
    // blindly. Sample the original pins at the same native bridge boundary.
    const auto* StateProp=FindFProperty<FObjectPropertyBase>(BPC->GetClass(),TEXT("StateManager"));
    auto* Manager=StateProp?Cast<UActorComponent>(StateProp->GetObjectPropertyValue_InContainer(BPC)):nullptr;
    const auto* Aim=FindFProperty<FBoolProperty>(BPC->GetClass(),TEXT("Aim Input"));
    const auto* Weapon=FindFProperty<FProperty>(BPC->GetClass(),TEXT("Weapon State"));
    auto* Enum=Weapon?BeamEnum(Weapon):nullptr;
    if(!IsBeamStateManager(Manager)||Manager->GetOwner()!=&Pawn||!Aim||!Enum||
       Enum->GetPathName()!=TEXT("/AST_StateManager/Blueprints/Enums/E_WeaponActions.E_WeaponActions"))return 4;
    // Original LedgeMovement equality node 4FAD2B5D uses NewEnumerator2;
    // resolve its actual enum value, not a guessed numeric weapon state.
    const int64 Allowed=Enum->GetValueByNameString(TEXT("NewEnumerator2"));
    if(Allowed==INDEX_NONE||!Enum->IsValidEnumValue(Allowed))return 4;
    int64 Actual=INDEX_NONE;
    if(const auto* E=CastField<FEnumProperty>(Weapon))
        Actual=E->GetUnderlyingProperty()->GetSignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(BPC));
    else if(const auto* B=CastField<FByteProperty>(Weapon))Actual=B->GetPropertyValue_InContainer(BPC);
    if(!Enum->IsValidEnumValue(Actual))return 4;
    const bool bAim=Aim->GetPropertyValue_InContainer(BPC);
    TGuardValue<UActorComponent*> Guard(ScheduledLedgeIngress,BPC);
    double Horizontal=0.,Vertical=0.;
    // Exact original BPC functions: Y is camera-relative horizontal, X
    // is camera-relative vertical. They read the original StateManager
    // input vector and quantize it themselves. Do not use Mover velocity,
    // generic directional intent, key codes or a fabricated input axis.
    if(!ReadBeamAxis(*BPC,TEXT("Get Movement Y"),Horizontal)||
       !ReadBeamAxis(*BPC,TEXT("Get Movement X"),Vertical))return 5;
    return UPWGv3AstBlueprintBridge::RouteNativeAstLedgeMovement(BPC,Horizontal,Vertical,bAim,Actual==Allowed)?0:4;
}
bool UPWGv3AstBlueprintBridge::PreserveNativeBeamRadius(UActorComponent* StateManager){
    return IsBeamStateManager(StateManager)&&BeamRadiusGuard==StateManager;
}
bool UPWGv3AstBlueprintBridge::RouteNativeAstBeam(UActorComponent* Parkour,bool bWalk,FVector& Direction){
    using namespace pwg::traversal;
    Direction=FVector::ZeroVector;
    APawn* P=ParkourPawn(Parkour);
    if(!P||!OwnerToken||!Hooks.Beam)return false;
    // Test scope without touching legacy state. Missing readiness in
    // admitted native scope must not fall through to a second motor.
    FPWGv3AstBeamRead Scope;
    if(!Hooks.Beam(*P,0.,0.,Scope))return false;
    const auto* StateProp=FindFProperty<FObjectPropertyBase>(Parkour->GetClass(),TEXT("StateManager"));
    auto* StateManager=StateProp?Cast<UActorComponent>(StateProp->GetObjectPropertyValue_InContainer(Parkour)):nullptr;
    if(!IsBeamStateManager(StateManager)||StateManager->GetOwner()!=P){
        if(GFrameCounter%60==0)UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_ROUTE pawn=%s role=%d gate=manager scope_ready=%d"),*GetNameSafe(P),int32(P->GetLocalRole()),int32(Scope.bReady));
        return true;
    }
    double Right=0.,Forward=0.;
    const bool Axes=bWalk?
        ReadBeamAxis(*Parkour,TEXT("Get Movement Y"),Right)&&ReadBeamAxis(*Parkour,TEXT("Get Movement X"),Forward):
        ReadBeamAxis(*StateManager,TEXT("Get Movement Input X"),Right)&&ReadBeamAxis(*StateManager,TEXT("Get Movement Input Y"),Forward);
    FPWGv3AstBeamRead Read;
    const bool bRead=Axes&&Hooks.Beam(*P,Right,Forward,Read)&&Read.bReady;
    int64 State=INDEX_NONE;UEnum* Enum=nullptr;
    const bool bState=ReadBeamState(*StateManager,State,Enum);
    if(GFrameCounter%60==0)UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_ROUTE pawn=%s role=%d walk=%d axes=%d ready=%d support=%d enter=%d end=%d state_ok=%d state=%lld right=%.3f forward=%.3f"),
        *GetNameSafe(P),int32(P->GetLocalRole()),int32(bWalk),int32(Axes),int32(bRead),int32(Read.bSupported),int32(Read.bCanEnter),int32(Read.bAtEnd),int32(bState),(long long)State,Right,Forward);
    if(!bRead||!bState)return true;
    const auto Ground=Enum->GetValueByNameString(TEXT("NewEnumerator0"));
    const auto Beam=Enum->GetValueByNameString(TEXT("NewEnumerator14"));
    // The automatic check also releases Beam if the old movement dispatch
    // skips BeamMovement. Keep the existing native movement owner.
    const auto Transition=BeamTransition(Read,State==Ground,State==Beam,bWalk);
    if(State==Beam){
        if(Transition==EAstBeamTransition::Exit){
            const bool Ok=SetVerifiedBeamState(*StateManager,Enum,State,Ground);
            UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_TRANSITION pawn=%s role=%d kind=exit support=%d end=%d ok=%d"),*GetNameSafe(P),int32(P->GetLocalRole()),int32(Read.bSupported),int32(Read.bAtEnd),int32(Ok));
        }else if(bWalk)Direction=Read.Direction;
        return true;
    }
    if(Transition==EAstBeamTransition::Enter){
        const bool Ok=SetVerifiedBeamState(*StateManager,Enum,State,Beam);
        UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_TRANSITION pawn=%s role=%d kind=enter support=1 ok=%d"),*GetNameSafe(P),int32(P->GetLocalRole()),int32(Ok));
    }
    return true;
}
bool UPWGv3AstBlueprintBridge::ReadNativeAstVisual(UAnimInstance* Anim,FPWGv3AstVisual& Visual) {
    using namespace pwg::traversal;
    Visual={};
    if(!IsInGameThread()||!IsValid(Anim))return false;
    const APawn* P=Anim->TryGetPawnOwner();
    FPWGv3AstVisual Candidate;
    // Visual ownership is independent of the legacy gameplay/RPC guard.
    // The existing owner returns true also for a cleared sample.
    if(!P||!OwnerToken||!Hooks.Visual||!Hooks.Visual(*P,Candidate))return false;
    const auto* Mesh=Anim->GetSkelMeshComponent();
    if(!Mesh||Mesh->IsRunningParallelEvaluation()||
       !Candidate.bValid||!FMath::IsFinite(Candidate.IKWeight)||Candidate.IKWeight<0.f||Candidate.IKWeight>1.f||
       !ValidTransform(Candidate.ClimbPoint)||!ValidTransform(Candidate.ClimbStartPoint)||
       !MatchesNativeVisualMontage(*Anim,*P,Candidate))return true;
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
UEnum* EnumType(FProperty* Prop){
    if(auto* E=CastField<FEnumProperty>(Prop))return E->GetEnum();
    if(auto* B=CastField<FByteProperty>(Prop))return B->Enum;
    return nullptr;
}
int64 EnumNamed(FProperty* Prop,const TCHAR* Name){
    auto* E=EnumType(Prop);return E?E->GetValueByNameString(Name):INDEX_NONE;
}
int64 EnumRead(FProperty* Prop,UAnimInstance* Anim){
    if(auto* E=CastField<FEnumProperty>(Prop))
        return E->GetUnderlyingProperty()->GetSignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(Anim));
    if(auto* B=CastField<FByteProperty>(Prop))return B->GetPropertyValue_InContainer(Anim);
    return INDEX_NONE;
}
#include "NativeAstRigWitness.inl"
void ObserveNativeContactTrace(UAnimInstance* Anim,const FPWGv3AstVisual& Visual){
    const auto* Mesh=Anim->GetSkelMeshComponent();
    const auto* Main=Mesh?Mesh->GetAnimInstance():nullptr;
    if(Mesh&&Main&&!Mesh->IsRunningParallelEvaluation()){
        const auto H=Visual.ClimbPoint.GetLocation();
        const auto LH=Mesh->GetSocketLocation(TEXT("hand_l")),RH=Mesh->GetSocketLocation(TEXT("hand_r"));
        const auto LF=Mesh->GetSocketLocation(TEXT("foot_l")),RF=Mesh->GetSocketLocation(TEXT("foot_r"));
        // CP39: sample the real distal chains and the same complex trace
        // channel as CR_ParkourIK. Opt-in evidence only, no pose mutation.
        const auto Forward=Visual.ClimbPoint.GetRotation().RotateVector(FVector::ForwardVector);
        const auto Channel=UEngineTypes::ConvertToCollisionChannel(TraceTypeQuery1);
        FCollisionQueryParams Params(SCENE_QUERY_STAT(PWG040HandContact),true,Anim->TryGetPawnOwner());
        FHitResult Top,Wall;
        const auto* World=Mesh->GetWorld();
        const auto Above=H+Forward*1.0;
        const auto Below=H-FVector(0,0,1.0);
        const bool bTop=World&&World->LineTraceSingleByChannel(Top,Above+FVector(0,0,25),Above-FVector(0,0,25),Channel,Params);
        const bool bWall=World&&World->LineTraceSingleByChannel(Wall,Below-Forward*25.0,Below+Forward*25.0,Channel,Params);
        UE_LOG(LogTemp,Display,TEXT("GP040_AST_CONTACT_SURFACE pawn=%s frame=%llu state=%u anchor=%s forward=%s top=%d top_pos=%s top_normal=%s top_component=%s wall=%d wall_pos=%s wall_normal=%s wall_component=%s"),
            *GetNameSafe(Anim->TryGetPawnOwner()),(unsigned long long)GFrameCounter,unsigned(Visual.ParkourState),
            *H.ToString(),*Forward.ToString(),int32(bTop),*Top.ImpactPoint.ToString(),*Top.ImpactNormal.ToString(),*GetNameSafe(Top.GetComponent()),
            int32(bWall),*Wall.ImpactPoint.ToString(),*Wall.ImpactNormal.ToString(),*GetNameSafe(Wall.GetComponent()));
        // Actual distal foot samples at their own height, on the same
        // native body as the validated anchor. A bone-to-plane distance
        // alone is not proof of shoe/skin contact.
        if(Visual.bAttached&&Visual.WitnessBody&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040RigWitness"))){
            const auto* Support=Wall.GetComponent();
            const bool bNativeSupport=bWall&&IsValid(Support)&&Support->ComponentHasTag(TEXT("PWGv3AstNativeBodyQuery"));
            const auto Up=Visual.ClimbPoint.GetRotation().RotateVector(FVector::UpVector);
            for(const TCHAR* Name:{TEXT("foot_l"),TEXT("ball_l"),TEXT("foot_r"),TEXT("ball_r")}){
                const FName Bone(Name);
                const bool bBone=Mesh->GetBoneIndex(Bone)!=INDEX_NONE;
                const auto P=bBone?Mesh->GetSocketLocation(Bone):FVector::ZeroVector;
                const auto At=H+Up*FVector::DotProduct(P-H,Up)+FVector(0,P.Y-H.Y,0);
                FHitResult Hit;
                const bool bHit=bBone&&bNativeSupport&&World&&World->LineTraceSingleByChannel(
                    Hit,At-Forward*35.,At+Forward*35.,Channel,Params);
                const bool bSame=bHit&&Hit.GetComponent()==Support&&FVector::DotProduct(Hit.ImpactNormal,Wall.ImpactNormal)>.98;
                const double Signed=bSame?FVector::DotProduct(P-Hit.ImpactPoint,Hit.ImpactNormal):0.;
                UE_LOG(LogTemp,Display,TEXT("GP040_AST_FOOT_SURFACE pawn=%s frame=%llu limb=%s body=%llu bone_valid=%d support_valid=%d hit=%d same_surface=%d bone_world=%s hit_world=%s normal=%s component=%s signed_valid=%d signed_cm=%.6f"),
                    *GetNameSafe(Anim->TryGetPawnOwner()),(unsigned long long)GFrameCounter,Name,(unsigned long long)Visual.WitnessBody,
                    int32(bBone),int32(bNativeSupport),int32(bHit),int32(bSame),*P.ToString(),*Hit.ImpactPoint.ToString(),
                    *Hit.ImpactNormal.ToString(),*GetNameSafe(Hit.GetComponent()),int32(bSame),Signed);
            }
        }
        for(int32 I=0;I<Mesh->GetNumBones();++I){
            const FName Bone=Mesh->GetBoneName(I);
            const FString BoneName=Bone.ToString();
            if(!(BoneName.Contains(TEXT("thumb"))||BoneName.Contains(TEXT("index"))||BoneName.Contains(TEXT("middle"))||
                 BoneName.Contains(TEXT("ring"))||BoneName.Contains(TEXT("pinky"))||BoneName.Contains(TEXT("little"))))continue;
            const auto Position=Mesh->GetSocketLocation(Bone);
            const auto Delta=Position-H;
            UE_LOG(LogTemp,Display,TEXT("GP040_AST_CONTACT_BONE pawn=%s frame=%llu state=%u bone=%s pos=%s inward_cm=%.3f above_cm=%.3f"),
                *GetNameSafe(Anim->TryGetPawnOwner()),(unsigned long long)GFrameCounter,unsigned(Visual.ParkourState),*BoneName,*Position.ToString(),
                FVector::DotProduct(Delta,Forward),Delta.Z);
        }
        UE_LOG(LogTemp,Display,TEXT("GP040_AST_IK_TRACE pawn=%s frame=%llu state=%u lh=%.3f rh=%.3f lf=%.3f rf=%.3f main_lh=%.3f main_rh=%.3f main_lf=%.3f main_rf=%.3f hands_present=%d feet_present=%d lh_pos=%s rh_pos=%s lf_pos=%s rf_pos=%s target=%s mesh=%s"),
            *GetNameSafe(Anim->TryGetPawnOwner()),(unsigned long long)GFrameCounter,unsigned(Visual.ParkourState),
            Anim->GetCurveValue(TEXT("LeftHandIK")),Anim->GetCurveValue(TEXT("RightHandIK")),Anim->GetCurveValue(TEXT("LeftFootIK")),Anim->GetCurveValue(TEXT("RightFootIK")),
            Main->GetCurveValue(TEXT("LeftHandIK")),Main->GetCurveValue(TEXT("RightHandIK")),Main->GetCurveValue(TEXT("LeftFootIK")),Main->GetCurveValue(TEXT("RightFootIK")),
            int32(Mesh->GetBoneIndex(TEXT("hand_l"))!=INDEX_NONE&&Mesh->GetBoneIndex(TEXT("hand_r"))!=INDEX_NONE),
            int32(Mesh->GetBoneIndex(TEXT("foot_l"))!=INDEX_NONE&&Mesh->GetBoneIndex(TEXT("foot_r"))!=INDEX_NONE),
            *LH.ToString(),*RH.ToString(),*LF.ToString(),*RF.ToString(),*H.ToString(),*Mesh->GetComponentTransform().ToString());
    }
}
enum class EAstIKPolicy:uint8 { Refused, Disabled, Constant, Dynamic, FromTo };
EAstIKPolicy NativeIKPolicy(const FString& In,const FString& State,const FPWGv3AstVisual& V){
    if(!V.bValid||!FMath::IsFinite(V.IKWeight)||V.IKWeight<0.f||V.IKWeight>1.f)
        return EAstIKPolicy::Refused;
    if(V.IKWeight==0.f)return EAstIKPolicy::Disabled;
    const bool Dynamic=State==TEXT("NewEnumerator1")||State==TEXT("NewEnumerator11");
    // Authored Set Parkour State assigns current ledge + dynamic type
    // on attached states irrespective of the preceding action.
    if(V.bAttached&&Dynamic)return EAstIKPolicy::Dynamic;
    if(In==TEXT("NewEnumerator4"))return Dynamic?EAstIKPolicy::Dynamic:EAstIKPolicy::Constant;
    // Authored Hop branch first copies the held transform, then selects
    // FromTo IK (type 2) and the destination. Require exact source proof.
    if(In==TEXT("NewEnumerator6")&&State==In&&V.bHasClimbStartPoint&&
       !V.bAttached&&pwg::traversal::ValidTransform(V.ClimbStartPoint))
        return EAstIKPolicy::FromTo;
    return EAstIKPolicy::Refused;
}
// CP13: local, transient input to the ORIGINAL rig. No graph/mesh
// writes outside the existing native AST update owner.
// DEC065: R07 proves the original rig's target is already correct on
// first Attached, but Alpha Interpolate's retained work memory displaces
// both hand controls. Reinitialize that original local rig instance at the
// exact VaultToBraced zero-weight -> dynamic handoff, before evaluation.
// This uses UE's normal next-execution initialization (no forced solve,
// no change to the rig graph, target, weight, motor or montage clock).
bool Vault5Handoff(const UAnimInstance& Anim,const FPWGv3AstVisual& V,int64 Old,double OldWeight,EAstIKPolicy Policy){
    if(!V.bValid||!V.bAttached||V.IKWeight!=1.f||OldWeight!=0.||Old!=V.ApproachState||
       V.ApproachState!=4||V.ParkourState!=3||V.ClimbStyle!=0||Policy!=EAstIKPolicy::Dynamic||
       !V.WitnessPlayer||!V.WitnessPawnEpoch||!V.WitnessSequence||!V.WitnessTx||V.WitnessBody)return false;
    const auto* Mesh=Anim.GetSkelMeshComponent();
    auto* Main=Mesh?Mesh->GetAnimInstance():nullptr;
    const auto* Instance=Main?Main->GetMontageInstanceForID(V.MontageInstanceId):nullptr;
    constexpr TCHAR Vault5Asset[]=TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/ToClimb/M_Neutral_Traversal_VaultToBraced_1_0_stand_F_Lfoot_Montage.M_Neutral_Traversal_VaultToBraced_1_0_stand_F_Lfoot_Montage");
    return Instance&&IsValid(Instance->Montage.Get())&&Instance->Montage->GetPathName()==Vault5Asset;
}
void RequestVault5RigHandoff(UAnimInstance& Anim,const FPWGv3AstVisual& V){
    const FStructProperty* Node=nullptr;const void* NodeData=nullptr;
    auto* Rig=OriginalRigInstance(Anim,Node,NodeData);
    const auto* Init=IsValid(Rig)?NativeGetter(Rig->GetClass(),TEXT("RequestInit"),0):nullptr;
    const bool bReady=Init&&Init->ParmsSize==0&&Init->HasAnyFunctionFlags(FUNC_BlueprintCallable);
    if(bReady)Rig->ProcessEvent(const_cast<UFunction*>(Init),nullptr);
    UE_LOG(LogTemp,Display,TEXT("GP040_VAULT5_IK_HANDOFF pawn=%s sequence=%llu tick=%llu requested=%d"),
        *GetNameSafe(Anim.TryGetPawnOwner()),(unsigned long long)V.WitnessSequence,(unsigned long long)V.WitnessTick,int32(bReady));
}
bool NativeFootOutputScope(const FPWGv3AstVisual& V,EAstIKPolicy Policy){
    return V.bValid&&V.bAttached&&V.IKWeight==1.f&&V.ClimbStyle==0&&Policy==EAstIKPolicy::Dynamic;
}
bool SetNativeFootRigOutput(UAnimInstance& Anim,bool bEnable){
    const FStructProperty* Node=nullptr;const void* NodeData=nullptr;
    auto* Rig=OriginalRigInstance(Anim,Node,NodeData);
    auto* Gate=IsValid(Rig)?FindFProperty<FBoolProperty>(Rig->GetClass(),TEXT("PWGv3PreserveFootIK")):nullptr;
    if(!Gate)return false;
    Gate->SetPropertyValue_InContainer(Rig,bEnable);
    return Gate->GetPropertyValue_InContainer(Rig)==bEnable;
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
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040RigWitness")))CancelPendingRigWitness(*Anim);
    if(auto* Mesh=Anim->GetSkelMeshComponent();!Mesh||Mesh->IsRunningParallelEvaluation()){
        FPWGv3AstVisual Ignored;
        const auto* P=Anim->TryGetPawnOwner();
        return P&&pwg::traversal::OwnerToken&&pwg::traversal::Hooks.Visual&&pwg::traversal::Hooks.Visual(*P,Ignored);
    }
    // Clear on every safe original IK update before all early returns.
    SetNativeFootRigOutput(*Anim,false);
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
    auto* State=FindFProperty<FProperty>(Anim->GetClass(),TEXT("Parkour State"));
    const auto Old=EnumRead(State,Anim);
    if(!Visual.bValid){
        const auto Neutral=EnumNamed(State,TEXT("NewEnumerator0"));
        if(Neutral>=0&&Neutral<=255&&CanSetEnum(State,uint8(Neutral))){
            SetEnum(State,Anim,uint8(Neutral));
            if(Old!=Neutral)UE_LOG(LogTemp,Display,TEXT("GP040_AST_IK_CLEAR pawn=%s state=%lld"),*GetNameSafe(Anim->TryGetPawnOwner()),Neutral);
        }
        SetWeight(0.f);return true;
    }
    auto* Enum=EnumType(State);
    if(!Point||!Enum||!CanSetEnum(State,Visual.ParkourState)||!CanSetEnum(State,Visual.ApproachState)){SetWeight(0.f);return true;}
    const auto InName=Enum->GetNameStringByValue(Visual.ApproachState);
    const auto Name=Enum->GetNameStringByValue(Visual.ParkourState);
    const auto Policy=NativeIKPolicy(InName,Name,Visual);
    if(Policy==EAstIKPolicy::Disabled){
        SetEnum(State,Anim,Visual.ParkourState);SetWeight(0.f);return true;
    }
    if(Policy==EAstIKPolicy::Refused){
        if(Old!=Visual.ParkourState)UE_LOG(LogTemp,Warning,TEXT("GP040_AST_IK_REFUSED pawn=%s in=%s state=%s"),*GetNameSafe(Anim->TryGetPawnOwner()),*InName,*Name);
        SetWeight(0.f);return true;
    }
    auto* StartPoint=Policy==EAstIKPolicy::FromTo?TransformField(Anim,TEXT("Climb Start Point Transform")):nullptr;
    if(Policy==EAstIKPolicy::FromTo&&!StartPoint){SetWeight(0.f);return true;}
    const TCHAR* IKName=Policy==EAstIKPolicy::FromTo?TEXT("NewEnumerator2"):
        Policy==EAstIKPolicy::Dynamic?TEXT("NewEnumerator1"):TEXT("NewEnumerator0");
    TArray<TPair<FProperty*,uint8>> Types;
    for(const TCHAR* Field:{TEXT("Left Hand IK Type"),TEXT("Right Hand IK Type"),TEXT("Left Foot IK Type"),TEXT("Right Foot IK Type")}){
        auto* Prop=FindFProperty<FProperty>(Anim->GetClass(),Field);
        const auto Value=EnumNamed(Prop,IKName);
        if(Value<0||Value>255||!CanSetEnum(Prop,uint8(Value))){SetWeight(0.f);return true;}
        Types.Emplace(Prop,uint8(Value));
    }
    const bool bFinalizeWitness=Visual.bAttached&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040RigWitness"));
    const double OldWeight=Weight->GetFloatingPointPropertyValue(Weight->ContainerPtrToValuePtr<void>(Anim));
    if(Vault5Handoff(*Anim,Visual,Old,OldWeight,Policy))RequestVault5RigHandoff(*Anim,Visual);
    // Commit both validated transforms before enabling the original rig.
    if(StartPoint)*StartPoint->ContainerPtrToValuePtr<FTransform>(Anim)=Visual.ClimbStartPoint;
    *Point->ContainerPtrToValuePtr<FTransform>(Anim)=Visual.ClimbPoint;
    SetEnum(State,Anim,Visual.ParkourState);
    for(const auto& P:Types)SetEnum(P.Key,Anim,P.Value);
    SetWeight(Visual.IKWeight);
    if(NativeFootOutputScope(Visual,Policy))SetNativeFootRigOutput(*Anim,true);
    if(bFinalizeWitness)ArmNativeRigWitness(*Anim,Visual);
    if(!bFinalizeWitness&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040IKTrace"))&&
       (Old!=Visual.ParkourState||GFrameCounter%30==0))ObserveNativeContactTrace(Anim,Visual);
    if(Old!=Visual.ParkourState)
        UE_LOG(LogTemp,Display,TEXT("GP040_AST_IK_APPLIED pawn=%s role=%d state=%s value=%u ik=%s types=4 weight=%.2f point=%s"),
            *GetNameSafe(Anim->TryGetPawnOwner()),int32(Anim->TryGetPawnOwner()->GetLocalRole()),*Name,
            unsigned(Visual.ParkourState),IKName,Visual.IKWeight,*Visual.ClimbPoint.GetLocation().ToString());
    return true;
}
void UPWGv3AstBlueprintBridge::UpdateNativeAstLayer(UAnimInstance* Anim) {
    using namespace pwg::traversal;
    constexpr TCHAR ClassPath[]=TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourSystemLayer.ABP_ParkourSystemLayer_C");
    if(!IsAstAnimClass(Anim,ClassPath))return;
    auto* Mesh=Anim->GetSkelMeshComponent();if(!Mesh||Mesh->IsRunningParallelEvaluation())return;
    FPWGv3AstVisual Visual;
    if(!ReadNativeAstVisual(Anim,Visual))return;
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FarHop"))){
        // Original layer drives Reach Alpha itself in thread-safe Update
        // Reach Values. Never write that output or manufacture readiness.
        auto* Try=FindFProperty<FBoolProperty>(Anim->GetClass(),TEXT("Try Reach Ledge"));
        auto* Degree=FindFProperty<FNumericProperty>(Anim->GetClass(),TEXT("Reach Degree"));
        if(Try&&Degree&&Degree->IsFloatingPoint()){
            const bool Reach=Visual.bValid&&Visual.ReachSequence&&FMath::IsFinite(Visual.ReachDegree);
            Try->SetPropertyValue_InContainer(Anim,Reach);
            if(Reach)Degree->SetFloatingPointPropertyValue(Degree->ContainerPtrToValuePtr<void>(Anim),Visual.ReachDegree);
        }
    }
    auto* State=FindFProperty<FProperty>(Anim->GetClass(),TEXT("ParkourState"));
    auto* Style=FindFProperty<FProperty>(Anim->GetClass(),TEXT("Climb Style"));
    const auto Old=EnumRead(State,Anim);
    if(!Visual.bValid){
        // Beam is an original locomotion state, not a held catch montage.
        // Do not clear the original graph just because no catch is active.
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredBeam"))){
            auto* Pawn=Anim->TryGetPawnOwner();
            TArray<UActorComponent*> Components;if(Pawn)Pawn->GetComponents(Components);
            UActorComponent* Manager=nullptr;
            for(auto* C:Components)if(IsBeamStateManager(C)){if(Manager){Manager=nullptr;break;}Manager=C;}
            int64 Current=INDEX_NONE;UEnum* Enum=nullptr;
            const auto Beam=EnumNamed(State,TEXT("NewEnumerator14"));
            // Local original setter owns gameplay. A remote presentation
            // reads the actual independently verified native support only;
            // it never calls the gameplay setter or sends an RPC.
            FPWGv3AstBeamRead Remote;
            const bool Local=Pawn&&Pawn->IsLocallyControlled();
            const bool bBeam=Local?
                (Manager&&ReadBeamState(*Manager,Current,Enum)&&Current==Enum->GetValueByNameString(TEXT("NewEnumerator14"))):
                (Pawn&&Hooks.BeamPresentation&&Hooks.BeamPresentation(*Pawn,Remote)&&Remote.bReady&&Remote.bSupported&&Remote.bCanEnter);
            if(bBeam&&Beam>=0&&Beam<=255&&CanSetEnum(State,uint8(Beam))){
                SetEnum(State,Anim,uint8(Beam));
                if(Old!=Beam)UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_LAYER pawn=%s role=%d state=%lld"),*GetNameSafe(Pawn),int32(Pawn->GetLocalRole()),(long long)Beam);
                return;
            }
        }
        const auto Neutral=EnumNamed(State,TEXT("NewEnumerator0"));
        if(Neutral>=0&&Neutral<=255&&CanSetEnum(State,uint8(Neutral))){
            SetEnum(State,Anim,uint8(Neutral));
            if(Old!=Neutral)UE_LOG(LogTemp,Display,TEXT("GP040_AST_LAYER_CLEAR pawn=%s state=%lld"),*GetNameSafe(Anim->TryGetPawnOwner()),Neutral);
        }
        return;
    }
    if(!CanSetEnum(State,Visual.ParkourState)||!CanSetEnum(Style,Visual.ClimbStyle))return;
    SetEnum(State,Anim,Visual.ParkourState);
    SetEnum(Style,Anim,Visual.ClimbStyle);
    if(Old!=Visual.ParkourState)
        UE_LOG(LogTemp,Display,TEXT("GP040_AST_LAYER_APPLIED pawn=%s role=%d state=%u name=%s style=%u"),
            *GetNameSafe(Anim->TryGetPawnOwner()),int32(Anim->TryGetPawnOwner()->GetLocalRole()),
            unsigned(Visual.ParkourState),*EnumType(State)->GetNameStringByValue(Visual.ParkourState),unsigned(Visual.ClimbStyle));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Traversal/NativeMontagePresentation.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040NativeHopIKPolicy,"PWGv3.GP040.C03.NativeHopIKPolicy",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040NativeHopIKPolicy::RunTest(const FString&){
    // Use the actual original linked graph schema; no fabricated owner,
    // instance creation, AnimBP writes or claimed live pose acceptance.
    auto* Class=LoadObject<UClass>(nullptr,TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourIK.ABP_ParkourIK_C"));
    if(!TestNotNull(TEXT("Original IK graph class"),Class))return false;
    auto* Enum=EnumType(FindFProperty<FProperty>(Class,TEXT("Parkour State")));
    if(!TestNotNull(TEXT("Original parkour enum"),Enum))return false;
    const auto Hop=Enum->GetValueByNameString(TEXT("NewEnumerator6"));
    if(!TestEqual(TEXT("Actual native Hop chooser InState"),Hop,int64(7)))return false;
    const auto Attached=Enum->GetValueByNameString(TEXT("NewEnumerator1"));
    if(!TestEqual(TEXT("Actual native attached OutState"),Attached,int64(3)))return false;
    for(const TCHAR* Field:{TEXT("Climb Point Transform"),TEXT("Climb Start Point Transform")}){
        auto* P=FindFProperty<FStructProperty>(Class,Field);
        if(!TestTrue(TEXT("Original transform field"),P&&P->Struct==TBaseStructure<FTransform>::Get()))return false;
    }
    for(const TCHAR* Field:{TEXT("Left Hand IK Type"),TEXT("Right Hand IK Type"),TEXT("Left Foot IK Type"),TEXT("Right Foot IK Type")}){
        auto* P=FindFProperty<FProperty>(Class,Field);
        for(const TCHAR* Name:{TEXT("NewEnumerator0"),TEXT("NewEnumerator1"),TEXT("NewEnumerator2")}){
            const auto I=EnumNamed(P,Name);
            if(!TestTrue(TEXT("Actual authored IK enum literal"),I>=0&&I<=255&&CanSetEnum(P,uint8(I))))return false;
        }
    }
    const auto H=Enum->GetNameStringByValue(Hop),A=Enum->GetNameStringByValue(Attached);
    const FString Catch=TEXT("NewEnumerator4"),Run=TEXT("NewEnumerator3");
    FPWGv3AstVisual V;V.bValid=true;V.IKWeight=1.f;
    V.ClimbPoint=FTransform(FQuat::Identity,FVector(210,0,330));
    V.ClimbStartPoint=FTransform(FQuat::Identity,FVector(210,0,240));
    auto Is=[&](const FString& In,const FString& State,EAstIKPolicy Wanted){return NativeIKPolicy(In,State,V)==Wanted;};
    TestTrue(TEXT("Catch approach unchanged"),Is(Catch,Catch,EAstIKPolicy::Constant));
    TestTrue(TEXT("Catch attached unchanged"),Is(Catch,A,EAstIKPolicy::Dynamic));
    TestTrue(TEXT("Hop source absent refuses"),Is(H,H,EAstIKPolicy::Refused));
    V.bHasClimbStartPoint=true;
    TestTrue(TEXT("Actual Hop from-to source+destination"),Is(H,H,EAstIKPolicy::FromTo));
    V.ClimbStartPoint=FTransform(FRotator(0,180,0),FVector(110,0,240));
    TestTrue(TEXT("Opposite-facing validated BackHop source"),Is(H,H,EAstIKPolicy::FromTo));
    V.ClimbStartPoint.SetScale3D(FVector(2,2,2));
    TestTrue(TEXT("Malformed source refuses"),Is(H,H,EAstIKPolicy::Refused));
    V.ClimbStartPoint.SetScale3D(FVector::OneVector);
    V.bHasClimbStartPoint=false;
    TestTrue(TEXT("Unproven terminal state refuses non-Catch"),Is(H,A,EAstIKPolicy::Refused));
    V.bAttached=true;
    TestTrue(TEXT("Exact attached Hop restores dynamic IK without predecessor"),Is(H,A,EAstIKPolicy::Dynamic));
    TestTrue(TEXT("Unknown active nonterminal state refuses"),Is(Run,Run,EAstIKPolicy::Refused));
    V.IKWeight=0.f;
    TestTrue(TEXT("Zero IK weight does not project any targets"),Is(Run,Run,EAstIKPolicy::Disabled));
    V.bValid=false;
    TestTrue(TEXT("Invalid visual refuses"),Is(H,A,EAstIKPolicy::Refused));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040MovingRigWitnessIdentity,"PWGv3.GP040.C03.MovingRigWitnessIdentity",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040MovingRigWitnessIdentity::RunTest(const FString&){
    FPWGv3AstVisual A;A.bValid=true;A.bAttached=true;A.IKWeight=1.f;
    A.WitnessPlayer=257;A.WitnessPawnEpoch=2;A.WitnessSequence=1;A.WitnessTick=688;
    A.WitnessTx=2;A.WitnessBody=4;A.MontageInstanceId=2;A.MontagePosition=1.666667;
    A.ClimbPoint=FTransform(FRotator(0,0,1),FVector(649,0,230));
    auto B=A;B.ClimbPoint=FTransform(FRotator(0,0,2),FVector(651,0,230));++B.WitnessTick;
    TestTrue(TEXT("Moving anchor retains same witness owner; not same world sample"),SameRigWitnessOwner(A,B));
    B=A;++B.WitnessTx;TestFalse(TEXT("TX change refuses old witness"),SameRigWitnessOwner(A,B));
    B=A;++B.WitnessBody;TestFalse(TEXT("Body change refuses old witness"),SameRigWitnessOwner(A,B));
    B=A;++B.WitnessPawnEpoch;TestFalse(TEXT("Pawn replacement refuses old witness"),SameRigWitnessOwner(A,B));
    B=A;++B.WitnessPlayer;TestFalse(TEXT("Player replacement refuses old witness"),SameRigWitnessOwner(A,B));
    B=A;++B.WitnessSequence;TestFalse(TEXT("Successor refuses old witness"),SameRigWitnessOwner(A,B));
    B=A;++B.MontageInstanceId;TestFalse(TEXT("Montage replacement refuses old witness"),SameRigWitnessOwner(A,B));
    B=A;B.bAttached=false;TestFalse(TEXT("Release refuses old witness"),SameRigWitnessOwner(A,B));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040NativeFootRigOutputScope,"PWGv3.GP040.C03.NativeFootRigOutputScope",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040NativeFootRigOutputScope::RunTest(const FString&){
    FPWGv3AstVisual V;V.bValid=true;V.bAttached=true;V.IKWeight=1.f;V.ClimbStyle=0;
    TestTrue(TEXT("Attached native Braced dynamic full weight"),NativeFootOutputScope(V,EAstIKPolicy::Dynamic));
    auto B=V;B.bValid=false;TestFalse(TEXT("Invalid or released owner"),NativeFootOutputScope(B,EAstIKPolicy::Dynamic));
    B=V;B.bAttached=false;TestFalse(TEXT("Approach or release"),NativeFootOutputScope(B,EAstIKPolicy::Dynamic));
    B=V;B.ClimbStyle=1;TestFalse(TEXT("Free style"),NativeFootOutputScope(B,EAstIKPolicy::Dynamic));
    B=V;B.IKWeight=0.f;TestFalse(TEXT("Zero weight"),NativeFootOutputScope(B,EAstIKPolicy::Dynamic));
    B=V;B.IKWeight=.5f;TestFalse(TEXT("Partial weight"),NativeFootOutputScope(B,EAstIKPolicy::Dynamic));
    TestFalse(TEXT("Constant"),NativeFootOutputScope(V,EAstIKPolicy::Constant));
    TestFalse(TEXT("FromTo"),NativeFootOutputScope(V,EAstIKPolicy::FromTo));
    TestFalse(TEXT("Refused"),NativeFootOutputScope(V,EAstIKPolicy::Refused));
    TestFalse(TEXT("Disabled"),NativeFootOutputScope(V,EAstIKPolicy::Disabled));
    auto* Rig=LoadObject<UClass>(nullptr,OriginalRigClass);
    if(!TestNotNull(TEXT("Original CR_ParkourIK generated class"),Rig))return false;
    auto* Gate=FindFProperty<FBoolProperty>(Rig,TEXT("PWGv3PreserveFootIK"));
    if(!TestNotNull(TEXT("Actual original rig member (asset edit required)"),Gate))return false;
    auto* CDO=Rig->GetDefaultObject();
    TestTrue(TEXT("Original asset default false"),CDO&&!Gate->GetPropertyValue_InContainer(CDO));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040OriginalRigWitnessSchema,"PWGv3.GP040.C03.OriginalRigWitnessSchema",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040OriginalRigWitnessSchema::RunTest(const FString&){
    // Actual authored classes; no fabricated rig, no owner or pose writes.
    auto* Anim=LoadObject<UClass>(nullptr,TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourIK.ABP_ParkourIK_C"));
    auto* Rig=LoadObject<UClass>(nullptr,OriginalRigClass);
    if(!TestTrue(TEXT("Actual original graph and rig classes"),Anim&&Rig))return false;
    auto* Node=OriginalRigNodeField(Anim);
    if(!TestNotNull(TEXT("Unique original Control Rig node"),Node))return false;
    auto* Instance=FindFProperty<FObjectPropertyBase>(Node->Struct,TEXT("ControlRig"));
    if(!TestTrue(TEXT("Actual node rig instance property"),Instance&&Instance->PropertyClass&&Rig->IsChildOf(Instance->PropertyClass)))return false;
    auto* Get=NativeGetter(Rig,TEXT("GetHierarchy"),1);
    auto* Ret=Get?CastField<FObjectPropertyBase>(Get->GetReturnProperty()):nullptr;
    FRigWitnessSchema Schema;
    if(!TestTrue(TEXT("Native read-only hierarchy schema"),Ret&&Schema.Read(Ret->PropertyClass)))return false;
    auto* Point=FindFProperty<FStructProperty>(Rig,TEXT("Climb Point Transform"));
    if(!TestTrue(TEXT("Exact original rig target transform"),Point&&Point->Struct==TBaseStructure<FTransform>::Get()))return false;
    for(const TCHAR* Field:{TEXT("Left Hand Target Point"),TEXT("Right Hand Target Point"),TEXT("Left Foot Target Point"),TEXT("Right Foot Target Point")}){
        auto* P=FindFProperty<FStructProperty>(Rig,Field);
        if(!TestTrue(TEXT("Exact original target vector"),P&&P->Struct==TBaseStructure<FVector>::Get()))return false;
    }
    for(const TCHAR* Field:{TEXT("LeftHandCurve"),TEXT("RightHandCurve"),TEXT("LeftFootCurve"),TEXT("RightFootCurve")}){
        auto* P=FindFProperty<FNumericProperty>(Rig,Field);
        if(!TestTrue(TEXT("Original limb curve input"),P&&P->IsFloatingPoint()))return false;
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040NativeVisualMontageIdentity,"PWGv3.GP040.C03.NativeVisualMontageIdentity",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040NativeVisualMontageIdentity::RunTest(const FString&){
    using namespace pwg::traversal;
#define VIS_ID(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* GIClass=LoadObject<UClass>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    auto* PawnClass=LoadObject<UClass>(nullptr,TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"));
    auto* Asset=LoadObject<UAnimMontage>(nullptr,TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Catch/M_Neutral_Traversal_Catch_Climb_high_stand_Montage.M_Neutral_Traversal_Catch_Climb_high_stand_Montage"));
    VIS_ID(GEngine&&GIClass&&PawnClass&&Asset&&Asset->GetPlayLength()>0.);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);VIS_ID(Scene);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);GEngine->DestroyWorldContext(Scene);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pawn=Scene->SpawnActor<APawn>(PawnClass,FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    VIS_ID(Pawn&&!Pawn->HasActorBegunPlay()&&!Pawn->GetController());
    USkeletalMeshComponent* Mesh=nullptr;UAnimInstance* IK=nullptr;UAnimInstance* Layer=nullptr;
    TInlineComponentArray<USkeletalMeshComponent*> Meshes(Pawn);
    for(auto* M:Meshes){
        if(!IsValid(M)||!M->GetAnimInstance())continue;
        UAnimInstance* I=nullptr;UAnimInstance* L=nullptr;
        for(auto* Link:static_cast<const USkeletalMeshComponent*>(M)->GetLinkedAnimInstances()){
            if(IsAstAnimClass(Link,TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourIK.ABP_ParkourIK_C"))){VIS_ID(!I);I=Link;}
            if(IsAstAnimClass(Link,TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourSystemLayer.ABP_ParkourSystemLayer_C"))){VIS_ID(!L);L=Link;}
        }
        if(I&&L){VIS_ID(!Mesh);Mesh=M;IK=I;Layer=L;}
    }
    VIS_ID(Mesh&&IK&&Layer&&IK->IsInitialized()&&Layer->IsInitialized());
    auto* Main=Mesh->GetAnimInstance();VIS_ID(Main&&Main->IsInitialized()&&!Mesh->IsRunningParallelEvaluation());
    FNativeMontagePresentation Presentation;
    ClipSample Sample;Sample.scope={1,2,3,4};Sample.action=94;Sample.asset=94;Sample.assetRevision=1;
    Sample.section=1;Sample.simTick=100;Sample.length=Asset->GetPlayLength();Sample.position=Sample.length*.2;
    ClipUpdate Applied;
    VIS_ID(Presentation.Publish(Main,Asset,1,Sample,SampleKind::Correction,1.f,Applied)==EClipPublish::Published);
    FPWGv3AstVisual V;V.bValid=true;V.MontageInstanceId=Presentation.InstanceId();V.MontagePosition=Sample.position;
    VIS_ID(MatchesNativeVisualMontage(*IK,*Pawn,V));VIS_ID(MatchesNativeVisualMontage(*Layer,*Pawn,V));
    // No installation of fake owner callback; these are presentation-only
    // identity negatives, not a fabricated live grip.
    auto* Unlinked=NewObject<UAnimInstance>(Mesh);
    VIS_ID(Unlinked&&!MatchesNativeVisualMontage(*Unlinked,*Pawn,V));
    auto Wrong=V;Wrong.MontageInstanceId=INDEX_NONE;VIS_ID(!MatchesNativeVisualMontage(*IK,*Pawn,Wrong));
    Wrong=V;Wrong.MontagePosition+=.01;VIS_ID(!MatchesNativeVisualMontage(*IK,*Pawn,Wrong));
    Wrong=V;Wrong.bValid=false;VIS_ID(!MatchesNativeVisualMontage(*IK,*Pawn,Wrong));
    VIS_ID(Presentation.Release());VIS_ID(!MatchesNativeVisualMontage(*IK,*Pawn,V));VIS_ID(!MatchesNativeVisualMontage(*Layer,*Pawn,V));
    ++Sample.simTick;
    VIS_ID(Presentation.Publish(Main,Asset,2,Sample,SampleKind::Correction,1.f,Applied)==EClipPublish::Published);
    VIS_ID(Presentation.InstanceId()!=V.MontageInstanceId);
    VIS_ID(!MatchesNativeVisualMontage(*IK,*Pawn,V));
    V.MontageInstanceId=Presentation.InstanceId();
    VIS_ID(MatchesNativeVisualMontage(*IK,*Pawn,V));VIS_ID(MatchesNativeVisualMontage(*Layer,*Pawn,V));
    VIS_ID(Presentation.Release());
#undef VIS_ID
    return true;
}
#endif
