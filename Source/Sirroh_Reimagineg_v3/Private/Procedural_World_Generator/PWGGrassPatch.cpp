#include "Procedural_World_Generator/PWGGrassPatch.h"
#include "Procedural_World_Generator/PWGGrassSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

APWGGrassPatch::APWGGrassPatch()
{
	PrimaryActorTick.bCanEverTick = false;

	BoundsVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("BoundsVolume"));
	BoundsVolume->SetBoxExtent(FVector(200.0f, 80.0f, 120.0f));
	BoundsVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoundsVolume->SetCanEverAffectNavigation(false);
	BoundsVolume->SetHiddenInGame(true);
	BoundsVolume->ShapeColor = FColor(72, 185, 96, 255);
	SetRootComponent(BoundsVolume);
}

void APWGGrassPatch::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (BoundsVolume)
	{
		BoundsVolume->ShapeColor = (Mode == EPWGGrassPatchMode::Exclude)
			? FColor(220, 64, 64, 255)
			: FColor(72, 185, 96, 255);
	}
}

void APWGGrassPatch::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	UPWGGrassSubsystem* Subsystem = World ? World->GetSubsystem<UPWGGrassSubsystem>() : nullptr;

	if (Mode == EPWGGrassPatchMode::Exclude)
	{
		if (Subsystem && BoundsVolume)
		{
			ExclusionHandle = Subsystem->RegisterExclusionBox(BoundsVolume->Bounds.GetBox());
		}
		return;
	}

	if (Settings.bEnableProceduralGrass)
	{
		RebuildGrass();
	}
}

void APWGGrassPatch::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearGrass();
	Super::EndPlay(Reason);
}

void APWGGrassPatch::ClearGrass()
{
	if (UWorld* World = GetWorld())
	{
		if (UPWGGrassSubsystem* Subsystem = World->GetSubsystem<UPWGGrassSubsystem>())
		{
			if (SimulationHandle != INDEX_NONE)
			{
				Subsystem->UnregisterBatch(SimulationHandle);
				SimulationHandle = INDEX_NONE;
			}
			if (ExclusionHandle != INDEX_NONE)
			{
				Subsystem->UnregisterExclusionBox(ExclusionHandle);
				ExclusionHandle = INDEX_NONE;
			}
		}
	}

	if (IsValid(GrassInstances))
	{
		GrassInstances->DestroyComponent();
		GrassInstances = nullptr;
	}
	GrassMaterial = nullptr;
}

