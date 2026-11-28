#include "Procedural_World_Generator/PWGv2Generator.h"
#include "Procedural_World_Generator/PWGLivingEnvSubsystem.h"
#include "Procedural_World_Generator/PWGGrassSubsystem.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	float RearWallY(float X, float Z)
	{
		return 185.0f + 34.0f * FMath::Sin(X / 390.0f + Z / 560.0f) + 22.0f * FMath::Sin(Z / 245.0f - X / 780.0f);
	}

	float ComputeDepthShade(float Y, float LaneSpacing)
	{
		if (Y > LaneSpacing * 0.7f)
		{
			return FMath::Clamp(1.0f - ((Y - LaneSpacing * 0.7f) / 190.0f) * 0.42f, 0.50f, 1.0f);
		}
		if (Y < -LaneSpacing - 30.0f)
		{
			return 0.46f; // Darkened foreground framing silhouette (Rain World depth plane)
		}
		return 1.0f;
	}

	float ClusterMask(float X, int32 Layer, uint32 Salt)
	{
		const float N1 = FMath::PerlinNoise2D(FVector2D(X * 0.0022f + static_cast<float>(Salt % 97), Layer * 13.7f));
		const float N2 = FMath::PerlinNoise2D(FVector2D(X * 0.0068f - static_cast<float>(Salt % 53), Layer * 7.1f)) * 0.45f;
		return FMath::Clamp(0.5f + 0.5f * (N1 + N2), 0.0f, 1.0f);
	}
}

void APWGv2Generator::UnregisterChunkLivingEnv(FPWGv2DecorationBatch& Batch)
{
	if (Batch.LivingEnvSimHandles.IsEmpty())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (UPWGLivingEnvSubsystem* Sub = World->GetSubsystem<UPWGLivingEnvSubsystem>())
		{
			for (int32 Handle : Batch.LivingEnvSimHandles)
			{
				Sub->UnregisterBatch(Handle);
			}
		}
	}
	Batch.LivingEnvSimHandles.Reset();
}

void APWGv2Generator::RefreshLivingEnvMaterials()
{
	LivingEnvMaterials.Reset();
}

