#include "Physics2D/PWGv3D4SPTraceSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformTime.h"
#include "Subsystems/SubsystemCollection.h"
#if PWGV3_WITH_BOX2D32
#include "Physics2D/PWGv3PlanarMode.h"
#include "PWGv3SandboxGameMode.h"
#include "NetworkPredictionWorldManager.h"
#include "Backends/MoverNetworkPredictionLiaison.h"
#include "MoverComponent.h"
#include "EngineUtils.h"
#include "Engine/NetDriver.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#endif
DEFINE_LOG_CATEGORY_STATIC(LogGP020D4SPTrace,Log,All);

bool UPWGv3D4SPTraceSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if PWGV3_WITH_BOX2D32
    const auto* W=Cast<UWorld>(Outer);
    return Super::ShouldCreateSubsystem(Outer)&&W&&(W->WorldType==EWorldType::Game||W->WorldType==EWorldType::PIE)&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4SPStartupTrace"));
#else
    return false;
#endif
}
void UPWGv3D4SPTraceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
#if PWGV3_WITH_BOX2D32
    Collection.InitializeDependency<UNetworkPredictionWorldManager>();
    UWorld* W=GetWorld();if(!W)return;
    StartHandle=FWorldDelegates::OnWorldTickStart.AddUObject(this,&UPWGv3D4SPTraceSubsystem::OnStart);
    DispatchHandle=W->OnTickDispatch().AddUObject(this,&UPWGv3D4SPTraceSubsystem::OnDispatch);
    PostDispatchHandle=W->OnPostTickDispatch().AddUObject(this,&UPWGv3D4SPTraceSubsystem::OnPostDispatch);
    PreActorHandle=FWorldDelegates::OnWorldPreActorTick.AddUObject(this,&UPWGv3D4SPTraceSubsystem::OnPreActor);
