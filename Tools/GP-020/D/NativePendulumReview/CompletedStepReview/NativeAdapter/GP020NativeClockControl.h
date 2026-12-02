#pragma once
#include "CoreMinimal.h"
class AActor;
namespace GP020NativeClock
{
// Module-private, single bounded controller. No observer exists at module
// load. Only the exact reviewed diagnostic fixture may explicitly start it.
class IClockControl
{
public:
    virtual ~IClockControl()=default;
    virtual FString Start(AActor* Pendulum,AActor* Payload,int32 Target,const FString& Run,const FString& Nonce)=0;
    virtual FString Poll(const FString& Run,const FString& Nonce)=0;
    virtual FString Abort(const FString& Run,const FString& Nonce)=0;
    virtual bool ShutdownGT()=0;
};
TSharedRef<IClockControl,ESPMode::ThreadSafe> MakeClockControl();
}
