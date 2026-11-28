#include "Procedural_World_Generator/PWGLivingEnvSubsystem.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "MeshDescriptionBuilder.h"
#include "StaticMeshAttributes.h"

namespace
{
	const TCHAR* RootMaterialPath = TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/LivingEnv/M_PWGv2_HangingRoot.M_PWGv2_HangingRoot");
	const TCHAR* ErosionMaterialPath = TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/LivingEnv/M_PWGv2_TerrainErosion.M_PWGv2_TerrainErosion");
	const TCHAR* MossMaterialPath = TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/LivingEnv/M_PWGv2_ProceduralMoss.M_PWGv2_ProceduralMoss");
	const TCHAR* FormationMaterialPath = TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/LivingEnv/M_PWGv2_GeologicalFormation.M_PWGv2_GeologicalFormation");
	const TCHAR* WaterDripMaterialPath = TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/LivingEnv/M_PWGv2_WaterDripPuddle.M_PWGv2_WaterDripPuddle");
	const TCHAR* AmbientMaterialPath = TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/LivingEnv/M_PWGv2_AmbientOrganism.M_PWGv2_AmbientOrganism");
	const TCHAR* WebMaterialPath = TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/LivingEnv/M_PWGv2_SpiderWeb.M_PWGv2_SpiderWeb");
	const TCHAR* FungiMaterialPath = TEXT("/Game/Systems/Procedural_World_Generator/PWG_v2/LivingEnv/M_PWGv2_BiolumFungi.M_PWGv2_BiolumFungi");

	constexpr float PhysicsScanIntervalSeconds = 0.10f;
	constexpr float SleepSq = 0.00004f;

	UStaticMesh* BuildStaticMeshFromDescription(FMeshDescription& Desc, const TCHAR* Name, const FName& SlotName, const FVector& BoundsPad)
	{
		UStaticMesh* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), Name, RF_Transient);
		Mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr, SlotName));

		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bMarkPackageDirty = false;
		Params.bBuildSimpleCollision = false;
		Params.bFastBuild = true;
		Params.bAllowCpuAccess = false;

		TArray<const FMeshDescription*> Descriptions;
		Descriptions.Add(&Desc);
		if (!Mesh->BuildFromMeshDescriptions(Descriptions, Params))
		{
			return nullptr;
		}

		Mesh->SetPositiveBoundsExtension(BoundsPad);
		Mesh->SetNegativeBoundsExtension(BoundsPad);
		Mesh->CalculateExtendedBounds();
		return Mesh;
	}

	UStaticMesh* BuildUnitCardMesh(const TCHAR* Name, float MinZ, float MaxZ, const FVector& BoundsPad)
	{
		FMeshDescription Desc;
		FStaticMeshAttributes Attrs(Desc);
		Attrs.Register();

		FMeshDescriptionBuilder Builder;
		Builder.SetMeshDescription(&Desc);
		Builder.SetNumUVLayers(1);
		const FPolygonGroupID Group = Builder.AppendPolygonGroup(TEXT("LivingEnvCard"));

		const FVertexID V0 = Builder.AppendVertex(FVector(-50.0f, 0.0f, MinZ));
		const FVertexID V1 = Builder.AppendVertex(FVector(50.0f, 0.0f, MinZ));
		const FVertexID V2 = Builder.AppendVertex(FVector(50.0f, 0.0f, MaxZ));
		const FVertexID V3 = Builder.AppendVertex(FVector(-50.0f, 0.0f, MaxZ));

		auto Inst = [&](FVertexID V, const FVector2D& UV)
		{
			const FVertexInstanceID I = Builder.AppendInstance(V);
			Builder.SetInstanceUV(I, UV);
			Builder.SetInstanceTangentSpace(I, -FVector::YAxisVector, FVector::XAxisVector, 1.0f);
			Builder.SetInstanceColor(I, FVector4f(1.0f, 1.0f, 1.0f, 1.0f));
			return I;
		};

		Builder.AppendTriangle(Inst(V0, FVector2D(0.0f, 0.0f)), Inst(V1, FVector2D(1.0f, 0.0f)), Inst(V2, FVector2D(1.0f, 1.0f)), Group);
		Builder.AppendTriangle(Inst(V0, FVector2D(0.0f, 0.0f)), Inst(V2, FVector2D(1.0f, 1.0f)), Inst(V3, FVector2D(0.0f, 1.0f)), Group);

		return BuildStaticMeshFromDescription(Desc, Name, TEXT("LivingEnvCard"), BoundsPad);
	}
}

void UPWGLivingEnvSubsystem::AppendCustomData8(TArray<float>& Out, float D0, float D1, float D2, float D3, float D4, float D5, float D6, float D7)
{
	Out.Add(D0);
	Out.Add(D1);
	Out.Add(D2);
	Out.Add(D3);
	Out.Add(D4);
	Out.Add(D5);
	Out.Add(D6);
	Out.Add(D7);
}

