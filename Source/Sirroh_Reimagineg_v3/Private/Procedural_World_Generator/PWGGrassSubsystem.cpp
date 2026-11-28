#include "Procedural_World_Generator/PWGGrassSubsystem.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "MeshDescriptionBuilder.h"
#include "Misc/PackageName.h"
#include "StaticMeshAttributes.h"

namespace
{
	const TCHAR* GrassMaterialPath = TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/M_PWGv2_ProceduralGrass.M_PWGv2_ProceduralGrass");
	constexpr float PhysicsScanIntervalSeconds = 0.08f;
	constexpr float SleepBendSq = 0.000025f;
	constexpr float SleepVelSq = 0.0004f;
}

UStaticMesh* UPWGGrassSubsystem::GetOrCreateBladeMesh()
{
	static TWeakObjectPtr<UStaticMesh> SharedBladeMesh;
	if (SharedBladeMesh.IsValid())
	{
		return SharedBladeMesh.Get();
	}

	// Build a tapered 2D vertical ribbon (6 vertical segments, pointed tip, 11 triangles).
	// Unit dimensions: base width = 100 cm (-50..+50 X), height = 100 cm (0..100 Z).
	// UV.y = 0 at root, 1 at tip so shader curvature, wind, bend, and root AO read UV.y directly.
	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();

	FMeshDescriptionBuilder Builder;
	Builder.SetMeshDescription(&Description);
	Builder.SetNumUVLayers(1);
	const FPolygonGroupID Group = Builder.AppendPolygonGroup(TEXT("ProceduralGrass"));

	constexpr int32 VerticalSegments = 6;
	FVertexID LeftVerts[VerticalSegments];
	FVertexID RightVerts[VerticalSegments];

	for (int32 Row = 0; Row < VerticalSegments; ++Row)
	{
		const float Alpha = static_cast<float>(Row) / static_cast<float>(VerticalSegments);
		const float HalfWidth = FMath::Max(12.0f, 50.0f * FMath::Pow(1.0f - Alpha, 0.72f));
		const float Z = Alpha * 100.0f;
		LeftVerts[Row] = Builder.AppendVertex(FVector(-HalfWidth, 0.0f, Z));
		RightVerts[Row] = Builder.AppendVertex(FVector(HalfWidth, 0.0f, Z));
	}
	const FVertexID TipVert = Builder.AppendVertex(FVector(0.0f, 0.0f, 100.0f));

	auto MakeVertInstance = [&](FVertexID Vertex, const FVector2D& UV)
	{
		const FVertexInstanceID Instance = Builder.AppendInstance(Vertex);
		Builder.SetInstanceUV(Instance, UV);
		Builder.SetInstanceTangentSpace(Instance, -FVector::YAxisVector, FVector::XAxisVector, 1.0f);
		Builder.SetInstanceColor(Instance, FVector4f(1.0f, 1.0f, 1.0f, 1.0f));
		return Instance;
	};

	for (int32 Row = 0; Row < VerticalSegments - 1; ++Row)
	{
		const float V0 = static_cast<float>(Row) / static_cast<float>(VerticalSegments);
		const float V1 = static_cast<float>(Row + 1) / static_cast<float>(VerticalSegments);

		const FVertexInstanceID LB = MakeVertInstance(LeftVerts[Row], FVector2D(0.0f, V0));
		const FVertexInstanceID RB = MakeVertInstance(RightVerts[Row], FVector2D(1.0f, V0));
		const FVertexInstanceID RT = MakeVertInstance(RightVerts[Row + 1], FVector2D(1.0f, V1));
		Builder.AppendTriangle(LB, RB, RT, Group);

		const FVertexInstanceID LB2 = MakeVertInstance(LeftVerts[Row], FVector2D(0.0f, V0));
		const FVertexInstanceID RT2 = MakeVertInstance(RightVerts[Row + 1], FVector2D(1.0f, V1));
		const FVertexInstanceID LT = MakeVertInstance(LeftVerts[Row + 1], FVector2D(0.0f, V1));
		Builder.AppendTriangle(LB2, RT2, LT, Group);
	}

	// Pointed tip triangle
	{
		const float VBase = static_cast<float>(VerticalSegments - 1) / static_cast<float>(VerticalSegments);
		const FVertexInstanceID LB = MakeVertInstance(LeftVerts[VerticalSegments - 1], FVector2D(0.0f, VBase));
		const FVertexInstanceID RB = MakeVertInstance(RightVerts[VerticalSegments - 1], FVector2D(1.0f, VBase));
		const FVertexInstanceID Tip = MakeVertInstance(TipVert, FVector2D(0.5f, 1.0f));
		Builder.AppendTriangle(LB, RB, Tip, Group);
	}

	UStaticMesh* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), TEXT("PWGv2_ProceduralGrassRibbon"), RF_Transient);
	Mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr, TEXT("ProceduralGrass")));

	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bMarkPackageDirty = false;
	Params.bBuildSimpleCollision = false;
	Params.bFastBuild = true;
	Params.bAllowCpuAccess = false;

	TArray<const FMeshDescription*> Descriptions;
	Descriptions.Add(&Description);
	if (!Mesh->BuildFromMeshDescriptions(Descriptions, Params))
	{
		return nullptr;
	}

	// Pad bounds slightly so WPO wind/bend never causes premature frustum culling.
	Mesh->SetPositiveBoundsExtension(FVector(75.0f, 35.0f, 35.0f));
	Mesh->SetNegativeBoundsExtension(FVector(75.0f, 35.0f, 20.0f));
	Mesh->CalculateExtendedBounds();

	SharedBladeMesh = Mesh;
	return Mesh;
}

