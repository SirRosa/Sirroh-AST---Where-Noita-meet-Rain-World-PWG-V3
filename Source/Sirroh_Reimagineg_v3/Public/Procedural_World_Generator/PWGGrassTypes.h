#pragma once

#include "CoreMinimal.h"
#include "PWGGrassTypes.generated.h"

/** Mode for manual POI grass placement / exclusion volumes. */
UENUM(BlueprintType)
enum class EPWGGrassPatchMode : uint8
{
	/** Generates deterministic procedural interactive grass on suitable surfaces inside bounds. */
	Add,
	/** Suppresses automatic PWG procedural grass inside bounds (gameplay-critical areas, thresholds, traps). */
	Exclude
};

/** Limited Rain World-inspired 3-stop palette for procedural grass blades. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGGrassPalette
{
	GENERATED_BODY()

	/** Root/shadow tone at the base of each blade. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Color")
	FLinearColor BaseColor = FLinearColor(0.032f, 0.052f, 0.036f, 1.0f);

	/** Mid-blade primary foliage tone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Color")
	FLinearColor MidColor = FLinearColor(0.105f, 0.165f, 0.095f, 1.0f);

	/** Tip highlight tone (muted organic accent). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Color")
	FLinearColor TipColor = FLinearColor(0.215f, 0.275f, 0.145f, 1.0f);

	/** Per-blade shade jitter within the limited palette (0 = uniform, 0.35 = organic cluster contrast). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Color", meta=(ClampMin="0.0", ClampMax="0.6"))
	float ColorVariation = 0.18f;

	FPWGGrassPalette() = default;
	FPWGGrassPalette(const FLinearColor& InBase, const FLinearColor& InMid, const FLinearColor& InTip, float InVar = 0.18f)
		: BaseColor(InBase), MidColor(InMid), TipColor(InTip), ColorVariation(InVar)
	{}
};

/** Relative density multipliers decreasing with depth across existing PWG layers. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGGrassLayerMultipliers
{
	GENERATED_BODY()

	/** Layer 0: Surface. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution", meta=(ClampMin="0.0", ClampMax="4.0"))
	float Surface = 1.0f;

	/** Layer 1: Underground (Podziemia) - abundant (100%). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution", meta=(ClampMin="0.0", ClampMax="4.0"))
	float Underground = 1.0f;

	/** Layer 2: Caves (Jaskinie) - moderate (50%). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution", meta=(ClampMin="0.0", ClampMax="4.0"))
	float Caves = 0.50f;

	/** Layer 3: Dungeons (Lochy) - sparse (15%). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution", meta=(ClampMin="0.0", ClampMax="4.0"))
	float Dungeons = 0.15f;

	/** Layer 4: Catacombs (Katakumby) - extremely sparse (3%). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution", meta=(ClampMin="0.0", ClampMax="4.0"))
	float Catacombs = 0.03f;

	float GetForLayer(int32 Layer) const
	{
		switch (Layer)
		{
		case 0: return FMath::Max(0.0f, Surface);
		case 1: return FMath::Max(0.0f, Underground);
		case 2: return FMath::Max(0.0f, Caves);
		case 3: return FMath::Max(0.0f, Dungeons);
		case 4: return FMath::Max(0.0f, Catacombs);
		default: return 0.0f;
		}
	}
};

/** Optional per-biome or per-layer override for procedural grass. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGGrassBiomeOverride
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Override")
	bool bOverrideDensity = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Override", meta=(ClampMin="0.0", ClampMax="4.0", EditCondition="bOverrideDensity"))
	float DensityMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Override")
	bool bOverridePalette = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Override", meta=(EditCondition="bOverridePalette"))
	FPWGGrassPalette Palette;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Override")
	bool bOverrideDimensions = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Override", meta=(ClampMin="0.2", ClampMax="3.0", EditCondition="bOverrideDimensions"))
	float HeightScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Override", meta=(ClampMin="0.2", ClampMax="3.0", EditCondition="bOverrideDimensions"))
	float WidthScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Override", meta=(ClampMin="0.0", ClampMax="3.0", EditCondition="bOverrideDimensions"))
	float CurvatureScale = 1.0f;
};

/** Complete configuration for the Procedural Interactive Grass System. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGv2GrassSettings
{
	GENERATED_BODY()

	/** Master switch for reversible integration. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|General")
	bool bEnableProceduralGrass = true;

	/** When true, surface Layer 0 uses procedural interactive grass instead of legacy static sprite cards. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|General")
	bool bReplaceSurfaceSpriteGrass = true;

	/** Base cluster density per square metre (scaled by region/biome and layer depth multipliers). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution", meta=(ClampMin="0.0", ClampMax="30.0"))
	float Density = 4.5f;

	/** Minimum tapered blades per organic tuft cluster. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution", meta=(ClampMin="1", ClampMax="12"))
	int32 MinBladesPerCluster = 3;

	/** Maximum tapered blades per organic tuft cluster. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution", meta=(ClampMin="1", ClampMax="16"))
	int32 MaxBladesPerCluster = 6;

	/** Spread radius of blades inside one irregular cluster (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution", meta=(ClampMin="2.0", ClampMax="80.0", Units="cm"))
	float ClusterRadiusCm = 18.0f;

	/** Depth-scaled relative density multipliers for Surface and Underground Layers 1-4. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution")
	FPWGGrassLayerMultipliers LayerDensity;

	/** Maximum terrain slope (|dZ/dX|) allowed for grass placement. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Distribution", meta=(ClampMin="0.05", ClampMax="1.5"))
	float MaxSurfaceSlope = 0.55f;

	/** Blade height range in cm (X = min, Y = max). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Shape")
	FVector2D HeightRange = FVector2D(26.0f, 64.0f);

	/** Blade base width range in cm (X = min, Y = max). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Shape")
	FVector2D WidthRange = FVector2D(3.8f, 7.8f);

	/** Rest arch curvature strength along the blade length. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Shape", meta=(ClampMin="0.0", ClampMax="2.0"))
	float Curvature = 0.45f;

	/** World-space pixel quantization size in cm (0 disables quantization). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Visuals", meta=(ClampMin="0.0", ClampMax="16.0", Units="cm"))
	float PixelSizeCm = 3.0f;

	/** Blade bend responsiveness to players, physics objects, and wind. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Interaction", meta=(ClampMin="0.05", ClampMax="3.0"))
	float Flexibility = 1.0f;

	/** Wind sway strength multiplier (combined with region WindStrength). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Interaction", meta=(ClampMin="0.0", ClampMax="4.0"))
	float WindStrength = 1.0f;

	/** Wind oscillation frequency multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Interaction", meta=(ClampMin="0.1", ClampMax="5.0"))
	float WindSpeed = 1.35f;

	/** How quickly bent blades recover their rest shape (higher = snappier spring return). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Interaction", meta=(ClampMin="0.5", ClampMax="20.0"))
	float RecoverySpeed = 4.2f;

	/** Influence radius around players and moving physical objects (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Interaction", meta=(ClampMin="20.0", ClampMax="400.0", Units="cm"))
	float InteractionRadiusCm = 115.0f;

	/** Maximum dynamic bend deflection ratio relative to blade height. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Interaction", meta=(ClampMin="0.1", ClampMax="1.8"))
	float MaxBendStrength = 0.95f;

	/** Distance culling for instanced grass batches (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Performance", meta=(ClampMin="1000", ClampMax="50000", Units="cm"))
	int32 CullDistance = 12000;

	/** Layer 0 (Surface): earthy Rain World olive/ochre meadow palette. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Palettes")
	FPWGGrassPalette SurfacePalette = FPWGGrassPalette(
		FLinearColor(0.030f, 0.055f, 0.032f, 1.0f),
		FLinearColor(0.110f, 0.175f, 0.088f, 1.0f),
		FLinearColor(0.245f, 0.295f, 0.135f, 1.0f),
		0.20f);

	/** Layer 1 (Underground / Podziemia): damp moss-teal Rain World palette. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Palettes")
	FPWGGrassPalette UndergroundPalette = FPWGGrassPalette(
		FLinearColor(0.022f, 0.048f, 0.042f, 1.0f),
		FLinearColor(0.075f, 0.148f, 0.112f, 1.0f),
		FLinearColor(0.165f, 0.245f, 0.160f, 1.0f),
		0.18f);

	/** Layer 2 (Caves / Jaskinie): cool slate-cyan fungal-grass palette. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Palettes")
	FPWGGrassPalette CavesPalette = FPWGGrassPalette(
		FLinearColor(0.018f, 0.036f, 0.046f, 1.0f),
		FLinearColor(0.056f, 0.112f, 0.128f, 1.0f),
		FLinearColor(0.130f, 0.215f, 0.205f, 1.0f),
		0.18f);

	/** Layer 3 (Dungeons / Lochy): muted desaturated lichen-olive palette. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Palettes")
	FPWGGrassPalette DungeonsPalette = FPWGGrassPalette(
		FLinearColor(0.024f, 0.030f, 0.024f, 1.0f),
		FLinearColor(0.082f, 0.098f, 0.070f, 1.0f),
		FLinearColor(0.170f, 0.185f, 0.115f, 1.0f),
		0.16f);

	/** Layer 4 (Catacombs / Katakumby): pale withered bone-moss palette. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grass|Palettes")
	FPWGGrassPalette CatacombsPalette = FPWGGrassPalette(
		FLinearColor(0.022f, 0.024f, 0.026f, 1.0f),
		FLinearColor(0.078f, 0.084f, 0.074f, 1.0f),
		FLinearColor(0.165f, 0.162f, 0.125f, 1.0f),
		0.15f);

	const FPWGGrassPalette& GetPaletteForLayer(int32 Layer) const
	{
		switch (Layer)
		{
		case 0: return SurfacePalette;
		case 1: return UndergroundPalette;
		case 2: return CavesPalette;
		case 3: return DungeonsPalette;
		case 4: return CatacombsPalette;
		default: return UndergroundPalette;
		}
	}
};
