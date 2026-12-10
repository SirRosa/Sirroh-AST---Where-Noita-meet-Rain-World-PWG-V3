// GP-040 opt-in visual proof only; reuse the existing asynchronous SDR capture.
#pragma once
#include "Physics2D/GP020Terrain/ViewportReadbackUE.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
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
    // Vault timeline: bounded diagnostic, one asynchronous job at a time.
    // Capture only when the exact accepted sample is still published at draw.
    uint64 TimelineSequence=0,TimelineLastTick=0,TimelineLastDraw=0;
    uint32 TimelineAttempts=0;
    bool bTimelineJob=false,bTimelineCurrent=false;
    double TimelineLastClip=-1.;
    uint64 TimelineCurrentTick=0,TimelineCurrentSequence=0;
    double TimelineCurrentClip=0.;
    static constexpr uint32 TimelineBudget=18;
    static constexpr uint64 TimelineStride=10;
    bool TimelineRequested()const{
        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultTimeline"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"));
    }
    TWeakObjectPtr<ACameraActor> FocusCamera;
    TWeakObjectPtr<APlayerController> FocusController;
    FTransform OriginalCamera,FocusedCamera;
    float OriginalWidth=0;
    static constexpr float CloseWidth=480.f;
    bool CloseRequested()const{
        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CloseCapture"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"));
    }
    void RestoreFocus(){
        if(auto* C=FocusCamera.Get())if(auto* CC=C->GetCameraComponent())
            if(FMath::IsNearlyEqual(CC->OrthoWidth,CloseWidth,0.01f)&&C->GetActorTransform().Equals(FocusedCamera,.01)){
                C->SetActorTransform(OriginalCamera);
                CC->SetOrthoWidth(OriginalWidth);
            }
        FocusCamera.Reset();FocusController.Reset();
    }
    bool Focus(APawn& P){
        if(!CloseRequested())return true;
        auto* W=P.GetWorld();auto* PC=W?W->GetFirstPlayerController():nullptr;
        auto* C=PC?Cast<ACameraActor>(PC->GetViewTarget()):nullptr;
        auto* CC=C?C->GetCameraComponent():nullptr;
        if(!PC||!PC->IsLocalController()||!CC||CC->ProjectionMode!=ECameraProjectionMode::Orthographic)return false;
        if(FocusCamera.Get()!=C){RestoreFocus();FocusCamera=C;FocusController=PC;}
        // Showcase may update the existing camera earlier this frame.
        // Preserve its latest ordinary pose; restore only our own override.
        if(!FMath::IsNearlyEqual(CC->OrthoWidth,CloseWidth,.01f)||!C->GetActorTransform().Equals(FocusedCamera,.01)){
            OriginalCamera=C->GetActorTransform();OriginalWidth=CC->OrthoWidth;
        }
        const auto Root=P.GetActorLocation();
        const auto Prev=OriginalCamera.GetLocation();
        FocusedCamera=OriginalCamera;
        FocusedCamera.SetLocation(FVector(Root.X,Prev.Y,Root.Z+20.));
        C->SetActorTransform(FocusedCamera);CC->SetOrthoWidth(CloseWidth);
        return true;
    }
    bool CloseViewObserved()const{
        if(!CloseRequested())return true;
        auto* PC=FocusController.Get();auto* Cam=FocusCamera.Get();
        if(!PC||!Cam||PC->GetViewTarget()!=Cam||!PC->PlayerCameraManager)return false;
        const auto& POV=PC->PlayerCameraManager->GetCameraCacheView();
        const auto P=FocusedCamera.GetLocation();
        return POV.ProjectionMode==ECameraProjectionMode::Orthographic&&
            FMath::IsNearlyEqual(POV.OrthoWidth,CloseWidth,.1f)&&
            FMath::Abs(POV.Location.X-P.X)<5&&FMath::Abs(POV.Location.Z-P.Z)<5;
    }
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
        if(!CloseViewObserved())return; // do not label an overview as close-up
        if(bTimelineJob){
            // A capture request is NOT proof of the rendered accepted sample.
            // If simulation advanced before the actual draw, reject this
            // request rather than assigning old clip coordinates to new pixels.
            if(!bTimelineCurrent||TimelineCurrentSequence!=Sequence||
               TimelineCurrentTick!=SampleTick||TimelineCurrentClip!=Clip){
                Q::Cancel(Job);RestoreFocus();return;
            }
            TimelineLastDraw=GFrameCounter;
        }
        if(CloseRequested())UE_LOG(LogTemp,Display,TEXT("GP040_CATCH_CLOSE_VIEW role=%d pawn=%s width=%.1f draw=%llu"),
            int32(P->GetLocalRole()),*GetNameSafe(P),CloseWidth,(unsigned long long)GFrameCounter);
        Q::Submit(Job,*Drawn,GFrameCounter);
        RestoreFocus();
    }
