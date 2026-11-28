#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Procedural_World_Generator/PWGGrassTypes.h"
#include "PWGGrassSubsystem.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPrimitiveComponent;
class UStaticMesh;
class UTexture2D;

/** Per-blade lightweight runtime simulation state (no actors, no rigid bodies). */
struct SIRROH_REIMAGINEG_V3_API FPWGGrassBladeSim
{
	FVector WorldPos = FVector::ZeroVector;
	float Height = 44.0f;
	float Flexibility = 1.0f;
	float Phase = 0.0f;
	FVector2D Bend = FVector2D::ZeroVector;
	FVector2D Velocity = FVector2D::ZeroVector;
	bool bActive = false;
};

/**
 * Shared world subsystem for Procedural Interactive Grass:
 * - Builds and caches the procedural tapered 2D ribbon mesh (no textures / 3D foliage models).
 * - Creates/updates material instances with Rain World palettes and pixel quantization.
 * - Runs active-region-only interactive bend & spring recovery for all player pawns (co-op ready)
 *   and nearby simulating physics objects, updating HISM PerInstanceCustomData selectively.
 * - Tracks manual POI exclusion volumes.
 */
UCLASS()
class SIRROH_REIMAGINEG_V3_API UPWGGrassSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 NumCustomDataFloats = 8;

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;
	virtual bool IsTickableInEditor() const override { return false; }

	/** Returns the shared procedurally generated tapered 2D blade ribbon mesh. */
	static UStaticMesh* GetOrCreateBladeMesh();

	/** Extracts a cached 3-stop Rain World grass palette from a biome's grass atlas texture region. */
	static bool ExtractPaletteFromAtlas(
		const TSoftObjectPtr<UTexture2D>& AtlasTexture,
		const FVector4& UVRect,
		const FLinearColor& Tint,
		FPWGGrassPalette& OutPalette);

	/** Creates a MID from M_PWGv2_ProceduralGrass configured with the supplied settings & palette. */
	UMaterialInstanceDynamic* CreateGrassMaterial(
		UObject* Outer,
		const FPWGv2GrassSettings& Settings,
		const FPWGGrassPalette& Palette,
		float WindMultiplier = 1.0f);

	/** Applies live settings and palette parameters to an existing grass MID. */
	static void ApplySettingsToMaterial(
		UMaterialInstanceDynamic* MID,
		const FPWGv2GrassSettings& Settings,
		const FPWGGrassPalette& Palette,
		float WindMultiplier = 1.0f);

	/** Registers an instanced grass batch for active-region interactive simulation. Returns a unique handle. */
	int32 RegisterBatch(
		UHierarchicalInstancedStaticMeshComponent* Component,
		const FBox& WorldBounds,
		TArray<FPWGGrassBladeSim>&& Blades,
		const FPWGv2GrassSettings& Settings);

	/** Unregisters a grass batch cleanly on chunk unload, reload, or EndPlay. */
	void UnregisterBatch(int32 Handle);

	/** Updates simulation tuning parameters for a registered batch. */
	void UpdateBatchSettings(int32 Handle, const FPWGv2GrassSettings& Settings);

	/** Registers a world-space exclusion box (used by manual POI exclusion patches). */
	int32 RegisterExclusionBox(const FBox& WorldBox);

	/** Unregisters a previously registered exclusion box. */
	void UnregisterExclusionBox(int32 Handle);

	/** Returns true if a world-space point lies inside any active POI exclusion box. */
	bool IsExcluded(const FVector& WorldPoint) const;

	/** Utility: populates 8 custom data floats for one blade instance on an HISM. */
	static void PopulateBladeCustomData(
		TArray<float>& OutCustomData,
		float Phase,
		float RestLean,
		float ShadeVar,
		float BladeFlex,
		float BladeHeightCm,
		float DepthShade);

private:
	struct FBatchRecord
	{
		int32 Handle = INDEX_NONE;
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Component;
		FBox WorldBounds = FBox(ForceInit);
		float RecoverySpeed = 4.2f;
		float InteractionRadius = 115.0f;
		float MaxBendStrength = 0.95f;
		float GlobalFlexibility = 1.0f;
		TArray<FPWGGrassBladeSim> Blades;
		TArray<int32> ActiveIndices;
	};

	struct FInteractor
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Speed = 0.0f;
		float Radius = 42.0f;
	};

	UMaterialInterface* GetBaseGrassMaterial();
	void GatherInteractors(float DeltaTime, TArray<FInteractor>& OutInteractors);
	void RefreshPhysicsInteractors(const TArray<FVector>& PlayerPositions);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> CachedBaseMaterial;

	TMap<int32, FBatchRecord> Batches;
	TMap<int32, FBox> ExclusionBoxes;
	int32 NextHandle = 1;

	TMap<TWeakObjectPtr<AActor>, FVector> PrevActorPositions;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> TrackedPhysicsPrimitives;
	float PhysicsScanAccumulator = 0.0f;
};
