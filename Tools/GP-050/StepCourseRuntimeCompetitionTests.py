"""Delta-only resource/project classification tests; never runtime acceptance."""
import unittest
from unittest.mock import patch
from StepCourseRuntimeCompetition import classify_row,enough_memory,GIB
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
        self.assertTrue(self.row(["dotnet","build","D:/other/x.csproj"])["blocking"])
        self.assertTrue(self.row(["dotnet","unknown.dll"],[dict(Name="MSBuild.exe")])["blocking"])
    def test_separate_test_is_not_exclusive(self):
        r=self.row(["dotnet","run","--project","D:/K2C-Int/K8CI-A8/Tests/ClassLanReplicaA10/ClassLanReplicaA10.Tests.csproj","-c","Release","--no-restore"])
        self.assertFalse(r["blocking"]);self.assertTrue(r["uncertain"]);self.assertEqual(r["kind"],"SEPARATE_K8CI_TEST")
    def test_unknown_not_whitelist(self):
        for r in (classify_row("dotnet.exe",42,None,{},P,E),self.row(["dotnet","unknown.dll"])):
            self.assertFalse(r["blocking"]);self.assertTrue(r["uncertain"])
    def test_actual_resource_floor(self):
        self.assertTrue(enough_memory(dict(physicalFree=4*GIB,commitFree=6*GIB),True))
        self.assertFalse(enough_memory(dict(physicalFree=3*GIB,commitFree=8*GIB),True))
        self.assertFalse(enough_memory(dict(physicalFree=4*GIB,commitFree=2*GIB),False))
        self.assertTrue(enough_memory(dict(physicalFree=2*GIB,commitFree=3*GIB),False))
if __name__=="__main__":unittest.main(verbosity=2)
