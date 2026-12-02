"""Synthetic raw evidence joined to exact real authored geometry."""
import copy
import hashlib
import json
import os
from itertools import combinations
from pathlib import Path
import sys
import unittest
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[5]
PEER=Path(sys.argv.pop(1)).resolve()
os.environ["GP020_RIG_REFERENCE"]=str(ROOT)
sys.path.insert(0,str(PEER.parent))
from test_measurement_receipt import rig,ident
from pair_evidence import extract
from mass_projection import NATIVE_SOURCE,NATIVE_DLL
BASE=ROOT/"Docs/Stages/GP-020/Tasks/GP-020-RIG"
SPEC=(BASE/"RIG-DiagnosticRequirements-v1.json").read_bytes()
DESC=(BASE/"B010-CompleteAuthoredReference.json").read_bytes()
def fixture():
    raw,e=rig();e["identity"]["sourceCommit"]=NATIVE_SOURCE;e["identity"]["candidateDllSha256"]=NATIVE_DLL
    raw["authored_pair_policy_not_solver"]=[{"a":a,"b":b,"asset_disable_entry_present":False}
        for a,b in combinations(sorted(x["id"] for x in raw["bodies"]),2)]
    return raw,{"rig_expected":e,"raw_expected":ident("RIG")}
def run(raw,e):
    b=json.dumps(raw).encode();return extract(b,hashlib.sha256(b).hexdigest(),SPEC,DESC,e,PEER)
