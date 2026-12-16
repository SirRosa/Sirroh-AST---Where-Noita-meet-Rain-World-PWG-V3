#include "PWGStepPoseCommandlet.h"
#include "Misc/AutomationTest.h"
#include "Misc/Parse.h"

UPWGStepPoseCommandlet::UPWGStepPoseCommandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
    ShowErrorCount=true;
}
int32 UPWGStepPoseCommandlet::Main(const FString& Params)
{
#if WITH_DEV_AUTOMATION_TESTS
    auto& Framework=FAutomationTestFramework::Get();
    Framework.SetRequestedTestFilter(EAutomationTestFlags::EngineFilter);
    TArray<FAutomationTestInfo> Tests;
    Framework.GetValidTestNames(Tests);
    const TCHAR* Requested=FParse::Param(*Params,TEXT("AnimatedTrace"))?
        TEXT("PWG.GP050.ContinuousStep.AnimatedNativeTrace"):TEXT("PWG.GP050.ContinuousStep.DragonDirectPose");
    for(const auto& Test:Tests)
    {
        if(Test.GetDisplayName()!=Requested)continue;
        Framework.StartTestByName(Test.GetTestName(),0);
        FAutomationTestExecutionInfo Info;
        const bool Ok=Framework.StopTest(Info);
        for(const auto& Entry:Info.GetEntries())
            UE_LOG(LogTemp,Display,TEXT("GP050_POSE_ENTRY %s"),*Entry.ToString());
        UE_LOG(LogTemp,Display,TEXT("GP050_POSE_COMMANDLET_RESULT %s"),Ok?TEXT("PASS"):TEXT("FAIL"));
        return Ok?0:1;
    }
    UE_LOG(LogTemp,Error,TEXT("GP050_POSE_COMMANDLET_TEST_NOT_FOUND"));
#endif
    return 2;
}
