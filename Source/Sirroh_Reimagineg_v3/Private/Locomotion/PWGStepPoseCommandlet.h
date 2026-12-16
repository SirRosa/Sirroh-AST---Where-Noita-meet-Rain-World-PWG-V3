#pragma once
#include "Commandlets/Commandlet.h"
#include "PWGStepPoseCommandlet.generated.h"

// Dedicated read-only skeletal pose regression. No map/game or asset save.
UCLASS()
class UPWGStepPoseCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UPWGStepPoseCommandlet();
    virtual int32 Main(const FString& Params) override;
};