UStaticMesh* UPWGLivingEnvSubsystem::GetOrCreateRootMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (Cached.IsValid())
	{
		return Cached.Get();
	}

	// Hanging tapered 2D organic ribbon: anchor at Z=0 (UV.y=0), hangs down to Z=-100 (UV.y=1).
	// 8 vertical segments with subtle organic knobbiness and natural tapering to a fine tip.
	FMeshDescription Desc;
	FStaticMeshAttributes Attrs(Desc);
	Attrs.Register();

	FMeshDescriptionBuilder Builder;
	Builder.SetMeshDescription(&Desc);
	Builder.SetNumUVLayers(1);
	const FPolygonGroupID Group = Builder.AppendPolygonGroup(TEXT("HangingRoot"));

	constexpr int32 Segs = 8;
	FVertexID LeftV[Segs];
	FVertexID RightV[Segs];

	for (int32 R = 0; R < Segs; ++R)
	{
		const float A = static_cast<float>(R) / static_cast<float>(Segs);
		const float Taper = FMath::Pow(1.0f - A, 0.78f);
		const float Knot = 1.0f + 0.14f * FMath::Sin(A * 11.5f);
		const float HalfW = FMath::Max(6.0f, 50.0f * Taper * Knot);
		const float CenterX = 9.0f * FMath::Sin(A * 5.2f) * A;
		const float Z = -A * 100.0f;
		LeftV[R] = Builder.AppendVertex(FVector(CenterX - HalfW, 0.0f, Z));
		RightV[R] = Builder.AppendVertex(FVector(CenterX + HalfW, 0.0f, Z));
	}
	const FVertexID TipV = Builder.AppendVertex(FVector(6.0f, 0.0f, -100.0f));

	auto Inst = [&](FVertexID V, const FVector2D& UV)
	{
		const FVertexInstanceID I = Builder.AppendInstance(V);
		Builder.SetInstanceUV(I, UV);
		Builder.SetInstanceTangentSpace(I, -FVector::YAxisVector, FVector::XAxisVector, 1.0f);
		Builder.SetInstanceColor(I, FVector4f(1.0f, 1.0f, 1.0f, 1.0f));
		return I;
	};

	for (int32 R = 0; R < Segs - 1; ++R)
	{
		const float V0 = static_cast<float>(R) / static_cast<float>(Segs);
		const float V1 = static_cast<float>(R + 1) / static_cast<float>(Segs);
		Builder.AppendTriangle(Inst(LeftV[R], FVector2D(0.0f, V0)), Inst(RightV[R], FVector2D(1.0f, V0)), Inst(RightV[R + 1], FVector2D(1.0f, V1)), Group);
		Builder.AppendTriangle(Inst(LeftV[R], FVector2D(0.0f, V0)), Inst(RightV[R + 1], FVector2D(1.0f, V1)), Inst(LeftV[R + 1], FVector2D(0.0f, V1)), Group);
	}
	const float VLast = static_cast<float>(Segs - 1) / static_cast<float>(Segs);
	Builder.AppendTriangle(Inst(LeftV[Segs - 1], FVector2D(0.0f, VLast)), Inst(RightV[Segs - 1], FVector2D(1.0f, VLast)), Inst(TipV, FVector2D(0.5f, 1.0f)), Group);

	UStaticMesh* Mesh = BuildStaticMeshFromDescription(Desc, TEXT("PWGv2_LivingEnv_RootRibbon"), TEXT("HangingRoot"), FVector(95.0f, 45.0f, 45.0f));
	Cached = Mesh;
	return Mesh;
}

UStaticMesh* UPWGLivingEnvSubsystem::GetOrCreateErosionMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (!Cached.IsValid())
	{
		Cached = BuildUnitCardMesh(TEXT("PWGv2_LivingEnv_ErosionCard"), 0.0f, 100.0f, FVector(20.0f, 10.0f, 20.0f));
	}
	return Cached.Get();
}

UStaticMesh* UPWGLivingEnvSubsystem::GetOrCreateMossMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (!Cached.IsValid())
	{
		Cached = BuildUnitCardMesh(TEXT("PWGv2_LivingEnv_MossCard"), 0.0f, 100.0f, FVector(16.0f, 10.0f, 16.0f));
	}
	return Cached.Get();
}

UStaticMesh* UPWGLivingEnvSubsystem::GetOrCreateFormationMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (!Cached.IsValid())
	{
		Cached = BuildUnitCardMesh(TEXT("PWGv2_LivingEnv_FormationCard"), 0.0f, 100.0f, FVector(25.0f, 15.0f, 25.0f));
	}
	return Cached.Get();
}

UStaticMesh* UPWGLivingEnvSubsystem::GetOrCreateQuadMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (!Cached.IsValid())
	{
		// Centered quad with generous bounds extension for animated droplets/insects/fireflies/spores.
		Cached = BuildUnitCardMesh(TEXT("PWGv2_LivingEnv_CenteredQuad"), -50.0f, 50.0f, FVector(220.0f, 80.0f, 650.0f));
	}
	return Cached.Get();
}

UStaticMesh* UPWGLivingEnvSubsystem::GetOrCreateWebMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (!Cached.IsValid())
	{
		Cached = BuildUnitCardMesh(TEXT("PWGv2_LivingEnv_WebCard"), -50.0f, 50.0f, FVector(45.0f, 25.0f, 45.0f));
	}
	return Cached.Get();
}

UStaticMesh* UPWGLivingEnvSubsystem::GetOrCreateFungiMesh()
{
	static TWeakObjectPtr<UStaticMesh> Cached;
	if (!Cached.IsValid())
	{
		Cached = BuildUnitCardMesh(TEXT("PWGv2_LivingEnv_FungiCard"), 0.0f, 100.0f, FVector(20.0f, 12.0f, 20.0f));
	}
	return Cached.Get();
}

UMaterialInterface* UPWGLivingEnvSubsystem::LoadBaseMaterial(const TCHAR* Path)
{
	const FString Key(Path);
	if (TObjectPtr<UMaterialInterface>* Found = CachedBaseMaterials.Find(Key))
	{
		if (IsValid(*Found))
		{
			return Found->Get();
		}
	}
	UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, Path);
	if (Loaded)
	{
		CachedBaseMaterials.Add(Key, Loaded);
	}
	return Loaded;
}

UMaterialInstanceDynamic* UPWGLivingEnvSubsystem::CreateRootMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings, int32 Layer)
{
	UMaterialInterface* Base = LoadBaseMaterial(RootMaterialPath);
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer ? Outer : this);
	const FPWGLivingPalette& Pal = Settings.Roots.GetPaletteForLayer(Layer);
	MID->SetVectorParameterValue(TEXT("BaseColor_Param"), Pal.BaseColor);
	MID->SetVectorParameterValue(TEXT("MidColor_Param"), Pal.MidColor);
	MID->SetVectorParameterValue(TEXT("AccentColor_Param"), Pal.AccentColor);
	MID->SetScalarParameterValue(TEXT("ColorVariation"), Pal.ColorVariation);
	MID->SetScalarParameterValue(TEXT("PixelSizeCm"), Settings.PixelSizeCm);
	MID->SetScalarParameterValue(TEXT("SwayStrength"), Settings.Roots.SwayStrength);
	MID->SetScalarParameterValue(TEXT("SwaySpeed"), Settings.Roots.SwaySpeed);
	MID->SetScalarParameterValue(TEXT("GlobalFlexibility"), Settings.Roots.Flexibility);
	return MID;
}

