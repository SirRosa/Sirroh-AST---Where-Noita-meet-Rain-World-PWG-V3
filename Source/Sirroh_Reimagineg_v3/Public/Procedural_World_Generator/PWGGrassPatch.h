#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Procedural_World_Generator/PWGGrassTypes.h"
#include "PWGGrassPatch.generated.h"

class UBoxComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Placeable actor for manual POI grass placement or exclusion.
 * - Mode::Add generates deterministic, floor-snapped procedural interactive grass inside BoundsVolume.
 * - Mode::Exclude suppresses automatic PWG grass inside BoundsVolume (gameplay-critical locations).
 * Works cleanly inside streamed POI levels (APOIShaft) with automatic BeginPlay/EndPlay lifecycle.
 */
UCLASS(Blueprintable)
class SIRROH_REIMAGINEG_V3_API APWGGrassPatch : public AActor
{
	GENERATED_BODY()

public:
	APWGGrassPatch();

	/** Placement bounds (green = Add grass, red = Exclude automatic PWG grass). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="PWG v2|Grass")
	TObjectPtr<UBoxComponent> BoundsVolume;

	/** Add grass inside this volume, or Exclude automatic PWG grass here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="PWG v2|Grass")
	EPWGGrassPatchMode Mode = EPWGGrassPatchMode::Add;

	/** Deterministic seed for this manual patch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="PWG v2|Grass")
	int32 Seed = 1337;

	/** Combines Seed with actor world position so duplicated patches remain distinct yet deterministic. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="PWG v2|Grass")
	bool bSaltSeedWithLocation = true;

	/** Traces downward onto WorldStatic surfaces so blades never float in authored POIs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="PWG v2|Grass")
	bool bSnapToSurface = true;

	/** Depth layer palette preset (0=Surface, 1=Underground, 2=Caves, 3=Dungeons, 4=Catacombs). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="PWG v2|Grass", meta=(ClampMin="0", ClampMax="4"))
	int32 LayerPaletteIndex = 1;

	/** Full grass configuration for this POI patch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="PWG v2|Grass")
	FPWGv2GrassSettings Settings;

	/** Optional POI-specific density, palette, or dimension override. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="PWG v2|Grass")
	FPWGGrassBiomeOverride POIOverride;

	/** Rebuilds instanced grass blades deterministically inside BoundsVolume. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category="PWG v2|Grass")
	void RebuildGrass();

	/** Clears generated grass instances and unregisters simulation handles. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category="PWG v2|Grass")
	void ClearGrass();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> GrassInstances;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GrassMaterial;

	int32 SimulationHandle = INDEX_NONE;
	int32 ExclusionHandle = INDEX_NONE;
};
