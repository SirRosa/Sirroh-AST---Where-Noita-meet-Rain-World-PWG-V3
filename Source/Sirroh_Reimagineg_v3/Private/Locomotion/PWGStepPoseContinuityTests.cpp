#include "PWGStepPoseContinuity.h"
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGStepPoseContinuityTest,"PWG.GP050.ContinuousStep.CorrectionTransitions",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::EngineFilter)
bool FPWGStepPoseContinuityTest::RunTest(const FString&)
{
    using namespace PWGStepPose;
    FPoseContinuity Filter;
    TArray<FTransform> Base,Target,Out,Repeat;
    Base.Init(FTransform::Identity,3);Target=Base;
    TArray<int32> Joints{1};
    Target[1]=FTransform(FRotator(0,120,0),FVector(24,0,0));
    bool Ok=Filter.Apply(1,1./60.,Joints,Base,&Target,Out);
    Ok&=TestTrue(TEXT("No snap at entry"),FMath::IsNearlyEqual(Out[1].GetTranslation().X,1.5,.0001)&&
       FMath::IsNearlyEqual(FMath::RadiansToDegrees(Out[1].GetRotation().AngularDistance(FQuat::Identity)),12.,.001));
    Ok&=Filter.Apply(1,1.,Joints,Base,&Target,Repeat);
    Ok&=TestTrue(TEXT("Same-frame no second budget"),Out[1].Equals(Repeat[1],.0001));
    for(uint64 I=2;I<=24;++I)Ok&=Filter.Apply(I,1./60.,Joints,Base,&Target,Out);
    Ok&=TestTrue(TEXT("Steady target attained"),Out[1].Equals(Target[1],.001));
    Target[1]=FTransform(FRotator(0,-120,0),FVector(-24,0,0));
    Ok&=Filter.Apply(25,1./60.,Joints,Base,&Target,Out);
    Ok&=TestTrue(TEXT("Replan bounded"),Filter.MaxCorrectionCm<=1.5001&&Filter.MaxCorrectionDegrees<=12.001);
    Base[0].SetTranslation(FVector(100,20,30));Base[2].SetRotation(FRotator(30,40,50).Quaternion());
    Ok&=Filter.Apply(26,1./60.,Joints,Base,nullptr,Out);
    Ok&=TestTrue(TEXT("Dropout fades rather than resets"),!Filter.IsNeutral()&&Filter.MaxCorrectionCm<=1.5001&&Filter.MaxCorrectionDegrees<=12.001);
    Ok&=TestTrue(TEXT("Root and unrelated joint unchanged"),Out[0].Equals(Base[0])&&Out[2].Equals(Base[2]));
    for(uint64 I=27;I<=60;++I)Ok&=Filter.Apply(I,1./60.,Joints,Base,nullptr,Out);
    Ok&=TestTrue(TEXT("Returns to ongoing base"),Filter.IsNeutral()&&Out[1].Equals(Base[1],.001));
    const FTransform Final(FRotator(0,36,0),FVector(6,0,0));
    Ok&=Filter.AdoptFinal(0,Base[1],Final);
    Ok&=Filter.Apply(60,1./60.,Joints,Base,nullptr,Out);
    Ok&=TestTrue(TEXT("Final projection survives repeat"),Out[1].Equals(Final,.001));
    Ok&=Filter.Apply(61,1./60.,Joints,Base,nullptr,Out);
    Ok&=TestTrue(TEXT("Release starts at final projection"),FMath::IsNearlyEqual(Out[1].GetTranslation().X,4.5,.001)&&
        FMath::IsNearlyEqual(FMath::RadiansToDegrees(Out[1].GetRotation().AngularDistance(FQuat::Identity)),24.,.001));
    return Ok;
}
#endif
