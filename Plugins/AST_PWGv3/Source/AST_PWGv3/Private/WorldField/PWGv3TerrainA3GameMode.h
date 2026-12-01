#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "PWGv3TerrainA3GameMode.generated.h"

class FPWGv3TerrainA3State;
UCLASS()
class APWGv3TerrainA3GameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    APWGv3TerrainA3GameMode();
    virtual ~APWGv3TerrainA3GameMode() override;
    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    static bool IsIsolatedPreview(const UWorld* World,FString& Reason);
private:
    TSharedPtr<FPWGv3TerrainA3State> State;
};
