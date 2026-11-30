#include "Physics2D/PWGv3PlanarMode.h"
#include "Physics2D/PWGv3MoverPhysics2D.h"
#include "Physics2D/PWGv3Fixture2D.h"
#if PWGV3_WITH_BOX2D
#include "Physics2D/PWGv3Box2D.h"
#endif
#include "MoverSimulation.h"
#include "KinematicActorSimulation.h"
#include "DefaultMovementSet/Modes/SmoothWalkingMode.h"
#include "DefaultMovementSet/Modes/FallingMode.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "GameFramework/Pawn.h"
#include "DrawDebugHelpers.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UnrealType.h"
#include "HAL/PlatformTime.h"

namespace P=PWGv3Physics2D;
namespace A=PWGv3MoverPhysics2D;
DEFINE_LOG_CATEGORY_STATIC(LogPWGv3Physics2D,Log,All);
namespace {
const FName Walk(TEXT("Walking")),Fall(TEXT("Falling")),Slide(TEXT("Sliding"));
const FName WrapperName(TEXT("PWGv3Physics2D_Walking"));
bool WantsK(){return FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DK"));}
bool WantsS(){return FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DS"));}
bool OptIn(){return WantsK()||WantsS();}
void Deny(const TCHAR* Reason);
const P::IBackend* SelectBackend(){
    if(WantsK()==WantsS())return nullptr; // exactly one immutable startup flag
    if(WantsK())return &P::SandboxK();
#if PWGV3_WITH_BOX2D
    static const P::Box2DQueries S=[](){P::Box2DQueries X;if(!X.Replace(1,P::SandboxFixture()))Deny(TEXT("invalid_fixture"));return X;}();
    return S.IsCurrent({1,1})?&S:nullptr;
#else
    return nullptr; // S must never silently fall back to K
#endif
}
void Deny(const TCHAR* Reason){
    UE_LOG(LogPWGv3Physics2D,Error,TEXT("GP020_DENY %s"),Reason);
    FPlatformMisc::RequestExitWithStatus(false,43,TEXT("GP020Physics2D"));
}
UBaseMovementMode* LookupWrapper(const UMoverComponent& Mover,FName Name){
    return FindObjectFast<UPWGv3PlanarMode>(const_cast<UMoverComponent*>(&Mover),Name);
}
FName Key(FName Mode){return FName(*FString::Printf(TEXT("PWGv3Physics2D_%s"),*Mode.ToString()));}
}
void UPWGv3PlanarMode::OnRegistered(const FName Name,const FMoverSimContext& Context){
    ModeName=Name;
    // Original was registered by the native component before the adapter. Do
    // not double-register or reset its Blueprint events/shared settings.
}
void UPWGv3PlanarMode::OnUnregistered(const FMoverSimContext& Context){
    if(Original)Original->OnUnregistered(Context);
}
void UPWGv3PlanarMode::Activate(const FMoverEventContext& Context,FName Prev,const FMoverSimContext& SimContext,const FMoverTickStartData& Start,FMoverSyncState* Sync,FMoverAuxStateContext* Aux){
    if(Original)Original->Activate(Context,Prev,SimContext,Start,Sync,Aux);
}
void UPWGv3PlanarMode::Deactivate(const FMoverEventContext& Context,FName Next,const FMoverSimContext& SimContext){
    if(Original)Original->Deactivate(Context,Next,SimContext);
}
void UPWGv3PlanarMode::Activate_External(const FMoverEventContext& Context){if(Original)Original->Activate_External(Context);}
void UPWGv3PlanarMode::Deactivate_External(const FMoverEventContext& Context){if(Original)Original->Deactivate_External(Context);}
bool UPWGv3PlanarMode::HasGameplayTag(FGameplayTag Tag,bool bExact)const{return Original&&Original->HasGameplayTag(Tag,bExact);}
void UPWGv3PlanarMode::GetGameplayTags(FGameplayTagContainer& Tags)const{if(Original)Original->GetGameplayTags(Tags);}
void UPWGv3PlanarMode::GenerateMove_Implementation(const FMoverSimContext& Context,const FMoverTickStartData& Start,const FMoverTimeStep& Time,FProposedMove& Out)const{
    if(Original)Original->GenerateMove(Context,Start,Time,Out);
}
void UPWGv3PlanarMode::SimulationTick_Implementation(const FSimulationTickParams& Params,FMoverTickEndData& Out){
    auto* M=GetMoverComponent();
    if(!M||!Original||!OptIn()){Deny(TEXT("adapter_context"));return;}
    const auto* Settings=M->FindSharedSettings<UCommonLegacyMovementSettings>();
    if(!Settings){Deny(TEXT("missing_native_settings"));return;}
    const auto* Backend=SelectBackend();
    if(!Backend){Deny(TEXT("candidate_missing_or_ambiguous"));return;}
    const double T0=FPlatformTime::Seconds();
    auto R=A::Resolve(*Backend,Params,bWalking,FMath::Max(2.f,Settings->FloorSweepDistance),Settings->MaxWalkSlopeCosine,.1);
    const double Us=(FPlatformTime::Seconds()-T0)*1000000.0;
    if(!R.bReady){
        UE_LOG(LogPWGv3Physics2D,Error,TEXT("GP020_RESOLVE_FAIL mode=%s valid=%d overlap=%d limit=%d step=%f"),
            *ModeName.ToString(),R.Move.valid,R.Move.initialOverlap,R.Move.iterationLimit,Params.TimeStep.StepMs);
        Deny(TEXT("resolve_failed"));return;
    }
    const auto* NativeFall=Cast<UFallingMode>(Original);
    if(NativeFall&&R.Move.ground.hit&&NativeFall->bCancelVerticalSpeedOnLanding)R.Move.velocity.z=0;
    if(!A::Commit(*M,Params,Out,R,bWalking,Settings->GroundMovementModeName,Settings->AirMovementModeName)){
        Deny(TEXT("commit_failed"));return;
    }
    // Preserve native SmoothWalking spring state without importing private
    // engine headers or cloning its behavior. Native GenerateWalkMove produced it.
    if(bWalking){
        for(const auto& State:Params.StartState.SyncState.SyncStateCollection.GetDataArray()){
            if(State&&State->GetScriptStruct()&&State->GetScriptStruct()->GetFName()==TEXT("SmoothWalkingState")){
                Out.SyncState.SyncStateCollection.AddDataByCopy(State.Get());
                break;
            }
        }
    }
    if(NativeFall&&R.Move.ground.hit){
        FFloorCheckResult Floor;
        if(M->GetSimBlackboard_Mutable()->TryGet(CommonBlackboard::LastFloorResult,Floor))
            const_cast<UFallingMode*>(NativeFall)->OnLanded.Broadcast(Settings->GroundMovementModeName,Floor.HitResult);
    }
    // Bounded telemetry, generated from actual contact and committed sync state.
    if(Params.TimeStep.ServerFrame%15==0){
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020_%s_TICK pawn=%s role=%d frame=%d ms=%.2f x=%.3f z=%.3f vx=%.3f vz=%.3f inputvx=%.3f ground=%llu contacts=%u steps=%u us=%.3f"),
            WantsS()?TEXT("S"):TEXT("K"),*GetNameSafe(M->GetOwner()),int32(M->GetOwner()->GetLocalRole()),Params.TimeStep.ServerFrame,Params.TimeStep.StepMs,R.Move.center.x,R.Move.center.z,R.Move.velocity.x,R.Move.velocity.z,Params.ProposedMove.LinearVelocity.X,
            (unsigned long long)R.Move.ground.key.id,R.Move.count,R.Substeps,Us);
    }
    // Visual reference only; collision is entirely planar data. Draw one
    // batch of lines, no per-edge actors. Existing map remains unchanged.
    if(auto* Pawn=Cast<APawn>(M->GetOwner());Pawn&&Pawn->IsLocallyControlled()){
        for(const auto& S:P::SandboxFixture())
            DrawDebugLine(Pawn->GetWorld(),FVector(S.a.x,-42,S.a.z),FVector(S.b.x,-42,S.b.z),FColor::Cyan,false,.06f,0,3.f);
    }
}
bool PWGv3PhysicsRuntime::IsRequested(){return OptIn();}
bool PWGv3PhysicsRuntime::IsInstalled(const UMoverComponent& Mover){
    return LookupWrapper(Mover,WrapperName)&&LookupWrapper(Mover,Key(Fall))&&LookupWrapper(Mover,Key(Slide));
}
bool PWGv3PhysicsRuntime::Install(APawn* Pawn,UMoverComponent& Mover){
    if(!OptIn())return true;
    if(!SelectBackend())return false;
    if(!Pawn||!IsInGameThread()||Mover.GetOwner()!=Pawn||Mover.IsBackendAsync())return false;
    if(IsInstalled(Mover))return true;
    // UE 5.8.1 exposes RegisterMovementMode on UMoverSimulation but not a
    // getter. Read the reflected owned Simulation pointer (exact type checked).
    // We never alter class metadata, engine binaries, Blueprint assets or
    // UMoverComponent::MovementModes; native BP lookups still see originals.
    const FObjectPropertyBase* Prop=FindFProperty<FObjectPropertyBase>(UMoverComponent::StaticClass(),TEXT("Simulation"));
    auto* Sim=Prop?Cast<UKinematicActorSimulation>(Prop->GetObjectPropertyValue_InContainer(&Mover)):nullptr;
    if(!Sim)return false;
    UBaseMovementMode* Originals[3]={Mover.FindMovementModeByName(Walk),Mover.FindMovementModeByName(Fall),Mover.FindMovementModeByName(Slide)};
    const FName Names[3]={Walk,Fall,Slide};
    for(int32 I=0;I<3;++I){
        auto* Original=Originals[I];
        if(!Original||Original->GetOuter()!=&Mover||Original->bSupportsAsync||
           (I==1?!Original->IsA<UFallingMode>():!Original->IsA<USmoothWalkingMode>()))return false;
        // Exact contract: none of these real AST blueprints override the contact tick.
        const UFunction* Fn=Original->FindFunction(TEXT("SimulationTick"));
        if(!Fn||!Fn->HasAnyFunctionFlags(FUNC_Native))return false;
    }
    for(int32 I=0;I<3;++I){
        auto* Adapter=NewObject<UPWGv3PlanarMode>(&Mover,Key(Names[I]),RF_Transient);
        Adapter->Original=Originals[I];Adapter->bWalking=I!=1;
        Adapter->Transitions=Originals[I]->Transitions;
        Adapter->SharedSettingsClasses=Originals[I]->SharedSettingsClasses;
        Adapter->GameplayTags=Originals[I]->GameplayTags;
        Sim->RegisterMovementMode({Names[I],Adapter,false});
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020_INSTALL backend=%s pawn=%s role=%d mode=%s original=%s"),WantsS()?TEXT("S"):TEXT("K"),*GetNameSafe(Pawn),int32(Pawn->GetLocalRole()),*Names[I].ToString(),*Originals[I]->GetClass()->GetPathName());
    }
    return IsInstalled(Mover);
}
