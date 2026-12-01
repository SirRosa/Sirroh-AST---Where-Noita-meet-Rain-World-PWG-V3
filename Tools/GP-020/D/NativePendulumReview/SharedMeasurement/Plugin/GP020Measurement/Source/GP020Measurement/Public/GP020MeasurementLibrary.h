#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GP020MeasurementLibrary.generated.h"

class AActor;
class USkeletalMeshComponent;

// Explicit-call, editor-only candidate. No persistent observer or mutation.
UCLASS()
class GP020MEASUREMENT_API UGP020MeasurementLibrary final : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="GP020|Diagnostic")
    static FString CapturePendulum(AActor* Pendulum, AActor* Payload);
    UFUNCTION(BlueprintCallable, Category="GP020|Diagnostic")
    static FString CaptureRig(USkeletalMeshComponent* Mesh);
};
