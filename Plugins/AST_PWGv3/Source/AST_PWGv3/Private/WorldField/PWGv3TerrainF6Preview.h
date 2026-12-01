#pragma once
// Isolated opt-in test fixture, only called by APWGv3TerrainA3GameMode after its original guard.
#include "WorldField/PWGv3TerrainF6Fixture.h"
#include "WorldField/PWGv3TerrainPreviewA2.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "UObject/UObjectGlobals.h"
#include "CoreGlobals.h"

class FPWGv3TerrainF6Preview
{
    using Root=f6render::Root;
    f6render::Spec Spec;
    std::unique_ptr<pwg::field::a2::Lifecycle> Field;
    Root Prior;
    FPWGv3TerrainPreviewA2 Preview;
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<AActor> Anchor,Backing;
    TWeakObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<UStaticMesh> Plane;
    TWeakObjectPtr<UMaterialInterface> Material;
    TArray<TWeakObjectPtr<UObject>> OldResources;
    FString Case,PendingPath,PendingPhase;
    int32 Trial=0,Phase=0;
    double Next=0,CaptureStart=0;
    uint64 CaptureFrame=0;
    bool Finished=false,FirstTick=false;
    static constexpr int32 Trials=6; // first trial warmup, five measured
    void Fail(const TCHAR* Why){
        if(Finished)return;
        Finished=true;
        UE_LOG(LogTemp,Error,TEXT("GP030F6 FINAL FAIL case=%s trial=%d reason=%s"),*Case,Trial,Why);
        Clear();FPlatformMisc::RequestExit(false);
    }
    bool SceneReady()const{
        auto* W=World.Get();
        auto* PC=W?W->GetFirstPlayerController():nullptr;
        return W&&PC&&Camera.IsValid()&&PC->GetViewTarget()==Camera.Get()&&GEngine&&
            GEngine->GameViewport&&GEngine->GameViewport->GetWorld()==W&&GEngine->GameViewport->Viewport&&
            GEngine->GameViewport->Viewport->GetSizeXY()==FIntPoint(1280,720);
    }
    bool ComponentsOK()const{
        if(!Anchor.IsValid()||!Field||!Preview.IsCurrent(*Field)||Preview.GetCurrentResources().Num()!=12)return false;
        TArray<UStaticMeshComponent*> C;Anchor->GetComponents(C);
        if(C.Num()!=4||Anchor->GetInstanceComponents().Num()!=4)return false;
        for(auto* Component:C)if(!Component||!Component->IsRegistered()||
            Component->GetCollisionEnabled()!=ECollisionEnabled::NoCollision||Component->GetGenerateOverlapEvents())return false;
        return true;
    }
    void Remember(){OldResources.Append(Preview.GetCurrentResources());}
    bool Gone(const TArray<TWeakObjectPtr<UObject>>& R)const{for(const auto& Item:R)if(Item.IsValid())return false;return true;}
    bool Apply(const TCHAR* Stage){
        FString Why;FPWGv3TerrainPreviewA2Metrics M;
        const double Start=FPlatformTime::Seconds();
        if(!Anchor.IsValid()||!Plane.IsValid()||!Material.IsValid()||
            !Preview.Apply(*Anchor.Get(),*Field,f6render::owners(),Field->currentOrigin(),1,*Plane.Get(),*Material.Get(),0,4,
                int64(4)*Spec.n*Spec.n,Why,&M))return false;
        const double Total=(FPlatformTime::Seconds()-Start)*1000;
        UE_LOG(LogTemp,Display,TEXT("GP030F6 APPLY case=%s trial=%d phase=%s frame=%llu packet_ms=%.6f raster_ms=%.6f texture_component_ms=%.6f submit_ms=%.6f total_ms=%.6f bytes=%llu"),
            *Case,Trial,Stage,static_cast<unsigned long long>(GFrameCounter),M.PacketMs,M.RasterMs,M.TextureComponentMs,M.PublishMs,Total,
            static_cast<unsigned long long>(4ULL*Spec.n*Spec.n*4));
        return ComponentsOK();
    }
    bool LogFacts(const TCHAR* Stage,bool Edited,const Root& Old){
        f6render::Facts F;auto R=Field->read();if(!f6render::facts(R,Spec,Edited,Old,F))return false;
        UE_LOG(LogTemp,Display,TEXT("GP030F6 ROOT case=%s trial=%d phase=%s tx=%llu tick=%llu digest=%llu removed=%llu changed=%llu rebuilt=%llu runs=%llu charge=%llu"),
            *Case,Trial,Stage,static_cast<unsigned long long>(R->transaction()),static_cast<unsigned long long>(R->tick()),
            static_cast<unsigned long long>(F.digest),static_cast<unsigned long long>(F.removed),static_cast<unsigned long long>(F.changed),
            static_cast<unsigned long long>(F.rebuilt),static_cast<unsigned long long>(F.runs),static_cast<unsigned long long>(F.charge));
        for(auto K:f6render::owners()){
            auto C=R->chunks().at(K);
            UE_LOG(LogTemp,Display,TEXT("GP030F6 STAMP case=%s trial=%d phase=%s x=%lld z=%lld epoch=%llu rev=%llu hash=%llu"),
                *Case,Trial,Stage,static_cast<long long>(K.x),static_cast<long long>(K.z),static_cast<unsigned long long>(C->stamp().epoch),
                static_cast<unsigned long long>(C->stamp().revision),static_cast<unsigned long long>(C->contentHash()));
        }
        return true;
    }
    bool BeginTrial(){
        f6render::InitTimes T;Field=f6render::make(Spec,T);if(!Field)return false;
        UE_LOG(LogTemp,Display,TEXT("GP030F6 INIT case=%s trial=%d side=%d cm=%d construction_ms=%.6f derive_request_ms=%.6f derive_ms=%.6f derive_complete_commit_ms=%.6f"),
            *Case,Trial,int32(Spec.n),Spec.cm,T.construction,T.request,T.derive,T.commit);
        return LogFacts(TEXT("before"),false,{})&&Apply(TEXT("before"));
    }
    bool Edit(){
        Prior=Field->read();std::vector<pwg::field::Edit> Request;f6render::EditTimes T;
        if(!f6render::cut(*Field,Spec,Prior,Request,T))return false;
        UE_LOG(LogTemp,Display,TEXT("GP030F6 EDIT case=%s trial=%d frame=%llu request_ms=%.6f edit_prepare_commit_ms=%.6f"),
            *Case,Trial,static_cast<unsigned long long>(GFrameCounter),T.request,T.edit);
        if(Preview.IsCurrent(*Field))return false;
        Remember();Preview.InvalidateIfStale(*Field);
        if(!LogFacts(TEXT("after"),true,Prior)||!Apply(TEXT("after")))return false;
        // Exact stale request must not publish; failed visual staging must preserve the valid current preview.
        auto Current=Field->read();if(Field->editOffline(Request,Current->tick()+1)==pwg::field::a2::Code::Ok||Field->read()!=Current)return false;
        FString Why;
        if(Preview.Apply(*Anchor.Get(),*Field,{{-1,-1},{99,99}},Field->currentOrigin(),1,*Plane.Get(),*Material.Get(),0,4,
            int64(4)*Spec.n*Spec.n,Why)||Why!=TEXT("unready_or_stale_packet")||!ComponentsOK())return false;
        auto Rejected=Preview.GetRejectedResources();
        if(Rejected.Num()!=3)return false;
        CollectGarbage(RF_NoFlags);
        if(!Gone(Rejected)||!Gone(OldResources)||!ComponentsOK())return false;
        OldResources.Reset();
        UE_LOG(LogTemp,Display,TEXT("GP030F6 REJECT case=%s trial=%d preserved=1 rejected_gc=1 old_gc=1"),*Case,Trial);
        return true;
    }
    bool Capture(const TCHAR* Stage){
        if(!SceneReady()||!ComponentsOK()||FScreenshotRequest::IsScreenshotRequested())return false;
        PendingPhase=Stage;
        PendingPath=FPaths::ProjectSavedDir()/FString::Printf(TEXT("f6-%s-%02d-%s.png"),*Case,Trial,Stage);
        if(IFileManager::Get().FileExists(*PendingPath))return false;
        CaptureStart=FPlatformTime::Seconds();CaptureFrame=GFrameCounter;
        FScreenshotRequest::RequestScreenshot(PendingPath,false,false);
        return true;
    }
    bool CleanupTrial(){
        Remember();Preview.Clear();Prior.reset();Field.reset();CollectGarbage(RF_NoFlags);
        if(!Gone(OldResources)||!Anchor.IsValid()||Anchor->GetInstanceComponents().Num()!=0)return false;
        TArray<UStaticMeshComponent*> C;Anchor->GetComponents(C);if(C.Num()!=0)return false;
        OldResources.Reset();
        const auto M=FPlatformMemory::GetStats();
        UE_LOG(LogTemp,Display,TEXT("GP030F6 CLEAN case=%s trial=%d components=0 weak_gc=1 used_physical=%llu peak_physical=%llu used_virtual=%llu peak_virtual=%llu"),
            *Case,Trial,static_cast<unsigned long long>(M.UsedPhysical),static_cast<unsigned long long>(M.PeakUsedPhysical),
            static_cast<unsigned long long>(M.UsedVirtual),static_cast<unsigned long long>(M.PeakUsedVirtual));
        return true;
    }
public:
    void Start(UWorld* W){
        World=W;
        if(!W||!FParse::Value(FCommandLine::Get(),TEXT("GP030F6Case="),Case)){Fail(TEXT("missing_case"));return;}
        if(Case==TEXT("thin128"))Spec={128,10,f6render::Shape::Thin};
        else if(Case==TEXT("thin256"))Spec={256,5,f6render::Shape::Thin};
        else if(Case==TEXT("radial128"))Spec={128,10,f6render::Shape::Radial};
        else if(Case==TEXT("radial256"))Spec={256,5,f6render::Shape::Radial};
        else {Fail(TEXT("bad_case"));return;}
        auto* A=W->SpawnActor<AActor>();if(!A){Fail(TEXT("anchor"));return;}
        Anchor=A;auto* R=NewObject<USceneComponent>(A);A->SetRootComponent(R);R->RegisterComponent();
        Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
        Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/AST_PWGv3/GP030A3/M_TerrainA3.M_TerrainA3"));
        auto* Back=W->SpawnActor<AActor>();Backing=Back;
        if(!Back||!Plane.IsValid()||!Material.IsValid()){Fail(TEXT("scene_assets"));return;}
        auto* B=NewObject<UStaticMeshComponent>(Back);Back->SetRootComponent(B);B->SetStaticMesh(Plane.Get());
        B->SetCollisionEnabled(ECollisionEnabled::NoCollision);B->SetGenerateOverlapEvents(false);B->SetCanEverAffectNavigation(false);B->SetCastShadow(false);
        B->SetWorldLocation(FVector(0,-20,0));B->SetWorldRotation(FRotator(0,0,90));B->SetWorldScale3D(FVector(24,16,1));
        auto* Tex=UTexture2D::CreateTransient(1,1,PF_B8G8R8A8);
        if(!Tex||!Tex->GetPlatformData()||Tex->GetPlatformData()->Mips.Num()!=1){Fail(TEXT("back_texture"));return;}
        auto& Bulk=Tex->GetPlatformData()->Mips[0].BulkData;
        if(Bulk.GetBulkDataSize()!=4){Fail(TEXT("back_size"));return;}
        const uint8 Color[4]={65,33,12,255};auto* Data=Bulk.Lock(LOCK_READ_WRITE);
        if(!Data){Bulk.Unlock();Fail(TEXT("back_lock"));return;}
        FMemory::Memcpy(Data,Color,4);Bulk.Unlock();Tex->NeverStream=true;Tex->SRGB=true;Tex->Filter=TF_Nearest;Tex->UpdateResource();
        auto* MID=UMaterialInstanceDynamic::Create(Material.Get(),B);if(!MID){Fail(TEXT("back_material"));return;}
        MID->SetTextureParameterValue(TEXT("TerrainColor"),Tex);B->SetMaterial(0,MID);B->RegisterComponent();
        auto* Cam=W->SpawnActor<ACameraActor>(FVector(0,1000,0),FRotator(0,-90,0));Camera=Cam;
        auto* PC=W->GetFirstPlayerController();if(!Cam||!PC){Fail(TEXT("camera"));return;}
        Cam->GetCameraComponent()->SetProjectionMode(ECameraProjectionMode::Orthographic);Cam->GetCameraComponent()->SetOrthoWidth(2048);
        PC->SetViewTarget(Cam);
        UE_LOG(LogTemp,Display,TEXT("GP030F6 START case=%s side=%d cm=%d trials=%d warmups=1 ortho=2048 viewport=1280x720 mode=SP"),*Case,int32(Spec.n),Spec.cm,Trials);
    }
    void Tick(){
        if(Finished)return;
        const double Now=FPlatformTime::Seconds();
        if(!FirstTick){FirstTick=true;Next=Now+5;return;}
        if(!PendingPath.IsEmpty()){
            const int64 Bytes=IFileManager::Get().FileSize(*PendingPath);
            if(Bytes>0&&!FScreenshotRequest::IsScreenshotRequested()&&GFrameCounter>CaptureFrame){
                UE_LOG(LogTemp,Display,TEXT("GP030F6 CAPTURE case=%s trial=%d phase=%s request_frame=%llu observed_frame=%llu elapsed_ms=%.6f bytes=%lld"),
                    *Case,Trial,*PendingPhase,static_cast<unsigned long long>(CaptureFrame),static_cast<unsigned long long>(GFrameCounter),
                    (Now-CaptureStart)*1000,static_cast<long long>(Bytes));
                PendingPath.Reset();PendingPhase.Reset();Next=Now+0.25;
            }else if(Now-CaptureStart>20){Fail(TEXT("capture_timeout"));}
            return;
        }
        if(Now<Next)return;
        if(!SceneReady()){Fail(TEXT("viewport_owner_or_size"));return;}
        Next=Now+0.5;
        switch(Phase++){
            case 0:if(!BeginTrial())Fail(TEXT("initial_fixture"));break;
            case 1:if(!Capture(TEXT("before")))Fail(TEXT("capture_before"));break;
            case 2:if(!Edit())Fail(TEXT("edit_or_reject"));break;
            case 3:if(!Capture(TEXT("after")))Fail(TEXT("capture_after"));break;
            case 4:
                if(!CleanupTrial()){Fail(TEXT("cleanup"));return;}
                if(++Trial==Trials){
                    Finished=true;
                    UE_LOG(LogTemp,Display,TEXT("GP030F6 FINAL PASS case=%s trials=%d"),*Case,Trials);
                    FPlatformMisc::RequestExit(false);
                }else Phase=0;
                break;
            default:Fail(TEXT("phase"));break;
        }
    }
    void Clear(){
        Preview.Clear();Prior.reset();Field.reset();
        if(Anchor.IsValid())Anchor->Destroy();
        if(Backing.IsValid())Backing->Destroy();
        if(Camera.IsValid())Camera->Destroy();
    }
};
