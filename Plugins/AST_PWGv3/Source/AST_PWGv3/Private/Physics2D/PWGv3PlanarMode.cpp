#include "Physics2D/PWGv3PlanarMode.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Physics2D/PWGv3DynamicPlayground.h"
#include "Physics2D/PWGv3MoverPhysics2D.h"
#include "Physics2D/PWGv3Fixture2D.h"
#include "Traversal/NativeAstBlueprintBridge.h"
#include "Instrumentation/ManualR3Witness.h"
#include "Traversal/NativeAstBackHopInput.h"
#include "UObject/Stack.h"
#if PWGV3_WITH_BOX2D
#include "Physics2D/PWGv3Box2D.h"
#endif
#include "MoverSimulation.h"
#include "KinematicActorSimulation.h"
#include "DefaultMovementSet/Modes/SmoothWalkingMode.h"
#include "DefaultMovementSet/Modes/FallingMode.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "DefaultMovementSet/MovementModifiers/StanceModifier.h"
#include "MoveLibrary/MovementUtils.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "PWGv3SandboxGameMode.h"
#include "Dom/JsonObject.h"
#include "DrawDebugHelpers.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UnrealType.h"
#include "HAL/PlatformTime.h"
#include <atomic>
#if PWGV3_WITH_BOX2D32
#include "Backends/MoverNetworkPredictionLiaison.h"
#include "NetworkPredictionWorldManager.h"
#include "Physics2D/GP020Wire/TopologyWire32.h"
#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3ScaledFixtureUE.h"
#include "WorldField/J3InitialPacing32.h"
#include "Physics2D/GP020Terrain/J3NPCompact32.h"
#include "Physics2D/GP020Terrain/J3CutoverCompressionUE.h"
#endif

