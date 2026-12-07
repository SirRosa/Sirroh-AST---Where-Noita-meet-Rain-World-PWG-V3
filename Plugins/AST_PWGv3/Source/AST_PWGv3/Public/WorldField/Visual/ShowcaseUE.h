#pragma once
#include "CoreMinimal.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "WorldField/Visual/BackdropUE.h"
#include "Integration/GP020GP030J1.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "MeshDescriptionBuilder.h"
#include "StaticMeshAttributes.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "UObject/StrongObjectPtr.h"

namespace PWGv3Visual {
namespace S=pwg::field::visual::showcase;
namespace J=pwg::j1;
inline bool ShowcaseRequested(){
    const auto* C=FCommandLine::Get();
    return FParse::Param(C,TEXT("PWGv3GP031Showcase"));
}
inline bool ShowcaseScope(){
    const auto* C=FCommandLine::Get();
    return ShowcaseRequested()&&FParse::Param(C,TEXT("PWGv3Sandbox"))&&
        FParse::Param(C,TEXT("PWGv3Harness"))&&FParse::Param(C,TEXT("PWGv3J1Terrain"))&&
        FParse::Param(C,TEXT("PWGv3J3TerrainMP"))&&FParse::Param(C,TEXT("PWGv3GP031Style"))&&
        !FParse::Param(C,TEXT("PWGv3J3AttachedPilot"))&&
        !FParse::Param(C,TEXT("PWGv3INTTerrainCatchPilot"))&&
        !FParse::Param(C,TEXT("PWGv3GP031Metrics"))&&
        !FParse::Param(C,TEXT("PWGv3GP031SupportAudit"))&&
        !FString(C).Contains(TEXT("PWGv3GP031F5Root="));
}
// Reuse the v2 ribbon contract: root UV.y=0, tip UV.y=1, 100cm unit
// dimensions and the existing 8 custom instance floats. Thin adaptation of
// PWGGrassSubsystem.cpp / PWGLivingEnvSubsystem.cpp; no dependency on v2
// world generator, physics, subsystem interactor or save ownership.
inline UStaticMesh* MakeRibbon(bool bRoot){
    FMeshDescription Desc;FStaticMeshAttributes Attrs(Desc);Attrs.Register();
    FMeshDescriptionBuilder Builder;Builder.SetMeshDescription(&Desc);Builder.SetNumUVLayers(1);
    const auto Group=Builder.AppendPolygonGroup(TEXT("PWGShowcaseRibbon"));
    const int32 Segs=bRoot?8:6;
    FVertexID L[8],R[8];
    const double Sign=bRoot?-1.:1.;
    for(int32 I=0;I<Segs;++I){
        const double A=double(I)/Segs;
        const double W=bRoot?FMath::Max(6.,50.*FMath::Pow(1.-A,.78)*(1.+.14*FMath::Sin(A*11.5))):
            FMath::Max(12.,50.*FMath::Pow(1.-A,.72));
        const double X=bRoot?9.*FMath::Sin(A*5.2)*A:0.;
        L[I]=Builder.AppendVertex(FVector(X-W,0,Sign*A*100.));
        R[I]=Builder.AppendVertex(FVector(X+W,0,Sign*A*100.));
    }
    const auto Tip=Builder.AppendVertex(FVector(bRoot?6.:0.,0,Sign*100.));
    auto Inst=[&](FVertexID V,FVector2D UV){
        const auto I=Builder.AppendInstance(V);Builder.SetInstanceUV(I,UV);
        Builder.SetInstanceTangentSpace(I,FVector::YAxisVector,FVector::XAxisVector,1.);
        Builder.SetInstanceColor(I,FVector4f(1,1,1,1));return I;
    };
    for(int32 I=0;I<Segs-1;++I){
        const double V0=double(I)/Segs,V1=double(I+1)/Segs;
        if(bRoot){
            Builder.AppendTriangle(Inst(L[I],{0,V0}),Inst(R[I],{1,V0}),Inst(R[I+1],{1,V1}),Group);
            Builder.AppendTriangle(Inst(L[I],{0,V0}),Inst(R[I+1],{1,V1}),Inst(L[I+1],{0,V1}),Group);
        }else{
            Builder.AppendTriangle(Inst(L[I],{0,V0}),Inst(R[I+1],{1,V1}),Inst(R[I],{1,V0}),Group);
            Builder.AppendTriangle(Inst(L[I],{0,V0}),Inst(L[I+1],{0,V1}),Inst(R[I+1],{1,V1}),Group);
        }
    }
    const double V=double(Segs-1)/Segs;
    if(bRoot)Builder.AppendTriangle(Inst(L[Segs-1],{0,V}),Inst(R[Segs-1],{1,V}),Inst(Tip,{.5,1}),Group);
    else Builder.AppendTriangle(Inst(L[Segs-1],{0,V}),Inst(Tip,{.5,1}),Inst(R[Segs-1],{1,V}),Group);
    auto* Mesh=NewObject<UStaticMesh>(GetTransientPackage(),NAME_None,RF_Transient);
    if(!Mesh)return nullptr;
    Mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr,TEXT("PWGShowcaseRibbon")));
    UStaticMesh::FBuildMeshDescriptionsParams Params;Params.bMarkPackageDirty=false;
    Params.bBuildSimpleCollision=false;Params.bFastBuild=true;Params.bAllowCpuAccess=false;
    TArray<const FMeshDescription*> Descriptions;Descriptions.Add(&Desc);
    if(!Mesh->BuildFromMeshDescriptions(Descriptions,Params))return nullptr;
    Mesh->SetPositiveBoundsExtension(FVector(95,45,45));
    Mesh->SetNegativeBoundsExtension(FVector(95,45,45));Mesh->CalculateExtendedBounds();
    return Mesh;
}
class FShowcaseScene final {
    TWeakObjectPtr<AActor> Owner;
    TWeakObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    TArray<TStrongObjectPtr<UObject>> Objects;
    TArray<TWeakObjectPtr<USceneComponent>> Components;
    TArray<TWeakObjectPtr<UNiagaraComponent>> Flames;
    TArray<TWeakObjectPtr<UPointLightComponent>> FireLights;
    TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Grass,Roots,Stones,Fungi;
    TWeakObjectPtr<UStaticMeshComponent> Cave;
    TWeakObjectPtr<UNiagaraSystem> FireSystem;
    FBackdrop Backdrop;
    FTransform OriginalCamera;
    double OriginalWidth=0.;
    bool bOriginalLighting=false,bReady=false,bVisible=false,bFailed=false;
    uint64_t Epoch=0,Tx=0;
    TSharedPtr<FStreamableHandle> Preload;
    double PreloadStarted=0.;
    template<class T> T* NewComponent(AActor& A){
        auto* C=NewObject<T>(&A,NAME_None,RF_Transient);
        if(!C)return nullptr;
        Objects.Emplace(C);Components.Add(C);A.AddInstanceComponent(C);
        C->SetIsReplicated(false);C->SetupAttachment(A.GetRootComponent());
        C->SetMobility(EComponentMobility::Movable);C->SetVisibility(false);C->SetHiddenInGame(true);
        return C;
    }
    static void NoCollision(UPrimitiveComponent& C){
        C.SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C.SetGenerateOverlapEvents(false);C.SetCanEverAffectNavigation(false);C.SetCastShadow(false);
    }
    static bool Register(USceneComponent& C){C.RegisterComponent();return C.IsRegistered();}
    UHierarchicalInstancedStaticMeshComponent* Batch(AActor& A,UStaticMesh* M,UMaterialInterface* Material,bool bRibbon){
        if(!M||!Material)return nullptr;
        auto* C=NewComponent<UHierarchicalInstancedStaticMeshComponent>(A);if(!C)return nullptr;
        C->SetStaticMesh(M);C->SetMaterial(0,Material);NoCollision(*C);
        C->NumCustomDataFloats=bRibbon?8:0;
        return Register(*C)?C:nullptr;
    }
    UMaterialInstanceDynamic* RibbonMaterial(AActor& A,UMaterialInterface* Base,bool bRoot){
        if(!Base)return nullptr;
        auto* M=UMaterialInstanceDynamic::Create(Base,&A);if(!M)return nullptr;Objects.Emplace(M);
        if(bRoot){
            M->SetVectorParameterValue(TEXT("BaseColor_Param"),FLinearColor(.07,.045,.02,1));
            M->SetVectorParameterValue(TEXT("MidColor_Param"),FLinearColor(.17,.11,.05,1));
            M->SetVectorParameterValue(TEXT("AccentColor_Param"),FLinearColor(.27,.19,.09,1));
            M->SetScalarParameterValue(TEXT("SwayStrength"),.65f);M->SetScalarParameterValue(TEXT("SwaySpeed"),1.f);
            M->SetScalarParameterValue(TEXT("GlobalFlexibility"),1.f);
        }else{
            M->SetVectorParameterValue(TEXT("BaseColor_Param"),FLinearColor(.032,.052,.036,1));
            M->SetVectorParameterValue(TEXT("MidColor"),FLinearColor(.105,.165,.095,1));
            M->SetVectorParameterValue(TEXT("TipColor"),FLinearColor(.215,.275,.145,1));
            M->SetScalarParameterValue(TEXT("Curvature"),.45f);M->SetScalarParameterValue(TEXT("WindStrength"),1.f);
            M->SetScalarParameterValue(TEXT("WindSpeed"),1.f);M->SetScalarParameterValue(TEXT("Flexibility"),1.f);
        }
        M->SetScalarParameterValue(TEXT("PixelSizeCm"),3.f);M->SetScalarParameterValue(TEXT("ColorVariation"),.15f);
        return M;
    }
    static void Show(USceneComponent& C,bool b){
        C.SetHiddenInGame(!b);C.SetVisibility(b);
    }
    void SetVisible(bool b){
        for(const auto& P:Components)if(auto* C=P.Get())Show(*C,b);
        for(const auto& P:Flames)if(auto* C=P.Get()){if(b)C->Activate(true);else C->DeactivateImmediate();}
        Backdrop.SetVisible(b);bVisible=b;
    }
    bool DecorSafety()const{
        if(!Backdrop.NonColliding())return false;
        for(const auto& P:Components){
            auto* C=P.Get();
            if(!C||!C->IsRegistered()||C->GetIsReplicated())return false;
            if(auto* Prim=Cast<UPrimitiveComponent>(C)){
                if(Prim->GetCollisionEnabled()!=ECollisionEnabled::NoCollision||
                   Prim->GetGenerateOverlapEvents()||Prim->CanEverAffectNavigation())return false;
            }
        }
        return true;
    }
    void RestoreCamera(){
        if(auto* C=Camera.Get()){
            C->SetActorTransform(OriginalCamera);
            if(auto* Cam=C->GetCameraComponent())Cam->SetOrthoWidth(float(OriginalWidth));
        }
        if(auto* V=Viewport.Get())V->EngineShowFlags.SetLighting(bOriginalLighting);
    }
    // Start async asset preload before the first mechanical receipt. No
    // synchronous LoadObject from the live network/presentation pump.
    bool BeginPreload(){
        if(Preload)return true;
        TArray<FSoftObjectPath> Paths={
            FSoftObjectPath(TEXT("/Engine/BasicShapes/Plane.Plane")),
            FSoftObjectPath(TEXT("/AST_PWGv3/GP030A3/M_TerrainA3.M_TerrainA3")),
            FSoftObjectPath(TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/M_PWGv2_ProceduralGrass.M_PWGv2_ProceduralGrass")),
            FSoftObjectPath(TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/LivingEnv/M_PWGv2_HangingRoot.M_PWGv2_HangingRoot")),
            FSoftObjectPath(TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/M_PWGv2_BackgroundLit.M_PWGv2_BackgroundLit")),
            FSoftObjectPath(TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/Textures/Rock01.Rock01")),
            FSoftObjectPath(TEXT("/Game/ZL_retroCaves/Meshes/decos/m_deco_cave_rockA.m_deco_cave_rockA")),
            FSoftObjectPath(TEXT("/Game/ZL_retroCaves/Meshes/decos/m_deco_cave_mushromBlueA.m_deco_cave_mushromBlueA")),
            FSoftObjectPath(TEXT("/Game/VFX/Fire/Systems/NS_Fire_Master.NS_Fire_Master"))
        };
        PreloadStarted=FPlatformTime::Seconds();
        Preload=UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths);
        return Preload.IsValid();
    }
    bool Init(AActor& A,ACameraActor& Cam,UGameViewportClient& VC,uint64_t Seed){
        const double InitStart=FPlatformTime::Seconds();
        if(!ShowcaseScope()||!Preload||!Preload->HasLoadCompleted()||!A.GetWorld()||!A.GetRootComponent()||
           (A.GetNetMode()!=NM_ListenServer&&A.GetNetMode()!=NM_Client)||
           !Cam.ActorHasTag(TEXT("PWGv3FixtureCamera"))||!Cam.GetCameraComponent())return false;
        Owner=&A;Camera=&Cam;Viewport=&VC;OriginalCamera=Cam.GetActorTransform();
        OriginalWidth=Cam.GetCameraComponent()->OrthoWidth;bOriginalLighting=VC.EngineShowFlags.Lighting;
        auto* Plane=FindObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* Terrain=FindObject<UMaterialInterface>(nullptr,TEXT("/AST_PWGv3/GP030A3/M_TerrainA3.M_TerrainA3"));
        auto* GrassBase=FindObject<UMaterialInterface>(nullptr,TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/M_PWGv2_ProceduralGrass.M_PWGv2_ProceduralGrass"));
        auto* RootBase=FindObject<UMaterialInterface>(nullptr,TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/LivingEnv/M_PWGv2_HangingRoot.M_PWGv2_HangingRoot"));
        auto* CaveBase=FindObject<UMaterialInterface>(nullptr,TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/M_PWGv2_BackgroundLit.M_PWGv2_BackgroundLit"));
        auto* RockTexture=FindObject<UTexture2D>(nullptr,TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/Textures/Rock01.Rock01"));
        auto* StoneMesh=FindObject<UStaticMesh>(nullptr,TEXT("/Game/ZL_retroCaves/Meshes/decos/m_deco_cave_rockA.m_deco_cave_rockA"));
        auto* FungiMesh=FindObject<UStaticMesh>(nullptr,TEXT("/Game/ZL_retroCaves/Meshes/decos/m_deco_cave_mushromBlueA.m_deco_cave_mushromBlueA"));
        auto* Fire=FindObject<UNiagaraSystem>(nullptr,TEXT("/Game/VFX/Fire/Systems/NS_Fire_Master.NS_Fire_Master"));
        if(!Plane||!Terrain||!GrassBase||!RootBase||!CaveBase||!RockTexture||!StoneMesh||!FungiMesh||!Fire||
           !StoneMesh->GetMaterial(0)||!FungiMesh->GetMaterial(0)){
            UE_LOG(LogTemp,Error,TEXT("GP031_SHOWCASE_ASSET_MISSING plane=%d terrain=%d grass=%d root=%d cave=%d rock=%d stone=%d fungi=%d fire=%d"),
                   !!Plane,!!Terrain,!!GrassBase,!!RootBase,!!CaveBase,!!RockTexture,!!StoneMesh,!!FungiMesh,!!Fire);return false;
        }
        FireSystem=Fire;Objects.Emplace(Fire);
        auto* G=MakeRibbon(false);if(!G)return false;Objects.Emplace(G);
        auto* R=MakeRibbon(true);if(!R)return false;Objects.Emplace(R);
        Grass=Batch(A,G,RibbonMaterial(A,GrassBase,false),true);
        Roots=Batch(A,R,RibbonMaterial(A,RootBase,true),true);
        Stones=Batch(A,StoneMesh,StoneMesh->GetMaterial(0),false);
        Fungi=Batch(A,FungiMesh,FungiMesh->GetMaterial(0),false);
        if(!Grass.IsValid()||!Roots.IsValid()||!Stones.IsValid()||!Fungi.IsValid())return false;
        auto* Wall=NewComponent<UStaticMeshComponent>(A);if(!Wall)return false;
        Cave=Wall;Wall->SetStaticMesh(Plane);NoCollision(*Wall);
        auto* MID=UMaterialInstanceDynamic::Create(CaveBase,Wall);if(!MID)return false;Objects.Emplace(MID);
        MID->SetTextureParameterValue(TEXT("Atlas"),RockTexture);
        MID->SetVectorParameterValue(TEXT("UVScale"),FLinearColor(4,2,0,0));
        MID->SetVectorParameterValue(TEXT("UVOffset"),FLinearColor(0,0,0,0));
        MID->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.35,.47,.54,1));
        Wall->SetMaterial(0,MID);if(!Register(*Wall))return false;
        const auto Bounds=Plane->GetBounds();
        if(Bounds.BoxExtent.X<=0||Bounds.BoxExtent.Y<=0)return false;
        Wall->SetWorldRotation(FRotator(0,0,90));
        Wall->SetWorldScale3D(FVector(2900./(2*Bounds.BoxExtent.X),750./(2*Bounds.BoxExtent.Y),1.));
        Wall->SetWorldLocation(FVector(0,-20,-425));
        auto* Fill=NewComponent<UDirectionalLightComponent>(A);if(!Fill)return false;
        Fill->SetCastShadows(false);Fill->SetIntensity(3.0f);
        Fill->SetLightColor(FLinearColor(.73,.83,1.0,1));if(!Register(*Fill))return false;
        Fill->SetWorldRotation(FRotator(-25,-90,0));
        auto* Key=NewComponent<UPointLightComponent>(A);if(!Key)return false;
        Key->SetCastShadows(false);Key->SetIntensity(3500.f);Key->SetAttenuationRadius(1700.f);
        Key->SetLightColor(FLinearColor(1.0,.87,.64,1));if(!Register(*Key))return false;
        Key->SetWorldLocation(FVector(200,350,480));
        // Reserve two reusable cosmetic Niagara/light pairs (not fire gameplay actors).
        for(int32 I=0;I<2;++I){
            auto* FX=NewComponent<UNiagaraComponent>(A);auto* Light=NewComponent<UPointLightComponent>(A);
            if(!FX||!Light)return false;
            FX->SetAsset(Fire);FX->SetAutoActivate(false);NoCollision(*FX);
            if(!Register(*FX))return false;
            FX->SetVariableFloat(TEXT("User.FireIntensity"),.8f);
            FX->SetVariableFloat(TEXT("User.DisturbanceStrength"),0.f);
            FX->SetVariableFloat(TEXT("User.FlamePulse"),1.f);
            Light->SetCastShadows(false);Light->SetIntensity(1100.f);Light->SetAttenuationRadius(420.f);
            Light->SetLightColor(FLinearColor(1.,.32,.08,1.));if(!Register(*Light))return false;
            Flames.Add(FX);FireLights.Add(Light);
        }
        // Three camera-relative plans reuse the previous GP031 field-style
        // parallax and original PWG v2 textured, lit cave wall above.
        if(!Backdrop.Init(A,*Plane,*Terrain,FVector(0,2000,110),3200,16./9.,Seed))return false;
        Backdrop.SetVisible(false);
        if(!DecorSafety())return false;
        bReady=true;
        UE_LOG(LogTemp,Display,TEXT("GP031_SHOWCASE_REUSE assets=8 grass_root_ribbon=V2 cave_lit=V2 niagara=NS_Fire_Master init_gt_ms=%.3f preload_elapsed_ms=%.3f"),
               (FPlatformTime::Seconds()-InitStart)*1000.,(InitStart-PreloadStarted)*1000.);
        return true;
    }
    bool Append(const S::Anchor& A,TArray<FTransform>& Transforms,TArray<float>& CustomData){
        auto* C=(A.kind==S::Kind::Grass?Grass:A.kind==S::Kind::Root?Roots:
                 A.kind==S::Kind::Stone?Stones:Fungi).Get();
        if(!C||!C->GetStaticMesh())return false;
        FVector P(A.x,-5,A.z);
        FVector Scale(A.width/100.,1.,A.height/100.);
        const bool Ribbon=A.kind==S::Kind::Grass||A.kind==S::Kind::Root;
        if(!Ribbon){
            const auto B=C->GetStaticMesh()->GetBounds();
            if(B.BoxExtent.X<=0||B.BoxExtent.Z<=0)return false;
            Scale=FVector(A.width/(2*B.BoxExtent.X),A.width/(2*B.BoxExtent.X),A.height/(2*B.BoxExtent.Z));
            P.X-=B.Origin.X*Scale.X;P.Z-=(B.Origin.Z-B.BoxExtent.Z)*Scale.Z;
        }
        Transforms.Add(FTransform(FRotator::ZeroRotator,P,Scale));
        if(Ribbon){
            const float CD[8]={float(A.salt%628)/100.f,float(int(A.salt%101)-50)/100.f,
                float((A.salt>>8)&255)/255.f,1.f,0.f,0.f,float(A.height),1.f};
            CustomData.Append(CD,8);
        }
        return true;
    }
    bool Rebuild(const J::BoundLease& B){
        const double Start=FPlatformTime::Seconds();
        if(!B||!B->finalRoot||!B->source)return false;
        const auto& R=*B->finalRoot;
        if(R.transaction()!=B->id.content.nextTx||B->id.content.origin.chunk!=pwg::field::Key{0,0})return false;
        auto Plan=S::decorations(R);if(!Plan)return false;
        TArray<FTransform> Transforms[4];TArray<float> CustomData[4];
        int32 FireCount=0;int32 Count[5]{};
        for(const auto& A:*Plan){
            if(!S::validAnchor(R,A))return false;
            ++Count[int32(A.kind)];
            if(A.kind==S::Kind::Fire){
                if(FireCount>=Flames.Num()||!Flames[FireCount].IsValid()||!FireLights[FireCount].IsValid())return false;
                Flames[FireCount]->SetWorldLocation(FVector(A.x,-3,A.z+18));
                FireLights[FireCount]->SetWorldLocation(FVector(A.x,110,A.z+75));++FireCount;
            }else if(!Append(A,Transforms[int32(A.kind)],CustomData[int32(A.kind)]))return false;
        }
        // Batched instance update: no hundreds of per-blade tree rebuilds or
        // per-instance render state dirty calls; navigation remains disabled.
        int32 BatchIndex=0;
        for(auto P:{Grass,Roots,Stones,Fungi}){
            auto* C=P.Get();if(!C)return false;
            C->ClearInstances();
            const auto& T=Transforms[BatchIndex];const auto& CD=CustomData[BatchIndex];
            if(!T.IsEmpty()){
                auto Indices=C->AddInstances(T,true,true,false);
                if(Indices.Num()!=T.Num())return false;
                if(BatchIndex<2){
                    if(CD.Num()!=Indices.Num()*8)return false;
                    for(int32 I=0;I<Indices.Num();++I)
                        if(!C->SetCustomData(Indices[I],TArrayView<const float>(CD.GetData()+I*8,8),false))return false;
                    C->MarkRenderStateDirty();
                }
            }
            ++BatchIndex;
        }
        // Missing fire anchors must remain hidden; there are at most two.
        for(int32 I=0;I<Flames.Num();++I){
            if(auto* F=Flames[I].Get())F->SetComponentTickEnabled(I<FireCount);
        }
        ActiveFireCount=FireCount;
        if(!DecorSafety())return false;
        Epoch=B->id.content.request.fieldEpoch;Tx=B->id.content.nextTx;
        UE_LOG(LogTemp,Display,TEXT("GP031_SHOWCASE_DECOR epoch=%llu tx=%llu grass=%d root=%d stone=%d fungi=%d fire=%d collision=0 rebuild_gt_ms=%.3f"),
               (unsigned long long)Epoch,(unsigned long long)Tx,Count[0],Count[1],Count[2],Count[3],Count[4],(FPlatformTime::Seconds()-Start)*1000.);
        return true;
    }
    int32 ActiveFireCount=0;
    void EnforceFireVisibility(){
        for(int32 I=ActiveFireCount;I<Flames.Num();++I){
            if(auto* C=Flames[I].Get()){Show(*C,false);C->DeactivateImmediate();}
            if(auto* L=FireLights[I].Get())Show(*L,false);
        }
    }
public:
    FShowcaseScene()=default;
    FShowcaseScene(const FShowcaseScene&)=delete;
    FShowcaseScene& operator=(const FShowcaseScene&)=delete;
    ~FShowcaseScene(){Reset();}
    bool StartPreload(){return IsInGameThread()&&ShowcaseScope()&&BeginPreload();}
    bool IsVisible()const{return bVisible;}
    // Prepare hidden assets once, outside the capture submission path. Pending
    // async asset load does not close or alter the existing mechanical gate.
    bool Prepare(AActor& A,ACameraActor& Cam,UGameViewportClient& VC,uint64_t Seed){
        if(!IsInGameThread()||bFailed||!StartPreload())return false;
        if(bReady)return true;
        if(Preload->WasCanceled()||FPlatformTime::Seconds()-PreloadStarted>60.){bFailed=true;return false;}
        if(!Preload->HasLoadCompleted())return true;
        if(!Init(A,Cam,VC,Seed)){Reset();bFailed=true;return false;}
        return true;
    }
    void Suspend(){
        if(!IsInGameThread()||!bReady||!bVisible)return;
        // Exact old diagnostic pixel gate sees the original camera and no
        // decorative backdrop, lighting or components. Never alter its receipt.
        SetVisible(false);RestoreCamera();
    }
    void Reset(){
        check(IsInGameThread());
        if(bReady&&bVisible)Suspend();
        Backdrop.Reset();
        for(const auto& P:Components)if(auto* C=P.Get()){
            if(auto* FX=Cast<UNiagaraComponent>(C))FX->DeactivateImmediate();
            C->SetVisibility(false);C->SetHiddenInGame(true);
            if(auto* A=C->GetOwner())A->RemoveInstanceComponent(C);C->DestroyComponent();
        }
        Components.Reset();Flames.Reset();FireLights.Reset();Objects.Reset();
        if(Preload&&!Preload->HasLoadCompleted())Preload->CancelHandle();
        Preload.Reset();Owner.Reset();Camera.Reset();Viewport.Reset();bReady=false;bVisible=false;
    }
    bool Pump(AActor& A,const J::BoundLease& B,ACameraActor& Cam,UGameViewportClient& VC,APawn& Pawn){
        if(!IsInGameThread()||bFailed||!B||!B->finalRoot||!ShowcaseScope()||Pawn.GetWorld()!=A.GetWorld())return false;
        if(!Prepare(A,Cam,VC,B->finalRoot->config().seed))return false;
        if(!bReady)return true;
        if(Owner.Get()!=&A||Camera.Get()!=&Cam||Viewport.Get()!=&VC){Suspend();bFailed=true;return false;}
        if(Epoch!=B->id.content.request.fieldEpoch||Tx!=B->id.content.nextTx){
            if(bVisible)Suspend();
            if(!Rebuild(B)){Suspend();bFailed=true;return false;}
        }
        if(!bVisible){
            SetVisible(true);EnforceFireVisibility();
        }
        // Camera follows the real pawn in X/Z only. Keep both surface and cave
        // in frame; the old diagnostic camera is restored on every closed gate.
        const auto Pos=Pawn.GetActorLocation();
        const FVector View(FMath::Clamp(Pos.X*.20,-260.,260.),2000.,FMath::Clamp(110.+Pos.Z*.10,-30.,210.));
        Cam.SetActorLocationAndRotation(View,FRotator(0,-90,0));
        Cam.GetCameraComponent()->SetOrthoWidth(3200.f);
        VC.EngineShowFlags.SetLighting(true);
        if(!Backdrop.Update(View)){Suspend();bFailed=true;return false;}
        if(auto* Wall=Cave.Get())Wall->SetWorldLocation(FVector(View.X*.35,-20,-425+(View.Z-110)*.15));
        const double Now=FPlatformTime::Seconds();
        for(int32 I=0;I<ActiveFireCount;++I)if(auto* L=FireLights[I].Get())
            L->SetIntensity(float(1100.+150.*FMath::Sin(Now*6.+I*1.7)+70.*FMath::Sin(Now*13.)));
        return true;
    }
};
} // namespace PWGv3Visual