bool UPWGGrassSubsystem::ExtractPaletteFromAtlas(
	const TSoftObjectPtr<UTexture2D>& AtlasTexture,
	const FVector4& UVRect,
	const FLinearColor& Tint,
	FPWGGrassPalette& OutPalette)
{
	if (AtlasTexture.IsNull())
	{
		return false;
	}

	static TMap<FString, FPWGGrassPalette> CachedPalettes;
	FString ObjectPath = AtlasTexture.ToString();
	if (!ObjectPath.IsEmpty() && !ObjectPath.Contains(TEXT(".")))
	{
		ObjectPath += TEXT(".") + FPackageName::GetShortName(ObjectPath);
	}
	const FString CacheKey = FString::Printf(TEXT("%s|%.3f,%.3f,%.3f,%.3f|%.3f,%.3f,%.3f"),
		*ObjectPath, UVRect.X, UVRect.Y, UVRect.Z, UVRect.W, Tint.R, Tint.G, Tint.B);
	if (const FPWGGrassPalette* Cached = CachedPalettes.Find(CacheKey))
	{
		OutPalette = *Cached;
		return true;
	}

	UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *ObjectPath);
	if (!Texture)
	{
		return false;
	}

	struct FSampleColor
	{
		float Lum;
		FLinearColor Color;
	};
	TArray<FSampleColor> Samples;