namespace P=PWGv3Physics2D;
namespace A=PWGv3MoverPhysics2D;
DEFINE_LOG_CATEGORY_STATIC(LogPWGv3Physics2D,Log,All);
namespace {
const FName Walk(TEXT("Walking")),Fall(TEXT("Falling")),Slide(TEXT("Sliding"));
const FName WrapperName(TEXT("PWGv3Physics2D_Walking"));
bool WantsK(){return FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DK"));}
bool WantsS(){return FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DS"));}
bool Dynamic(){return APWGv3DynamicPlayground::Requested()&&!APWGv3DynamicPlayground::NativeOnly();}
bool OptIn(){return WantsK()||WantsS()||Dynamic();}
bool Probe(){return !Dynamic()&&OptIn()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3Physics2DProbe"));}
bool RidePlatformCarryRequested(){
#if PWGV3_WITH_BOX2D32
    return Dynamic()&&APWGv3DynamicPlayground::TraversalNPProtocolRequested()==10&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040MovingPlatform"));
#else
    return false;
#endif
}
void Deny(const TCHAR* Reason);
const P::IBackend* SelectBackend(){
    if(Dynamic()){
#if PWGV3_WITH_BOX2D32
        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32"))&&!WantsK()&&!WantsS()?&P::SandboxK():nullptr;
#elif PWGV3_WITH_BOX2D
        return !WantsK()&&!WantsS()?&P::SandboxK():nullptr;
#else
        return nullptr;
#endif
    }
    if(WantsK()==WantsS())return nullptr; // exactly one immutable startup flag
    if(WantsK())return &P::SandboxK();
#if PWGV3_WITH_BOX2D
    static const P::Box2DQueries S=[](){P::Box2DQueries X;if(!X.Replace(1,P::SandboxFixture()))Deny(TEXT("invalid_fixture"));return X;}();
    return S.IsCurrent({1,1})?&S:nullptr;
#else
    return nullptr; // S must never silently fall back to K
#endif
}
P::GeometrySlice GeometryAt(double WorldTime,double Activation){
    if(!Probe())return {SelectBackend(),WorldTime,1e9,1};
    const bool bScheduled=Activation>0;
    double Elapsed=WorldTime-Activation;
    // Snap only machine-epsilon boundary arithmetic, never collision geometry.
    if(FMath::Abs(Elapsed)<1e-8)Elapsed=0;
    if(FMath::Abs(Elapsed-P::LiftDuration)<1e-8)Elapsed=P::LiftDuration;
    if(WantsK()&&!WantsS()){
        static const P::ProbeHistory<P::Kinematic> H;
        return P::ProbeAt(H,Elapsed,bScheduled);
    }
#if PWGV3_WITH_BOX2D
    if(WantsS()&&!WantsK()){
        static const P::ProbeHistory<P::Box2DQueries> H;
        return P::ProbeAt(H,Elapsed,bScheduled);
    }
#endif
    return {};
}
const APWGv3SandboxGameState* GameState(const UMoverComponent& M){
    return M.GetWorld()?M.GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
}
double Activation(const UMoverComponent& M){
    const auto* GS=GameState(M);return GS?GS->PhysicsFixtureStartMs*.001:0.;
}
void Deny(const TCHAR* Reason){
    UE_LOG(LogPWGv3Physics2D,Error,TEXT("GP020_DENY %s"),Reason);
    FPlatformMisc::RequestExitWithStatus(false,43,TEXT("GP020Physics2D"));
}
UPWGv3PlanarMode* LookupWrapper(const UMoverComponent& Mover,FName Name){
    return FindObjectFast<UPWGv3PlanarMode>(const_cast<UMoverComponent*>(&Mover),Name);
}
FName Key(FName Mode){return FName(*FString::Printf(TEXT("PWGv3Physics2D_%s"),*Mode.ToString()));}
thread_local bool GAstReplay=false;
UPWGv3PlanarMode* AstProducer(const APawn& Pawn){
    if(!IsInGameThread()||!PWGv3PhysicsRuntime::NativeAstInputRequested()||
       !Pawn.IsLocallyControlled())return nullptr;
    auto* M=Pawn.FindComponentByClass<UMoverComponent>();
    auto* W=APWGv3DynamicPlayground::Find(Pawn.GetWorld());
    auto* D=M?LookupWrapper(*M,WrapperName):nullptr;
    const bool Registered=D&&M->InputProducers.Contains(D);
    int32 Reason=100;
    const bool Admitted=W&&W->NativeAstInputAdmitted(Pawn,&Reason);
    const int32 Gate=Reason+(Registered?0:1000);
    // Per actual wrapper/incarnation, not a process-wide startup counter.
    if(D&&D->AstLastGate!=Gate){
        D->AstLastGate=Gate;
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_OWNER_GATE pawn=%s role=%d mover=%d wrapper=%d registered=%d world=%d admitted=%d reason=%d replay=%d"),
            *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),int32(M!=nullptr),int32(D!=nullptr),int32(Registered),
            int32(W!=nullptr),int32(Admitted),Reason,int32(GAstReplay));
    }
    return Registered&&Admitted?D:nullptr;
}
bool AstHangVisual(const APawn& Pawn,FPWGv3AstVisual& V){
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HangUp"))||
       (!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))&&
        !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstLive"))&&
        !PWGv3ManualR3::IntegratedTerrainRequested()))return false;
    auto* W=APWGv3DynamicPlayground::Find(Pawn.GetWorld());
    return W&&W->NativeAstVisual(Pawn,V)&&V.bValid;
}
bool AstHopVisual(const APawn& Pawn,FPWGv3AstVisual& V){
    const bool Back=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHop"));
    if((!Back&&!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Hop")))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture")))return false;
    auto* W=APWGv3DynamicPlayground::Find(Pawn.GetWorld());
    return W&&W->NativeAstVisual(Pawn,V)&&V.bValid&&V.ClimbStyle<=1&&
        (V.ApproachState==4||V.ApproachState==7)&&
        (V.ParkourState==3||V.ParkourState==V.ApproachState);
}
bool AstPartialOwns(const APawn& Pawn,EPWGv3AstInput Intent){
    if(!AstProducer(Pawn))return false;
    if(Intent==EPWGv3AstInput::AirParkourCheck)return true;
    if(Intent==EPWGv3AstInput::LedgeMovement){FPWGv3AstVisual V;return AstHopVisual(Pawn,V);}
    if(Intent==EPWGv3AstInput::CheckParkour){
        FPWGv3AstVisual V;if(AstHangVisual(Pawn,V))return true;
        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundWitness"))&&Pawn.FindComponentByClass<UMoverComponent>()->GetMovementModeName()==Walk;
    }
    if(Intent!=EPWGv3AstInput::CheckParkourDrop||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstDrop")))return false;
    // Preserve the already presented attached release. A separate opt-in
    // Ground Lower Drop owns only the original X/CheckParkourDrop event in
    // this same native input producer; authority proves target and contact.
    auto* W=APWGv3DynamicPlayground::Find(Pawn.GetWorld());
    FPWGv3AstVisual V;
    if(!W)return false;
    if(W->NativeAstVisual(Pawn,V)&&V.bValid)return V.ParkourState!=V.ApproachState;
    const auto* M=Pawn.FindComponentByClass<UMoverComponent>();
    return M&&M->GetMovementModeName()==Walk&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040LowerDrop"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"));
}
void AstLedgeIntent(APawn& Pawn,int8 Direction,double Horizontal){
    if(GAstReplay)return;
    auto* D=AstProducer(Pawn);
    FPWGv3AstVisual V;
    if(!D||!AstHopVisual(Pawn,V))return;
    const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
    const auto* GS=GameState(*Pawn.FindComponentByClass<UMoverComponent>());
    if(!PS||!GS||!GS->bFixtureReady||!Pawn.GetController())return;
    if(D->AstHopController.Get()!=Pawn.GetController()||D->AstHopPawnEpoch!=PS->PawnEpoch||
       D->AstHopReadyEpoch!=GS->ReadyEpoch){
        D->AstHopHeld=D->AstHopCheck=0;D->bAstBackHopHeld=D->bAstBackHopCheck=false;
        D->AstLastBackHopSampleFrame=MAX_uint64;
        D->AstHopController=Pawn.GetController();D->AstHopPawnEpoch=PS->PawnEpoch;D->AstHopReadyEpoch=GS->ReadyEpoch;
    }
    // Original Try Back Hop = signed controller-to-inward-ledge yaw and
    // original horizontal input (3F482FCC/7A8BBF40). Never infer a new
    // input from the replicated target or an automated key press.
    const auto Control=Pawn.GetControlRotation();
    const auto Delta=(Control-V.ClimbPoint.Rotator()).GetNormalized();
    const FVector Into=V.ClimbPoint.GetRotation().RotateVector(FVector::ForwardVector);
    const bool FixedPlanarSide=Cast<APWGv3SandboxController>(Pawn.GetController())&&
        !Control.ContainsNaN()&&Control.Equals(FRotator(0,-90,0),.001)&&
        FMath::IsNearlyEqual(FMath::Abs(Into.X),1.,.001)&&
        FMath::IsNearlyZero(Into.Y,.001)&&FMath::IsNearlyZero(Into.Z,.001);
    const bool Back=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHop"))&&V.ParkourState==3&&
        !Delta.ContainsNaN()&&pwg::traversal::NativeAstBackHopIntent(Horizontal,Delta.Yaw,FixedPlanarSide);
    D->AstLastBackHopSampleFrame=GFrameCounter;
    if(Back&&!D->bAstBackHopHeld){D->bAstBackHopCheck=true;
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_BPC_BACKHOP pawn=%s role=%d yaw=%.3f horizontal=%.3f"),
            *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),Delta.Yaw,Horizontal);}
    D->bAstBackHopHeld=Back;
    if(Back||(Direction!=1&&Direction!=-1)||V.ClimbStyle>1||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Hop"))){D->AstHopHeld=0;return;}
    if(D->AstHopHeld==Direction||V.ParkourState!=3)return;
    D->AstHopHeld=Direction;D->AstHopCheck=Direction;
    if(Direction>0){UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_BPC_HOP_UP pawn=%s role=%d stack=%s"),
        *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),*FFrame::GetScriptCallstack());}
    else {UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_BPC_HOP_DOWN pawn=%s role=%d stack=%s"),
        *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),*FFrame::GetScriptCallstack());}
}
pwg::traversal::EAstInputRoute AstRoute(APawn& Pawn,EPWGv3AstInput Intent){
    using R=pwg::traversal::EAstInputRoute;
    const bool Ground=Intent==EPWGv3AstInput::CheckParkour;
    if(Ground&&!AstPartialOwns(Pawn,Intent))return R::Legacy;
    if(!Ground&&Intent!=EPWGv3AstInput::AirParkourCheck&&Intent!=EPWGv3AstInput::CheckParkourDrop)return R::Legacy;
    auto* D=AstProducer(Pawn);
    if(!D)return R::Legacy;
    // Never latch from a replay of an original mode.
    if(GAstReplay){FPWGv3AstVisual V;return Ground&&!AstHangVisual(Pawn,V)?R::Legacy:R::Suppressed;}
    const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
    const auto* GS=GameState(*Pawn.FindComponentByClass<UMoverComponent>());
    if(!PS||!GS||!GS->bFixtureReady||!Pawn.GetController())return Ground?R::Legacy:R::Suppressed;
    bool AttachedRelease=false;
    if(Intent==EPWGv3AstInput::CheckParkourDrop){
        if(!AstPartialOwns(Pawn,Intent))return R::Legacy;
        // The original pawn event and producer recovery may observe the
        // same real edge. Consume once for this engine frame.
        if(D->AstLastDropFrame==GFrameCounter)return R::Consumed;
        D->AstLastDropFrame=GFrameCounter;D->bAstDropCheck=true;
        // Same attached-release discriminator as AstPartialOwns. A ground
        // LowerDrop request must not disable the original air-climb switch.
        FPWGv3AstVisual V;
        auto* W=APWGv3DynamicPlayground::Find(Pawn.GetWorld());
        AttachedRelease=W&&W->NativeAstVisual(Pawn,V)&&V.bValid&&V.ParkourState!=V.ApproachState;
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_BPC_DROP pawn=%s role=%d stack=%s"),
            *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),*FFrame::GetScriptCallstack());
    }else if(Ground){
        FPWGv3AstVisual V;
        if(AstHangVisual(Pawn,V)){
            // Preserve the actual admitted catch's local presentation
            // gate; authority separately checks the active physical grip.
            if((V.ApproachState!=4&&V.ApproachState!=7)||V.ParkourState!=3)return R::Suppressed;
            if(D->bAstGroundCheck||D->AstReachConfirm)return R::Consumed;
            // A single real press may be seen by both the original BPC and
            // more than one prediction substep in this engine frame.
            if(PWGv3ManualR3::IntegratedTerrainRequested()){
                if(D->AstLastIntegratedHangFrame==GFrameCounter)return R::Consumed;
                D->AstLastIntegratedHangFrame=GFrameCounter;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FarHop"))&&V.ReachSequence&&
               D->AstHopHeld==V.ReachDirection&&D->AstLastBackHopSampleFrame<=GFrameCounter&&
               GFrameCounter-D->AstLastBackHopSampleFrame<=1&&pwg::traversal::OriginalAstReachReady(Pawn,V.ReachDegree)){
                D->AstReachConfirm=V.ReachSequence;
            }else D->bAstGroundCheck=true;
            UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_BPC_HANG pawn=%s role=%d stack=%s"),
                *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),*FFrame::GetScriptCallstack());
        }else D->bAstGroundCheck=true;
    }else D->bAstAirCheck=true;
    D->AstInputController=Pawn.GetController();
    D->AstInputPawnEpoch=PS->PawnEpoch;D->AstInputReadyEpoch=GS->ReadyEpoch;
    if(Intent==EPWGv3AstInput::AirParkourCheck&&!D->bAstRouteReported){
        D->bAstRouteReported=true;
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_BPC_INPUT pawn=%s role=%d intent=air stack=%s"),
            *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),*FFrame::GetScriptCallstack());
    }
    // Ground witness deliberately does not own original success/fallback.
    // Scoped terrain-only pilot: keep the original caller's normal jump
    // fallback, but do not execute the old Chaos parkour action. Authority
    // cancels the proposed jump only when a valid native offer is queued.
    if(Ground){FPWGv3AstVisual V;if(AstHangVisual(Pawn,V))return R::Consumed;}
    if(Ground&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundMotor"))&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture")))return R::NoAction;
    return Ground?R::Legacy:(AttachedRelease?R::AttachedRelease:R::Consumed);
}
void RegisterAstProducer(APawn& Pawn,UMoverComponent& Mover){
    if(PWGv3PhysicsRuntime::NativeAstInputRequested()&&Pawn.IsLocallyControlled())
        if(auto* D=LookupWrapper(Mover,WrapperName)){
            const bool Existing=Mover.InputProducers.Contains(D);
            Mover.InputProducers.AddUnique(D);
            if(!Existing)UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_REGISTER_PRODUCER pawn=%s role=%d count=%d"),
                *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),Mover.InputProducers.Num());
        }
}
#if PWGV3_WITH_BOX2D32
// Witness only. Call the actual active modifier's read-only CanExpand and
// enumerate the same native query's blockers. Never substitute its decision.
void INTStanceTrace(UMoverComponent& M,const FSimulationTickParams& Params,const FMoverSyncState& Output){
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3INTStanceTrace"))||
       !Dynamic()||Params.TimeStep.bIsResimulating||Params.TimeStep.ServerFrame%15!=0)return;
    const auto* Pn=Cast<APawn>(M.GetOwner());
    auto* CM=Cast<UCharacterMoverComponent>(&M);
    auto* C=Cast<UCapsuleComponent>(M.GetUpdatedComponent());
    if(!Pn||!CM||!C||Pn->GetLocalRole()==ROLE_SimulatedProxy)return;
    const auto* Mod=CM->FindMovementModifierByType<FStanceModifier>();
    const auto* Sync=CM->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    bool OutputCrouch=false;
    for(auto It=Output.MovementModifiers.GetActiveModifiersIterator();It;++It){
        const auto& V=*It;
        if(V&&V->GetScriptStruct()==FStanceModifier::StaticStruct())OutputCrouch=true;
    }
    const auto* PS=Pn->GetPlayerState<APWGv3SandboxPlayerState>();
    UE_LOG(LogPWGv3Physics2D,Display,TEXT("INT_STANCE_NATIVE pawn=%s player=%d role=%d frame=%d engine=%llu want=%d tag=%d modifier=%d output_modifier=%d handling=%d half=%.3f root=%s cached=%s"),
        *GetNameSafe(Pn),PS?PS->GetPlayerId():-1,int32(Pn->GetLocalRole()),Params.TimeStep.ServerFrame,
        (unsigned long long)GFrameCounter,int32(CM->GetCrouchIntent()),int32(CM->IsCrouching()),
        int32(Mod!=nullptr),int32(OutputCrouch),int32(CM->GetHandleStanceChanges()),
        C->GetScaledCapsuleHalfHeight(),*C->GetComponentLocation().ToString(),
        Sync?*Sync->GetLocation_WorldSpace().ToString():TEXT("none"));
    if(!Mod||!Sync||CM->GetCrouchIntent()||C->GetScaledCapsuleHalfHeight()>60.1)return;
    const bool CanExpand=Mod->CanExpand(CM);
    const auto* Original=UMovementUtils::GetOriginalComponentType<UCapsuleComponent>(Pn);
    const float Standing=Original?Original->GetScaledCapsuleHalfHeight():90.f;
    float Radius=0.f,Half=0.f;C->CalcBoundingCylinder(Radius,Half);
    FVector Location=Sync->GetLocation_WorldSpace();
    const bool Maintain=Mod->ShouldExpandingMaintainBase(CM);
    if(Maintain)Location+=(Standing-C->GetScaledCapsuleHalfHeight()+.01f)*CM->GetUpDirection();
    const auto Rot=Sync->GetOrientation_WorldSpace().Quaternion();
    const auto Shape=FCollisionShape::MakeCapsule(Radius,Standing);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(INTStanceObserve),false,Pn);
    FCollisionResponseParams Response;UMovementUtils::InitCollisionParams(C,Query,Response);
    const bool Block=Pn->GetWorld()->OverlapBlockingTestByChannel(Location,Rot,C->GetCollisionObjectType(),Shape,Query,Response);
    TArray<FOverlapResult> Hits;
    Pn->GetWorld()->OverlapMultiByChannel(Hits,Location,Rot,C->GetCollisionObjectType(),Shape,Query,Response);
    UE_LOG(LogPWGv3Physics2D,Display,TEXT("INT_STANCE_EXPAND player=%d role=%d frame=%d can_expand=%d native_block=%d maintain_base=%d radius=%.3f standing=%.3f location=%s hits=%d"),
        PS?PS->GetPlayerId():-1,int32(Pn->GetLocalRole()),Params.TimeStep.ServerFrame,int32(CanExpand),int32(Block),
        int32(Maintain),Radius,Standing,*Location.ToString(),Hits.Num());
    for(const auto& H:Hits){
        const auto* A=H.GetActor();const auto* Part=H.GetComponent();
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("INT_STANCE_OVERLAP player=%d role=%d frame=%d blocking=%d actor=%s class=%s component=%s center=%s extent=%s"),
            PS?PS->GetPlayerId():-1,int32(Pn->GetLocalRole()),Params.TimeStep.ServerFrame,int32(H.bBlockingHit),
            *GetNameSafe(A),*GetNameSafe(A?A->GetClass():nullptr),*GetNameSafe(Part),
            Part?*Part->Bounds.Origin.ToString():TEXT("none"),Part?*Part->Bounds.BoxExtent.ToString():TEXT("none"));
    }
}
bool WantsD32PreInputBootstrap(){return Dynamic()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4NPPreInputBootstrap"));}
// Log actual native initialization and NP views. Read-only; never manufacture a
// spawn transform or overwrite a pending state to make the physics gate pass.
void D32Bootstrap(const TCHAR* Where,UMoverComponent& M,const FMoverDefaultSyncState* Start,int32 Frame){
    if(!Dynamic()||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32Diagnostics")))return;
    auto* Pn=Cast<APawn>(M.GetOwner());if(!Pn)return;
    const auto* GS=GameState(M);const auto* PS=Pn->GetPlayerState<APWGv3SandboxPlayerState>();
    auto* L=Pn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
    FMoverSyncState Pending,Presentation;
    const auto* Cached=M.GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    const bool bPending=L&&L->ReadPendingSyncState(Pending),bPresentation=L&&L->ReadPresentationSyncState(Presentation);
    const auto* P=bPending?Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
    const auto* V=bPresentation?Presentation.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
    const auto* NP=M.GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
    const auto* T=NP?&NP->GetFixedTickState():nullptr;
    auto Pose=[](const FMoverDefaultSyncState* S){return S?S->GetLocation_WorldSpace().ToString():FString(TEXT("missing"));};
    const FString Root=Pn->GetActorLocation().ToString(),Updated=M.GetUpdatedComponent()?M.GetUpdatedComponent()->GetComponentLocation().ToString():FString(TEXT("missing"));
    UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020D32_BOOT where=%s pawn=%s role=%d player=%d pawn_epoch=%d ready_epoch=%d ready=%d frame=%d view=%d pending=%d offset=%d confirmed=%d latest_ap=%d latest_sp=%d interp=%d root=(%s) updated=(%s) start=(%s) cached=(%s) pending_pose=(%s) presentation=(%s)"),
        Where,*GetNameSafe(Pn),int32(Pn->GetLocalRole()),PS?PS->GetPlayerId():INDEX_NONE,PS?PS->PawnEpoch:INDEX_NONE,GS?GS->ReadyEpoch:INDEX_NONE,GS&&GS->bFixtureReady,Frame,L?L->GetCurrentSimFrame():INDEX_NONE,T?T->PendingFrame:INDEX_NONE,T?T->Offset:INDEX_NONE,T?T->ConfirmedFrame:INDEX_NONE,T?T->Interpolation.LatestRecvFrameAP:INDEX_NONE,T?T->Interpolation.LatestRecvFrameSP:INDEX_NONE,T?T->Interpolation.ToFrame:INDEX_NONE,*Root,*Updated,*Pose(Start),*Pose(Cached),*Pose(P),*Pose(V));
}
#endif

#if PWGV3_WITH_BOX2D32
// Read-only reset probe. Never feeds a pose, clock, seed or decision back to NP.
void D32ResetProbe(const TCHAR* Where,UMoverComponent& M,const FMoverSyncState* Start,
                   int32 Frame,bool bResim,bool bTerminal=false){
    if(!Dynamic()||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32ResetProbe")))return;
    auto* Pawn=Cast<APawn>(M.GetOwner());auto* D=LookupWrapper(M,WrapperName);
    if(!Pawn||Pawn->GetLocalRole()!=ROLE_AutonomousProxy||!D)return;
    const auto* PS=Pawn->GetPlayerState<APWGv3SandboxPlayerState>();const auto* GS=GameState(M);
    auto* L=Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
    const auto* Updated=M.GetUpdatedComponent();
    const auto* NP=M.GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
    const auto* T=NP?&NP->GetFixedTickState():nullptr;
    FMoverSyncState Pending,Presentation;
    const bool bPending=L&&L->ReadPendingSyncState(Pending),bPresentation=L&&L->ReadPresentationSyncState(Presentation);
    const auto* S=Start?Start->SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
    const auto* C=M.GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    const auto* P=bPending?Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
    const auto* V=bPresentation?Presentation.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
    const auto* N=D->D32NativeInitialState.IsSet()?D->D32NativeInitialState->SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
    const auto* Seed=Start?Start->SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
    const auto* W=APWGv3DynamicPlayground::Find(M.GetWorld());
    if(FCString::Strcmp(Where,TEXT("install"))==0){
        D->D32ProbePawnEpoch=PS?PS->PawnEpoch:INDEX_NONE;
        D->D32ProbeReadyEpoch=GS?GS->ReadyEpoch:INDEX_NONE;
        D->D32ProbeLiaison=L;D->D32ProbeUpdated=Updated;
    }
    const bool bIdentity=PS&&GS&&D->D32ProbePawnEpoch==PS->PawnEpoch&&
        D->D32ProbeReadyEpoch==GS->ReadyEpoch&&L&&Updated&&
        D->D32ProbeLiaison.Get()==L&&D->D32ProbeUpdated.Get()==Updated;
    auto Same=[](const FMoverDefaultSyncState* A,const FMoverDefaultSyncState* B){
        return A&&B&&A->GetLocation_WorldSpace().Equals(B->GetLocation_WorldSpace(),.1)&&
            A->GetVelocity_WorldSpace().Equals(B->GetVelocity_WorldSpace(),.1);
    };
    // Bit definitions in ResetProbe.md. Observations, NOT admission criteria.
    uint32 Mask=0;
    auto Bit=[&](uint32 I,bool Value){if(Value)Mask|=(1u<<I);};
    Bit(0,N!=nullptr);Bit(1,bIdentity);Bit(2,C!=nullptr);Bit(3,bPending);Bit(4,P!=nullptr);
    Bit(5,S!=nullptr);Bit(6,Same(S,N));Bit(7,Same(C,N));Bit(8,Same(P,N));
    Bit(9,S&&S->GetLocation_WorldSpace().IsNearlyZero(.01)&&S->GetVelocity_WorldSpace().IsNearlyZero(.01));
    Bit(10,N&&Updated&&N->GetLocation_WorldSpace().Equals(Updated->GetComponentLocation(),.1));
    Bit(11,T&&T->Offset==0&&T->ConfirmedFrame>T->PendingFrame);
    Bit(12,Seed!=nullptr);Bit(13,W&&W->IsActive());Bit(14,bResim);
    Bit(15,D->bD32NativeTickSeen);Bit(16,D->bD32NativeBootstrapUsed);
    Bit(17,GS&&GS->bFixtureReady);Bit(18,PS&&PS->PawnEpoch>1);
    const int32 Offset=T?T->Offset:INDEX_NONE;
    // At most 64 normal records per wrapper; terminal failure/hold still recorded.
    const bool bLog=bTerminal||(D->D32ProbeRecords<64&&
        (D->D32ProbeRecords<12||Mask!=D->D32ProbeLastMask||Offset!=D->D32ProbeLastOffset));
    D->D32ProbeLastMask=Mask;D->D32ProbeLastOffset=Offset;
    if(!bLog)return;
    ++D->D32ProbeRecords;
    auto Pose=[](const FMoverDefaultSyncState* X){
        return X?FString::Printf(TEXT("p:%s v:%s"),*X->GetLocation_WorldSpace().ToString(),*X->GetVelocity_WorldSpace().ToString()):FString(TEXT("missing"));
    };
    UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP021_RESET_PROBE phase=%s pawn=%s uid=%u wrapper_mode=%s record=%d mask=%u pawn_epoch=%d ready_epoch=%d captured_pawn_epoch=%d captured_ready_epoch=%d frame=%d view=%d pending=%d offset=%d confirmed=%d latest_ap=%d latest_sp=%d pending_read=%d presentation_read=%d seed_epoch=%d seed_frame=%d root=(%s) updated=(%s) start=(%s) native=(%s) cached=(%s) pending_pose=(%s) presentation=(%s)"),
        Where,*GetNameSafe(Pawn),Pawn->GetUniqueID(),*D->ModeName.ToString(),D->D32ProbeRecords,Mask,
        PS?PS->PawnEpoch:INDEX_NONE,GS?GS->ReadyEpoch:INDEX_NONE,D->D32ProbePawnEpoch,D->D32ProbeReadyEpoch,
        Frame,L?L->GetCurrentSimFrame():INDEX_NONE,T?T->PendingFrame:INDEX_NONE,Offset,T?T->ConfirmedFrame:INDEX_NONE,
        T?T->Interpolation.LatestRecvFrameAP:INDEX_NONE,T?T->Interpolation.LatestRecvFrameSP:INDEX_NONE,
        int32(bPending),int32(bPresentation),Seed?Seed->Epoch:INDEX_NONE,Seed?Seed->Frame:INDEX_NONE,
        *Pawn->GetActorLocation().ToString(),*(Updated?Updated->GetComponentLocation().ToString():FString(TEXT("missing"))),
        *Pose(S),*Pose(N),*Pose(C),*Pose(P),*Pose(V));
}
#endif
}
bool FPWGv3PlanarSyncState::NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess){
    FMoverDataStructBase::NetSerialize(Ar,Map,bOutSuccess);
    Ar<<bClockValid<<WorldOffsetMs<<EndWorldMs<<Revision<<Carry<<SupportId<<SupportRevision<<Anchor;
    bOutSuccess=!Ar.IsError()&&FMath::IsFinite(WorldOffsetMs)&&FMath::IsFinite(EndWorldMs)&&
        !Carry.ContainsNaN()&&!Anchor.ContainsNaN()&&Revision>=1&&Revision<=3;
    return bOutSuccess;
}
bool FPWGv3PlanarSyncState::ShouldReconcile(const FMoverDataStructBase& Other)const{
    const auto& A=static_cast<const FPWGv3PlanarSyncState&>(Other);
    // Static geometry is independent of phase time. When the lift is moving,
    // a 20 ms clock discrepancy represents up to .3 cm of platform motion.
    // Offset to BaseSimTimeMs is diagnostic only: NP can remap frame times.
    return bClockValid!=A.bClockValid||Revision!=A.Revision||
        (Revision==2&&FMath::Abs(EndWorldMs-A.EndWorldMs)>20.)||
        !Carry.Equals(A.Carry,.1)||SupportId!=A.SupportId||SupportRevision!=A.SupportRevision;
}
void FPWGv3PlanarSyncState::Interpolate(const FMoverDataStructBase& From,const FMoverDataStructBase& To,float Pct){
    const auto& A=static_cast<const FPWGv3PlanarSyncState&>(From);
    const auto& B=static_cast<const FPWGv3PlanarSyncState&>(To);
    *this=Pct<.5f?A:B;
    EndWorldMs=FMath::Lerp(A.EndWorldMs,B.EndWorldMs,Pct);
}
bool FPWGv3D32SyncState::Valid() const {
    if(PendingAstTransition>AstRelease||
       (PendingAstTransition!=AstNone&&((ProtocolVersion!=9&&ProtocolVersion!=10)||PendingTarget!=0||PendingJump!=0||bPendingActive)))return false;
#if PWGV3_WITH_BOX2D32
    if(ProtocolVersion==7||ProtocolVersion==8||
       ((ProtocolVersion==9||ProtocolVersion==10||ProtocolVersion==11)&&ProtocolVersion!=APWGv3DynamicPlayground::TraversalNPProtocolRequested()))return false;
    if(const auto Profile=d32::terrain::j3::npProfile(ProtocolVersion)){
        const auto Side=PWGv3J3UE::LocalScaledSide();
        const auto Transport=d32::terrain::j3::npTransport(ProtocolVersion);
        if(!Side||!Transport||bool(*Side)!=(*Transport==pwg::j3transport::Profile::Scaled)||
           !APWGv3DynamicPlayground::J3Requested()||Epoch<=0||Frame<=0||Revision<=0||GeometryRevision<=0||
           NativeOrigin<0||int64(NativeOrigin)+Frame>MAX_int32||OwnId<=0||!Bodies.IsEmpty()||
           J3Topology.IsEmpty()||size_t(J3Topology.Num())>d32::wire::profileCap(*Profile,*Transport,d32::terrain::j3::npTraversal(ProtocolVersion))||
           !FMath::IsFinite(PendingTarget)||FMath::Abs(PendingTarget)>1000||
           !FMath::IsFinite(PendingJump)||PendingJump<0||PendingJump>700)return false;
        return d32::terrain::j3::npSyntax(std::span<const uint8_t>(J3Topology.GetData(),size_t(J3Topology.Num())),ProtocolVersion,
            {Epoch,Frame,Revision,GeometryRevision,NativeOrigin,OwnId,bAuthorityBundle});
    }
#endif
    if(!J3Topology.IsEmpty())return false;
    if(ProtocolVersion!=2||GeometryRevision!=1||Epoch<=0||Frame<=0||NativeOrigin<0||int64(NativeOrigin)+Frame>MAX_int32||Revision<=0||OwnId<=0||Bodies.Num()<2||Bodies.Num()>16||!FMath::IsFinite(PendingTarget)||FMath::Abs(PendingTarget)>1000||!FMath::IsFinite(PendingJump)||PendingJump<0||PendingJump>700)return false;
    int32 Last=0;bool Own=false;
    for(const auto& B:Bodies){
        if(B.Id<=Last||B.Kind>2||B.Position.ContainsNaN()||B.Velocity.ContainsNaN()||FMath::Abs(B.Position.Y)>.1||FMath::Abs(B.Velocity.Y)>.1||B.Position.Size()>10000||B.Velocity.Size()>10000||
            !FMath::IsFinite(B.HX)||!FMath::IsFinite(B.HZ)||!FMath::IsFinite(B.Mass)||B.HX<1||B.HZ<1||B.HX>1000||B.HZ>1000||B.Mass<=0||B.Mass>500||
            !FMath::IsFinite(B.Angle)||!FMath::IsFinite(B.Omega)||!FMath::IsFinite(B.Target)||FMath::Abs(B.Target)>1000||!FMath::IsFinite(B.Jump)||B.Jump<0||B.Jump>700)return false;
        if(B.LastCommandFrame<0||B.LastCommandFrame>Frame||(B.Kind!=2&&(B.LastCommandFrame!=0||B.Target!=0||B.Jump!=0||B.bActive)))return false;
        if(B.Id==OwnId){if(B.Kind!=2)return false;Own=true;}Last=B.Id;
    }
    return Own;
}
bool FPWGv3D32SyncState::NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess){
    // R04 observation only: before base/header/validity branches, bounded
    // independently by archive direction. No packet data or network mutation.
    struct FArchiveTrace {
        FArchive& Archive;const FPWGv3D32SyncState& State;const bool& Success;
        uint32 Serial=0;bool Enabled=false;
        FArchiveTrace(FArchive& A,const FPWGv3D32SyncState& S,const bool& B):Archive(A),State(S),Success(B){
            if(!APWGv3DynamicPlayground::J3AttachedRequested()||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3PhaseTrace")))return;
            static std::atomic<uint32> Save{0},Load{0},Other{0};
            auto& Counter=A.IsSaving()?Save:(A.IsLoading()?Load:Other);
            Serial=Counter.fetch_add(1,std::memory_order_relaxed)+1;
            Enabled=Serial<=64||(Serial<=8192&&Serial%128==0);
            Mark(TEXT("enter"),false);
        }
        void Mark(const TCHAR* Phase,bool ReadSuccess) const{
            if(!Enabled)return;
            UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3H_NP_TRACE phase=%s seq=%u loading=%d saving=%d protocol=%u authority=%d epoch=%d frame=%d geometry=%d own=%d bytes=%d error=%d success_known=%d success=%d pos=%lld monotonic=%.6f"),
                Phase,Serial,int32(Archive.IsLoading()),int32(Archive.IsSaving()),uint32(State.ProtocolVersion),
                int32(State.bAuthorityBundle),State.Epoch,State.Frame,State.GeometryRevision,State.OwnId,
                State.J3Topology.Num(),int32(Archive.IsError()),int32(ReadSuccess),ReadSuccess?int32(Success):0,
                (long long)Archive.Tell(),FPlatformTime::Seconds());
        }
        ~FArchiveTrace(){Mark(TEXT("exit"),true);}
    } Trace(Ar,*this,bOutSuccess);
    FMoverDataStructBase::NetSerialize(Ar,Map,bOutSuccess);
    Ar<<ProtocolVersion;
    Trace.Mark(TEXT("protocol"),false);
    if(ProtocolVersion!=2&&ProtocolVersion!=3&&ProtocolVersion!=5&&ProtocolVersion!=6&&ProtocolVersion!=9&&ProtocolVersion!=10&&ProtocolVersion!=11){bOutSuccess=false;return false;}
    Ar<<bAuthorityBundle<<GeometryRevision<<Epoch<<Frame<<NativeOrigin<<Revision<<OwnId<<PendingTarget<<PendingJump<<bPendingActive;
    // Marker rejects pre-CP30 development traversal archives. Other
    // protocols remain byte-for-byte unchanged. Both NP9 peers use this build.
    if(ProtocolVersion==9||ProtocolVersion==10||ProtocolVersion==11){
        if(ProtocolVersion!=APWGv3DynamicPlayground::TraversalNPProtocolRequested()){bOutSuccess=false;return false;}
        uint8 Tagged=uint8(0xa0|PendingAstTransition);
        Ar<<Tagged;
        if(Ar.IsError()||(Tagged&0xfc)!=0xa0){bOutSuccess=false;return false;}
        if(Ar.IsLoading())PendingAstTransition=Tagged&3;
    }else if(Ar.IsLoading())PendingAstTransition=AstNone;
    Trace.Mark(TEXT("header"),false);
    if(Ar.IsLoading()){bColdReseed=false;LocalResyncTicks=0;J3LastAuthorityFrame=0;J3ExactInbox.Reset();}
    // R03: NP5 archive framing only. J3Topology always contains the same
    // canonical full packet; validation, cutover, authority and correction
    // continue to consume exact uncompressed bytes. Legacy NP3 below is
    // byte-identical and does not execute this branch.
    if(ProtocolVersion==5||ProtocolVersion==6||ProtocolVersion==9||ProtocolVersion==10||ProtocolVersion==11){
#if PWGV3_WITH_BOX2D32
        namespace Compact=d32::terrain::j3::npcompact;
        auto Refuse=[&](const TCHAR* Stage){
            bOutSuccess=false;
            UE_LOG(LogPWGv3Physics2D,Warning,TEXT("J3H_NP_SERIALIZE_REFUSED stage=%s loading=%d epoch=%d frame=%d own=%d ar_error=%d"),
                Stage,int32(Ar.IsLoading()),Epoch,Frame,OwnId,int32(Ar.IsError()));
            return false;
        };
        const auto Side=PWGv3J3UE::LocalScaledSide();
        const bool Scaled=ProtocolVersion==6||ProtocolVersion==9||ProtocolVersion==10||ProtocolVersion==11;
        if(!Side||(Scaled?!*Side:(*Side||!APWGv3DynamicPlayground::J3AttachedRequested()))||
           Ar.IsLoading()==Ar.IsSaving())return Refuse(TEXT("mode"));
        const auto Mode=ProtocolVersion==11?Compact::Mode::TraversalStepsScaled:ProtocolVersion==10?Compact::Mode::TraversalOwnersScaled:ProtocolVersion==9?Compact::Mode::TraversalScaled:Scaled?Compact::Mode::Scaled:Compact::Mode::Attached;
        static const bool G6LocalRecipe=[](){
            const auto Recipe=PWGv3J3UE::LocalIntegratedTerrainSeed();
            return Recipe&&*Recipe;
        }();
        const bool Integrated=Mode==Compact::Mode::TraversalScaled&&G6LocalRecipe;
        uint8 Codec=Compact::Version;uint16 RawBytes=0,PackedBytes=0;
        d32::wire::Bytes Encoded;
        if(Ar.IsSaving()){
            if(!Valid())return Refuse(TEXT("save_valid"));
            const auto Raw=std::span<const uint8_t>(J3Topology.GetData(),size_t(J3Topology.Num()));
            auto P=Compact::pack(Raw,Mode);
            if(Mode==Compact::Mode::TraversalStepsScaled){
                auto Local=Compact::packLocal(Raw,d32::wire::HeaderBytes,Compact::rawCap(Mode));
                if(Local&&P&&Local->size()<P->size()){Codec=Compact::OwnersVersion;P=std::move(Local);}
            }
            if(Mode==Compact::Mode::TraversalOwnersScaled){
                auto Local=Compact::packOwners(Raw);
                if(Local&&P&&Local->size()<P->size()){Codec=Compact::OwnersVersion;P=std::move(Local);}
                // Same NP10 packet, complete stateless fast Zlib archive.
                // Keep both existing fallbacks; no clock/rate/gate changes.
                auto Z=PWGv3J3UE::cutcompact::PackArchive(Raw);
                if(Z&&P&&Z->size()<P->size()){Codec=PWGv3J3UE::cutcompact::ArchiveCodec;P=std::move(Z);}
                auto S=PWGv3J3UE::cutcompact::PackShuffledArchive(Raw);
                if(S&&P&&S->size()<P->size()){Codec=PWGv3J3UE::cutcompact::ShuffledArchiveCodec;P=std::move(S);}
                auto Palette=PWGv3J3UE::cutcompact::PackPaletteArchive(Raw);
                if(Palette&&P&&Palette->size()<P->size()){Codec=PWGv3J3UE::cutcompact::PaletteArchiveCodec;P=std::move(Palette);}
            }
            if(Integrated){
                // Preserve the complete NP9 packet; reuse the current
                // lossless archive rather than queueing redundant field bytes.
                auto Z=PWGv3J3UE::cutcompact::PackArchive(Raw,Mode);
                if(Z&&P&&Z->size()<P->size()){Codec=PWGv3J3UE::cutcompact::ArchiveCodec;P=std::move(Z);}
            }
            if(!P||P->size()>65535||J3Topology.Num()>65535)return Refuse(TEXT("pack"));
            RawBytes=uint16(J3Topology.Num());PackedBytes=uint16(P->size());Encoded=std::move(*P);
        }
        Ar<<Codec<<RawBytes<<PackedBytes;
        if(Ar.IsError()||!PWGv3J3UE::cutcompact::ArchiveAllowed(Codec,Mode,Integrated)||RawBytes<d32::wire::HeaderBytes||
           RawBytes>Compact::rawCap(Mode)||!PackedBytes||PackedBytes>Compact::encodedCap(Mode)||
           size_t(PackedBytes)>size_t(RawBytes)+(size_t(RawBytes)+127)/128)return Refuse(TEXT("header"));
        if(Ar.IsLoading())Encoded.resize(PackedBytes);
        Ar.Serialize(Encoded.data(),PackedBytes);
        if(Ar.IsError())return Refuse(TEXT("archive_payload"));
        if(Ar.IsLoading()){
            auto Raw=Codec==PWGv3J3UE::cutcompact::PaletteArchiveCodec?PWGv3J3UE::cutcompact::UnpackPaletteArchive(Encoded,RawBytes,Mode):
                Codec==PWGv3J3UE::cutcompact::ShuffledArchiveCodec?PWGv3J3UE::cutcompact::UnpackShuffledArchive(Encoded,RawBytes,Mode):
                Codec==PWGv3J3UE::cutcompact::ArchiveCodec?PWGv3J3UE::cutcompact::UnpackArchive(Encoded,RawBytes,Mode,Integrated):
                Codec==Compact::OwnersVersion?Compact::unpackLocal(Encoded,RawBytes,d32::wire::HeaderBytes,Compact::rawCap(Mode)):Compact::unpack(Encoded,RawBytes,Mode);
            if(!Raw||!d32::terrain::j3::npSyntax(*Raw,ProtocolVersion,
               {Epoch,Frame,Revision,GeometryRevision,NativeOrigin,OwnId,bAuthorityBundle}))return Refuse(TEXT("unpack_or_stamp"));
            Bodies.Reset();J3Topology.Reset();J3Topology.Append(Raw->data(),int32(Raw->size()));
        }
        if(!Valid())return Refuse(TEXT("final_valid"));
        bOutSuccess=true;
        if(bAuthorityBundle&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3PhaseTrace"))){
            UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3H_NP_ARCHIVE loading=%d epoch=%d frame=%d geometry=%d own=%d raw=%d packed=%d codec=%d"),
                int32(Ar.IsLoading()),Epoch,Frame,GeometryRevision,OwnId,int32(RawBytes),int32(PackedBytes),int32(Codec));
            if(Ar.IsLoading())UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3_NP_DESERIALIZED epoch=%d frame=%d geometry=%d own=%d bytes=%d"),
                Epoch,Frame,GeometryRevision,OwnId,int32(RawBytes));
        }
        return true;