UMaterialInstanceDynamic* UPWGLivingEnvSubsystem::CreateErosionMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings, int32 Layer)
{
	UMaterialInterface* Base = LoadBaseMaterial(ErosionMaterialPath);
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer ? Outer : this);
	const FPWGLivingPalette& Pal = Settings.Erosion.GetPaletteForLayer(Layer);
	MID->SetVectorParameterValue(TEXT("BaseColor_Param"), Pal.BaseColor);
	MID->SetVectorParameterValue(TEXT("MidColor_Param"), Pal.MidColor);
	MID->SetVectorParameterValue(TEXT("AccentColor_Param"), Pal.AccentColor);
	MID->SetScalarParameterValue(TEXT("ColorVariation"), Pal.ColorVariation);
	MID->SetScalarParameterValue(TEXT("PixelSizeCm"), Settings.PixelSizeCm);
	MID->SetScalarParameterValue(TEXT("StrataStrength"), Settings.Erosion.StrataStrength);
	MID->SetScalarParameterValue(TEXT("CrackStrength"), Settings.Erosion.CrackStrength);
	return MID;
}

UMaterialInstanceDynamic* UPWGLivingEnvSubsystem::CreateMossMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings, int32 Layer)
{
	UMaterialInterface* Base = LoadBaseMaterial(MossMaterialPath);
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer ? Outer : this);
	const FPWGLivingPalette& Pal = Settings.Moss.GetPaletteForLayer(Layer);
	MID->SetVectorParameterValue(TEXT("BaseColor_Param"), Pal.BaseColor);
	MID->SetVectorParameterValue(TEXT("MidColor_Param"), Pal.MidColor);
	MID->SetVectorParameterValue(TEXT("AccentColor_Param"), Pal.AccentColor);
	MID->SetScalarParameterValue(TEXT("ColorVariation"), Pal.ColorVariation);
	MID->SetScalarParameterValue(TEXT("PixelSizeCm"), Settings.PixelSizeCm);
	return MID;
}

UMaterialInstanceDynamic* UPWGLivingEnvSubsystem::CreateFormationMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings, int32 Layer)
{
	UMaterialInterface* Base = LoadBaseMaterial(FormationMaterialPath);
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer ? Outer : this);
	const FPWGLivingPalette& Pal = Settings.Formations.GetPaletteForLayer(Layer);
	MID->SetVectorParameterValue(TEXT("BaseColor_Param"), Pal.BaseColor);
	MID->SetVectorParameterValue(TEXT("MidColor_Param"), Pal.MidColor);
	MID->SetVectorParameterValue(TEXT("AccentColor_Param"), Pal.AccentColor);
	MID->SetScalarParameterValue(TEXT("ColorVariation"), Pal.ColorVariation);
	MID->SetScalarParameterValue(TEXT("PixelSizeCm"), Settings.PixelSizeCm);
	return MID;
}

UMaterialInstanceDynamic* UPWGLivingEnvSubsystem::CreateWaterDripMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings)
{
	UMaterialInterface* Base = LoadBaseMaterial(WaterDripMaterialPath);
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer ? Outer : this);
	MID->SetVectorParameterValue(TEXT("WaterColor_Param"), Settings.WaterDrips.WaterColor);
	MID->SetVectorParameterValue(TEXT("HighlightColor_Param"), Settings.WaterDrips.HighlightColor);
	MID->SetScalarParameterValue(TEXT("PixelSizeCm"), Settings.PixelSizeCm);
	return MID;
}

UMaterialInstanceDynamic* UPWGLivingEnvSubsystem::CreateAmbientMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings)
{
	UMaterialInterface* Base = LoadBaseMaterial(AmbientMaterialPath);
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer ? Outer : this);
	MID->SetVectorParameterValue(TEXT("InsectColor_Param"), Settings.AmbientLife.InsectColor);
	MID->SetVectorParameterValue(TEXT("FireflyColor_Param"), Settings.AmbientLife.FireflyColor);
	MID->SetVectorParameterValue(TEXT("SporeColor_Param"), Settings.AmbientLife.SporeColor);
	MID->SetScalarParameterValue(TEXT("PixelSizeCm"), Settings.PixelSizeCm);
	return MID;
}

UMaterialInstanceDynamic* UPWGLivingEnvSubsystem::CreateWebMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings)
{
	UMaterialInterface* Base = LoadBaseMaterial(WebMaterialPath);
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer ? Outer : this);
	MID->SetVectorParameterValue(TEXT("SilkColor_Param"), Settings.SpiderWebs.SilkColor);
	MID->SetScalarParameterValue(TEXT("SilkOpacity"), FMath::Clamp(Settings.SpiderWebs.SilkColor.A, 0.05f, 1.0f));
	MID->SetScalarParameterValue(TEXT("PixelSizeCm"), Settings.PixelSizeCm);
	return MID;
}

UMaterialInstanceDynamic* UPWGLivingEnvSubsystem::CreateFungiMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings, int32 Layer)
{
	UMaterialInterface* Base = LoadBaseMaterial(FungiMaterialPath);
	if (!Base) return nullptr;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer ? Outer : this);
	const FPWGLivingPalette& Pal = Settings.Fungi.GetPaletteForLayer(Layer);
	MID->SetVectorParameterValue(TEXT("BaseColor_Param"), Pal.BaseColor);
	MID->SetVectorParameterValue(TEXT("MidColor_Param"), Pal.MidColor);
	MID->SetVectorParameterValue(TEXT("GlowColor_Param"), Pal.AccentColor);
	MID->SetScalarParameterValue(TEXT("ColorVariation"), Pal.ColorVariation);
	MID->SetScalarParameterValue(TEXT("EmissiveStrength"), Settings.Fungi.EmissiveStrength);
	MID->SetScalarParameterValue(TEXT("PixelSizeCm"), Settings.PixelSizeCm);
	return MID;
}

