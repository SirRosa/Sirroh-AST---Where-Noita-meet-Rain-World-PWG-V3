#pragma once

#include "MoverPoseSearchTrajectoryPredictor.h"
#include "PWGv3ProxyTrajectoryPredictor.generated.h"

/** Sandbox animation-only predictor. Local and non-walking roles retain the native Mover prediction. */
UCLASS(BlueprintType, EditInlineNew)
class UPWGv3ProxyTrajectoryPredictor final : public UMoverTrajectoryPredictor
{
    GENERATED_BODY()
public:
    virtual void Predict(FTransformTrajectory& InOutTrajectory, int32 NumPredictionSamples,
        float SecondsPerPredictionSample, int32 NumHistorySamples) override;
};
