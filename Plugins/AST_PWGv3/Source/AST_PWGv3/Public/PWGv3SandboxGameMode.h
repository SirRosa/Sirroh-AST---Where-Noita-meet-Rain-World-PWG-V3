#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/SaveGame.h"
#include "PWGv3SandboxGameMode.generated.h"

UCLASS()
class AST_PWGV3_API UPWGv3ProbeSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) FString Payload;
};

UCLASS()
class AST_PWGV3_API APWGv3SandboxPlayerState : public APlayerState
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated, BlueprintReadOnly) FString ConnectionId;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 PawnEpoch = 0;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

// F owns actual fixture application; these replicated observations are not a reset implementation.
UCLASS()
class AST_PWGV3_API APWGv3SandboxGameState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated, BlueprintReadOnly) bool bFixtureReady = false;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 EffectiveSeed = 0;
    UPROPERTY(Replicated, BlueprintReadOnly) FString EffectiveScenario;
    UPROPERTY(Replicated, BlueprintReadOnly) int32 ReadyEpoch = 0;
    UFUNCTION(BlueprintCallable) bool BeginFixtureReset();
    UFUNCTION(BlueprintCallable) bool CommitFixtureReady(int32 Seed, const FString& Scenario);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
private:
    bool bEverCommitted = false;
    bool bResetPending = false;
};

UCLASS()
class AST_PWGV3_API APWGv3SandboxController : public APlayerController
{
    GENERATED_BODY()
public:
    APWGv3SandboxController();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnPossess(APawn* Pawn) override;
    virtual void AcknowledgePossession(APawn* Pawn) override;
    virtual void OnUnPossess() override;
    void AttachFixtureCamera();
    // D: call only from observed local writer lifecycle, never from launch flags.
    bool RecordWriterObservation(bool bLegacyActive, const TArray<FString>& PhysicalWriterPaths);
private:
    bool bClientProbe = false;
    bool bWriterObservationValid = false;
    bool bLegacyWritersActive = true;
    TArray<FString> ObservedWriterPaths;
    int32 PublishedReadyEpoch = INDEX_NONE;
    bool bPilotReadyPublished = false;
    bool bLoggedReady = false;
    float SampleTime = 0;
    int64 Sequence = 0;
};

UCLASS()
class AST_PWGV3_API APWGv3SandboxGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    APWGv3SandboxGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void StartPlay() override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& Transform) override;
    static bool IsIsolatedSandbox(const UWorld* World, FString& Reason);
    bool IsGateOpen() const { return bGateOpen; }
private:
    bool bGateOpen = false;
};