int32 UPWGLivingEnvSubsystem::RegisterRootBatch(
	UHierarchicalInstancedStaticMeshComponent* Component,
	const FBox& WorldBounds,
	TArray<FPWGRootSimState>&& Roots,
	const FPWGv2LivingEnvSettings& Settings)
{
	if (!IsValid(Component) || Roots.IsEmpty()) return INDEX_NONE;
	const int32 Handle = NextHandle++;
	FRootBatch& B = RootBatches.Add(Handle);
	B.Component = Component;
	B.WorldBounds = WorldBounds;
	B.RecoverySpeed = FMath::Max(0.5f, Settings.Roots.RecoverySpeed);
	B.InteractionRadius = FMath::Max(30.0f, Settings.Roots.InteractionRadiusCm);
	B.GlobalFlexibility = FMath::Max(0.1f, Settings.Roots.Flexibility);
	B.ActiveRadius = FMath::Max(400.0f, Settings.ActiveSimulationRadiusCm);
	B.Roots = MoveTemp(Roots);
	return Handle;
}

int32 UPWGLivingEnvSubsystem::RegisterDripPuddleBatch(
	UHierarchicalInstancedStaticMeshComponent* DropletComp,
	UHierarchicalInstancedStaticMeshComponent* PuddleComp,
	const FBox& WorldBounds,
	TArray<FPWGDripSimState>&& Drips,
	const FPWGv2LivingEnvSettings& Settings)
{
	if (!IsValid(DropletComp) || Drips.IsEmpty()) return INDEX_NONE;
	const int32 Handle = NextHandle++;
	FDripBatch& B = DripBatches.Add(Handle);
	B.DropletComp = DropletComp;
	B.PuddleComp = PuddleComp;
	B.WorldBounds = WorldBounds;
	B.Gravity = FMath::Max(200.0f, Settings.WaterDrips.GravityCmPerSecSq);
	B.ActiveRadius = FMath::Max(400.0f, Settings.ActiveSimulationRadiusCm);
	B.Drips = MoveTemp(Drips);
	return Handle;
}

int32 UPWGLivingEnvSubsystem::RegisterAmbientBatch(
	UHierarchicalInstancedStaticMeshComponent* Component,
	const FBox& WorldBounds,
	TArray<FPWGAmbientSimState>&& Organisms,
	const FPWGv2LivingEnvSettings& Settings)
{
	if (!IsValid(Component) || Organisms.IsEmpty()) return INDEX_NONE;
	const int32 Handle = NextHandle++;
	FAmbientBatch& B = AmbientBatches.Add(Handle);
	B.Component = Component;
	B.WorldBounds = WorldBounds;
	B.AvoidanceRadius = FMath::Max(30.0f, Settings.AmbientLife.AvoidanceRadiusCm);
	B.ActivitySpeed = FMath::Max(0.2f, Settings.AmbientLife.ActivitySpeed);
	B.ActiveRadius = FMath::Max(400.0f, Settings.ActiveSimulationRadiusCm);
	B.Organisms = MoveTemp(Organisms);
	return Handle;
}

int32 UPWGLivingEnvSubsystem::RegisterWebBatch(
	UHierarchicalInstancedStaticMeshComponent* Component,
	const FBox& WorldBounds,
	TArray<FPWGWebSimState>&& Webs,
	const FPWGv2LivingEnvSettings& Settings)
{
	if (!IsValid(Component) || Webs.IsEmpty()) return INDEX_NONE;
	const int32 Handle = NextHandle++;
	FWebBatch& B = WebBatches.Add(Handle);
	B.Component = Component;
	B.WorldBounds = WorldBounds;
	B.InteractionRadius = FMath::Max(30.0f, Settings.SpiderWebs.InteractionRadiusCm);
	B.BreakSpeed = FMath::Max(50.0f, Settings.SpiderWebs.BreakSpeedThresholdCmPerSec);
	B.bAllowBreakage = Settings.SpiderWebs.bAllowStrandBreakage;
	B.ActiveRadius = FMath::Max(400.0f, Settings.ActiveSimulationRadiusCm);
	B.Webs = MoveTemp(Webs);
	return Handle;
}

int32 UPWGLivingEnvSubsystem::RegisterFungiLightBatch(
	const FBox& WorldBounds,
	TArray<FPWGFungiLightAnchor>&& Anchors,
	const FPWGv2LivingEnvSettings& Settings)
{
	if (Anchors.IsEmpty()) return INDEX_NONE;
	bEnableSharedFungiLights = Settings.Fungi.bEnableSharedPointLights;
	MaxSharedFungiLights = FMath::Clamp(Settings.Fungi.MaxSharedPointLights, 0, 8);
	SharedFungiLightRadius = FMath::Max(50.0f, Settings.Fungi.SharedLightRadiusCm);
	SharedFungiLightIntensity = FMath::Max(0.0f, Settings.Fungi.SharedLightIntensity);

	const int32 Handle = NextHandle++;
	FFungiLightBatch& B = FungiLightBatches.Add(Handle);
	B.WorldBounds = WorldBounds;
	B.Anchors = MoveTemp(Anchors);
	return Handle;
}

void UPWGLivingEnvSubsystem::UnregisterBatch(int32 Handle)
{
	if (Handle == INDEX_NONE) return;
	RootBatches.Remove(Handle);
	DripBatches.Remove(Handle);
	AmbientBatches.Remove(Handle);
	WebBatches.Remove(Handle);
	FungiLightBatches.Remove(Handle);
}

void UPWGLivingEnvSubsystem::Deinitialize()
{
	RootBatches.Reset();
	DripBatches.Reset();
	AmbientBatches.Reset();
	WebBatches.Reset();
	FungiLightBatches.Reset();
	PrevActorPositions.Reset();
	TrackedPhysicsPrimitives.Reset();
	CachedBaseMaterials.Reset();
	SharedFungiLights.Reset();
	if (IsValid(SharedLightHost))
	{
		SharedLightHost->Destroy();
	}
	SharedLightHost = nullptr;
	Super::Deinitialize();
}

TStatId UPWGLivingEnvSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UPWGLivingEnvSubsystem, STATGROUP_Tickables);
}

