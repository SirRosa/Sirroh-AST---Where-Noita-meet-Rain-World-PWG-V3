#include "SandboxPanel/PWGv3SandboxPanelService.h"
#include "SandboxPanel/PWGv3FixtureBlock.h"
#include "PWGv3SandboxGameMode.h"
#include "Physics2D/PWGv3DynamicPlayground.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Components/CapsuleComponent.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include <cmath>

namespace F = PWGv3Fixture;
namespace P = PWGv3Persistence;
namespace {
const TCHAR* Name(F::Status S)
{
    switch(S) {
    case F::Status::Ok: return TEXT("APPLIED: fixture observed");
    case F::Status::Denied: return TEXT("DENIED");
    case F::Status::BadRequest: return TEXT("BAD_REQUEST");
    case F::Status::Busy: return TEXT("BUSY");
    case F::Status::ApplyFailed: return TEXT("APPLY_FAILED: rolled back, not ready");
    case F::Status::RollbackFailed: return TEXT("ROLLBACK_FAILED: restart required");
    default: return TEXT("NOT_READY");
    }
}
FString OperationStatus(const FPWGv3SandboxPersistence::FOperation& Op)
{
    FString S(UTF8_TO_TCHAR(P::StatusName(Op.Storage.Code)));
    if (Op.Storage.Code==P::Status::Ok && !Op.bLifecycleComplete)
        S += TEXT(" / lifecycle evidence incomplete");
    return S;
}
FPWGv3SandboxPersistence::FOperation Refused(P::Status S)
{
    FPWGv3SandboxPersistence::FOperation Op; Op.Storage.Code=S; return Op;
}
double MonoMs() { return FPlatformTime::Seconds()*1000.0; }
}

FPWGv3SandboxPanelService::FPWGv3SandboxPanelService(APWGv3SandboxGameMode& InOwner,
    FPWGv3SandboxPersistence& InPersistence, FPWGv3FixtureLifecycle InLifecycle)
    : Owner(InOwner), Persistence(InPersistence), Lifecycle(MoveTemp(InLifecycle)) {}

