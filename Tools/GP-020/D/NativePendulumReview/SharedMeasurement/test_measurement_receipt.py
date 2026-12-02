import copy
import json
import math
import os
from pathlib import Path
import sys
import unittest
from measurement_receipt import *

W="/Game/__PWGv3_Tester01_B001/UEDPIE_0_L_NativeReference.L_NativeReference"
PREFIX=W+":PersistentLevel."
RW="/Game/__PWGv3_Tester02_RIG_M0_R02/UEDPIE_0_L_RigNativeReference.L_RigNativeReference"
P=RW+":PersistentLevel.BP_SirrohCharacter_C_0"
M=P+".SkeletalMesh"
RUN="tester-m0"
NONCE="unique-receipt"
RIG_REF="3a7d06909f27e104167cb0dbbc7073e7d7e6889a"
ROOT=Path(os.environ["GP020_RIG_REFERENCE"])
SPEC=json.loads((ROOT/"Docs/Stages/GP-020/Tasks/GP-020-RIG/RIG-DiagnosticRequirements-v1.json").read_text(encoding="utf-8"))
sys.path.insert(0,str(ROOT/"Tools/GP-020/D/ActiveRig/NativeReference"))
from rig_diagnostic_contract import validate as rig_validate

T={"translation_cm":[1.,2.,3.],"rotation_xyzw":[0.,0.,0.,1.],"scale":[1.,1.,1.]}
def ident(mode):
    return {"mode":mode,"run":RUN,"nonce":NONCE,"world":RW if mode=="RIG" else W,"role":"authority_sp"}
def packet(mode):
    return {**ident(mode),"schema":SCHEMA,"status":"PARTIAL_OR_BLOCKED",
            "admission":False,"force_free_proven":False,"solver_time_verified":False,
            "solver_time_s":None,"solver_dt_s":None,
            "scope":"GT_SCENE_READ_SNAPSHOT_NOT_SOLVER_STEP",
            "coherence":"NONCOHERENT_GROUPS_NO_SOLVER_STEP","filter_layout":LAYOUT,
            "expected_native_baseline":BASE,"expected_engine_cl":56057345,"actual_engine_cl":56057345,
            "gt_frame":"12345678901234567","issues":["CLOCK_UNVERIFIED"],"bodies":[],"components":[],"constraints":[]}
def component(path):
    return {"path":path}
def body(id_,comp,actor="h0",bone="None"):
    return {"id":id_,"component":comp,"bone":bone,"valid_body":True,"original_instance_present":True,
            "body_instance_id":id_,"original_handle_present":True,"original_component_matches":True,
            "welded":False,"weld_root_id":id_,"snapshot_handle_id":actor,
            "mass_kg":3.0,"principal_inertia_kg_cm2":[1.0,2.0,3.0],"body_world":copy.deepcopy(T),
            "mass_world":copy.deepcopy(T),"mass_local":copy.deepcopy(T),"linear_velocity_cm_s":[100,0,0],"angular_velocity_rad_s":[0,.15,0],
            "body_profile":"PhysicsActor","native_external_state":"SIMULATED","component_response64":[0]*64,
            "shapes":[{"index":0,"actual_actor_id":actor,"original_body_id":id_,"filter_valid":True,"sim_filter_valid":True,
                       "block_mask64":"8000000000000000","overlap_mask64":"0000000000000001","channel_mask64":"8000000000000000",
                       "object_channel":63,"filter_flags":1,"mask_filter":0,"simulation_shape":True,"query_shape":True}]}
def pendulum():
    p=packet("PENDULUM");r=PREFIX+"BP_Pendulum_C_0.PhysicsRod";b=PREFIX+"BP_Pushable_U_Crate_C_0.PullPushObject"
    p["components"]=[component(r),component(b)]
    p["bodies"]=[body("rod",r),body("payload",b,"h1")]
    return p