public:
    ~FGP040CatchViewport(){Unbind();RestoreFocus();if(Job)PWGv3ViewportReadback::Cancel(Job);}
    void Pump(APawn* P,const pwg::traversal::ActionState* State,bool Published){
        namespace Q=PWGv3ViewportReadback;
        namespace T=pwg::traversal;
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Capture")))return;
        const bool Active=P&&State&&State->ticket.active&&!State->suspended&&Published;
        const bool Timeline=Active&&(State->definition.asset==11||State->definition.asset==6||State->definition.asset==7||State->definition.asset==8||State->definition.asset==9||State->definition.asset==10||State->definition.asset==12||State->definition.asset==13||State->definition.asset==14||State->definition.asset==15)&&TimelineRequested();
        const bool Attached=Active&&(Timeline||State->ticket.phase==T::Phase::Attached);
        bTimelineCurrent=Timeline;
        if(Timeline){
            TimelineCurrentSequence=State->clip.action;
            TimelineCurrentTick=State->clip.simTick;
            TimelineCurrentClip=State->clip.position;
        }
        if(Job){
            const auto Old=Job->Status();
            if((!Attached&&Old==Q::EPhase::AwaitDraw)||FPlatformTime::Seconds()-Job->RequestedAt>10.)Q::Cancel(Job);
            if(bTimelineJob&&Old==Q::EPhase::AwaitDraw&&(!Timeline||
                TimelineCurrentSequence!=Sequence||TimelineCurrentTick!=SampleTick||TimelineCurrentClip!=Clip))Q::Cancel(Job);
            if(Attached&&Old==Q::EPhase::AwaitDraw&&!Focus(*P))Q::Cancel(Job);
            if(!Attached)RestoreFocus();
            Q::Poll(Job);
            const auto Phase=Job->Status();
            if(Phase==Q::EPhase::Ready||Phase==Q::EPhase::Failed){
                Unbind();RestoreFocus();
                const bool Ok=Phase==Q::EPhase::Ready&&!Job->Cancelled.load(std::memory_order_acquire)&&Job->DrawFrame>=RequestedFrame;
                UE_LOG(LogTemp,Display,TEXT("GP040_CATCH_CAPTURE role=%d pawn=%s sequence=%llu tick=%llu clip=%.6f result=%d draw=%llu file=%s"),
                    Pawn.IsValid()?int32(Pawn->GetLocalRole()):INDEX_NONE,*GetNameSafe(Pawn.Get()),
                    (unsigned long long)Sequence,(unsigned long long)SampleTick,Clip,int32(Ok),(unsigned long long)Job->DrawFrame,*Job->File);
                if(bTimelineJob){
                    UE_LOG(LogTemp,Display,TEXT("GP040_VAULT11_TIMELINE sequence=%llu tick=%llu clip=%.6f result=%d requested=%llu actual_draw=%llu map_ms=%.3f archive_ms=%.3f file=%s"),
                        (unsigned long long)Sequence,(unsigned long long)SampleTick,Clip,int32(Ok),
                        (unsigned long long)RequestedFrame,(unsigned long long)Job->DrawFrame,Job->MapMs,Job->ArchiveMs,*Job->File);
                    bTimelineJob=false;
                }
                Job.Reset();
            }
            return;
        }
        if(!Attached){RestoreFocus();AttachedSince=0;return;}
        const auto& C=State->clip;
        if(Timeline){
            if(TimelineSequence!=C.action){
                TimelineSequence=C.action;TimelineLastTick=0;TimelineLastDraw=0;TimelineLastClip=-1.;TimelineAttempts=0;
            }
            if(TimelineAttempts>=TimelineBudget||
               (TimelineLastTick&&(C.simTick<=TimelineLastTick||C.simTick-TimelineLastTick<TimelineStride)))return;
        }else{
            if(C.action==CapturedSequence)return;
            if(!AttachedSince||C.simTick<AttachedSince){AttachedSince=C.simTick;return;}
            if(C.simTick<AttachedSince+30)return;
        }
        if(!Focus(*P))return;
        UGameViewportClient* VC=GEngine?GEngine->GameViewport.Get():nullptr;
        if(!VC||VC->GetWorld()!=P->GetWorld()||!VC->Viewport||FScreenshotRequest::IsScreenshotRequested()){RestoreFocus();return;}
        const auto Size=VC->Viewport->GetSizeXY();
        if(Size.X<=0||Size.Y<=0||uint64_t(Size.X)*uint64_t(Size.Y)>4194304){RestoreFocus();return;}
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ChatGPT/GP040Catch"));
        if(!IFileManager::Get().MakeDirectory(*Dir,true)&&!IFileManager::Get().DirectoryExists(*Dir)){RestoreFocus();return;}
        const FString File=Dir/FString::Printf(TEXT("Catch-%s-%llu-%llu-%llu.png"),
            *GetNameSafe(P),(unsigned long long)C.scope.pawnEpoch,(unsigned long long)C.action,(unsigned long long)C.simTick);
        if(IFileManager::Get().FileExists(*File)){RestoreFocus();return;}
        Pawn=P;Viewport=VC;Sequence=C.action;SampleTick=C.simTick;Clip=C.position;RequestedFrame=GFrameCounter;
        bTimelineJob=Timeline;
        if(Timeline){TimelineLastTick=C.simTick;TimelineLastClip=C.position;++TimelineAttempts;}
        else CapturedSequence=C.action;
        Job=MakeShared<Q::FJob,ESPMode::ThreadSafe>(Size.X,Size.Y,File,FPlatformTime::Seconds(),Q::EArchive::Png);
        Draw=UGameViewportClient::OnViewportRendered().AddRaw(this,&FGP040CatchViewport::Rendered);
        UE_LOG(LogTemp,Display,TEXT("GP040_CATCH_CAPTURE_REQUEST role=%d pawn=%s sequence=%llu tick=%llu file=%s"),
            int32(P->GetLocalRole()),*GetNameSafe(P),(unsigned long long)Sequence,(unsigned long long)SampleTick,*File);
    }
};
