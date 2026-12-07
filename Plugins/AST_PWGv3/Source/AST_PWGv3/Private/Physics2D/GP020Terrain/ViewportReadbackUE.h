#pragma once
#include "ViewportReadback32.h"
#include "PngArchive32.h"
#include "Async/Async.h"
#include "RHIGPUReadback.h"
#include "RHICommandList.h"
#include "RenderingThread.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include <atomic>

namespace PWGv3ViewportReadback {
namespace V=d32::terrain::viewport;
enum class EPhase:uint8_t{AwaitDraw,InFlight,Archive,Ready,Failed};
enum class EArchive:uint8_t{Ppm,Png};
// Exactly one outstanding job per probe. Render commands and the archive
// worker capture only this shared job, never the owning probe or a UObject.
// Readback is created, polled, mapped and released on the render thread.
struct FJob {
    const int32 W,H;
    const FString File;
    const double RequestedAt;
    const EArchive ArchiveFormat;
    uint64_t DrawFrame=0;
    double MapMs=0.,ArchiveMs=0.;
    std::atomic<EPhase> Phase{EPhase::AwaitDraw};
    std::atomic<bool> Cancelled{false},PollQueued{false};
    TUniquePtr<FRHIGPUTextureReadback> Readback;
    V::SdrFormat Format=V::SdrFormat::BGRA8;
    std::vector<V::Rgb> Pixels;
    FJob(int32 InW,int32 InH,FString InFile,double Now,EArchive InFormat=EArchive::Ppm):
        W(InW),H(InH),File(MoveTemp(InFile)),RequestedAt(Now),ArchiveFormat(InFormat){}
    EPhase Status()const noexcept{return Phase.load(std::memory_order_acquire);}
    void Finish(bool Ok)noexcept{
        Phase.store(Ok&&!Cancelled.load(std::memory_order_acquire)?EPhase::Ready:EPhase::Failed,
                    std::memory_order_release);
    }
};
using FJobPtr=TSharedPtr<FJob,ESPMode::ThreadSafe>;
inline void Submit(const FJobPtr& J,FViewport& View,uint64_t DrawFrame){
    check(IsInGameThread());
    if(!J||J->Status()!=EPhase::AwaitDraw)return;
    J->DrawFrame=DrawFrame;
    J->Phase.store(EPhase::InFlight,std::memory_order_release);
    // FViewport::Draw emits OnViewportRendered after Canvas.Flush_GameThread
    // and before ProcessScreenShots / EnqueueEndRenderFrame. The exact same
    // shader resource texture is used by FRenderTarget::ReadPixels.
    // FSceneViewport destruction flushes enqueued render commands before
    // releasing the viewport object. Do not retain the pointer past this command.
    ENQUEUE_RENDER_COMMAND(PWG031ReadbackSubmit)(
        [J,VP=&View](FRHICommandListImmediate& Cmd){
            if(J->Cancelled.load(std::memory_order_acquire)){J->Finish(false);return;}
            auto* Texture=VP->GetShaderResourceTexture().GetReference();
            if(!Texture||Texture->IsMultisampled()||
               Texture->GetDesc().Dimension!=ETextureDimension::Texture2D||
               int32(Texture->GetSizeX())!=J->W||int32(Texture->GetSizeY())!=J->H||
               (Texture->GetFormat()!=PF_B8G8R8A8&&Texture->GetFormat()!=PF_R8G8B8A8&&
                Texture->GetFormat()!=PF_A2B10G10R10)){
                J->Finish(false);return;
            }
            J->Format=Texture->GetFormat()==PF_R8G8B8A8?V::SdrFormat::RGBA8:
                Texture->GetFormat()==PF_A2B10G10R10?V::SdrFormat::RGB10A2:V::SdrFormat::BGRA8;
            J->Readback=MakeUnique<FRHIGPUTextureReadback>(FName(TEXT("PWG031Viewport")));
            Cmd.Transition(FRHITransitionInfo(Texture,ERHIAccess::Unknown,ERHIAccess::CopySrc));
            J->Readback->EnqueueCopy(Cmd,Texture,FResolveRect(0,0,J->W,J->H));
            // Restore render-target access; normal viewport EndRenderFrame
            // owns further SRV/present transitions. Never flush from GT.
            Cmd.Transition(FRHITransitionInfo(Texture,ERHIAccess::CopySrc,ERHIAccess::RTV));
        });
}
inline void Poll(const FJobPtr& J){
    check(IsInGameThread());
    if(!J||J->Status()!=EPhase::InFlight||J->PollQueued.exchange(true,std::memory_order_acq_rel))return;
    ENQUEUE_RENDER_COMMAND(PWG031ReadbackPoll)(
        [J](FRHICommandListImmediate&){
            struct FDone {FJob& Job;~FDone(){Job.PollQueued.store(false,std::memory_order_release);}} Done{*J};
            if(J->Status()!=EPhase::InFlight)return;
            if(J->Cancelled.load(std::memory_order_acquire)){J->Readback.Reset();J->Finish(false);return;}
            if(!J->Readback){J->Finish(false);return;}
            if(!J->Readback->IsReady())return;
            try{J->Pixels.resize(size_t(J->W)*size_t(J->H));}
            catch(...){J->Readback.Reset();J->Finish(false);return;}
            const double MapStart=FPlatformTime::Seconds();
            int32 Pitch=0,Rows=0;
            auto* Raw=static_cast<const uint8_t*>(J->Readback->Lock(Pitch,&Rows));
            const auto Bytes=V::mappedSdrBytes(J->W,J->H,Pitch,Rows);
            const bool Ok=Raw&&Bytes&&V::copySdrRows(J->W,J->H,Pitch,Rows,J->Format,
                std::span<const uint8_t>(Raw,Bytes),J->Pixels);
            if(Raw)J->Readback->Unlock();
            J->MapMs=(FPlatformTime::Seconds()-MapStart)*1000.;
            J->Readback.Reset();
            if(!Ok||J->Cancelled.load(std::memory_order_acquire)){J->Finish(false);return;}
            J->Phase.store(EPhase::Archive,std::memory_order_release);
            // Archive identical full-frame pixels, not a reconstruction from
            // the field. Gate remains closed until this unique file exists.
            Async(EAsyncExecution::ThreadPool,[J](){
                bool Saved=false;
                const double Start=FPlatformTime::Seconds();
                try{
                    if(!J->Cancelled.load(std::memory_order_acquire)&&!IFileManager::Get().FileExists(*J->File)){
                        if(J->ArchiveFormat==EArchive::Png){
                            const auto Png=V::rgbPng(J->W,J->H,J->Pixels);
                            if(Png&&!J->Cancelled.load(std::memory_order_acquire)){
                                const FString Temp=J->File+TEXT(".pending");
                                TArray<uint8> Out;Out.Append(Png->data(),int32(Png->size()));
                                // Final pathname is never a partially encoded image.
                                // Only this worker owns its uniquely named temporary.
                                auto& FM=IFileManager::Get();
                                if(!FM.FileExists(*Temp)&&!FM.FileExists(*J->File)){
                                    const bool Written=FFileHelper::SaveArrayToFile(Out,*Temp,&FM,FILEWRITE_NoReplaceExisting);
                                    if(Written&&!J->Cancelled.load(std::memory_order_acquire))
                                        Saved=FM.Move(*J->File,*Temp,false,false,false,true);
                                    if(!Saved&&FM.FileExists(*Temp))FM.Delete(*Temp,false,true,true);
                                }
                            }
                        }else{
                        const FString Header=FString::Printf(TEXT("P6\n%d %d\n255\n"),J->W,J->H);
                        FTCHARToUTF8 Utf8(*Header);
                        static_assert(sizeof(V::Rgb)==3);
                        TArray<uint8> Out;Out.Reserve(Utf8.Length()+int32(J->Pixels.size()*3));
                        Out.Append(reinterpret_cast<const uint8*>(Utf8.Get()),Utf8.Length());
                        Out.Append(reinterpret_cast<const uint8*>(J->Pixels.data()),int32(J->Pixels.size()*3));
                        Saved=FFileHelper::SaveArrayToFile(Out,*J->File);
                        }
                    }
                }catch(...){Saved=false;}
                J->ArchiveMs=(FPlatformTime::Seconds()-Start)*1000.;
                J->Finish(Saved);
            });
        });
}
inline void Cancel(const FJobPtr& J){
    check(IsInGameThread());
    if(!J)return;
    J->Cancelled.store(true,std::memory_order_release);
    const auto Phase=J->Status();
    if(Phase==EPhase::AwaitDraw)J->Finish(false);
    else if(Phase==EPhase::InFlight)Poll(J);
    // Archive completion owns the final state. A queued RT poll sees
    // cancellation; if it was already executing, the next pump retires it.
}
}