bool UPWGLivingEnvSubsystem::IsTickable() const
{
	const UWorld* World = GetWorld();
	return World && World->IsGameWorld() &&
		(!RootBatches.IsEmpty() || !DripBatches.IsEmpty() || !AmbientBatches.IsEmpty() || !WebBatches.IsEmpty() || !FungiLightBatches.IsEmpty());
}

void UPWGLivingEnvSubsystem::RefreshPhysicsInteractors(const TArray<FVector>& PlayerPositions)
{
	UWorld* World = GetWorld();
	if (!World || PlayerPositions.IsEmpty())
	{
		TrackedPhysicsPrimitives.Reset();
		return;
	}

	TSet<UPrimitiveComponent*> Unique;
	FCollisionObjectQueryParams ObjParams;
	ObjParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionShape Box = FCollisionShape::MakeBox(FVector(700.0f, 260.0f, 400.0f));
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PWGLivingEnvPhysicsOverlap), false);

	for (const FVector& Center : PlayerPositions)
	{
		TArray<FOverlapResult> Overlaps;
		if (World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, ObjParams, Box, QueryParams))
		{
			for (const FOverlapResult& Hit : Overlaps)
			{
				UPrimitiveComponent* Comp = Hit.GetComponent();
				if (IsValid(Comp) && Comp->IsSimulatingPhysics() && !Cast<APawn>(Comp->GetOwner()))
				{
					Unique.Add(Comp);
				}
			}
		}
	}

	TrackedPhysicsPrimitives.Reset(Unique.Num());
	for (UPrimitiveComponent* Comp : Unique)
	{
		TrackedPhysicsPrimitives.Add(Comp);
	}
}

void UPWGLivingEnvSubsystem::GatherInteractors(float DeltaTime, TArray<FInteractor>& OutInteractors, TArray<FVector>& OutPlayerPositions)
{
	UWorld* World = GetWorld();
	if (!World) return;

	const float InvDt = (DeltaTime > KINDA_SMALL_NUMBER) ? (1.0f / DeltaTime) : 0.0f;
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* Pawn = *It;
		if (!IsValid(Pawn) || Pawn->IsPendingKillPending()) continue;
		const FVector Pos = Pawn->GetActorLocation();
		FVector Vel = Pawn->GetVelocity();
		if (Vel.SizeSquared() < 1.0f)
		{
			if (const FVector* Prev = PrevActorPositions.Find(Pawn))
			{
				Vel = (Pos - *Prev) * InvDt;
			}
		}
		PrevActorPositions.FindOrAdd(Pawn) = Pos;
		OutPlayerPositions.Add(Pos);

		FInteractor Inter;
		Inter.Position = Pos;
		Inter.Velocity = Vel;
		Inter.Speed = Vel.Size();
		Inter.Radius = 48.0f;
		Inter.bIsPlayer = true;
		OutInteractors.Add(Inter);
	}

	PhysicsScanAccumulator += DeltaTime;
	if (PhysicsScanAccumulator >= PhysicsScanIntervalSeconds)
	{
		PhysicsScanAccumulator = 0.0f;
		RefreshPhysicsInteractors(OutPlayerPositions);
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
		if (Vel.SizeSquared() < 25.0f) continue;

		FInteractor Inter;
		Inter.Position = Comp->GetComponentLocation();
		Inter.Velocity = Vel;
		Inter.Speed = Vel.Size();
		Inter.Radius = FMath::Clamp(Comp->Bounds.SphereRadius * 0.75f, 20.0f, 90.0f);
		Inter.bIsPlayer = false;
		OutInteractors.Add(Inter);
	}
}

void UPWGLivingEnvSubsystem::Tick(float DeltaTime)
{
	const float Dt = FMath::Clamp(DeltaTime, 0.001f, 0.05f);
	SimTime += Dt;

	TArray<FInteractor> Interactors;
	TArray<FVector> Players;
	GatherInteractors(Dt, Interactors, Players);
	if (Players.IsEmpty()) return;

	TickRoots(Dt, Interactors, Players);
	TickDrips(Dt, Interactors, Players);
	TickAmbient(Dt, Interactors, Players);
	TickWebs(Dt, Interactors, Players);
	TickFungiLights(Dt, Players);
}

void UPWGLivingEnvSubsystem::TickRoots(float DeltaTime, const TArray<FInteractor>& Interactors, const TArray<FVector>& Players)
{
	for (auto It = RootBatches.CreateIterator(); It; ++It)
	{
		FRootBatch& Batch = It.Value();
		UHierarchicalInstancedStaticMeshComponent* Comp = Batch.Component.Get();
		if (!IsValid(Comp))
		{
			It.RemoveCurrent();
			continue;
		}
		if (!Comp->IsVisible()) continue;

		bool bNearPlayer = false;
		for (const FVector& P : Players)
		{
			if (Batch.WorldBounds.ExpandBy(Batch.ActiveRadius).IsInsideOrOn(P))
			{
				bNearPlayer = true;
				break;
			}
		}
		if (!bNearPlayer && Batch.ActiveIndices.IsEmpty()) continue;

		bool bDirty = false;
		// Check interactors against roots
		for (const FInteractor& Inter : Interactors)
		{
			const float QueryR = Batch.InteractionRadius + Inter.Radius;
			if (!Batch.WorldBounds.ExpandBy(QueryR).IsInsideOrOn(Inter.Position)) continue;

			const float QueryRSq = QueryR * QueryR;
			for (int32 Idx = 0; Idx < Batch.Roots.Num(); ++Idx)
			{
				FPWGRootSimState& Root = Batch.Roots[Idx];
				const FVector MidPos = Root.AnchorWorldPos - FVector(0.0f, 0.0f, Root.LengthCm * 0.55f);
				const float DistSq = FVector::DistSquared(MidPos, Inter.Position);
				if (DistSq > QueryRSq) continue;

				const float Dist = FMath::Sqrt(DistSq);
				const float Falloff = 1.0f - FMath::Clamp(Dist / QueryR, 0.0f, 1.0f);
				const float PushX = (Inter.Position.X < MidPos.X ? 1.0f : -1.0f) * 0.65f + FMath::Clamp(Inter.Velocity.X / 350.0f, -1.0f, 1.0f) * 0.75f;
				const float PushY = FMath::Clamp(Inter.Velocity.Y / 350.0f, -0.5f, 0.5f);
				const float Impulse = Falloff * Root.Flexibility * Batch.GlobalFlexibility * (0.45f + FMath::Clamp(Inter.Speed / 300.0f, 0.0f, 1.0f));
				Root.Velocity.X += PushX * Impulse * 8.0f * DeltaTime;
				Root.Velocity.Y += PushY * Impulse * 4.0f * DeltaTime;

				if (!Root.bActive)
				{
					Root.bActive = true;
					Batch.ActiveIndices.Add(Idx);
				}
			}
		}

		// Spring-damper integration for active roots only
		const float Stiffness = Batch.RecoverySpeed * Batch.RecoverySpeed;
		const float Damping = Batch.RecoverySpeed * 1.65f;
		for (int32 I = Batch.ActiveIndices.Num() - 1; I >= 0; --I)
		{
			const int32 Idx = Batch.ActiveIndices[I];
			FPWGRootSimState& Root = Batch.Roots[Idx];
			const FVector2D Acc = -Root.Bend * Stiffness - Root.Velocity * Damping;
			Root.Velocity += Acc * DeltaTime;
			Root.Bend += Root.Velocity * DeltaTime;
			Root.Bend.X = FMath::Clamp(Root.Bend.X, -1.15f, 1.15f);
			Root.Bend.Y = FMath::Clamp(Root.Bend.Y, -0.55f, 0.55f);

			if (Root.Bend.SizeSquared() < SleepSq && Root.Velocity.SizeSquared() < SleepSq * 10.0f)
			{
				Root.Bend = FVector2D::ZeroVector;
				Root.Velocity = FVector2D::ZeroVector;
				Root.bActive = false;
				Batch.ActiveIndices.RemoveAtSwap(I);
			}

			Comp->SetCustomDataValue(Idx, 4, Root.Bend.X, false);
			Comp->SetCustomDataValue(Idx, 5, Root.Bend.Y, false);
			bDirty = true;
		}

		if (bDirty)
		{
			Comp->MarkRenderStateDirty();
		}
	}
}