def rig():
    p=packet("RIG")
    p.update({"pawn":P,"mesh_component":M,"mesh":SPEC["assets"]["mesh"],"skeleton":SPEC["assets"]["skeleton"],
              "physics_asset":SPEC["assets"]["physicsAsset"],"animation_class":SPEC["assets"]["animationClass"],
              "mesh_template_verified":SPEC["assets"]["meshTemplate"]})
    p["components"]=[{**component(M),"owner":P}]
    for i,b in enumerate(SPEC["bodyIds"]):
        q=body(b["bone"],M,"h"+str(i),b["bone"])
        q["original_body_setup"]=SPEC["assets"]["physicsAsset"]+":"+b["setup"];p["bodies"].append(q)
    for j in SPEC["constraintIds"]:
        p["constraints"].append({"id":j["template"],"joint_name":j["jointName"],"bone_a":j["child"],"bone_b":j["parent"],"force_step_verified":False})
    expected={"scope":"M0","identity":{"engineCL":56057345,"candidateDllSha256":"a"*64,"sourceCommit":"b"*40,
                  "run":RUN,"nonce":NONCE,"worldId":"fixture","pawnId":"pawn","incarnation":"i1","role":"authority_sp"},
              "binding":{**{k:SPEC["assets"][k] for k in ("pawnClass","mesh","skeleton","physicsAsset","animationClass")},"componentOwnerId":"pawn"},
              "native_paths":{"world":RW,"pawn":P,"mesh_component":M}}
    return p,expected

