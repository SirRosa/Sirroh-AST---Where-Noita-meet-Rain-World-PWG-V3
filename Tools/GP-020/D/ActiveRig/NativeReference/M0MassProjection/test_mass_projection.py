"""Only synthetic exact native-receipt-shaped tests, no native evidence."""
import copy
import hashlib
import json
import math
import os
from pathlib import Path
import sys
import unittest
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[5]
PEER=Path(sys.argv.pop(1)).resolve()
os.environ["GP020_RIG_REFERENCE"]=str(ROOT)
sys.path.insert(0,str(PEER.parent))
from test_measurement_receipt import rig,ident
from mass_projection import extract,NATIVE_SOURCE,NATIVE_DLL

SPEC=(ROOT/"Docs/Stages/GP-020/Tasks/GP-020-RIG/RIG-DiagnosticRequirements-v1.json").read_bytes()
def fixture():
    raw,e=rig()
    e["identity"]["sourceCommit"]=NATIVE_SOURCE
    e["identity"]["candidateDllSha256"]=NATIVE_DLL
    for b in raw["bodies"]:
        # Correct the peer's intentionally generic T placeholders into
        # exact COM-local/world closure for this new numerical test.
        b["mass_local"]["translation_cm"]=[0.,0.,0.]
    expect={"rig_expected":e,"raw_expected":ident("RIG"),"plane_frame":
        {"originCm":[0.,0.,0.],"axes":[[1,0,0],[0,0,1],[0,-1,0]],"uniformScale":1}}
    return raw,expect
def packet_bytes(raw):return json.dumps(raw,allow_nan=False).encode()
def run(raw,expected):
    data=packet_bytes(raw)
    return extract(data,hashlib.sha256(data).hexdigest(),SPEC,expected,PEER)