void UPWGLivingEnvSubsystem::TickDrips(float DeltaTime, const TArray<FInteractor>& Interactors, const TArray<FVector>& Players)
{
	for (auto It = DripBatches.CreateIterator(); It; ++It)
	{
		FDripBatch& Batch = It.Value();
		UHierarchicalInstancedStaticMeshComponent* DropComp = Batch.DropletComp.Get();
		UHierarchicalInstancedStaticMeshComponent* PuddleComp = Batch.PuddleComp.Get();
		if (!IsValid(DropComp))
		{
			It.RemoveCurrent();
			continue;
		}
		if (!DropComp->IsVisible()) continue;

		bool bNearPlayer = false;
		for (const FVector& P : Players)
		{
			if (Batch.WorldBounds.ExpandBy(Batch.ActiveRadius).IsInsideOrOn(P))
			{
				bNearPlayer = true;
				break;
			}
		}
		if (!bNearPlayer) continue;

		bool bDropDirty = false;
		bool bPuddleDirty = false;

		for (int32 I = 0; I < Batch.Drips.Num(); ++I)
		{
			FPWGDripSimState& D = Batch.Drips[I];
			const FVector FloorPos = D.CeilingWorldPos - FVector(0.0f, 0.0f, D.DropDistanceCm);

			if (D.bFalling)
			{
				D.FallVelocity += Batch.Gravity * DeltaTime;
				D.FallProgressZ += D.FallVelocity * DeltaTime;
				if (D.FallProgressZ >= D.DropDistanceCm)
				{
					D.bFalling = false;
					D.FallProgressZ = D.DropDistanceCm;
					D.FallVelocity = 0.0f;
					D.SplashTimer = 0.24f;
					// Irregular next drip interval
					const float HashFrac = FMath::Frac(FMath::Sin(SimTime * 13.7f + I * 7.31f) * 43758.5453f);
					D.WaitTimer = FMath::Lerp(D.IntervalMin, D.IntervalMax, HashFrac);
					D.PuddleRippleAge = 0.0f;
					D.PuddleRippleStrength = 1.0f;
				}
				DropComp->SetCustomDataValue(I, 0, 0.0f, false); // mode = droplet
				DropComp->SetCustomDataValue(I, 2, -D.FallProgressZ, false);
				DropComp->SetCustomDataValue(I, 5, 1.0f, false);
				bDropDirty = true;
			}
			else if (D.SplashTimer > 0.0f)
			{
				D.SplashTimer = FMath::Max(0.0f, D.SplashTimer - DeltaTime);
				DropComp->SetCustomDataValue(I, 0, 1.0f, false); // mode = splash
				DropComp->SetCustomDataValue(I, 2, -D.DropDistanceCm, false);
				DropComp->SetCustomDataValue(I, 3, 1.0f - (D.SplashTimer / 0.24f), false);
				DropComp->SetCustomDataValue(I, 5, D.SplashTimer > 0.0f ? 1.0f : 0.0f, false);
				bDropDirty = true;
			}
			else
			{
				D.WaitTimer -= DeltaTime;
				if (D.WaitTimer <= 0.0f)
				{
					D.bFalling = true;
					D.FallProgressZ = 0.0f;
					D.FallVelocity = 25.0f;
				}
			}

			// Player or physics footsteps trigger ripples in puddles
			if (IsValid(PuddleComp) && D.PuddleInstanceIndex != INDEX_NONE)
			{
				for (const FInteractor& Inter : Interactors)
				{
					if (Inter.Speed > 35.0f && FVector::DistSquared(Inter.Position, FloorPos) < (95.0f * 95.0f))
					{
						if (D.PuddleRippleAge > 0.22f)
						{
							D.PuddleRippleAge = 0.0f;
							D.PuddleRippleStrength = FMath::Clamp(Inter.Speed / 250.0f, 0.5f, 1.25f);
						}
					}
				}

				if (D.PuddleRippleAge < 2.2f)
				{
					D.PuddleRippleAge += DeltaTime;
					PuddleComp->SetCustomDataValue(D.PuddleInstanceIndex, 3, D.PuddleRippleAge, false);
					PuddleComp->SetCustomDataValue(D.PuddleInstanceIndex, 4, D.PuddleRippleStrength, false);
					bPuddleDirty = true;
				}
			}
		}

		if (bDropDirty) DropComp->MarkRenderStateDirty();
		if (bPuddleDirty && IsValid(PuddleComp)) PuddleComp->MarkRenderStateDirty();
	}
}

