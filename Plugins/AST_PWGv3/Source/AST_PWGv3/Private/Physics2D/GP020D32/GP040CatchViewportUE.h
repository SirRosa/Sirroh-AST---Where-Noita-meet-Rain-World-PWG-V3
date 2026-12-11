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
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "UObject/UnrealType.h"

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
    bool bTimelineJob=false,bTimelineCurrent=false,bVault5TimelineJob=false;
    TWeakObjectPtr<USkeletalMeshComponent> WitnessMesh;
    TWeakObjectPtr<APawn> WitnessPawn;
    FDelegateHandle WitnessFinalize;
    uint64 WitnessSequence=0,WitnessTick=0,WitnessFinalFrame=0,WitnessFinalTick=0,WitnessRequestTick=0;
    double WitnessClip=0.,WitnessIK=0.,WitnessFinalClip=-1.,WitnessFinalIK=-1.;
    unsigned WitnessPhase=0,WitnessFinalPhase=0;
    bool bWitnessValid=false;
    FVector WitnessRear=FVector::ZeroVector;
    bool Vault5WitnessRequested()const{
        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault5TransitionWitness"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"));
    }
    void DetachWitness(){
        if(WitnessFinalize.IsValid())if(auto* M=WitnessMesh.Get())M->UnregisterOnBoneTransformsFinalizedDelegate(WitnessFinalize);
        WitnessFinalize.Reset();WitnessMesh.Reset();WitnessPawn.Reset();bWitnessValid=false;WitnessFinalFrame=0;
    }
    void ObserveWitness(){
        auto* M=WitnessMesh.Get();auto* P=WitnessPawn.Get();
        if(!IsInGameThread()||!bWitnessValid||!M||!P||M->GetOwner()!=P||M->IsRunningParallelEvaluation())return;
        if(M->GetBoneIndex(TEXT("root"))==INDEX_NONE||M->GetBoneIndex(TEXT("pelvis"))==INDEX_NONE||
           M->GetBoneIndex(TEXT("head"))==INDEX_NONE||M->GetBoneIndex(TEXT("hand_l"))==INDEX_NONE||M->GetBoneIndex(TEXT("hand_r"))==INDEX_NONE)return;
        const auto Root=M->GetSocketTransform(TEXT("root")),Pelvis=M->GetSocketTransform(TEXT("pelvis")),Head=M->GetSocketTransform(TEXT("head"));
        const auto LH=M->GetSocketLocation(TEXT("hand_l")),RH=M->GetSocketLocation(TEXT("hand_r"));
        const auto LF=M->GetSocketLocation(TEXT("foot_l")),RF=M->GetSocketLocation(TEXT("foot_r"));
        WitnessFinalFrame=GFrameCounter;WitnessFinalTick=WitnessTick;WitnessFinalClip=WitnessClip;
        WitnessFinalPhase=WitnessPhase;WitnessFinalIK=WitnessIK;
        double Applied=-1.;int32 WeightFields=0;
        const USkeletalMeshComponent* ReadMesh=M;
        for(const UAnimInstance* A:ReadMesh->GetLinkedAnimInstances())if(IsValid(A))
            if(const auto* F=FindFProperty<FNumericProperty>(A->GetClass(),TEXT("PWGv3NativeIKWeight"));F&&F->IsFloatingPoint()){
                Applied=F->GetFloatingPointPropertyValue(F->ContainerPtrToValuePtr<void>(A));++WeightFields;
            }
        if(WeightFields!=1)Applied=-1.;
        const auto* Anim=M->GetAnimInstance();
        UE_LOG(LogTemp,Display,TEXT("GP040_VAULT5_FINAL_IK pawn=%s role=%d tick=%llu engine=%llu submitted=%.3f applied=%.3f fields=%d curves=(%.3f,%.3f,%.3f,%.3f)"),
            *GetNameSafe(P),int32(P->GetLocalRole()),(unsigned long long)WitnessTick,(unsigned long long)WitnessFinalFrame,WitnessIK,Applied,WeightFields,
            Anim?Anim->GetCurveValue(TEXT("LeftHandIK")):-1.f,Anim?Anim->GetCurveValue(TEXT("RightHandIK")):-1.f,
            Anim?Anim->GetCurveValue(TEXT("LeftFootIK")):-1.f,Anim?Anim->GetCurveValue(TEXT("RightFootIK")):-1.f);
        UE_LOG(LogTemp,Display,TEXT("GP040_VAULT5_FINAL_POSE pawn=%s role=%d sequence=%llu tick=%llu engine=%llu clip=%.9f phase=%u ik_weight=%.3f actor=%s mesh=%s root=%s pelvis=%s head=%s rear=%s lh=%s rh=%s lf=%s rf=%s lh_dist=%.3f rh_dist=%.3f"),
            *GetNameSafe(P),int32(P->GetLocalRole()),(unsigned long long)WitnessSequence,(unsigned long long)WitnessTick,(unsigned long long)WitnessFinalFrame,WitnessClip,WitnessPhase,WitnessIK,
            *P->GetActorTransform().ToString(),*M->GetComponentTransform().ToString(),*Root.ToString(),*Pelvis.ToString(),*Head.ToString(),*WitnessRear.ToString(),
            *LH.ToString(),*RH.ToString(),*LF.ToString(),*RF.ToString(),FVector::Dist(LH,WitnessRear),FVector::Dist(RH,WitnessRear));
    }
    void UpdateWitness(APawn* P,USkeletalMeshComponent* M,const pwg::traversal::ActionState* State,const FVector& Rear,double IK,bool Valid){
        if(!P||!M||!State||!Valid||M->GetOwner()!=P){DetachWitness();return;}
        if(WitnessMesh.Get()!=M||WitnessPawn.Get()!=P||!WitnessFinalize.IsValid()){
            DetachWitness();WitnessMesh=M;WitnessPawn=P;
            WitnessFinalize=M->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateLambda([this](){ObserveWitness();}));
        }
        WitnessSequence=State->clip.action;WitnessTick=State->clip.simTick;WitnessClip=State->clip.position;
        WitnessPhase=unsigned(State->ticket.phase);WitnessRear=Rear;WitnessIK=IK;bWitnessValid=true;
    }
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
            if(bVault5TimelineJob){
                // Bind to the actual finalized pose of this draw, never the older request.
                if(!bTimelineCurrent||!bWitnessValid||TimelineCurrentSequence!=Sequence||WitnessSequence!=Sequence||
                   WitnessFinalFrame!=GFrameCounter||WitnessFinalTick!=TimelineCurrentTick||WitnessClip!=TimelineCurrentClip||
                   WitnessFinalClip!=WitnessClip||WitnessFinalPhase!=WitnessPhase||WitnessFinalIK!=WitnessIK)return;
                SampleTick=TimelineCurrentTick;Clip=TimelineCurrentClip;
                UE_LOG(LogTemp,Display,TEXT("GP040_VAULT5_DRAW role=%d pawn=%s sequence=%llu request_tick=%llu actual_tick=%llu clip=%.9f phase=%u ik_weight=%.3f draw=%llu file=%s"),
                    int32(P->GetLocalRole()),*GetNameSafe(P),(unsigned long long)Sequence,(unsigned long long)WitnessRequestTick,
                    (unsigned long long)SampleTick,Clip,WitnessPhase,WitnessIK,(unsigned long long)GFrameCounter,*Job->File);
            }else if(!bTimelineCurrent||TimelineCurrentSequence!=Sequence||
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
    ~FGP040CatchViewport(){DetachWitness();Unbind();RestoreFocus();if(Job)PWGv3ViewportReadback::Cancel(Job);}
    void Pump(APawn* P,const pwg::traversal::ActionState* State,bool Published,
        USkeletalMeshComponent* Mesh=nullptr,const FVector& Rear=FVector::ZeroVector,double IK=0.,bool VisualValid=false){
        namespace Q=PWGv3ViewportReadback;
        namespace T=pwg::traversal;
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Capture")))return;
        const bool Active=P&&State&&State->ticket.active&&!State->suspended&&Published;
        const bool Vault5Timeline=Active&&State->definition.asset==5&&Vault5WitnessRequested();
        if(Vault5Timeline)UpdateWitness(P,Mesh,State,Rear,IK,VisualValid);
        else if(WitnessFinalize.IsValid())DetachWitness();
        const bool Timeline=Vault5Timeline||(Active&&(State->definition.asset==11||State->definition.asset==6||State->definition.asset==7||State->definition.asset==8||State->definition.asset==9||State->definition.asset==10||State->definition.asset==12||State->definition.asset==13||State->definition.asset==14||State->definition.asset==15)&&TimelineRequested());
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
                TimelineCurrentSequence!=Sequence||(!bVault5TimelineJob&&(TimelineCurrentTick!=SampleTick||TimelineCurrentClip!=Clip))))Q::Cancel(Job);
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
                    bTimelineJob=false;bVault5TimelineJob=false;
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
        bTimelineJob=Timeline;bVault5TimelineJob=Vault5Timeline;WitnessRequestTick=SampleTick;
        if(Timeline){TimelineLastTick=C.simTick;TimelineLastClip=C.position;++TimelineAttempts;}
        else CapturedSequence=C.action;
        Job=MakeShared<Q::FJob,ESPMode::ThreadSafe>(Size.X,Size.Y,File,FPlatformTime::Seconds(),Q::EArchive::Png);
        Draw=UGameViewportClient::OnViewportRendered().AddRaw(this,&FGP040CatchViewport::Rendered);
        UE_LOG(LogTemp,Display,TEXT("GP040_CATCH_CAPTURE_REQUEST role=%d pawn=%s sequence=%llu tick=%llu file=%s"),
            int32(P->GetLocalRole()),*GetNameSafe(P),(unsigned long long)Sequence,(unsigned long long)SampleTick,*File);
    }
};
