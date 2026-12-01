// Opt-in public-only NP startup observation. No writes to NP, Mover or actors.
#pragma once
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Subsystems/WorldSubsystem.h"
#include "Physics2D/GP020D32/SPStartupPolicy32.h"
#include "PWGv3D4SPTraceSubsystem.generated.h"

UCLASS()
class UPWGv3D4SPTraceSubsystem final : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
private:
    FDelegateHandle StartHandle,DispatchHandle,PostDispatchHandle,PreActorHandle;
    uint64 Tick=0,FirstReceiptTick=0,Ordinal=0;
    double PriorStart=0,RealDelta=0;
    bool bFinished=false;
    // Explicit isolated startup candidate. No post-start cursor manipulation.
    bool bGateTried=false,bGateArmed=false,bGateDone=false;
    int32 OriginalBuffer=0,StableReceipts=0,StablePending=INDEX_NONE,StableSP=INDEX_NONE;
    double StableSince=0;
    d32::sp::Policy BoundedPolicy;
    bool bBoundedExitRequested=false;
    bool BoundedEnabled()const;
    void InspectBounded();
    void FailBounded(d32::sp::Fault Fault);
    void TryStartupGate();
    bool SetStartupBuffer(int32 Value);
    void RestoreStartupBuffer(const TCHAR* Reason);
    void OnStart(UWorld* W,ELevelTick Type,float Delta);
    void OnDispatch(float Delta);
    void OnPostDispatch();
    void OnPreActor(UWorld* W,ELevelTick Type,float Delta);
    void Sample(const TCHAR* Phase,float Delta);
};