class TestReceipt(unittest.TestCase):
    def test_exact_pendulum_and_high_bit(self):
        p=pendulum();v=validate(load(json.dumps(p)),ident("PENDULUM"))
        self.assertEqual(v["shape_rows"],2);self.assertEqual(mask(p["bodies"][0]["shapes"][0]["block_mask64"]),2**63)
        self.assertFalse(v["admission"])
    def test_bad_mask_width_and_precision(self):
        for v in [2**63,"800000000000000","80000000000000000","0x8000000000000000","800000000000000g"]:
            with self.subTest(v=v):
                p=pendulum();p["bodies"][0]["shapes"][0]["block_mask64"]=v
                with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_overlap_conflict_and_channel63(self):
        for k,v in [("overlap_mask64","8000000000000000"),("object_channel",64),("channel_mask64","0000000000000001")]:
            p=pendulum();p["bodies"][0]["shapes"][0][k]=v
            with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_typed_response(self):
        for v in [True,3,"0"]:
            p=pendulum();p["bodies"][0]["component_response64"][63]=v
            with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_response_count(self):
        p=pendulum();p["bodies"][0]["component_response64"].pop()
        with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_unknown_shape_owner_explicit(self):
        p=pendulum();p["bodies"][0]["shapes"][0]["original_body_id"]="";self.assertFalse(validate(p,ident("PENDULUM"))["admission"])
        p["bodies"][0]["shapes"][0]["original_body_id"]="foreign"
        with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_wrong_actor_shape(self):
        p=pendulum();p["bodies"][0]["shapes"][0]["actual_actor_id"]="h1"
        with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_duplicate_body(self):
        p=pendulum();p["bodies"][1]["id"]="rod"
        with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_actual_handle_alias(self):
        p=pendulum();b=p["bodies"][1]
        for k in ("mass_kg","principal_inertia_kg_cm2","mass_world","mass_local","body_world","linear_velocity_cm_s","angular_velocity_rad_s","shapes"):b.pop(k)
        b["snapshot_handle_id"]="h0";b["measurement_gap"]="ALIASED_OR_WELDED_NOT_INDEPENDENT"
        self.assertEqual(validate(p,ident("PENDULUM"))["aliased_actor_ids"],["h0"])
        b["mass_kg"]=0
        with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_invalid_body_no_numeric_defaults(self):
        p=pendulum();p["bodies"][0]["valid_body"]=False
        with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_missing_body_explicit(self):
        p=pendulum();p["bodies"].pop()
        self.assertEqual(validate(p,ident("PENDULUM"))["required_missing"],["payload"])
    def test_wrong_binding(self):
        for k,v in [("world","/Game/Production"),("nonce","different"),("role","client"),("actual_engine_cl",0),("mode","RIG")]:
            p=pendulum();p[k]=v
            with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_no_fake_time_or_admission(self):
        for k,v in [("admission",True),("force_free_proven",True),("solver_time_verified",True),("solver_dt_s",1/60),("solver_time_s",1),("status","PASS"),("coherence","COHERENT_COMPLETED_STEP")]:
            p=pendulum();p[k]=v
            with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_json_duplicate_nonfinite_size(self):
        for raw in ['{"a":1,"a":2}','{"a":NaN}','{"a":Infinity}',b"x"*(CAP+1)]:
            with self.assertRaises(ValueError):load(raw)
    def test_quaternion_and_scale(self):
        q=copy.deepcopy(T);q["rotation_xyzw"]=[0,0,math.sqrt(.5),math.sqrt(.5)]
        f=frame(q);self.assertAlmostEqual(f["axes"][0][1],1);self.assertAlmostEqual(f["axes"][1][0],-1)
        for k,v in [("scale",[-1,1,1]),("rotation_xyzw",[0,0,0,0]),("scale",[2,1,1])]:
            q=copy.deepcopy(T);q[k]=v
            with self.assertRaises(ValueError):frame(q)
    def test_caps(self):
        p=pendulum();p["bodies"]*=33
        with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_force_step_never_measured(self):
        p=pendulum();p["constraints"]=[{"id":"x","force_step_verified":True}]
        with self.assertRaises(ValueError):validate(p,ident("PENDULUM"))
    def test_real_pinned_rig_oracle(self):
        p,e=rig();normalized=normalize_rig(p,SPEC,ident("RIG"),e)
        result=rig_validate(normalized,SPEC,e)
        self.assertEqual(len(normalized["bodies"]),23);self.assertEqual(len(normalized["constraints"]),22)
        self.assertEqual(result["knownPairs"],0);self.assertFalse(result["parameterFieldsComplete"])
        self.assertFalse(result["solverAdmission"]);self.assertFalse(result["solverClockFieldsPresent"])
        self.assertEqual(normalized["bodies"][0]["massKg"]["value"],3)
    def test_rig_wrong_setup_and_owner(self):
        for k,v in [("original_body_setup","wrong"),("component",P+".Wrong"),("bone","pelvis")]:
            p,e=rig();p["bodies"][0][k]=v
            with self.assertRaises(ValueError):normalize_rig(p,SPEC,ident("RIG"),e)
    def test_rig_no_fake_native_paths(self):
        p,e=rig();e["native_paths"]["pawn"]=PREFIX+"other"
        with self.assertRaises(ValueError):normalize_rig(p,SPEC,ident("RIG"),e)
    def test_rig_unknown_state_does_not_invent_numeric(self):
        p,e=rig();p["bodies"][0]["native_external_state"]="UNKNOWN"
        n=normalize_rig(p,SPEC,ident("RIG"),e);self.assertIsNone(n["bodies"][0]["massKg"]["value"])
        self.assertFalse(rig_validate(n,SPEC,e)["parameterFieldsComplete"])
    def test_rig_wrong_joint(self):
        p,e=rig();p["constraints"][0]["bone_b"]="foot_l"
        with self.assertRaises(ValueError):normalize_rig(p,SPEC,ident("RIG"),e)
    def test_rig_no_action_scope(self):
        p,e=rig();e["scope"]="M2"
        with self.assertRaises(ValueError):normalize_rig(p,SPEC,ident("RIG"),e)
    def test_rig_missing_rows_explicit(self):
        p,e=rig();p["bodies"].pop();p["constraints"].pop()
        n=normalize_rig(p,SPEC,ident("RIG"),e);self.assertEqual(n["bodies"][-1]["state"],"UNKNOWN");self.assertEqual(n["bodies"][-1]["bodyInstanceId"]["status"],"NOT_RUN")
        self.assertFalse(rig_validate(n,SPEC,e)["parameterFieldsComplete"])
    def test_rig_no_numeric_without_actual_binding(self):
        for k,v in [("original_body_setup",None),("original_component_matches",False),
                    ("body_instance_id","wrong"),("original_handle_present",False),
                    ("welded",True),("weld_root_id","foreign"),("original_instance_present",False)]:
            p,e=rig();p["bodies"][0][k]=v
            n=normalize_rig(p,SPEC,ident("RIG"),e);b=n["bodies"][0]
            self.assertIsNone(b["massKg"]["value"],k);self.assertIsNone(b["actorId"]["value"],k)
            self.assertNotEqual(b["state"],"ABSENT",k)
            self.assertFalse(rig_validate(n,SPEC,e)["parameterFieldsComplete"])
    def test_rig_actual_alias_retains_evidence_no_independent_mass(self):
        p,e=rig();b=p["bodies"][1]
        for k in ("mass_kg","principal_inertia_kg_cm2","mass_world","mass_local","body_world","linear_velocity_cm_s","angular_velocity_rad_s","shapes"):b.pop(k)
        b["snapshot_handle_id"]="h0";b["measurement_gap"]="ALIASED_OR_WELDED_NOT_INDEPENDENT";b["welded"]=True
        n=normalize_rig(p,SPEC,ident("RIG"),e)
        for q in n["bodies"][:2]:
            self.assertIsNone(q["massKg"]["value"]);self.assertEqual(q["rawOwnership"]["actualHandleId"],"h0")
            self.assertTrue(q["rawOwnership"]["handleAlias"]);self.assertEqual(q["state"],"UNKNOWN")
        self.assertFalse(rig_validate(n,SPEC,e)["parameterFieldsComplete"])
    def test_rig_no_extra_body_or_joint(self):
        p,e=rig();p["bodies"].append(body("unexpected",M,"h100","unexpected"))
        with self.assertRaises(ValueError):normalize_rig(p,SPEC,ident("RIG"),e)
        p,e=rig();p["constraints"].append({"id":"unexpected"})
        with self.assertRaises(ValueError):normalize_rig(p,SPEC,ident("RIG"),e)
    def test_rig_exact_owner_and_setup_prefix(self):
        p,e=rig();p["components"][0]["owner"]=P+"_other"
        with self.assertRaises(ValueError):normalize_rig(p,SPEC,ident("RIG"),e)
        p,e=rig();p["bodies"][0]["original_body_setup"]="/Other.Asset:"+SPEC["bodyIds"][0]["setup"]
        with self.assertRaises(ValueError):normalize_rig(p,SPEC,ident("RIG"),e)
    def test_rig_observed_absent_distinct_from_missing(self):
        p,e=rig();b=p["bodies"][0]
        for k in ("mass_kg","principal_inertia_kg_cm2","mass_world","mass_local","body_world","linear_velocity_cm_s","angular_velocity_rad_s","shapes","snapshot_handle_id"):b.pop(k)
        b["valid_body"]=False;b["original_instance_present"]=False;b["original_handle_present"]=False
        n=normalize_rig(p,SPEC,ident("RIG"),e);q=n["bodies"][0]
        self.assertEqual(q["state"],"ABSENT");self.assertTrue(q["rawOwnership"]["rowObserved"])
        self.assertFalse(rig_validate(n,SPEC,e)["parameterFieldsComplete"])
    def test_rig_and_pendulum_worlds_not_interchangeable(self):
        for mode,wrong in (("RIG",W),("PENDULUM",RW)):
            p=packet(mode);p["world"]=wrong;e=ident(mode);e["world"]=wrong
            with self.assertRaises(ValueError):validate(p,e)
        p=packet("RIG");p["world"]=RW.replace("UEDPIE_0_","UEDPIE_12345_")
        e=ident("RIG");e["world"]=p["world"]
        with self.assertRaises(ValueError):validate(p,e)
if __name__=="__main__":unittest.main(verbosity=2)
