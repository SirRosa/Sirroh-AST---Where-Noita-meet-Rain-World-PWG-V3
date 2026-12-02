"""Synthetic evidence only. Exact B035 source/receiver pinned in CI."""
import copy
import hashlib
import json
import os
from pathlib import Path
import sys
import unittest
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[5]
PEER=Path(sys.argv.pop(1)).resolve()
CPP=Path(sys.argv.pop(1)).resolve()
os.environ["GP020_RIG_REFERENCE"]=str(ROOT)
sys.path.insert(0,str(PEER.parent))
from test_measurement_receipt import rig,packet,ident
from review_receipt import review,MAP_SHA,END_ISSUES
from mass_projection import NATIVE_SOURCE,NATIVE_DLL
from test_fixture import example
def raw(x):return json.dumps(x,allow_nan=False).encode()
def fixture(positive=True):
    p,_=rig();o=example();pawn=o["pawns"][0];mesh=pawn["meshes"][0]
    o["unavailable"]={}
    for label,row,key in (("pawn.initialized",pawn,"initialized"),("pawn.begunPlay",pawn,"begunPlay"),
            ("mesh.registered",mesh,"registered"),("mesh.begunPlay",mesh,"begunPlay"),
            ("mesh.meshTemplate",mesh,"meshTemplate"),("mesh.bodyCount",mesh,"bodyCount"),("mesh.jointCount",mesh,"jointCount")):
        row[key]=None;o["unavailable"][label]="NOT_UFUNCTION"
    p["issues"]=sorted(END_ISSUES)
    if not positive:
        p=packet("RIG")
        for key in ("world","role"):p.pop(key)
        p["issues"]=["RIG_SCOPE_NOT_ENABLED"]
    e=ident("RIG")
    l={"sourceCommit":NATIVE_SOURCE,"loadedDllSha256":NATIVE_DLL,"mapSha256":MAP_SHA,"engineCL":56057345,
       "buildId":"55116800","pid":123,"observationPid":123,"capturePid":123,
       "loadedModulePath":"C:/Project/Plugins/GP020Measurement/Binaries/Win64/UnrealEditor-GP020Measurement.dll",
       "captureCount":1,"calledWithActualMesh":True,"generalMeasurementFlag":True,"rigFixtureFlag":True,
       "clockFlag":False,"rigMeasurementFlag":positive,"world":o["world"],"pawn":pawn["path"],
       "meshComponent":mesh["path"],"run":e["run"],"nonce":e["nonce"]}
    return p,o,l,e
def run(p,o,l,e):
    r,ob=raw(p),raw(o)
    l={**l,"rawSha256":hashlib.sha256(r).hexdigest(),"observationSha256":hashlib.sha256(ob).hexdigest()}
    return review(r,ob,l,e,PEER,CPP)
class Tests(unittest.TestCase):
    def test_native_and_independent_remain_distinct(self):
        p,o,l,e=fixture();x=run(p,o,l,e)
        self.assertEqual(x["status"],"POSITIVE_NATIVE_GUARD_IDENTITY_ONLY")
        self.assertEqual(len(x["independentUnavailable"]),7)
        self.assertEqual(len(x["nativeGuardCorroboration"]),7)
        self.assertFalse(x["originalStrictContractPassed"])
        self.assertFalse(x["runtimeAttestationVerifiedByThisTool"])
        self.assertFalse(x["visualAcceptance"]);self.assertFalse(x["solverAdmission"])
        self.assertTrue(x["nativeEndMarkerSeen"]);self.assertEqual(x["nativePhysicalRows"],23)
        self.assertIsNone(o["pawns"][0]["initialized"])
    def test_control_has_no_native_guard_evidence(self):
        p,o,l,e=fixture(False);x=run(p,o,l,e)
        self.assertEqual(x["status"],"CONTROL_SCOPE_REJECTION_ONLY")
        self.assertEqual(x["nativeGuardCorroboration"],[])
        p["world"]=o["world"]
        with self.assertRaises(ValueError):run(p,o,l,e)
    def test_negative_control_cannot_pass_positive(self):
        p,o,l,e=fixture(False);l["rigMeasurementFlag"]=True
        with self.assertRaises(ValueError):run(p,o,l,e)
    def test_positive_cannot_pass_negative(self):
        p,o,l,e=fixture();l["rigMeasurementFlag"]=False
        with self.assertRaises(ValueError):run(p,o,l,e)
    def test_false_is_not_unknown(self):
        p,o,l,e=fixture();o["pawns"][0]["initialized"]=False
        with self.assertRaises(ValueError):run(p,o,l,e)
    def test_missing_reason_is_not_unknown(self):
        p,o,l,e=fixture();del o["unavailable"]["mesh.registered"]
        with self.assertRaises(ValueError):run(p,o,l,e)
    def test_independent_roster_and_binding(self):
        for key,value in (("originalClassCount",0),("gameMode","other"),("role","client")):
            p,o,l,e=fixture();o[key]=value
            with self.assertRaises(ValueError):run(p,o,l,e)
        p,o,l,e=fixture();p["mesh_component"]+="wrong"
        with self.assertRaises(ValueError):run(p,o,l,e)
    def test_exact_native_source_launch_and_process(self):
        for key,value in (("loadedDllSha256","0"*64),("mapSha256","0"*64),("observationPid",456),("captureCount",2),("clockFlag",True),("calledWithActualMesh",False)):
            p,o,l,e=fixture();l[key]=value
            with self.assertRaises(ValueError):run(p,o,l,e)
    def test_hash_and_native_fatal_precondition(self):
        p,o,l,e=fixture()
        with self.assertRaises(ValueError):review(raw(p),raw(o),{**l,"rawSha256":"0"*64},e,PEER,CPP)
        p["issues"].append("RIG_FIXTURE_OR_IDENTITY")
        with self.assertRaises(ValueError):run(p,o,l,e)
    def test_partial_read_after_identity_not_complete(self):
        p,o,l,e=fixture();p["bodies"]=[];p["constraints"]=[];p["issues"]=["RIG_BONE_IDENTITY"]
        x=run(p,o,l,e)
        self.assertEqual(x["status"],"POSITIVE_NATIVE_GUARD_IDENTITY_ONLY")
        self.assertFalse(x["nativeEndMarkerSeen"]);self.assertFalse(x["physicalParametersComplete"])
    def test_visual_failure_separate(self):
        p,o,l,e=fixture();o["visual"]["bothLightsEnabledPositiveIntensity"]=False
        x=run(p,o,l,e);self.assertFalse(x["visualMetadataReady"]);self.assertEqual(len(x["nativeGuardCorroboration"]),7)
    def test_full_independent_contract_remains_unchanged(self):
        p,o,l,e=fixture();o=example()
        x=run(p,o,l,e);self.assertTrue(x["originalStrictContractPassed"]);self.assertEqual(x["nativeGuardCorroboration"],[])
        self.assertFalse(x["visualAcceptance"])
if __name__=="__main__":unittest.main(verbosity=2)