def row_for(report,bone):return next(r for r in report["rows"] if r["bone"]==bone)
class Tests(unittest.TestCase):
    def test_exact_complete_field_projection_still_not_admission(self):
        raw,e=fixture();x=run(raw,e)
        self.assertEqual((x["bodyCount"],x["projectedCount"],x["observedIndependentMassCount"]),(23,23,23))
        self.assertEqual(x["observedIndependentMassSumKg"],69)
        self.assertFalse(x["solverAdmission"]);self.assertFalse(x["wholeRigMassMatchProven"])
        self.assertFalse(x["coherentCompletedStep"]);self.assertFalse(x["nativeAttestationVerifiedByThisTool"])
        self.assertFalse(x["oracleResult"]["parameterFieldsComplete"])
        self.assertAlmostEqual(x["rows"][0]["projection"]["inertiaAboutCOMKgM2"],.0002)
    def test_rotated_mass_basis_and_nonzero_offset(self):
        raw,e=fixture();b=raw["bodies"][0];q=[0,0,math.sqrt(.5),math.sqrt(.5)]
        b["mass_local"]["rotation_xyzw"]=q;b["mass_world"]["rotation_xyzw"]=q
        b["mass_local"]["translation_cm"]=[2,4,6]
        b["mass_world"]["translation_cm"]=[3,6,9]
        b["principal_inertia_kg_cm2"]=[100,200,300]
        p=row_for(run(raw,e),b["id"])["projection"]
        self.assertEqual(p["bodyOriginPlaneCm"],[1,3]);self.assertEqual(p["comPlaneCm"],[3,9])
        self.assertEqual(p["localComAtSnapshotAngleZeroCm"],[2,6])
        self.assertAlmostEqual(p["inertiaAboutCOMKgM2"],.01)
        self.assertFalse(p["bindAlignedTransferProven"])
    def test_body_rotation_and_explicit_plane_origin(self):
        raw,e=fixture();b=raw["bodies"][0];q=[0,math.sqrt(.5),0,math.sqrt(.5)]
        b["body_world"]["rotation_xyzw"]=q;b["mass_world"]["rotation_xyzw"]=q
        b["mass_local"]["translation_cm"]=[3,0,0];b["mass_world"]["translation_cm"]=[1,2,0]
        e["plane_frame"]["originCm"]=[1,0,1]
        p=row_for(run(raw,e),b["id"])["projection"]
        self.assertAlmostEqual(p["localComAtSnapshotAngleZeroCm"][0],0,places=10)
        self.assertAlmostEqual(p["localComAtSnapshotAngleZeroCm"][1],-3)
        self.assertAlmostEqual(p["comPlaneCm"][1],-1)
    def test_inconsistent_native_frames_not_filled(self):
        raw,e=fixture();b=raw["bodies"][0]
        b["mass_local"]["translation_cm"]=[1,0,0]
        x=run(raw,e);r=row_for(x,b["id"])
        self.assertEqual(x["projectedCount"],22);self.assertEqual(r["massKg"],3)
        self.assertIsNone(r["projection"]);self.assertIn("closure",r["reason"])
    def test_kinematic_explicit(self):
        raw,e=fixture();b=raw["bodies"][0];b["native_external_state"]="KINEMATIC"
        x=run(raw,e);r=row_for(x,b["id"])
        self.assertEqual(x["projectedKinematicCount"],1);self.assertEqual(r["status"],"GT_KINEMATIC_PROJECTION_ONLY")
        self.assertFalse(r["solverAdmission"])
    def test_missing_and_alias_never_inferred(self):
        raw,e=fixture();missing=raw["bodies"].pop()["id"]
        b=raw["bodies"][1]
        for k in ("mass_kg","principal_inertia_kg_cm2","mass_world","mass_local","body_world","linear_velocity_cm_s","angular_velocity_rad_s","shapes"):
            b.pop(k)
        b["snapshot_handle_id"]=raw["bodies"][0]["snapshot_handle_id"]
        b["measurement_gap"]="ALIASED_OR_WELDED_NOT_INDEPENDENT";b["welded"]=True
        x=run(raw,e)
        self.assertEqual(x["projectedCount"],20)
        for bone in (missing,b["id"],raw["bodies"][0]["id"]):
            r=row_for(x,bone);self.assertIsNone(r["massKg"]);self.assertIsNone(r["projection"])
    def test_separate_capsule_comparison_is_not_mass_admission(self):
        raw,e=fixture()
        path=raw["pawn"]+".CapsuleComponent"
        b=copy.deepcopy(raw["bodies"][0])
        b.update(id="capsule",component=path,bone="None",body_instance_id="capsule",
                 original_body_setup=path+":BodySetup",weld_root_id="capsule",snapshot_handle_id="h23",mass_kg=80.)
        for shape in b["shapes"]:
            shape.update(actual_actor_id="h23",original_body_id="capsule")
        raw["bodies"].append(b)
        raw["components"].append({"path":path,"owner":raw["pawn"],"class":"/Script/Engine.CapsuleComponent",
                                  "body_setup":b["original_body_setup"],"valid_physics_state":True})
        self.assertIsNone(run(raw,e)["capsule"]["massKg"])
        e["capsule_path"]=path
        x=run(raw,e)
        self.assertEqual(x["capsule"]["massKg"],80)
        self.assertEqual(x["capsule"]["observedDifferenceKg"],-11)
        self.assertFalse(x["capsule"]["massMatchProven"])
        self.assertFalse(x["wholeRigMassMatchProven"])
        raw["bodies"].pop(0)
        x=run(raw,e)
        self.assertEqual(x["capsule"]["massKg"],80)
        self.assertIsNone(x["capsule"]["observedDifferenceKg"])
        raw["components"][-1]["owner"]="foreign"
        self.assertIsNone(run(raw,e)["capsule"]["massKg"])
    def test_ordered_native_proxy_read_preserves_raw_frames_and_unknown_admission(self):
        raw,e=fixture();j=raw["constraints"][0];by={b["id"]:b for b in raw["bodies"]}
        j.update(endpoint_a=j["bone_a"],endpoint_b=j["bone_b"],
                 native_endpoint_a_handle_id=by[j["bone_a"]]["snapshot_handle_id"],
                 native_endpoint_b_handle_id=by[j["bone_b"]]["snapshot_handle_id"],
                 native_joint_read_lock="EXACT_FIXTURE_SCENE_EXTERNAL",legacy_scene_relation="NULL",
                 instance_terminated=False,broken=False,breaking=False,force_step_verified=False,
                 native_proxy_collision_enabled=True,profile_disable_collision=False,
                 projection_enabled=False,mass_conditioning_enabled=False,shock_propagation_enabled=False,
                 linear_motion_raw=[0,1,2],angular_motion_raw=[2,1,0],
                 native_proxy_angular_limits_raw_rad=[.1,.2,.3],native_proxy_linear_limit_cm=2.)
        for key in ("native_handle_present","native_instance_userdata_matches","native_joint_solver_matches",
                    "native_endpoint_a_matches","native_endpoint_b_matches","native_endpoint_binding_verified","valid_joint_handle"):
            j[key]=True
        for key in ("instance_frame_a","instance_frame_b","native_proxy_frame_a","native_proxy_frame_b"):
            j[key]=copy.deepcopy(raw["bodies"][0]["body_world"])
        x=run(raw,e);row=x["joints"][0]
        self.assertEqual(x["orderedProxyReadCount"],1)
        self.assertEqual(row["proxy"]["angularLimitsRawRad"],[.1,.2,.3])
        self.assertIsNone(row["planarLimitRad"])
        self.assertEqual(row["solverPairDecision"],"UNKNOWN")
        self.assertFalse(row["proxy"]["activeSolverConstraintProven"])
        self.assertFalse(row["forceStepVerified"])
        j["native_endpoint_a_handle_id"],j["native_endpoint_b_handle_id"]=j["native_endpoint_b_handle_id"],j["native_endpoint_a_handle_id"]
        self.assertEqual(run(raw,e)["orderedProxyReadCount"],0)
    def test_identity_raw_hash_and_plane_drift_refused(self):
        raw,e=fixture();data=packet_bytes(raw)
        with self.assertRaises(ValueError):extract(data,"0"*64,SPEC,e,PEER)
        other=copy.deepcopy(e);other["rig_expected"]["identity"]["candidateDllSha256"]="0"*64
        with self.assertRaises(ValueError):run(raw,other)
        other=copy.deepcopy(e);other["rig_expected"]["identity"]["nonce"]="wrong"
        with self.assertRaises(ValueError):run(raw,other)
        other=copy.deepcopy(e);other["plane_frame"]["axes"]=[[1,0,0],[0,1,0],[0,0,1]]
        with self.assertRaises(ValueError):run(raw,other)
        with self.assertRaises(ValueError):extract(data,hashlib.sha256(data).hexdigest(),SPEC+b" ",e,PEER)
if __name__=="__main__":unittest.main(verbosity=2)
