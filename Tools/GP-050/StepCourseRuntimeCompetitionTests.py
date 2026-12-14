"""Delta-only resource/project classification tests; never runtime acceptance."""
import unittest
from unittest.mock import patch
from StepCourseRuntimeCompetition import classify_row,enough_memory,memory_pressure,GIB
P="D:/PWG/AST_V1_18.uproject"
E="D:/UE/Engine"
class Tests(unittest.TestCase):
    def row(self,args,parents=()):
        with patch("StepCourseRuntimeCompetition.argv_windows",return_value=args):
            return classify_row("dotnet.exe",42,dict(row=dict(Name="dotnet.exe",ProcessId=42,ParentProcessId=7,ExecutablePath="C:/dotnet/dotnet.exe",CommandLine="fixture"),ancestors=list(parents)),{},P,E)
    def test_game_and_native_compiler(self):
        for n in ("KingdomTwoCrowns.exe","UnrealEditor.exe","cl.exe","link.exe"):
            self.assertTrue(classify_row(n,42,None,{},P,E)["blocking"])
    def test_engine_and_project_tool(self):
        self.assertTrue(self.row(["dotnet","D:/UE/Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll","AST_V1_18Editor"])["blocking"])
        self.assertTrue(self.row(["dotnet","run","--project","D:/PWG/Tools/Test.csproj"])["blocking"])
        self.assertTrue(self.row(["dotnet","build","D:/PWG/Tools/x.csproj"])["blocking"])
        self.assertTrue(self.row(["dotnet","D:/PWG/Tools/unknown.dll"],[dict(Name="MSBuild.exe")])["blocking"])
        r=self.row(["dotnet","build","D:/other/x.csproj"])
        self.assertFalse(r["blocking"]);self.assertTrue(r["uncertain"])
    def test_exact_sdk_validation_not_compilation(self):
        args=["dotnet","D:/UE/Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll","-Mode=ValidatePlatforms","-OutputSDKs","-AllPlatforms","-Project=D:/PWG/AST_V1_18.uproject","-log=D:/PWG/Saved/Logs/AutoSDKInfo.txt","-verbose","-timestamps"]
        r=self.row(args);self.assertEqual(r["kind"],"SDK_VALIDATION_OBSERVED")
        self.assertFalse(r["blocking"]);self.assertTrue(r["uncertain"])
        self.assertTrue(self.row(args+["-Mode=Build"])["blocking"])
        self.assertTrue(self.row(args+["-target=AST_V1_18Editor"])["blocking"])
    def test_role_bound_turnkey_query(self):
        folder="D:/PWG/Saved/ChatGPT/unit/roles/client/1"
        argv=["dotnet","D:/UE/Engine/Binaries/DotNET/AutomationTool/AutomationTool.dll","-ScriptsForProject="+P,"Turnkey","-utf8output","-WaitForUATMutex","-command=VerifySdk","-ReportFilename="+folder+"/Intermediate/TurnkeyReport_1.log","-log="+folder+"/Intermediate/TurnkeyLog_1.log","-project="+P,"-Device=Win64@TEST","-nocompile","-nocompileuat"]
        data=dict(row=dict(Name="dotnet.exe",ProcessId=42,ParentProcessId=7,ExecutablePath=E+"/Binaries/ThirdParty/DotNet/8/dotnet.exe",CommandLine="fixture"),ancestors=[])
        with patch("StepCourseRuntimeCompetition.argv_windows",return_value=argv):
            r=classify_row("dotnet.exe",42,data,{9:folder},P,E)
            self.assertEqual(r["kind"],"ROLE_BOUND_TURNKEY_VERIFYSDK");self.assertFalse(r["blocking"]);self.assertTrue(r["uncertain"])
            self.assertTrue(classify_row("dotnet.exe",42,data,{},P,E)["blocking"])
        for bad in (["-UpdateIfNeeded"],["BuildCookRun"],["-log=D:/PWG/other.log"]):
            with patch("StepCourseRuntimeCompetition.argv_windows",return_value=argv+bad):
                self.assertTrue(classify_row("dotnet.exe",42,data,{9:folder},P,E)["blocking"])
    def test_separate_test_is_not_exclusive(self):
        r=self.row(["dotnet","run","--project","D:/K2C-Int/K8CI-A8/Tests/ClassLanReplicaA10/ClassLanReplicaA10.Tests.csproj","-c","Release","--no-restore"])
        self.assertFalse(r["blocking"]);self.assertTrue(r["uncertain"]);self.assertEqual(r["kind"],"SEPARATE_K8CI_TEST")
    def test_unknown_not_whitelist(self):
        for r in (classify_row("dotnet.exe",42,None,{},P,E),self.row(["dotnet","unknown.dll"])):
            self.assertFalse(r["blocking"]);self.assertTrue(r["uncertain"])
    def test_sustained_pressure(self):
        low=dict(physicalFree=int(1.99*GIB),commitFree=18*GIB)
        high=dict(physicalFree=3*GIB,commitFree=18*GIB)
        self.assertEqual(memory_pressure(low,10),(True,10))
        self.assertEqual(memory_pressure(low,13,10),(True,10))
        self.assertEqual(memory_pressure(low,14,10),(False,10))
        self.assertEqual(memory_pressure(high,14,10),(True,None))
        self.assertFalse(memory_pressure(dict(low,physicalFree=GIB-1),10)[0])
        self.assertFalse(memory_pressure(dict(low,commitFree=3*GIB-1),10)[0])
        self.assertFalse(memory_pressure(low,10,launching=True)[0])
    def test_actual_resource_floor(self):
        self.assertTrue(enough_memory(dict(physicalFree=4*GIB,commitFree=6*GIB),True))
        self.assertFalse(enough_memory(dict(physicalFree=3*GIB,commitFree=8*GIB),True))
        self.assertFalse(enough_memory(dict(physicalFree=4*GIB,commitFree=2*GIB),False))
        self.assertTrue(enough_memory(dict(physicalFree=2*GIB,commitFree=3*GIB),False))
if __name__=="__main__":unittest.main(verbosity=2)
