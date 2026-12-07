#include "Traversal/NativeAstBlueprintBridge.h"
#include "Traversal/NativeActionAdapter.h"
#include "Animation/AnimInstance.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Pawn.h"
#include "Components/SkeletalMeshComponent.h"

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
    if(!Owned(P))return false;
    // A remote/simulated proxy cannot initiate a second action. Fail closed
    // on invalid input/owner state. No direct RPC or physical mutation here.
    if(!P->IsLocallyControlled()||unsigned(Intent)>unsigned(EPWGv3AstInput::AirParkourCheck)){
        bParkourSuccess=true;return true;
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
