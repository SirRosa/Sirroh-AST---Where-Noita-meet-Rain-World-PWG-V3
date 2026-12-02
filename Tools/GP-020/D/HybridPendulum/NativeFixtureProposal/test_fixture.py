import copy,json,unittest,ast,runpy,types,sys
from unittest.mock import patch
from pathlib import Path
from fixture_contract import validate_spec
P=Path(__file__).parent
SPEC=json.loads((P/"fixture.json").read_text())
class Contract(unittest.TestCase):
    def test_exact(self):
        self.assertFalse(validate_spec(SPEC)["nativeExecutionAllowed"])
        ast.parse((P/"create_fixture.py").read_text())
    def test_sibling_loader_without_search_path(self):
        # Import-only probe: no actual UE or calls to reflected APIs.
        with patch.dict(sys.modules,{"unreal":types.ModuleType("unreal")}):
            with patch.object(sys,"path",[x for x in sys.path if x and Path(x).resolve()!=P.resolve()]):
                ns=runpy.run_path(str(P/"create_fixture.py"),run_name="fixture_import_only")
        self.assertEqual(ns["P"],SPEC)
    def denied(self,edit):
        p=copy.deepcopy(SPEC);edit(p)
        with self.assertRaises((ValueError,KeyError,TypeError)):validate_spec(p)
    def test_original_map(self):self.denied(lambda p:p.update(map="/AST_PWGv3/Maps/L_PWGv3_Sandbox"))
    def test_force(self):self.denied(lambda p:p.update(noForcedMovement=False))
    def test_approval(self):self.denied(lambda p:p.update(requiresSeparateConductorDecision=False))
    def test_midpoint(self):self.denied(lambda p:p["authored"].update(mountX=-340))
    def test_native_starts(self):self.denied(lambda p:p["playerStarts"][0].update(location=[-440,0,126]))
    def test_duplicate_tag(self):self.denied(lambda p:p["playerStarts"][1].update(tag="PWGv3_P1"))
    def test_wrong_floor(self):self.denied(lambda p:p["floor"].update(location=[0,0,0]))
    def test_bg_collision(self):self.denied(lambda p:p["background"].update(collision=True))
    def test_unlit(self):self.denied(lambda p:p["lights"][0].update(intensity=0))
    def test_missing_optin(self):self.denied(lambda p:p["requiredOptIn"].remove("PWGv3J3PhysicalFixturePilot"))
if __name__=="__main__":unittest.main(verbosity=2)
