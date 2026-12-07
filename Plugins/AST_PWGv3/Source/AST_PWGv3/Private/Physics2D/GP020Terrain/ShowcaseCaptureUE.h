#pragma once
#include "ViewportReadbackUE.h"
#include "Engine/GameViewportClient.h"
#include "Misc/Paths.h"
#include "Misc/Guid.h"

// Optional gameplay-art evidence. Shares CP11's actual asynchronous
// SDR readback implementation, NEVER its diagnostic acceptance/receipt.
// Owns at most one job, never waits or flushes on the game thread.
namespace PWGv3Visual {
class FShowcaseCapture final {
    using FJobPtr=PWGv3ViewportReadback::FJobPtr;
    FJobPtr Job;
    FDelegateHandle DrawHandle;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    FString Run=FGuid::NewGuid().ToString(EGuidFormats::Digits);
    uint64_t Epoch=0,Tx=0,CapturedEpoch=0,CapturedTx=0,RequestedFrame=0;
    int32 Attempts=0;
    double StableSince=0.;
    bool bVisible=false;
    void Unbind(){
        if(DrawHandle.IsValid()){
            UGameViewportClient::OnViewportRendered().Remove(DrawHandle);DrawHandle.Reset();
        }
    }
    void Draw(FViewport* Drawn){
        namespace Q=PWGv3ViewportReadback;
        auto* VC=Viewport.Get();
        if(!IsInGameThread()||!Job||Job->Status()!=Q::EPhase::AwaitDraw)return;
        if(!bVisible||!VC){Q::Cancel(Job);return;}
        if(!Drawn||!Drawn->AsSceneViewport()||Drawn->AsSceneViewport()!=VC->Viewport)return;
        if(FScreenshotRequest::IsScreenshotRequested()||Drawn->GetSceneHDREnabled())return;
        if(GFrameCounter<RequestedFrame||Drawn->GetSizeXY()!=FIntPoint(Job->W,Job->H)||
           Drawn->GetRenderTargetTextureSizeXY()!=FIntPoint(Job->W,Job->H)){
            Q::Cancel(Job);return;
        }
        Q::Submit(Job,*Drawn,GFrameCounter);
    }
    bool Poll(bool Eligible,const TCHAR* Role){
        namespace Q=PWGv3ViewportReadback;
        if(!Job)return false;
        if(!Eligible||FPlatformTime::Seconds()-Job->RequestedAt>10.)Q::Cancel(Job);
        Q::Poll(Job);
        const auto Phase=Job->Status();
        if(Phase!=Q::EPhase::Ready&&Phase!=Q::EPhase::Failed)return true;
        Unbind();
        if(Eligible&&Phase==Q::EPhase::Ready&&!Job->Cancelled.load(std::memory_order_acquire)&&
           Job->DrawFrame>=RequestedFrame&&IFileManager::Get().FileExists(*Job->File)){
            CapturedEpoch=Epoch;CapturedTx=Tx;
            UE_LOG(LogTemp,Display,TEXT("GP031_SHOWCASE_CAPTURE role=%s epoch=%llu tx=%llu frame=%llu format=%u map_ms=%.3f archive_ms=%.3f file=%s"),
                   Role,(unsigned long long)Epoch,(unsigned long long)Tx,(unsigned long long)Job->DrawFrame,
                   unsigned(Job->Format),Job->MapMs,Job->ArchiveMs,*Job->File);
        }else if(Eligible){
            UE_LOG(LogTemp,Warning,TEXT("GP031_SHOWCASE_CAPTURE_FAILED role=%s epoch=%llu tx=%llu attempt=%d"),
                   Role,(unsigned long long)Epoch,(unsigned long long)Tx,Attempts);
        }
        Job.Reset();return false;
    }
public:
    FShowcaseCapture()=default;
    FShowcaseCapture(const FShowcaseCapture&)=delete;
    FShowcaseCapture& operator=(const FShowcaseCapture&)=delete;
    ~FShowcaseCapture(){
        check(IsInGameThread());Unbind();PWGv3ViewportReadback::Cancel(Job);
    }
    // Called before any old-gate capture is pumped or requested. Even a
    // pending decorative readback cannot produce an acceptance receipt.
    void Suspend(){
        check(IsInGameThread());bVisible=false;Unbind();Poll(false,TEXT("suspended"));
    }
    void Pump(UGameViewportClient& VC,uint64_t InEpoch,uint64_t InTx,const TCHAR* Role){
        check(IsInGameThread());
        if(!InEpoch||!InTx){Suspend();return;}
        const double Now=FPlatformTime::Seconds();
        if(Epoch!=InEpoch||Tx!=InTx||Viewport.Get()!=&VC){
            Suspend();if(Job)return;
            Epoch=InEpoch;Tx=InTx;Attempts=0;StableSince=Now;
            Viewport=&VC;
        }
        if(!bVisible){bVisible=true;StableSince=Now;}
        if(Poll(true,Role))return;
        if((CapturedEpoch==Epoch&&CapturedTx==Tx)||Attempts>=2||Now-StableSince<.8||
           FScreenshotRequest::IsScreenshotRequested()||!VC.Viewport)return;
        const auto Size=VC.Viewport->GetSizeXY();
        if(!d32::terrain::viewport::mappedSdrBytes(Size.X,Size.Y,Size.X,Size.Y))return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ChatGPT/GP031Showcase"));
        if(!IFileManager::Get().MakeDirectory(*Dir,true)&&!IFileManager::Get().DirectoryExists(*Dir))return;
        const FString File=Dir/FString::Printf(TEXT("Showcase-%s-%s-%llu-%llu-%d.ppm"),
            Role,*Run,(unsigned long long)Epoch,(unsigned long long)Tx,++Attempts);
        if(IFileManager::Get().FileExists(*File))return;
        RequestedFrame=GFrameCounter;
        Job=MakeShared<PWGv3ViewportReadback::FJob,ESPMode::ThreadSafe>(Size.X,Size.Y,File,Now);
        DrawHandle=UGameViewportClient::OnViewportRendered().AddRaw(this,&FShowcaseCapture::Draw);
        UE_LOG(LogTemp,Display,TEXT("GP031_SHOWCASE_CAPTURE_REQUEST role=%s tx=%llu file=%s"),Role,(unsigned long long)Tx,*File);
    }
};
}
