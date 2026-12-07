#pragma once
#include "CoreMinimal.h"
#include "WorldField/Visual/FieldStyle.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/StrongObjectPtr.h"

namespace PWGv3Visual {
namespace V=pwg::field::visual;
// Runtime cosmetic resources only. Existing A-owned hidden terrain batches
// keep all publication/visibility/fence responsibility. This class owns
// exactly three independent non-colliding decorative components.
class FBackdrop final {
    static constexpr int32 Width=512, Height=256, Layers=3;
    TWeakObjectPtr<AActor> Owner;
    TArray<TStrongObjectPtr<UObject>> Objects;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Components;
    FVector InitialView=FVector::ZeroVector;
    double SpanX=0,SpanZ=0,TerrainY=0;
    bool bReady=false;
    static constexpr double Factors[Layers]={.93,.72,.48};
    static constexpr double Depth[Layers]={90.,60.,30.};
    void Position(int32 Index,const FVector& View){
        const auto Delta=View-InitialView;
        const double X=InitialView.X+Delta.X*Factors[Index];
        const double Z=InitialView.Z+Delta.Z*Factors[Index]+(Index==0?0.:.12*SpanZ);
        if(auto* C=Components[Index].Get())C->SetWorldLocation(FVector(X,TerrainY-Depth[Index],Z));
    }
public:
    FBackdrop()=default;
    FBackdrop(const FBackdrop&)=delete;
    FBackdrop& operator=(const FBackdrop&)=delete;
    ~FBackdrop(){Reset();}
    void Reset(){
        check(IsInGameThread());
        for(const auto& Item:Components)if(auto* C=Item.Get()){
            C->SetVisibility(false);C->SetHiddenInGame(true);
            if(auto* A=C->GetOwner())A->RemoveInstanceComponent(C);
            C->DestroyComponent();
        }
        Components.Reset();Objects.Reset();Owner.Reset();bReady=false;
    }
    // Call once after A has admitted the isolated scene/camera. The current
    // PWG side camera looks from +Y, so every backdrop is behind terrain.
    // Use existing masked, unlit TerrainColor material or authored V material.
    // Not valid on a dedicated server, in arbitrary worlds or other view axes.
    bool Init(AActor& A,UStaticMesh& Plane,UMaterialInterface& Material,
              const FVector& CameraLocation,double OrthoWidth,double Aspect,
              uint64_t Seed,double InTerrainY=0.){
        if(!IsInGameThread()||bReady||Components.Num()||!A.GetWorld()||!A.GetRootComponent()||
           CameraLocation.ContainsNaN()||!FMath::IsFinite(OrthoWidth)||!FMath::IsFinite(Aspect)||
           !FMath::IsFinite(InTerrainY)||OrthoWidth<100.||OrthoWidth>20000.||Aspect<.5||Aspect>4.||
           CameraLocation.Y<=InTerrainY||Material.GetBlendMode()!=BLEND_Masked)return false;
        const auto Bounds=Plane.GetBounds();
        if(!Bounds.Origin.IsNearlyZero()||Bounds.BoxExtent.X<=0||Bounds.BoxExtent.Y<=0||Bounds.BoxExtent.Z>1.)return false;
        InitialView=CameraLocation;TerrainY=InTerrainY;SpanX=OrthoWidth*3.;SpanZ=OrthoWidth/Aspect*3.;
        Owner=&A;Objects.Reserve(3*Layers);Components.Reserve(Layers);
        auto Fail=[&](){Reset();return false;};
        for(int32 L=0;L<Layers;++L){
            auto* Texture=UTexture2D::CreateTransient(Width,Height,PF_B8G8R8A8);
            if(!Texture)return Fail();
            Objects.Emplace(Texture);
            auto* Data=Texture->GetPlatformData();
            if(!Data||Data->Mips.Num()!=1)return Fail();
            auto& Bulk=Data->Mips[0].BulkData;
            static_assert(sizeof(pwg::field::a2::Pixel)==4);
            if(Bulk.GetBulkDataSize()!=int64(Width)*Height*4)return Fail();
            auto* Dest=static_cast<pwg::field::a2::Pixel*>(Bulk.Lock(LOCK_READ_WRITE));
            if(!Dest){Bulk.Unlock();return Fail();}
            for(int32 Y=0;Y<Height;++Y)for(int32 X=0;X<Width;++X){
                // Same top-down convention as field texture.
                Dest[Y*Width+X]=V::backdrop(L,(X+.5)/Width,1.-(Y+.5)/Height,Seed);
            }
            Bulk.Unlock();
            Texture->NeverStream=true;Texture->SRGB=true;Texture->Filter=TF_Bilinear;
            Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;Texture->UpdateResource();
            auto* C=NewObject<UStaticMeshComponent>(&A,NAME_None,RF_Transient);
            if(!C)return Fail();
            Objects.Emplace(C);Components.Add(C);A.AddInstanceComponent(C);
            C->SetIsReplicated(false);C->SetupAttachment(A.GetRootComponent());C->SetMobility(EComponentMobility::Movable);
            C->SetStaticMesh(&Plane);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);
            C->SetVisibility(false);C->SetHiddenInGame(true);
            auto* MID=UMaterialInstanceDynamic::Create(&Material,C);
            if(!MID)return Fail();
            Objects.Emplace(MID);MID->SetTextureParameterValue(TEXT("TerrainColor"),Texture);C->SetMaterial(0,MID);
            C->RegisterComponent();
            if(!C->IsRegistered())return Fail();
            C->SetWorldRotation(FRotator(0,0,90));
            C->SetWorldScale3D(FVector(SpanX/(2*Bounds.BoxExtent.X),SpanZ/(2*Bounds.BoxExtent.Y),1.));
            Position(L,CameraLocation);
        }
        for(const auto& Item:Components)if(auto* C=Item.Get()){
            C->SetHiddenInGame(false);C->SetVisibility(true);
        }
        bReady=true;return true;
    }
    // Only presentation pump; never move pawn, camera, physics or terrain.
    // The bounded fixture travels within the 3-view-width coverage. A caller
    // must reinitialize on viewport zoom/domain changes beyond that envelope.
    bool Update(const FVector& CameraLocation){
        if(!IsInGameThread()||!bReady||!Owner.IsValid()||CameraLocation.ContainsNaN()||
           CameraLocation.Y<=TerrainY)return false;
        const auto Delta=CameraLocation-InitialView;
        if(FMath::Abs(Delta.X)>.55*SpanX||FMath::Abs(Delta.Z)>.35*SpanZ)return false;
        for(int32 L=0;L<Layers;++L){
            if(!Components[L].IsValid())return false;
            Position(L,CameraLocation);
        }
        return true;
    }
    void SetVisible(bool bVisible){
        check(IsInGameThread());
        for(const auto& Item:Components)if(auto* C=Item.Get()){
            C->SetHiddenInGame(!bVisible);C->SetVisibility(bVisible);
        }
    }
    bool NonColliding()const{
        if(Components.Num()!=Layers)return false;
        for(const auto& P:Components){
            auto* C=P.Get();
            if(!C||!C->IsRegistered()||C->GetIsReplicated()||
               C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision||C->GetGenerateOverlapEvents()||
               C->CanEverAffectNavigation())return false;
        }
        return true;
    }
    int32 ComponentCount()const{return Components.Num();}
};
} // namespace PWGv3Visual
