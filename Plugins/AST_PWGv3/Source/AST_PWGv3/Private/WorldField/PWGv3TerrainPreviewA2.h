#pragma once
#include "CoreMinimal.h"
#include "WorldField/LifecycleA2.h"
class AActor;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

// Explicit opt-in presentation only. No subsystem, collision, replication or tick.
// Instantiate/clear on game thread in a later isolated F-1 fixture.
// Optional test-only timing of the actual Apply path; never a GPU timestamp.
struct FPWGv3TerrainPreviewA2Metrics { double PacketMs=0,RasterMs=0,TextureComponentMs=0,PublishMs=0; };
class FPWGv3TerrainPreviewA2 final
{
public:
    FPWGv3TerrainPreviewA2() = default;
    FPWGv3TerrainPreviewA2(const FPWGv3TerrainPreviewA2&) = delete;
    FPWGv3TerrainPreviewA2& operator=(const FPWGv3TerrainPreviewA2&) = delete;
    // Material must be unlit masked, sampling TerrainColor texture (RGB and A).
    // Plane must be centered XY, UV 0..1, with +Y at the top texture row.
    bool Apply(AActor& Owner, const pwg::field::a2::Lifecycle& Field,
        const std::vector<pwg::field::Key>& Keys, pwg::field::a1::Origin Origin,
        uint64 Generation, UStaticMesh& Plane, UMaterialInterface& Material,
        double VisualY, int32 MaxChunks, int64 MaxPixels, FString& Reason, FPWGv3TerrainPreviewA2Metrics* Metrics=nullptr);
    // Call on EndPlay; owner also owns registered components.
    void Clear();
    // Coordinator calls after field/origin changes, before drawing the next frame.
    bool IsCurrent(const pwg::field::a2::Lifecycle& Field) const;
    void InvalidateIfStale(const pwg::field::a2::Lifecycle& Field);
    // Bounded weak-only probe; never extends resource lifetime.
    const TArray<TWeakObjectPtr<UObject>>& GetCurrentResources() const { return CurrentResources; }
    const TArray<TWeakObjectPtr<UObject>>& GetRejectedResources() const { return RejectedResources; }
private:
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Components;
    TArray<TWeakObjectPtr<UObject>> CurrentResources,RejectedResources;
    TWeakObjectPtr<AActor> BoundOwner;
    std::weak_ptr<const pwg::field::Snapshot> PublishedRoot;
    std::optional<pwg::field::a1::Origin> PublishedOrigin;
};