#else
        bOutSuccess=false;return false;
#endif
    }
    if(ProtocolVersion==3){
#if PWGV3_WITH_BOX2D32
        const auto Profile=d32::terrain::j3::npProfile(ProtocolVersion);
        if(!Profile){bOutSuccess=false;return false;}
        if(Ar.IsSaving()&&!Valid()){bOutSuccess=false;return false;}
        uint16 Bytes=Ar.IsSaving()?uint16(J3Topology.Num()):0;Ar<<Bytes;
        if(Bytes<d32::wire::HeaderBytes||Bytes>d32::wire::profileCap(*Profile)||Ar.IsError()){bOutSuccess=false;return false;}
        if(Ar.IsLoading()){Bodies.Reset();J3Topology.SetNumUninitialized(Bytes);}
        Ar.Serialize(J3Topology.GetData(),Bytes);
        bOutSuccess=!Ar.IsError()&&Valid();
        // Diagnostic only. NetSerialize is not a trusted AP admission hook;
        // never update a local domain or authority watermark from this call.
        if(bOutSuccess&&Ar.IsLoading()&&bAuthorityBundle&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3PhaseTrace")))
            UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3_NP_DESERIALIZED epoch=%d frame=%d geometry=%d own=%d bytes=%d"),
                Epoch,Frame,GeometryRevision,OwnId,int32(Bytes));
        return bOutSuccess;
#else
        bOutSuccess=false;return false;
#endif
    }
    if(Ar.IsLoading())J3Topology.Reset();
    uint8 Count=Ar.IsSaving()?uint8(Bodies.Num()):0;Ar<<Count;
    if(Count<2||Count>16){bOutSuccess=false;return false;}
    if(Ar.IsLoading())Bodies.SetNum(Count);
    for(auto& B:Bodies)Ar<<B.Id<<B.Kind<<B.Position<<B.Velocity<<B.HX<<B.HZ<<B.Mass<<B.Angle<<B.Omega<<B.Target<<B.Jump<<B.LastCommandFrame<<B.bActive;
    bOutSuccess=!Ar.IsError()&&Valid();return bOutSuccess;
}
bool FPWGv3D32SyncState::ShouldReconcile(const FMoverDataStructBase& Other)const{
    const auto& A=static_cast<const FPWGv3D32SyncState&>(Other);
    if(ProtocolVersion==3||ProtocolVersion==5||ProtocolVersion==6||ProtocolVersion==9||ProtocolVersion==10||ProtocolVersion==11||A.ProtocolVersion==3||A.ProtocolVersion==5||A.ProtocolVersion==6||A.ProtocolVersion==9||A.ProtocolVersion==10||A.ProtocolVersion==11){
        // Exact matching predictions can otherwise suppress all NP corrections,
        // starving the persistent domain of confirmed authority until its
        // 30-tick speculative lead expires. Refresh at 12 ticks, well
        // within the existing lead, without relaxing any mismatch checks.
        const bool bMismatch=ProtocolVersion!=A.ProtocolVersion||LocalResyncTicks>0||A.LocalResyncTicks>0||
            GeometryRevision!=A.GeometryRevision||Epoch!=A.Epoch||Frame!=A.Frame||
            NativeOrigin!=A.NativeOrigin||Revision!=A.Revision||OwnId!=A.OwnId||
            PendingTarget!=A.PendingTarget||PendingJump!=A.PendingJump||bPendingActive!=A.bPendingActive||
            PendingAstTransition!=A.PendingAstTransition||J3Topology!=A.J3Topology;
        if(bMismatch){
            if((A.ProtocolVersion==3||A.ProtocolVersion==5||A.ProtocolVersion==6||A.ProtocolVersion==9||A.ProtocolVersion==10||A.ProtocolVersion==11)&&A.bAuthorityBundle&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3PhaseTrace"))&&
                (LocalResyncTicks>0||GeometryRevision!=A.GeometryRevision||Frame!=A.Frame))
                UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3_NP_RECONCILE_MISMATCH own=%d predicted=%d received=%d predicted_geometry=%d received_geometry=%d held=%d"),
                    OwnId,Frame,A.Frame,GeometryRevision,A.GeometryRevision,LocalResyncTicks);
            return true;
        }
        const bool bEligible=(ProtocolVersion==3||ProtocolVersion==5||ProtocolVersion==6||ProtocolVersion==9||ProtocolVersion==10||ProtocolVersion==11)&&ProtocolVersion==A.ProtocolVersion&&!bAuthorityBundle&&A.bAuthorityBundle;
        const bool bRefresh=bEligible&&(J3LastAuthorityFrame<=0||int64(A.Frame)-int64(J3LastAuthorityFrame)>=12);
#if PWGV3_WITH_BOX2D32
        // Mover's NP liaison compares predicted and received authority sync
        // states on the game thread. Only this actual AP's weak mailbox can
        // observe equality; the consumer still proves native retained history.
        // Keep the accepted periodic correction as a fallback whenever the
        // mailbox is absent, unconsumed or too old. No extra wire authority.
        if(bEligible&&!bRefresh&&IsInGameThread()){
            if(auto Inbox=J3ExactInbox.Pin()){
                Inbox->offer(uint64_t(A.Frame),
                    std::span<const uint8_t>(J3Topology.GetData(),size_t(J3Topology.Num())),
                    std::span<const uint8_t>(A.J3Topology.GetData(),size_t(A.J3Topology.Num())));
            }
        }
#endif
        if(bRefresh)UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3_AUTHORITY_REFRESH frame=%d last=%d"),A.Frame,J3LastAuthorityFrame);
        return bRefresh;
    }
    const bool bCost=FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4CostProbe"));
    const bool bIdleStamp=FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4IdleStampReconcile"));
    if(bCost||bIdleStamp){
        // Counterfactual old result plus narrow proposed exception. Only the
        // timestamp of an exactly neutral REMOTE pawn can be irrelevant:
        // the bounded remote hold repeats target=0, active=false, never jump.
        // Own timestamps, non-neutral remote commands, topology and all
        // original numerical thresholds remain unchanged.
        uint32 Hard=0;bool bNeutralStamp=false;
        if(LocalResyncTicks>0||A.LocalResyncTicks>0)Hard|=1u;
        if(ProtocolVersion!=A.ProtocolVersion||GeometryRevision!=A.GeometryRevision||Epoch!=A.Epoch||Frame!=A.Frame||NativeOrigin!=A.NativeOrigin||Revision!=A.Revision||OwnId!=A.OwnId||Bodies.Num()!=A.Bodies.Num())Hard|=2u;
        if(bPendingActive!=A.bPendingActive||FMath::Abs(PendingTarget-A.PendingTarget)>1||FMath::Abs(PendingJump-A.PendingJump)>1)Hard|=4u;
        if(Bodies.Num()==A.Bodies.Num())for(int32 I=0;I<Bodies.Num();++I){
            const auto& B=Bodies[I];const auto& C=A.Bodies[I];
            const bool bSameBody=B.Id==C.Id&&B.Kind==C.Kind&&B.HX==C.HX&&B.HZ==C.HZ&&B.Mass==C.Mass;
            if(!bSameBody)Hard|=8u;
            if(B.LastCommandFrame!=C.LastCommandFrame){
                if(bSameBody&&B.Kind==2&&B.Id!=OwnId&&C.Id!=A.OwnId&&
                   !B.bActive&&!C.bActive&&B.Target==0&&C.Target==0&&B.Jump==0&&C.Jump==0)
                    bNeutralStamp=true;
                else Hard|=16u;
            }
            if(FMath::Abs(B.Jump-C.Jump)>1||FMath::Abs(B.Target-C.Target)>1||B.bActive!=C.bActive)Hard|=32u;
            if(!B.Position.Equals(C.Position,2.))Hard|=64u;
            if(!B.Velocity.Equals(C.Velocity,20.))Hard|=128u;
            if(FMath::Abs(B.Angle-C.Angle)>.05||FMath::Abs(B.Omega-C.Omega)>.2)Hard|=256u;
        }
        const bool bOld=Hard!=0||bNeutralStamp;
        const bool bEligible=bNeutralStamp&&Hard==0&&!bAuthorityBundle&&A.bAuthorityBundle&&Valid()&&A.Valid();
        const bool bNew=bOld&&!(bIdleStamp&&bEligible);
        if(bCost)UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020D4_RECONCILE epoch=%d frame=%d auth_epoch=%d auth_frame=%d own=%d mask=%u neutral_stamp=%d eligible=%d old=%d actual=%d"),
            Epoch,Frame,A.Epoch,A.Frame,OwnId,Hard,int32(bNeutralStamp),int32(bEligible),int32(bOld),int32(bNew));
        return bNew;
    }
    if(LocalResyncTicks>0||A.LocalResyncTicks>0)return true; // next authority receipt must reconcile a held prediction
    if(ProtocolVersion!=A.ProtocolVersion||GeometryRevision!=A.GeometryRevision||Epoch!=A.Epoch||Frame!=A.Frame||NativeOrigin!=A.NativeOrigin||Revision!=A.Revision||OwnId!=A.OwnId||Bodies.Num()!=A.Bodies.Num()||bPendingActive!=A.bPendingActive||FMath::Abs(PendingTarget-A.PendingTarget)>1||FMath::Abs(PendingJump-A.PendingJump)>1)return true;
    for(int32 I=0;I<Bodies.Num();++I){const auto& B=Bodies[I];const auto& C=A.Bodies[I];
        if(B.Id!=C.Id||B.Kind!=C.Kind||B.HX!=C.HX||B.HZ!=C.HZ||B.Mass!=C.Mass||B.LastCommandFrame!=C.LastCommandFrame||FMath::Abs(B.Jump-C.Jump)>1||!B.Position.Equals(C.Position,2.)||!B.Velocity.Equals(C.Velocity,20.)||FMath::Abs(B.Angle-C.Angle)>.05||FMath::Abs(B.Omega-C.Omega)>.2||FMath::Abs(B.Target-C.Target)>1||B.bActive!=C.bActive)return true;}
    return false;
}
void FPWGv3D32SyncState::Interpolate(const FMoverDataStructBase& From,const FMoverDataStructBase& To,float Pct){
    *this=static_cast<const FPWGv3D32SyncState&>(Pct<.5f?From:To);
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
bool FPWGv3AstInputCmd::NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
    // New pilot build on both peers. Tag the original air and new drop
    // raw bits; neither can carry a target or state claim.
    if(Ar.IsSaving()&&(AirCheck>1||DropCheck>1)){bOutSuccess=false;return false;}
    uint8 Bits=uint8(AirCheck|(DropCheck<<1));
    Ar.SerializeBits(&Bits,2);
    if(Ar.IsLoading()){AirCheck=Bits&1;DropCheck=(Bits>>1)&1;}
    // Opt-in reproduction only. Observe the existing wire without changing its layout.
    if(!Ar.IsError()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ClimbSmoke"))){
        static int32 Written[2]={},Read[2]={};
        int32& Count=(Ar.IsLoading()?Read:Written)[AirCheck?1:0];
        if(Count<(AirCheck?12:2)){
            ++Count;
            UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP060_AST_REMOTE_CODEC reading=%d ordinal=%d air=%d engine=%llu"),
                int32(Ar.IsLoading()),Count,int32(AirCheck),(unsigned long long)GFrameCounter);
        }
    }
    bOutSuccess=!Ar.IsError()&&AirCheck<=1&&DropCheck<=1;return bOutSuccess;
}
bool FPWGv3AstGroundCheckCmd::NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
    if(Ar.IsSaving()&&GroundCheck>1){bOutSuccess=false;return false;}
    uint8 Bit=GroundCheck;
    Ar.SerializeBits(&Bit,1);
    if(Ar.IsLoading())GroundCheck=Bit&1;
    bOutSuccess=!Ar.IsError()&&GroundCheck<=1;return bOutSuccess;
}
bool FPWGv3AstReachCmd::NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
    if(Ar.IsSaving()&&(Direction>2||(Confirm&&!Direction))){bOutSuccess=false;return false;}
    uint8 Bits=uint8(Direction|(Confirm?4:0));Ar.SerializeBits(&Bits,3);
    if(Ar.IsLoading()){Direction=Bits&3;Confirm=0;}
    if(Bits&4)Ar.SerializeBits(&Confirm,64);
    bOutSuccess=!Ar.IsError()&&Direction<=2&&(!(Bits&4)||(Direction&&Confirm));
    return bOutSuccess;
}
bool FPWGv3AstHopCheckCmd::NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
    if(Ar.IsSaving()&&HopUp>1){bOutSuccess=false;return false;}
    uint8 Bit=HopUp;
    Ar.SerializeBits(&Bit,1);
    if(Ar.IsLoading())HopUp=Bit&1;
    bOutSuccess=!Ar.IsError()&&HopUp<=1;return bOutSuccess;
}
bool FPWGv3AstHopDownCheckCmd::NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
    if(Ar.IsSaving()&&HopDown>1){bOutSuccess=false;return false;}
    uint8 Bit=HopDown;
    Ar.SerializeBits(&Bit,1);
    if(Ar.IsLoading())HopDown=Bit&1;
    bOutSuccess=!Ar.IsError()&&HopDown<=1;return bOutSuccess;
}
bool FPWGv3AstBackHopCheckCmd::NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
    if(Ar.IsSaving()&&Intent>2){bOutSuccess=false;return false;}
    uint8 Bits=Intent;Ar.SerializeBits(&Bits,2);
    if(Ar.IsLoading())Intent=Bits&3;
    bOutSuccess=!Ar.IsError()&&Intent<=2;return bOutSuccess;
}
bool PWGv3PhysicsRuntime::NativeAstInputRequested(){
    const auto* Args=FCommandLine::Get();
    const bool Local=FParse::Param(Args,TEXT("PWGv3GP060CompleteBasin"))&&
        FParse::Param(Args,TEXT("PWGv3GP060BasinAstLive"))&&
        FParse::Param(Args,TEXT("SirrohDeveloperNoSave"))&&!APWGv3DynamicPlayground::J3Requested();
    return Dynamic()&&(APWGv3DynamicPlayground::TraversalNPRequested()||Local)&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchIngress"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstInput"));
}
bool PWGv3PhysicsRuntime::InstallAstInputHooks(const void* Module){
    // Leave general ownership and visual guards inactive until their native
    // semantics are implemented. The BPC input hook is explicitly scoped.
    return pwg::traversal::InstallAstBlueprintHooks(Module,{
        [](const APawn&){return false;},&AstRoute,
        [](const APawn& P,FPWGv3AstVisual& V){
            auto* W=APWGv3DynamicPlayground::Find(P.GetWorld());
            if(GAstReplay||!W||!W->NativeAstVisual(P,V,true))return false;
            if(V.ReachSequence&&P.IsLocallyControlled()){
                const auto* D=AstProducer(P);
                if(!D||D->AstHopHeld!=V.ReachDirection||D->AstLastBackHopSampleFrame>GFrameCounter||
                   GFrameCounter-D->AstLastBackHopSampleFrame>1)V.ReachSequence=0;
            }
            return true;
        },&AstPartialOwns,&AstLedgeIntent,
        [](const APawn& P,double Right,double Forward,FPWGv3AstBeamRead& Out){
            Out={};
            if(!IsInGameThread()||!P.IsLocallyControlled()||!PWGv3PhysicsRuntime::NativeAstInputRequested()||
               APWGv3DynamicPlayground::TraversalNPProtocolRequested()!=10||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredBeam")))return false;
            const auto* M=P.FindComponentByClass<UMoverComponent>();
            auto* W=APWGv3DynamicPlayground::Find(P.GetWorld());
            if(!M||!W||!PWGv3PhysicsRuntime::IsInstalled(*M))return false;
            if(!GAstReplay&&AstProducer(P))W->NativeAstBeam(P,Right,Forward,Out);
            return true;
        },[](const APawn& P,FPWGv3AstBeamRead& Out){
            auto* W=APWGv3DynamicPlayground::Find(P.GetWorld());
            return !GAstReplay&&W&&W->NativeAstBeam(P,0.,0.,Out,true);
        }});
}
void PWGv3PhysicsRuntime::RemoveAstInputHooks(const void* Module){
    pwg::traversal::RemoveAstBlueprintHooks(Module);
}
void UPWGv3PlanarMode::ProduceInput_Implementation(int32 SimTimeMs, FMoverInputCmdContext& InputCmdResult){
    (void)SimTimeMs;
    if(PWGv3PhysicsRuntime::NativeAstInputRequested()){
        auto* M=GetMoverComponent();
        auto* Pn=M?Cast<APawn>(M->GetOwner()):nullptr;
        if(Pn&&Pn->IsLocallyControlled()&&LookupWrapper(*M,WrapperName)==this){
            auto& Cmd=InputCmdResult.InputCollection.FindOrAddMutableDataByType<FPWGv3AstInputCmd>();
            Cmd.AirCheck=Cmd.DropCheck=0;
            // The attached original CheckParkour uses the same fixed
            // input command even when ordinary ground witness is off.
            auto* GroundCmd=(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundWitness"))||
                (FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HangUp"))&&
                 (FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))||
                  FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstLive")))))?
                &InputCmdResult.InputCollection.FindOrAddMutableDataByType<FPWGv3AstGroundCheckCmd>():nullptr;
            if(GroundCmd)GroundCmd->GroundCheck=0;
            auto* HopCmd=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Hop"))?
                &InputCmdResult.InputCollection.FindOrAddMutableDataByType<FPWGv3AstHopCheckCmd>():nullptr;
            if(HopCmd)HopCmd->HopUp=0;
            auto* HopDownCmd=HopCmd?&InputCmdResult.InputCollection.FindOrAddMutableDataByType<FPWGv3AstHopDownCheckCmd>():nullptr;
            if(HopDownCmd)HopDownCmd->HopDown=0;
            auto* ReachCmd=HopCmd&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FarHop"))?
                &InputCmdResult.InputCollection.FindOrAddMutableDataByType<FPWGv3AstReachCmd>():nullptr;
            if(ReachCmd){ReachCmd->Direction=0;ReachCmd->Confirm=0;}
            auto* BackCmd=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHop"))?
                &InputCmdResult.InputCollection.FindOrAddMutableDataByType<FPWGv3AstBackHopCheckCmd>():nullptr;
            if(BackCmd)BackCmd->Intent=0;
            static uint32 Seen=0;
            if(Seen<4){
                ++Seen;
                UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_PRODUCE_TICK pawn=%s role=%d latch=%d registered=%d"),
                    *GetNameSafe(Pn),int32(Pn->GetLocalRole()),int32(bAstAirCheck),int32(M->InputProducers.Contains(this)));
            }
            const auto* PS=Pn->GetPlayerState<APWGv3SandboxPlayerState>();
            const auto* GS=GameState(*M);
            // Original automatic Beam check. In native PWG the old
            // Get_MoveInput branch is not guaranteed to execute. Reuse its
            // exact BPC function, only for the admitted local producer.
            if(!GAstReplay&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredBeam"))&&AstProducer(*Pn)==this){
                const int32 Result=pwg::traversal::InvokeOriginalAstBeamCheck(*Pn);
                if(GFrameCounter%60==0)UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_BEAM_SCHEDULE pawn=%s role=%d result=%d"),*GetNameSafe(Pn),int32(Pn->GetLocalRole()),Result);
            }
            // The authored X caller's old E_MovementMode switch may not
            // run in this 2D pilot. Recover ONLY an actual controller
            // key edge; call the original BPC, never synthesize its bit.
            if(!GAstReplay&&AstPartialOwns(*Pn,EPWGv3AstInput::CheckParkourDrop)){
                auto* PC=Cast<APlayerController>(Pn->GetController());
                if(PC&&PC->WasInputKeyJustPressed(EKeys::X)&&AstLastDropFrame!=GFrameCounter){
                    const int32 Result=pwg::traversal::InvokeOriginalAstDropCheck(*Pn);
                    UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_DROP_SCHEDULE pawn=%s role=%d result=%d latch=%d"),
                        *GetNameSafe(Pn),int32(Pn->GetLocalRole()),Result,int32(bAstDropCheck));
                }
            }
            // CP810: the ordinary producer supplied real input, but the
            // legacy Parkour Movement Input dispatch never reached the ledge
            // bridge. Sample the original BPC pins before the existing Hop
            // serializer (and before Space/FarHop confirmation). Do not
            // derive an action from generic Mover intent or a key code.
            FPWGv3AstVisual AttachedLedge;
            const auto* NormalInput=InputCmdResult.InputCollection.FindDataByType<FCharacterDefaultInputs>();
            const bool SameLedgeOwner=PS&&GS&&AstHopController.Get()==Pn->GetController()&&
                AstHopPawnEpoch==PS->PawnEpoch&&AstHopReadyEpoch==GS->ReadyEpoch;
            if((HopCmd||BackCmd)&&!GAstReplay&&PS&&GS&&GS->bFixtureReady&&Pn->GetController()&&
               NormalInput&&!NormalInput->GetMoveInput_WorldSpace().ContainsNaN()&&
               AstLastLedgeScheduleFrame!=GFrameCounter&&
               (!SameLedgeOwner||AstLastBackHopSampleFrame!=GFrameCounter)&&
               AstProducer(*Pn)==this&&AstHopVisual(*Pn,AttachedLedge)&&AttachedLedge.bAttached&&AttachedLedge.ParkourState==3){
                AstLastLedgeScheduleFrame=GFrameCounter;
                const int32 Result=pwg::traversal::ScheduleOriginalAstLedgeInput(*Pn);
                const bool Sampled=Result==0&&AstLastBackHopSampleFrame==GFrameCounter&&
                    AstHopController.Get()==Pn->GetController()&&AstHopPawnEpoch==PS->PawnEpoch&&AstHopReadyEpoch==GS->ReadyEpoch;
                // Failed read/owner change never preserves a stale BackHop
                // hold to mask the existing outward-direction release.
                if(!Sampled){AstHopHeld=AstHopCheck=0;bAstBackHopHeld=bAstBackHopCheck=false;AstLastBackHopSampleFrame=MAX_uint64;}
                if(AstHopCheck||bAstBackHopCheck||(!Sampled&&GFrameCounter%60==0))
                    UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_LEDGE_SCHEDULE pawn=%s role=%d engine=%llu result=%d sampled=%d hop=%d back=%d"),
                        *GetNameSafe(Pn),int32(Pn->GetLocalRole()),(unsigned long long)GFrameCounter,Result,int32(Sampled),int32(AstHopCheck),int32(bAstBackHopCheck));
            }
            // As with the original X action, recover only a real local
            // input edge if the old mode switch skipped Check Parkour.
            FPWGv3AstVisual Hang;
            if(!GAstReplay&&!bAstGroundCheck&&!AstReachConfirm&&AstHangVisual(*Pn,Hang)&&(Hang.ApproachState==4||Hang.ApproachState==7)&&Hang.ParkourState==3){
                auto* PC=Cast<APlayerController>(Pn->GetController());
                if(PC&&PC->WasInputKeyJustPressed(EKeys::SpaceBar)){
                    const auto Result=pwg::traversal::InvokeOriginalAstHangCheck(*Pn);
                    UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_HANG_SCHEDULE pawn=%s role=%d result=%d latch=%d"),
                        *GetNameSafe(Pn),int32(Pn->GetLocalRole()),Result,int32(bAstGroundCheck));
                }
            }
            // The authored BPC air check is automatic and parameterless.
            // Schedule that exact Blueprint call in the existing input
            // producer when falling; do not manufacture its raw intent.
            // This also survives an ordinary fixture pawn replacement.
            if(!GAstReplay&&M->GetMovementModeName()==Fall){
                const bool Admitted=AstProducer(*Pn)==this;
                const int32 Result=!Admitted?1:bAstAirCheck?2:
                    pwg::traversal::InvokeOriginalAstAirCheck(*Pn);
                const int32 Diagnostic=Result==2?0:Result;
                if(AstLastSchedule!=Diagnostic){
                    AstLastSchedule=Diagnostic;
                    UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_SCHEDULE pawn=%s role=%d result=%d latch=%d"),
                        *GetNameSafe(Pn),int32(Pn->GetLocalRole()),Result,int32(bAstAirCheck));
                }
            }
            FPWGv3AstVisual HopVisual;
            const bool HopOwned=(HopCmd||BackCmd)&&!GAstReplay&&PS&&GS&&GS->bFixtureReady&&
                AstHopController.Get()==Pn->GetController()&&AstHopPawnEpoch==PS->PawnEpoch&&
                AstHopReadyEpoch==GS->ReadyEpoch&&AstProducer(*Pn)==this&&AstHopVisual(*Pn,HopVisual);
            if(!HopOwned){AstHopHeld=AstHopCheck=0;bAstBackHopHeld=bAstBackHopCheck=false;AstLastBackHopSampleFrame=MAX_uint64;AstHopController.Reset();AstHopPawnEpoch=AstHopReadyEpoch=INDEX_NONE;}
            if(HopOwned&&BackCmd&&AstLastBackHopSampleFrame<=GFrameCounter&&GFrameCounter-AstLastBackHopSampleFrame<=1&&
               bAstBackHopHeld&&!bAstDropCheck&&!bAstGroundCheck&&HopVisual.ParkourState==3){
                BackCmd->Intent=bAstBackHopCheck?1:2;
                if(BackCmd->Intent==1)UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_MOVER_BACKHOP pawn=%s role=%d engine=%llu"),
                    *GetNameSafe(Pn),int32(Pn->GetLocalRole()),(unsigned long long)GFrameCounter);
            }else if(AstLastBackHopSampleFrame>GFrameCounter||GFrameCounter-AstLastBackHopSampleFrame>1)bAstBackHopHeld=false;
            if(BackCmd&&!GAstReplay&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHopWitness"))&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))){
                FPWGv3AstVisual V;
                auto* W=APWGv3DynamicPlayground::Find(Pn->GetWorld());
                auto* PC=Cast<APlayerController>(Pn->GetController());
                if(W&&PC&&W->NativeAstVisual(*Pn,V)&&V.bValid&&V.bAttached){
                    const auto Control=Pn->GetControlRotation();
                    const auto Delta=(Control-V.ClimbPoint.Rotator()).GetNormalized();
                    const auto* Current=InputCmdResult.InputCollection.FindDataByType<FCharacterDefaultInputs>();
                    const auto* Last=M->GetLastInputCmd().InputCollection.FindDataByType<FCharacterDefaultInputs>();
                    const FVector Cur=Current?Current->GetMoveInput_WorldSpace():FVector::ZeroVector;
                    const FVector Prev=Last?Last->GetMoveInput_WorldSpace():FVector::ZeroVector;
                    UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_BACKHOP_PRODUCER pawn=%s role=%d engine=%llu player=%llu epoch=%llu sequence=%llu tick=%llu state=%u approach=%u style=%u mode=%s control_yaw=%.6f ledge_yaw=%.6f delta_yaw=%.6f key_a=%d key_d=%d has_current=%d current_x=%.6f current_y=%.6f current_z=%.6f has_last=%d last_x=%.6f last_y=%.6f last_z=%.6f hop_owned=%d last_ledge_frame=%llu held=%d edge=%d intent=%d"),
                        *GetNameSafe(Pn),int32(Pn->GetLocalRole()),(unsigned long long)GFrameCounter,
                        (unsigned long long)V.WitnessPlayer,(unsigned long long)V.WitnessPawnEpoch,(unsigned long long)V.WitnessSequence,(unsigned long long)V.WitnessTick,
                        unsigned(V.ParkourState),unsigned(V.ApproachState),unsigned(V.ClimbStyle),*M->GetMovementModeName().ToString(),
                        Control.Yaw,V.ClimbPoint.Rotator().Yaw,Delta.Yaw,int32(PC->IsInputKeyDown(EKeys::A)),int32(PC->IsInputKeyDown(EKeys::D)),
                        int32(Current!=nullptr),Cur.X,Cur.Y,Cur.Z,int32(Last!=nullptr),Prev.X,Prev.Y,Prev.Z,
                        int32(HopOwned),(unsigned long long)AstLastBackHopSampleFrame,int32(bAstBackHopHeld),int32(bAstBackHopCheck),int32(BackCmd->Intent));
                }
            }
            if(ReachCmd&&HopOwned&&AstLastBackHopSampleFrame<=GFrameCounter&&GFrameCounter-AstLastBackHopSampleFrame<=1&&
               !bAstDropCheck&&HopVisual.ParkourState==3){
                ReachCmd->Direction=AstHopHeld==1?1:AstHopHeld==-1?2:0;
                if(ReachCmd->Direction&&AstReachConfirm&&AstReachConfirm==HopVisual.ReachSequence&&
                   !bAstGroundCheck&&!(BackCmd&&BackCmd->Intent)&&
                   PS->PawnEpoch==AstInputPawnEpoch&&GS->ReadyEpoch==AstInputReadyEpoch&&AstInputController.Get()==Pn->GetController())
                    ReachCmd->Confirm=AstReachConfirm;
            }
            // Confirmation consumes the original CheckParkour branch,
            // not a second new directional Hop or an automatic air check.
            const bool ReachConfirmed=ReachCmd&&ReachCmd->Confirm;
            if(HopOwned&&HopCmd&&HopDownCmd&&AstHopCheck&&!(BackCmd&&BackCmd->Intent)&&!ReachConfirmed&&!bAstDropCheck&&!bAstGroundCheck&&HopVisual.ParkourState==3){
                HopCmd->HopUp=AstHopCheck==1?1:0;HopDownCmd->HopDown=AstHopCheck==-1?1:0;
                if(AstHopCheck>0){UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_MOVER_HOP_UP pawn=%s role=%d engine=%llu"),
                    *GetNameSafe(Pn),int32(Pn->GetLocalRole()),(unsigned long long)GFrameCounter);}
                else {UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_MOVER_HOP_DOWN pawn=%s role=%d engine=%llu"),
                    *GetNameSafe(Pn),int32(Pn->GetLocalRole()),(unsigned long long)GFrameCounter);}
            }
            if((bAstAirCheck||bAstDropCheck||bAstGroundCheck)&&!GAstReplay&&PS&&GS&&GS->bFixtureReady&&
               PS->PawnEpoch==AstInputPawnEpoch&&GS->ReadyEpoch==AstInputReadyEpoch&&
               AstInputController.Get()==Pn->GetController()&&AstProducer(*Pn)==this){
                Cmd.DropCheck=bAstDropCheck?1:0;
                if(GroundCmd)GroundCmd->GroundCheck=bAstGroundCheck&&!bAstDropCheck?1:0;
                Cmd.AirCheck=bAstAirCheck&&!bAstDropCheck&&!ReachConfirmed&&!(GroundCmd&&GroundCmd->GroundCheck)&&!(HopCmd&&HopCmd->HopUp)&&!(HopDownCmd&&HopDownCmd->HopDown)&&!(BackCmd&&BackCmd->Intent)?1:0;
                if(GroundCmd&&GroundCmd->GroundCheck)UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_MOVER_GROUND pawn=%s role=%d engine=%llu"),*GetNameSafe(Pn),int32(Pn->GetLocalRole()),(unsigned long long)GFrameCounter);
                if(Cmd.DropCheck)UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_MOVER_DROP pawn=%s role=%d engine=%llu"),
                    *GetNameSafe(Pn),int32(Pn->GetLocalRole()),(unsigned long long)GFrameCounter);
                if(Cmd.AirCheck&&!bAstProduceReported){
                    bAstProduceReported=true;
                    UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_AST_MOVER_INPUT pawn=%s role=%d air=1 engine=%llu"),
                        *GetNameSafe(Pn),int32(Pn->GetLocalRole()),(unsigned long long)GFrameCounter);
                }
            }
        }
        // No carry of events across input frames or possession boundaries.
        bAstAirCheck=bAstDropCheck=bAstGroundCheck=bAstBackHopCheck=false;AstHopCheck=0;AstReachConfirm=0;AstInputController.Reset();AstInputPawnEpoch=AstInputReadyEpoch=INDEX_NONE;
    }
    // Preserve the existing native pre-input bootstrap below.
