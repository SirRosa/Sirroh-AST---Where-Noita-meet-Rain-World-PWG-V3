#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GP020MeasurementLibrary.generated.h"

class AActor;
class USkeletalMeshComponent;

// Explicit-call, editor-only candidate. No automatic observer or physical mutation.
UCLASS()
class GP020MEASUREMENT_API UGP020MeasurementLibrary final : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="GP020|Diagnostic")
    static FString CapturePendulum(AActor* Pendulum, AActor* Payload);
    UFUNCTION(BlueprintCallable, Category="GP020|Diagnostic")
    static FString CaptureRig(USkeletalMeshComponent* Mesh);
    // Explicit, one-shot passive M0 diagnostic only, additionally guarded
    // by the exact command-line run/nonce, neutral fixture and clock opt-in.
    // No action, input, force injection or automatic startup.
    UFUNCTION(BlueprintCallable, Category="GP020|Diagnostic")
    static FString StartPendulumClockObservation(AActor* Pendulum, AActor* Payload, int32 Target, const FString& Run, const FString& Nonce);
    UFUNCTION(BlueprintCallable, Category="GP020|Diagnostic")
    static FString PollPendulumClockObservation(const FString& Run, const FString& Nonce);
    UFUNCTION(BlueprintCallable, Category="GP020|Diagnostic")
    static FString AbortPendulumClockObservation(const FString& Run, const FString& Nonce);
};


/** Camera-only controller for the exact temporary RIG fixture. */
UCLASS()
class GP020MEASUREMENT_API AGP020RigM0PlayerController final : public APlayerController
{
    GENERATED_BODY()
public:
    AGP020RigM0PlayerController();
    virtual void BeginPlay() override;
    virtual void OnPossess(APawn* InPawn) override;
private:
    void AttachFixtureCamera();
};

/** Disposable editor-only fixture; standard GameMode startup, no forced pawn spawn. */
UCLASS()
class GP020MEASUREMENT_API AGP020RigM0GameMode final : public AGameModeBase
{
    GENERATED_BODY()
public:
    AGP020RigM0GameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
};