void UPWGLivingEnvSubsystem::TickAmbient(float DeltaTime, const TArray<FInteractor>& Interactors, const TArray<FVector>& Players)
{
	for (auto It = AmbientBatches.CreateIterator(); It; ++It)
	{
		FAmbientBatch& Batch = It.Value();
		UHierarchicalInstancedStaticMeshComponent* Comp = Batch.Component.Get();
		if (!IsValid(Comp))
		{
			It.RemoveCurrent();
			continue;
		}
		if (!Comp->IsVisible()) continue;

		bool bNearPlayer = false;
		for (const FVector& P : Players)
		{
			if (Batch.WorldBounds.ExpandBy(Batch.ActiveRadius).IsInsideOrOn(P))
			{
				bNearPlayer = true;
				break;
			}
		}
		if (!bNearPlayer) continue;

		const float AvoidRSq = Batch.AvoidanceRadius * Batch.AvoidanceRadius;
		for (int32 I = 0; I < Batch.Organisms.Num(); ++I)
		{
			FPWGAmbientSimState& Org = Batch.Organisms[I];
			const float T = SimTime * Batch.ActivitySpeed * Org.SpeedScale + Org.Phase * 6.283185f;
			float GlowOrWing = 1.0f;

			if (Org.Kind == EPWGAmbientKind::Insect)
			{
				if (Org.bResting)
				{
					Org.RestTimer -= DeltaTime;
					GlowOrWing = 0.05f;
					if (Org.RestTimer <= 0.0f)
					{
						Org.bResting = false;
					}
				}
				else
				{
					FVector Target(
						FMath::Sin(T * 1.9f + Org.Phase * 11.0f) * Org.WanderRadius,
						FMath::Sin(T * 1.1f) * 14.0f,
						FMath::Cos(T * 2.4f + Org.Phase * 7.0f) * (Org.WanderRadius * 0.55f));
					Org.Velocity = FMath::VInterpTo(Org.Velocity, (Target - Org.Offset) * 2.4f, DeltaTime, 3.5f);
					Org.Offset += Org.Velocity * DeltaTime;
					GlowOrWing = 0.5f + 0.5f * FMath::Sin(SimTime * 42.0f + Org.Phase * 19.0f);

					// Occasional resting state
					if (FMath::Frac(FMath::Sin(SimTime * 0.7f + I * 3.17f) * 4375.5f) < 0.004f)
					{
						Org.bResting = true;
						Org.RestTimer = 1.2f + FMath::Frac(Org.Phase * 9.7f) * 2.4f;
					}
				}

				// Local avoidance of approaching players
				const FVector CurWorld = Org.HomeWorldPos + Org.Offset;
				for (const FInteractor& Inter : Interactors)
				{
					if (!Inter.bIsPlayer) continue;
					const FVector Delta = CurWorld - Inter.Position;
					const float DistSq = Delta.SizeSquared();
					if (DistSq < AvoidRSq && DistSq > 1.0f)
					{
						Org.bResting = false;
						const FVector FleeDir = Delta.GetSafeNormal();
						Org.Offset += FleeDir * (140.0f * DeltaTime);
					}
				}
				Org.Offset = Org.Offset.GetClampedToMaxSize(Org.WanderRadius * 1.8f);
			}
			else if (Org.Kind == EPWGAmbientKind::Firefly)
			{
				Org.Offset.X = FMath::Sin(T * 0.72f + Org.Phase * 5.0f) * Org.WanderRadius;
				Org.Offset.Y = FMath::Cos(T * 0.48f) * 18.0f;
				Org.Offset.Z = FMath::Sin(T * 1.05f + Org.Phase * 9.0f) * (Org.WanderRadius * 0.45f);
				// Intermittent bioluminescent pulsing
				const float Pulse = FMath::Sin(SimTime * (0.9f + Org.Phase * 0.7f) + Org.Phase * 17.0f);
				GlowOrWing = FMath::Pow(FMath::Max(0.0f, Pulse), 2.5f);
			}
			else // Spore
			{
				const float DriftCycle = FMath::Fmod(SimTime * 0.16f * Org.SpeedScale + Org.Phase, 1.0f);
				Org.Offset.X = FMath::Sin(T * 0.45f) * (Org.WanderRadius * 0.65f);
				Org.Offset.Y = FMath::Cos(T * 0.35f) * 12.0f;
				Org.Offset.Z = (DriftCycle - 0.5f) * Org.WanderRadius * 1.4f;
				GlowOrWing = FMath::Sin(DriftCycle * PI); // smooth fade in & out over lifetime
			}

			Comp->SetCustomDataValue(I, 2, Org.Offset.X, false);
			Comp->SetCustomDataValue(I, 3, Org.Offset.Y, false);
			Comp->SetCustomDataValue(I, 4, Org.Offset.Z, false);
			Comp->SetCustomDataValue(I, 5, GlowOrWing, false);
		}
		Comp->MarkRenderStateDirty();
	}
}

