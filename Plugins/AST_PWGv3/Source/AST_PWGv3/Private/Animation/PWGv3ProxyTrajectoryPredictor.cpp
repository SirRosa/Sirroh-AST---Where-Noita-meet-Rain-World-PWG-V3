#include "PWGv3ProxyTrajectoryPredictor.h"
#include "Animation/TrajectoryTypes.h"
#include "MoverComponent.h"
#include "GameFramework/Pawn.h"

namespace
{
    bool PredictReplicaWalking(FTransformTrajectory& Trajectory, const FVector& MeasuredVelocity,
        int32 PredictionCount, float Interval, int32 HistoryCount)
    {
        if (HistoryCount < 0 || PredictionCount < 0 || !FMath::IsFinite(Interval) || Interval <= 0.f ||
            int64(Trajectory.Samples.Num()) != int64(HistoryCount) + 1 + PredictionCount ||
            MeasuredVelocity.ContainsNaN())
            return false;

        const FTransformTrajectorySample Current = Trajectory.Samples[HistoryCount];
        if (Current.Position.ContainsNaN() || Current.Facing.ContainsNaN() ||
            !FMath::IsFinite(Current.TimeInSeconds))
            return false;

        // Grounded visual queries predict travel along the PWG plane. Do not extrapolate
        // a transient stair-height correction as a jump. Preserve current/history samples.
        const FVector Velocity(MeasuredVelocity.X, 0., 0.);
        for (int32 I = 0; I < PredictionCount; ++I)
        {
            const float Dt = (I + 1) * Interval;
            auto& Sample = Trajectory.Samples[HistoryCount + 1 + I];
            Sample.Position = Current.Position + Velocity * Dt;
            Sample.Facing = Current.Facing;
            Sample.TimeInSeconds = Current.TimeInSeconds + Dt;
        }
        return true;
    }
}

void UPWGv3ProxyTrajectoryPredictor::Predict(FTransformTrajectory& InOutTrajectory,
    int32 NumPredictionSamples, float SecondsPerPredictionSample, int32 NumHistorySamples)
{
    const APawn* Pawn = MoverComponent ? Cast<APawn>(MoverComponent->GetOwner()) : nullptr;
    // Simulated replicas interpolate authoritative state. Their last input is optional,
    // so simulating a future from it can select a braking/incorrect motion-match pose.
    // Use the interpolated velocity only for the existing grounded animation query.
    if (Pawn && Pawn->GetLocalRole() == ROLE_SimulatedProxy &&
        MoverComponent->GetMovementModeName() == TEXT("Walking") &&
        PredictReplicaWalking(InOutTrajectory, MoverComponent->GetVelocity(),
            NumPredictionSamples, SecondsPerPredictionSample, NumHistorySamples))
        return;

    Super::Predict(InOutTrajectory, NumPredictionSamples, SecondsPerPredictionSample, NumHistorySamples);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGv3ProxyTrajectoryTest, "PWG.GP050.ProxyWalkingTrajectory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPWGv3ProxyTrajectoryTest::RunTest(const FString& Parameters)
{
    FTransformTrajectory T;
    T.Samples.SetNum(4);
    T.Samples[0].Position = FVector(-50., 5., 100.);
    T.Samples[0].TimeInSeconds = -.1f;
    T.Samples[1].Position = FVector(10., 5., 100.);
    T.Samples[1].Facing = FRotator(0., 180., 0.).Quaternion();
    const auto Current = T.Samples[1];
    const auto History = T.Samples[0];
    TestTrue(TEXT("remote measured speed"), PredictReplicaWalking(T, FVector(200., 77., 50.), 2, .1f, 1));
    TestTrue(TEXT("first future"), T.Samples[2].Position.Equals(FVector(30., 5., 100.), .001));
    TestTrue(TEXT("second future"), T.Samples[3].Position.Equals(FVector(50., 5., 100.), .001));
    TestTrue(TEXT("time"), FMath::IsNearlyEqual(T.Samples[3].TimeInSeconds, .2f));
    TestTrue(TEXT("facing"), T.Samples[2].Facing.Equals(Current.Facing));
    TestTrue(TEXT("history unchanged"), T.Samples[0].Position.Equals(History.Position) && T.Samples[0].TimeInSeconds == History.TimeInSeconds);
    TestTrue(TEXT("current unchanged"), T.Samples[1].Position.Equals(Current.Position) && T.Samples[1].Facing.Equals(Current.Facing));
    TestTrue(TEXT("reverse"), PredictReplicaWalking(T, FVector(-200., 0., 0.), 2, .1f, 1));
    TestTrue(TEXT("reverse future"), T.Samples[3].Position.Equals(FVector(-30., 5., 100.), .001));
    TestTrue(TEXT("stop"), PredictReplicaWalking(T, FVector::ZeroVector, 2, .1f, 1));
    TestTrue(TEXT("stationary future"), T.Samples[3].Position.Equals(Current.Position));
    TestFalse(TEXT("invalid size"), PredictReplicaWalking(T, FVector::ZeroVector, 3, .1f, 1));
    TestFalse(TEXT("invalid interval"), PredictReplicaWalking(T, FVector::ZeroVector, 2, 0.f, 1));
    TestTrue(TEXT("invalid leaves data"), T.Samples[3].Position.Equals(Current.Position));
    return true;
}
#endif
