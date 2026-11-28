#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Procedural_World_Generator/PWGLivingEnvTypes.h"
#include "PWGLivingEnvSubsystem.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UPrimitiveComponent;
class UStaticMesh;

/** Runtime state for one interactive hanging root instance (no actors, no rigid bodies). */
struct SIRROH_REIMAGINEG_V3_API FPWGRootSimState
{
	FVector AnchorWorldPos = FVector::ZeroVector;
	float LengthCm = 120.0f;
	float Flexibility = 1.0f;
	FVector2D Bend = FVector2D::ZeroVector;
	FVector2D Velocity = FVector2D::ZeroVector;
	bool bActive = false;
};

/** Runtime state for one dripping water emitter paired with an optional puddle instance below. */
struct SIRROH_REIMAGINEG_V3_API FPWGDripSimState
{
	FVector CeilingWorldPos = FVector::ZeroVector;
	float DropDistanceCm = 300.0f;
	float IntervalMin = 1.5f;
	float IntervalMax = 4.5f;
	float WaitTimer = 0.0f;
	float FallProgressZ = 0.0f;
	float FallVelocity = 0.0f;
	float SplashTimer = 0.0f;
	bool bFalling = false;
	int32 PuddleInstanceIndex = INDEX_NONE;
	float PuddleRippleAge = 10.0f;
	float PuddleRippleStrength = 0.0f;
};

/** Organism species role packed into shared ambient HISM. */
enum class EPWGAmbientKind : uint8
{
	Insect = 0,
	Firefly = 1,
	Spore = 2
};

/** Runtime state for one ambient organism (insect / firefly / spore). */
struct SIRROH_REIMAGINEG_V3_API FPWGAmbientSimState
{
	FVector HomeWorldPos = FVector::ZeroVector;
	FVector Offset = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	EPWGAmbientKind Kind = EPWGAmbientKind::Spore;
	float Phase = 0.0f;
	float SpeedScale = 1.0f;
	float WanderRadius = 60.0f;
	float RestTimer = 0.0f;
	bool bResting = false;
};

/** Runtime state for one interactive spider web instance. */
struct SIRROH_REIMAGINEG_V3_API FPWGWebSimState
{
	FVector CenterWorldPos = FVector::ZeroVector;
	float RadiusCm = 80.0f;
	FVector2D Deflect = FVector2D::ZeroVector;
	FVector2D Velocity = FVector2D::ZeroVector;
	float BreakState = 0.0f; // 0 = intact, 1 = torn
	bool bActive = false;
};

/** Pooled light anchor for bioluminescent fungi clusters. */
struct SIRROH_REIMAGINEG_V3_API FPWGFungiLightAnchor
{
	FVector WorldPos = FVector::ZeroVector;
	FLinearColor GlowColor = FLinearColor(0.2f, 0.65f, 0.65f, 1.0f);
	float Weight = 1.0f;
	float Phase = 0.0f;
};

/**
 * Shared world subsystem driving all 8 Procedural Living Environment systems:
 * - Builds and caches procedural 2D UStaticMesh primitives (zero external 3D models required).
 * - Creates/updates MIDs for each living environment system with Rain World palettes & pixelization.
 * - Runs active-region-only co-op & physics interaction simulation for roots, water drips/puddles,
 *   ambient insects/fireflies/spores, spider webs, and a hard-capped shared pool of fungi point lights.
 */
UCLASS()
class SIRROH_REIMAGINEG_V3_API UPWGLivingEnvSubsystem : public UTickableWorldSubsystem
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

	// --- Shared procedural 2D UStaticMesh builders (cached transient assets) ---
	static UStaticMesh* GetOrCreateRootMesh();
	static UStaticMesh* GetOrCreateErosionMesh();
	static UStaticMesh* GetOrCreateMossMesh();
	static UStaticMesh* GetOrCreateFormationMesh();
	static UStaticMesh* GetOrCreateQuadMesh();
	static UStaticMesh* GetOrCreateWebMesh();
	static UStaticMesh* GetOrCreateFungiMesh();

	// --- Material creation & live parameter sync ---
	UMaterialInstanceDynamic* CreateRootMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings, int32 Layer);
	UMaterialInstanceDynamic* CreateErosionMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings, int32 Layer);
	UMaterialInstanceDynamic* CreateMossMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings, int32 Layer);
	UMaterialInstanceDynamic* CreateFormationMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings, int32 Layer);
	UMaterialInstanceDynamic* CreateWaterDripMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings);
	UMaterialInstanceDynamic* CreateAmbientMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings);
	UMaterialInstanceDynamic* CreateWebMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings);
	UMaterialInstanceDynamic* CreateFungiMaterial(UObject* Outer, const FPWGv2LivingEnvSettings& Settings, int32 Layer);

	// --- Batch registration (returns handle cleaned up via UnregisterBatch) ---
	int32 RegisterRootBatch(
		UHierarchicalInstancedStaticMeshComponent* Component,
		const FBox& WorldBounds,
		TArray<FPWGRootSimState>&& Roots,
		const FPWGv2LivingEnvSettings& Settings);

	int32 RegisterDripPuddleBatch(
		UHierarchicalInstancedStaticMeshComponent* DropletComp,
		UHierarchicalInstancedStaticMeshComponent* PuddleComp,
		const FBox& WorldBounds,
		TArray<FPWGDripSimState>&& Drips,
		const FPWGv2LivingEnvSettings& Settings);

	int32 RegisterAmbientBatch(
		UHierarchicalInstancedStaticMeshComponent* Component,
		const FBox& WorldBounds,
		TArray<FPWGAmbientSimState>&& Organisms,
		const FPWGv2LivingEnvSettings& Settings);

	int32 RegisterWebBatch(
		UHierarchicalInstancedStaticMeshComponent* Component,
		const FBox& WorldBounds,
		TArray<FPWGWebSimState>&& Webs,
		const FPWGv2LivingEnvSettings& Settings);

	int32 RegisterFungiLightBatch(
		const FBox& WorldBounds,
		TArray<FPWGFungiLightAnchor>&& Anchors,
		const FPWGv2LivingEnvSettings& Settings);

	void UnregisterBatch(int32 Handle);

	static void AppendCustomData8(TArray<float>& Out, float D0, float D1, float D2, float D3, float D4, float D5, float D6, float D7);

