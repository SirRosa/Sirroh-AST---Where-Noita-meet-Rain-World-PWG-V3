// GP-020-C: one authoritative Box2D world, opt-in sandbox only.
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Physics2D/PWGv3MoverPhysics2D.h"
#include "PWGv3J3Transport.h"
#include "PWGv3DynamicPlayground.generated.h"
class FJsonObject;
class AGameModeBase;
class APWGv3SandboxGameState;
class AController;
class APWGv3SandboxController;
struct FPWGv3D32SyncState;
struct FPWGv3DynamicWorld;
struct FPWGv3D32Clock;
struct FPWGv3D32Prediction;
struct FPWGv3J3Client;
struct FPWGv3D32ClockState;
// Waiting does not own a physics step; NP must supply an authoritative correction.
enum class EPWGv3D32PredictResult : uint8 {Solved, AwaitAuthority, Rejected};

USTRUCT()
struct FPWGv3DynamicSample
{
    GENERATED_BODY()
    UPROPERTY() int32 Id=0;
    UPROPERTY() FVector Position=FVector::ZeroVector;
    UPROPERTY() FVector Velocity=FVector::ZeroVector;
    UPROPERTY() float Angle=0;
    UPROPERTY() float AngularVelocity=0;
    UPROPERTY() float HalfX=0;
    UPROPERTY() float HalfZ=0;
    UPROPERTY() bool bBall=false;
    UPROPERTY() int32 Contacts=0;
    UPROPERTY() float Impulse=0;
    UPROPERTY() float Mass=0;
    UPROPERTY() int32 SnapshotSequence=0;
    UPROPERTY() bool bPawn=false;
    UPROPERTY() int32 PlayerId=INDEX_NONE;
    UPROPERTY() int32 WorldFrame=0;
    UPROPERTY() int32 WorldRevision=0;
    UPROPERTY() int32 WorldEpoch=0;
    UPROPERTY() bool bDriveIntent=false;
    UPROPERTY() float MinSeparation=0;
    UPROPERTY() float JointErrorCm=0;
    UPROPERTY() float ConstraintForceN=0;
    UPROPERTY() float DriveApplied=0;
    UPROPERTY() float DriveBudget=0;
    UPROPERTY() float PreVx=0;
    UPROPERTY() float AfterMotorVx=0;
    UPROPERTY() float TargetX=0;
    UPROPERTY() float PeakForceN=0;
    UPROPERTY() float PeakBudgetN=0;
    UPROPERTY() float PeakSpeedCm=0;
    UPROPERTY() int32 SupportId=0;
    UPROPERTY() int32 CommittedWorldFrame=INDEX_NONE;
    UPROPERTY() int32 NativeFrame=INDEX_NONE;
    UPROPERTY() FVector CommittedPosition=FVector::ZeroVector;
};
UCLASS(Transient)
class APWGv3DynamicPlayground : public AActor
{
    GENERATED_BODY()
public:
    APWGv3DynamicPlayground();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    static bool Requested();
    static bool NativeOnly();
    static bool J1Requested();
    static bool J3Requested();
    bool J1Interactive() const;
    bool RequestJ1Removal(AController* Controller);
    bool AcceptJ3Admission(APWGv3SandboxController& Controller,const FPWGv3J3Admission& Admission);
    bool ReceiveJ3Part(APWGv3SandboxController& Controller,const FPWGv3J3Part& Part);
    bool J3Ready(APWGv3SandboxController& Controller,int32 Epoch);
    bool J3PartAck(APWGv3SandboxController& Controller,int64 Serial,uint16 Index);
    bool J3Installed(APWGv3SandboxController& Controller,int64 Serial,int64 Transaction);
    bool J3Resync(APWGv3SandboxController& Controller,int64 Serial);
    bool J3Removal(APWGv3SandboxController& Controller,int64 Transaction,int64 Tick,int64 Nonce);
    bool J3RemovalStamp(int64& Transaction,int64& Tick)const;
    static APWGv3DynamicPlayground* Find(UWorld* World);
    bool Activate();
    // Called only by the authority Sandbox reset admission, before pawn destruction.
    bool PrepareD32FixtureReset(const APWGv3SandboxGameState& GS);
    bool SpawnNativeReference();
    bool IsReference() const{return bReference;}
    bool IsActive() const{return bActive;}
    bool Resolve(UMoverComponent& M,const FSimulationTickParams& Params,bool bWalking,double MinGroundNormal,PWGv3MoverPhysics2D::FResolvedTick& Out);
    bool ResolveD32(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,PWGv3MoverPhysics2D::FResolvedTick& Out,FPWGv3D32SyncState& Seed);
    static EPWGv3D32PredictResult PredictD32(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,const FPWGv3D32SyncState& Prior,PWGv3MoverPhysics2D::FResolvedTick& Out,FPWGv3D32SyncState& Seed);
    void Observe(FJsonObject& State) const;
    bool IsPendingD32Pawn(UMoverComponent& M) const;
    void TickD32Domain(int32 NativeFrame,int32 StepMs);
    // Driver state belongs only to the local NP scheduling model, not replicated physics.
    void InitializeSimulationState(FPWGv3D32ClockState* State,void* Aux);
    void FinalizeFrame(const FPWGv3D32ClockState*,const void*){}
    void RestoreFrame(const FPWGv3D32ClockState*,const void*){}
private:
    TSharedPtr<FPWGv3DynamicWorld> Physics;
    TSharedPtr<FPWGv3D32Clock> D32Clock;
    TSharedPtr<FPWGv3D32Prediction> D32Prediction;
    TSharedPtr<FPWGv3J3Client> J3Client;
    FDelegateHandle D32LogoutHandle;
    int32 D32ClosedReadyEpoch=INDEX_NONE;
    void OnD32Logout(AGameModeBase* Mode,AController* Exiting);
    UPROPERTY(Replicated) bool bActive=false;
    UPROPERTY(Replicated) bool bReference=false;
    bool bSpawnedReference=false;
    UPROPERTY(Replicated) int32 Sequence=0;
    UPROPERTY(Replicated) TArray<FPWGv3DynamicSample> Samples;
    UPROPERTY(Replicated) float StepUs=0;
    UPROPERTY(Replicated) float BacklogMs=0;
    UPROPERTY(Replicated) int32 BodyCount=0;
    UPROPERTY(Replicated) int32 ContactCount=0;
    UPROPERTY(Replicated) int32 ReadyEpoch=0;
    void Draw() const;
};