F::Access FPWGv3SandboxPanelService::AccessFor(const APWGv3SandboxController& PC) const
{
    if (!IsInGameThread() || bStopped || !Owner.GetWorld() || PC.GetWorld()!=Owner.GetWorld() ||
        Owner.GetWorld()->GetAuthGameMode()!=&Owner ||
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3DiagnosticA"))) return {};
    FString Reason;
    const bool bMode = Owner.GetNetMode()==NM_Standalone || Owner.GetNetMode()==NM_ListenServer;
    return {bMode && Owner.IsGateOpen() &&
        APWGv3SandboxGameMode::IsIsolatedSandbox(Owner.GetWorld(),Reason),
        Owner.HasAuthority() && PC.HasAuthority(),
        PC.IsLocalController() && PC.GetPlayerState<APWGv3SandboxPlayerState>()!=nullptr};
}

bool FPWGv3SandboxPanelService::SpawnBlocks(const FPlan& Plan,FBlocks& Out)
{
    if (!Out.IsEmpty()) return false;
    for (const auto& B:Plan.Blocks)
    {
        FActorSpawnParameters Params;
        Params.Owner=&Owner;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FTransform T(FRotator::ZeroRotator,FVector(B.X,0,B.Z),
                           FVector(B.Width/100.0,2.4,B.Height/100.0));
        auto* A=Owner.GetWorld()->SpawnActor<APWGv3FixtureBlock>(
            APWGv3FixtureBlock::StaticClass(),T,Params);
        if (!A) return false;
        Out.Add(A);
        if (!A->HasUsableMesh()) return false;
    }
    return true;
}
bool FPWGv3SandboxPanelService::ObserveBlocks(const FPlan& Plan,const FBlocks& Blocks) const
{
    if (Blocks.Num()!=static_cast<int32>(Plan.Blocks.size())) return false;
    TSet<const APWGv3FixtureBlock*> Seen;
    for(int32 I=0;I<Blocks.Num();++I)
    {
        const auto* A=Blocks[I].Get();
        const auto& B=Plan.Blocks[I];
        if (!IsValid(A) || A->IsActorBeingDestroyed() || Seen.Contains(A) ||
            A->GetOwner()!=&Owner || !A->HasAuthority() || !A->HasUsableMesh() ||
            !A->IsFixtureActive() || !A->GetActorLocation().Equals(FVector(B.X,0,B.Z),0.01) ||
            !A->GetActorScale3D().Equals(FVector(B.Width/100.0,2.4,B.Height/100.0),0.001))
            return false;
        // Actual query against the applied body (not merely a requested mesh
        // transform). Ignore pawns; A map or another block occluding the
        // expected surface is a failed observation, never synthetic readiness.
        FCollisionQueryParams Query(SCENE_QUERY_STAT(PWGv3F_Block),false);
        for(TActorIterator<APawn> It(Owner.GetWorld());It;++It) Query.AddIgnoredActor(*It);
        FHitResult Hit;
        if(!Owner.GetWorld()->LineTraceSingleByChannel(Hit,FVector(B.X,180,B.Z),
            FVector(B.X,0,B.Z),ECC_Visibility,Query) || Hit.GetActor()!=A) return false;
        Seen.Add(A);
    }
    return true;
}
bool FPWGv3SandboxPanelService::DestroyBlocks(FBlocks& Blocks)
{
    bool bOk=true;
    for(int32 I=Blocks.Num()-1;I>=0;--I)
    {
        auto* A=Blocks[I].Get();
        if (!IsValid(A) || A->IsActorBeingDestroyed()) { Blocks.RemoveAt(I); continue; }
        if (A->GetOwner()!=&Owner || !A->HasAuthority()) { bOk=false; continue; }
        A->SetFixtureActive(false);
        if (A->Destroy()) Blocks.RemoveAt(I);
        else bOk=false;
    }
    return bOk && Blocks.IsEmpty();
}
TOptional<int32> FPWGv3SandboxPanelService::ObservedFixtureCount() const
{
    if (!IsInGameThread() || bStopped || !Owner.GetWorld() || !Owner.HasAuthority()) return {};
    int32 Count=0;
    for(TActorIterator<APWGv3FixtureBlock> It(Owner.GetWorld());It;++It)
        if (!It->IsActorBeingDestroyed() && It->GetOwner()==&Owner) ++Count;
    return Count;
}
bool FPWGv3SandboxPanelService::VerifyRestore(const FSnapshot& Restore) const
{
    int32 Seen=0;
    for(auto It=Owner.GetWorld()->GetPlayerControllerIterator();It;++It)
    {
        auto* PC=Cast<APWGv3SandboxController>(It->Get());
        if (!PC || !PC->HasAuthority() || !PC->GetPawn() ||
            !PC->GetPawn()->HasAuthority() || PC->GetPawn()->GetController()!=PC) return false;
        const auto* PS=PC->GetPlayerState<APWGv3SandboxPlayerState>();
        if(!PS || PS->PawnEpoch<=0) return false;
        P::Player Identity;
        if(Persistence.Resolve(*PC,Identity)!=P::Status::Ok) return false;
        const auto Record=std::find_if(Restore.Players.begin(),Restore.Players.end(),
            [&Identity](const P::Player& V){return V.ProfileId==Identity.ProfileId &&
                V.PersistentPlayerId==Identity.PersistentPlayerId;});
        if(Record==Restore.Players.end()) return false;
        const FVector L=PC->GetPawn()->GetActorLocation();
        if(L.ContainsNaN() || FMath::Abs(L.Y)>1.0 ||
            FMath::Abs(L.X-Record->Xmm/10.0)>1.0 ||
            FMath::Abs(L.Z-Record->Zmm/10.0)>1.0) return false;
        ++Seen;
    }
    return Seen>0;
}

bool FPWGv3SandboxPanelService::CapturePeers(TSet<FString>& Out) const
{
    Out.Reset();
    for(auto It=Owner.GetWorld()->GetPlayerControllerIterator();It;++It)
    {
        const auto* PC=Cast<APWGv3SandboxController>(It->Get());
        const auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        if(!PC || !PC->HasAuthority() || !PS || PS->ConnectionId.IsEmpty() ||
           PS->PawnEpoch<=0 || !PC->GetPawn() || PC->GetPawn()->GetController()!=PC ||
           Out.Contains(PS->ConnectionId)) return false;
        Out.Add(PS->ConnectionId);
    }
    return Out.Num()>0 && Out.Num()<=2; // bounded two-player control fixture, not production
}
bool FPWGv3SandboxPanelService::VerifyPlayers(const APWGv3SandboxController& Operator,
    const FRequest& R,const TSet<FString>& ExpectedPeers,bool bRestore,bool bRequireInput) const
{
    TSet<FString> Actual;
    if(!CapturePeers(Actual) || Actual.Num()!=ExpectedPeers.Num()) return false;
    for(const auto& Id:Actual) if(!ExpectedPeers.Contains(Id)) return false;
    bool bOperatorSeen=false;
    for(auto It=Owner.GetWorld()->GetPlayerControllerIterator();It;++It)
    {
        const auto* PC=Cast<APWGv3SandboxController>(It->Get());
        const APawn* Pawn=PC->GetPawn();
        const auto* C=Pawn->FindComponentByClass<UCapsuleComponent>();
        const auto* M=Pawn->FindComponentByClass<UCharacterMoverComponent>();
        if(!Pawn->HasAuthority() || !M || !C || C->GetCollisionEnabled()==ECollisionEnabled::NoCollision ||
           !M->GetPlanarConstraint().bConstrainToPlane ||
           (bRequireInput && PC->IsMoveInputIgnored())) return false;
        const FVector L=Pawn->GetActorLocation();
        const bool bLocal=PC==&Operator;
        bOperatorSeen|=bLocal;
        if(L.ContainsNaN() || FMath::Abs(L.Y)>1.0) return false;
        if(!bRestore) {
            // Check the actual spawn against the same authoritative start
            // policy used by Prepare and SpawnDefaultPawn, including both
            // coordinates. The legacy fixture keeps its original request.
            FTransform Expected=FTransform::Identity;
            Expected.SetLocation(FVector(R.StartX+(bLocal?0:200),0,R.StartZ));
            if(!Owner.ResolveIntegratedTerrainSpawn(PC,Expected)||
               FMath::Abs(L.X-Expected.GetLocation().X)>1.0||
               FMath::Abs(L.Z-Expected.GetLocation().Z)>1.0)return false;
        }
        // Observe actual collision at the capsule transform. Shrink 0.5 cm to
        // tolerate contact surfaces, not penetration. F2 validates the oracle.
        const float Radius=C->GetScaledCapsuleRadius()-0.5f;
        const float Half=C->GetScaledCapsuleHalfHeight()-0.5f;
        if(Radius<=0 || Half<Radius) return false;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(PWGv3F_Capsule),false,Pawn);
        if(Owner.GetWorld()->OverlapBlockingTestByChannel(C->GetComponentLocation(),
            C->GetComponentQuat(),C->GetCollisionObjectType(),
            FCollisionShape::MakeCapsule(Radius,Half),Q,
            FCollisionResponseParams(C->GetCollisionResponseToChannels()))) return false;
    }
    return bOperatorSeen;
}

