#pragma once
#include "CoreMinimal.h"
#include "MovementMode.h"
#include "PWGv3PlanarMode.generated.h"
class UMoverComponent;
class APawn;

// Adapter registered only in the opt-in Sandbox simulation FSM.
// The real AST mode instances stay in UMoverComponent::MovementModes and
// remain the owner of all BP settings, speed/gait, transition and intent logic.
UCLASS(Transient)
class UPWGv3PlanarMode : public UBaseMovementMode
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient)
    TObjectPtr<UBaseMovementMode> Original;
    bool bWalking=false;
    FName ModeName;
    virtual void OnRegistered(const FName Name,const FMoverSimContext& Context) override;
    virtual void OnUnregistered(const FMoverSimContext& Context) override;
    virtual void Activate(const FMoverEventContext& Context,FName Prev,const FMoverSimContext& SimContext,const FMoverTickStartData& Start,FMoverSyncState* Sync,FMoverAuxStateContext* Aux) override;
    virtual void Deactivate(const FMoverEventContext& Context,FName Next,const FMoverSimContext& SimContext) override;
    virtual void Activate_External(const FMoverEventContext& Context) override;
    virtual void Deactivate_External(const FMoverEventContext& Context) override;
    virtual void GenerateMove_Implementation(const FMoverSimContext& Context,const FMoverTickStartData& Start,const FMoverTimeStep& Time,FProposedMove& Out) const override;
    virtual void SimulationTick_Implementation(const FSimulationTickParams& Params,FMoverTickEndData& Out) override;
    virtual bool HasGameplayTag(FGameplayTag Tag,bool bExact) const override;
    virtual void GetGameplayTags(FGameplayTagContainer& Tags) const override;
};
namespace PWGv3PhysicsRuntime {
bool IsRequested();
bool Install(APawn* Pawn,UMoverComponent& Mover);
bool IsInstalled(const UMoverComponent& Mover);
}
