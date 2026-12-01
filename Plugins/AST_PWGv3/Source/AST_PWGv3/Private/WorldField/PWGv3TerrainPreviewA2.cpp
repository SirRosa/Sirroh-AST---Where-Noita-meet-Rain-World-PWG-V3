#include "WorldField/PWGv3TerrainPreviewA2.h"
#include "WorldField/RasterA2.h"
#include "HAL/PlatformTime.h"
#include "WorldField/PWGv3TerrainA3GameMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

using namespace pwg::field;

void FPWGv3TerrainPreviewA2::Clear()
{
    if (!IsInGameThread()) return;
    for (const auto& Item : Components)
        if (auto* C = Item.Get()) { if (auto* A=C->GetOwner()) A->RemoveInstanceComponent(C); C->DestroyComponent(); }
    Components.Reset();
    CurrentResources.Reset();
    RejectedResources.Reset();
    BoundOwner.Reset();
    PublishedRoot.reset();
    PublishedOrigin.reset();
}

bool FPWGv3TerrainPreviewA2::IsCurrent(const a2::Lifecycle& Field) const
{
    if (!IsInGameThread() || !BoundOwner.IsValid() || Components.IsEmpty() ||
        !PublishedOrigin || !(*PublishedOrigin==Field.currentOrigin()) ||
        PublishedRoot.lock()!=Field.read()) return false;
    for (const auto& Item : Components)
        if (!Item.IsValid()) return false;
    return true;
}

void FPWGv3TerrainPreviewA2::InvalidateIfStale(const a2::Lifecycle& Field)
{
    if (IsInGameThread() && !IsCurrent(Field)) Clear();
}