#if PWGV3_WITH_BOX2D32
    if(!WantsD32PreInputBootstrap()||!bD32PreInputArmed||bD32PreInputAttempted||
       bD32NativeTickSeen||!D32NativeInitialState.IsSet())return;
    bD32PreInputAttempted=true;
    auto* M=GetMoverComponent();
    auto* Pawn=M?Cast<APawn>(M->GetOwner()):nullptr;
    const auto* PS=Pawn?Pawn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
    const auto* GS=M?GameState(*M):nullptr;
    auto* L=Pawn?Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
    const auto* Updated=M?M->GetUpdatedComponent():nullptr;
    const auto* NP=M&&M->GetWorld()?M->GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>():nullptr;
    auto Report=[&](const TCHAR* Result){
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020D4_PREINPUT result=%s uid=%u pawn_epoch=%d ready_epoch=%d captured_pawn=%d captured_ready=%d capture_local=%d local=%d view=%d offset=%d confirmed=%d"),
            Result,Pawn?Pawn->GetUniqueID():0,PS?PS->PawnEpoch:INDEX_NONE,GS?GS->ReadyEpoch:INDEX_NONE,
            D32PreInputPawnEpoch,D32PreInputReadyEpoch,D32PreInputFrame,NP?NP->GetFixedTickState().PendingFrame:INDEX_NONE,
            L?L->GetCurrentSimFrame():INDEX_NONE,NP?NP->GetFixedTickState().Offset:INDEX_NONE,NP?NP->GetFixedTickState().ConfirmedFrame:INDEX_NONE);
    };
    if(!IsInGameThread()||!Pawn||!Pawn->IsLocallyControlled()||Pawn->GetLocalRole()!=ROLE_AutonomousProxy||
       !PS||!GS||!GS->bFixtureReady||!L||!Updated||!NP||
       D32PreInputLiaison.Get()!=L||D32PreInputUpdated.Get()!=Updated||
       int64(PS->PawnEpoch)!=int64(D32PreInputPawnEpoch)+1||
       int64(GS->ReadyEpoch)!=int64(D32PreInputReadyEpoch)+1){
        Report(TEXT("refused_identity"));return;
    }
    const auto& T=NP->GetFixedTickState();
    const auto* World=APWGv3DynamicPlayground::Find(M->GetWorld());
    if(!World||World->IsActive()||T.Offset!=0||T.ConfirmedFrame<=T.PendingFrame||
       T.PendingFrame!=D32PreInputFrame||L->GetCurrentSimFrame()!=T.PendingFrame){
        Report(TEXT("refused_mapping"));return;
    }
    FMoverSyncState Pending;
    if(!L->ReadPendingSyncState(Pending)){Report(TEXT("refused_read"));return;}
    // No overwrite of a real frame, even a legitimate zero position. Only a
    // completely empty sync slot is eligible. Aux is left untouched; native
    // KinematicActorSimulation initialization starts it empty.
    if(!Pending.HasSameContents(FMoverSyncState{})){Report(TEXT("preserved_nonempty"));return;}
    const auto& Receipt=*D32NativeInitialState;
    const auto& Cached=M->GetSyncState();
    const auto* N=Receipt.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    const auto* C=Cached.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    if(!N||!C||Receipt.MovementMode.IsNone()||!Cached.HasSameContents(Receipt)||
       Receipt.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>()||
       N->GetLocation_WorldSpace().ContainsNaN()||N->GetLocation_WorldSpace().IsNearlyZero(.01)||
       !N->GetLocation_WorldSpace().Equals(Updated->GetComponentLocation(),.1)||
       !N->GetLocation_WorldSpace().Equals(C->GetLocation_WorldSpace(),.1)||
       !N->GetOrientation_WorldSpace().Equals(C->GetOrientation_WorldSpace(),.1)||
       !N->GetOrientation_WorldSpace().Equals(Updated->GetComponentRotation(),.1)||
       !N->GetVelocity_WorldSpace().IsNearlyZero(.1)||
       !C->GetVelocity_WorldSpace().Equals(N->GetVelocity_WorldSpace(),.1)||
       !N->GetAngularVelocityDegrees_WorldSpace().IsNearlyZero(.1)||
       !C->GetAngularVelocityDegrees_WorldSpace().Equals(N->GetAngularVelocityDegrees_WorldSpace(),.1)){
        Report(TEXT("refused_receipt"));return;
    }
    // Restore the exact captured native sync state into the CURRENT input slot,
    // before native GenerateMove, not by modifying a solver output or the root.
    if(!L->WritePendingSyncState(Receipt)){Report(TEXT("refused_write"));return;}
    FMoverSyncState Readback;
    if(!L->ReadPendingSyncState(Readback)||!Readback.HasSameContents(Receipt)||
       !Readback.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>()||
       !Readback.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>()->GetLocation_WorldSpace().Equals(N->GetLocation_WorldSpace(),.1)){
        Report(TEXT("readback_failed"));Deny(TEXT("preinput_bootstrap_readback"));return;
    }
    bD32NativeBootstrapUsed=true;
    Report(TEXT("restored_native_input"));