void APWGv2Generator::BuildLivingEnvironmentForChunk(int32 Index, float Start, float End)
{
	if (!LivingEnvSettings.bEnableLivingEnvironment || !Settings.bEnableUnderground || !WorldData || WorldData->Layers.Num() != 4)
	{
		return;
	}

	const float UnderStart = FMath::Max(Start, WorldData->Regions[0].StartX);
	const float UnderEnd = FMath::Min(End, WorldData->Regions.Last().EndX);
	if (UnderStart >= UnderEnd)
	{
		return;
	}

	UWorld* World = GetWorld();
	UPWGLivingEnvSubsystem* Sub = World ? World->GetSubsystem<UPWGLivingEnvSubsystem>() : nullptr;
	UPWGGrassSubsystem* GrassSub = World ? World->GetSubsystem<UPWGGrassSubsystem>() : nullptr;
	if (!Sub)
	{
		return;
	}

	auto& Saved = DecorationChunks.FindOrAdd(Index);
	const FTransform ActorXform = GetActorTransform();
	const int32 CullDist = FMath::Max(1000, LivingEnvSettings.CullDistance);
	const float FgY = -Settings.LaneSpacing - 52.0f;
	const float PlayYMin = -Settings.LaneSpacing - 20.0f;
	const float PlayYMax = 78.0f;

	auto CreateHISM = [&](UStaticMesh* Mesh, UMaterialInstanceDynamic* MID, const TCHAR* Tag,
		const TArray<FTransform>& Transforms, const TArray<float>& CustomData) -> UHierarchicalInstancedStaticMeshComponent*
	{
		if (!Mesh || !MID || Transforms.IsEmpty())
		{
			return nullptr;
		}
		auto* HISM = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		HISM->ComponentTags.Add(TEXT("PWGUndergroundVisual"));
		HISM->ComponentTags.Add(Tag);
		HISM->SetupAttachment(GetRootComponent());
		HISM->SetStaticMesh(Mesh);
		HISM->SetMaterial(0, MID);
		HISM->NumCustomDataFloats = UPWGLivingEnvSubsystem::NumCustomDataFloats;
		HISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HISM->SetCastShadow(false);
		HISM->SetCanEverAffectNavigation(false);
		HISM->SetCullDistances(FMath::Max(0, CullDist - 1000), CullDist);
		HISM->RegisterComponent();

		HISM->AddInstances(Transforms, false, false);
		const int32 Count = Transforms.Num();
		for (int32 I = 0; I < Count; ++I)
		{
			const int32 Base = I * UPWGLivingEnvSubsystem::NumCustomDataFloats;
			for (int32 K = 0; K < UPWGLivingEnvSubsystem::NumCustomDataFloats; ++K)
			{
				HISM->SetCustomDataValue(I, K, CustomData[Base + K], false);
			}
		}
		HISM->MarkRenderStateDirty();
		Saved.Components.Add(HISM);
		return HISM;
	};

	auto GetOrCreateMID = [&](FName Key, TFunctionRef<UMaterialInstanceDynamic*()> Factory) -> UMaterialInstanceDynamic*
	{
		if (TObjectPtr<UMaterialInstanceDynamic>* Existing = LivingEnvMaterials.Find(Key))
		{
			if (IsValid(*Existing)) return Existing->Get();
		}
		UMaterialInstanceDynamic* MID = Factory();
		if (MID) LivingEnvMaterials.Add(Key, MID);
		return MID;
	};

	auto IsBlockedByPortal = [&](int32 Layer, float X, float Pad) -> bool
	{
		for (const auto& Portal : WorldData->Portals)
		{
			if (Layer >= Portal.UpperLayer && Layer <= Portal.LowerLayer &&
				FMath::Abs(X - Portal.X) < Portal.Width * 0.5f + Pad)
			{
				return true;
			}
		}
		return false;
	};

	auto IsValidUndergroundSpot = [&](int32 Layer, float X, float Y, float Pad, float& OutFalloff) -> bool
	{
		if (X < UnderStart || X >= UnderEnd) return false;
		if (Layer == 1 && RegionAt(X).Definition.EntranceStyle == EPWGv2EntranceStyle::None) return false;
		if (IsOpening(Layer, X, Y) || IsRoomChain(Layer, X, Pad) || IsBlockedByPortal(Layer, X, Pad)) return false;
		OutFalloff = ComputeUndergroundPOIFalloff(Layer, X, Y);
		return OutFalloff > 0.05f;
	};

	// Shared water-drip & ambient & web MIDs (layer-independent)
	UMaterialInstanceDynamic* WaterMID = LivingEnvSettings.WaterDrips.bEnabled
		? GetOrCreateMID(TEXT("Living_Water"), [&]() { return Sub->CreateWaterDripMaterial(this, LivingEnvSettings); })
		: nullptr;
	UMaterialInstanceDynamic* AmbientMID = LivingEnvSettings.AmbientLife.bEnabled
		? GetOrCreateMID(TEXT("Living_Ambient"), [&]() { return Sub->CreateAmbientMaterial(this, LivingEnvSettings); })
		: nullptr;
	UMaterialInstanceDynamic* WebMID = LivingEnvSettings.SpiderWebs.bEnabled
		? GetOrCreateMID(TEXT("Living_Web"), [&]() { return Sub->CreateWebMaterial(this, LivingEnvSettings); })
		: nullptr;

	// Cross-layer batches for water drips, ambient organisms, spider webs, and fungi lights
	TArray<FTransform> DropTransforms, PuddleTransforms, AmbientTransforms, WebTransforms;
	TArray<float> DropCD, PuddleCD, AmbientCD, WebCD;
	TArray<FPWGDripSimState> DripSims;
	TArray<FPWGAmbientSimState> AmbientSims;
	TArray<FPWGWebSimState> WebSims;
	TArray<FPWGFungiLightAnchor> FungiLightAnchors;
	FBox DropBounds(ForceInit), AmbientBounds(ForceInit), WebBounds(ForceInit), FungiLightBounds(ForceInit);

	for (int32 Layer = 1; Layer <= 4; ++Layer)
	{
		const int32 StepMin = FMath::FloorToInt(UnderStart / 120.0f);
		const int32 StepMax = FMath::FloorToInt(UnderEnd / 120.0f);

		// =========================================================================
		// 1. PROCEDURAL HANGING ROOTS (interactive gameplay + visual FG/BG)
		// =========================================================================
		if (LivingEnvSettings.Roots.bEnabled)
		{
			const float EffDen = LivingEnvSettings.Roots.Density * LivingEnvSettings.Roots.LayerDensity.GetForLayer(Layer);
			if (EffDen > 0.005f)
			{
				UMaterialInstanceDynamic* RootMID = GetOrCreateMID(
					*FString::Printf(TEXT("Living_Root_%d"), Layer),
					[&]() { return Sub->CreateRootMaterial(this, LivingEnvSettings, Layer); });

				TArray<FTransform> PlayTransforms, DecorTransforms;
				TArray<float> PlayCD, DecorCD;
				TArray<FPWGRootSimState> RootSims;
				FBox PlayBounds(ForceInit);

				const float MinL = FMath::Max(35.0f, LivingEnvSettings.Roots.LengthRangeCm.GetMin());
				const float MaxL = FMath::Max(MinL, LivingEnvSettings.Roots.LengthRangeCm.GetMax());
				const float MinW = FMath::Max(3.0f, LivingEnvSettings.Roots.ThicknessRangeCm.GetMin());
				const float MaxW = FMath::Max(MinW, LivingEnvSettings.Roots.ThicknessRangeCm.GetMax());

				for (int32 Cell = StepMin; Cell <= StepMax; ++Cell)
				{
					const uint32 Seed = HashCombineFast(static_cast<uint32>(WorldData->Seed), HashCombineFast(static_cast<uint32>(Cell), static_cast<uint32>(Layer) * 19u)) ^ 0x52007Au;
					FRandomStream R(Seed);
					const float BaseX = (Cell + R.FRand()) * 120.0f;
					const float Cluster = ClusterMask(BaseX, Layer, 101u);
					if (Cluster < 0.34f) continue;

					float POIFalloff = 1.0f;
					if (!IsValidUndergroundSpot(Layer, BaseX, 0.0f, 45.0f, POIFalloff)) continue;
					if (R.FRand() > FMath::Clamp(EffDen * Cluster * POIFalloff * 0.55f, 0.0f, 1.0f)) continue;

					const float FloorZ = LayerFloor(Layer, BaseX);
					const float CeilZ = LayerCeiling(Layer, BaseX);
					const float ClearH = CeilZ - FloorZ;
					if (ClearH < 170.0f) continue;

					// Distribute across Foreground (visual-only), Gameplay (interactive), Background (visual-only)
					const int32 RootClusterCount = R.RandRange(1, 3);
					for (int32 C = 0; C < RootClusterCount; ++C)
					{
						const float X = BaseX + R.FRandRange(-45.0f, 45.0f);
						const float PlaneRoll = R.FRand();
						const bool bIsFG = (PlaneRoll < 0.16f);
						const bool bIsBG = (PlaneRoll > 0.68f);
						const float Y = bIsFG ? (FgY + R.FRandRange(-10.0f, 8.0f))
							: (bIsBG ? (RearWallY(X, CeilZ) - R.FRandRange(12.0f, 48.0f)) : R.FRandRange(PlayYMin, PlayYMax));

						const FVector AnchorLocal(X, Y, CeilZ + 6.0f);
						const FVector AnchorWorld = ActorXform.TransformPosition(AnchorLocal);
						if (GrassSub && GrassSub->IsExcluded(AnchorWorld)) continue;

						const float MaxAllowedLen = FMath::Min(MaxL, ClearH * (bIsBG ? 0.82f : 0.62f));
						const float RootLen = R.FRandRange(FMath::Min(MinL, MaxAllowedLen), MaxAllowedLen);
						const float RootThick = R.FRandRange(MinW, MaxW);
						const float ThickNorm = FMath::Clamp((RootThick - MinW) / FMath::Max(1.0f, MaxW - MinW), 0.0f, 1.0f);
						const float RootFlex = FMath::Clamp(1.45f - ThickNorm * 0.95f, 0.30f, 1.45f);
						const float Phase = R.FRand();
						const float RestCurve = R.FRandRange(-1.0f, 1.0f);
						const float ShadeVar = R.FRandRange(-1.0f, 1.0f);
						const float DepthShade = ComputeDepthShade(Y, Settings.LaneSpacing);

						auto PushRoot = [&](const FVector& Pos, float Len, float Thick, float Flex, float Curve, float YawDeg, float RollDeg)
						{
							const FTransform Xf(FRotator(0.0f, YawDeg, RollDeg), Pos, FVector(Thick / 100.0f, 1.0f, Len / 100.0f));
							if (!bIsFG && !bIsBG)
							{
								PlayTransforms.Add(Xf);
								UPWGLivingEnvSubsystem::AppendCustomData8(PlayCD, Phase, Curve, ShadeVar, Flex, 0.0f, 0.0f, Len, DepthShade);
								FPWGRootSimState Sim;
								Sim.AnchorWorldPos = ActorXform.TransformPosition(Pos);
								Sim.LengthCm = Len;
								Sim.Flexibility = Flex;
								RootSims.Add(Sim);
								PlayBounds += Sim.AnchorWorldPos;
								PlayBounds += Sim.AnchorWorldPos - FVector(0.0f, 0.0f, Len);
							}
							else
							{
								DecorTransforms.Add(Xf);
								UPWGLivingEnvSubsystem::AppendCustomData8(DecorCD, Phase, Curve, ShadeVar, Flex * 0.5f, 0.0f, 0.0f, Len, DepthShade);
							}
						};

						// Primary root
						PushRoot(AnchorLocal, RootLen, RootThick, RootFlex, RestCurve, R.FRandRange(-10.0f, 10.0f), R.FRandRange(-6.0f, 6.0f));

						// Progressively thinner angled secondary branches splitting off the primary root
						const int32 Branches = R.RandRange(0, FMath::Clamp(LivingEnvSettings.Roots.MaxBranchesPerRoot, 0, 5));
						for (int32 B = 0; B < Branches; ++B)
						{
							const float SplitFrac = R.FRandRange(0.22f, 0.65f);
							const float Side = (B % 2 == 0) ? 1.0f : -1.0f;
							const FVector BranchAnchor = AnchorLocal + FVector(RestCurve * 12.0f * SplitFrac, R.FRandRange(-4.0f, 4.0f), -RootLen * SplitFrac);
							const float BranchLen = RootLen * R.FRandRange(0.32f, 0.58f);
							const float BranchThick = FMath::Max(2.5f, RootThick * R.FRandRange(0.42f, 0.65f));
							PushRoot(BranchAnchor, BranchLen, BranchThick, FMath::Min(1.6f, RootFlex * 1.25f), Side * R.FRandRange(0.4f, 1.0f),
								R.FRandRange(-14.0f, 14.0f), Side * R.FRandRange(12.0f, 28.0f));
						}
					}
				}

				if (UHierarchicalInstancedStaticMeshComponent* PlayComp = CreateHISM(UPWGLivingEnvSubsystem::GetOrCreateRootMesh(), RootMID, TEXT("PWGLivingRoots"), PlayTransforms, PlayCD))
				{
					const int32 Handle = Sub->RegisterRootBatch(PlayComp, PlayBounds, MoveTemp(RootSims), LivingEnvSettings);
					if (Handle != INDEX_NONE) Saved.LivingEnvSimHandles.Add(Handle);
				}
				CreateHISM(UPWGLivingEnvSubsystem::GetOrCreateRootMesh(), RootMID, TEXT("PWGLivingRootsDecor"), DecorTransforms, DecorCD);
			}
		}

		// =========================================================================
		// 2. PROCEDURAL TERRAIN EROSION & SURFACE DETAIL (visual-only, zero collision)
		// =========================================================================
		if (LivingEnvSettings.Erosion.bEnabled)
		{
			const float EffDen = LivingEnvSettings.Erosion.Density * LivingEnvSettings.Erosion.LayerDensity.GetForLayer(Layer);
			if (EffDen > 0.005f)
			{
				UMaterialInstanceDynamic* ErosionMID = GetOrCreateMID(
					*FString::Printf(TEXT("Living_Erosion_%d"), Layer),
					[&]() { return Sub->CreateErosionMaterial(this, LivingEnvSettings, Layer); });

				TArray<FTransform> Transforms;
				TArray<float> CD;
				const float MinW = LivingEnvSettings.Erosion.WidthRangeCm.GetMin();
				const float MaxW = FMath::Max(MinW, LivingEnvSettings.Erosion.WidthRangeCm.GetMax());
				const float MinH = LivingEnvSettings.Erosion.HeightRangeCm.GetMin();
				const float MaxH = FMath::Max(MinH, LivingEnvSettings.Erosion.HeightRangeCm.GetMax());

				for (int32 Cell = StepMin; Cell <= StepMax; ++Cell)
				{
					const uint32 Seed = HashCombineFast(static_cast<uint32>(WorldData->Seed), HashCombineFast(static_cast<uint32>(Cell), static_cast<uint32>(Layer) * 31u)) ^ 0xE20510u;
					FRandomStream R(Seed);
					const float BaseX = (Cell + R.FRand()) * 120.0f;
					const float Cluster = ClusterMask(BaseX, Layer, 207u);
					if (Cluster < 0.30f) continue;

					float POIFalloff = 1.0f;
					if (!IsValidUndergroundSpot(Layer, BaseX, 0.0f, 65.0f, POIFalloff)) continue;
					if (R.FRand() > FMath::Clamp(EffDen * Cluster * POIFalloff * 0.50f, 0.0f, 1.0f)) continue;

					const float FloorZ = LayerFloor(Layer, BaseX);
					const float CeilZ = LayerCeiling(Layer, BaseX);
					if (CeilZ - FloorZ < 140.0f) continue;

					const int32 Variant = R.RandRange(0, 2); // 0=ceiling overhang chip, 1=floor lip outcrop, 2=rear wall cavity/strata
					const float W = R.FRandRange(MinW, MaxW);
					const float H = R.FRandRange(MinH, MaxH);
					float Y = 0.0f;
					float Z = FloorZ;
					if (Variant == 0)
					{
						Y = (R.FRand() < 0.35f) ? FgY + 8.0f : R.FRandRange(PlayYMax - 15.0f, RearWallY(BaseX, CeilZ) - 10.0f);
						Z = CeilZ - H + 10.0f;
					}
					else if (Variant == 1)
					{
						Y = (R.FRand() < 0.3f) ? FgY + 6.0f : R.FRandRange(PlayYMax, RearWallY(BaseX, FloorZ) - 12.0f);
						Z = FloorZ - 8.0f;
					}
					else
					{
						Z = R.FRandRange(FloorZ + 40.0f, CeilZ - H - 25.0f);
						Y = RearWallY(BaseX, Z) - 6.0f;
					}

					Transforms.Add(FTransform(FRotator::ZeroRotator, FVector(BaseX, Y, Z), FVector(W / 100.0f, 1.0f, H / 100.0f)));
					UPWGLivingEnvSubsystem::AppendCustomData8(CD,
						R.FRandRange(0.0f, 100.0f), static_cast<float>(Variant), R.FRandRange(-1.0f, 1.0f),
						R.FRandRange(2.5f, 6.5f), R.FRandRange(0.35f, 1.0f), R.FRand() < 0.5f ? -1.0f : 1.0f,
						W, ComputeDepthShade(Y, Settings.LaneSpacing));
				}
				CreateHISM(UPWGLivingEnvSubsystem::GetOrCreateErosionMesh(), ErosionMID, TEXT("PWGLivingErosion"), Transforms, CD);
			}
		}

		// =========================================================================
		// 3. PROCEDURAL MOSS (floor, wall, ceiling patches driven by moisture & depth)
		// =========================================================================
		if (LivingEnvSettings.Moss.bEnabled)
		{
			const float EffDen = LivingEnvSettings.Moss.Density * LivingEnvSettings.Moss.LayerDensity.GetForLayer(Layer);
			if (EffDen > 0.005f)
			{
				UMaterialInstanceDynamic* MossMID = GetOrCreateMID(
					*FString::Printf(TEXT("Living_Moss_%d"), Layer),
					[&]() { return Sub->CreateMossMaterial(this, LivingEnvSettings, Layer); });

				TArray<FTransform> Transforms;
				TArray<float> CD;
				const float MinW = LivingEnvSettings.Moss.PatchWidthRangeCm.GetMin();
				const float MaxW = FMath::Max(MinW, LivingEnvSettings.Moss.PatchWidthRangeCm.GetMax());
				const float MinH = LivingEnvSettings.Moss.PatchHeightRangeCm.GetMin();
				const float MaxH = FMath::Max(MinH, LivingEnvSettings.Moss.PatchHeightRangeCm.GetMax());

				for (int32 Cell = StepMin; Cell <= StepMax; ++Cell)
				{
					const uint32 Seed = HashCombineFast(static_cast<uint32>(WorldData->Seed), HashCombineFast(static_cast<uint32>(Cell), static_cast<uint32>(Layer) * 43u)) ^ 0x3055AAu;
					FRandomStream R(Seed);
					const float BaseX = (Cell + R.FRand()) * 120.0f;
					const float Moisture = FMath::Clamp(EcologyAt(BaseX).Moisture * 0.7f + 0.35f, 0.15f, 1.0f);
					const float Cluster = ClusterMask(BaseX, Layer, 313u);
					if (Cluster < 0.36f) continue;

					float POIFalloff = 1.0f;
					if (!IsValidUndergroundSpot(Layer, BaseX, 0.0f, 40.0f, POIFalloff)) continue;
					if (R.FRand() > FMath::Clamp(EffDen * Moisture * Cluster * POIFalloff * 0.55f, 0.0f, 1.0f)) continue;

					const float FloorZ = LayerFloor(Layer, BaseX);
					const float CeilZ = LayerCeiling(Layer, BaseX);
					if (CeilZ - FloorZ < 130.0f) continue;

					const int32 Mount = R.RandRange(0, 2); // 0=floor, 1=wall, 2=ceiling
					if ((Mount == 0 && !LivingEnvSettings.Moss.bAllowFloors) ||
						(Mount == 1 && !LivingEnvSettings.Moss.bAllowWalls) ||
						(Mount == 2 && !LivingEnvSettings.Moss.bAllowCeilings))
					{
						continue;
					}

					const float W = R.FRandRange(MinW, MaxW);
					const float H = R.FRandRange(MinH, MaxH);
					float Y = R.FRandRange(PlayYMin, PlayYMax);
					float Z = FloorZ - 3.0f;
					if (Mount == 1)
					{
						Z = R.FRandRange(FloorZ + 12.0f, CeilZ - H - 15.0f);
						Y = RearWallY(BaseX, Z) - 4.0f;
					}
					else if (Mount == 2)
					{
						Y = (R.FRand() < 0.25f) ? FgY + 4.0f : R.FRandRange(PlayYMin, RearWallY(BaseX, CeilZ) - 14.0f);
						Z = CeilZ - H + 4.0f;
					}

					Transforms.Add(FTransform(FRotator(0.0f, R.FRandRange(-6.0f, 6.0f), 0.0f), FVector(BaseX, Y, Z), FVector(W / 100.0f, 1.0f, H / 100.0f)));
					UPWGLivingEnvSubsystem::AppendCustomData8(CD,
						R.FRandRange(0.0f, 100.0f), static_cast<float>(Mount), R.FRandRange(-1.0f, 1.0f),
						R.FRandRange(0.55f, 0.98f), Moisture, R.FRandRange(0.2f, 1.0f), W, ComputeDepthShade(Y, Settings.LaneSpacing));
				}
				CreateHISM(UPWGLivingEnvSubsystem::GetOrCreateMossMesh(), MossMID, TEXT("PWGLivingMoss"), Transforms, CD);
			}
		}

		// =========================================================================
		// 4. PROCEDURAL STALACTITES & STALAGMITES (pairs, clusters, partial columns)
		// =========================================================================
		if (LivingEnvSettings.Formations.bEnabled)
		{
			const float EffDen = LivingEnvSettings.Formations.Density * LivingEnvSettings.Formations.LayerDensity.GetForLayer(Layer);
			if (EffDen > 0.005f)
			{
				UMaterialInstanceDynamic* FormMID = GetOrCreateMID(
					*FString::Printf(TEXT("Living_Formation_%d"), Layer),
					[&]() { return Sub->CreateFormationMaterial(this, LivingEnvSettings, Layer); });

				TArray<FTransform> Transforms;
				TArray<float> CD;
				const float MinH = LivingEnvSettings.Formations.HeightRangeCm.GetMin();
				const float MaxH = FMath::Max(MinH, LivingEnvSettings.Formations.HeightRangeCm.GetMax());
				const float MinW = LivingEnvSettings.Formations.BaseWidthRangeCm.GetMin();
				const float MaxW = FMath::Max(MinW, LivingEnvSettings.Formations.BaseWidthRangeCm.GetMax());

				for (int32 Cell = StepMin; Cell <= StepMax; ++Cell)
				{
					const uint32 Seed = HashCombineFast(static_cast<uint32>(WorldData->Seed), HashCombineFast(static_cast<uint32>(Cell), static_cast<uint32>(Layer) * 59u)) ^ 0x57A1ACu;
					FRandomStream R(Seed);
					const float BaseX = (Cell + R.FRand()) * 120.0f;
					const float Cluster = ClusterMask(BaseX, Layer, 419u);
					if (Cluster < 0.35f) continue;

					float POIFalloff = 1.0f;
					if (!IsValidUndergroundSpot(Layer, BaseX, 0.0f, 80.0f, POIFalloff)) continue;
					if (R.FRand() > FMath::Clamp(EffDen * Cluster * POIFalloff * 0.45f, 0.0f, 1.0f)) continue;

					const float FloorZ = LayerFloor(Layer, BaseX);
					const float CeilZ = LayerCeiling(Layer, BaseX);
					const float ClearH = CeilZ - FloorZ;
					if (ClearH < 210.0f) continue;

					// Place mainly in background/foreground/high-ceiling planes so traversal lanes stay clear
					const bool bIsFG = (R.FRand() < 0.20f);
					const float Y = bIsFG ? (FgY + R.FRandRange(-8.0f, 6.0f)) : (RearWallY(BaseX, (FloorZ + CeilZ) * 0.5f) - R.FRandRange(14.0f, 85.0f));
					const float DepthShade = ComputeDepthShade(Y, Settings.LaneSpacing);
					const float Wetness = FMath::Clamp(EcologyAt(BaseX).Moisture * 0.8f + 0.25f, 0.1f, 1.0f);

					// Rare partial geological column in tall caves
					if (ClearH >= 360.0f && R.FRand() < LivingEnvSettings.Formations.PartialColumnChance)
					{
						const float ColW = R.FRandRange(MaxW * 0.65f, MaxW * 1.15f);
						Transforms.Add(FTransform(FRotator::ZeroRotator, FVector(BaseX, Y, FloorZ - 8.0f), FVector(ColW / 100.0f, 1.0f, (ClearH + 16.0f) / 100.0f)));
						UPWGLivingEnvSubsystem::AppendCustomData8(CD,
							R.FRandRange(0.0f, 100.0f), 2.0f, R.FRandRange(-0.8f, 0.8f), R.FRandRange(-0.25f, 0.25f),
							Wetness, R.FRandRange(5.0f, 9.0f), ClearH, DepthShade);
						continue;
					}

					const int32 ClusterSize = R.RandRange(1, 3);
					for (int32 K = 0; K < ClusterSize; ++K)
					{
						const float X = BaseX + R.FRandRange(-42.0f, 42.0f);
						const float H = FMath::Min(ClearH * 0.42f, R.FRandRange(MinH, MaxH) * (K == 0 ? 1.0f : R.FRandRange(0.45f, 0.8f)));
						const float W = R.FRandRange(MinW, MaxW) * (K == 0 ? 1.0f : 0.7f);
						const bool bPair = (K == 0 && R.FRand() < LivingEnvSettings.Formations.PairedFormationChance);
						const bool bDoCeiling = bPair || (R.FRand() < 0.62f);
						const bool bDoFloor = bPair || !bDoCeiling;

						if (bDoCeiling)
						{
							Transforms.Add(FTransform(FRotator(0.0f, 0.0f, 180.0f), FVector(X, Y, CeilZ + 8.0f), FVector(W / 100.0f, 1.0f, H / 100.0f)));
							UPWGLivingEnvSubsystem::AppendCustomData8(CD,
								R.FRandRange(0.0f, 100.0f), 0.0f, R.FRandRange(-1.0f, 1.0f), R.FRandRange(-0.45f, 0.45f),
								Wetness, R.FRandRange(3.5f, 8.0f), H, DepthShade);
						}
						if (bDoFloor)
						{
							const float FloorH = bPair ? (H * R.FRandRange(0.55f, 0.95f)) : H;
							Transforms.Add(FTransform(FRotator::ZeroRotator, FVector(X + R.FRandRange(-10.0f, 10.0f), Y, FloorZ - 6.0f), FVector(W / 100.0f, 1.0f, FloorH / 100.0f)));
							UPWGLivingEnvSubsystem::AppendCustomData8(CD,
								R.FRandRange(0.0f, 100.0f), 1.0f, R.FRandRange(-1.0f, 1.0f), R.FRandRange(-0.45f, 0.45f),
								Wetness, R.FRandRange(3.5f, 8.0f), FloorH, DepthShade);
						}
					}
				}
				CreateHISM(UPWGLivingEnvSubsystem::GetOrCreateFormationMesh(), FormMID, TEXT("PWGLivingFormations"), Transforms, CD);
			}
		}

		// =========================================================================
		// 5. PROCEDURAL DRIPPING WATER & PUDDLES
		// =========================================================================
		if (LivingEnvSettings.WaterDrips.bEnabled && WaterMID)
		{
			const float EffDen = LivingEnvSettings.WaterDrips.Density * LivingEnvSettings.WaterDrips.LayerDensity.GetForLayer(Layer);
			if (EffDen > 0.005f)
			{
				const float MinPudW = LivingEnvSettings.WaterDrips.PuddleWidthRangeCm.GetMin();
				const float MaxPudW = FMath::Max(MinPudW, LivingEnvSettings.WaterDrips.PuddleWidthRangeCm.GetMax());
				const float IntMin = FMath::Max(0.4f, LivingEnvSettings.WaterDrips.DripIntervalSeconds.GetMin());
				const float IntMax = FMath::Max(IntMin, LivingEnvSettings.WaterDrips.DripIntervalSeconds.GetMax());

				for (int32 Cell = StepMin; Cell <= StepMax; ++Cell)
				{
					const uint32 Seed = HashCombineFast(static_cast<uint32>(WorldData->Seed), HashCombineFast(static_cast<uint32>(Cell), static_cast<uint32>(Layer) * 73u)) ^ 0xD21F00u;
					FRandomStream R(Seed);
					const float X = (Cell + R.FRand()) * 120.0f;
					float POIFalloff = 1.0f;
					if (!IsValidUndergroundSpot(Layer, X, 0.0f, 55.0f, POIFalloff)) continue;
					if (R.FRand() > FMath::Clamp(EffDen * POIFalloff * 0.24f, 0.0f, 0.75f)) continue;

					const float FloorZ = LayerFloor(Layer, X);
					const float CeilZ = LayerCeiling(Layer, X);
					const float DropDist = CeilZ - FloorZ;
					if (DropDist < 150.0f) continue;

					const float Y = R.FRandRange(PlayYMin + 25.0f, PlayYMax + 15.0f);
					const float DepthShade = ComputeDepthShade(Y, Settings.LaneSpacing);
					const FVector CeilLocal(X, Y, CeilZ - 4.0f);
					const FVector FloorLocal(X, Y, FloorZ + 1.8f);

					// Puddle on floor below drip
					const int32 PuddleIdx = PuddleTransforms.Num();
					const float PudW = R.FRandRange(MinPudW, MaxPudW);
					PuddleTransforms.Add(FTransform(FRotator(90.0f, 0.0f, 0.0f), FloorLocal, FVector(PudW / 100.0f, 1.0f, (PudW * 0.55f) / 100.0f)));
					UPWGLivingEnvSubsystem::AppendCustomData8(PuddleCD, 2.0f, R.FRandRange(0.0f, 100.0f), 0.0f, 5.0f, 0.0f, 1.0f, PudW, DepthShade);

					// Droplet / splash emitter anchored at ceiling
					DropTransforms.Add(FTransform(FRotator::ZeroRotator, CeilLocal, FVector(0.14f, 1.0f, 0.18f)));
					UPWGLivingEnvSubsystem::AppendCustomData8(DropCD, 0.0f, R.FRandRange(0.0f, 100.0f), 0.0f, 0.0f, 0.0f, 0.0f, 16.0f, DepthShade);

					FPWGDripSimState Sim;
					Sim.CeilingWorldPos = ActorXform.TransformPosition(CeilLocal);
					Sim.DropDistanceCm = DropDist - 5.0f;
					Sim.IntervalMin = IntMin;
					Sim.IntervalMax = IntMax;
					Sim.WaitTimer = R.FRandRange(0.1f, IntMax);
					Sim.PuddleInstanceIndex = PuddleIdx;
					DripSims.Add(Sim);

					DropBounds += Sim.CeilingWorldPos;
					DropBounds += ActorXform.TransformPosition(FloorLocal);
				}
			}
		}

		// =========================================================================
		// 6. AMBIENT INSECTS, FIREFLIES & SPORES
		// =========================================================================
		if (LivingEnvSettings.AmbientLife.bEnabled && AmbientMID)
		{
			const float BaseDen = LivingEnvSettings.AmbientLife.Density;
			const float InsectDen = BaseDen * LivingEnvSettings.AmbientLife.InsectLayerDensity.GetForLayer(Layer);
			const float FireflyDen = BaseDen * LivingEnvSettings.AmbientLife.FireflyLayerDensity.GetForLayer(Layer);
			const float SporeDen = BaseDen * LivingEnvSettings.AmbientLife.SporeLayerDensity.GetForLayer(Layer);

			for (int32 Cell = StepMin; Cell <= StepMax; ++Cell)
			{
				const uint32 Seed = HashCombineFast(static_cast<uint32>(WorldData->Seed), HashCombineFast(static_cast<uint32>(Cell), static_cast<uint32>(Layer) * 89u)) ^ 0xA8B1E7u;
				FRandomStream R(Seed);
				const float X = (Cell + R.FRand()) * 120.0f;
				float POIFalloff = 1.0f;
				if (!IsValidUndergroundSpot(Layer, X, 0.0f, 35.0f, POIFalloff)) continue;

				const float FloorZ = LayerFloor(Layer, X);
				const float CeilZ = LayerCeiling(Layer, X);
				if (CeilZ - FloorZ < 140.0f) continue;

				auto SpawnOrg = [&](EPWGAmbientKind Kind, float SizeCm, float WanderR, float SpeedScale)
				{
					const float Y = R.FRandRange(PlayYMin, RearWallY(X, FloorZ) - 25.0f);
					const float Z = R.FRandRange(FloorZ + 28.0f, CeilZ - 35.0f);
					const FVector LocalPos(X + R.FRandRange(-45.0f, 45.0f), Y, Z);
					const float Phase = R.FRand();
					AmbientTransforms.Add(FTransform(FRotator::ZeroRotator, LocalPos, FVector(SizeCm / 100.0f, 1.0f, SizeCm / 100.0f)));
					UPWGLivingEnvSubsystem::AppendCustomData8(AmbientCD, static_cast<float>(Kind), Phase, 0.0f, 0.0f, 0.0f, 1.0f, SizeCm, ComputeDepthShade(Y, Settings.LaneSpacing));

					FPWGAmbientSimState Sim;
					Sim.HomeWorldPos = ActorXform.TransformPosition(LocalPos);
					Sim.Kind = Kind;
					Sim.Phase = Phase;
					Sim.SpeedScale = SpeedScale;
					Sim.WanderRadius = WanderR;
					AmbientSims.Add(Sim);
					AmbientBounds += Sim.HomeWorldPos;
				};

				if (R.FRand() < FMath::Clamp(InsectDen * 0.22f, 0.0f, 0.7f))
				{
					SpawnOrg(EPWGAmbientKind::Insect, R.FRandRange(9.0f, 15.0f), R.FRandRange(45.0f, 95.0f), R.FRandRange(0.8f, 1.35f));
				}
				if (R.FRand() < FMath::Clamp(FireflyDen * 0.24f, 0.0f, 0.75f))
				{
					const int32 ClusterN = R.RandRange(1, 3);
					for (int32 F = 0; F < ClusterN; ++F)
					{
						SpawnOrg(EPWGAmbientKind::Firefly, R.FRandRange(10.0f, 18.0f), R.FRandRange(55.0f, 120.0f), R.FRandRange(0.6f, 1.1f));
					}
				}
				if (R.FRand() < FMath::Clamp(SporeDen * 0.35f, 0.0f, 0.85f))
				{
					const int32 SporeN = R.RandRange(1, 3);
					for (int32 S = 0; S < SporeN; ++S)
					{
						SpawnOrg(EPWGAmbientKind::Spore, R.FRandRange(7.0f, 14.0f), R.FRandRange(40.0f, 90.0f), R.FRandRange(0.45f, 0.9f));
					}
				}
			}
		}

		// =========================================================================
		// 7. PROCEDURAL SPIDER WEBS (sheltered corners & ceiling recesses)
		// =========================================================================
		if (LivingEnvSettings.SpiderWebs.bEnabled && WebMID)
		{
			const float EffDen = LivingEnvSettings.SpiderWebs.Density * LivingEnvSettings.SpiderWebs.LayerDensity.GetForLayer(Layer);
			if (EffDen > 0.005f)
			{
				const float MinS = LivingEnvSettings.SpiderWebs.SizeRangeCm.GetMin();
				const float MaxS = FMath::Max(MinS, LivingEnvSettings.SpiderWebs.SizeRangeCm.GetMax());

				for (int32 Cell = StepMin; Cell <= StepMax; ++Cell)
				{
					const uint32 Seed = HashCombineFast(static_cast<uint32>(WorldData->Seed), HashCombineFast(static_cast<uint32>(Cell), static_cast<uint32>(Layer) * 103u)) ^ 0x591DE2u;
					FRandomStream R(Seed);
					const float X = (Cell + R.FRand()) * 120.0f;
					float POIFalloff = 1.0f;
					if (!IsValidUndergroundSpot(Layer, X, 0.0f, 40.0f, POIFalloff)) continue;
					if (R.FRand() > FMath::Clamp(EffDen * POIFalloff * 0.28f, 0.0f, 0.85f)) continue;

					const float FloorZ = LayerFloor(Layer, X);
					const float CeilZ = LayerCeiling(Layer, X);
					if (CeilZ - FloorZ < 160.0f) continue;

					const float Size = R.FRandRange(MinS, MaxS);
					const bool bInPlayPlane = (R.FRand() < 0.55f);
					const float Y = bInPlayPlane ? R.FRandRange(PlayYMin + 10.0f, PlayYMax) : (RearWallY(X, CeilZ) - 10.0f);
					const FVector LocalPos(X, Y, CeilZ - Size * 0.44f);
					const float AgeBreak = R.FRandRange(0.08f, 0.52f); // abandoned/incomplete holes
					const float FlipX = R.FRand() < 0.5f ? -1.0f : 1.0f;

					WebTransforms.Add(FTransform(FRotator(0.0f, R.FRandRange(-8.0f, 8.0f), 0.0f), LocalPos, FVector(Size / 100.0f, 1.0f, Size / 100.0f)));
					UPWGLivingEnvSubsystem::AppendCustomData8(WebCD, R.FRandRange(0.0f, 100.0f), AgeBreak, 0.0f, 0.0f, 0.0f, FlipX, Size, ComputeDepthShade(Y, Settings.LaneSpacing));

					FPWGWebSimState Sim;
					Sim.CenterWorldPos = ActorXform.TransformPosition(LocalPos);
					Sim.RadiusCm = Size * 0.5f;
					WebSims.Add(Sim);
					WebBounds += Sim.CenterWorldPos;
				}
			}
		}

		// =========================================================================
		// 8. PROCEDURAL BIOLUMINESCENT FUNGI (clusters + shared pooled lights)
		// =========================================================================
		if (LivingEnvSettings.Fungi.bEnabled)
		{
			const float EffDen = LivingEnvSettings.Fungi.Density * LivingEnvSettings.Fungi.LayerDensity.GetForLayer(Layer);
			if (EffDen > 0.005f)
			{
				UMaterialInstanceDynamic* FungiMID = GetOrCreateMID(
					*FString::Printf(TEXT("Living_Fungi_%d"), Layer),
					[&]() { return Sub->CreateFungiMaterial(this, LivingEnvSettings, Layer); });

				TArray<FTransform> Transforms;
				TArray<float> CD;
				const float MinH = LivingEnvSettings.Fungi.HeightRangeCm.GetMin();
				const float MaxH = FMath::Max(MinH, LivingEnvSettings.Fungi.HeightRangeCm.GetMax());
				const FPWGLivingPalette& Pal = LivingEnvSettings.Fungi.GetPaletteForLayer(Layer);

				for (int32 Cell = StepMin; Cell <= StepMax; ++Cell)
				{
					const uint32 Seed = HashCombineFast(static_cast<uint32>(WorldData->Seed), HashCombineFast(static_cast<uint32>(Cell), static_cast<uint32>(Layer) * 127u)) ^ 0xF06100u;
					FRandomStream R(Seed);
					const float BaseX = (Cell + R.FRand()) * 120.0f;
					const float Cluster = ClusterMask(BaseX, Layer, 521u);
					if (Cluster < 0.42f) continue;

					float POIFalloff = 1.0f;
					if (!IsValidUndergroundSpot(Layer, BaseX, 0.0f, 45.0f, POIFalloff)) continue;
					if (R.FRand() > FMath::Clamp(EffDen * Cluster * POIFalloff * 0.36f, 0.0f, 0.85f)) continue;

					const float FloorZ = LayerFloor(Layer, BaseX);
					const float CeilZ = LayerCeiling(Layer, BaseX);
					if (CeilZ - FloorZ < 130.0f) continue;

					const float BaseY = (R.FRand() < 0.45f) ? (RearWallY(BaseX, FloorZ) - 16.0f) : R.FRandRange(PlayYMin + 12.0f, PlayYMax);
					const int32 ClusterN = R.RandRange(2, FMath::Clamp(LivingEnvSettings.Fungi.MaxClusterSize, 1, 8));
					const float ClusterPhase = R.FRand();

					for (int32 M = 0; M < ClusterN; ++M)
					{
						const float X = BaseX + R.FRandRange(-28.0f, 28.0f);
						const float Y = BaseY + R.FRandRange(-10.0f, 10.0f);
						const float Z = LayerFloor(Layer, X) - 2.0f;
						const float H = R.FRandRange(MinH, MaxH) * (M == 0 ? 1.1f : R.FRandRange(0.55f, 0.95f));
						const float W = H * R.FRandRange(0.75f, 1.25f);

						Transforms.Add(FTransform(FRotator(0.0f, R.FRandRange(-12.0f, 12.0f), 0.0f), FVector(X, Y, Z), FVector(W / 100.0f, 1.0f, H / 100.0f)));
						UPWGLivingEnvSubsystem::AppendCustomData8(CD,
							R.FRandRange(0.0f, 100.0f), 1.0f, R.FRandRange(-1.0f, 1.0f),
							ClusterPhase + R.FRandRange(-0.1f, 0.1f), R.FRandRange(0.7f, 1.25f), R.FRandRange(-0.55f, 0.55f),
							H, ComputeDepthShade(Y, Settings.LaneSpacing));
					}

					// One shared light anchor per fungi cluster (never per mushroom)
					FPWGFungiLightAnchor Anchor;
					Anchor.WorldPos = ActorXform.TransformPosition(FVector(BaseX, BaseY, FloorZ + 18.0f));
					Anchor.GlowColor = Pal.AccentColor;
					Anchor.Weight = FMath::Clamp(static_cast<float>(ClusterN) / 4.0f, 0.55f, 1.25f);
					Anchor.Phase = ClusterPhase;
					FungiLightAnchors.Add(Anchor);
					FungiLightBounds += Anchor.WorldPos;
				}
				CreateHISM(UPWGLivingEnvSubsystem::GetOrCreateFungiMesh(), FungiMID, TEXT("PWGLivingFungi"), Transforms, CD);
			}
		}
	}

	// Register cross-layer simulated batches
	if (!DropTransforms.IsEmpty() && WaterMID)
	{
		UHierarchicalInstancedStaticMeshComponent* DropComp = CreateHISM(UPWGLivingEnvSubsystem::GetOrCreateQuadMesh(), WaterMID, TEXT("PWGLivingWaterDrops"), DropTransforms, DropCD);
		UHierarchicalInstancedStaticMeshComponent* PuddleComp = CreateHISM(UPWGLivingEnvSubsystem::GetOrCreateQuadMesh(), WaterMID, TEXT("PWGLivingWaterPuddles"), PuddleTransforms, PuddleCD);
		if (DropComp)
		{
			const int32 Handle = Sub->RegisterDripPuddleBatch(DropComp, PuddleComp, DropBounds, MoveTemp(DripSims), LivingEnvSettings);
			if (Handle != INDEX_NONE) Saved.LivingEnvSimHandles.Add(Handle);
		}
	}

	if (!AmbientTransforms.IsEmpty() && AmbientMID)
	{
		if (UHierarchicalInstancedStaticMeshComponent* AmbComp = CreateHISM(UPWGLivingEnvSubsystem::GetOrCreateQuadMesh(), AmbientMID, TEXT("PWGLivingAmbientLife"), AmbientTransforms, AmbientCD))
		{
			const int32 Handle = Sub->RegisterAmbientBatch(AmbComp, AmbientBounds, MoveTemp(AmbientSims), LivingEnvSettings);
			if (Handle != INDEX_NONE) Saved.LivingEnvSimHandles.Add(Handle);
		}
	}

	if (!WebTransforms.IsEmpty() && WebMID)
	{
		if (UHierarchicalInstancedStaticMeshComponent* WebComp = CreateHISM(UPWGLivingEnvSubsystem::GetOrCreateWebMesh(), WebMID, TEXT("PWGLivingSpiderWebs"), WebTransforms, WebCD))
		{
			const int32 Handle = Sub->RegisterWebBatch(WebComp, WebBounds, MoveTemp(WebSims), LivingEnvSettings);
			if (Handle != INDEX_NONE) Saved.LivingEnvSimHandles.Add(Handle);
		}
	}

	if (!FungiLightAnchors.IsEmpty())
	{
		const int32 Handle = Sub->RegisterFungiLightBatch(FungiLightBounds, MoveTemp(FungiLightAnchors), LivingEnvSettings);
		if (Handle != INDEX_NONE) Saved.LivingEnvSimHandles.Add(Handle);
	}
}