#endif
}
void UPWGv3D4SPTraceSubsystem::Deinitialize()
{
    if(StartHandle.IsValid())FWorldDelegates::OnWorldTickStart.Remove(StartHandle);
    if(PreActorHandle.IsValid())FWorldDelegates::OnWorldPreActorTick.Remove(PreActorHandle);
    if(auto* W=GetWorld()){
        if(DispatchHandle.IsValid())W->OnTickDispatch().Remove(DispatchHandle);
        if(PostDispatchHandle.IsValid())W->OnPostTickDispatch().Remove(PostDispatchHandle);
    }
    Super::Deinitialize();
}
void UPWGv3D4SPTraceSubsystem::OnStart(UWorld* W,ELevelTick Type,float Delta)
{
    if(W!=GetWorld()||bFinished)return;
    const double Now=FPlatformTime::Seconds();
    RealDelta=PriorStart>0?Now-PriorStart:0;PriorStart=Now;++Tick;
    Sample(TEXT("world_start"),Delta);
}
void UPWGv3D4SPTraceSubsystem::OnDispatch(float Delta){Sample(TEXT("dispatch_callback"),Delta);}
void UPWGv3D4SPTraceSubsystem::OnPostDispatch(){Sample(TEXT("post_dispatch_callback"),-1);}
void UPWGv3D4SPTraceSubsystem::OnPreActor(UWorld* W,ELevelTick Type,float Delta)
{if(W==GetWorld())Sample(TEXT("pre_actor_callback"),Delta);}
void UPWGv3D4SPTraceSubsystem::Sample(const TCHAR* Phase,float Delta)
{
#if PWGV3_WITH_BOX2D32
    if(bFinished||!Tick||!IsInGameThread())return;
    UWorld* W=GetWorld();if(!W)return;
    const auto* NP=W->GetSubsystem<UNetworkPredictionWorldManager>();if(!NP)return;
    const auto& T=NP->GetFixedTickState();const auto& I=T.Interpolation;
    const int32 Latest=FMath::Max(I.LatestRecvFrameAP,I.LatestRecvFrameSP);
    if(!FirstReceiptTick&&Latest!=INDEX_NONE)FirstReceiptTick=Tick;
    // At most 300 tick windows after first observed receipt; pre-receipt sample
    // sparsely. Host has no client receipt; stop after 600 world ticks.
    if((FirstReceiptTick&&Tick-FirstReceiptTick>300)||Tick>2400||
       (W->GetNetMode()!=NM_Client&&Tick>600)){
        bFinished=true;
        UE_LOG(LogGP020D4SPTrace,Display,TEXT("GP020D4_SPTRACE_END tick=%llu first_receipt_tick=%llu"),(unsigned long long)Tick,(unsigned long long)FirstReceiptTick);
        return;
    }
    if(!FirstReceiptTick&&Tick>8&&Tick%30!=0&&RealDelta<.25)return;
    const int64 Gap=Latest!=INDEX_NONE&&I.ToFrame!=INDEX_NONE?int64(Latest)-int64(I.ToFrame):-1;
    const auto* GS=W->GetGameState<APWGv3SandboxGameState>();
    const auto* Net=W->GetNetDriver();
    const double Now=FPlatformTime::Seconds();
    const uint64 Row=++Ordinal;
    // Delegate registration order is not a proof of receipt callback ordering.
    // These are boundary snapshots of publicly visible state, not per-packet data.
    UE_LOG(LogGP020D4SPTrace,Display,TEXT("GP020D4_SPTRACE row=%llu tick=%llu phase=%s mono=%.6f world_s=%.6f dt=%.6f real_dt=%.6f netmode=%d ready_epoch=%d ready=%d pending=%d offset=%d confirmed=%d latest_ap=%d latest_sp=%d interp=%d gap=%lld pct=%.6f step_ms=%d step_real=%.6f buffer_ms=%d in_total=%llu out_total=%llu"),
        (unsigned long long)Row,(unsigned long long)Tick,Phase,Now,W->GetTimeSeconds(),Delta,RealDelta,int32(W->GetNetMode()),
        GS?GS->ReadyEpoch:INDEX_NONE,GS?int32(GS->bFixtureReady):0,T.PendingFrame,T.Offset,T.ConfirmedFrame,I.LatestRecvFrameAP,I.LatestRecvFrameSP,I.ToFrame,(long long)Gap,I.PCT,T.FixedStepMS,T.FixedStepRealTimeMS,NP->GetSettings().FixedTickInterpolationBufferedMS,
        Net?(unsigned long long)Net->InTotalBytes:0,Net?(unsigned long long)Net->OutTotalBytes:0);
    int32 Seen=0;
    for(TActorIterator<APawn> It(W);It&&Seen<8;++It){
        APawn* P=*It;
        auto* L=P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
        if(!L)continue;
        ++Seen;
        const auto* PS=P->GetPlayerState<APWGv3SandboxPlayerState>();
        const auto* M=P->FindComponentByClass<UMoverComponent>();
        FMoverSyncState Pending,Presentation,Previous;
        const bool HavePending=L->ReadPendingSyncState(Pending),HavePresentation=L->ReadPresentationSyncState(Presentation),HavePrev=L->ReadPrevPresentationSyncState(Previous);
        auto Put=[&](const TCHAR* Name,const FMoverSyncState& S,bool Have){
            const auto* Native=Have?S.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
            const auto* Seed=Have?S.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
            const FVector X=Native?Native->GetLocation_WorldSpace():FVector::ZeroVector;
            UE_LOG(LogGP020D4SPTrace,Display,TEXT("GP020D4_SPVIEW row=%llu uid=%u liaison_uid=%u role=%d player=%d pawn_epoch=%d view=%d view_ms=%.3f mover_frame=%d kind=%s have=%d has_native=%d seed_epoch=%d seed_frame=%d seed_origin=%d seed_rev=%d seed_body=%d x=%.6f y=%.6f z=%.6f"),
                (unsigned long long)Row,P->GetUniqueID(),L->GetUniqueID(),int32(P->GetLocalRole()),PS?PS->GetPlayerId():INDEX_NONE,PS?PS->PawnEpoch:INDEX_NONE,
                L->GetCurrentSimFrame(),L->GetCurrentSimTimeMs(),M?M->GetLastTimeStep().ServerFrame:INDEX_NONE,Name,int32(Have),int32(Native!=nullptr),
                Seed?Seed->Epoch:INDEX_NONE,Seed?Seed->Frame:INDEX_NONE,Seed?Seed->NativeOrigin:INDEX_NONE,Seed?Seed->Revision:INDEX_NONE,Seed?Seed->OwnId:INDEX_NONE,X.X,X.Y,X.Z);
        };
        Put(TEXT("pending"),Pending,HavePending);
        Put(TEXT("presentation"),Presentation,HavePresentation);
        Put(TEXT("previous_presentation"),Previous,HavePrev);
    }
#endif
}
