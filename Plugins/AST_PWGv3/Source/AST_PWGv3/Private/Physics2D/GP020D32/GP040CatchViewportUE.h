// GP-040 opt-in visual proof only; reuse the existing asynchronous SDR capture.
#pragma once
#include "Physics2D/GP020Terrain/ViewportReadbackUE.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "Traversal/ActionRuntime.h"

class FGP040CatchViewport final {
    TWeakObjectPtr<APawn> Pawn;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    PWGv3ViewportReadback::FJobPtr Job;
    FDelegateHandle Draw;
    uint64 Sequence=0,RequestedFrame=0,SampleTick=0,AttachedSince=0,CapturedSequence=0;
    double Clip=0;
    void Unbind(){
        if(Draw.IsValid()){UGameViewportClient::OnViewportRendered().Remove(Draw);Draw.Reset();}
    }
    void Rendered(FViewport* Drawn){
        namespace Q=PWGv3ViewportReadback;
        auto* VC=Viewport.Get();auto* P=Pawn.Get();
        if(!IsInGameThread()||!Job||Job->Status()!=Q::EPhase::AwaitDraw)return;
        if(!P||!VC||P->GetWorld()!=VC->GetWorld()){Q::Cancel(Job);return;}
        if(!Drawn||!Drawn->AsSceneViewport()||Drawn->AsSceneViewport()!=VC->Viewport||
           FScreenshotRequest::IsScreenshotRequested()||Drawn->GetSceneHDREnabled())return;
        if(GFrameCounter<RequestedFrame||Drawn->GetSizeXY()!=FIntPoint(Job->W,Job->H)||
           Drawn->GetRenderTargetTextureSizeXY()!=FIntPoint(Job->W,Job->H)){Q::Cancel(Job);return;}
        Q::Submit(Job,*Drawn,GFrameCounter);
    }
public:
    ~FGP040CatchViewport(){Unbind();if(Job)PWGv3ViewportReadback::Cancel(Job);}
    void Pump(APawn* P,const pwg::traversal::ActionState* State,bool Published){
        namespace Q=PWGv3ViewportReadback;
        namespace T=pwg::traversal;
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Capture")))return;
        const bool Attached=P&&State&&State->ticket.active&&!State->suspended&&Published&&State->ticket.phase==T::Phase::Attached;
        if(Job){
            const auto Old=Job->Status();
            if((!Attached&&Old==Q::EPhase::AwaitDraw)||FPlatformTime::Seconds()-Job->RequestedAt>10.)Q::Cancel(Job);
            Q::Poll(Job);
            const auto Phase=Job->Status();
            if(Phase==Q::EPhase::Ready||Phase==Q::EPhase::Failed){
                Unbind();
                const bool Ok=Phase==Q::EPhase::Ready&&!Job->Cancelled.load(std::memory_order_acquire)&&Job->DrawFrame>=RequestedFrame;
                UE_LOG(LogTemp,Display,TEXT("GP040_CATCH_CAPTURE role=%d pawn=%s sequence=%llu tick=%llu clip=%.6f result=%d draw=%llu file=%s"),
                    Pawn.IsValid()?int32(Pawn->GetLocalRole()):INDEX_NONE,*GetNameSafe(Pawn.Get()),
                    (unsigned long long)Sequence,(unsigned long long)SampleTick,Clip,int32(Ok),(unsigned long long)Job->DrawFrame,*Job->File);
                Job.Reset();
            }
            return;
        }
        if(!Attached){AttachedSince=0;return;}
        const auto& C=State->clip;
        if(C.action==CapturedSequence)return;
        if(!AttachedSince||C.simTick<AttachedSince){AttachedSince=C.simTick;return;}
        if(C.simTick<AttachedSince+30)return;
        UGameViewportClient* VC=GEngine?GEngine->GameViewport.Get():nullptr;
        if(!VC||VC->GetWorld()!=P->GetWorld()||!VC->Viewport||FScreenshotRequest::IsScreenshotRequested())return;
        const auto Size=VC->Viewport->GetSizeXY();
        if(Size.X<=0||Size.Y<=0||uint64_t(Size.X)*uint64_t(Size.Y)>4194304)return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ChatGPT/GP040Catch"));
        if(!IFileManager::Get().MakeDirectory(*Dir,true)&&!IFileManager::Get().DirectoryExists(*Dir))return;
        const FString File=Dir/FString::Printf(TEXT("Catch-%s-%llu-%llu-%llu.png"),
            *GetNameSafe(P),(unsigned long long)C.scope.pawnEpoch,(unsigned long long)C.action,(unsigned long long)C.simTick);
        if(IFileManager::Get().FileExists(*File))return;
        Pawn=P;Viewport=VC;CapturedSequence=Sequence=C.action;SampleTick=C.simTick;Clip=C.position;RequestedFrame=GFrameCounter;
        Job=MakeShared<Q::FJob,ESPMode::ThreadSafe>(Size.X,Size.Y,File,FPlatformTime::Seconds(),Q::EArchive::Png);
        Draw=UGameViewportClient::OnViewportRendered().AddRaw(this,&FGP040CatchViewport::Rendered);
        UE_LOG(LogTemp,Display,TEXT("GP040_CATCH_CAPTURE_REQUEST role=%d pawn=%s sequence=%llu tick=%llu file=%s"),
            int32(P->GetLocalRole()),*GetNameSafe(P),(unsigned long long)Sequence,(unsigned long long)SampleTick,*File);
    }
};