#if WITH_EDITOR
	if (Texture->Source.IsValid())
	{
		const int32 Width = Texture->Source.GetSizeX();
		const int32 Height = Texture->Source.GetSizeY();
		const ETextureSourceFormat Format = Texture->Source.GetFormat();
		TArray64<uint8> RawData;
		if (Width > 0 && Height > 0 && Texture->Source.GetMipData(RawData, 0))
		{
			const int32 X0 = FMath::Clamp(FMath::FloorToInt(UVRect.X * Width), 0, Width - 1);
			const int32 X1 = FMath::Clamp(FMath::CeilToInt(UVRect.Z * Width), X0 + 1, Width);
			const int32 Y0 = FMath::Clamp(FMath::FloorToInt(UVRect.Y * Height), 0, Height - 1);
			const int32 Y1 = FMath::Clamp(FMath::CeilToInt(UVRect.W * Height), Y0 + 1, Height);
			const bool bSRGB = Texture->SRGB;

			for (int32 Y = Y0; Y < Y1; ++Y)
			{
				for (int32 X = X0; X < X1; ++X)
				{
					FLinearColor LinearCol = FLinearColor::Black;
					float Alpha = 0.0f;

					if (Format == TSF_BGRA8)
					{
						const int64 Offset = (static_cast<int64>(Y) * Width + X) * 4;
						if (Offset + 3 >= RawData.Num())
						{
							continue;
						}
						const FColor Pixel(RawData[Offset + 2], RawData[Offset + 1], RawData[Offset + 0], RawData[Offset + 3]);
						Alpha = Pixel.A / 255.0f;
						LinearCol = bSRGB ? FLinearColor::FromSRGBColor(Pixel) : Pixel.ReinterpretAsLinear();
					}
					else if (Format == TSF_RGBA16)
					{
						const int64 Offset = (static_cast<int64>(Y) * Width + X) * 8;
						if (Offset + 7 >= RawData.Num())
						{
							continue;
						}
						const uint16* P = reinterpret_cast<const uint16*>(RawData.GetData() + Offset);
						Alpha = P[3] / 65535.0f;
						LinearCol = FLinearColor(P[0] / 65535.0f, P[1] / 65535.0f, P[2] / 65535.0f, Alpha);
					}
					else
					{
						continue;
					}

					if (Alpha > 0.5f)
					{
						LinearCol *= Tint;
						LinearCol.A = 1.0f;
						const float Lum = LinearCol.GetLuminance();
						Samples.Add({Lum, LinearCol});
					}
				}
			}
		}
	}
#endif

	if (Samples.IsEmpty())
	{
		return false;
	}

	Samples.Sort([](const FSampleColor& A, const FSampleColor& B) { return A.Lum < B.Lum; });

	auto AvgBand = [&](float LoFrac, float HiFrac) -> FLinearColor
	{
		const int32 N = Samples.Num();
		const int32 StartIdx = FMath::Clamp(FMath::FloorToInt(N * LoFrac), 0, N - 1);
		const int32 EndIdx = FMath::Clamp(FMath::CeilToInt(N * HiFrac), StartIdx + 1, N);
		FLinearColor Sum(0.0f, 0.0f, 0.0f, 0.0f);
		for (int32 I = StartIdx; I < EndIdx; ++I)
		{
			Sum += Samples[I].Color;
		}
		FLinearColor Avg = Sum / static_cast<float>(EndIdx - StartIdx);
		Avg.A = 1.0f;
		return Avg;
	};

	const FLinearColor DarkAvg = AvgBand(0.0f, 0.30f);
	const FLinearColor MidAvg = AvgBand(0.30f, 0.72f);
	const FLinearColor TipAvg = AvgBand(0.72f, 1.0f);

	// Ground root slightly darker than mid-blade for crisp silhouette contrast while preserving exact biome hue.
	FPWGGrassPalette Extracted;
	Extracted.BaseColor = FLinearColor(DarkAvg.R * 0.58f, DarkAvg.G * 0.58f, DarkAvg.B * 0.58f, 1.0f);
	Extracted.MidColor = MidAvg;
	Extracted.TipColor = TipAvg;
	Extracted.ColorVariation = 0.20f;

	CachedPalettes.Add(CacheKey, Extracted);
	OutPalette = Extracted;
	return true;
}

UMaterialInterface* UPWGGrassSubsystem::GetBaseGrassMaterial()
{
	if (!CachedBaseMaterial)
	{
		CachedBaseMaterial = LoadObject<UMaterialInterface>(nullptr, GrassMaterialPath);
	}
	return CachedBaseMaterial;
}

