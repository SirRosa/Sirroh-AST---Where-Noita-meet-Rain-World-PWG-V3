#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PWGv3ProxyAnimationFloor.generated.h"
class APawn;
class UAnimInstance;

// Presentation input only; bind in the Sandbox pawn's game-thread
// Get_PropertiesForAnimation, never in a thread-safe worker AnimGraph.
UCLASS()
class AST_PWGV3_API UPWGv3ProxyAnimationFloor : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, Category="PWGv3|Animation")
    static FVector ResolveProxyGroundNormal(APawn* Pawn, FVector OriginalNormal);

    // Called after the original CharacterProperties copy on the game thread.
    // The pawn's base Blueprint and Mover are never changed.
    UFUNCTION(BlueprintCallable, Category="PWGv3|Animation")
    static void UpdateProxyGroundNormal(UAnimInstance* Anim);

    // CP211: correct the sandbox animation input from the admitted NP
    // presentation direction, not from stale post-simulation commands.
    UFUNCTION(BlueprintCallable, Category="PWGv3|Animation")
    static void UpdateProxyDirectionalInput(UAnimInstance* Anim);

    // CP214: exact installed floor point in world space, presentation only.
    UFUNCTION(BlueprintCallable, Category="PWGv3|Animation")
    static void UpdateProxyGroundLocation(UAnimInstance* Anim);
};