void UPWGLivingEnvSubsystem::TickWebs(float DeltaTime, const TArray<FInteractor>& Interactors, const TArray<FVector>& Players)
{
	for (auto It = WebBatches.CreateIterator(); It; ++It)
	{
		FWebBatch& Batch = It.Value();
		UHierarchicalInstancedStaticMeshComponent* Comp = Batch.Component.Get();
		if (!IsValid(Comp))
		{
			It.RemoveCurrent();
			continue;
		}
		if (!Comp->IsVisible()) continue;

		bool bNearPlayer = false;
		for (const FVector& P : Players)
		{
			if (Batch.WorldBounds.ExpandBy(Batch.ActiveRadius).IsInsideOrOn(P))
			{
				bNearPlayer = true;
				break;
			}
		}
		if (!bNearPlayer && Batch.ActiveIndices.IsEmpty()) continue;

		bool bDirty = false;
		for (const FInteractor& Inter : Interactors)
		{
			const float QueryR = Batch.InteractionRadius + Inter.Radius;
			if (!Batch.WorldBounds.ExpandBy(QueryR).IsInsideOrOn(Inter.Position)) continue;

			const float QueryRSq = QueryR * QueryR;
			for (int32 Idx = 0; Idx < Batch.Webs.Num(); ++Idx)
			{
				FPWGWebSimState& Web = Batch.Webs[Idx];
				const float DistSq = FVector::DistSquared(Web.CenterWorldPos, Inter.Position);
				if (DistSq > QueryRSq) continue;

				const float Falloff = 1.0f - FMath::Clamp(FMath::Sqrt(DistSq) / QueryR, 0.0f, 1.0f);
				Web.Velocity.X += FMath::Clamp(Inter.Velocity.X / 220.0f, -1.5f, 1.5f) * Falloff * 35.0f * DeltaTime;
				Web.Velocity.Y += FMath::Clamp(Inter.Velocity.Z / 220.0f, -1.5f, 1.5f) * Falloff * 25.0f * DeltaTime;

				if (Batch.bAllowBreakage && Inter.Speed >= Batch.BreakSpeed && Web.BreakState < 1.0f)
				{
					Web.BreakState = FMath::Min(1.0f, Web.BreakState + DeltaTime * 3.5f);
					Comp->SetCustomDataValue(Idx, 4, Web.BreakState, false);
					bDirty = true;
				}

				if (!Web.bActive)
				{
					Web.bActive = true;
					Batch.ActiveIndices.Add(Idx);
				}
			}
		}

		for (int32 I = Batch.ActiveIndices.Num() - 1; I >= 0; --I)
		{
			const int32 Idx = Batch.ActiveIndices[I];
			FPWGWebSimState& Web = Batch.Webs[Idx];
			const FVector2D Acc = -Web.Deflect * 28.0f - Web.Velocity * 6.5f;
			Web.Velocity += Acc * DeltaTime;
			Web.Deflect += Web.Velocity * DeltaTime;
			Web.Deflect.X = FMath::Clamp(Web.Deflect.X, -22.0f, 22.0f);
			Web.Deflect.Y = FMath::Clamp(Web.Deflect.Y, -16.0f, 16.0f);

			if (Web.Deflect.SizeSquared() < 0.01f && Web.Velocity.SizeSquared() < 0.05f)
			{
				Web.Deflect = FVector2D::ZeroVector;
				Web.Velocity = FVector2D::ZeroVector;
				Web.bActive = false;
				Batch.ActiveIndices.RemoveAtSwap(I);
			}

			Comp->SetCustomDataValue(Idx, 2, Web.Deflect.X, false);
			Comp->SetCustomDataValue(Idx, 3, Web.Deflect.Y, false);
			bDirty = true;
		}

		if (bDirty) Comp->MarkRenderStateDirty();
	}
}

void UPWGLivingEnvSubsystem::TickFungiLights(float DeltaTime, const TArray<FVector>& Players)
{
	if (!bEnableSharedFungiLights || MaxSharedFungiLights <= 0 || FungiLightBatches.IsEmpty())
	{
		for (UPointLightComponent* Light : SharedFungiLights)
		{
			if (IsValid(Light)) Light->SetIntensity(0.0f);
		}
		return;
	}

	struct FCandidate
	{
		const FPWGFungiLightAnchor* Anchor = nullptr;
		float DistSq = MAX_flt;
	};
	TArray<FCandidate> Candidates;
	const float MaxRangeSq = 1800.0f * 1800.0f;

	for (const auto& Pair : FungiLightBatches)
	{
		for (const FPWGFungiLightAnchor& Anchor : Pair.Value.Anchors)
		{
			float BestDistSq = MAX_flt;
			for (const FVector& P : Players)
			{
				BestDistSq = FMath::Min(BestDistSq, FVector::DistSquared(P, Anchor.WorldPos));
			}
			if (BestDistSq < MaxRangeSq)
			{
				Candidates.Add({&Anchor, BestDistSq});
			}
		}
	}

	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.DistSq < B.DistSq; });

	UWorld* World = GetWorld();
	if (!IsValid(SharedLightHost) && World)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.ObjectFlags |= RF_Transient;
		SharedLightHost = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SpawnParams);
		if (SharedLightHost)
		{
			USceneComponent* Root = NewObject<USceneComponent>(SharedLightHost, TEXT("FungiLightHostRoot"));
			SharedLightHost->SetRootComponent(Root);
			Root->RegisterComponent();
		}
	}

	if (!IsValid(SharedLightHost)) return;

	while (SharedFungiLights.Num() < MaxSharedFungiLights)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(SharedLightHost);
		Light->SetupAttachment(SharedLightHost->GetRootComponent());
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(false);
		Light->bUseInverseSquaredFalloff = false;
		Light->LightFalloffExponent = 2.2f;
		Light->SetAttenuationRadius(SharedFungiLightRadius);
		Light->SetIntensity(0.0f);
		Light->RegisterComponent();
		SharedFungiLights.Add(Light);
	}

	for (int32 I = 0; I < SharedFungiLights.Num(); ++I)
	{
		UPointLightComponent* Light = SharedFungiLights[I];
		if (!IsValid(Light)) continue;
		if (I < Candidates.Num())
		{
			const FPWGFungiLightAnchor* A = Candidates[I].Anchor;
			const float Pulse = 0.82f + 0.18f * FMath::Sin(SimTime * 1.15f + A->Phase * 6.283185f);
			const float DistFade = 1.0f - FMath::SmoothStep(1100.0f, 1750.0f, FMath::Sqrt(Candidates[I].DistSq));
			Light->SetWorldLocation(A->WorldPos + FVector(0.0f, -18.0f, 16.0f));
			Light->SetLightColor(A->GlowColor);
			Light->SetAttenuationRadius(SharedFungiLightRadius);
			Light->SetIntensity(SharedFungiLightIntensity * A->Weight * Pulse * DistFade);
		}
		else
		{
			Light->SetIntensity(0.0f);
		}
	}
}
