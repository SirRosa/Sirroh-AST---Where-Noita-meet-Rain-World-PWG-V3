#include "Procedural_World_Generator/PWGv2Generator.h"
#include "Procedural_World_Generator/PWGGrassSubsystem.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

void APWGv2Generator::UnregisterChunkGrass(FPWGv2DecorationBatch& Batch)
{
	if (Batch.GrassSimHandles.IsEmpty())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (UPWGGrassSubsystem* Subsystem = World->GetSubsystem<UPWGGrassSubsystem>())
		{
			for (int32 Handle : Batch.GrassSimHandles)
			{
				Subsystem->UnregisterBatch(Handle);
			}
		}
	}
	Batch.GrassSimHandles.Reset();
}

const FPWGGrassBiomeOverride& APWGv2Generator::ResolveSurfaceBiomeGrassOverride(int32 BiomeIndex) const
{
	const auto& Span = WorldData->Biomes[BiomeIndex];
	if (Span.Definition.GrassOverride.bOverridePalette ||
		Span.Definition.GrassOverride.bOverrideDensity ||
		Span.Definition.GrassOverride.bOverrideDimensions)
	{
		return Span.Definition.GrassOverride;
	}
	if (BiomesTable && !Span.Id.IsNone())
	{
		if (const FPWGv2BiomeRow* LiveRow = BiomesTable->FindRow<FPWGv2BiomeRow>(Span.Id, TEXT("GrassOverride"), false))
		{
			return LiveRow->GrassOverride;
		}
	}
	return Span.Definition.GrassOverride;
}

FPWGGrassPalette APWGv2Generator::ResolveSurfaceBiomePalette(int32 BiomeIndex) const
{
	if (!WorldData || !WorldData->Biomes.IsValidIndex(BiomeIndex))
	{
		return GrassSettings.GetPaletteForLayer(0);
	}

	const auto& Span = WorldData->Biomes[BiomeIndex];
	const FPWGGrassBiomeOverride& Override = ResolveSurfaceBiomeGrassOverride(BiomeIndex);
	if (Override.bOverridePalette)
	{
		return Override.Palette;
	}

	FPWGGrassPalette Extracted;
	if (UPWGGrassSubsystem::ExtractPaletteFromAtlas(Span.Definition.Grass.Texture, Span.Definition.Grass.UV, Span.Definition.Tint, Extracted))
	{
		return Extracted;
	}

	// Fallback: check live BiomesTable row in case saved span lacked texture reference.
	if (BiomesTable && !Span.Id.IsNone())
	{
		if (const FPWGv2BiomeRow* LiveRow = BiomesTable->FindRow<FPWGv2BiomeRow>(Span.Id, TEXT("GrassPalette"), false))
		{
			if (UPWGGrassSubsystem::ExtractPaletteFromAtlas(LiveRow->Grass.Texture, LiveRow->Grass.UV, LiveRow->Tint, Extracted))
			{
				return Extracted;
			}
		}
	}

	return GrassSettings.GetPaletteForLayer(0);
}

