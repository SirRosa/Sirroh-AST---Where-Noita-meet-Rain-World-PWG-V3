#include "WorldField/PWGv3TerrainA3GameMode.h"
#include "WorldField/PWGv3TerrainPreviewA2.h"
#include "WorldField/PWGv3TerrainF6Preview.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"
#include "UObject/UObjectGlobals.h"

using namespace pwg::field;
class FPWGv3TerrainA3State
{
public:
    std::unique_ptr<a2::Lifecycle> Field;
    FPWGv3TerrainPreviewA2 Preview;
    TSharedPtr<FPWGv3TerrainF6Preview> F6;
    TWeakObjectPtr<AActor> Anchor;
    TWeakObjectPtr<UStaticMesh> Plane;
    TWeakObjectPtr<UMaterialInterface> Material;
    int Phase=0;
    double Next=0;
    bool Failed=false,FirstTick=false;
    TArray<TWeakObjectPtr<UObject>> OldResources;
    void Remember(){OldResources.Append(Preview.GetCurrentResources());}
    bool ResourcesGone(const TArray<TWeakObjectPtr<UObject>>& List) const
    {for(const auto& Item:List)if(Item.IsValid())return false;return true;}
    const Key Left{-1,0},Right{0,0},Edge{-2,-1};
    std::vector<Key> Keys{Left,Right};
    bool Check(bool Value,const TCHAR* Label)
    {
        UE_LOG(LogTemp,Display,TEXT("GP030A3 %s %s"),Value?TEXT("PASS"):TEXT("FAIL"),Label);
        Failed|=!Value;return Value;
    }
    bool Derive(Key K)
    {
        if(Field->requestDerived(K)!=a2::Code::Ok)return false;
        auto W=Field->take();if(!W)return false;
        const auto Id=W->generation;auto V=a2::derive(*W);W.reset();
        return Field->complete(std::move(V))==a2::Code::Ok&&Field->commit(Id,Field->read()->tick()+1)==a2::Code::Ok;
    }
    bool Apply()
    {
        FString Why;
        const bool Ok=Anchor.IsValid()&&Plane.IsValid()&&Material.IsValid()&&
            Preview.Apply(*Anchor.Get(),*Field,Keys,Field->currentOrigin(),1,*Plane.Get(),*Material.Get(),0,2,32768,Why);
        UE_LOG(LogTemp,Display,TEXT("GP030A3 APPLY %s"),*Why);
        return Ok;
    }
    int Count()const
    {
        if(!Anchor.IsValid())return -1;
        TArray<UStaticMeshComponent*> C;Anchor->GetComponents(C);return C.Num();
    }
    void Capture(const TCHAR* Name)
    {
        const FString File=FPaths::ProjectSavedDir()/FString(Name);
        FScreenshotRequest::RequestScreenshot(File,false,false);
        UE_LOG(LogTemp,Display,TEXT("GP030A3 CAPTURE %s"),*File);
    }
};
APWGv3TerrainA3GameMode::APWGv3TerrainA3GameMode()
{
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=nullptr;
    bStartPlayersAsSpectators=true;
}
APWGv3TerrainA3GameMode::~APWGv3TerrainA3GameMode()=default;
bool APWGv3TerrainA3GameMode::IsIsolatedPreview(const UWorld* World,FString& Reason)
{
    if(!World||World->WorldType!=EWorldType::Game||World->GetNetMode()!=NM_Standalone||
        !FParse::Param(FCommandLine::Get(),TEXT("GP030A3"))||
        !World->GetAuthGameMode<APWGv3TerrainA3GameMode>())
    {Reason=TEXT("not_opt_in_standalone");return false;}
    FString Expected;
    if(!FParse::Value(FCommandLine::Get(),TEXT("GP030A3ExpectedSaved="),Expected))
    {Reason=TEXT("missing_saved");return false;}
    FString Actual=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    Expected=FPaths::ConvertRelativePathToFull(Expected);
    FPaths::NormalizeDirectoryName(Actual);FPaths::NormalizeDirectoryName(Expected);
    if(!Actual.Equals(Expected,ESearchCase::IgnoreCase)||!Actual.Contains(TEXT("/Saved/ChatGPT/PWGv3/GP-030/")))
    {Reason=TEXT("wrong_saved_root");return false;}
    Reason=TEXT("ok");return true;
}
void APWGv3TerrainA3GameMode::StartPlay()
{
    Super::StartPlay();
    FString Why;
    if(!IsIsolatedPreview(GetWorld(),Why)){UE_LOG(LogTemp,Error,TEXT("GP030A3 DENIED %s"),*Why);FPlatformMisc::RequestExit(false);return;}
    State=MakeShared<FPWGv3TerrainA3State>();
    auto& S=*State;
    if(FParse::Param(FCommandLine::Get(),TEXT("GP030F6"))){
        S.F6=MakeShared<FPWGv3TerrainF6Preview>();
        S.F6->Start(GetWorld());
        return;
    }
    auto R=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    Config C;C.world=1;C.generatorVersion=1;C.generatorHash=8;C.seed=17;C.side=128;C.cellCmNumerator=5;C.cellCmDenominator=2;
    S.Field=a2::Lifecycle::create(C,R,{});
    if(!S.Field){S.Check(false,TEXT("field"));FPlatformMisc::RequestExit(false);return;}
    for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x){
        Key K{x,z};Stamp St{K,1,1};std::vector<MaterialId> Cells(128*128);
        if(z==0&&(x==-1||x==0))for(int j=0;j<128;++j)for(int i=0;i<128;++i){
            const int GX=x*128+i;
            const int Floor=24+(GX+128)/16;
            const int Roof=105-(GX+128)/24;
            if(j<Floor||j>Roof||(GX>=-7&&GX<=6&&j>=52&&j<=63))
                Cells[size_t(j)*128+size_t(i)]=(j<Floor-9||j>Roof+6)?7:42;
        }
        auto Ch=Chunk::create(St,128,std::move(Cells),*R);
        if(!S.Check(S.Field->request(St)==a2::Code::Ok,TEXT("request"))){FPlatformMisc::RequestExit(false);return;}
        auto W=S.Field->take();if(!W){FPlatformMisc::RequestExit(false);return;}
        auto Id=W->generation;W.reset();
        if(!S.Check(S.Field->complete({Id,BuildError::None,std::move(Ch),{}})==a2::Code::Ok&&
            S.Field->commit(Id,S.Field->read()->tick()+1)==a2::Code::Ok,TEXT("load"))){FPlatformMisc::RequestExit(false);return;}
    }
    if(!S.Check(S.Derive(S.Left)&&S.Derive(S.Right),TEXT("derive_both"))){FPlatformMisc::RequestExit(false);return;}
    auto* A=GetWorld()->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(A);A->SetRootComponent(Root);Root->RegisterComponent();
    S.Anchor=A;
    S.Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    S.Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/AST_PWGv3/GP030A3/M_TerrainA3.M_TerrainA3"));
    // Separate fixture-only opaque backing plane, behind the field, to prove masking.
    auto* Back=GetWorld()->SpawnActor<AActor>();
    auto* BackPlane=NewObject<UStaticMeshComponent>(Back);Back->SetRootComponent(BackPlane);
    BackPlane->SetStaticMesh(S.Plane.Get());BackPlane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BackPlane->SetGenerateOverlapEvents(false);BackPlane->SetCanEverAffectNavigation(false);
    BackPlane->SetCastShadow(false);
    BackPlane->SetWorldLocation(FVector(0,-20,160));
    BackPlane->SetWorldRotation(FRotator(0,0,90));
    BackPlane->SetWorldScale3D(FVector(8,5,1));
    auto* BackTexture=UTexture2D::CreateTransient(1,1,PF_B8G8R8A8);
    if(!BackTexture||!BackTexture->GetPlatformData()){S.Check(false,TEXT("background_texture"));FPlatformMisc::RequestExit(false);return;}
    auto& Bulk=BackTexture->GetPlatformData()->Mips[0].BulkData;
    if(Bulk.GetBulkDataSize()!=4){S.Check(false,TEXT("background_size"));FPlatformMisc::RequestExit(false);return;}
    const uint8 Color[4]={65,33,12,255};
    auto* Data=Bulk.Lock(LOCK_READ_WRITE);FMemory::Memcpy(Data,Color,4);Bulk.Unlock();
    BackTexture->NeverStream=true;BackTexture->SRGB=true;BackTexture->Filter=TF_Nearest;BackTexture->UpdateResource();
    auto* BackMaterial=UMaterialInstanceDynamic::Create(S.Material.Get(),BackPlane);
    if(!BackMaterial){S.Check(false,TEXT("background_material"));FPlatformMisc::RequestExit(false);return;}
    BackMaterial->SetTextureParameterValue(TEXT("TerrainColor"),BackTexture);
    BackPlane->SetMaterial(0,BackMaterial);BackPlane->RegisterComponent();
    auto* Camera=GetWorld()->SpawnActor<ACameraActor>(FVector(0,1000,160),FRotator(0,-90,0));
    Camera->GetCameraComponent()->SetProjectionMode(ECameraProjectionMode::Orthographic);
    Camera->GetCameraComponent()->SetOrthoWidth(760);
    if(auto* PC=GetWorld()->GetFirstPlayerController())PC->SetViewTarget(Camera);
    if(!S.Check(S.Apply()&&S.Count()==2&&S.Preview.IsCurrent(*S.Field),TEXT("initial_render"))){FPlatformMisc::RequestExit(false);return;}
    // Start the delay at the first actual game tick, not StartPlay during engine init.
    S.Next=0;
}
void APWGv3TerrainA3GameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!State)return;
    auto& S=*State;
    if(S.F6){S.F6->Tick();return;}
    if(!S.FirstTick){S.FirstTick=true;S.Next=FPlatformTime::Seconds()+5.0;return;}
    if(FPlatformTime::Seconds()<S.Next)return;
    S.Next=FPlatformTime::Seconds()+3.0;
    switch(S.Phase++){
    case 0:
        S.Capture(TEXT("01-initial.png"));break;
    case 1:{
        auto Old=S.Field->read();
        auto StampValue=Old->chunks().at(S.Left)->stamp();
        Edit E{StampValue,{}};
        for(uint16_t z=0;z<33;++z)for(uint16_t x=118;x<128;++x)E.cells.push_back({x,z,0});
        auto StampRight=Old->chunks().at(S.Right)->stamp();
        Edit E2{StampRight,{}};
        for(uint16_t z=0;z<33;++z)for(uint16_t x=0;x<10;++x)E2.cells.push_back({x,z,0});
        S.Check(S.Field->editOffline({E,E2},Old->tick()+1)==a2::Code::Ok,TEXT("seam_edit"));
        S.Remember();
        S.Check(!S.Preview.IsCurrent(*S.Field),TEXT("stale_root"));S.Preview.InvalidateIfStale(*S.Field);
        S.Check(S.Count()==0&&S.Apply()&&S.Count()==2,TEXT("rebuild_after_edit"));break;}
    case 2:S.Capture(TEXT("02-edited.png"));break;
    case 3:{
        S.Field->setOrigin({{-1,0},2,2});
        S.Remember();
        S.Check(!S.Preview.IsCurrent(*S.Field),TEXT("stale_origin"));
        S.Preview.InvalidateIfStale(*S.Field);
        S.Anchor->SetActorLocation(FVector(-320,0,0));
        S.Check(S.Apply()&&S.Count()==2,TEXT("rebase_render"));
        FString Why;auto Bad=S.Keys;Bad.push_back({99,99});
        // Budget permits first chunk then rejects missing third; old valid presentation remains.
        S.Check(!S.Preview.Apply(*S.Anchor.Get(),*S.Field,{{-1,0},{99,99}},S.Field->currentOrigin(),
            1,*S.Plane.Get(),*S.Material.Get(),0,2,32768,Why)&&S.Count()==2,TEXT("negative_staging_cleanup"));
        auto Rejected=S.Preview.GetRejectedResources();
        S.Check(Rejected.Num()==3,TEXT("negative_resource_count"));
        CollectGarbage(RF_NoFlags);
        S.Check(S.ResourcesGone(Rejected),TEXT("negative_resource_gc"));
        S.Check(S.Preview.GetCurrentResources().Num()==6&&S.Preview.IsCurrent(*S.Field),TEXT("valid_resources_survive_gc"));
        break;}
    case 4:S.Capture(TEXT("03-rebase.png"));break;
    case 5:{
        auto& F=*S.Field;
        S.Check(F.beginRetire(S.Edge)==a2::Code::Referenced,TEXT("halo_retire_rejected"));
        S.Check(F.dropDerived(S.Left,F.read()->tick()+1)==a2::Code::Ok,TEXT("drop_derived"));
        S.Remember();S.Preview.InvalidateIfStale(F);S.Keys={S.Right};
        auto Old=F.read();auto C=Old->chunks().at(S.Edge);
        S.Check(F.recordDurableReceipt({C->stamp(),C->contentHash(),1})==a2::Code::Ok,TEXT("modeled_receipt"));
        S.Check(F.beginRetire(S.Edge)==a2::Code::Ok&&F.finishRetire(S.Edge,F.read()->tick()+1)==a2::Code::Ok,TEXT("retire"));
        S.Check(S.Apply()&&S.Count()==1,TEXT("single_chunk"));break;}
    case 6:S.Capture(TEXT("04-retired.png"));break;
    case 7:{
        auto& F=*S.Field;Stamp St{S.Edge,1,1};
        auto R=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        auto C=Chunk::create(St,128,std::vector<MaterialId>(128*128),*R);
        if(F.request(St)==a2::Code::Ok){auto W=F.take();if(W){auto Id=W->generation;W.reset();
            S.Check(F.complete({Id,BuildError::None,std::move(C),{}})==a2::Code::Ok&&F.commit(Id,F.read()->tick()+1)==a2::Code::Ok,TEXT("reload"));}}
        S.Check(S.Derive(S.Left),TEXT("derive_reloaded"));
        S.Remember();S.Keys={S.Left,S.Right};S.Check(S.Apply()&&S.Count()==2,TEXT("reload_render"));break;}
    case 8:S.Capture(TEXT("05-reloaded.png"));break;
    case 9:
        S.Remember();S.Preview.Clear();CollectGarbage(RF_NoFlags);
        S.Check(S.ResourcesGone(S.OldResources),TEXT("teardown_texture_mid_component_gc"));
        S.Check(S.Count()==0&&S.Anchor->GetInstanceComponents().Num()==0,TEXT("teardown_components"));
        UE_LOG(LogTemp,Display,TEXT("GP030A3 FINAL %s"),S.Failed?TEXT("FAIL"):TEXT("PASS"));
        FPlatformMisc::RequestExit(false);break;
    default:break;
    }
}
void APWGv3TerrainA3GameMode::EndPlay(const EEndPlayReason::Type Reason)
{
    if(State){if(State->F6)State->F6->Clear();State->Preview.Clear();State.Reset();}
    Super::EndPlay(Reason);
}