UMaterialInstanceDynamic* UPWGGrassSubsystem::CreateGrassMaterial(
	UObject* Outer,
	const FPWGv2GrassSettings& Settings,
	const FPWGGrassPalette& Palette,
	float WindMultiplier)
{
	UMaterialInterface* Base = GetBaseGrassMaterial();
	if (!Base)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer ? Outer : this);
	ApplySettingsToMaterial(MID, Settings, Palette, WindMultiplier);
	return MID;
}

void UPWGGrassSubsystem::ApplySettingsToMaterial(
	UMaterialInstanceDynamic* MID,
	const FPWGv2GrassSettings& Settings,
	const FPWGGrassPalette& Palette,
	float WindMultiplier)
{
	if (!MID)
	{
		return;
	}
	MID->SetVectorParameterValue(TEXT("BaseColor_Param"), Palette.BaseColor);
	MID->SetVectorParameterValue(TEXT("MidColor"), Palette.MidColor);
	MID->SetVectorParameterValue(TEXT("TipColor"), Palette.TipColor);
	MID->SetScalarParameterValue(TEXT("ColorVariation"), FMath::Clamp(Palette.ColorVariation, 0.0f, 0.6f));
	MID->SetScalarParameterValue(TEXT("Curvature"), FMath::Max(0.0f, Settings.Curvature));
	MID->SetScalarParameterValue(TEXT("WindStrength"), FMath::Max(0.0f, Settings.WindStrength * WindMultiplier));
	MID->SetScalarParameterValue(TEXT("WindSpeed"), FMath::Max(0.05f, Settings.WindSpeed));
	MID->SetScalarParameterValue(TEXT("Flexibility"), FMath::Max(0.05f, Settings.Flexibility));
	MID->SetScalarParameterValue(TEXT("PixelSizeCm"), FMath::Max(0.0f, Settings.PixelSizeCm));
}

void UPWGGrassSubsystem::PopulateBladeCustomData(
	TArray<float>& OutCustomData,
	float Phase,
	float RestLean,
	float ShadeVar,
	float BladeFlex,
	float BladeHeightCm,
	float DepthShade)
{
	OutCustomData.Add(Phase);
	OutCustomData.Add(RestLean);
	OutCustomData.Add(ShadeVar);
	OutCustomData.Add(BladeFlex);
	OutCustomData.Add(0.0f); // DynamicBendX
	OutCustomData.Add(0.0f); // DynamicBendY
	OutCustomData.Add(BladeHeightCm);
	OutCustomData.Add(DepthShade);
}

int32 UPWGGrassSubsystem::RegisterBatch(
	UHierarchicalInstancedStaticMeshComponent* Component,
	const FBox& WorldBounds,
	TArray<FPWGGrassBladeSim>&& Blades,
	const FPWGv2GrassSettings& Settings)
{
	if (!IsValid(Component) || Blades.IsEmpty())
	{
		return INDEX_NONE;
	}

	const int32 Handle = NextHandle++;
	FBatchRecord& Record = Batches.Add(Handle);
	Record.Handle = Handle;
	Record.Component = Component;
	Record.WorldBounds = WorldBounds;
	Record.RecoverySpeed = FMath::Max(0.5f, Settings.RecoverySpeed);
	Record.InteractionRadius = FMath::Max(20.0f, Settings.InteractionRadiusCm);
	Record.MaxBendStrength = FMath::Max(0.1f, Settings.MaxBendStrength);
	Record.GlobalFlexibility = FMath::Max(0.05f, Settings.Flexibility);
	Record.Blades = MoveTemp(Blades);
	return Handle;
}

void UPWGGrassSubsystem::UnregisterBatch(int32 Handle)
{
	if (Handle != INDEX_NONE)
	{
		Batches.Remove(Handle);
	}
}

