#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWGv3FixtureBlock.generated.h"

class UStaticMeshComponent;

// Opt-in, replicated F-owned overlay geometry. No ticks, timers or handlers.
UCLASS(NotBlueprintable, NotPlaceable)
class AST_PWGV3_API APWGv3FixtureBlock final : public AActor
{
    GENERATED_BODY()
public:
    APWGv3FixtureBlock();
    void SetFixtureActive(bool bValue);
    bool IsFixtureActive() const;
    bool HasUsableMesh() const;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
private:
    virtual void BeginPlay() override;
    bool bContextAllowed = false;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
    UPROPERTY(ReplicatedUsing=OnRep_Active) bool bActive = false;
    UFUNCTION() void OnRep_Active();
};
