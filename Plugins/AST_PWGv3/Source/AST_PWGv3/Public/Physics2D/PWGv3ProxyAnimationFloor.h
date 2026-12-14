#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PWGv3ProxyAnimationFloor.generated.h"
class APawn;

// Presentation input only; bind in the Sandbox pawn's game-thread
// Get_PropertiesForAnimation, never in a thread-safe worker AnimGraph.
UCLASS()
class AST_PWGV3_API UPWGv3ProxyAnimationFloor : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, Category="PWGv3|Animation")
    static FVector ResolveProxyGroundNormal(APawn* Pawn, FVector OriginalNormal);
};