bool FPWGv3TerrainPreviewA2::Apply(AActor& Owner, const a2::Lifecycle& Field,
    const std::vector<Key>& Keys, a1::Origin Origin, uint64 Generation,
    UStaticMesh& Plane, UMaterialInterface& Material, double VisualY,
    int32 MaxChunks, int64 MaxPixels, FString& Reason, FPWGv3TerrainPreviewA2Metrics* Metrics)
{
    if(Metrics)*Metrics={};
    if (!IsInGameThread()) { Reason=TEXT("game_thread_required"); return false; }
    if (!APWGv3TerrainA3GameMode::IsIsolatedPreview(Owner.GetWorld(),Reason)) return false;
    if (BoundOwner.IsValid() && BoundOwner.Get()!=&Owner) { Reason=TEXT("owner_mismatch"); return false; }
    InvalidateIfStale(Field);
    if (!(Field.currentOrigin()==Origin)) { Reason=TEXT("stale_origin"); return false; }
    if (!Owner.GetRootComponent() || MaxChunks<=0 || MaxChunks>64 || MaxPixels<=0 ||
        MaxPixels>64LL*512*512 || Keys.empty() || Keys.size()>size_t(MaxChunks) ||
        !FMath::IsFinite(VisualY) || Material.GetBlendMode()!=BLEND_Masked)
    { Reason=TEXT("invalid_presentation_budget_or_material"); return false; }
    if (!Owner.GetRootComponent()->GetComponentQuat().IsIdentity() ||
        !Owner.GetRootComponent()->GetComponentScale().Equals(FVector::OneVector))
    { Reason=TEXT("expected_unrotated_unscaled_origin_anchor"); return false; }
    const auto MeshBounds=Plane.GetBounds();
    if (!MeshBounds.Origin.IsNearlyZero() || MeshBounds.BoxExtent.X<=0 ||
        MeshBounds.BoxExtent.Y<=0 || MeshBounds.BoxExtent.Z>1.0)
    { Reason=TEXT("expected_centered_xy_plane"); return false; }
    const auto Root=Field.read(); // one current committed root for the whole batch
    const auto& Config=Root->config();
    const double CellCm=double(Config.cellCmNumerator)/double(Config.cellCmDenominator);
    const double Span=double(Config.side)*CellCm;
    const size_t PerChunk=size_t(Config.side)*Config.side;
    if (Keys.size()>size_t(MaxPixels)/PerChunk)
    { Reason=TEXT("pixel_budget"); return false; }
    // Palette prototype: muted rock and ochre material, transparent air.
    const std::vector<a2::Tint> Colors{{7,{48,58,66,255}},{42,{43,91,137,255}}};
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Staged;
    TArray<TWeakObjectPtr<UObject>> StagedResources;
    RejectedResources.Reset();
    auto Reject=[&](const TCHAR* Why)
    {
        for (const auto& Item : Staged)
            if (auto* C=Item.Get()) C->DestroyComponent();
        RejectedResources=MoveTemp(StagedResources);
        Reason=Why;
        return false;
    };
    std::set<Key> Seen;
    for (const auto& KeyValue : Keys)
    {
        if (!Seen.insert(KeyValue).second) return Reject(TEXT("duplicate_chunk"));
        const double PacketStart=Metrics?FPlatformTime::Seconds():0;
        auto Packet=a1::render(Root,KeyValue,Origin,Generation,PerChunk,65536);
        if (!Packet.value || !Packet.value->version.matches(Root,Generation,Origin))
            return Reject(TEXT("unready_or_stale_packet"));
        if(Metrics)Metrics->PacketMs+=(FPlatformTime::Seconds()-PacketStart)*1000;
        const double RasterStart=Metrics?FPlatformTime::Seconds():0;
        auto Pixels=a2::raster(*Packet.value,Colors,PerChunk);
        if (!Pixels.value) return Reject(TEXT("unknown_palette_id"));
        if(Metrics)Metrics->RasterMs+=(FPlatformTime::Seconds()-RasterStart)*1000;
        const double TextureStart=Metrics?FPlatformTime::Seconds():0;
        static_assert(sizeof(a2::Pixel)==4,"BGRA8 texture layout");
        UTexture2D* Texture=UTexture2D::CreateTransient(Config.side,Config.side,PF_B8G8R8A8);
        if (!Texture || !Texture->GetPlatformData() || Texture->GetPlatformData()->Mips.Num()!=1)
            return Reject(TEXT("texture_allocation"));
        StagedResources.Add(Texture);
        auto& Bulk=Texture->GetPlatformData()->Mips[0].BulkData;
        const int64 Bytes=int64(PerChunk*sizeof(a2::Pixel));
        if (Bulk.GetBulkDataSize()!=Bytes) return Reject(TEXT("texture_size"));
        void* Dest=Bulk.Lock(LOCK_READ_WRITE);
        if (!Dest) { Bulk.Unlock(); return Reject(TEXT("texture_lock")); }
        FMemory::Memcpy(Dest,Pixels.value->data(),SIZE_T(Bytes));
        Bulk.Unlock();
        Texture->NeverStream=true;
        Texture->SRGB=true;
        Texture->Filter=TF_Nearest;
        Texture->AddressX=TA_Clamp;
        Texture->AddressY=TA_Clamp;
        Texture->UpdateResource();
        auto* C=NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
        if (!C) return Reject(TEXT("component_allocation"));
        Owner.AddInstanceComponent(C);
        Staged.Add(C);
        StagedResources.Add(C);
        C->SetupAttachment(Owner.GetRootComponent());
        C->SetMobility(EComponentMobility::Movable);
        C->SetStaticMesh(&Plane);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetCanEverAffectNavigation(false);
        C->SetCastShadow(false);
        C->SetVisibility(false);
        C->SetHiddenInGame(true);
        const auto& P=*Packet.value;
        C->SetRelativeLocation(FVector(double(P.localX)*CellCm+Span/2,VisualY,
                                       double(P.localZ)*CellCm+Span/2));
        C->SetRelativeRotation(FRotator(0,0,90));
        C->SetRelativeScale3D(FVector(Span/(2*MeshBounds.BoxExtent.X),
                                     Span/(2*MeshBounds.BoxExtent.Y),1));
        auto* MID=UMaterialInstanceDynamic::Create(&Material,C);
        if (!MID) return Reject(TEXT("material_allocation"));
        StagedResources.Add(MID);
        MID->SetTextureParameterValue(TEXT("TerrainColor"),Texture);
        C->SetMaterial(0,MID);
        C->RegisterComponent();
        if (!C->IsRegistered()) return Reject(TEXT("registration_failed"));
        if(Metrics)Metrics->TextureComponentMs+=(FPlatformTime::Seconds()-TextureStart)*1000;
    }
    // Only the owner thread calls this; old presentation remains until all staging succeeds.
    // GPU upload/render-thread visibility and external gameplay atomicity are not proven here.
    if (Field.read()!=Root || !(Field.currentOrigin()==Origin)) return Reject(TEXT("root_changed"));
    const double PublishStart=Metrics?FPlatformTime::Seconds():0;
    Clear();
    Components=MoveTemp(Staged);
    CurrentResources=MoveTemp(StagedResources);
    BoundOwner=&Owner;
    PublishedRoot=Root;
    PublishedOrigin=Origin;
    for (const auto& Item : Components)
        if (auto* C=Item.Get()) { C->SetHiddenInGame(false); C->SetVisibility(true); }
    if(Metrics)Metrics->PublishMs=(FPlatformTime::Seconds()-PublishStart)*1000;
    Reason=TEXT("presentation_submitted_not_render_verified");
    return true;
}
