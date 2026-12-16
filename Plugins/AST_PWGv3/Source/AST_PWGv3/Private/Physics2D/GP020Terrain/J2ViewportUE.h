// D4-owned isolated J2 viewport observer, UE 5.8 public screenshot API.
// Actual SDR screenshot pixels; not a claim about physical monitor scanout.
#pragma once
#include "JointRuntime32.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Brush.h"
#include "GameFramework/Volume.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "SandboxPanel/PWGv3FixtureBlock.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Guid.h"
#include "HAL/FileManager.h"
#include "ViewportReadbackUE.h"
#include "WorldField/Visual/ShowcaseUE.h"
template<class Runtime>
class TPWGv3TerrainViewportProbe final {
    using Target=d32::terrain::viewport::Target;
    using Plan=d32::terrain::viewport::Plan;
    using Rgb=d32::terrain::viewport::Rgb;
    TWeakObjectPtr<AActor> Owner;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    TWeakObjectPtr<APlayerController> Player;
    Runtime* Joint=nullptr;
    uint16_t Bottom,Thickness,Half;
    const bool bStepCourse;
    uint64_t Serial=0,RequestedFrame=0;
    uint64_t GameplayPendingTx=0,GameplayCapturedTx=0,GameplayObservedTx=0;
    double GameplaySince=0;
    FString Run=FGuid::NewGuid().ToString(EGuidFormats::Digits),Filename;
    std::optional<Target> Pending;
    Plan Projected;
    FDelegateHandle Handle,DrawHandle;
    PWGv3ViewportReadback::FJobPtr AsyncCapture;
    std::unique_ptr<PWGv3Visual::FShowcaseScene> Showcase;
    bool bShowcaseFailed=false;
    double NextAttempt=0;
    bool bCaptured=false;
    // Scoped terrain-only diagnostic render. The ordinary pixel test observes
    // all 15 canonical landmarks; a pawn standing in a new hole can otherwise
    // occlude them indefinitely while the client waits for the same gate.
    // Never change a pawn, replication, collision, material, or field state.
    TWeakObjectPtr<UGameViewportClient> TerrainOnlyViewport;
    bool bTerrainOnly=false,bPriorSkeletalMeshes=true;
    void RestoreTerrainOnly()noexcept{
        if(!bTerrainOnly)return;
        if(auto* VC=TerrainOnlyViewport.Get()){
            VC->EngineShowFlags.SetSkeletalMeshes(bPriorSkeletalMeshes);
            UE_LOG(LogTemp,Display,TEXT("GP050_STEP_MUTATION_TERRAIN_VIEW restored=1 skeletal=%d"),int32(bPriorSkeletalMeshes));
        }
        TerrainOnlyViewport.Reset();bTerrainOnly=false;
    }
    void UnbindDraw()noexcept{
        if(DrawHandle.IsValid()){UGameViewportClient::OnViewportRendered().Remove(DrawHandle);DrawHandle.Reset();}
    }
    void Unbind()noexcept{
        UnbindDraw();
        if(Handle.IsValid()){UGameViewportClient::OnScreenshotCaptured().Remove(Handle);Handle.Reset();}
    }
    bool Context(APlayerController*& PC,UGameViewportClient*& VC)const{
        auto* A=Owner.Get();
        if(!IsInGameThread()||!A||!A->GetWorld()||!GEngine)return false;
        const bool bJ3=FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3TerrainMP"));
        if(bJ3?(A->GetNetMode()!=NM_ListenServer&&A->GetNetMode()!=NM_Client):
            (!A->HasAuthority()||A->GetNetMode()!=NM_Standalone))return false;
        PC=A->GetWorld()->GetFirstPlayerController();VC=GEngine->GameViewport;
        return PC&&PC->IsLocalController()&&VC&&VC->GetWorld()==A->GetWorld()&&PC->GetViewTarget();
    }
    std::optional<Plan> Project(const Target& T,APlayerController& PC)const{
        namespace V=d32::terrain::viewport;
        auto L=V::layoutFor(T.bound,Bottom,Thickness,Half,T.product);if(!L)return {};
        Plan P;PC.GetViewportSize(P.width,P.height);
        for(size_t I=0;I<L->points.size();++I){
            const auto& W=L->points[I];FVector2D Screen;
            if(!PC.ProjectWorldLocationToScreen(FVector(W.x,0,W.z),Screen,false)||
               !FMath::IsFinite(Screen.X)||!FMath::IsFinite(Screen.Y)||Screen.X<0||Screen.Y<0||
               Screen.X>=P.width||Screen.Y>=P.height)return {};
            P.points[I]={int(FMath::RoundToInt(Screen.X)),int(FMath::RoundToInt(Screen.Y))};
        }
        return V::valid(P)?std::optional<Plan>(P):std::nullopt;
    }
    bool Archive(int32 W,int32 H,const TArray<FColor>& Bitmap,FString& Path){
        Path=FPaths::ChangeExtension(Filename,TEXT("ppm"));
        if(IFileManager::Get().FileExists(*Path))return false;
        const FString Header=FString::Printf(TEXT("P6\n%d %d\n255\n"),W,H);FTCHARToUTF8 Utf8(*Header);
        TArray<uint8> Bytes;Bytes.Reserve(Utf8.Length()+Bitmap.Num()*3);
        Bytes.Append(reinterpret_cast<const uint8*>(Utf8.Get()),Utf8.Length());
        for(const auto& C:Bitmap){Bytes.Add(C.R);Bytes.Add(C.G);Bytes.Add(C.B);}
        return FFileHelper::SaveArrayToFile(Bytes,*Path);
    }
    void AcceptPixels(const Target& T,const Plan& P,uint64_t DrawnFrame,int32 W,int32 H,
                      const std::vector<Rgb>& Pixels,const FString& File){
        namespace V=d32::terrain::viewport;
            auto L=V::layoutFor(T.bound,Bottom,Thickness,Half,T.product);
            if(!L)return;
            auto Result=V::captureMedians(P,Pixels);
            const bool Ok=Joint->recordViewport(T,Serial,RequestedFrame,DrawnFrame,Bottom,Thickness,Half,P,Pixels);
            const auto& A=T.bound->id;const auto& C=A.content;
            UE_LOG(LogTemp,Display,TEXT("J2_VIEWPORT_OBSERVED result=%d world=%llu field_epoch=%llu domain_epoch=%llu tx=%llu geometry=%llu job=%llu activation=%llu submitted=%llu requested=%llu captured=%llu serial=%llu removed=%d w=%d h=%d file=%s"),
                int32(Ok),(unsigned long long)C.request.world,(unsigned long long)C.request.fieldEpoch,(unsigned long long)C.request.domainEpoch,
                (unsigned long long)C.nextTx,(unsigned long long)C.geometryRevision,(unsigned long long)C.job,(unsigned long long)A.activationTick,
                (unsigned long long)T.submitted,(unsigned long long)RequestedFrame,(unsigned long long)DrawnFrame,(unsigned long long)Serial,int32(L->removed),W,H,*File);
            UE_LOG(LogTemp,Display,TEXT("GP031_VIEWPORT_STYLE version=%u tx=%llu result=%d"),T.styleVersion,(unsigned long long)C.nextTx,int32(Ok));
            if(L->anchorLost)UE_LOG(LogTemp,Display,TEXT("J3H_ANCHOR_VIEWPORT tx=%llu serial=%llu result=%d"),(unsigned long long)C.nextTx,(unsigned long long)Serial,int32(Ok));
            for(size_t I=0;I<Result.medians.size();++I){auto M=Result.medians[I];auto Q=P.points[I];
                UE_LOG(LogTemp,Display,TEXT("J2_VIEWPORT_PIXEL serial=%llu i=%d x=%d y=%d r=%d g=%d b=%d"),(unsigned long long)Serial,int32(I),Q.x,Q.y,int32(M.r),int32(M.g),int32(M.b));}
    }
    static bool AsyncScaled(){
        FString Side;
        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3TerrainMP"))&&
            !FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3AttachedPilot"))&&
            FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP031ScaledSide="),Side)&&
            (Side==TEXT("128")||Side==TEXT("256"));
    }
    bool SameRequest(APlayerController*& PC,UGameViewportClient*& VC)const{
        namespace V=d32::terrain::viewport;
        if(!Pending||!Joint||!Context(PC,VC)||PC!=Player.Get()||VC!=Viewport.Get())return false;
        if(bTerrainOnly&&(TerrainOnlyViewport.Get()!=VC||VC->EngineShowFlags.SkeletalMeshes))return false;
        auto Current=Joint->viewportTarget();
        if(!Current||!V::same(*Current,*Pending))return false;
        auto P=Project(*Pending,*PC);return P&&*P==Projected;
    }
    void ViewportRendered(FViewport* Drawn){
        namespace Q=PWGv3ViewportReadback;
        namespace V=d32::terrain::viewport;
        if(!IsInGameThread()||!AsyncCapture||AsyncCapture->Status()!=Q::EPhase::AwaitDraw)return;
        APlayerController* PC=nullptr;UGameViewportClient* VC=nullptr;
        if(!SameRequest(PC,VC)){Q::Cancel(AsyncCapture);return;}
        if(!Drawn||!Drawn->AsSceneViewport()||Drawn->AsSceneViewport()!=VC->Viewport)return;
        if(FScreenshotRequest::IsScreenshotRequested()||Drawn->GetSceneHDREnabled())return;
        if(Drawn->GetSizeXY()!=FIntPoint(Projected.width,Projected.height)||
           Drawn->GetRenderTargetTextureSizeXY()!=FIntPoint(Projected.width,Projected.height)||
           !V::drawFrameValid(Pending->submitted,RequestedFrame,GFrameCounter)){
            Q::Cancel(AsyncCapture);return;
        }
        Q::Submit(AsyncCapture,*Drawn,GFrameCounter);
    }
    bool PumpAsync(){
        namespace Q=PWGv3ViewportReadback;
        namespace V=d32::terrain::viewport;
        if(!AsyncCapture)return false;
        APlayerController* PC=nullptr;UGameViewportClient* VC=nullptr;
        const double Now=FPlatformTime::Seconds();
        if(!SameRequest(PC,VC)||Now-AsyncCapture->RequestedAt>10.)Q::Cancel(AsyncCapture);
        Q::Poll(AsyncCapture);
        const auto Phase=AsyncCapture->Status();
        if(Phase!=Q::EPhase::Ready&&Phase!=Q::EPhase::Failed)return true;
        UnbindDraw();
        bool Eligible=Phase==Q::EPhase::Ready&&!AsyncCapture->Cancelled.load(std::memory_order_acquire)&&
            SameRequest(PC,VC)&&V::drawFrameValid(Pending->submitted,RequestedFrame,AsyncCapture->DrawFrame)&&
            AsyncCapture->W==Projected.width&&AsyncCapture->H==Projected.height&&
            AsyncCapture->Pixels.size()==size_t(Projected.width)*size_t(Projected.height);
        UE_LOG(LogTemp,Display,TEXT("GP031_VIEWPORT_ASYNC serial=%llu eligible=%d elapsed_ms=%.3f map_ms=%.3f archive_ms=%.3f format=%u frame=%llu"),
            (unsigned long long)Serial,int32(Eligible),(Now-AsyncCapture->RequestedAt)*1000.,
            AsyncCapture->MapMs,AsyncCapture->ArchiveMs,unsigned(AsyncCapture->Format),
            (unsigned long long)AsyncCapture->DrawFrame);
        if(Eligible){
            try{AcceptPixels(*Pending,Projected,AsyncCapture->DrawFrame,AsyncCapture->W,AsyncCapture->H,
                             AsyncCapture->Pixels,AsyncCapture->File);}
            catch(...){UE_LOG(LogTemp,Error,TEXT("J2_VIEWPORT_CAPTURE_EXCEPTION"));}
        }
        RestoreTerrainOnly();
        AsyncCapture.Reset();Pending.reset();NextAttempt=Now+.35;
        return true;
    }
    void Captured(int32 W,int32 H,const TArray<FColor>& Bitmap){
        // Separate, opt-in post-cutover gameplay capture. This is a visual
        // review artifact, not a substitute for any existing field/NP gate.
        if(GameplayPendingTx){
            if(bCaptured||!IsInGameThread()||
               FPaths::ConvertRelativePathToFull(FScreenshotRequest::GetFilename())!=Filename)return;
            bCaptured=true;
            const auto Tx=GameplayPendingTx;GameplayPendingTx=0;
            APlayerController* PC=nullptr;UGameViewportClient* VC=nullptr;
            FString File;
            if(W>0&&H>0&&Bitmap.Num()==int64(W)*H&&Context(PC,VC)&&
               PC==Player.Get()&&VC==Viewport.Get()&&Joint&&Joint->interactive()&&Archive(W,H,Bitmap,File)){
                GameplayCapturedTx=Tx;
                UE_LOG(LogTemp,Display,TEXT("J3H_GAMEPLAY_VIEWPORT tx=%llu w=%d h=%d file=%s"),
                    (unsigned long long)Tx,W,H,*File);
            }
            return;
        }
        // Only our uniquely named request is eligible. A global delegate may
        // also see unrelated captures; never associate them with our field.
        if(!Pending||bCaptured||!IsInGameThread()||!Joint||
           FPaths::ConvertRelativePathToFull(FScreenshotRequest::GetFilename())!=Filename)return;
        bCaptured=true;
        namespace V=d32::terrain::viewport;
        const auto T=*Pending;auto Current=Joint->viewportTarget();
        APlayerController* PC=nullptr;UGameViewportClient* VC=nullptr;
        if(!Current||!V::same(*Current,T)||!Context(PC,VC)||PC!=Player.Get()||VC!=Viewport.Get()||
           W!=Projected.width||H!=Projected.height||Bitmap.Num()!=int64(W)*H||
           GFrameCounter<RequestedFrame||GFrameCounter<=T.submitted)return;
        auto P=Project(T,*PC);if(!P||!(*P==Projected))return;
        try{
            std::vector<Rgb> Pixels;Pixels.reserve(size_t(Bitmap.Num()));
            for(const auto& C:Bitmap)Pixels.push_back({C.R,C.G,C.B});
            FString File;if(!Archive(W,H,Bitmap,File))return;
            AcceptPixels(T,*P,GFrameCounter,W,H,Pixels,File);
        }catch(...){UE_LOG(LogTemp,Error,TEXT("J2_VIEWPORT_CAPTURE_EXCEPTION"));}
    }
public:
    // Runtime-only scene isolation, exclusively the authorized standalone
    // fixture. Keep actual AST pawn/attachments, field owner and camera.
    // No serialized actor, asset, second terrain, or editor-world mutation.
    static bool PrepareScene(AActor& A,bool StepCourse=false){
        FString Reason;
        auto* W=A.GetWorld();
        const bool bJ3=FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3TerrainMP"));
        if(!IsInGameThread()||!W||W->WorldType!=EWorldType::Game||
           (bJ3?(A.GetNetMode()!=NM_ListenServer&&A.GetNetMode()!=NM_Client):
              (A.GetNetMode()!=NM_Standalone||!A.HasAuthority()))||
           !APWGv3SandboxGameMode::IsIsolatedSandbox(W,Reason)||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3J1Terrain"))||
           !GEngine||!GEngine->GameViewport||GEngine->GameViewport->GetWorld()!=W)return false;
        auto* PC=W->GetFirstPlayerController();
        auto* Camera=PC?Cast<ACameraActor>(PC->GetViewTarget()):nullptr;
        if(!PC||!PC->GetPawn()||!Camera||!Camera->ActorHasTag(TEXT("PWGv3FixtureCamera"))||!Camera->GetCameraComponent())return false;
        int32 Hidden=0,Blocks=0;
        TArray<APawn*> ActualPawns;
        for(TActorIterator<APawn> It(W);It;++It)if(IsValid(*It))ActualPawns.Add(*It);
        for(TActorIterator<AActor> It(W);It;++It){
            auto* Item=*It;
            if(!IsValid(Item)||Item==&A||Item==Camera||Item->IsA<APawn>()||
               ActualPawns.ContainsByPredicate([&](APawn* P){return Item->IsAttachedTo(P)||Item->IsOwnedBy(P);}))continue;
            if(auto* Block=Cast<APWGv3FixtureBlock>(Item)){
                Block->SetFixtureActive(false);
                if(Block->IsFixtureActive())return false;
                ++Blocks;
            }else{
                // Existing placed scene meshes/brushes only. Preserve volume,
                // light, controller, gameplay service and actual pawn actors.
                if(Item->IsA<AVolume>()||(!Item->IsA<AStaticMeshActor>()&&
                    !Item->IsA<ABrush>()&&!Item->FindComponentByClass<UStaticMeshComponent>()))continue;
                Item->SetActorHiddenInGame(true);Item->SetActorEnableCollision(false);
                if(!Item->IsHidden()||Item->GetActorEnableCollision())return false;
                ++Hidden;
                UE_LOG(LogTemp,Display,TEXT("J2_SCENE_EXCLUDED actor=%s class=%s"),*Item->GetName(),*Item->GetClass()->GetName());
            }
        }
        // Use the supported UE debug view for the isolated Attached test.
        // Lit geometry is otherwise black in the terrain-only diagnostic.
        // No dynamic lighting cost, no material or physics asset changes.
        if(StepCourse|| (bJ3&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3AttachedPilot")))){
            GEngine->GameViewport->SetViewMode(VMI_Unlit);
            UE_LOG(LogTemp,Display,TEXT("J3H_VISUAL_UNLIT lighting=%d"),int32(GEngine->GameViewport->EngineShowFlags.Lighting));
        }
        // Fixed projection covers both 1280cm owners and the air witnesses.
        // Disable scene post-processing only on this actual game viewport:
        // the A3 unlit texture remains the sole terrain color source.
        auto* C=Camera->GetCameraComponent();
        const bool bFreshSlice=(StepCourse&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060FreshSlice")))||
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060IntegratedTerrain"));
        const bool bWide=bFreshSlice&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060WidePanorama"));
        const int32 ViewHeight=GEngine->GameViewport->Viewport?GEngine->GameViewport->Viewport->GetSizeXY().Y:340;
        constexpr double WidePixelsPerCm=.218;
        const double WideHeight=(FMath::Max(200,ViewHeight)*.5-5.)/WidePixelsPerCm;
        const float Ortho=bWide?float(FMath::Max(200,ViewHeight)/WidePixelsPerCm):2680.f;
        const bool bJoined=bWide&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060JoinedWindow"));
        Camera->SetActorLocationAndRotation(FVector(bJoined?1280.:0.,2000,bWide?WideHeight:(bFreshSlice?0.:440.)),FRotator(0,-90,0));
        C->SetProjectionMode(ECameraProjectionMode::Orthographic);C->SetOrthoWidth(Ortho);
        C->SetAspectRatio(16.f/9.f);C->bConstrainAspectRatio=false;
        C->PostProcessBlendWeight=0.f;
        auto& Flags=GEngine->GameViewport->EngineShowFlags;
        Flags.SetPostProcessing(false);Flags.SetTonemapper(false);Flags.SetEyeAdaptation(false);
        Flags.SetFog(false);Flags.SetAtmosphere(false);Flags.SetBloom(false);
        PC->SetViewTarget(Camera);
        UE_LOG(LogTemp,Display,TEXT("J2_SCENE_ISOLATED hidden_mesh_actors=%d fixture_blocks=%d ortho_width=%.1f postprocess=0"),Hidden,Blocks,double(Ortho));
        return true;
    }
    TPWGv3TerrainViewportProbe(AActor& A,uint16_t B,uint16_t T,uint16_t H,bool StepCourse=false):Owner(&A),Bottom(B),Thickness(T),Half(H),bStepCourse(StepCourse){}
    ~TPWGv3TerrainViewportProbe(){Unbind();PWGv3ViewportReadback::Cancel(AsyncCapture);RestoreTerrainOnly();} // game thread, before runtime/owner destruction
    void Pump(Runtime& R){
        if(!IsInGameThread())return;
        Joint=&R;
        if(PumpAsync())return;
        if(bCaptured){Unbind();Pending.reset();bCaptured=false;NextAttempt=FPlatformTime::Seconds()+.35;}
        if(GameplayPendingTx&&!FScreenshotRequest::IsScreenshotRequested()){Unbind();GameplayPendingTx=0;}
        // DEC041: all decorative resources and camera changes are local-only
        // and active exclusively after the existing gameplay/pixel gate opens.
        if(PWGv3Visual::ShowcaseRequested()||PWGv3Visual::GuidedDecorationScope()){
            if(!R.healthy()||!R.interactive()){
                if(Showcase)Showcase->Suspend();
            }else{
                if(!bShowcaseFailed){
                    pwg::j1::BoundLease B;
                    if constexpr(requires(const Runtime& X){X.bundle();}){
                        if(auto Live=R.bundle())B=Live->bound;
                    }else B=R.committedBound();
                    APlayerController* PC=nullptr;UGameViewportClient* VC=nullptr;
                    auto* A=Owner.Get();
                    if(B&&A&&Context(PC,VC)&&PC->GetPawn()){
                        auto* Cam=Cast<ACameraActor>(PC->GetViewTarget());
                        if(Cam){
                            if(!Showcase)Showcase=std::make_unique<PWGv3Visual::FShowcaseScene>();
                            if(!Showcase->Pump(*A,B,*Cam,*VC,*PC->GetPawn())){
                                Showcase->Suspend();bShowcaseFailed=true;
                                UE_LOG(LogTemp,Error,TEXT("GP031_SHOWCASE_PRESENTATION_FAILED"));
                            }
                        }
                    }
                }
                return;
            }
        }
        if(Pending||GameplayPendingTx||!R.healthy()||FPlatformTime::Seconds()<NextAttempt)return;
        if(R.interactive()){
            if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3AttachedPilot"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3VisualProof")))return;
            pwg::j1::BoundLease B;
            if constexpr(requires(const Runtime& X){X.bundle();}){
                if(auto Live=R.bundle())B=Live->bound;
            }else B=R.committedBound();
            if(!B)return;
            const uint64_t Tx=B->id.content.nextTx;
            if(Tx!=GameplayObservedTx){GameplayObservedTx=Tx;GameplaySince=FPlatformTime::Seconds();return;}
            if(Tx==GameplayCapturedTx||FPlatformTime::Seconds()-GameplaySince<.6||FScreenshotRequest::IsScreenshotRequested())return;
            APlayerController* PC=nullptr;UGameViewportClient* VC=nullptr;
            if(!Context(PC,VC))return;
            const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ChatGPT/J2Viewport"));
            if(!IFileManager::Get().MakeDirectory(*Dir,true)&&!IFileManager::Get().DirectoryExists(*Dir))return;
            Filename=Dir/FString::Printf(TEXT("J3H-gameplay-%s-%llu.png"),*Run,(unsigned long long)Tx);
            if(IFileManager::Get().FileExists(*Filename)||IFileManager::Get().FileExists(*FPaths::ChangeExtension(Filename,TEXT("ppm"))))return;
            GameplayPendingTx=Tx;Player=PC;Viewport=VC;
            Handle=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&TPWGv3TerrainViewportProbe::Captured);
            FScreenshotRequest::RequestScreenshot(Filename,false,false,false,FIntRect(),true);
            return;
        }
        auto Target=R.viewportTarget();
        if(!Target||GFrameCounter<=Target->submitted||FScreenshotRequest::IsScreenshotRequested()||Serial==UINT64_MAX)return;
        // Let the first committed terrain reach several actual draws before
        // asking for an isolated course witness. A rejected capture retries.
        if(bStepCourse&&GFrameCounter-Target->submitted<4)return;
        APlayerController* PC=nullptr;UGameViewportClient* VC=nullptr;
        if(!Context(PC,VC))return;
        auto P=Project(*Target,*PC);if(!P)return;
        const FString Dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ChatGPT/J2Viewport"));
        if(!IFileManager::Get().MakeDirectory(*Dir,true)&&!IFileManager::Get().DirectoryExists(*Dir))return;
        ++Serial;RequestedFrame=GFrameCounter;Projected=*P;Player=PC;Viewport=VC;
        Filename=Dir/FString::Printf(TEXT("J2-%s-%llu-%llu.png"),*Run,(unsigned long long)Target->bound->id.content.nextTx,(unsigned long long)Serial);
        if(IFileManager::Get().FileExists(*Filename))return;
        Pending=*Target;
        if(bStepCourse||AsyncScaled()){
            const auto File=FPaths::ChangeExtension(Filename,TEXT("ppm"));
            if(IFileManager::Get().FileExists(*File)){Pending.reset();return;}
            AsyncCapture=MakeShared<PWGv3ViewportReadback::FJob,ESPMode::ThreadSafe>(
                P->width,P->height,File,FPlatformTime::Seconds());
            if(AsyncScaled()&&Owner.IsValid()&&Owner->GetNetMode()==NM_Client&&
               Target->bound->id.content.nextTx==2&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ContinuousStepMP"))&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourse"))&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseMutation"))&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseAuto"))&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))){
                TerrainOnlyViewport=VC;bPriorSkeletalMeshes=VC->EngineShowFlags.SkeletalMeshes;
                bTerrainOnly=true;VC->EngineShowFlags.SetSkeletalMeshes(false);
                UE_LOG(LogTemp,Display,TEXT("GP050_STEP_MUTATION_TERRAIN_VIEW tx=2 serial=%llu skeletal=0 prior=%d"),(unsigned long long)Serial,int32(bPriorSkeletalMeshes));
            }
            DrawHandle=UGameViewportClient::OnViewportRendered().AddRaw(this,&TPWGv3TerrainViewportProbe::ViewportRendered);
            return;
        }
        Handle=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&TPWGv3TerrainViewportProbe::Captured);
        // No explicit render flush. Engine screenshot processing/readback can
        // have a cost; isolate and measure separately from common physics.
        FScreenshotRequest::RequestScreenshot(Filename,false,false,false,FIntRect(),true);
    }
};

using FJ2ViewportProbe=TPWGv3TerrainViewportProbe<d32::terrain::JointRuntime>;