private:
	struct FInteractor
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Speed = 0.0f;
		float Radius = 44.0f;
		bool bIsPlayer = false;
	};

	struct FRootBatch
	{
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Component;
		FBox WorldBounds = FBox(ForceInit);
		float RecoverySpeed = 3.2f;
		float InteractionRadius = 110.0f;
		float GlobalFlexibility = 1.0f;
		float ActiveRadius = 1800.0f;
		TArray<FPWGRootSimState> Roots;
		TArray<int32> ActiveIndices;
	};

	struct FDripBatch
	{
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> DropletComp;
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> PuddleComp;
		FBox WorldBounds = FBox(ForceInit);
		float Gravity = 980.0f;
		float ActiveRadius = 1800.0f;
		TArray<FPWGDripSimState> Drips;
	};

	struct FAmbientBatch
	{
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Component;
		FBox WorldBounds = FBox(ForceInit);
		float AvoidanceRadius = 145.0f;
		float ActivitySpeed = 1.0f;
		float ActiveRadius = 1800.0f;
		TArray<FPWGAmbientSimState> Organisms;
	};

	struct FWebBatch
	{
		TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Component;
		FBox WorldBounds = FBox(ForceInit);
		float InteractionRadius = 95.0f;
		float BreakSpeed = 260.0f;
		bool bAllowBreakage = true;
		float ActiveRadius = 1800.0f;
		TArray<FPWGWebSimState> Webs;
		TArray<int32> ActiveIndices;
	};

	struct FFungiLightBatch
	{
		FBox WorldBounds = FBox(ForceInit);
		TArray<FPWGFungiLightAnchor> Anchors;
	};

	UMaterialInterface* LoadBaseMaterial(const TCHAR* Path);
	void GatherInteractors(float DeltaTime, TArray<FInteractor>& OutInteractors, TArray<FVector>& OutPlayerPositions);
	void RefreshPhysicsInteractors(const TArray<FVector>& PlayerPositions);

	void TickRoots(float DeltaTime, const TArray<FInteractor>& Interactors, const TArray<FVector>& Players);
	void TickDrips(float DeltaTime, const TArray<FInteractor>& Interactors, const TArray<FVector>& Players);
	void TickAmbient(float DeltaTime, const TArray<FInteractor>& Interactors, const TArray<FVector>& Players);
	void TickWebs(float DeltaTime, const TArray<FInteractor>& Interactors, const TArray<FVector>& Players);
	void TickFungiLights(float DeltaTime, const TArray<FVector>& Players);

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UMaterialInterface>> CachedBaseMaterials;

	UPROPERTY(Transient)
	TObjectPtr<AActor> SharedLightHost;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> SharedFungiLights;

	int32 MaxSharedFungiLights = 4;
	float SharedFungiLightRadius = 240.0f;
	float SharedFungiLightIntensity = 420.0f;
	bool bEnableSharedFungiLights = true;

	TMap<int32, FRootBatch> RootBatches;
	TMap<int32, FDripBatch> DripBatches;
	TMap<int32, FAmbientBatch> AmbientBatches;
	TMap<int32, FWebBatch> WebBatches;
	TMap<int32, FFungiLightBatch> FungiLightBatches;
	int32 NextHandle = 1;

	TMap<TWeakObjectPtr<AActor>, FVector> PrevActorPositions;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> TrackedPhysicsPrimitives;
	float PhysicsScanAccumulator = 0.0f;
	float SimTime = 0.0f;
};