float APWGv2Generator::ComputeUndergroundPOIFalloff(int32 Layer, float X, float Y) const
{
	if (!WorldData)
	{
		return 1.0f;
	}

	constexpr float TransitionWidth = 380.0f;
	float MinDist = TransitionWidth + 200.0f;

	for (const auto& Chain : WorldData->RoomChains)
	{
		if (Chain.Layer != Layer)
		{
			continue;
		}
		const float Dist = FMath::Max((Chain.StartX - 60.0f) - X, X - (Chain.EndX + 60.0f));
		MinDist = FMath::Min(MinDist, Dist);
	}

	for (const auto& Portal : WorldData->Portals)
	{
		if (Layer < Portal.UpperLayer || Layer > Portal.LowerLayer)
		{
			continue;
		}
		const float Dist = FMath::Abs(X - Portal.X) - (Portal.Width * 0.5f + 35.0f);
		MinDist = FMath::Min(MinDist, Dist);
	}

	for (int32 I = 0; I < WorldData->AuthoredPOIs.Num() && I < WorldData->AuthoredPOIPositions.Num(); ++I)
	{
		const auto& Row = WorldData->AuthoredPOIs[I];
		if (Row.UpperLayer != Layer)
		{
			continue;
		}
		const float Dist = FMath::Abs(X - WorldData->AuthoredPOIPositions[I].X) - (Row.Width * 0.5f + 35.0f);
		MinDist = FMath::Min(MinDist, Dist);
	}

	if (MinDist <= 0.0f)
	{
		return 0.0f;
	}
	if (MinDist >= TransitionWidth + 140.0f)
	{
		return 1.0f;
	}

	// Organic multi-frequency jitter along X and Y so POI transitions are never straight lines.
	const float NoiseA = FMath::PerlinNoise2D(FVector2D(X * 0.0065f, Y * 0.011f + Layer * 17.3f));
	const float NoiseB = FMath::PerlinNoise2D(FVector2D(X * 0.018f + 41.7f, Y * 0.024f - Layer * 9.1f)) * 0.45f;
	const float JitteredDist = MinDist + (NoiseA + NoiseB) * 110.0f;
	return FMath::SmoothStep(0.0f, TransitionWidth, JitteredDist);
}

void APWGv2Generator::RefreshProceduralGrassMaterials()
{
	UWorld* World = GetWorld();
	UPWGGrassSubsystem* Subsystem = World ? World->GetSubsystem<UPWGGrassSubsystem>() : nullptr;
	if (!Subsystem)
	{
		return;
	}

	for (auto& Pair : ProceduralGrassMaterials)
	{
		if (UMaterialInstanceDynamic* MID = Pair.Value.Get())
		{
			const int32 Layer = FMath::Clamp(Pair.Key, 0, 4);
			FPWGGrassPalette Palette = GrassSettings.GetPaletteForLayer(Layer);
			if (Layer >= 1 && Layer <= 4 && WorldData && WorldData->Layers.IsValidIndex(Layer - 1))
			{
				const auto& Override = WorldData->Layers[Layer - 1].GrassOverride;
				if (Override.bOverridePalette)
				{
					Palette = Override.Palette;
				}
			}
			UPWGGrassSubsystem::ApplySettingsToMaterial(MID, GrassSettings, Palette, 1.0f);
		}
	}

	if (WorldData)
	{
		for (auto& Pair : SurfaceBiomeGrassMaterials)
		{
			if (UMaterialInstanceDynamic* MID = Pair.Value.Get())
			{
				FPWGGrassPalette Palette = GrassSettings.GetPaletteForLayer(0);
				for (int32 I = 0; I < WorldData->Biomes.Num(); ++I)
				{
					if (WorldData->Biomes[I].Id == Pair.Key)
					{
						Palette = ResolveSurfaceBiomePalette(I);
						break;
					}
				}
				UPWGGrassSubsystem::ApplySettingsToMaterial(MID, GrassSettings, Palette, 1.0f);
			}
		}
	}

	for (auto& Pair : DecorationChunks)
	{
		for (int32 Handle : Pair.Value.GrassSimHandles)
		{
			Subsystem->UpdateBatchSettings(Handle, GrassSettings);
		}
	}
}