void UPWGGrassSubsystem::UpdateBatchSettings(int32 Handle, const FPWGv2GrassSettings& Settings)
{
	if (FBatchRecord* Record = Batches.Find(Handle))
	{
		Record->RecoverySpeed = FMath::Max(0.5f, Settings.RecoverySpeed);
		Record->InteractionRadius = FMath::Max(20.0f, Settings.InteractionRadiusCm);
		Record->MaxBendStrength = FMath::Max(0.1f, Settings.MaxBendStrength);
		Record->GlobalFlexibility = FMath::Max(0.05f, Settings.Flexibility);
	}
}

int32 UPWGGrassSubsystem::RegisterExclusionBox(const FBox& WorldBox)
{
	if (!WorldBox.IsValid)
	{
		return INDEX_NONE;
	}
	const int32 Handle = NextHandle++;
	ExclusionBoxes.Add(Handle, WorldBox);
	return Handle;
}

void UPWGGrassSubsystem::UnregisterExclusionBox(int32 Handle)
{
	if (Handle != INDEX_NONE)
	{
		ExclusionBoxes.Remove(Handle);
	}
}

bool UPWGGrassSubsystem::IsExcluded(const FVector& WorldPoint) const
{
	for (const auto& Pair : ExclusionBoxes)
	{
		if (Pair.Value.IsInsideOrOn(WorldPoint))
		{
			return true;
		}
	}
	return false;
}

void UPWGGrassSubsystem::Deinitialize()
{
	Batches.Reset();
	ExclusionBoxes.Reset();
	PrevActorPositions.Reset();
	TrackedPhysicsPrimitives.Reset();
	CachedBaseMaterial = nullptr;
	Super::Deinitialize();
}

TStatId UPWGGrassSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UPWGGrassSubsystem, STATGROUP_Tickables);
}

bool UPWGGrassSubsystem::IsTickable() const
{
	const UWorld* World = GetWorld();
	return World && World->IsGameWorld() && !Batches.IsEmpty();
}

void UPWGGrassSubsystem::RefreshPhysicsInteractors(const TArray<FVector>& PlayerPositions)
{
	UWorld* World = GetWorld();
	if (!World || PlayerPositions.IsEmpty())
	{
		TrackedPhysicsPrimitives.Reset();
		return;
	}

	TSet<UPrimitiveComponent*> UniquePrimitives;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	const FCollisionShape QueryBox = FCollisionShape::MakeBox(FVector(650.0f, 260.0f, 350.0f));
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PWGGrassPhysicsOverlap), false);

	for (const FVector& Center : PlayerPositions)
	{
		TArray<FOverlapResult> Overlaps;
		if (World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, ObjParams, QueryBox, QueryParams))
		{
			for (const FOverlapResult& Hit : Overlaps)
			{
				UPrimitiveComponent* Comp = Hit.GetComponent();
				if (IsValid(Comp) && Comp->IsSimulatingPhysics() && !Cast<APawn>(Comp->GetOwner()))
				{
					UniquePrimitives.Add(Comp);
				}
			}
		}
	}

	TrackedPhysicsPrimitives.Reset(UniquePrimitives.Num());
	for (UPrimitiveComponent* Comp : UniquePrimitives)
	{
		TrackedPhysicsPrimitives.Add(Comp);
	}
}

