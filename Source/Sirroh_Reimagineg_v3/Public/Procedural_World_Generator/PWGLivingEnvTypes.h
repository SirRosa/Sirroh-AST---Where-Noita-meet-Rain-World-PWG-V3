#pragma once

#include "CoreMinimal.h"
#include "PWGLivingEnvTypes.generated.h"

/** Limited Rain World-inspired 3-stop organic/geological palette. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGLivingPalette
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Color")
	FLinearColor BaseColor = FLinearColor(0.04f, 0.045f, 0.04f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Color")
	FLinearColor MidColor = FLinearColor(0.11f, 0.13f, 0.10f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Color")
	FLinearColor AccentColor = FLinearColor(0.22f, 0.25f, 0.18f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Color", meta=(ClampMin="0.0", ClampMax="0.6"))
	float ColorVariation = 0.18f;

	FPWGLivingPalette() = default;
	FPWGLivingPalette(const FLinearColor& InBase, const FLinearColor& InMid, const FLinearColor& InAccent, float InVar = 0.18f)
		: BaseColor(InBase), MidColor(InMid), AccentColor(InAccent), ColorVariation(InVar)
	{}
};

/** Independent per-layer density multipliers for Underground Layers 1-4. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGLivingLayerMultipliers
{
	GENERATED_BODY()

	/** Layer 1: Underground (Podziemia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Distribution", meta=(ClampMin="0.0", ClampMax="4.0"))
	float Underground = 1.0f;

	/** Layer 2: Caves (Jaskinie). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Distribution", meta=(ClampMin="0.0", ClampMax="4.0"))
	float Caves = 0.6f;

	/** Layer 3: Dungeons (Lochy). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Distribution", meta=(ClampMin="0.0", ClampMax="4.0"))
	float Dungeons = 0.2f;

	/** Layer 4: Catacombs (Katakumby). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Distribution", meta=(ClampMin="0.0", ClampMax="4.0"))
	float Catacombs = 0.05f;

	FPWGLivingLayerMultipliers() = default;
	FPWGLivingLayerMultipliers(float InUnderground, float InCaves, float InDungeons, float InCatacombs)
		: Underground(InUnderground), Caves(InCaves), Dungeons(InDungeons), Catacombs(InCatacombs)
	{}

	float GetForLayer(int32 Layer) const
	{
		switch (Layer)
		{
		case 1: return FMath::Max(0.0f, Underground);
		case 2: return FMath::Max(0.0f, Caves);
		case 3: return FMath::Max(0.0f, Dungeons);
		case 4: return FMath::Max(0.0f, Catacombs);
		default: return 0.0f;
		}
	}
};

/** 1. Procedural Hanging Roots configuration. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGRootsSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|General")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Distribution", meta=(ClampMin="0.0", ClampMax="10.0"))
	float Density = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Distribution")
	FPWGLivingLayerMultipliers LayerDensity = FPWGLivingLayerMultipliers(1.0f, 0.55f, 0.18f, 0.04f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Shape")
	FVector2D LengthRangeCm = FVector2D(75.0f, 240.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Shape")
	FVector2D ThicknessRangeCm = FVector2D(6.0f, 22.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Shape", meta=(ClampMin="0", ClampMax="5"))
	int32 MaxBranchesPerRoot = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Interaction", meta=(ClampMin="0.0", ClampMax="3.0"))
	float SwayStrength = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Interaction", meta=(ClampMin="0.1", ClampMax="4.0"))
	float SwaySpeed = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Interaction", meta=(ClampMin="0.1", ClampMax="3.0"))
	float Flexibility = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Interaction", meta=(ClampMin="0.5", ClampMax="15.0"))
	float RecoverySpeed = 3.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Interaction", meta=(ClampMin="30.0", ClampMax="350.0"))
	float InteractionRadiusCm = 110.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Palettes")
	FPWGLivingPalette UndergroundPalette = FPWGLivingPalette(
		FLinearColor(0.036f, 0.028f, 0.022f, 1.0f),
		FLinearColor(0.095f, 0.072f, 0.050f, 1.0f),
		FLinearColor(0.165f, 0.135f, 0.088f, 1.0f), 0.20f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Palettes")
	FPWGLivingPalette CavesPalette = FPWGLivingPalette(
		FLinearColor(0.032f, 0.032f, 0.030f, 1.0f),
		FLinearColor(0.082f, 0.078f, 0.068f, 1.0f),
		FLinearColor(0.140f, 0.132f, 0.108f, 1.0f), 0.18f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Palettes")
	FPWGLivingPalette DungeonsPalette = FPWGLivingPalette(
		FLinearColor(0.028f, 0.026f, 0.022f, 1.0f),
		FLinearColor(0.075f, 0.068f, 0.056f, 1.0f),
		FLinearColor(0.125f, 0.115f, 0.095f, 1.0f), 0.16f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Roots|Palettes")
	FPWGLivingPalette CatacombsPalette = FPWGLivingPalette(
		FLinearColor(0.026f, 0.026f, 0.028f, 1.0f),
		FLinearColor(0.068f, 0.066f, 0.062f, 1.0f),
		FLinearColor(0.118f, 0.112f, 0.100f, 1.0f), 0.15f);

	const FPWGLivingPalette& GetPaletteForLayer(int32 Layer) const
	{
		switch (Layer)
		{
		case 1: return UndergroundPalette;
		case 2: return CavesPalette;
		case 3: return DungeonsPalette;
		case 4: return CatacombsPalette;
		default: return UndergroundPalette;
		}
	}
};

/** 2. Procedural Terrain Erosion & Surface Detail configuration. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGErosionSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|General")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|Distribution", meta=(ClampMin="0.0", ClampMax="10.0"))
	float Density = 2.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|Distribution")
	FPWGLivingLayerMultipliers LayerDensity = FPWGLivingLayerMultipliers(0.85f, 1.0f, 0.45f, 0.55f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|Shape")
	FVector2D WidthRangeCm = FVector2D(45.0f, 165.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|Shape")
	FVector2D HeightRangeCm = FVector2D(20.0f, 75.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|Visuals", meta=(ClampMin="0.0", ClampMax="1.0"))
	float StrataStrength = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|Visuals", meta=(ClampMin="0.0", ClampMax="1.0"))
	float CrackStrength = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|Palettes")
	FPWGLivingPalette UndergroundPalette = FPWGLivingPalette(
		FLinearColor(0.032f, 0.028f, 0.024f, 1.0f),
		FLinearColor(0.088f, 0.078f, 0.066f, 1.0f),
		FLinearColor(0.155f, 0.140f, 0.118f, 1.0f), 0.20f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|Palettes")
	FPWGLivingPalette CavesPalette = FPWGLivingPalette(
		FLinearColor(0.026f, 0.030f, 0.036f, 1.0f),
		FLinearColor(0.072f, 0.084f, 0.096f, 1.0f),
		FLinearColor(0.135f, 0.152f, 0.165f, 1.0f), 0.22f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|Palettes")
	FPWGLivingPalette DungeonsPalette = FPWGLivingPalette(
		FLinearColor(0.028f, 0.028f, 0.026f, 1.0f),
		FLinearColor(0.082f, 0.080f, 0.074f, 1.0f),
		FLinearColor(0.148f, 0.144f, 0.132f, 1.0f), 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Erosion|Palettes")
	FPWGLivingPalette CatacombsPalette = FPWGLivingPalette(
		FLinearColor(0.022f, 0.022f, 0.026f, 1.0f),
		FLinearColor(0.064f, 0.064f, 0.070f, 1.0f),
		FLinearColor(0.120f, 0.118f, 0.125f, 1.0f), 0.16f);

	const FPWGLivingPalette& GetPaletteForLayer(int32 Layer) const
	{
		switch (Layer)
		{
		case 1: return UndergroundPalette;
		case 2: return CavesPalette;
		case 3: return DungeonsPalette;
		case 4: return CatacombsPalette;
		default: return CavesPalette;
		}
	}
};

/** 3. Procedural Moss configuration. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGMossSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|General")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Distribution", meta=(ClampMin="0.0", ClampMax="10.0"))
	float Density = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Distribution")
	FPWGLivingLayerMultipliers LayerDensity = FPWGLivingLayerMultipliers(1.0f, 0.65f, 0.20f, 0.05f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Shape")
	FVector2D PatchWidthRangeCm = FVector2D(45.0f, 150.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Shape")
	FVector2D PatchHeightRangeCm = FVector2D(18.0f, 52.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Distribution")
	bool bAllowFloors = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Distribution")
	bool bAllowWalls = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Distribution")
	bool bAllowCeilings = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Palettes")
	FPWGLivingPalette UndergroundPalette = FPWGLivingPalette(
		FLinearColor(0.020f, 0.048f, 0.032f, 1.0f),
		FLinearColor(0.068f, 0.142f, 0.088f, 1.0f),
		FLinearColor(0.145f, 0.235f, 0.125f, 1.0f), 0.22f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Palettes")
	FPWGLivingPalette CavesPalette = FPWGLivingPalette(
		FLinearColor(0.018f, 0.044f, 0.048f, 1.0f),
		FLinearColor(0.052f, 0.122f, 0.118f, 1.0f),
		FLinearColor(0.112f, 0.205f, 0.185f, 1.0f), 0.20f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Palettes")
	FPWGLivingPalette DungeonsPalette = FPWGLivingPalette(
		FLinearColor(0.022f, 0.034f, 0.024f, 1.0f),
		FLinearColor(0.072f, 0.098f, 0.066f, 1.0f),
		FLinearColor(0.135f, 0.165f, 0.105f, 1.0f), 0.18f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Moss|Palettes")
	FPWGLivingPalette CatacombsPalette = FPWGLivingPalette(
		FLinearColor(0.022f, 0.026f, 0.026f, 1.0f),
		FLinearColor(0.062f, 0.074f, 0.066f, 1.0f),
		FLinearColor(0.115f, 0.125f, 0.105f, 1.0f), 0.16f);

	const FPWGLivingPalette& GetPaletteForLayer(int32 Layer) const
	{
		switch (Layer)
		{
		case 1: return UndergroundPalette;
		case 2: return CavesPalette;
		case 3: return DungeonsPalette;
		case 4: return CatacombsPalette;
		default: return UndergroundPalette;
		}
	}
};

/** 4. Procedural Stalactites & Stalagmites configuration. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGFormationsSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|General")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|Distribution", meta=(ClampMin="0.0", ClampMax="10.0"))
	float Density = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|Distribution")
	FPWGLivingLayerMultipliers LayerDensity = FPWGLivingLayerMultipliers(0.20f, 1.0f, 0.12f, 0.25f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|Shape")
	FVector2D HeightRangeCm = FVector2D(60.0f, 230.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|Shape")
	FVector2D BaseWidthRangeCm = FVector2D(22.0f, 72.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|Shape", meta=(ClampMin="0.0", ClampMax="1.0"))
	float PairedFormationChance = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|Shape", meta=(ClampMin="0.0", ClampMax="0.5"))
	float PartialColumnChance = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|Palettes")
	FPWGLivingPalette UndergroundPalette = FPWGLivingPalette(
		FLinearColor(0.036f, 0.034f, 0.030f, 1.0f),
		FLinearColor(0.095f, 0.090f, 0.080f, 1.0f),
		FLinearColor(0.165f, 0.158f, 0.138f, 1.0f), 0.18f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|Palettes")
	FPWGLivingPalette CavesPalette = FPWGLivingPalette(
		FLinearColor(0.030f, 0.036f, 0.042f, 1.0f),
		FLinearColor(0.085f, 0.098f, 0.110f, 1.0f),
		FLinearColor(0.160f, 0.178f, 0.188f, 1.0f), 0.22f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|Palettes")
	FPWGLivingPalette DungeonsPalette = FPWGLivingPalette(
		FLinearColor(0.032f, 0.032f, 0.030f, 1.0f),
		FLinearColor(0.084f, 0.082f, 0.076f, 1.0f),
		FLinearColor(0.145f, 0.142f, 0.132f, 1.0f), 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Formations|Palettes")
	FPWGLivingPalette CatacombsPalette = FPWGLivingPalette(
		FLinearColor(0.025f, 0.026f, 0.030f, 1.0f),
		FLinearColor(0.072f, 0.074f, 0.082f, 1.0f),
		FLinearColor(0.130f, 0.132f, 0.140f, 1.0f), 0.18f);

	const FPWGLivingPalette& GetPaletteForLayer(int32 Layer) const
	{
		switch (Layer)
		{
		case 1: return UndergroundPalette;
		case 2: return CavesPalette;
		case 3: return DungeonsPalette;
		case 4: return CatacombsPalette;
		default: return CavesPalette;
		}
	}
};

/** 5. Procedural Dripping Water & Puddles configuration. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGWaterDripSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water|General")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water|Distribution", meta=(ClampMin="0.0", ClampMax="6.0"))
	float Density = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water|Distribution")
	FPWGLivingLayerMultipliers LayerDensity = FPWGLivingLayerMultipliers(0.75f, 1.0f, 0.30f, 0.18f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water|Behavior")
	FVector2D DripIntervalSeconds = FVector2D(1.4f, 4.8f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water|Behavior", meta=(ClampMin="200.0", ClampMax="2000.0"))
	float GravityCmPerSecSq = 980.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water|Shape")
	FVector2D PuddleWidthRangeCm = FVector2D(55.0f, 165.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water|Color")
	FLinearColor WaterColor = FLinearColor(0.065f, 0.135f, 0.165f, 0.72f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water|Color")
	FLinearColor HighlightColor = FLinearColor(0.32f, 0.48f, 0.54f, 1.0f);
};

/** 6. Ambient Insects, Fireflies & Spores configuration. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGAmbientLifeSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AmbientLife|General")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AmbientLife|Distribution", meta=(ClampMin="0.0", ClampMax="8.0"))
	float Density = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AmbientLife|Distribution")
	FPWGLivingLayerMultipliers InsectLayerDensity = FPWGLivingLayerMultipliers(1.0f, 0.45f, 0.25f, 0.08f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AmbientLife|Distribution")
	FPWGLivingLayerMultipliers FireflyLayerDensity = FPWGLivingLayerMultipliers(0.75f, 1.0f, 0.15f, 0.06f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AmbientLife|Distribution")
	FPWGLivingLayerMultipliers SporeLayerDensity = FPWGLivingLayerMultipliers(0.65f, 1.0f, 0.40f, 0.55f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AmbientLife|Behavior", meta=(ClampMin="30.0", ClampMax="350.0"))
	float AvoidanceRadiusCm = 145.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AmbientLife|Behavior", meta=(ClampMin="0.2", ClampMax="3.0"))
	float ActivitySpeed = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AmbientLife|Color")
	FLinearColor InsectColor = FLinearColor(0.045f, 0.042f, 0.036f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AmbientLife|Color")
	FLinearColor FireflyColor = FLinearColor(0.55f, 0.85f, 0.45f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AmbientLife|Color")
	FLinearColor SporeColor = FLinearColor(0.35f, 0.55f, 0.52f, 1.0f);
};

/** 7. Procedural Spider Webs configuration. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGSpiderWebSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Webs|General")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Webs|Distribution", meta=(ClampMin="0.0", ClampMax="8.0"))
	float Density = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Webs|Distribution")
	FPWGLivingLayerMultipliers LayerDensity = FPWGLivingLayerMultipliers(0.25f, 0.35f, 1.0f, 0.85f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Webs|Shape")
	FVector2D SizeRangeCm = FVector2D(65.0f, 175.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Webs|Interaction")
	bool bAllowStrandBreakage = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Webs|Interaction", meta=(ClampMin="50.0", ClampMax="900.0"))
	float BreakSpeedThresholdCmPerSec = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Webs|Interaction", meta=(ClampMin="30.0", ClampMax="250.0"))
	float InteractionRadiusCm = 95.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Webs|Color")
	FLinearColor SilkColor = FLinearColor(0.46f, 0.48f, 0.44f, 0.58f);
};

/** 8. Procedural Bioluminescent Fungi configuration. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGFungiSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|General")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Distribution", meta=(ClampMin="0.0", ClampMax="8.0"))
	float Density = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Distribution")
	FPWGLivingLayerMultipliers LayerDensity = FPWGLivingLayerMultipliers(0.30f, 1.0f, 0.45f, 0.55f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Shape")
	FVector2D HeightRangeCm = FVector2D(16.0f, 52.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Shape", meta=(ClampMin="1", ClampMax="8"))
	int32 MaxClusterSize = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Lighting", meta=(ClampMin="0.0", ClampMax="8.0"))
	float EmissiveStrength = 2.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Lighting")
	bool bEnableSharedPointLights = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Lighting", meta=(ClampMin="0", ClampMax="8"))
	int32 MaxSharedPointLights = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Lighting", meta=(ClampMin="50.0", ClampMax="600.0"))
	float SharedLightRadiusCm = 240.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Lighting", meta=(ClampMin="0.0", ClampMax="5000.0"))
	float SharedLightIntensity = 420.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Palettes")
	FPWGLivingPalette UndergroundPalette = FPWGLivingPalette(
		FLinearColor(0.035f, 0.038f, 0.032f, 1.0f),
		FLinearColor(0.095f, 0.125f, 0.088f, 1.0f),
		FLinearColor(0.24f, 0.62f, 0.36f, 1.0f), 0.20f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Palettes")
	FPWGLivingPalette CavesPalette = FPWGLivingPalette(
		FLinearColor(0.025f, 0.036f, 0.044f, 1.0f),
		FLinearColor(0.068f, 0.115f, 0.135f, 1.0f),
		FLinearColor(0.16f, 0.62f, 0.68f, 1.0f), 0.22f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Palettes")
	FPWGLivingPalette DungeonsPalette = FPWGLivingPalette(
		FLinearColor(0.032f, 0.034f, 0.028f, 1.0f),
		FLinearColor(0.088f, 0.098f, 0.072f, 1.0f),
		FLinearColor(0.45f, 0.55f, 0.22f, 1.0f), 0.18f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fungi|Palettes")
	FPWGLivingPalette CatacombsPalette = FPWGLivingPalette(
		FLinearColor(0.026f, 0.028f, 0.034f, 1.0f),
		FLinearColor(0.074f, 0.082f, 0.096f, 1.0f),
		FLinearColor(0.32f, 0.46f, 0.62f, 1.0f), 0.16f);

	const FPWGLivingPalette& GetPaletteForLayer(int32 Layer) const
	{
		switch (Layer)
		{
		case 1: return UndergroundPalette;
		case 2: return CavesPalette;
		case 3: return DungeonsPalette;
		case 4: return CatacombsPalette;
		default: return CavesPalette;
		}
	}
};

/** Master configuration for all 8 Procedural Living Environment systems on APWGv2Generator. */
USTRUCT(BlueprintType)
struct SIRROH_REIMAGINEG_V3_API FPWGv2LivingEnvSettings
{
	GENERATED_BODY()

