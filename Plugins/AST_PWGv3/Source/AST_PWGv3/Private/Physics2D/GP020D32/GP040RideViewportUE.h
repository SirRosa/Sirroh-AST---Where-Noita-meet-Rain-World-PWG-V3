// GP-040 C20: bounded viewport receipt for actual ordinary ride, no action/warp ticket.
#pragma once
#include "Physics2D/GP020Terrain/ViewportReadbackUE.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
class FGP040RideViewport {
    using Phase=PWGv3ViewportReadback::EPhase;
    PWGv3ViewportReadback::FJobPtr Job;
    FDelegateHandle Draw;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    TWeakObjectPtr<UStaticMeshComponent> Mesh;
    TWeakObjectPtr<APawn> Pawn;
    int32 Epoch=0,RequestedEpoch=0,Frame=0,RequestedTick=0,Stage=0,RequestedStage=0,DoneMask=0,Attempts=0;
    int32 StableSince=0;
    FVector Center=FVector::ZeroVector,RequestedCenter=FVector::ZeroVector;
    uint64 RequestedDraw=0;
    void Unbind(){if(Draw.IsValid()){UGameViewportClient::OnViewportRendered().Remove(Draw);Draw.Reset();}}
    void Rendered(FViewport* Drawn){
        namespace Q=PWGv3ViewportReadback;
        if(!IsInGameThread()||!Job||Job->Status()!=Phase::AwaitDraw)return;
        auto* VC=Viewport.Get();auto* V=Mesh.Get();auto* P=Pawn.Get();
        if(!VC||!V||!P||!Drawn||!Drawn->AsSceneViewport()||Drawn->AsSceneViewport()!=VC->Viewport||
           V->GetWorld()!=VC->GetWorld()||P->GetWorld()!=VC->GetWorld()||
           Epoch!=RequestedEpoch||Frame!=RequestedTick||Stage!=RequestedStage||
           !Center.Equals(RequestedCenter,.01)||!V->IsVisible()||!V->Bounds.Origin.Equals(Center,.01)){
            Q::Cancel(Job);return;
        }
        if(FScreenshotRequest::IsScreenshotRequested()||Drawn->GetSceneHDREnabled())return;
        if(GFrameCounter<RequestedDraw||Drawn->GetSizeXY()!=FIntPoint(Job->W,Job->H)||
           Drawn->GetRenderTargetTextureSizeXY()!=FIntPoint(Job->W,Job->H)){Q::Cancel(Job);return;}
        UE_LOG(LogTemp,Display,TEXT("GP040_RIDE_DRAW epoch=%d frame=%d stage=%d draw=%llu pawn=%s mesh=%s root=%s center=%s"),
            Epoch,Frame,Stage,(unsigned long long)GFrameCounter,*GetNameSafe(P),*GetNameSafe(V),
            *P->GetActorLocation().ToString(),*V->Bounds.Origin.ToString());
        Q::Submit(Job,*Drawn,GFrameCounter);
    }
public:
    ~FGP040RideViewport(){Unbind();if(Job)PWGv3ViewportReadback::Cancel(Job);}
    void Pump(UStaticMeshComponent* V,APawn* P,int32 E,int32 F,const FVector& C,bool Riding,bool Neutral,bool Matched){
        namespace Q=PWGv3ViewportReadback;
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040PlatformCapture"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness")))return;
        if(E>0&&E!=Epoch){DoneMask=0;Attempts=0;StableSince=0;}
        Epoch=E;Frame=F;Center=C;Mesh=V;Pawn=P;
        if(!Matched||!Riding||!Neutral){StableSince=0;}else if(!StableSince||F<StableSince)StableSince=F;
        Stage=Matched&&Riding&&Neutral&&StableSince&&F>=StableSince+24?1:
            Matched&&Riding&&!Neutral&&(DoneMask&2)?2:
            Matched&&!Riding&&Neutral&&(DoneMask&4)?3:0;
        if(Job){
            if((Job->Status()==Phase::AwaitDraw&&(Epoch!=RequestedEpoch||Frame!=RequestedTick||Stage!=RequestedStage))||
               FPlatformTime::Seconds()-Job->RequestedAt>10.)Q::Cancel(Job);
            Q::Poll(Job);
            if(Job->Status()==Phase::Ready||Job->Status()==Phase::Failed){
                Unbind();const bool Ok=Job->Status()==Phase::Ready&&!Job->Cancelled.load(std::memory_order_acquire)&&Job->DrawFrame>=RequestedDraw;
                if(Ok&&RequestedEpoch==Epoch)DoneMask|=(1<<RequestedStage);
                UE_LOG(LogTemp,Display,TEXT("GP040_RIDE_CAPTURE epoch=%d frame=%d stage=%d result=%d draw=%llu file=%s"),
                    RequestedEpoch,RequestedTick,RequestedStage,int32(Ok),(unsigned long long)Job->DrawFrame,*Job->File);
                Job.Reset();
            }
            return;
        }
        if(!Stage||(DoneMask&(1<<Stage))||Attempts>=12||!V||!P)return;
        auto* VC=GEngine?GEngine->GameViewport.Get():nullptr;
        if(!VC||VC->GetWorld()!=P->GetWorld()||!VC->Viewport||FScreenshotRequest::IsScreenshotRequested())return;
        const auto Size=VC->Viewport->GetSizeXY();
        if(Size.X<=0||Size.Y<=0||uint64(Size.X)*uint64(Size.Y)>4194304)return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ChatGPT/GP040Ride"));
        if(!IFileManager::Get().MakeDirectory(*Dir,true)&&!IFileManager::Get().DirectoryExists(*Dir))return;
        const FString File=Dir/FString::Printf(TEXT("Ride-%d-%d-%d.png"),E,F,Stage);
        if(IFileManager::Get().FileExists(*File))return;
        ++Attempts;RequestedEpoch=E;RequestedTick=F;RequestedStage=Stage;RequestedCenter=C;RequestedDraw=GFrameCounter;Viewport=VC;
        Job=MakeShared<Q::FJob,ESPMode::ThreadSafe>(Size.X,Size.Y,File,FPlatformTime::Seconds(),Q::EArchive::Png);
        Draw=UGameViewportClient::OnViewportRendered().AddRaw(this,&FGP040RideViewport::Rendered);
    }
};