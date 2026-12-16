#include "PWG/SirrohNoSave.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSirrohNoSavePolicyTest,"Sirroh.Persistence.DeveloperNoSavePolicy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FSirrohNoSavePolicyTest::RunTest(const FString& Parameters)
{
    TestFalse(TEXT("Default unchanged"),SirrohNoSave::EnabledFor(TEXT("")));
    TestFalse(TEXT("Other switches do not opt in"),SirrohNoSave::EnabledFor(TEXT("-SirrohDeveloperNoSaveOther")));
#if UE_BUILD_DEVELOPMENT
    TestTrue(TEXT("Explicit development opt-in"),SirrohNoSave::EnabledFor(TEXT("-SirrohDeveloperNoSave")));
#else
    TestFalse(TEXT("Not enabled in non-development"),SirrohNoSave::EnabledFor(TEXT("-SirrohDeveloperNoSave")));
#endif
    // Pure policy checks; no game save or delete operation is attempted.
    return true;
}
#endif