void UPWGGrassSubsystem::GatherInteractors(float DeltaTime, TArray<FInteractor>& OutInteractors)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float InvDt = 1.0f / FMath::Max(DeltaTime, 0.001f);
	TArray<FVector> PlayerPositions;

	// Cooperative multiplayer: track every active pawn in the world (local & remote players, NPCs).
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* Pawn = *It;
		if (!IsValid(Pawn) || Pawn->IsHidden())
		{
			continue;
		}
		const FVector Loc = Pawn->GetActorLocation();
		PlayerPositions.Add(Loc);

		FVector Vel = Pawn->GetVelocity();
		if (const FVector* Prev = PrevActorPositions.Find(Pawn))
		{
			const FVector DeltaVel = (Loc - *Prev) * InvDt;
			if (Vel.SizeSquared2D() < DeltaVel.SizeSquared2D() && DeltaVel.SizeSquared() < 4000.0f * 4000.0f)
			{
				Vel = DeltaVel;
			}
		}
		PrevActorPositions.Add(Pawn, Loc);

		FInteractor Entry;
		Entry.Position = Loc;
		Entry.Velocity = Vel;
		Entry.Speed = Vel.Size2D();
		Entry.Radius = 45.0f;
		OutInteractors.Add(Entry);
	}

	// Clean stale actor entries occasionally.
	if (PrevActorPositions.Num() > 64)
	{
		for (auto It = PrevActorPositions.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}

	// Periodically refresh nearby simulating physics bodies around active players.
	PhysicsScanAccumulator += DeltaTime;
	if (PhysicsScanAccumulator >= PhysicsScanIntervalSeconds)
	{
		PhysicsScanAccumulator = 0.0f;
		RefreshPhysicsInteractors(PlayerPositions);
	}

	for (int32 I = TrackedPhysicsPrimitives.Num() - 1; I >= 0; --I)
	{
		UPrimitiveComponent* Comp = TrackedPhysicsPrimitives[I].Get();
		if (!IsValid(Comp) || !Comp->IsSimulatingPhysics())
		{
			TrackedPhysicsPrimitives.RemoveAtSwap(I);
			continue;
		}
		const FVector Vel = Comp->GetPhysicsLinearVelocity();
		const float Speed = Vel.Size();
		if (Speed < 12.0f)
		{
			continue;
		}
		FInteractor Entry;
		Entry.Position = Comp->Bounds.Origin;
		Entry.Velocity = Vel;
		Entry.Speed = Speed;
		Entry.Radius = FMath::Clamp(Comp->Bounds.SphereRadius, 24.0f, 150.0f);
		OutInteractors.Add(Entry);
	}
}

