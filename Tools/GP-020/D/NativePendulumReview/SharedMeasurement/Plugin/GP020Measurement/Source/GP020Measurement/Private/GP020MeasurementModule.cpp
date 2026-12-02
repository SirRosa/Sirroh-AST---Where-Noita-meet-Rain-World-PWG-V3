#include "Modules/ModuleManager.h"
#include "GP020MeasurementLibrary.h"
#include "GP020NativeClockControl.h"
#include "UObject/UObjectGlobals.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

class FGP020MeasurementModule final : public IModuleInterface
{
    TSharedPtr<GP020NativeClock::IClockControl,ESPMode::ThreadSafe> Clock;
public:
    // The test contract forbids hot reload/manual unloading. This opt-out
    // is not a guarantee against externally forced module unload.
    bool SupportsDynamicReloading() override {return false;}
    void ShutdownModule() override
    {
        if(Clock&&!Clock->ShutdownGT())
        {
            // Terminal test failure; never force extra physics/GC work.
            // Installed UE normal process shutdown leaves module DLL mapped
            // until OS exit. No certification of callback closure here.
            UE_LOG(LogTemp,Error,TEXT("GP020_CLOCK_SHUTDOWN_UNVERIFIED"));
        }
    }
    GP020NativeClock::IClockControl* Control(bool bCreate)
    {
        if(!IsInGameThread()||IsGarbageCollecting()||
           !FParse::Param(FCommandLine::Get(),TEXT("GP020Measurement"))||
           !FParse::Param(FCommandLine::Get(),TEXT("GP020MeasurementClock")))return nullptr;
        if(!Clock&&bCreate)Clock=GP020NativeClock::MakeClockControl();
        return Clock.Get();
    }
};
IMPLEMENT_MODULE(FGP020MeasurementModule, GP020Measurement)

namespace
{
GP020NativeClock::IClockControl* ExistingControl(bool bCreate)
{
    if(!IsInGameThread()||IsGarbageCollecting())return nullptr;
    auto* Module=FModuleManager::GetModulePtr<FGP020MeasurementModule>(TEXT("GP020Measurement"));
    return Module?Module->Control(bCreate):nullptr; // never load module here
}
FString Denied()
{
    return TEXT("{\"schema\":\"GP020.ClockControl.v1\",\"status\":\"CONTROL_UNAVAILABLE\",\"closed\":false,\"admission\":false,\"force_free_proven\":false}");
}
}
FString UGP020MeasurementLibrary::StartPendulumClockObservation(AActor* Pendulum,AActor* Payload,int32 Target,const FString& Run,const FString& Nonce)
{
    auto* C=ExistingControl(true);return C?C->Start(Pendulum,Payload,Target,Run,Nonce):Denied();
}
FString UGP020MeasurementLibrary::PollPendulumClockObservation(const FString& Run,const FString& Nonce)
{
    auto* C=ExistingControl(false);return C?C->Poll(Run,Nonce):Denied();
}
FString UGP020MeasurementLibrary::AbortPendulumClockObservation(const FString& Run,const FString& Nonce)
{
    auto* C=ExistingControl(false);return C?C->Abort(Run,Nonce):Denied();
}