def find(x,a,b):return next(r for r in x["rows"] if {r["a"],r["b"]}=={a,b})
class Tests(unittest.TestCase):
    def test_exact_253_pairs_and_high_bit_remain_unknown(self):
        raw,e=fixture();x=run(raw,e)
        self.assertEqual((x["pairCount"],x["shapeBitPairCount"],x["shapeRosterKnownCount"],x["assetTableRowsObserved"]),(253,253,23,253))
        self.assertGreater(x["authoredBindNonadjacentOverlapCount"],0)
        self.assertGreater(x["authoredBindDepthSeparatedOverlapCount"],0)
        self.assertEqual(x["authoredOverlapWithMutualBlockSimulationBits"],x["authoredBindOverlapCount"])
        self.assertEqual(x["effectivePairDecisionsKnown"],0)
        self.assertTrue(all(r["effectivePairDecision"]=="UNKNOWN" and not r["solverAdmission"] for r in x["rows"]))
    def test_asset_absence_false_true_differ(self):
        raw,e=fixture();rows=raw["authored_pair_policy_not_solver"]
        rows[0].update(asset_disable_entry_present=True,asset_disable_entry=True)
        rows[1].update(asset_disable_entry_present=True,asset_disable_entry=False)
        x=run(raw,e)
        self.assertEqual(x["rows"][0]["assetTable"]["disableValue"],True)
        self.assertIn("ASSET_DISABLED_BUT_MUTUAL_BLOCK_BITS",x["rows"][0]["reviewFlags"])
        self.assertEqual(x["rows"][1]["assetTable"]["disableValue"],False)
        self.assertIsNone(x["rows"][2]["assetTable"]["disableValue"])
        del raw["authored_pair_policy_not_solver"]
        y=run(raw,e);self.assertEqual(y["assetTableRowsObserved"],0)
        self.assertTrue(all(r["assetTable"] is None for r in y["rows"]))
    def test_missing_shape_owner_or_filter_is_not_no_collision(self):
        for key,value in (("original_body_id",""),("filter_valid",False),("sim_filter_valid",False)):
            raw,e=fixture();b=raw["bodies"][0];b["shapes"][0][key]=value
            x=run(raw,e)
            self.assertEqual(x["shapeBitPairCount"],231)
            self.assertEqual(x["shapeRosterKnownCount"],22)
            self.assertTrue(all(r["shapePairBitObservations"] is None and r["effectivePairDecision"]=="UNKNOWN"
                for r in x["rows"] if b["id"] in (r["a"],r["b"])))
    def test_explicit_non_sim_shape_separate_from_bits(self):
        raw,e=fixture();a,b=raw["bodies"][:2];a["shapes"][0]["simulation_shape"]=False
        row=find(run(raw,e),a["id"],b["id"])
        self.assertTrue(row["shapePairBitObservations"][0]["mutualBlockBits"])
        self.assertFalse(row["anyMutualBlockSimulationBits"])
        self.assertEqual(row["effectivePairDecision"],"UNKNOWN")
    def test_multiple_shapes_must_all_be_observed(self):
        raw,e=fixture();a,b=raw["bodies"][:2];shape=copy.deepcopy(a["shapes"][0]);shape["index"]=1
        shape["block_mask64"]="0000000000000000";a["shapes"].append(shape)
        row=find(run(raw,e),a["id"],b["id"])
        self.assertEqual(len(row["shapePairBitObservations"]),2)
        self.assertTrue(row["anyMutualBlockSimulationBits"])
        self.assertFalse(row["shapePairBitObservations"][1]["mutualBlockBits"])
        a["shapes"][1]["original_body_id"]=""
        self.assertIsNone(find(run(raw,e),a["id"],b["id"])["shapePairBitObservations"])
    def test_incomplete_or_duplicate_asset_table_refused(self):
        raw,e=fixture();raw["authored_pair_policy_not_solver"].pop()
        with self.assertRaises(ValueError):run(raw,e)
        raw,e=fixture();raw["authored_pair_policy_not_solver"][0]=raw["authored_pair_policy_not_solver"][1]
        with self.assertRaises(ValueError):run(raw,e)
        raw,e=fixture();raw["authored_pair_policy_not_solver"][0]["asset_disable_entry"]=False
        with self.assertRaises(ValueError):run(raw,e)
    def test_ordered_proxy_distinct_from_asset(self):
        raw,e=fixture();j=raw["constraints"][0];by={b["id"]:b for b in raw["bodies"]}
        j.update(endpoint_a=j["bone_a"],endpoint_b=j["bone_b"],
                 native_endpoint_a_handle_id=by[j["bone_a"]]["snapshot_handle_id"],
                 native_endpoint_b_handle_id=by[j["bone_b"]]["snapshot_handle_id"],
                 native_joint_read_lock="EXACT_FIXTURE_SCENE_EXTERNAL",legacy_scene_relation="NULL",
                 instance_terminated=False,broken=False,breaking=False,force_step_verified=False,
                 native_proxy_collision_enabled=True,profile_disable_collision=True,
                 projection_enabled=False,mass_conditioning_enabled=False,shock_propagation_enabled=False,
                 linear_motion_raw=[0,1,2],angular_motion_raw=[2,1,0],
                 native_proxy_angular_limits_raw_rad=[.1,.2,.3],native_proxy_linear_limit_cm=2.)
        for k in ("native_handle_present","native_instance_userdata_matches","native_joint_solver_matches",
                    "native_endpoint_a_matches","native_endpoint_b_matches","native_endpoint_binding_verified","valid_joint_handle"):j[k]=True
        for k in ("instance_frame_a","instance_frame_b","native_proxy_frame_a","native_proxy_frame_b"):
            j[k]=copy.deepcopy(raw["bodies"][0]["body_world"])
        asset=next(r for r in raw["authored_pair_policy_not_solver"] if {r["a"],r["b"]}=={j["bone_a"],j["bone_b"]})
        asset.update(asset_disable_entry_present=True,asset_disable_entry=True)
        x=run(raw,e);row=find(x,j["bone_a"],j["bone_b"])
        self.assertEqual(x["orderedGTProxyRowsObserved"],1)
        self.assertIn("GT_PROXY_AND_PROFILE_COLLISION_FLAGS_DIFFER",row["reviewFlags"])
        self.assertIn("ASSET_DISABLED_BUT_GT_PROXY_COLLISION_ENABLED",row["reviewFlags"])
        self.assertEqual(row["effectivePairDecision"],"UNKNOWN")
        j["native_endpoint_a_handle_id"]="h999"
        self.assertIsNone(find(run(raw,e),j["bone_a"],j["bone_b"])["gtJointProxy"])
    def test_source_hash_drift_rejected(self):
        raw,e=fixture();b=json.dumps(raw).encode()
        with self.assertRaises(ValueError):extract(b,"0"*64,SPEC,DESC,e,PEER)
        with self.assertRaises(ValueError):extract(b,hashlib.sha256(b).hexdigest(),SPEC,DESC+b" ",e,PEER)
if __name__=="__main__":unittest.main(verbosity=2)
