"""Changed-risk integration tests. No actual native capture or external attestation."""
import copy
import hashlib
from itertools import combinations
import json
from pathlib import Path
import sys
import unittest
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[5]
sys.path.insert(0,str(HERE.parent/"M0ReceiptReview"))
# Reuse existing synthetic fixture constructors, not their unittest suite.
from test_review_receipt import fixture,raw,PEER,CPP
from test_measurement_receipt import rig
from mass_projection import NATIVE_SOURCE,NATIVE_DLL
from bundle_review import process
BASE=ROOT/"Docs/Stages/GP-020/Tasks/GP-020-RIG"
SPEC=(BASE/"RIG-DiagnosticRequirements-v1.json").read_bytes()
DESC=(BASE/"B010-CompleteAuthoredReference.json").read_bytes()
def inputs():
    c,co,cl,ce=fixture(False);p,po,pl,pe=fixture(True)
    for k,v in (("run","control"),("nonce","control-nonce")):
        c[k]=cl[k]=ce[k]=v
    cl["pid"]=cl["observationPid"]=cl["capturePid"]=456
    for b in p["bodies"]:b["mass_local"]["translation_cm"]=[0.,0.,0.]
    p["authored_pair_policy_not_solver"]=[{"a":a,"b":b,"asset_disable_entry_present":False}
        for a,b in combinations(sorted(x["id"] for x in p["bodies"]),2)]
    _,expected=rig()
    expected["identity"]["sourceCommit"]=NATIVE_SOURCE
    expected["identity"]["candidateDllSha256"]=NATIVE_DLL
    full={"rig_expected":expected,"raw_expected":pe,
          "plane_frame":{"originCm":[0,0,0],"axes":[[1,0,0],[0,0,1],[0,-1,0]],"uniformScale":1}}
    return c,co,cl,ce,p,po,pl,full
def invoke(c,co,cl,ce,p,po,pl,pe,spec=SPEC,desc=DESC):
    cr,cor,pr,por=raw(c),raw(co),raw(p),raw(po)
    cl={**cl,"rawSha256":hashlib.sha256(cr).hexdigest(),"observationSha256":hashlib.sha256(cor).hexdigest()}
    pl={**pl,"rawSha256":hashlib.sha256(pr).hexdigest(),"observationSha256":hashlib.sha256(por).hexdigest()}
    return process(cr,cor,cl,ce,pr,por,pl,pe,spec,desc,PEER,CPP)
class Tests(unittest.TestCase):
    def test_exact_joint_consumers_same_positive_bytes(self):
        x=invoke(*inputs())
        self.assertEqual(x["status"],"PARSED_SCOPED_PARTIAL")
        self.assertEqual(x["massAndJointReview"]["projectedCount"],23)
        self.assertEqual(x["pairEvidence"]["pairCount"],253)
        self.assertEqual(x["pairEvidence"]["effectivePairDecisionsKnown"],0)
        self.assertEqual(x["positive"]["rawSha256"],x["massAndJointReview"]["rawSha256"])
        self.assertEqual(x["positive"]["rawSha256"],x["pairEvidence"]["rawSha256"])
        self.assertNotEqual(x["control"]["rawSha256"],x["positive"]["rawSha256"])
        self.assertFalse(any(x[k] for k in ("nativeParameterAcceptance","visualAcceptance","solverAdmission",
                                            "sameCompletedStepProven","restoreVerifiedByThisTool","runtimeAttestationVerifiedByThisTool")))
    def test_fresh_control_run_nonce_must_both_differ(self):
        for k in ("run","nonce"):
            a=list(inputs());a[0][k]=a[2][k]=a[3][k]=a[7]["raw_expected"][k]
            with self.assertRaises(ValueError):invoke(*a)
    def test_positive_mapping_must_match_independent_launch(self):
        a=list(inputs());a[7]["rig_expected"]["native_paths"]["mesh_component"]+="wrong"
        with self.assertRaises(ValueError):invoke(*a)
    def test_exact_partial_guard_survives_actual_field_processing_gap(self):
        a=list(inputs());a[4]["components"]=[];a[4]["bodies"]=[];a[4]["constraints"]=[]
        a[4]["issues"]=["RIG_BONE_IDENTITY"];del a[4]["authored_pair_policy_not_solver"]
        x=invoke(*a)
        self.assertEqual(x["status"],"PARSED_SCOPED_PARTIAL_WITH_GAPS")
        self.assertEqual(x["positive"]["status"],"POSITIVE_NATIVE_GUARD_IDENTITY_ONLY")
        self.assertIsNone(x["massAndJointReview"]);self.assertIsNone(x["pairEvidence"])
        self.assertEqual(len(x["processingGaps"]),2)
    def test_pair_descriptor_failure_preserves_mass_only(self):
        x=invoke(*inputs(),desc=DESC+b" ")
        self.assertIsNone(x["pairEvidence"]);self.assertEqual(x["massAndJointReview"]["projectedCount"],23)
        self.assertEqual(x["processingGaps"][0]["stage"],"PAIR_EVIDENCE")
    def test_external_attestation_flags_cannot_be_inferred(self):
        a=list(inputs());a[6]["loadedDllSha256"]="0"*64
        with self.assertRaises(ValueError):invoke(*a)
    def test_no_reusing_positive_as_control(self):
        a=list(inputs());a[2]["rigMeasurementFlag"]=True
        with self.assertRaises(ValueError):invoke(*a)
if __name__=="__main__":unittest.main(verbosity=2)