	/** Master reversible switch for the entire living environment layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|General")
	bool bEnableLivingEnvironment = true;

	/** Consistent Rain World world-space pixel quantization size in cm (0 disables). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Visuals", meta=(ClampMin="0.0", ClampMax="12.0", Units="cm"))
	float PixelSizeCm = 3.0f;

	/** Shared distance culling for underground living environment HISMs (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Performance", meta=(ClampMin="1000", ClampMax="50000", Units="cm"))
	int32 CullDistance = 12000;

	/** Maximum active simulation radius around each player pawn (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|Performance", meta=(ClampMin="400.0", ClampMax="5000.0", Units="cm"))
	float ActiveSimulationRadiusCm = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|1. Hanging Roots")
	FPWGRootsSettings Roots;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|2. Terrain Erosion")
	FPWGErosionSettings Erosion;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|3. Procedural Moss")
	FPWGMossSettings Moss;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|4. Stalactites & Stalagmites")
	FPWGFormationsSettings Formations;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|5. Dripping Water & Puddles")
	FPWGWaterDripSettings WaterDrips;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|6. Ambient Life")
	FPWGAmbientLifeSettings AmbientLife;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|7. Spider Webs")
	FPWGSpiderWebSettings SpiderWebs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="LivingEnv|8. Bioluminescent Fungi")
	FPWGFungiSettings Fungi;
};