void APWGv2Generator::BuildProceduralGrassForChunk(int32 Index, float Start, float End)
{
	if (!GrassSettings.bEnableProceduralGrass || !WorldData || WorldData->Biomes.IsEmpty())
	{
		return;
	}

	UWorld* World = GetWorld();
	UPWGGrassSubsystem* Subsystem = World ? World->GetSubsystem<UPWGGrassSubsystem>() : nullptr;
	UStaticMesh* BladeMesh = UPWGGrassSubsystem::GetOrCreateBladeMesh();
	if (!Subsystem || !BladeMesh)
	{
		return;
	}

	auto& Saved = DecorationChunks.FindOrAdd(Index);
	const FTransform ActorXform = GetActorTransform();

	auto GetOrCreateLayerMaterial = [&](int32 Layer, const FPWGGrassPalette& Palette, float WindMult) -> UMaterialInstanceDynamic*
	{
		if (TObjectPtr<UMaterialInstanceDynamic>* Existing = ProceduralGrassMaterials.Find(Layer))
		{
			if (IsValid(*Existing))
			{
				return Existing->Get();
			}
		}
		UMaterialInstanceDynamic* MID = Subsystem->CreateGrassMaterial(this, GrassSettings, Palette, WindMult);
		if (MID)
		{
			ProceduralGrassMaterials.Add(Layer, MID);
		}
		return MID;
	};

	auto GetOrCreateSurfaceBiomeMaterial = [&](int32 BiomeIdx, float WindMult) -> UMaterialInstanceDynamic*
	{
		const FName BiomeKey = WorldData->Biomes.IsValidIndex(BiomeIdx) && !WorldData->Biomes[BiomeIdx].Id.IsNone()
			? WorldData->Biomes[BiomeIdx].Id
			: FName(TEXT("DefaultSurface"));
		if (TObjectPtr<UMaterialInstanceDynamic>* Existing = SurfaceBiomeGrassMaterials.Find(BiomeKey))
		{
			if (IsValid(*Existing))
			{
				return Existing->Get();
			}
		}
		const FPWGGrassPalette Palette = ResolveSurfaceBiomePalette(BiomeIdx);
		UMaterialInstanceDynamic* MID = Subsystem->CreateGrassMaterial(this, GrassSettings, Palette, WindMult);
		if (MID)
		{
			SurfaceBiomeGrassMaterials.Add(BiomeKey, MID);
		}
		return MID;
	};

	auto FinalizeBatchWithMaterial = [&](UMaterialInstanceDynamic* MID, bool bIsUnderground, bool bRegisterInteractive,
		TArray<FTransform>& Transforms, TArray<float>& CustomData, TArray<FPWGGrassBladeSim>& SimBlades, const FBox& WorldBounds)
	{
		if (Transforms.IsEmpty() || !MID)
		{
			return;
		}

		auto* HISM = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		HISM->ComponentTags.Add(bIsUnderground ? TEXT("PWGUndergroundVisual") : TEXT("PWGSurfaceVisual"));
		HISM->ComponentTags.Add(TEXT("PWGProceduralGrass"));
		HISM->SetupAttachment(GetRootComponent());
		HISM->SetStaticMesh(BladeMesh);
		HISM->SetMaterial(0, MID);
		HISM->NumCustomDataFloats = UPWGGrassSubsystem::NumCustomDataFloats;
		HISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HISM->SetCastShadow(false);
		HISM->SetCanEverAffectNavigation(false);
		const int32 SurfaceCull = Settings.GrassCullDistance > 0 ? Settings.GrassCullDistance : GrassSettings.CullDistance;
		const int32 Cull = FMath::Max(1000, bIsUnderground ? GrassSettings.CullDistance : SurfaceCull);
		HISM->SetCullDistances(FMath::Max(0, Cull - 1000), Cull);
		HISM->RegisterComponent();

		HISM->AddInstances(Transforms, false, false);
		const int32 Count = Transforms.Num();
		for (int32 I = 0; I < Count; ++I)
		{
			const int32 Base = I * UPWGGrassSubsystem::NumCustomDataFloats;
			for (int32 K = 0; K < UPWGGrassSubsystem::NumCustomDataFloats; ++K)
			{
				HISM->SetCustomDataValue(I, K, CustomData[Base + K], false);
			}
		}
		HISM->MarkRenderStateDirty();

		Saved.Components.Add(HISM);
		if (bIsUnderground)
		{
			Saved.UndergroundGrassGroups.Add(HISM);
			Saved.UndergroundGrassBounds += WorldBounds;
		}
		else
		{
			Saved.GrassGroups.Add(HISM);
			Saved.GrassBounds += WorldBounds;
		}

		if (bRegisterInteractive && !SimBlades.IsEmpty())
		{
			const int32 Handle = Subsystem->RegisterBatch(HISM, WorldBounds, MoveTemp(SimBlades), GrassSettings);
			if (Handle != INDEX_NONE)
			{
				Saved.GrassSimHandles.Add(Handle);
			}
		}
	};

	auto FinalizeLayerBatch = [&](int32 Layer, bool bIsUnderground, const FPWGGrassPalette& Palette, float WindMult,
		TArray<FTransform>& Transforms, TArray<float>& CustomData, TArray<FPWGGrassBladeSim>& SimBlades, const FBox& WorldBounds)
	{
		UMaterialInstanceDynamic* MID = GetOrCreateLayerMaterial(Layer, Palette, WindMult);
		FinalizeBatchWithMaterial(MID, bIsUnderground, true, Transforms, CustomData, SimBlades, WorldBounds);
	};

	const int32 MinBlades = FMath::Clamp(GrassSettings.MinBladesPerCluster, 1, 12);
	const int32 MaxBlades = FMath::Clamp(GrassSettings.MaxBladesPerCluster, MinBlades, 16);
	const float MinH = FMath::Max(8.0f, GrassSettings.HeightRange.GetMin());
	const float MaxH = FMath::Max(MinH, GrassSettings.HeightRange.GetMax());
	const float MinW = FMath::Max(1.0f, GrassSettings.WidthRange.GetMin());
	const float MaxW = FMath::Max(MinW, GrassSettings.WidthRange.GetMax());

	auto CoversSurfaceOpening = [&](float X, float Y, float Margin) -> bool
	{
		for (int32 I = 0; I < WorldData->AuthoredPOIs.Num() && I < WorldData->AuthoredPOIPositions.Num(); ++I)
		{
			if (WorldData->AuthoredPOIs[I].UpperLayer == 0 && FMath::Abs(Y) < 250.0f &&
				FMath::Abs(X - WorldData->AuthoredPOIPositions[I].X) < WorldData->AuthoredPOIs[I].Width * 0.5f + Margin)
			{
				return true;
			}
		}
		if (!Settings.bEnableUnderground || Y > 65.0f)
		{
			return false;
		}
		for (const auto& Portal : WorldData->Portals)
		{
			if (Portal.UpperLayer == 0 && FMath::Abs(X - Portal.X) < Portal.Width * 0.5f + Margin)
			{
				return true;
			}
		}
		return false;
	};

	// --- Layer 0: Surface procedural grass (full foreground + interactive lanes + background, per-biome palettes) ---
	if (GrassSettings.bReplaceSurfaceSpriteGrass && GrassSettings.LayerDensity.GetForLayer(0) > 0.0f)
	{
		struct FSurfaceBiomeBucket
		{
			TArray<FTransform> Transforms;
			TArray<float> CustomData;
			TArray<FPWGGrassBladeSim> SimBlades;
			FBox WorldBounds = FBox(ForceInit);
		};
		// Key: (BiomeIndex, bInteractive) so FG/BG grass never incurs CPU interaction tick cost.
		TMap<TPair<int32, bool>, FSurfaceBiomeBucket> SurfaceBuckets;

		const float YMin = -Settings.ForegroundDepth;
		const float Back = Settings.GrassLandscapeDepth > 0.0f
			? FMath::Min(Settings.BackgroundDepth, Settings.GrassLandscapeDepth)
			: Settings.BackgroundDepth;
		const float YMax = Back;
		const float InteractiveYMin = -Settings.LaneSpacing - 180.0f;
		const float InteractiveYMax = Settings.LaneSpacing + 280.0f;
		const float AmbientMaxSlope = FMath::Max(GrassSettings.MaxSurfaceSlope, 0.90f);
		const float MidWind = EcologyAt((Start + End) * 0.5f).WindStrength;

		for (int32 CX = FMath::FloorToInt(Start / 100.0f); CX <= FMath::FloorToInt(End / 100.0f); ++CX)
		{
			const float CellCenterX = (CX + 0.5f) * 100.0f;
			const auto Region = EcologyAt(CellCenterX);

			int32 BiomeA = 0, BiomeB = 0;
			float BiomeAlpha = 0.0f;
			BiomeMix(CellCenterX, BiomeA, BiomeB, BiomeAlpha);

			for (int32 CY = FMath::FloorToInt(YMin / 100.0f); CY <= FMath::FloorToInt(YMax / 100.0f); ++CY)
			{
				const float CellCenterY = (CY + 0.5f) * 100.0f;
				const bool bInteractiveBand = (CellCenterY >= InteractiveYMin && CellCenterY <= InteractiveYMax);

				FRandomStream R(HashCombineFast(HashCombineFast(static_cast<uint32>(WorldData->Seed), static_cast<uint32>(CX)), static_cast<uint32>(CY)) ^ 0x67A550u);
				const int32 BiomeIdx = (R.FRand() < BiomeAlpha) ? BiomeB : BiomeA;
				const auto& BiomeDef = WorldData->Biomes[BiomeIdx].Definition;
				if (BiomeDef.Grass.Texture.IsNull())
				{
					continue;
				}

				const FPWGGrassBiomeOverride& BiomeOverride = ResolveSurfaceBiomeGrassOverride(BiomeIdx);

				// Preserve each biome's intended vegetation distribution:
				// Use region GrassPerSquareMetre when positive; in arid regions (e.g. Desert with 0.0)
				// fall back to sparse biome-proportional tufts based on Preference.Vegetation (e.g. Sunlands 0.15).
				float EffectiveGrassPerSqM = Region.GrassPerSquareMetre;
				if (EffectiveGrassPerSqM <= 0.001f && BiomeDef.Preference.Vegetation > 0.01f)
				{
					EffectiveGrassPerSqM = BiomeDef.Preference.Vegetation * 2.5f;
				}
				const float RegionScale = FMath::Clamp(EffectiveGrassPerSqM / 3.0f, 0.0f, 3.0f);

				float CellDensity = GrassSettings.Density * GrassSettings.LayerDensity.GetForLayer(0) * RegionScale;
				if (BiomeOverride.bOverrideDensity)
				{
					CellDensity *= BiomeOverride.DensityMultiplier;
				}
				// Ambient FG/BG terrain uses slightly sparser clusters with fuller tufts to preserve FPS advantage.
				if (!bInteractiveBand)
				{
					CellDensity *= 0.55f;
				}
				CellDensity = FMath::Clamp(CellDensity, 0.0f, 20.0f);
				if (CellDensity <= 0.001f)
				{
					continue;
				}

				const float HScale = BiomeOverride.bOverrideDimensions ? BiomeOverride.HeightScale : 1.0f;
				const float WScale = (BiomeOverride.bOverrideDimensions ? BiomeOverride.WidthScale : 1.0f) * (bInteractiveBand ? 1.0f : 1.15f);
				const int32 BandMinBlades = bInteractiveBand ? MinBlades : FMath::Min(2, MinBlades);
				const int32 BandMaxBlades = bInteractiveBand ? MaxBlades : FMath::Clamp(MaxBlades - 2, BandMinBlades, 4);
				const float MaxAllowedSlope = bInteractiveBand ? GrassSettings.MaxSurfaceSlope : AmbientMaxSlope;

				const int32 ClusterCount = FMath::FloorToInt(CellDensity) + (R.FRand() < FMath::Frac(CellDensity) ? 1 : 0);
				for (int32 C = 0; C < ClusterCount; ++C)
				{
					const float BaseX = (CX + R.FRand()) * 100.0f;
					const float BaseY = (CY + R.FRand()) * 100.0f;
					if (BaseX < Start || BaseX >= End || BaseY < YMin || BaseY > YMax)
					{
						continue;
					}
					if (CoversSurfaceOpening(BaseX, BaseY, 35.0f))
					{
						continue;
					}
					const float BaseZ = Height(BaseX, BaseY);
					if (BaseZ <= Settings.SeaLevel + 2.0f || Height(BaseX) <= Settings.SeaLevel + 2.0f)
					{
						continue;
					}
					// Conservative omission only below a permanently opaque bank, matching legacy surface grass.
					if (Settings.bSkipPermanentlyHiddenGrass && !Settings.bEnableUnderground &&
						BaseY > Settings.LaneSpacing + 50.0f && BaseZ + 120.0f < Height(BaseX, -Settings.LaneSpacing - 50.0f))
					{
						continue;
					}
					const float Slope = FMath::Abs(Height(BaseX + 15.0f, BaseY) - Height(BaseX - 15.0f, BaseY)) / 30.0f;
					if (Slope > MaxAllowedSlope)
					{
						continue;
					}

					const bool bClusterInteractive = (BaseY >= InteractiveYMin && BaseY <= InteractiveYMax);
					FSurfaceBiomeBucket& Bucket = SurfaceBuckets.FindOrAdd({BiomeIdx, bClusterInteractive});

					const int32 BladeCount = R.RandRange(BandMinBlades, BandMaxBlades);
					const float ClusterLean = R.FRandRange(-0.55f, 0.55f);
					const float ClusterShade = R.FRandRange(-0.55f, 0.55f);

					for (int32 B = 0; B < BladeCount; ++B)
					{
						const float Angle = R.FRandRange(0.0f, 2.0f * PI);
						const float Dist = FMath::Sqrt(R.FRand()) * GrassSettings.ClusterRadiusCm;
						const float X = BaseX + FMath::Cos(Angle) * Dist;
						const float Y = BaseY + FMath::Sin(Angle) * Dist;
						if (X < Start || X >= End || Y < YMin || Y > YMax)
						{
							continue;
						}
						const float Z = Height(X, Y);
						if (Z <= Settings.SeaLevel + 2.0f)
						{
							continue;
						}

						const FVector LocalPos(X, Y, Z - 2.0f);
						const FVector WorldPos = ActorXform.TransformPosition(LocalPos);
						if (bClusterInteractive && Subsystem->IsExcluded(WorldPos))
						{
							continue;
						}

						const float BladeH = R.FRandRange(MinH, MaxH) * HScale;
						const float BladeW = R.FRandRange(MinW, MaxW) * WScale;
						const float Phase = R.FRand();
						const float RestLean = FMath::Clamp(ClusterLean + R.FRandRange(-0.55f, 0.55f), -1.0f, 1.0f);
						const float ShadeVar = FMath::Clamp(ClusterShade + R.FRandRange(-0.45f, 0.45f), -1.0f, 1.0f);
						const float BladeFlex = R.FRandRange(0.75f, 1.25f);
						const float BgFade = FMath::Max(0.0f, (Y - Settings.LaneSpacing) / FMath::Max(400.0f, Back)) * 0.25f;
						const float FgFade = FMath::Max(0.0f, (-Settings.LaneSpacing - Y) / FMath::Max(400.0f, Settings.ForegroundDepth)) * 0.18f;
						const float DepthShade = FMath::Clamp(1.0f - BgFade - FgFade, 0.60f, 1.0f);

						Bucket.Transforms.Add(FTransform(
							FRotator(0.0f, R.FRandRange(-12.0f, 12.0f), 0.0f),
							LocalPos,
							FVector(BladeW / 100.0f, 1.0f, BladeH / 100.0f)));
						UPWGGrassSubsystem::PopulateBladeCustomData(Bucket.CustomData, Phase, RestLean, ShadeVar, BladeFlex, BladeH, DepthShade);

						if (bClusterInteractive)
						{
							FPWGGrassBladeSim Sim;
							Sim.WorldPos = WorldPos;
							Sim.Height = BladeH;
							Sim.Flexibility = BladeFlex;
							Sim.Phase = Phase;
							Bucket.SimBlades.Add(Sim);
						}

						Bucket.WorldBounds += WorldPos;
						Bucket.WorldBounds += WorldPos + FVector(0.0f, 0.0f, BladeH);
					}
				}
			}
		}

		for (auto& Pair : SurfaceBuckets)
		{
			const int32 BiomeIdx = Pair.Key.Key;
			const bool bInteractive = Pair.Key.Value;
			FSurfaceBiomeBucket& Bucket = Pair.Value;
			UMaterialInstanceDynamic* MID = GetOrCreateSurfaceBiomeMaterial(BiomeIdx, FMath::Max(0.2f, MidWind));
			FinalizeBatchWithMaterial(MID, false, bInteractive, Bucket.Transforms, Bucket.CustomData, Bucket.SimBlades, Bucket.WorldBounds);
		}
	}

	// --- Layers 1-4: Underground depth-scaled procedural interactive grass ---
	// Default multipliers: Underground(1)=100%, Caves(2)=50%, Dungeons(3)=15%, Catacombs(4)=3%.
	if (!Settings.bEnableUnderground || WorldData->Layers.Num() != 4)
	{
		return;
	}

	const float UnderStart = FMath::Max(Start, WorldData->Regions[0].StartX);
	const float UnderEnd = FMath::Min(End, WorldData->Regions.Last().EndX);
	if (UnderStart >= UnderEnd)
	{
		return;
	}

	const float UnderYMin = -Settings.LaneSpacing - 35.0f;
	const float UnderYMax = 75.0f;

	for (int32 Layer = 1; Layer <= 4; ++Layer)
	{
		const auto& LayerDef = WorldData->Layers[Layer - 1];
		float LayerMult = (LayerDef.GrassDensityOverride >= 0.0f)
			? LayerDef.GrassDensityOverride
			: GrassSettings.LayerDensity.GetForLayer(Layer);
		if (LayerDef.GrassOverride.bOverrideDensity)
		{
			LayerMult *= LayerDef.GrassOverride.DensityMultiplier;
		}

		const float EffectiveDensity = FMath::Clamp(GrassSettings.Density * LayerMult, 0.0f, 20.0f);
		if (EffectiveDensity <= 0.0005f)
		{
			continue;
		}

		const FPWGGrassPalette Palette = LayerDef.GrassOverride.bOverridePalette
			? LayerDef.GrassOverride.Palette
			: GrassSettings.GetPaletteForLayer(Layer);

		// Deeper layers have slightly shorter, sparser tufts unless explicitly overridden.
		const float DepthHeightAtten = FMath::Lerp(1.0f, 0.72f, static_cast<float>(Layer - 1) / 3.0f);
		const float HScale = (LayerDef.GrassOverride.bOverrideDimensions ? LayerDef.GrassOverride.HeightScale : 1.0f) * DepthHeightAtten;
		const float WScale = LayerDef.GrassOverride.bOverrideDimensions ? LayerDef.GrassOverride.WidthScale : 1.0f;
		// Underground wind is gentle draft/airflow rather than full surface wind.
		const float UndergroundWindMult = FMath::Lerp(0.45f, 0.20f, static_cast<float>(Layer - 1) / 3.0f);

		TArray<FTransform> Transforms;
		TArray<float> CustomData;
		TArray<FPWGGrassBladeSim> SimBlades;
		FBox WorldBounds(ForceInit);

		for (int32 CX = FMath::FloorToInt(UnderStart / 100.0f); CX <= FMath::FloorToInt(UnderEnd / 100.0f); ++CX)
		{
			const float CellX = (CX + 0.5f) * 100.0f;
			if (Layer == 1 && RegionAt(CellX).Definition.EntranceStyle == EPWGv2EntranceStyle::None)
			{
				continue;
			}

			for (int32 CY = FMath::FloorToInt(UnderYMin / 100.0f); CY <= FMath::FloorToInt(UnderYMax / 100.0f); ++CY)
			{
				const uint32 CellHash = HashCombineFast(
					HashCombineFast(static_cast<uint32>(WorldData->Seed), static_cast<uint32>(CX)),
					HashCombineFast(static_cast<uint32>(CY), static_cast<uint32>(Layer)));
				FRandomStream R(CellHash ^ (0x67A550u + static_cast<uint32>(Layer) * 97u));

				const int32 ClusterCount = FMath::FloorToInt(EffectiveDensity) + (R.FRand() < FMath::Frac(EffectiveDensity) ? 1 : 0);
				for (int32 C = 0; C < ClusterCount; ++C)
				{
					const float BaseX = (CX + R.FRand()) * 100.0f;
					const float BaseY = (CY + R.FRand()) * 100.0f;
					if (BaseX < UnderStart || BaseX >= UnderEnd || BaseY < UnderYMin || BaseY > UnderYMax)
					{
						continue;
					}
					if (Layer == 1 && RegionAt(BaseX).Definition.EntranceStyle == EPWGv2EntranceStyle::None)
					{
						continue;
					}
					if (IsOpening(Layer, BaseX, BaseY) || IsRoomChain(Layer, BaseX, 60.0f))
					{
						continue;
					}

					// Avoid shaft mouths touching this layer.
					bool bBlockedByPortal = false;
					for (const auto& Portal : WorldData->Portals)
					{
						if (Layer >= Portal.UpperLayer && Layer <= Portal.LowerLayer &&
							FMath::Abs(BaseX - Portal.X) < Portal.Width * 0.5f + 35.0f)
						{
							bBlockedByPortal = true;
							break;
						}
					}
					if (bBlockedByPortal)
					{
						continue;
					}

					// Gradual, irregular density & height falloff approaching underground POI boundaries.
					const float POIFalloff = ComputeUndergroundPOIFalloff(Layer, BaseX, BaseY);
					if (POIFalloff <= 0.001f || R.FRand() > POIFalloff)
					{
						continue;
					}
					const float POITaper = FMath::Lerp(0.62f, 1.0f, POIFalloff);

					const float FloorZ = LayerFloor(Layer, BaseX);
					const float CeilingZ = LayerCeiling(Layer, BaseX);
					if (CeilingZ - FloorZ < 110.0f)
					{
						continue;
					}
					const float Slope = FMath::Abs(LayerFloor(Layer, BaseX + 15.0f) - LayerFloor(Layer, BaseX - 15.0f)) / 30.0f;
					if (Slope > GrassSettings.MaxSurfaceSlope)
					{
						continue;
					}

					// Scale cluster blade count slightly down in sparse deeper layers and near POI edges.
					const int32 LayerMaxBlades = (Layer >= 3) ? FMath::Max(MinBlades, MaxBlades - 2) : MaxBlades;
					const int32 EdgeMaxBlades = FMath::Max(1, FMath::RoundToInt(FMath::Lerp(2.0f, static_cast<float>(LayerMaxBlades), POIFalloff)));
					const int32 BladeCount = R.RandRange(FMath::Min(2, EdgeMaxBlades), EdgeMaxBlades);
					const float ClusterLean = R.FRandRange(-0.55f, 0.55f);
					const float ClusterShade = R.FRandRange(-0.55f, 0.55f);

					for (int32 B = 0; B < BladeCount; ++B)
					{
						const float Angle = R.FRandRange(0.0f, 2.0f * PI);
						const float Dist = FMath::Sqrt(R.FRand()) * GrassSettings.ClusterRadiusCm;
						const float X = BaseX + FMath::Cos(Angle) * Dist;
						const float Y = FMath::Clamp(BaseY + FMath::Sin(Angle) * Dist, UnderYMin, UnderYMax);
						if (X < UnderStart || X >= UnderEnd || IsOpening(Layer, X, Y))
						{
							continue;
						}

						const float Z = LayerFloor(Layer, X);
						const FVector LocalPos(X, Y, Z - 2.0f);
						const FVector WorldPos = ActorXform.TransformPosition(LocalPos);
						if (Subsystem->IsExcluded(WorldPos))
						{
							continue;
						}

						const float BladeH = R.FRandRange(MinH, MaxH) * HScale * POITaper;
						const float BladeW = R.FRandRange(MinW, MaxW) * WScale;
						if (LayerCeiling(Layer, X) - Z < BladeH + 30.0f)
						{
							continue;
						}

						const float Phase = R.FRand();
						const float RestLean = FMath::Clamp(ClusterLean + R.FRandRange(-0.55f, 0.55f), -1.0f, 1.0f);
						const float ShadeVar = FMath::Clamp(ClusterShade + R.FRandRange(-0.45f, 0.45f), -1.0f, 1.0f);
						const float BladeFlex = R.FRandRange(0.75f, 1.25f);
						const float DepthShade = FMath::Clamp(1.0f - FMath::Max(0.0f, (Y + 20.0f) / 140.0f) * 0.25f, 0.65f, 1.0f);

						Transforms.Add(FTransform(
							FRotator(0.0f, R.FRandRange(-12.0f, 12.0f), 0.0f),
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
			}
		}

		FinalizeLayerBatch(Layer, true, Palette, UndergroundWindMult, Transforms, CustomData, SimBlades, WorldBounds);
	}
}
