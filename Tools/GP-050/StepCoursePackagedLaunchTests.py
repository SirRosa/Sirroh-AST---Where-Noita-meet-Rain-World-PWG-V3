import tempfile,unittest
from pathlib import Path
from unittest.mock import patch
import StepCoursePackagedLaunch as P
class PackagedLaunchTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.stage=Path(self.temp.name)
        self.project=self.stage/"Windows/AST_V1_18"
        self.exe=self.project/"Binaries/Win64/AST_V1_18.exe"
        self.exe.parent.mkdir(parents=True)
        self.exe.write_bytes(b"fixture")
        self.role=self.project/"Saved/ChatGPT/PWGv3/GP-010/unit/GP-010-B/roles/host/1"
        self.args=[str(P.SP.EXE),str(P.SP.PROJECT),"/AST_PWGv3/Maps/L_PWGv3_Sandbox?listen","-game",
            "-UserDir="+str(self.role),"-PWGv3ExpectedSavedDir="+str(self.role/"Saved"),
            "-PWGv3Evidence="+str(self.role/"bridge"),"-PWGv3GP050StepCourseAuto"]
    def tearDown(self):self.temp.cleanup()
    def test_exact_native_binary(self):
        self.assertEqual(P.layout(self.stage),(self.project,self.exe))
        stub=self.stage/"Windows/AST_V1_18.exe";stub.write_bytes(b"stub")
        self.assertEqual(P.layout(self.stage),(self.project,self.exe))
    def test_transform_keeps_gameplay_and_isolation(self):
        result=P.transform(self.args,self.project,self.exe,self.role)
        self.assertEqual(result,[str(self.exe),*self.args[2:3],*self.args[4:]])
    def test_reject_outside_project(self):
        with self.assertRaises((ValueError,RuntimeError)):
            P.transform(self.args,self.project,self.exe,self.stage/"wrong")
    def test_reject_bad_evidence(self):
        with self.assertRaises(RuntimeError):
            P.transform(self.args[:-2]+["-PWGv3Evidence=C:/wrong",self.args[-1]],self.project,self.exe,self.role)
    def test_package_file_scope(self):
        self.role.mkdir(parents=True);(self.role/"UE.log").write_bytes(b"run evidence")
        self.assertEqual(P.package_files(self.project),[self.exe])
        f=self.project/"Saved/unexpected.sav";f.write_bytes(b"unexpected")
        self.assertIn(f,P.package_files(self.project))
if __name__=="__main__":unittest.main()
