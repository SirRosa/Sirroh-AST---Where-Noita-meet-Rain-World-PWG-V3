#include "SandboxPanel/PWGv3SandboxPanelHUD.h"
#include "SandboxPanel/PWGv3SandboxPanelService.h"
#include "PWGv3SandboxGameMode.h"
#include "Engine/Canvas.h"
#include "HAL/PlatformTime.h"

namespace F=PWGv3Fixture;
namespace P=PWGv3Persistence;
namespace {
FString Num(const TOptional<double>& V) { return V.IsSet()?FString::Printf(TEXT("%.1f"),V.GetValue()):TEXT("N/A"); }
FString Num(const TOptional<int32>& V) { return V.IsSet()?FString::FromInt(V.GetValue()):TEXT("N/A"); }
FString Yes(const TOptional<bool>& V) { return !V.IsSet()?TEXT("N/A"):(V.GetValue()?TEXT("yes"):TEXT("no")); }
FString Str(const FString& V) { return V.IsEmpty()?TEXT("N/A"):V; }
const TCHAR* ProfileName(F::Profile V)
{
    switch(V){case F::Profile::Cave:return TEXT("Cave");case F::Profile::Ruins:return TEXT("Ruins");default:return TEXT("Neutral");}
}
}
bool APWGv3SandboxPanelHUD::AllowedView() const
{
    const auto* PC=Cast<APWGv3SandboxController>(GetOwningPlayerController());
    FString Reason;
    return IsInGameThread() && PC && PC->IsLocalController() &&
        APWGv3SandboxGameMode::IsIsolatedSandbox(PC->GetWorld(),Reason);
}
void APWGv3SandboxPanelHUD::AttachService(FPWGv3SandboxPanelService* InService)
{
    if(!InService) { Service=nullptr;return; }
    const auto* PC=Cast<APWGv3SandboxController>(GetOwningPlayerController());
    if(!AllowedView() || !PC->HasAuthority()) return;
    if(Service!=InService && !bDraftInitialized) bDesiredPersistence=InService->IsPersistenceEnabled();
    Service=InService;
    if(!bDraftInitialized && Service->EffectiveRequest())
    {
        Draft=*Service->EffectiveRequest();
        bDesiredPersistence=Service->IsPersistenceEnabled();
        bDraftInitialized=true;
        LocalStatus=TEXT("Ready: F8 closes panel");
    }
}
void APWGv3SandboxPanelHUD::SetPanelVisible(bool bValue)
{
    bPanelVisible=bValue && AllowedView();
    if(bPanelVisible) LastObserve=-1;
    else { HitBoxHits.Reset(); HitBoxMap.Reset(); }
}
bool APWGv3SandboxPanelHUD::SetDraftRequest(const F::Request& Value)
{
    if(!AllowedView() || !F::Valid(Value)) return false;
    Draft=Value;return true;
}
void APWGv3SandboxPanelHUD::Button(const TCHAR* Key,const FString& Label,float X,float Y,float W)
{
    DrawRect(FLinearColor(0.13f,0.19f,0.20f,0.96f),X*LayoutScale,Y*LayoutScale,W*LayoutScale,20*LayoutScale);
    DrawText(Label,FLinearColor::White,(X+5)*LayoutScale,(Y+2)*LayoutScale,nullptr,0.85f*LayoutScale);
    AddHitBox(FVector2D(X,Y)*LayoutScale,FVector2D(W,20)*LayoutScale,FName(Key),true,1);
}
void APWGv3SandboxPanelHUD::DrawHUD()
{
    Super::DrawHUD();
    if(!AllowedView() || !Canvas) return;
    if(!bPanelVisible) { DrawText(TEXT("F8 - Sandbox panel"),FLinearColor::White,12,12,nullptr,1.f); return; }
    LayoutScale=FMath::Min(1.f,FMath::Min(Canvas->SizeX/500.f,Canvas->SizeY/700.f));
    auto* PC=Cast<APWGv3SandboxController>(GetOwningPlayerController());
    const double Now=FPlatformTime::Seconds();
    if(LastObserve<0 || Now-LastObserve>=0.2)
    {
        Observation=FPWGv3SandboxPanelObservation::Collect(*PC,Service);
        LastObserve=Now;
    }
    const auto& O=Observation;
    DrawRect(FLinearColor(0.025f,0.035f,0.045f,0.92f),12*LayoutScale,12*LayoutScale,484*LayoutScale,672*LayoutScale);
    float Y=20;
    auto Row=[&](const FString& S){DrawText(S,FLinearColor::White,20*LayoutScale,(Y+2)*LayoutScale,nullptr,0.85f*LayoutScale);Y+=22;};
    Row(TEXT("PWG v3 Sandbox / F2 / F8 close"));
    Row(PC->HasAuthority()?TEXT("Local authority operator"):TEXT("Client: world operations denied"));
    Row(FString::Printf(TEXT("Effective: %s / %s / ready %s epoch %s"),
        *Num(O.EffectiveSeed),*Str(O.EffectiveScenario),*Yes(O.FixtureReady),*Num(O.ReadyEpoch)));
    Button(TEXT("SeedMinusBig"),TEXT("-1k"),258,Y);Button(TEXT("SeedMinus"),TEXT("-1"),315,Y);
    Button(TEXT("SeedPlus"),TEXT("+1"),372,Y);Button(TEXT("SeedPlusBig"),TEXT("+1k"),429,Y);
    Row(FString::Printf(TEXT("Draft seed: %d"),Draft.Seed));
    Button(TEXT("Scenario"),TEXT("Change"),400,Y,83);
    Row(FString::Printf(TEXT("Scenario: %s"),UTF8_TO_TCHAR(F::Name(Draft.Scene))));
    Button(TEXT("XMinus"),TEXT("-50"),369,Y);Button(TEXT("XPlus"),TEXT("+50"),429,Y);
    Row(FString::Printf(TEXT("Start X (cm): %d"),Draft.StartX));
    Button(TEXT("ZMinus"),TEXT("-50"),369,Y);Button(TEXT("ZPlus"),TEXT("+50"),429,Y);
    Row(FString::Printf(TEXT("Start Z (cm): %d"),Draft.StartZ));
    Button(TEXT("DepthMinus"),TEXT("-100"),369,Y);Button(TEXT("DepthPlus"),TEXT("+100"),429,Y);
    Row(FString::Printf(TEXT("Depth label: %d"),Draft.Depth));
    Button(TEXT("Profile"),TEXT("Change"),400,Y,83);
    Row(FString::Printf(TEXT("Biome/profile label: %s"),ProfileName(Draft.Biome)));
    Row(FString::Printf(TEXT("Actual mode: %s"),O.PersistenceEnabled.IsSet()?(O.PersistenceEnabled.GetValue()?TEXT("persistence"):TEXT("ephemeral")):TEXT("N/A")));
    Button(TEXT("Mode"),TEXT("Request"),400,Y,83);
    Row(FString::Printf(TEXT("Next launch: %s (fresh attempt)"),bDesiredPersistence?TEXT("persistence"):TEXT("ephemeral")));
    Button(TEXT("Reset"),TEXT("Reset fixture"),20,Y,146);
    Button(TEXT("Save"),TEXT("Explicit save"),175,Y,146);
    Button(TEXT("Load"),TEXT("Explicit load"),330,Y,153);Y+=22;
    Row(LocalStatus.Left(86));
    if(O.PositionCm.IsSet())
    {
        const auto V=O.PositionCm.GetValue();
        Row(FString::Printf(TEXT("X %.1f / Z %.1f / Y drift %s cm"),V.X,V.Z,*Num(O.YDriftCm)));
    }
    else Row(TEXT("X/Z/Y drift: N/A"));
    Row(FString::Printf(TEXT("Capsule r %s / half-h %s cm"),*Num(O.CapsuleRadiusCm),*Num(O.CapsuleHalfHeightCm)));
    Row(TEXT("Collision: ")+Str(O.CollisionMode));
    Row(FString::Printf(TEXT("Mover: %s / grounded %s / plane %s"),*Str(O.MovementMode),*Yes(O.Grounded),*Yes(O.PlaneEnabled)));
    Row(TEXT("Traversal action: N/A (C/E telemetry pending)"));
    Row(FString::Printf(TEXT("Possessed %s / %s / pawn epoch %s"),*Yes(O.Possessed),*Str(O.NetRole),*Num(O.PawnEpoch)));
    Row(TEXT("Connection: ")+Str(O.ConnectionId));
    Row(TEXT("Profile: ")+Str(O.ProfileId));
    Row(TEXT("Persistent player: ")+Str(O.PersistentPlayerId));
    Row(FString::Printf(TEXT("Ping ms (replicated): %s"),*Num(O.PingMs)));
    Row(FString::Printf(TEXT("Observed peers: %s"),O.bPeersObserved?*FString::FromInt(O.PeerIds.Num()):TEXT("N/A")));
    if(O.bPeersObserved) { FString Peers; for(const auto& Id:O.PeerIds) { if(!Peers.IsEmpty()) Peers+=TEXT(" / "); Peers+=Id.Left(12); } Row(TEXT("Peer IDs: ")+Str(Peers)); }
    Row(FString::Printf(TEXT("F blocks: %s / F persistent handlers: %s"),*Num(O.FixtureCount),*Num(O.HandlerCount)));
    Row(FString::Printf(TEXT("Fixture apply ms: %s / app delta ms: %s"),*Num(O.FixtureApplyMs),*Num(O.AppDeltaMs)));
    Row(TEXT("GPU/CPU/RAM/net/streaming: N/A (E/GP-020)"));
    Row(TEXT("Depth/profile labels only. No generator. No autosave."));
}
void APWGv3SandboxPanelHUD::NotifyHitBoxClick(FName Box)
{
    if(!bPanelVisible || !AllowedView()) return;
    ++ClickSequence;
    LastClick=Box;
    auto* PC=Cast<APWGv3SandboxController>(GetOwningPlayerController());
    if(!PC||!PC->PermitInitialRoleBootstrapHit(Box)){LocalStatus=TEXT("DENIED: setup scope");return;}
    const bool bWorldOp=Box==FName(TEXT("Reset")) || Box==FName(TEXT("Save")) || Box==FName(TEXT("Load"));
    if(bWorldOp)
    {
        if(!PC->HasAuthority() || !PC->IsLocalController()) {LocalStatus=TEXT("DENIED: client");return;}
        if(!Service){LocalStatus=TEXT("NOT_READY: service not integrated");return;}
        if(Box==FName(TEXT("Reset")))
        {
            const auto Result=Service->Reset(*PC,Draft);
            LocalStatus=Result==F::Status::Denied?TEXT("DENIED"):Result==F::Status::Busy?TEXT("BUSY"):Service->LastStatus();
        }
        else
        {
            const auto Op=Box==FName(TEXT("Save"))?Service->Save(*PC):Service->Load(*PC);
            LocalStatus=Op.Storage.Code==P::Status::Denied?TEXT("DENIED"):
                Op.Storage.Code==P::Status::Conflict?TEXT("CONFLICT"):Service->LastStatus();
            if(Box==FName(TEXT("Load")) && Op.Storage.Code==P::Status::Ok && Service->EffectiveRequest()) Draft=*Service->EffectiveRequest();
        }
        LastObserve=-1;return;
    }
    if(Box==FName(TEXT("Mode")))
    {
        if(!PC->HasAuthority()){LocalStatus=TEXT("DENIED: client cannot select server mode");return;}
        bDesiredPersistence=!bDesiredPersistence;
        LocalStatus=TEXT("Mode request only: explicit fresh launch required");return;
    }
    const int64 Old=Draft.Seed;
    if(Box==FName(TEXT("SeedMinus"))) Draft.Seed=static_cast<int32>(FMath::Clamp<int64>(Old-1,MIN_int32,MAX_int32));
    else if(Box==FName(TEXT("SeedPlus"))) Draft.Seed=static_cast<int32>(FMath::Clamp<int64>(Old+1,MIN_int32,MAX_int32));
    else if(Box==FName(TEXT("SeedMinusBig"))) Draft.Seed=static_cast<int32>(FMath::Clamp<int64>(Old-1000,MIN_int32,MAX_int32));
    else if(Box==FName(TEXT("SeedPlusBig"))) Draft.Seed=static_cast<int32>(FMath::Clamp<int64>(Old+1000,MIN_int32,MAX_int32));
    else if(Box==FName(TEXT("Scenario"))) Draft.Scene=Draft.Scene==F::Scenario::Control?F::Scenario::Climb:F::Scenario::Control;
    else if(Box==FName(TEXT("XMinus"))) Draft.StartX=FMath::Clamp(Draft.StartX-50,-1100,800);
    else if(Box==FName(TEXT("XPlus"))) Draft.StartX=FMath::Clamp(Draft.StartX+50,-1100,800);
    else if(Box==FName(TEXT("ZMinus"))) Draft.StartZ=FMath::Clamp(Draft.StartZ-50,100,500);
    else if(Box==FName(TEXT("ZPlus"))) Draft.StartZ=FMath::Clamp(Draft.StartZ+50,100,500);
    else if(Box==FName(TEXT("DepthMinus"))) Draft.Depth=FMath::Clamp(Draft.Depth-100,0,10000);
    else if(Box==FName(TEXT("DepthPlus"))) Draft.Depth=FMath::Clamp(Draft.Depth+100,0,10000);
    else if(Box==FName(TEXT("Profile"))) Draft.Biome=static_cast<F::Profile>((static_cast<int>(Draft.Biome)+1)%3);
    else return;
    bDraftInitialized=true;
    LocalStatus=TEXT("Draft only: apply via explicit Reset");
}