// Transaction hooks are intentionally private to the native service.
struct FPWGv3PanelTransactionHooks
{
    FPWGv3SandboxPanelService& S;
    APWGv3SandboxGameState& GS;
    const P::Snapshot* Restore;
    APWGv3SandboxController& Operator;
    TSet<FString> ExpectedPeers;
    FString OpId;
    double BeginMs=0;
    bool bReset=false;
    bool Preflight(const F::Request& R,const F::Plan& Plan)
    {
        if(!S.Lifecycle.Ready() || !S.Staged.IsEmpty() ||
           (GS.bFixtureReady && !S.Effective) ||
           (S.Effective && !GS.bFixtureReady && !S.bPendingReady) ||
           (Restore && Restore->FixtureMarker!=Plan.Marker)) return false;
        const auto Count=S.ObservedFixtureCount();
        if(!Count.IsSet() || Count.GetValue()!=S.Owned.Num() ||
            (S.CurrentPlan && !S.ObserveBlocks(*S.CurrentPlan,S.Owned))) return false;
        return S.CapturePeers(ExpectedPeers) && S.Lifecycle.Prepare(R,Restore);
    }
    bool Begin()
    {
        bReset=S.Effective.has_value();
        if(GS.bFixtureReady && !GS.BeginFixtureReset()) return false;
        S.bPendingReady=true;
        BeginMs=MonoMs();
        OpId=FGuid::NewGuid().ToString(EGuidFormats::Digits);
        if(bReset && S.Lifecycle.ResetStarted) S.Lifecycle.ResetStarted(OpId,BeginMs);
        return true;
    }
    bool Apply(const F::Request& R,const F::Plan& Plan)
    {
        if(!S.Lifecycle.Quiesce() || !S.SpawnBlocks(Plan,S.Staged)) return false;
        for(auto& A:S.Owned) { if(!A.IsValid()) return false; A->SetFixtureActive(false); }
        for(auto& A:S.Staged) { if(!A.IsValid()) return false; A->SetFixtureActive(true); }
        return S.Lifecycle.ApplyAndObserve(R,Restore);
    }
    bool Observe(const F::Request& R,const F::Plan& Plan)
    {
        return S.ObserveBlocks(Plan,S.Staged) && S.VerifyPlayers(Operator,R,ExpectedPeers,Restore!=nullptr,false) &&
            (!Restore || S.VerifyRestore(*Restore));
    }
    bool Finalize()
    {
        return S.DestroyBlocks(S.Owned) && S.Lifecycle.FinishAndObserve();
    }
    bool Commit(const F::Request& R,const F::Plan& Plan)
    {
        const auto Count=S.ObservedFixtureCount();
        if(!Count.IsSet() || Count.GetValue()!=S.Staged.Num() ||
           !S.ObserveBlocks(Plan,S.Staged) || !S.VerifyPlayers(Operator,R,ExpectedPeers,Restore!=nullptr,true) ||
           (Restore && !S.VerifyRestore(*Restore)) ||
           !GS.CommitFixtureReady(R.Seed,UTF8_TO_TCHAR(F::Name(R.Scene)))) return false;
        S.Owned=MoveTemp(S.Staged);
        S.Staged.Reset();
        S.Effective=R;
        S.CurrentPlan=Plan;
        S.bPendingReady=false;
        if(bReset) S.ResetMs=MonoMs()-BeginMs;
        if(bReset && S.Lifecycle.FixtureCommitted)
            S.Lifecycle.FixtureCommitted(OpId,GS.ReadyEpoch,MonoMs());
        return true;
    }
    bool Rollback()
    {
        // Remove only F-owned actors; reconstruct previous deterministic overlay
        // if any old actors were destroyed. A map/actors and D storage untouched.
        bool bOk=S.DestroyBlocks(S.Staged);
        const bool bOldRemoved=S.DestroyBlocks(S.Owned);
        bOk=bOk && bOldRemoved;
        if(bOk && S.CurrentPlan)
        {
            bOk=S.SpawnBlocks(*S.CurrentPlan,S.Owned);
            if(bOk)
            {
                for(auto& A:S.Owned) A->SetFixtureActive(true);
                bOk=S.ObserveBlocks(*S.CurrentPlan,S.Owned);
            }
            if(!bOk) S.DestroyBlocks(S.Owned);
        }
        const bool bPlayers=S.Lifecycle.Rollback();
        if(bReset) S.ResetMs=MonoMs()-BeginMs;
        return bOk && bPlayers; // deliberately no C readiness commit on failure
    }
};
F::Status FPWGv3SandboxPanelService::ApplyAuthorized(APWGv3SandboxController& PC,
    const FRequest& R,const FSnapshot* Restore)
{
    const auto Access=AccessFor(PC);
    if(!F::Allowed(Access)) return F::Status::Denied;
    auto* GS=Owner.GetWorld()->GetGameState<APWGv3SandboxGameState>();
    if(!GS || !GS->HasAuthority()) return F::Status::NotReady;
    FPWGv3PanelTransactionHooks Hooks{*this,*GS,Restore,PC};
    const bool ClearancePilot=FParse::Param(FCommandLine::Get(),TEXT("PWGv3INTClearancePilot"));
    if(ClearancePilot&&(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMP77"))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3INTStanceTrace"))||
       GS->bPersistenceEnabled||Restore||Owner.GetNetMode()!=NM_ListenServer||
       APWGv3DynamicPlayground::J1Requested()||R.Seed!=0||R.Scene!=F::Scenario::Control))
        return F::Status::BadRequest;
    const auto Result=Transaction.Apply(Access,R,Hooks,ClearancePilot);
    if(Result!=F::Status::Ok && Hooks.bReset && Hooks.BeginMs>0 && Lifecycle.ResetFailed)
        Lifecycle.ResetFailed(Hooks.OpId,Result,MonoMs());
    return Result;
}
F::Status FPWGv3SandboxPanelService::ResetSealedJ3(APWGv3SandboxController& PC,const APWGv3DynamicPlayground& Dynamic)
{
    // Private continuation only. The regular F transaction still validates
    // all blocks, clearance, possession and the actual committed fixture.
    if(!Dynamic.CanApplySealedJ3Fixture(PC)||Dynamic.GetWorld()!=Owner.GetWorld()||
       !F::Allowed(AccessFor(PC))||IsBusy()||!Effective||!CurrentPlan||!Staged.IsEmpty())return F::Status::NotReady;
    const auto* GS=Owner.GetWorld()->GetGameState<APWGv3SandboxGameState>();
    const FRequest Request=*Effective;
    if(!GS||GS->bPersistenceEnabled||!GS->bFixtureReady||!F::Valid(Request)||
       Request.Seed!=GS->EffectiveSeed||GS->EffectiveScenario!=UTF8_TO_TCHAR(F::Name(Request.Scene)))return F::Status::NotReady;
    const auto Count=ObservedFixtureCount();
    if(!Count.IsSet()||Count.GetValue()!=Owned.Num()||Owned.Num()!=int32(CurrentPlan->Blocks.size()))return F::Status::NotReady;
    for(const auto& A:Owned){
        if(!A.IsValid()||A->IsActorBeingDestroyed()||A->GetOwner()!=&Owner||!A->HasAuthority()||A->IsFixtureActive())
            return F::Status::NotReady;
    }
    // J3 startup hid the exact F-owned blocks. The old Box2D domain is
    // already sealed; restore these blocks for the normal F preflight,
    // never bypass ObserveBlocks or let either Mover run here.
    for(const auto& A:Owned)A->SetFixtureActive(true);
    return Reset(PC,Request);
}
F::Status FPWGv3SandboxPanelService::Reset(APWGv3SandboxController& PC,const FRequest& R)
{
    if(!F::Allowed(AccessFor(PC))) return F::Status::Denied;
    if(IsBusy()) return F::Status::Busy;
    if(!F::Valid(R)) { StatusText=Name(F::Status::BadRequest);return F::Status::BadRequest; }
    TGuardValue<bool> Guard(bOperationActive,true);
    const auto D=Persistence.ValidateFixtureRequest(PC,R.Seed,UTF8_TO_TCHAR(F::Name(R.Scene)));
    if(D!=P::Status::Ok)
    {
        StatusText=UTF8_TO_TCHAR(P::StatusName(D));
        return D==P::Status::Denied?F::Status::Denied:
            D==P::Status::Conflict?F::Status::Busy:F::Status::NotReady;
    }
    const auto S=ApplyAuthorized(PC,R,nullptr);
    StatusText=Name(S);
    return S;
}
FPWGv3SandboxPanelService::FOperation FPWGv3SandboxPanelService::Save(APWGv3SandboxController& PC)
{
    if(!F::Allowed(AccessFor(PC))) return Refused(P::Status::Denied);
    if(IsBusy()) return Refused(P::Status::Conflict);
    TGuardValue<bool> Guard(bOperationActive,true);
    const auto* GS=Owner.GetWorld()->GetGameState<APWGv3SandboxGameState>();
    FOperation Op=Refused(P::Status::NotReady);
    std::vector<P::Player> Players;
    if(!Persistence.IsEnabled()) Op=Refused(P::Status::Disabled);
    else if(GS && GS->bFixtureReady && CurrentPlan && !Transaction.IsPoisoned() &&
            ObservedFixtureCount().IsSet() && ObservedFixtureCount().GetValue()==Owned.Num() &&
            ObserveBlocks(*CurrentPlan,Owned) && Lifecycle.GatherServerPlayers &&
            Lifecycle.GatherServerPlayers(Players))
        Op=Persistence.Save(PC,MoveTemp(Players),CurrentPlan->Marker);
    StatusText=TEXT("Save: ")+OperationStatus(Op);
    return Op;
}
FPWGv3SandboxPanelService::FOperation FPWGv3SandboxPanelService::Load(APWGv3SandboxController& PC)
{
    if(!F::Allowed(AccessFor(PC))) return Refused(P::Status::Denied);
    if(IsBusy()) return Refused(P::Status::Conflict);
    TGuardValue<bool> Guard(bOperationActive,true);
    bool bApplied=false;
    // D validates actual local operator, snapshot and identity set before callback.
    // Do NOT call ValidateFixtureRequest here: D owns its active Load busy guard.
    const auto Op=Persistence.LoadAndApply(PC,[&](const FSnapshot& Snapshot)
    {
        const auto Scene=F::ParseScenario(Snapshot.Scenario);
        if(!Scene) return false;
        FRequest R;
        R.Seed=Snapshot.Seed;R.Scene=*Scene;
        // Start/depth/profile are non-persistent controls, restored X/Z and
        // markers come from validated snapshot via D2/C2 lifecycle callback.
        bApplied=ApplyAuthorized(PC,R,&Snapshot)==F::Status::Ok;
        return bApplied;
    });
    if(bApplied && Op.Storage.Code!=P::Status::Ok)
    {
        if(auto* GS=Owner.GetWorld()->GetGameState<APWGv3SandboxGameState>())
            bPendingReady=GS->BeginFixtureReset();
        // D post-apply observation failed: keep operation failed, block save/readiness.
        StatusText=TEXT("Load: post-apply verification failed; restart or reset required");
    }
    else StatusText=TEXT("Load: ")+OperationStatus(Op);
    return Op;
}
bool FPWGv3SandboxPanelService::Shutdown()
{
    if(!IsInGameThread() || !Owner.HasAuthority() || IsBusy()) return false;
    if(auto* GS=Owner.GetWorld()?Owner.GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr)
        if(GS->bFixtureReady && !GS->BeginFixtureReset()) return false;
    bStopped=true;
    const bool bA=DestroyBlocks(Staged),bB=DestroyBlocks(Owned);
    return bA && bB;
}
