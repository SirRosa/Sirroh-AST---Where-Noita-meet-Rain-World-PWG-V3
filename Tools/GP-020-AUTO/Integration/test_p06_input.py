"""P06 changed scope and reporting only; synthetic, no gameplay proof."""
import json,os,unittest
from pathlib import Path
from native_session import *
class P06(unittest.TestCase):
    def test_explicit_scope(self):
        c=json.loads(Path(os.environ["P06_FIXTURE_CONFIG"]).read_text())
        config_validate(c,"preprobe")
        self.assertEqual(topology_scope(c),"UE_NATIVE_HOST_INPUT_ONLY")
        for bad in ({**c,"version":2},{**c,"version":3,"mode":"mp"},{**c,"cases":[{**x,"capture":True} if x["kind"]=="move" else x for x in c["cases"]]}):
            with self.assertRaises(RuntimeError):config_validate(bad,"preprobe")
        old={**c,"version":2,"cases":[{**x,"capture":x["kind"]=="move"} for x in c["cases"]]}
        config_validate(old,"preprobe");self.assertEqual(topology_scope(old),"UE_NATIVE_HOST_SMOKE")
    def test_input_only_report(self):
        c=json.loads(Path(os.environ["P06_FIXTURE_CONFIG"]).read_text())
        z={"status":"FAIL","runtime_attempted":True,"cases":[{"kind":"move","raw_status":"FAIL","visual_status":"NOT_RUN"}],"focus_policy":"observed_focus_tolerated","owned_remaining":[],"cleanup_errors":[],"protected_match":True}
        g=host_gate_summary(z,True,c["cases"]);self.assertEqual(g["G2"]["status"],"FAIL");self.assertEqual(g["G4"]["status"],"NOT_RUN");self.assertEqual(g["G3"]["status"],"NOT_RUN")
        z["cases"][0].update(raw_status="PASS",visual_status="NOT_RUN")
        self.assertEqual(host_gate_summary(z,True,c["cases"])["G2"]["status"],"PASS_SCOPED")
        old=[{**x,"capture":x["kind"]=="move"} for x in c["cases"]]
        z["cases"][0].update(raw_status="FAIL",visual_status="FAIL")
        self.assertEqual(host_gate_summary(z,True,old)["G4"]["status"],"FAIL")
if __name__=="__main__":unittest.main(verbosity=2)