void APWGGrassPatch::RebuildGrass()
{
	ClearGrass();

	UWorld* World = GetWorld();
	if (!World || !BoundsVolume || Mode != EPWGGrassPatchMode::Add || !Settings.bEnableProceduralGrass)
	{
		return;
	}

	UPWGGrassSubsystem* Subsystem = World->GetSubsystem<UPWGGrassSubsystem>();
	UStaticMesh* BladeMesh = UPWGGrassSubsystem::GetOrCreateBladeMesh();
	if (!Subsystem || !BladeMesh)
	{
		return;
	}

	const FVector Extent = BoundsVolume->GetScaledBoxExtent();
	const FTransform ActorXform = GetActorTransform();
	const float AreaSqM = FMath::Max(0.01f, (Extent.X * 2.0f / 100.0f) * (Extent.Y * 2.0f / 100.0f));

	const float DensityMult = POIOverride.bOverrideDensity
		? POIOverride.DensityMultiplier
		: Settings.LayerDensity.GetForLayer(LayerPaletteIndex);
	const float EffectiveDensity = FMath::Clamp(Settings.Density * DensityMult, 0.0f, 40.0f);
	const int32 ClusterCount = FMath::Clamp(FMath::RoundToInt(AreaSqM * EffectiveDensity), 0, 2048);
	if (ClusterCount <= 0)
	{
		return;
	}

	int32 FinalSeed = Seed;
	if (bSaltSeedWithLocation)
	{
		const FVector Loc = GetActorLocation();
		FinalSeed = static_cast<int32>(HashCombineFast(
			HashCombineFast(static_cast<uint32>(Seed), static_cast<uint32>(FMath::RoundToInt(Loc.X))),
			static_cast<uint32>(FMath::RoundToInt(Loc.Z))));
	}
	FRandomStream Random(FinalSeed);

	const FPWGGrassPalette& Palette = POIOverride.bOverridePalette
		? POIOverride.Palette
		: Settings.GetPaletteForLayer(LayerPaletteIndex);

	const float HeightScale = POIOverride.bOverrideDimensions ? POIOverride.HeightScale : 1.0f;
	const float WidthScale = POIOverride.bOverrideDimensions ? POIOverride.WidthScale : 1.0f;
	FPWGv2GrassSettings EffectiveSettings = Settings;
	if (POIOverride.bOverrideDimensions)
	{
		EffectiveSettings.Curvature *= POIOverride.CurvatureScale;
	}

	const int32 MinBlades = FMath::Clamp(EffectiveSettings.MinBladesPerCluster, 1, 12);
	const int32 MaxBlades = FMath::Clamp(EffectiveSettings.MaxBladesPerCluster, MinBlades, 16);
	const float MinH = FMath::Max(8.0f, EffectiveSettings.HeightRange.GetMin()) * HeightScale;
	const float MaxH = FMath::Max(MinH, EffectiveSettings.HeightRange.GetMax()) * HeightScale;
	const float MinW = FMath::Max(1.0f, EffectiveSettings.WidthRange.GetMin()) * WidthScale;
	const float MaxW = FMath::Max(MinW, EffectiveSettings.WidthRange.GetMax()) * WidthScale;
	const float MinNormalZ = 1.0f / FMath::Sqrt(1.0f + EffectiveSettings.MaxSurfaceSlope * EffectiveSettings.MaxSurfaceSlope);

	TArray<FTransform> LocalTransforms;
	TArray<float> CustomData;
	TArray<FPWGGrassBladeSim> SimBlades;
	FBox WorldBounds(ForceInit);

	const int32 EstBlades = ClusterCount * ((MinBlades + MaxBlades) / 2);
	LocalTransforms.Reserve(EstBlades);
	CustomData.Reserve(EstBlades * UPWGGrassSubsystem::NumCustomDataFloats);
	SimBlades.Reserve(EstBlades);

	FCollisionObjectQueryParams StaticObjParams(ECC_WorldStatic);
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(PWGGrassPatchSnap), false, this);

	for (int32 C = 0; C < ClusterCount; ++C)
	{
		const float CX = Random.FRandRange(-Extent.X, Extent.X);
		const float CY = Random.FRandRange(-Extent.Y, Extent.Y);
		const int32 BladeCount = Random.RandRange(MinBlades, MaxBlades);
		const float ClusterBiasLean = Random.FRandRange(-0.55f, 0.55f);
		const float ClusterShade = Random.FRandRange(-0.6f, 0.6f);

		for (int32 B = 0; B < BladeCount; ++B)
		{
			const float Angle = Random.FRandRange(0.0f, 2.0f * PI);
			const float Radius = FMath::Sqrt(Random.FRand()) * EffectiveSettings.ClusterRadiusCm;
			const float LocalX = FMath::Clamp(CX + FMath::Cos(Angle) * Radius, -Extent.X, Extent.X);
			const float LocalY = FMath::Clamp(CY + FMath::Sin(Angle) * Radius, -Extent.Y, Extent.Y);

			FVector WorldPos = ActorXform.TransformPosition(FVector(LocalX, LocalY, -Extent.Z));
			if (bSnapToSurface)
			{
				const FVector TraceStart = ActorXform.TransformPosition(FVector(LocalX, LocalY, Extent.Z));
				const FVector TraceEnd = ActorXform.TransformPosition(FVector(LocalX, LocalY, -Extent.Z - 20.0f));
				FHitResult Hit;
				if (!World->LineTraceSingleByObjectType(Hit, TraceStart, TraceEnd, StaticObjParams, TraceParams))
				{
					continue;
				}
				if (Hit.bStartPenetrating || Hit.ImpactNormal.Z < MinNormalZ)
				{
					continue;
				}
				WorldPos = Hit.ImpactPoint - FVector(0.0f, 0.0f, 1.5f);
			}

			if (Subsystem->IsExcluded(WorldPos))
			{
				continue;
			}

			const float BladeH = Random.FRandRange(MinH, MaxH);
			const float BladeW = Random.FRandRange(MinW, MaxW);
			const float Phase = Random.FRand();
			const float RestLean = FMath::Clamp(ClusterBiasLean + Random.FRandRange(-0.55f, 0.55f), -1.0f, 1.0f);
			const float ShadeVar = FMath::Clamp(ClusterShade + Random.FRandRange(-0.45f, 0.45f), -1.0f, 1.0f);
			const float BladeFlex = Random.FRandRange(0.75f, 1.25f);
			const float DepthShade = FMath::Clamp(1.0f - FMath::Max(0.0f, LocalY / FMath::Max(1.0f, Extent.Y)) * 0.25f, 0.55f, 1.0f);

			const FVector LocalPos = ActorXform.InverseTransformPosition(WorldPos);
			LocalTransforms.Add(FTransform(
				FRotator(0.0f, Random.FRandRange(-12.0f, 12.0f), 0.0f),
				LocalPos,
				FVector(BladeW / 100.0f, 1.0f, BladeH / 100.0f)));

			UPWGGrassSubsystem::PopulateBladeCustomData(CustomData, Phase, RestLean, ShadeVar, BladeFlex, BladeH, DepthShade);

			FPWGGrassBladeSim Sim;
			Sim.WorldPos = WorldPos;
			Sim.Height = BladeH;
			Sim.Flexibility = BladeFlex;
			Sim.Phase = Phase;
			SimBlades.Add(Sim);

			WorldBounds += WorldPos;
			WorldBounds += WorldPos + FVector(0.0f, 0.0f, BladeH);
		}
	}

	if (LocalTransforms.IsEmpty())
	{
		return;
	}

	GrassMaterial = Subsystem->CreateGrassMaterial(this, EffectiveSettings, Palette, 1.0f);
	if (!GrassMaterial)
	{
		return;
	}

	GrassInstances = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, TEXT("ProceduralGrassInstances"));
	GrassInstances->SetupAttachment(BoundsVolume);
	GrassInstances->SetStaticMesh(BladeMesh);
	GrassInstances->SetMaterial(0, GrassMaterial);
	GrassInstances->NumCustomDataFloats = UPWGGrassSubsystem::NumCustomDataFloats;
	GrassInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrassInstances->SetCastShadow(false);
	GrassInstances->SetCanEverAffectNavigation(false);
	const int32 Cull = FMath::Max(1000, EffectiveSettings.CullDistance);
	GrassInstances->SetCullDistances(FMath::Max(0, Cull - 1000), Cull);
	GrassInstances->RegisterComponent();

	GrassInstances->AddInstances(LocalTransforms, false, false);
	for (int32 I = 0; I < LocalTransforms.Num(); ++I)
	{
		const int32 Base = I * UPWGGrassSubsystem::NumCustomDataFloats;
		for (int32 K = 0; K < UPWGGrassSubsystem::NumCustomDataFloats; ++K)
		{
			GrassInstances->SetCustomDataValue(I, K, CustomData[Base + K], false);
		}
	}
	GrassInstances->MarkRenderStateDirty();

	if (World->IsGameWorld())
	{
		SimulationHandle = Subsystem->RegisterBatch(GrassInstances, WorldBounds, MoveTemp(SimBlades), EffectiveSettings);
	}
}