#endif
}
void UPWGv3PlanarMode::GenerateMove_Implementation(const FMoverSimContext& Context,const FMoverTickStartData& Start,const FMoverTimeStep& Time,FProposedMove& Out)const{
    TGuardValue<bool> AstReplay(GAstReplay,GAstReplay||bool(Time.bIsResimulating));
    if(!Original)return;
    if(!Time.bIsResimulating&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ClimbSmoke"))){
        const auto* M=GetMoverComponent();
        const auto* P=M?Cast<APawn>(M->GetOwner()):nullptr;
        if(P&&P->GetLocalRole()==ROLE_AutonomousProxy&&P->IsLocallyControlled()){
            const auto* A=Start.InputCmd.InputCollection.FindDataByType<FPWGv3AstInputCmd>();
            const auto* NativeInput=Start.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>();
            const bool Air=A&&A->AirCheck==1;
            const double Move=NativeInput?NativeInput->GetMoveInput_WorldSpace().X:0.;
            static int32 Samples[2]={};int32& N=Samples[Air?1:0];
            if(N<(Air?12:8)&&(Air||(FMath::Abs(Move)>.01&&Time.ServerFrame%17==0))){
                ++N;
                UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP060_AST_LOCAL_FINAL engine=%llu frame=%d present=%d air=%d move=%.3f producers=%d wrapperIndex=%d"),
                    (unsigned long long)GFrameCounter,Time.ServerFrame,int32(A!=nullptr),int32(Air),Move,
                    M->InputProducers.Num(),M->InputProducers.IndexOfByKey(LookupWrapper(*M,WrapperName)));
            }
        }
    }
#if PWGV3_WITH_BOX2D32
    if(auto* M=GetMoverComponent();M&&Dynamic()){
        if(auto* W=APWGv3DynamicPlayground::Find(M->GetWorld());W&&W->IsDesignedRigMover77(*M)){
            Out=FProposedMove{};return;
        }
    }
    if(auto* M=GetMoverComponent())D32ResetProbe(TEXT("generate_enter"),*M,&Start.SyncState,Time.ServerFrame,Time.bIsResimulating);
#endif
    const auto* Support=Start.SyncState.SyncStateCollection.FindDataByType<FPWGv3PlanarSyncState>();
    // USimpleWalkingMode generates spring velocity from the starting world
    // velocity. Present only support-relative velocity for this native call,
    // preserving its actual spring-state edits; restore physical state before solve.
    bool RideCarry=false;
#if PWGV3_WITH_BOX2D32
    if(RidePlatformCarryRequested()&&Support&&Support->SupportId==3&&Support->SupportRevision>0){
        const auto* Seed=Start.SyncState.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        // Same completed native sync state, not a live GT query or future transform.
        RideCarry=Seed&&Seed->ProtocolVersion==10&&Seed->Epoch>0&&Seed->Frame>0&&
            Seed->Revision==Support->SupportRevision&&!Support->Carry.ContainsNaN()&&
            FMath::Abs(Support->Carry.X)<=40.01&&FMath::Abs(Support->Carry.Y)<.01&&FMath::Abs(Support->Carry.Z)<.01;
    }
