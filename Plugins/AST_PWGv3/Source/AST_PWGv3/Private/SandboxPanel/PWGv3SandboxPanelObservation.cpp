#include "SandboxPanel/PWGv3SandboxPanelObservation.h"
#include "SandboxPanel/PWGv3SandboxPanelService.h"
#include "SandboxPanel/PWGv3FixtureBlock.h"
#include "PWGv3SandboxGameMode.h"
#include "Components/CapsuleComponent.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"

FPWGv3SandboxPanelObservation FPWGv3SandboxPanelObservation::Collect(
    const APWGv3SandboxController& PC,const FPWGv3SandboxPanelService* Service)
{
    FPWGv3SandboxPanelObservation O;
    FString Reason;
    auto* W=PC.GetWorld();
    if(!IsInGameThread() || !W || !PC.IsLocalController() ||
       !APWGv3SandboxGameMode::IsIsolatedSandbox(W,Reason)) return O;
    O.NetRole=UEnum::GetValueAsString(PC.GetLocalRole());
    const APawn* Pawn=PC.GetPawn();
    O.Possessed=Pawn && Pawn->GetController()==&PC;
    if(const auto* PS=PC.GetPlayerState<APWGv3SandboxPlayerState>())
    {
        O.ConnectionId=PS->ConnectionId;
        O.PawnEpoch=PS->PawnEpoch;
        O.ProfileId=PS->ProfileId;
        O.PersistentPlayerId=PS->PersistentPlayerId;
        if (PC.GetNetMode()!=NM_Standalone && (PC.GetNetMode()==NM_Client || !PC.IsLocalController()))
        {
            const float Ping=PS->GetPingInMilliseconds();
            if(FMath::IsFinite(Ping) && Ping>0.f) O.PingMs=Ping;
        }
    }
    if(Pawn)
    {
        const auto V=Pawn->GetActorLocation();
        if(!V.ContainsNaN()) { O.PositionCm=V;O.YDriftCm=FMath::Abs(V.Y); }
        O.NetRole=UEnum::GetValueAsString(Pawn->GetLocalRole());
        if(const auto* C=Pawn->FindComponentByClass<UCapsuleComponent>())
        {
            O.CapsuleRadiusCm=C->GetScaledCapsuleRadius();
            O.CapsuleHalfHeightCm=C->GetScaledCapsuleHalfHeight();
            O.CollisionMode=UEnum::GetValueAsString(C->GetCollisionEnabled());
        }
        if(const auto* M=Pawn->FindComponentByClass<UCharacterMoverComponent>())
        {
            O.MovementMode=M->GetMovementModeName().ToString();
            O.Grounded=M->IsOnGround();
            O.PlaneEnabled=M->GetPlanarConstraint().bConstrainToPlane;
        }
    }
    if(const auto* GS=W->GetGameState<APWGv3SandboxGameState>())
    {
        O.FixtureReady=GS->bFixtureReady;
        if(GS->bFixtureReady) O.PersistenceEnabled=GS->bPersistenceEnabled;
        O.ReadyEpoch=GS->ReadyEpoch;
        if(GS->bFixtureReady) { O.EffectiveSeed=GS->EffectiveSeed;O.EffectiveScenario=GS->EffectiveScenario; }
        O.bPeersObserved=true;
        for(const APlayerState* PSBase:GS->PlayerArray)
            if(const auto* PS=Cast<APWGv3SandboxPlayerState>(PSBase))
                if(!PS->ConnectionId.IsEmpty()) O.PeerIds.AddUnique(PS->ConnectionId);
    }
    if(Service && PC.HasAuthority())
    {
        O.FixtureCount=Service->ObservedFixtureCount();
        O.FixtureApplyMs=Service->LastResetMs();
        // This scope owns no persistent delegate registrations/timers.
        // Global AST/B/E handler count is N/A, not inferred from this zero.
        if(O.FixtureCount.IsSet()) O.HandlerCount=0;
    }
    else if(W->GetNetMode()==NM_Client)
    {
        // Observed local replicated instances, not authoritative server count.
        int32 Count=0;
        for(TActorIterator<APWGv3FixtureBlock> It(W);It;++It)
            if(!It->IsActorBeingDestroyed()) ++Count;
        O.FixtureCount=Count;
    }
    const double Delta=FApp::GetDeltaTime()*1000.0;
    if(FMath::IsFinite(Delta) && Delta>0) O.AppDeltaMs=Delta;
    return O;
}
