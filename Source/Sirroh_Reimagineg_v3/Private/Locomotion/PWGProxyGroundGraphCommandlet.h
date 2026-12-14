#pragma once
#include "Commandlets/Commandlet.h"
#include "PWGProxyGroundGraphCommandlet.generated.h"

// Ordinary local Unreal asset maintenance, not a gameplay test.
// One known adapted AnimBP, exact preimage, explicit apply or verify.
UCLASS()
class UPWGProxyGroundGraphCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UPWGProxyGroundGraphCommandlet();
    virtual int32 Main(const FString& Params) override;
};