#endif
    if((Probe()||RideCarry)&&bWalking&&Support&&!Support->Carry.IsNearlyZero()){
        auto* Sync=const_cast<FMoverTickStartData&>(Start).SyncState.SyncStateCollection.FindMutableDataByType<FMoverDefaultSyncState>();
        if(Sync){
            const auto Saved=*Sync;
            Sync->SetTransforms_WorldSpace(Saved.GetLocation_WorldSpace(),Saved.GetOrientation_WorldSpace(),
                Saved.GetVelocity_WorldSpace()-Support->Carry,Saved.GetAngularVelocityDegrees_WorldSpace(),nullptr);
            Original->GenerateMove(Context,Start,Time,Out);
            *Sync=Saved;
            if(RideCarry&&!Time.bIsResimulating&&Time.ServerFrame%15==0)
                UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP040_PLATFORM_GENERATE pawn=%s role=%d native=%d dir=%.6f world_vx=%.6f carry_x=%.6f relative_vx=%.6f proposed_x=%.6f"),
                    *GetNameSafe(GetMoverComponent()?GetMoverComponent()->GetOwner():nullptr),GetMoverComponent()?int32(GetMoverComponent()->GetOwner()->GetLocalRole()):0,
                    Time.ServerFrame,Out.DirectionIntent.X,Saved.GetVelocity_WorldSpace().X,Support->Carry.X,
                    Saved.GetVelocity_WorldSpace().X-Support->Carry.X,Out.LinearVelocity.X);
            return;
        }
    }
    Original->GenerateMove(Context,Start,Time,Out);
}
void UPWGv3PlanarMode::SimulationTick_Implementation(const FSimulationTickParams& Params,FMoverTickEndData& Out){
    TGuardValue<bool> AstReplay(GAstReplay,GAstReplay||bool(Params.TimeStep.bIsResimulating));
    auto* M=GetMoverComponent();
    if(!M||!Original||!OptIn()){Deny(TEXT("adapter_context"));return;}
#if PWGV3_WITH_BOX2D32
    if(Dynamic()){
        if(auto* W=APWGv3DynamicPlayground::Find(M->GetWorld());W&&W->IsDesignedRigMover77(*M)){
            if(!W->PublishDesignedRigOutput66(*M,Params,Out))Deny(TEXT("designed_rig_output66"));
            return;
        }
    }
#endif
#if PWGV3_WITH_BOX2D32
    INTStanceTrace(*M,Params,Out.SyncState);
#endif
    const auto* Settings=M->FindSharedSettings<UCommonLegacyMovementSettings>();
    if(!Settings){Deny(TEXT("missing_native_settings"));return;}
    const auto* Backend=SelectBackend();
    if(!Backend){Deny(TEXT("candidate_missing_or_ambiguous"));return;}
    FPWGv3PlanarSyncState Clock;
    const auto* Prior=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FPWGv3PlanarSyncState>();
    if(Prior)Clock=*Prior;
    const double BaseMs=Params.TimeStep.BaseSimTimeMs;
    if(Probe()&&!Clock.bClockValid){
        if(const auto* GS=GameState(*M);GS&&GS->bFixtureReady){
            Clock.EndWorldMs=GS->GetServerWorldTimeSeconds()*1000.;
            Clock.bClockValid=true;
        }
    }
    // The authoritative start pose and the authoritative geometry clock are
    // one snapshot. On rollback NP may restore a prior state at a differently
    // numbered/timed native frame (observed +2391 ms). Never advance geometry
    // across that remapping; integrate from the restored state's end clock.
    const double WorldTime=(Probe()&&Clock.bClockValid?Clock.EndWorldMs:BaseMs)*.001;
    if(Clock.bClockValid)Clock.WorldOffsetMs=WorldTime*1000.-BaseMs;
    const double StartTime=Activation(*M);
    if(Probe()&&StartTime>0&&!Clock.bClockValid){Deny(TEXT("missing_clock"));return;}
    auto* Diag=LookupWrapper(*M,WrapperName);
    const auto* StartPose=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    if((Probe()||Dynamic())&&Diag&&StartPose&&M->GetOwner()->GetLocalRole()==ROLE_AutonomousProxy){
        if(Diag->Predicted.Num()==0)Diag->Predicted.SetNum(256);
        if(Params.TimeStep.ServerFrame>=0){
            auto& Slot=Diag->Predicted[Params.TimeStep.ServerFrame%256];
            if(Params.TimeStep.bIsResimulating)++Diag->ResimTicks;
            if(Params.TimeStep.bIsFirstResimFrame){
                ++Diag->RollbackCount;
                if(Slot.Frame==Params.TimeStep.ServerFrame&&FMath::Abs(Slot.TimeMs-BaseMs)<.01){
                    double Error=FVector::Dist(Slot.Position,StartPose->GetLocation_WorldSpace());
                    ++Diag->MatchedCorrections;Diag->MaxCorrectionCm=FMath::Max(Diag->MaxCorrectionCm,Error);
                    UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020_ROLLBACK matched=1 frame=%d error_cm=%.6f"),Params.TimeStep.ServerFrame,Error);
                }else UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020_ROLLBACK matched=0 frame=%d"),Params.TimeStep.ServerFrame);
            }
            Slot={Params.TimeStep.ServerFrame,BaseMs,StartPose->GetLocation_WorldSpace()};
        }
    }
    if(Probe()&&Diag&&StartTime>0&&Diag->ObservedEventMs==0){
        Diag->ObservedEventMs=StartTime*1000.;
        const double LeadMs=Diag->ObservedEventMs-WorldTime*1000.;
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020_EVENT_OBSERVED pawn=%s role=%d lead_ms=%.3f frame=%d resim=%d"),*GetNameSafe(M->GetOwner()),int32(M->GetOwner()->GetLocalRole()),LeadMs,Params.TimeStep.ServerFrame,int32(Params.TimeStep.bIsResimulating));
        if(LeadMs<500.){Deny(TEXT("event_arrived_inside_prediction_horizon"));return;}
    }
    const double T0=FPlatformTime::Seconds();
    A::FResolvedTick R;
    auto* DynamicWorld=Dynamic()?APWGv3DynamicPlayground::Find(M->GetWorld()):nullptr;
    if(DynamicWorld&&DynamicWorld->J3ResetBlocked()){
        if(!StartPose||StartPose->GetLocation_WorldSpace().ContainsNaN()){Deny(TEXT("j3_reset_invalid_hold"));return;}
        Out.SyncState=Params.StartState.SyncState;Out.AuxState=Params.StartState.AuxState;Out.MovementEndState.RemainingMs=0;
        if(M->GetOwner()->HasAuthority())DynamicWorld->PublishJ3ResetHeldAuthority(*M,Params,Out,
            Settings->MaxWalkSlopeCosine,bWalking,Settings->GroundMovementModeName,Settings->AirMovementModeName);
        else if(M->GetOwner()->GetLocalRole()==ROLE_AutonomousProxy)DynamicWorld->ObserveJ3ResetHeldAP(*M,Params);
        if(DynamicWorld->J3ResetBlocked())return;
    }
    const bool bAuthorityWorld=DynamicWorld&&DynamicWorld->IsActive()&&M->GetOwner()->HasAuthority();
    bool bD32Prediction=false;
#if PWGV3_WITH_BOX2D32
    FPWGv3D32SyncState D32Seed;
    bool bHostOnlyLocal=false;
    const auto* D32Prior=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
    const bool bJ1=APWGv3DynamicPlayground::J1Requested();
    const bool bJ3=APWGv3DynamicPlayground::J3Requested();
    if(bJ1&&!bJ3){
        if(M->GetWorld()->GetNetMode()!=NM_Standalone||!M->GetOwner()->HasAuthority()||D32Prior||Params.TimeStep.bIsResimulating||!Dynamic()){Deny(TEXT("j1_standalone_only"));return;}
        if(!bAuthorityWorld){
            if(!StartPose||StartPose->GetLocation_WorldSpace().ContainsNaN()){Deny(TEXT("j1_initial_pose"));return;}
            Out.SyncState=Params.StartState.SyncState;Out.AuxState=Params.StartState.AuxState;Out.MovementEndState.RemainingMs=0;return;
        }
    }
    if(bJ3){
        const auto Net=M->GetWorld()->GetNetMode();
        if(!Dynamic()||(Net!=NM_ListenServer&&Net!=NM_Client)||
           (D32Prior&&D32Prior->ProtocolVersion!=3&&D32Prior->ProtocolVersion!=5&&D32Prior->ProtocolVersion!=6&&D32Prior->ProtocolVersion!=9&&D32Prior->ProtocolVersion!=10&&D32Prior->ProtocolVersion!=11)||
           (M->GetOwner()->HasAuthority()&&Params.TimeStep.bIsResimulating)){
            Deny(TEXT("j3_protocol_or_role"));return;
        }
        // No legacy K fallback, even before first replica/authority receipt.
        // Simulated proxies use ordinary Mover NP interpolation; if asked to
        // simulate here, retain the actual start state, never own a solver.
        if(!bAuthorityWorld&&(!D32Prior||M->GetOwner()->GetLocalRole()!=ROLE_AutonomousProxy)){
            if(!StartPose||StartPose->GetLocation_WorldSpace().ContainsNaN()){Deny(TEXT("j3_initial_pose"));return;}
            Out.SyncState=Params.StartState.SyncState;Out.AuxState=Params.StartState.AuxState;Out.MovementEndState.RemainingMs=0;return;
        }
    }
    D32ResetProbe(TEXT("tick_enter"),*M,&Params.StartState.SyncState,Params.TimeStep.ServerFrame,Params.TimeStep.bIsResimulating);
    // A closed generation may not silently turn an old authoritative D32
    // sync state into a speculative K tick, including after a failed reset.
    if(Dynamic()&&D32Prior&&M->GetOwner()->HasAuthority()&&!bAuthorityWorld){Deny(TEXT("retired_authority_seed"));return;}
    // The exact cancelled Joining actor can linger during retirement and
    // native teardown. Hold its actual native pose and strip only its own
    // retired authority seed. Never call Resolve/K/Chaos for this actor.
    if(bAuthorityWorld&&DynamicWorld->IsRetiredJoiningD32Pawn(*M,D32Prior)){
        const auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
        if(Params.TimeStep.bIsResimulating||!C||!StartPose||
           StartPose->GetLocation_WorldSpace().ContainsNaN()||
           !StartPose->GetLocation_WorldSpace().Equals(C->GetComponentLocation(),.1)){
            Deny(TEXT("joining_retired_pose"));return;
        }
        Out.SyncState=Params.StartState.SyncState;Out.AuxState=Params.StartState.AuxState;
        auto& Collection=Out.SyncState.SyncStateCollection;
        Collection.RemoveDataByType(FPWGv3D32SyncState::StaticStruct());
        if(Collection.FindDataByType<FPWGv3D32SyncState>()){Deny(TEXT("joining_retired_seed"));return;}
        Collection.FindOrAddMutableDataByType<FMoverDefaultSyncState>().MoveDirectionIntent=FVector::ZeroVector;
        Out.MovementEndState.RemainingMs=0;return;
    }
    // Pending membership/initial seed is explicitly non-simulating. Preserve
    // the actual native start state; do not generate a K contact trajectory,
    // a fabricated pose, or an invalid D32 seed. Authority admission is clock-owned.
    if(DynamicWorld&&DynamicWorld->IsActive()&&!D32Prior&&
       ((bAuthorityWorld&&DynamicWorld->IsPendingD32Pawn(*M))||M->GetOwner()->GetLocalRole()==ROLE_AutonomousProxy)){
        if(!StartPose||StartPose->GetLocation_WorldSpace().ContainsNaN()){Deny(TEXT("pending_admission_pose"));return;}
        Out.SyncState=Params.StartState.SyncState;Out.AuxState=Params.StartState.AuxState;Out.MovementEndState.RemainingMs=0;
        return;
    }
    if(bAuthorityWorld){
        if(!DynamicWorld->ResolveD32(*M,Params,Settings->MaxWalkSlopeCosine,R,D32Seed,bHostOnlyLocal,Out.SyncState)){Deny(TEXT("dynamic_resolve_failed"));return;}
    }else if(Dynamic()&&D32Prior&&M->GetOwner()->GetLocalRole()==ROLE_AutonomousProxy){
        bD32Prediction=true;
        const auto Prediction=APWGv3DynamicPlayground::PredictD32(*M,Params,Settings->MaxWalkSlopeCosine,*D32Prior,R,D32Seed);
        if(Prediction==EPWGv3D32PredictResult::Rejected){Deny(TEXT("d32_prediction_invalid"));return;}
        if(Prediction==EPWGv3D32PredictResult::AwaitAuthority){
            // Preserve the actual start pose/velocity and previous application
            // tick. No K, no synthetic correction, no fabricated domain step.
            const auto* Capsule=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
            if(!StartPose||!Capsule||StartPose->GetLocation_WorldSpace().ContainsNaN()||
               !StartPose->GetLocation_WorldSpace().Equals(Capsule->GetComponentLocation(),.1)||!Diag){Deny(TEXT("d32_resync_invalid_pose"));return;}
            const double Now=FPlatformTime::Seconds();
            if(Diag->D32AwaitSince<=0)Diag->D32AwaitSince=Now;
            const bool Limit=D32Prior->LocalResyncTicks>=(bJ3?1800:120)||Now-Diag->D32AwaitSince>(bJ3?30.:2.);
            if(Limit&&(!bJ3||(D32Prior->ProtocolVersion!=6&&D32Prior->ProtocolVersion!=9&&D32Prior->ProtocolVersion!=10&&D32Prior->ProtocolVersion!=11)||
                Now-Diag->D32AwaitSince>=double(pwg::j3pace::ProgressWindow::HardSeconds)||
                D32Prior->LocalResyncTicks>=pwg::j3pace::ProgressWindow::HardSeconds*60||
                !APWGv3DynamicPlayground::AllowsScaledTransferWait(*M,*D32Prior))){
                Deny(TEXT("d32_authority_resync_timeout"));return;
            }
            // Only verified progress on the existing scaled replica channel
            // can hold beyond the legacy limit. No changed pose, tick, credit,
            // ready flag or NP authorization. The owner enforces idle/hard cap.
            if(Limit&&D32Prior->LocalResyncTicks%300==0)
                UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP031_SCALED_AWAIT_PROGRESS epoch=%d held_ticks=%d elapsed=%.3f"),
                    D32Prior->Epoch,D32Prior->LocalResyncTicks,Now-Diag->D32AwaitSince);
            Out.SyncState=Params.StartState.SyncState;Out.AuxState=Params.StartState.AuxState;
            auto& Held=Out.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FPWGv3D32SyncState>();
            Held=*D32Prior;Held.bAuthorityBundle=false;Held.bColdReseed=false;Held.LocalResyncTicks=D32Prior->LocalResyncTicks+1;
            Out.MovementEndState.RemainingMs=0;
            if(Held.LocalResyncTicks==1||Held.LocalResyncTicks%15==0)
                UE_LOG(LogPWGv3Physics2D,Warning,TEXT("GP020D32_AWAIT_AUTHORITY epoch=%d domain_frame=%d native_frame=%d held_ticks=%d"),Held.Epoch,Held.Frame,Params.TimeStep.ServerFrame,Held.LocalResyncTicks);
            return;
        }
        if(Diag&&Diag->D32AwaitSince>0){UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020D32_RESYNC_SOLVED epoch=%d frame=%d"),D32Seed.Epoch,D32Seed.Frame);Diag->D32AwaitSince=0;}
    }else
#else
    if(bAuthorityWorld){
        if(!DynamicWorld->Resolve(*M,Params,bWalking,Settings->MaxWalkSlopeCosine,R)){Deny(TEXT("dynamic_resolve_failed"));return;}
    }else
#endif
    {
#if PWGV3_WITH_BOX2D32
        // UE fixed NP may reset the WORLD offset to zero on the replacement
        // AP's first receipt (LastConsumedInputFrame==INDEX_NONE). A new
        // instance can then read a default ring slot instead of its actual
        // native initialized state. Preserve the observed initialization
        // once, without solver step, forced root, or synthetic D32 state.
        if(Dynamic()&&!WantsD32PreInputBootstrap()&&Diag&&!Diag->bD32NativeTickSeen&&!Diag->bD32NativeBootstrapUsed&&
           Diag->D32NativeInitialState.IsSet()&&!D32Prior&&
           M->GetOwner()->GetLocalRole()==ROLE_AutonomousProxy&&
           !Params.TimeStep.bIsResimulating&&DynamicWorld&&!DynamicWorld->IsActive()){
            const auto* Pawn=Cast<APawn>(M->GetOwner());
            const auto* PS=Pawn?Pawn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
            const auto* GS=GameState(*M);
            const auto* NP=M->GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
            const auto* Native=Diag->D32NativeInitialState->SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
            const auto* Updated=M->GetUpdatedComponent();
            const auto* Cached=M->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
            if(PS&&PS->PawnEpoch>1&&GS&&GS->ReadyEpoch>0&&GS->bFixtureReady&&NP&&
               NP->GetFixedTickState().Offset==0&&NP->GetFixedTickState().ConfirmedFrame>NP->GetFixedTickState().PendingFrame&&
               !Cached&&StartPose&&StartPose->GetLocation_WorldSpace().IsNearlyZero(.01)&&StartPose->GetVelocity_WorldSpace().IsNearlyZero(.01)&&
               Native&&Updated&&!Native->GetLocation_WorldSpace().IsNearlyZero(.01)&&
               Native->GetLocation_WorldSpace().Equals(Updated->GetComponentLocation(),.1)&&
               Native->GetVelocity_WorldSpace().IsNearlyZero(.1)){
                Out.SyncState=Params.StartState.SyncState;Out.AuxState=Params.StartState.AuxState;
                // Copy only the exact prior native initialized movement state.
                // Keep the current mode and other StartData, no new authority.
                Out.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>()=*Native;
                Out.MovementEndState.RemainingMs=0;
                D32ResetProbe(TEXT("hold_selected"),*M,&Params.StartState.SyncState,Params.TimeStep.ServerFrame,Params.TimeStep.bIsResimulating,true);
                Diag->bD32NativeBootstrapUsed=true;
                UE_LOG(LogPWGv3Physics2D,Warning,TEXT("GP020D32_NATIVE_BOOTSTRAP_HOLD pawn_epoch=%d ready_epoch=%d local_frame=%d confirmed=%d"),
                    PS->PawnEpoch,GS->ReadyEpoch,NP->GetFixedTickState().PendingFrame,NP->GetFixedTickState().ConfirmedFrame);
                return;
            }
        }
#endif
        // Client K is speculative only; server switches atomically before any dynamic contact.
        R=A::Resolve([&](double T){return GeometryAt(T,StartTime);},Params,bWalking,
            FMath::Max(2.f,Settings->FloorSweepDistance),Settings->MaxWalkSlopeCosine,.1,WorldTime);
    }
    const double Us=(FPlatformTime::Seconds()-T0)*1000000.0;
    if(!R.bReady){
#if PWGV3_WITH_BOX2D32
        D32ResetProbe(TEXT("resolve_fail"),*M,&Params.StartState.SyncState,Params.TimeStep.ServerFrame,Params.TimeStep.bIsResimulating,true);
        D32Bootstrap(TEXT("resolve_fail"),*M,StartPose,Params.TimeStep.ServerFrame);
#endif
        UE_LOG(LogPWGv3Physics2D,Error,TEXT("GP020_RESOLVE_FAIL mode=%s valid=%d overlap=%d limit=%d step=%f world_ms=%.3f event_ms=%.3f prior_revision=%d prior_end_ms=%.3f frame=%d resim=%d start_z=%.6f"),
            *ModeName.ToString(),R.Move.valid,R.Move.initialOverlap,R.Move.iterationLimit,Params.TimeStep.StepMs,WorldTime*1000.,StartTime*1000.,Clock.Revision,Clock.EndWorldMs,Params.TimeStep.ServerFrame,int32(Params.TimeStep.bIsResimulating),StartPose?StartPose->GetLocation_WorldSpace().Z:0.);
        Deny(TEXT("resolve_failed"));return;
    }
    const auto* NativeFall=Cast<UFallingMode>(Original);
    if(!bAuthorityWorld&&!bD32Prediction&&NativeFall&&R.Move.ground.hit&&NativeFall->bCancelVerticalSpeedOnLanding)R.Move.velocity.z=0;
    if(!A::Commit(*M,Params,Out,R,bWalking,Settings->GroundMovementModeName,Settings->AirMovementModeName)){
        Deny(TEXT("commit_failed"));return;
    }
#if PWGV3_WITH_BOX2D32
    if(Diag){Diag->bD32NativeTickSeen=true;Diag->D32NativeInitialState.Reset();}
    if(bHostOnlyLocal){
        const auto* Pawn=Cast<APawn>(M->GetOwner());
        if(!bAuthorityWorld||!bJ3||!APWGv3DynamicPlayground::J3AttachedRequested()||bD32Prediction||
           Params.TimeStep.bIsResimulating||!Pawn||!Pawn->HasAuthority()||!Pawn->IsLocallyControlled()||
           D32Seed.Epoch!=0||!D32Seed.J3Topology.IsEmpty()||!D32Seed.Bodies.IsEmpty()){
            Deny(TEXT("hostonly_output_owner"));return;
        }
        auto& Collection=Out.SyncState.SyncStateCollection;
        const bool bHadSeed=Collection.FindDataByType<FPWGv3D32SyncState>()!=nullptr;
        // Remove the actual type from the committed Mover output. Do not
        // replace it with an invalid/partial NP5 struct or mutate StartState.
        const bool bRemoved=Collection.RemoveDataByType(FPWGv3D32SyncState::StaticStruct());
        if((bHadSeed&&!bRemoved)||Collection.FindDataByType<FPWGv3D32SyncState>()||
           !Collection.FindDataByType<FMoverDefaultSyncState>()){
            Deny(TEXT("hostonly_output_seed_clear"));return;
        }
        if(D32Prior||bHadSeed)UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020D32_HOSTONLY_SEED_CLEARED native_frame=%d prior=%d removed=%d"),Params.TimeStep.ServerFrame,int32(D32Prior!=nullptr),int32(bRemoved));
    }else if((!bJ1||bJ3)&&(bAuthorityWorld||bD32Prediction)){
        if(!D32Seed.Valid()){
            // Pending attached authority still commits real native pose, but
            // never creates an invalid seed or silently removes an old seed.
            if(!bAuthorityWorld||!APWGv3DynamicPlayground::J3AttachedRequested()||D32Prior){Deny(TEXT("j3h_invalid_seed"));return;}
        }else Out.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FPWGv3D32SyncState>()=D32Seed;
    }
    if(bJ1&&!DynamicWorld->J1Interactive())Out.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>().MoveDirectionIntent=FVector::ZeroVector;
    // Only actual committed output; J2 replay is independently consumed
    // by the next NP StartState. No RPC from this callback.
    if(DynamicWorld&&bJ3&&bD32Prediction&&!bAuthorityWorld)
        DynamicWorld->ObservePreparedAlignedMoverOutput(*M,Out.SyncState,Params.TimeStep.ServerFrame,Params.TimeStep.bIsResimulating!=0);
    if(DynamicWorld&&DynamicWorld->IsActive()){
        auto* Pawn=Cast<APawn>(M->GetOwner());auto* PS=Pawn?Pawn->GetPlayerState():nullptr;const FVector Actual=M->GetOwner()->GetActorLocation();
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020D32_COMMIT player_id=%d role=%d native_frame=%d base_ms=%.3f resim=%d x=%.6f y=%.6f z=%.6f vx=%.6f vz=%.6f seed_epoch=%d seed_frame=%d seed_bodies=%d resolve_us=%.3f cold=%d"),PS?PS->GetPlayerId():INDEX_NONE,int32(M->GetOwner()->GetLocalRole()),Params.TimeStep.ServerFrame,BaseMs,int32(Params.TimeStep.bIsResimulating),Actual.X,Actual.Y,Actual.Z,R.Move.velocity.x,R.Move.velocity.z,D32Seed.Epoch,D32Seed.Frame,D32Seed.Bodies.Num(),Us,int32(bD32Prediction&&D32Seed.bColdReseed));
    }
#endif
    if(Probe()){
        Clock.EndWorldMs=WorldTime*1000.+Params.TimeStep.StepMs;
        Clock.Revision=R.Revision;
        Clock.Carry=bWalking&&R.Move.ground.hit?A::FromPlane(R.Move.ground.bodyVelocity):FVector::ZeroVector;
        Clock.SupportId=R.Move.ground.key.id;
        Clock.SupportRevision=R.Move.ground.key.revision;
        Clock.Anchor=A::FromPlane(R.Move.ground.localAnchor);
        Out.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FPWGv3PlanarSyncState>()=Clock;
    }
#if PWGV3_WITH_BOX2D32
    else if(RidePlatformCarryRequested()&&(bAuthorityWorld||bD32Prediction)){
        // Only this independent NP10 platform owner. Preserve the existing
        // serializable carry record with the completed seed revision. Clear
        // immediately on detachment; no geometry clock or fake moving base.
        FPWGv3PlanarSyncState Ride;
        if(D32Seed.ProtocolVersion==10&&D32Seed.Epoch>0&&D32Seed.Frame>0&&
            R.Move.ground.hit&&R.Move.ground.key.id==3&&R.Move.ground.key.revision==uint32(D32Seed.Revision)){
            const auto Carry=A::FromPlane(R.Move.ground.bodyVelocity);
            if(!Carry.ContainsNaN()&&FMath::Abs(Carry.X)<=40.01&&FMath::Abs(Carry.Y)<.01&&FMath::Abs(Carry.Z)<.01){
                Ride.Carry=Carry;Ride.SupportId=3;Ride.SupportRevision=D32Seed.Revision;
            }
        }
        Out.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FPWGv3PlanarSyncState>()=Ride;
    }
#endif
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
    if(NativeFall&&R.Move.ground.hit
#if PWGV3_WITH_BOX2D32
        &&!Params.TimeStep.bIsResimulating
#endif
    ){
        FFloorCheckResult Floor;
        if(M->GetSimBlackboard_Mutable()->TryGet(CommonBlackboard::LastFloorResult,Floor))
            const_cast<UFallingMode*>(NativeFall)->OnLanded.Broadcast(Settings->GroundMovementModeName,Floor.HitResult);
    }
#if PWGV3_WITH_BOX2D32
    if(bJ3&&APWGv3DynamicPlayground::J3AttachedRequested()&&!Params.TimeStep.bIsResimulating&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3PhaseTrace"))&&
       ((D32Seed.Frame>0&&D32Seed.Frame<=64)||(!D32Prior&&D32Seed.Frame>0)||Params.TimeStep.ServerFrame%60==0)){
        const auto* Actual=Out.SyncState.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        FString Types;for(const auto& Item:Out.SyncState.SyncStateCollection.GetDataArray()){
            if(!Types.IsEmpty())Types+=TEXT(",");
            Types+=Item&&Item->GetScriptStruct()?Item->GetScriptStruct()->GetName():FString(TEXT("null"));
        }
        const auto* Pawn=Cast<APawn>(M->GetOwner());const auto* PS=Pawn?Pawn->GetPlayerState():nullptr;
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3H_NP_OUTPUT player=%d role=%d native=%d prior=%d count=%d types=%s seed=%d protocol=%d epoch=%d frame=%d own=%d raw=%d authority=%d"),
            PS?PS->GetPlayerId():INDEX_NONE,int32(M->GetOwner()->GetLocalRole()),Params.TimeStep.ServerFrame,int32(D32Prior!=nullptr),
            Out.SyncState.SyncStateCollection.GetDataArray().Num(),*Types,int32(Actual!=nullptr),Actual?int32(Actual->ProtocolVersion):INDEX_NONE,
            Actual?Actual->Epoch:INDEX_NONE,Actual?Actual->Frame:INDEX_NONE,Actual?Actual->OwnId:INDEX_NONE,
            Actual?Actual->J3Topology.Num():INDEX_NONE,Actual?int32(Actual->bAuthorityBundle):INDEX_NONE);
    }
