#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "PWGv3SandboxGameMode.generated.h"

UCLASS()
class AST_PWGV3_API APWGv3SandboxController : public APlayerController
{
    GENERATED_BODY()
public:
    APWGv3SandboxController();
    virtual void BeginPlay() override;
    void AttachFixtureCamera();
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
    static bool IsIsolatedSandbox(const UWorld* World, FString& Reason);
    bool IsGateOpen() const { return bGateOpen; }
private:
    bool bGateOpen = false;
};