void UPWGGrassSubsystem::Tick(float DeltaTime)
{
	const float Dt = FMath::Clamp(DeltaTime, 0.001f, 0.05f);

	TArray<FInteractor> Interactors;
	GatherInteractors(Dt, Interactors);

	for (auto It = Batches.CreateIterator(); It; ++It)
	{
		FBatchRecord& Batch = It.Value();
		UHierarchicalInstancedStaticMeshComponent* HISM = Batch.Component.Get();
		if (!IsValid(HISM))
		{
			It.RemoveCurrent();
			continue;
		}

		// Filter interactors whose influence overlaps this batch's world bounds.
		TArray<const FInteractor*, TInlineAllocator<8>> LocalInteractors;
		if (HISM->IsVisible() && !Interactors.IsEmpty())
		{
			const FBox QueryBounds = Batch.WorldBounds.ExpandBy(Batch.InteractionRadius + 150.0f);
			for (const FInteractor& Interactor : Interactors)
			{
				if (QueryBounds.IsInsideOrOn(Interactor.Position))
				{
					LocalInteractors.Add(&Interactor);
				}
			}
		}

		if (LocalInteractors.IsEmpty() && Batch.ActiveIndices.IsEmpty())
		{
			continue;
		}

		// Apply directional bend forces from nearby interactors.
		if (!LocalInteractors.IsEmpty())
		{
			const int32 BladeCount = Batch.Blades.Num();
			for (int32 Idx = 0; Idx < BladeCount; ++Idx)
			{
				FPWGGrassBladeSim& Blade = Batch.Blades[Idx];
				FVector2D TotalImpulse = FVector2D::ZeroVector;
				bool bTouched = false;

				for (const FInteractor* Interactor : LocalInteractors)
				{
					const float EffectiveRadius = Batch.InteractionRadius + Interactor->Radius;
					const FVector Delta = Blade.WorldPos - Interactor->Position;

					// Vertical overlap check: interactor must be near the blade's height band.
					if (Delta.Z < -140.0f || Delta.Z > 110.0f)
					{
						continue;
					}

					const float DistSq2D = Delta.X * Delta.X + Delta.Y * Delta.Y;
					if (DistSq2D >= EffectiveRadius * EffectiveRadius)
					{
						continue;
					}

					const float Dist = FMath::Sqrt(DistSq2D);
					const float Falloff = 1.0f - (Dist / EffectiveRadius);
					const float Weight = Falloff * Falloff;

					// Blend radial parting direction with movement direction based on speed.
					FVector2D RadialDir = Dist > 1.0f
						? FVector2D(Delta.X / Dist, Delta.Y / Dist)
						: FVector2D(Blade.Phase >= 0.5f ? 1.0f : -1.0f, 0.0f);

					const float SpeedAlpha = FMath::Clamp(Interactor->Speed / 420.0f, 0.18f, 2.0f);
					FVector2D PushDir = RadialDir;
					if (Interactor->Speed > 25.0f)
					{
						const FVector2D MoveDir = FVector2D(Interactor->Velocity.X, Interactor->Velocity.Y).GetSafeNormal();
						const float MoveWeight = FMath::Clamp(Interactor->Speed / 300.0f, 0.0f, 0.72f);
						PushDir = (RadialDir * (1.0f - MoveWeight) + MoveDir * MoveWeight).GetSafeNormal();
					}

					const float Strength = Weight * SpeedAlpha * Blade.Flexibility * Batch.GlobalFlexibility;
					TotalImpulse += PushDir * Strength;
					bTouched = true;
				}

				if (bTouched)
				{
					// Drive bend smoothly toward target push so fast actors give crisp whip reaction.
					const FVector2D TargetBend = TotalImpulse.GetClampedToMaxSize(Batch.MaxBendStrength);
					const FVector2D Diff = TargetBend - Blade.Bend;
					Blade.Velocity += Diff * (16.0f * Dt);
					if (!Blade.bActive)
					{
						Blade.bActive = true;
						Batch.ActiveIndices.Add(Idx);
					}
				}
			}
		}

		// Integrate spring-damper recovery and write selective CustomData updates.
		bool bDirty = false;
		for (int32 A = Batch.ActiveIndices.Num() - 1; A >= 0; --A)
		{
			const int32 Idx = Batch.ActiveIndices[A];
			FPWGGrassBladeSim& Blade = Batch.Blades[Idx];

			// Slight per-blade frequency jitter keeps recovery organic and unsynchronized.
			const float Omega = Batch.RecoverySpeed * (0.82f + 0.36f * Blade.Phase);
			const float Damping = 2.0f * 0.68f * Omega;
			const FVector2D Accel = (-Omega * Omega) * Blade.Bend - Damping * Blade.Velocity;
			Blade.Velocity += Accel * Dt;
			Blade.Bend += Blade.Velocity * Dt;

			const float MaxSq = Batch.MaxBendStrength * Batch.MaxBendStrength;
			if (Blade.Bend.SizeSquared() > MaxSq)
			{
				Blade.Bend = Blade.Bend.GetSafeNormal() * Batch.MaxBendStrength;
				Blade.Velocity *= 0.5f;
			}

			if (Blade.Bend.SizeSquared() < SleepBendSq && Blade.Velocity.SizeSquared() < SleepVelSq)
			{
				Blade.Bend = FVector2D::ZeroVector;
				Blade.Velocity = FVector2D::ZeroVector;
				Blade.bActive = false;
				Batch.ActiveIndices.RemoveAtSwap(A);
			}

			HISM->SetCustomDataValue(Idx, 4, Blade.Bend.X, false);
			HISM->SetCustomDataValue(Idx, 5, Blade.Bend.Y, false);
			bDirty = true;
		}

		if (bDirty)
		{
			HISM->MarkRenderStateDirty();
		}
	}
}