#endif
#if PWGV3_WITH_BOX2D32
    if(bAuthorityWorld&&DynamicWorld&&!Params.TimeStep.bIsResimulating&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPFinalize64")))
        DynamicWorld->ObserveDesignedSPCommit64(*M,Out.SyncState,Params.TimeStep.ServerFrame);
#endif
    // Bounded telemetry, generated from actual contact and committed sync state.
    if(Params.TimeStep.ServerFrame%15==0){
        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020_%s_TICK pawn=%s role=%d frame=%d ms=%.2f x=%.3f z=%.3f vx=%.3f vz=%.3f inputvx=%.3f ground=%llu contacts=%u steps=%u us=%.3f revision=%d world_ms=%.3f carry_z=%.3f resim=%d"),
            Dynamic()?TEXT("C"):WantsS()?TEXT("S"):TEXT("K"),*GetNameSafe(M->GetOwner()),int32(M->GetOwner()->GetLocalRole()),Params.TimeStep.ServerFrame,Params.TimeStep.StepMs,R.Move.center.x,R.Move.center.z,R.Move.velocity.x,R.Move.velocity.z,Params.ProposedMove.LinearVelocity.X,
            (unsigned long long)R.Move.ground.key.id,R.Move.count,R.Substeps,Us,R.Revision,WorldTime*1000.,Clock.Carry.Z,int32(Params.TimeStep.bIsResimulating));
    }
    // Visual reference only; collision is entirely planar data. Draw one
    // batch of lines, no per-edge actors. Existing map remains unchanged.
    if(auto* Pawn=Cast<APawn>(M->GetOwner());!APWGv3DynamicPlayground::J1Requested()&&Pawn&&Pawn->IsLocallyControlled()){
        const auto Slice=GeometryAt(WorldTime,StartTime);
        const auto Geometry=Probe()?P::ProbeFixture(Slice.revision):P::SandboxFixture();
        for(const auto& S:Geometry){
            const auto Shift=S.velocity*Slice.localTime;
            DrawDebugLine(Pawn->GetWorld(),FVector(S.a.x+Shift.x,-42,S.a.z+Shift.z),FVector(S.b.x+Shift.x,-42,S.b.z+Shift.z),FColor::Cyan,false,.06f,0,3.f);
        }
        // Nonzero-Y visual-only decoy. No collision proxy, no backend segment.
        if(Probe())DrawDebugLine(Pawn->GetWorld(),FVector(-950,200,0),FVector(-950,200,300),FColor::Magenta,false,.06f,0,6.f);
    }
}
bool PWGv3PhysicsRuntime::IsRequested(){return OptIn();}
bool PWGv3PhysicsRuntime::IsProbeRequested(){return Probe();}
bool PWGv3PhysicsRuntime::IsInstalled(const UMoverComponent& Mover){
    return LookupWrapper(Mover,WrapperName)&&LookupWrapper(Mover,Key(Fall))&&LookupWrapper(Mover,Key(Slide));
}
void PWGv3PhysicsRuntime::PlaceIntegratedAstProducerLast(APawn* Pawn){
    // Blueprint possession may append its full-context movement producer
    // after our initial install. Order only our extension, once if needed,
    // before native NP input production. Never mutate the list inside ProduceInput.
    static const bool Integrated=PWGv3ManualR3::IntegratedTerrainRequested()&&NativeAstInputRequested();
    if(!Integrated||!IsInGameThread()||!Pawn||!Pawn->IsLocallyControlled()||
       Pawn->GetLocalRole()!=ROLE_AutonomousProxy)return;
    auto* M=Pawn->FindComponentByClass<UMoverComponent>();
    if(!M||M->IsBackendAsync()||M->InputProducers.Num()<2)return;
    auto* D=LookupWrapper(*M,WrapperName);
    if(!D)return;
    const int32 At=M->InputProducers.IndexOfByKey(D);
    if(At==INDEX_NONE||At==M->InputProducers.Num()-1)return;
    const auto Adapter=M->InputProducers[At];
    M->InputProducers.RemoveAt(At,1,EAllowShrinking::No);
    M->InputProducers.Add(Adapter);
    UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP060_AST_PRODUCER_ORDER pawn=%s prior=%d final=%d count=%d"),
        *GetNameSafe(Pawn),At,M->InputProducers.Num()-1,M->InputProducers.Num());
}
bool PWGv3PhysicsRuntime::Install(APawn* Pawn,UMoverComponent& Mover){
    if(!OptIn())return true;
    if(!SelectBackend())return false;
    if(!Pawn||!IsInGameThread()||Mover.GetOwner()!=Pawn||Mover.IsBackendAsync())return false;
    if(IsInstalled(Mover)){RegisterAstProducer(*Pawn,Mover);return true;}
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
    if(Probe()||RidePlatformCarryRequested()){
        if(Probe()&&!GeometryAt(0,0).backend)return false;
        Mover.PersistentSyncStateDataTypes.Add(FMoverDataPersistence(FPWGv3PlanarSyncState::StaticStruct(),true));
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
#if PWGV3_WITH_BOX2D32
    if(Dynamic()&&Pawn->GetLocalRole()==ROLE_AutonomousProxy){
        const auto* Updated=Mover.GetUpdatedComponent();
        auto* L=Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
        FMoverSyncState Pending;
        const auto* Cached=Mover.GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(auto* D=LookupWrapper(Mover,WrapperName);D&&Updated&&Cached&&L&&L->ReadPendingSyncState(Pending)){
            const auto* P=Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
            if(P&&!Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>()&&
               P->GetLocation_WorldSpace().Equals(Updated->GetComponentLocation(),.1)&&
               Cached->GetLocation_WorldSpace().Equals(P->GetLocation_WorldSpace(),.1)&&
               P->GetVelocity_WorldSpace().IsNearlyZero(.1))
            {
                D->D32NativeInitialState=MoveTemp(Pending);
                if(WantsD32PreInputBootstrap()){
                    const auto* PS=Pawn->GetPlayerState<APWGv3SandboxPlayerState>();
                    const auto* GS=GameState(Mover);
                    const auto* NP=Pawn->GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();
                    const auto* W=APWGv3DynamicPlayground::Find(Pawn->GetWorld());
                    if(PS&&PS->PawnEpoch>0&&GS&&GS->bFixtureReady&&NP&&W&&W->IsActive()){
                        D->bD32PreInputArmed=true;
                        D->D32PreInputPawnEpoch=PS->PawnEpoch;
                        D->D32PreInputReadyEpoch=GS->ReadyEpoch;
                        D->D32PreInputFrame=NP->GetFixedTickState().PendingFrame;
                        D->D32PreInputLiaison=L;D->D32PreInputUpdated=Updated;
                        Mover.InputProducers.AddUnique(D);
                        UE_LOG(LogPWGv3Physics2D,Display,TEXT("GP020D4_PREINPUT armed uid=%u capture_local=%d view=%d"),Pawn->GetUniqueID(),D->D32PreInputFrame,L->GetCurrentSimFrame());
                    }
                }
            }
        }
    }
    D32ResetProbe(TEXT("install"),Mover,nullptr,INDEX_NONE,false);
    D32Bootstrap(TEXT("install"),Mover,nullptr,INDEX_NONE);
#endif
    RegisterAstProducer(*Pawn,Mover);
    return IsInstalled(Mover);
}

void PWGv3PhysicsRuntime::Observe(APawn* Pawn,UMoverComponent& Mover,FJsonObject& State,double FrameMs){
    if(!Probe()||!Pawn||!IsInstalled(Mover))return;
    const auto* Clock=Mover.GetSyncState().SyncStateCollection.FindDataByType<FPWGv3PlanarSyncState>();
    const auto* Capsule=Pawn->FindComponentByClass<UCapsuleComponent>();
    const auto* GS=GameState(Mover);
    if(!Clock||!Capsule||!GS)return;
    const auto Slice=GeometryAt(Clock->EndWorldMs*.001,Activation(Mover));
    if(!Slice.backend)return;
    const auto& B=*Slice.backend;
    const P::Capsule Cap{Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight(),.1};
    auto J=MakeShared<FJsonObject>();
    J->SetBoolField(TEXT("clock_valid"),Clock->bClockValid);
    J->SetNumberField(TEXT("world_ms"),Clock->EndWorldMs);
    J->SetNumberField(TEXT("event_ms"),GS->PhysicsFixtureStartMs);
    J->SetNumberField(TEXT("revision"),Slice.revision);
    J->SetNumberField(TEXT("sync_revision"),Clock->Revision);
    J->SetNumberField(TEXT("denied_requests"),GS->PhysicsDeniedRequests);
    J->SetNumberField(TEXT("support_id"),Clock->SupportId);
    J->SetNumberField(TEXT("support_revision"),Clock->SupportRevision);
    J->SetNumberField(TEXT("carry_z"),Clock->Carry.Z);
    J->SetNumberField(TEXT("anchor_x"),Clock->Anchor.X);
    J->SetNumberField(TEXT("anchor_z"),Clock->Anchor.Z);
    J->SetNumberField(TEXT("frame_ms"),FrameMs);
    if(auto* D=LookupWrapper(Mover,WrapperName)){
        J->SetNumberField(TEXT("rollbacks"),D->RollbackCount);
        J->SetNumberField(TEXT("matched_corrections"),D->MatchedCorrections);
        J->SetNumberField(TEXT("max_correction_cm"),D->MaxCorrectionCm);
        J->SetNumberField(TEXT("resim_ticks"),D->ResimTicks);
    }
    auto HitJson=[](const P::Hit& H){
        auto Q=MakeShared<FJsonObject>();Q->SetBoolField(TEXT("hit"),H.hit);
        Q->SetNumberField(TEXT("id"),H.key.id);Q->SetNumberField(TEXT("revision"),H.key.revision);
        Q->SetNumberField(TEXT("fraction"),H.fraction);Q->SetNumberField(TEXT("nx"),H.normal.x);
        Q->SetNumberField(TEXT("nz"),H.normal.z);Q->SetNumberField(TEXT("anchor_x"),H.localAnchor.x);
        Q->SetNumberField(TEXT("anchor_z"),H.localAnchor.z);return Q;
    };
    const double Start=FPlatformTime::Seconds();
    const auto T=Slice.localTime;
    const auto Pos=A::ToPlane(Capsule->GetComponentLocation());
    const auto Floor=B.Sweep(Pos,{0,-5},Cap,{},T,0);
    const auto Positive=B.Sweep({-1369,950},{0,-300},Cap,{},T,0);
    const auto Negative=B.Sweep({-971,950},{0,-300},Cap,{},T,0);
    const auto Removed=B.Ray({-125,350},{0,-100},{},T);
    const auto Adjacent=B.Ray({330,300},{0,-300},{},T);
    const auto Clearance=B.Sweep(Pos+P::V{0,2},{100,0},Cap,{},T,0);
    const double Us=(FPlatformTime::Seconds()-Start)*1000000.;
    J->SetObjectField(TEXT("floor"),HitJson(Floor));J->SetObjectField(TEXT("positive_clearance"),HitJson(Positive));
    J->SetObjectField(TEXT("negative_clearance"),HitJson(Negative));J->SetObjectField(TEXT("removed_ray"),HitJson(Removed));
    J->SetObjectField(TEXT("adjacent_ray"),HitJson(Adjacent));J->SetObjectField(TEXT("forward_clearance"),HitJson(Clearance));
    J->SetBoolField(TEXT("old_handle_current"),B.IsCurrent({9,1}));J->SetBoolField(TEXT("adjacent_handle_current"),B.IsCurrent({2,1}));
    J->SetBoolField(TEXT("old_floor_current"),B.IsCurrent({1,1}));
    J->SetNumberField(TEXT("query_us"),Us);
    State.SetObjectField(TEXT("physics2d"),J);
}

#if PWGV3_WITH_BOX2D32 && WITH_DEV_AUTOMATION_TESTS
#include "Physics2D/GP020Terrain/J3GripCutover32.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
// C20: regression of the original pawn, AST ownership gates and native
// Mover based-space contract when PWG is not opted in. Isolated editor
// world only; no BeginPlay, input generation, network command or save.
#include "Misc/ScopeExit.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Components/PrimitiveComponent.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LegacyOptOff,"PWGv3.GP040.C20.LegacyOptOff",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LegacyOptOff::RunTest(const FString&){
    if(!TestTrue(TEXT("explicit non-opted-in process"),
        !PWGv3PhysicsRuntime::IsRequested()&&!PWGv3PhysicsRuntime::NativeAstInputRequested()&&
        !APWGv3DynamicPlayground::Requested()&&!APWGv3DynamicPlayground::TraversalNPRequested()))return false;
    auto* PawnClass=LoadObject<UClass>(nullptr,TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"));
    auto* PoiClass=LoadObject<UClass>(nullptr,TEXT("/Game/POIKit/BP_ClimbPlatform.BP_ClimbPlatform_C"));
    auto* PlatformClass=LoadObject<UClass>(nullptr,TEXT("/Game/Levels/LevelPrototyping/Obstacles/BP_PhysicsObstacle_MovingPlatform.BP_PhysicsObstacle_MovingPlatform_C"));
    if(!TestTrue(TEXT("actual authored pawn and both legacy platform classes"),PawnClass&&PoiClass&&PlatformClass))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    if(!GEngine){World->DestroyWorld(false);return false;}
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pawn=World->SpawnActor<APawn>(PawnClass,FVector(0,0,500),FRotator::ZeroRotator,Spawn);
    if(!TestTrue(TEXT("isolated original pawn before BeginPlay"),Pawn&&!Pawn->HasActorBegunPlay()))return false;
    auto* Mover=Pawn->FindComponentByClass<UMoverComponent>();
    if(!TestNotNull(TEXT("original Mover"),Mover))return false;
    TArray<UActorComponent*> Components;Pawn->GetComponents(Components);
    UActorComponent* Parkour=nullptr;
    for(auto* Component:Components)for(const auto* Class=Component->GetClass();Class;Class=Class->GetSuperClass()){
        if(Class->GetPathName()!=TEXT("/AST_ParkourSystem/Blueprints/ActorComponent/BPC_ParkourSystem.BPC_ParkourSystem_C"))continue;
        if(!TestNull(TEXT("one original BPC"),Parkour))return false;
        Parkour=Component;break;
    }
    if(!TestNotNull(TEXT("original BPC"),Parkour))return false;
    const auto* Can=FindFProperty<FBoolProperty>(Parkour->GetClass(),TEXT("CanAirClimb"));
    const auto* Doing=FindFProperty<FBoolProperty>(Parkour->GetClass(),TEXT("DoingTraversalAction"));
    if(!Can||!Doing)return false;
    const bool BeforeCan=Can->GetPropertyValue_InContainer(Parkour),BeforeDoing=Doing->GetPropertyValue_InContainer(Parkour);
    const auto BeforePose=Pawn->GetActorTransform();
    const auto BeforeProducers=Mover->InputProducers;
    const int32 BeforePersistent=Mover->PersistentSyncStateDataTypes.Num();
    TArray<UBaseMovementMode*> Original;
    for(FName Name:{Walk,Fall,Slide}){
        auto* Mode=Mover->FindMovementModeByName(Name);
        if(!TestTrue(TEXT("original mode exists"),Mode&&!Mode->IsA<UPWGv3PlanarMode>()))return false;
        Original.Add(Mode);
        AddInfo(FString::Printf(TEXT("GP040_LEGACY_MODE name=%s class=%s"),*Name.ToString(),*Mode->GetClass()->GetPathName()));
    }
    // Exercise actual opt-out install and decision guards, not the BPC
    // action itself. None of these branches may produce a gameplay event.
    if(!TestTrue(TEXT("opt-out installation is a no-op"),PWGv3PhysicsRuntime::Install(Pawn,*Mover)&&!PWGv3PhysicsRuntime::IsInstalled(*Mover)))return false;
    if(!TestFalse(TEXT("legacy BPC not owned"),UPWGv3AstBlueprintBridge::IsNativeAstOwned(Parkour)))return false;
    for(auto Intent:{EPWGv3AstInput::CheckParkour,EPWGv3AstInput::CheckParkourDrop,EPWGv3AstInput::AirParkourCheck}){
        bool Success=false;
        if(!TestFalse(TEXT("actual BPC guard returns to original caller"),UPWGv3AstBlueprintBridge::RouteNativeAstInput(Parkour,Intent,Success)))return false;
    }
    if(!TestFalse(TEXT("legacy ledge guard returns to original caller"),UPWGv3AstBlueprintBridge::RouteNativeAstLedgeMovement(Parkour,0.,0.,false,true)))return false;
    if(!TestTrue(TEXT("no legacy BPC state, pawn transform or producer mutation"),
        BeforeCan==Can->GetPropertyValue_InContainer(Parkour)&&BeforeDoing==Doing->GetPropertyValue_InContainer(Parkour)&&
        Pawn->GetActorTransform().Equals(BeforePose)&&BeforeProducers==Mover->InputProducers&&BeforePersistent==Mover->PersistentSyncStateDataTypes.Num()))return false;
    int32 I=0;for(FName Name:{Walk,Fall,Slide})if(!TestTrue(TEXT("exact original mode pointer retained"),Original[I++]==Mover->FindMovementModeByName(Name)))return false;
    // Load both original actors and exercise the engine's own based sync
    // state, preserving an immutable captured base pose until refresh.
    for(auto* Class:{PoiClass,PlatformClass}){
        auto* Actor=World->SpawnActor<AActor>(Class,FVector(0,0,100),FRotator::ZeroRotator,Spawn);
        if(!TestTrue(TEXT("actual original platform spawned"),Actor&&!Actor->HasActorBegunPlay()))return false;
        TInlineComponentArray<UPrimitiveComponent*> Primitives(Actor);
        int32 Checked=0,DynamicChecked=0,PhysicsChecked=0;
        const FName Expected(Class==PoiClass?TEXT("PhysicalBody"):TEXT("Platform"));
        for(auto* Base:Primitives){
            if(!IsValid(Base)||Base->GetFName()!=Expected||!Base->IsRegistered()||Base->GetCollisionEnabled()==ECollisionEnabled::NoCollision||
               Base->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block)continue;
            FVector Pos;FQuat Rot;
            if(!TestTrue(TEXT("native base transform available"),UBasedMovementUtils::GetMovementBaseTransform(Base,NAME_None,Pos,Rot)))return false;
            const FVector Local(23,0,86),WorldPos=Pos+Rot.RotateVector(Local),WorldVel(41,0,0);
            FMoverDefaultSyncState State;
            State.SetTransforms_WorldSpace(WorldPos,FRotator::ZeroRotator,WorldVel,FVector::ZeroVector,Base);
            if(!TestTrue(TEXT("native based sync captures exact source component and roundtrips"),
                State.GetMovementBase()==Base&&State.GetLocation_BaseSpace().Equals(Local,.001)&&
                State.GetLocation_WorldSpace().Equals(WorldPos,.001)&&State.GetVelocity_WorldSpace().Equals(WorldVel,.001)))return false;
            ++Checked;
            const bool DynamicBase=UBasedMovementUtils::IsADynamicBase(Base);
            AddInfo(FString::Printf(TEXT("GP040_LEGACY_BASE class=%s component=%s dynamic=%d local=%s world=%s"),
                *Class->GetPathName(),*Base->GetName(),int32(DynamicBase),*Local.ToString(),*WorldPos.ToString()));
            if(DynamicBase&&!Base->IsSimulatingPhysics()){
                // Move only the disposable isolated platform, never the
                // actual game pawn. Verify the native historical snapshot,
                // refresh and detach with no second displacement.
                const FTransform Old=Base->GetComponentTransform();
                const FVector Shift(17,0,13);
                Base->SetWorldLocation(Old.GetLocation()+Shift,false,nullptr,ETeleportType::None);
                if(!TestTrue(TEXT("captured base remains historical until refresh"),State.GetLocation_WorldSpace().Equals(WorldPos,.001)))return false;
                if(!TestTrue(TEXT("native refresh follows isolated base translation once"),State.UpdateCurrentMovementBase()&&
                    State.GetLocation_WorldSpace().Equals(WorldPos+Shift,.001)&&State.GetLocation_BaseSpace().Equals(Local,.001)))return false;
                const auto Current=State.GetLocation_WorldSpace(),Velocity=State.GetVelocity_WorldSpace();
                State.SetTransforms_WorldSpace(Current,State.GetOrientation_WorldSpace(),Velocity,State.GetAngularVelocityDegrees_WorldSpace(),nullptr);
                Base->SetWorldTransform(Old,false,nullptr,ETeleportType::None);
                if(!TestTrue(TEXT("detached sync retains world pose and velocity without following old base"),!State.GetMovementBase()&&
                    State.GetLocation_WorldSpace().Equals(Current,.001)&&State.GetVelocity_WorldSpace().Equals(Velocity,.001)))return false;
                ++DynamicChecked;
            }else if(DynamicBase&&Base->IsSimulatingPhysics()){
                // Real isolated legacy physics body; test the native engine
                // point-velocity reader against independent rigid-body math.
                // No player input, no support movement or gameplay carry.
                const auto OldV=Base->GetPhysicsLinearVelocity();
                const auto OldW=Base->GetPhysicsAngularVelocityInRadians();
                ON_SCOPE_EXIT {Base->SetPhysicsLinearVelocity(OldV);Base->SetPhysicsAngularVelocityInRadians(OldW);};
                const FVector V(41,0,13),W(0,.5,0);
                Base->SetPhysicsLinearVelocity(V);
                Base->SetPhysicsAngularVelocityInRadians(W);
                const FVector ActualV=Base->GetPhysicsLinearVelocity(),ActualW=Base->GetPhysicsAngularVelocityInRadians();
                if(!TestTrue(TEXT("actual native test body velocity established"),ActualV.Equals(V,.1)&&ActualW.Equals(W,.01)))return false;
                const auto COM=Base->GetCenterOfMass();
                for(const FVector& Offset:{FVector(30,0,0),FVector(-30,0,0),FVector(0,0,20)}){
                    FVector Got;
                    const auto ExpectedVelocity=ActualV+FVector::CrossProduct(ActualW,Offset);
                    if(!TestTrue(TEXT("actual legacy point velocity includes angular contribution exactly once"),
                        UBasedMovementUtils::GetMovementBaseVelocityAtPoint(Base,COM+Offset,Got)&&Got.Equals(ExpectedVelocity,.1)))return false;
                    AddInfo(FString::Printf(TEXT("GP040_LEGACY_POINT_VELOCITY component=%s offset=%s got=%s expected=%s"),
                        *Base->GetName(),*Offset.ToString(),*Got.ToString(),*ExpectedVelocity.ToString()));
                }
                ++PhysicsChecked;
            }
        }
        AddInfo(FString::Printf(TEXT("GP040_LEGACY_PLATFORM class=%s exact_support=%d translated=%d physics=%d"),*Class->GetPathName(),Checked,DynamicChecked,PhysicsChecked));
        if(!TestTrue(TEXT("one exact authored physical support, no debug component"),Checked==1&&
            (Class==PoiClass?DynamicChecked==1:PhysicsChecked==1)))return false;
    }
    return true;
}
// C20: actual original Mover based sweep in an isolated initialized world.
// No real-player input, BeginPlay, gameplay trigger, save or native PWG writer.
#include "Components/BoxComponent.h"
#include "Engine/EngineBaseTypes.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040LegacyBasedSweep,"PWGv3.GP040.C20.LegacyBasedSweep",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040LegacyBasedSweep::RunTest(const FString&){
    if(!TestTrue(TEXT("explicit legacy runtime"),!PWGv3PhysicsRuntime::IsRequested()&&
        !PWGv3PhysicsRuntime::NativeAstInputRequested()&&!APWGv3DynamicPlayground::Requested()))return false;
    auto* PawnClass=LoadObject<UClass>(nullptr,TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"));
    auto* PoiClass=LoadObject<UClass>(nullptr,TEXT("/Game/POIKit/BP_ClimbPlatform.BP_ClimbPlatform_C"));
    if(!PawnClass||!PoiClass||!GEngine)return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);if(!World)return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->InitializeActorsForPlay(FURL());
    if(!TestTrue(TEXT("isolated actor initialization only"),World->AreActorsInitialized()&&!World->HasBegunPlay()))return false;
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Poi=World->SpawnActor<AActor>(PoiClass,FVector(0,0,100),FRotator::ZeroRotator,Spawn);
    if(!Poi)return false;
    UPrimitiveComponent* Base=nullptr;
    TInlineComponentArray<UPrimitiveComponent*> Primitives(Poi);
    for(auto* C:Primitives)if(C->GetFName()==TEXT("PhysicalBody")){
        if(Base)return false;Base=C;
    }
    if(!TestTrue(TEXT("exact actual POI physical support"),Base&&Base->IsRegistered()&&
        UBasedMovementUtils::IsADynamicBase(Base)&&!Base->IsSimulatingPhysics()))return false;
    const auto Bounds=Base->Bounds;
    // Do not assume center of irregular authored collision is walkable.
    // Use real world queries of the observed native capsule shape, bounded
    // support-local sample grid, exact actual component and normal.
    const auto TrialShape=FCollisionShape::MakeCapsule(30.,86.);
    FHitResult Top;bool Found=false;
    FCollisionQueryParams Trace(SCENE_QUERY_STAT(GP040LegacyTop),false);
    for(double X:{0.,-.25,.25,-.5,.5})for(double Y:{0.,-.25,.25,-.5,.5}){
        if(Found)break;
        const FVector Above(Bounds.Origin.X+X*Bounds.BoxExtent.X,Bounds.Origin.Y+Y*Bounds.BoxExtent.Y,Bounds.Origin.Z+Bounds.BoxExtent.Z+200.);
        const FVector Below(Above.X,Above.Y,Bounds.Origin.Z-Bounds.BoxExtent.Z-100.);
        FHitResult Candidate;
        const bool Hit=World->SweepSingleByChannel(Candidate,Above,Below,FQuat::Identity,ECC_Pawn,TrialShape,Trace);
        AddInfo(FString::Printf(TEXT("GP040_LEGACY_SUPPORT_QUERY x=%.3f y=%.3f hit=%d component=%s normal=%s"),X,Y,int32(Hit),*GetNameSafe(Candidate.GetComponent()),*Candidate.ImpactNormal.ToString()));
        if(Hit&&Candidate.bBlockingHit&&!Candidate.bStartPenetrating&&Candidate.GetComponent()==Base&&Candidate.ImpactNormal.Z>.9){
            Top=Candidate;Found=true;
        }
    }
    if(!TestTrue(TEXT("real authored physical support admits native capsule"),Found))return false;
    auto* Pawn=World->SpawnActor<APawn>(PawnClass,Top.Location+FVector(0,0,2),FRotator::ZeroRotator,Spawn);
    if(!Pawn)return false;
    auto* Mover=Pawn->FindComponentByClass<UMoverComponent>();
    auto* Capsule=Pawn->FindComponentByClass<UCapsuleComponent>();
    if(!TestTrue(TEXT("native mover and actual initialized capsule"),
        Mover&&Capsule&&Mover->HasBeenInitialized()&&Mover->GetUpdatedComponent()==Capsule&&
        Mover->GetSimBlackboard_Mutable()&&FMath::IsNearlyEqual(Capsule->GetScaledCapsuleHalfHeight(),86.,.01)&&FMath::IsNearlyEqual(Capsule->GetScaledCapsuleRadius(),30.,.01)&&
        !Pawn->HasActorBegunPlay()&&!Pawn->GetController()&&!PWGv3PhysicsRuntime::IsInstalled(*Mover)))return false;
    const FVector Start=Capsule->GetComponentLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(GP040LegacyFloor),false,Pawn);
    FHitResult Hit;
    const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
    if(!TestTrue(TEXT("native actual capsule sweep finds authored floor"),
        World->SweepSingleByChannel(Hit,Start,Start-FVector(0,0,8),Capsule->GetComponentQuat(),ECC_Pawn,Shape,Query)&&
        Hit.GetComponent()==Base&&!Hit.bStartPenetrating&&Hit.ImpactNormal.Z>.9))return false;
    FFloorCheckResult Floor;Floor.SetFromSweep(Hit,Hit.Distance,true);
    FRelativeBaseInfo Info;Info.SetFromFloorResult(Floor,Start,Mover->GetUpDirection());
    if(!TestTrue(TEXT("actual floor contact establishes original relative base"),Info.UsesSameBase(Base)))return false;
    const auto* Settings=Mover->FindSharedSettings<UCommonLegacyMovementSettings>();
    if(!Settings)return false;
    const auto OriginalLocation=Base->GetComponentLocation();
    const FVector Shift(17,0,0);
    Base->SetWorldLocation(OriginalLocation+Shift,false,nullptr,ETeleportType::None);
    const auto Moved=UBasedMovementUtils::ApplyMovementBaseChange(Mover,Info,Settings->bIgnoreBaseRotation);
    const auto After=Capsule->GetComponentLocation();
    if(!TestTrue(TEXT("actual native capsule carried exactly once"),
        Moved.UsesSameBase(Base)&&After.Equals(Start+Shift,.1)))return false;
    const auto Duplicate=UBasedMovementUtils::ApplyMovementBaseChange(Mover,Moved,Settings->bIgnoreBaseRotation);
    if(!TestTrue(TEXT("unchanged base pose does not carry again"),
        Duplicate.UsesSameBase(Base)&&Capsule->GetComponentLocation().Equals(After,.01)))return false;
    AddInfo(FString::Printf(TEXT("GP040_LEGACY_CARRY start=%s after=%s expected=%s contact=%s"),
        *Start.ToString(),*After.ToString(),*(Start+Shift).ToString(),*Info.ContactLocalPosition.ToString()));
    // Disposable wall fixture, not a gameplay entity or a replacement for
    // original authored support collision. The actual engine sweep must
    // stop the real capsule and adjust contact rather than move through it.
    auto* Wall=World->SpawnActor<AActor>(AActor::StaticClass(),FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
    if(!Wall)return false;
    auto* Box=NewObject<UBoxComponent>(Wall,TEXT("GP040LegacySweepWall"),RF_Transient);
    Wall->AddInstanceComponent(Box);Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(10,100,100));Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Box->SetCollisionObjectType(ECC_WorldStatic);Box->SetCollisionResponseToAllChannels(ECR_Block);
    Box->SetWorldLocation(After+FVector(80,0,0));Box->RegisterComponent();
    Base->SetWorldLocation(OriginalLocation+Shift+FVector(100,0,0),false,nullptr,ETeleportType::None);
    const auto Blocked=UBasedMovementUtils::ApplyMovementBaseChange(Mover,Duplicate,Settings->bIgnoreBaseRotation);
    const auto Final=Capsule->GetComponentLocation();const double Travel=Final.X-After.X;
    if(!TestTrue(TEXT("native based sweep blocks instead of passing wall"),
        Blocked.UsesSameBase(Base)&&Travel>1&&Travel<60&&FMath::IsNearlyEqual(Final.Z,After.Z,.1)&&
        Blocked.ContactLocalPosition.X<Duplicate.ContactLocalPosition.X-20.))return false;
    const auto Stable=UBasedMovementUtils::ApplyMovementBaseChange(Mover,Blocked,Settings->bIgnoreBaseRotation);
    if(!TestTrue(TEXT("blocked contact adjustment is not applied twice"),
        Stable.UsesSameBase(Base)&&Capsule->GetComponentLocation().Equals(Final,.1)))return false;
    AddInfo(FString::Printf(TEXT("GP040_LEGACY_SWEEP travel=%.6f blocked_remaining=%.6f contact_before=%s contact_after=%s"),
        Travel,100.-Travel,*Duplicate.ContactLocalPosition.ToString(),*Blocked.ContactLocalPosition.ToString()));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040NP10FastArchive,"PWGv3.GP040.C13.NP10PaletteArchive",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040NP10FastArchive::RunTest(const FString&){
    namespace C=d32::terrain::j3;namespace W=d32::wire;namespace Z=PWGv3J3UE::cutcompact;
    namespace K=C::npcompact;
    constexpr auto Mode=K::Mode::TraversalOwnersScaled;
    constexpr auto Trv=W::TraversalReceipt::Version2Owners;
    constexpr auto Transport=W::transport::Profile::Scaled;
    constexpr auto Profile=W::Profile::Legacy;
#define NPCHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    FString Dir;
    NPCHECK(FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP040CutoverFixtureDir="),Dir)&&!Dir.IsEmpty());
    NPCHECK(Z::ArchiveAllowed(Z::ArchiveCodec,Mode)&&!Z::ArchiveAllowed(Z::ArchiveCodec,K::Mode::TraversalScaled)&&
        !Z::ArchiveAllowed(Z::ArchiveCodec,K::Mode::Scaled)&&!Z::ArchiveAllowed(Z::ArchiveCodec,K::Mode::Attached));
    unsigned Passed=0;
    for(int Side:{128,256}){
        TArray<uint8> Data;
        const FString Name=FPaths::Combine(Dir,FString::Printf(TEXT("%d-cutover.bin"),Side));
        NPCHECK(FFileHelper::LoadFileToArray(Data,*Name));
        const auto Native=C::gripcutover::decodeNative(std::span<const uint8_t>(Data.GetData(),size_t(Data.Num())),Profile,Transport,Trv);
        NPCHECK(Native);
        for(const auto* Raw:{&Native->completed,&Native->topology}){
            const auto Parsed=W::detail::parseEnvelope(*Raw,Profile,Transport,Trv);NPCHECK(Parsed);
            const auto& Seed=Parsed->topology.seed;
            auto Me=std::find_if(Seed.members.begin(),Seed.members.end(),[&](const auto& m){return m.player==Seed.ownPlayer;});
            NPCHECK(Me!=Seed.members.end());
            FPWGv3D32SyncState State;State.ProtocolVersion=10;State.bAuthorityBundle=true;
            State.Epoch=int32(Seed.epoch);State.Frame=int32(Seed.frame);State.Revision=int32(Seed.revision);
            State.GeometryRevision=int32(Seed.geometryRevision);State.NativeOrigin=int32(Seed.nativeOrigin);State.OwnId=int32(Me->capsule.id);
            State.J3Topology.Append(Raw->data(),int32(Raw->size()));NPCHECK(State.Valid());
            const auto Old=K::packOwners(*Raw);const auto Fast=Z::PackArchive(*Raw);
            NPCHECK(Old&&Fast&&Fast->size()<Old->size()&&Z::UnpackArchive(*Fast,Raw->size(),Mode)==std::optional<W::Bytes>(*Raw));
            NPCHECK(!Z::UnpackArchive(*Fast,Raw->size()+1,Mode)&&!Z::UnpackArchive(*Fast,Raw->size(),K::Mode::TraversalScaled));
            auto Bad=*Fast;Bad.push_back(0);NPCHECK(!Z::UnpackArchive(Bad,Raw->size(),Mode));
            Bad=*Fast;Bad[0]='X';NPCHECK(!Z::UnpackArchive(Bad,Raw->size(),Mode));
            const auto S=Z::PackShuffledArchive(*Raw);
            NPCHECK(S&&S->size()<Fast->size()&&Z::UnpackShuffledArchive(*S,Raw->size(),Mode)==std::optional<W::Bytes>(*Raw));
            NPCHECK(Z::ArchiveAllowed(Z::ShuffledArchiveCodec,Mode)&&!Z::ArchiveAllowed(Z::ShuffledArchiveCodec,K::Mode::TraversalScaled));
            NPCHECK(!Z::UnpackShuffledArchive(*S,Raw->size()+1,Mode)&&!Z::UnpackShuffledArchive(*S,Raw->size(),K::Mode::TraversalScaled));
            auto Extra=*S;Extra.push_back(0);NPCHECK(!Z::UnpackShuffledArchive(Extra,Raw->size(),Mode));
            auto Invalid=*Raw;Invalid[160]=255;Invalid[161]=255;NPCHECK(!Z::ShuffleSegments(Invalid,false));
            Invalid=*Raw;Invalid[0]=0;NPCHECK(!Z::ShuffleSegments(Invalid,false));
            AddInfo(FString::Printf(TEXT("NP10_SHUFFLED_ARCHIVE profile=%d frame=%d fast=%d shuffled=%d"),Side,State.Frame,int32(Fast->size()),int32(S->size())));
            const auto Q=Z::palette::Transform(*Raw),Pal=Z::PackPaletteArchive(*Raw);
            NPCHECK(Q&&Pal&&Pal->size()<S->size()&&Z::palette::Expand(*Q,Raw->size())==std::optional<W::Bytes>(*Raw));
            NPCHECK(Z::UnpackPaletteArchive(*Pal,Raw->size(),Mode)==std::optional<W::Bytes>(*Raw));
            NPCHECK(Z::ArchiveAllowed(Z::PaletteArchiveCodec,Mode)&&!Z::ArchiveAllowed(Z::PaletteArchiveCodec,K::Mode::TraversalScaled)&&!Z::ArchiveAllowed(Z::PaletteArchiveCodec,K::Mode::Attached));
            NPCHECK(!Z::UnpackPaletteArchive(*Pal,Raw->size()+1,Mode)&&!Z::UnpackPaletteArchive(*Pal,Raw->size(),K::Mode::TraversalScaled));
            auto PalBad=*Pal;PalBad.push_back(0);NPCHECK(!Z::UnpackPaletteArchive(PalBad,Raw->size(),Mode));
            auto QBad=*Q;QBad.push_back(0);NPCHECK(!Z::palette::Expand(QBad,Raw->size()));
            QBad=*Q;QBad[160]=255;QBad[161]=255;NPCHECK(!Z::palette::Expand(QBad,Raw->size()));
            const size_t Dict=W::HeaderBytes+17*Seed.segments.size();
            NPCHECK(Dict+4<Q->size());
            QBad=*Q;QBad[Dict]=0;QBad[Dict+1]=0;NPCHECK(!Z::palette::Expand(QBad,Raw->size()));
            QBad=*Q;QBad[Dict+2]=128;QBad[Dict+3]=0;NPCHECK(!Z::palette::Expand(QBad,Raw->size()));
            auto Many=*Raw;uint32_t Val=1;
            for(size_t I=0;I<Seed.segments.size();++I)for(size_t C:Z::palette::X){
                for(unsigned J=0;J<4;++J)Many[W::HeaderBytes+I*W::SegmentBytes+C+J]=uint8_t(Val>>(8*J));
                ++Val;
            }
            NPCHECK(Val>256&&!Z::palette::Transform(Many));
            AddInfo(FString::Printf(TEXT("NP10_PALETTE_ARCHIVE profile=%d frame=%d shuffled=%d palette=%d"),Side,State.Frame,int32(S->size()),int32(Pal->size())));
            TArray<uint8> Archive;FMemoryWriter Writer(Archive);bool OK=false;
            NPCHECK(State.NetSerialize(Writer,nullptr,OK)&&OK&&!Writer.IsError());
            FPWGv3D32SyncState Restored;FMemoryReader Reader(Archive);OK=false;
            NPCHECK(Restored.NetSerialize(Reader,nullptr,OK)&&OK&&!Reader.IsError()&&Reader.AtEnd()&&
                Restored.Valid()&&Restored.J3Topology==State.J3Topology&&Restored.Frame==State.Frame&&
                Restored.GeometryRevision==State.GeometryRevision&&Restored.OwnId==State.OwnId);
            double OldUs=0,FastUs=0,DecodeUs=0;
            for(int I=0;I<128;++I){
                double T=FPlatformTime::Seconds();auto A=K::packOwners(*Raw);OldUs+=(FPlatformTime::Seconds()-T)*1.e6;
                T=FPlatformTime::Seconds();auto B=Z::PackArchive(*Raw);FastUs+=(FPlatformTime::Seconds()-T)*1.e6;
                T=FPlatformTime::Seconds();auto D=Z::UnpackArchive(*B,Raw->size(),Mode);DecodeUs+=(FPlatformTime::Seconds()-T)*1.e6;
                NPCHECK(A&&B&&D&&*D==*Raw);
            }
            AddInfo(FString::Printf(TEXT("NP10_FAST_ARCHIVE profile=%d frame=%d raw=%d old=%d fast=%d archive=%d mean_old_us=%.3f mean_fast_us=%.3f mean_decode_us=%.3f"),
                Side,State.Frame,int32(Raw->size()),int32(Old->size()),int32(Fast->size()),Archive.Num(),OldUs/128.,FastUs/128.,DecodeUs/128.));
            ++Passed;
        }
    }
#undef NPCHECK
    TestEqual(TEXT("four exact old/new native archive roundtrips"),Passed,4u);
    return true;
}
#endif
