import copy
import json
import math
import unittest
from m0_review import *
from measurement_receipt import BASE, LAYOUT, SCHEMA

W="/Game/__PWGv3_Tester01_B001/UEDPIE_0_L_NativeReference.L_NativeReference"
P=W+":PersistentLevel.BP_Pendulum_C_0"
B=W+":PersistentLevel.BP_Pushable_U_Crate_C_0"
D=W+":PersistentLevel.GameplayDebuggerCategoryReplicator_0"
S=math.sqrt(.5)

def transform(position=(0,0,0),rotation=(0,0,0,1)):
    return {"translation_cm":list(position),"rotation_xyzw":list(rotation),"scale":[1,1,1]}
def fixture():
    # Entire receipt synthetic; test only contract and mapping, not native proof.
    expected={"mode":"PENDULUM","run":"m0-fixture","nonce":"nonce-fixture","world":W,"role":"authority_sp"}
    p={**expected,"schema":SCHEMA,"status":"PARTIAL_OR_BLOCKED",
       "admission":False,"force_free_proven":False,"solver_time_verified":False,
       "solver_time_s":None,"solver_dt_s":None,
       "scope":"GT_SCENE_READ_SNAPSHOT_NOT_SOLVER_STEP","coherence":"NONCOHERENT_GROUPS_NO_SOLVER_STEP",
       "filter_layout":LAYOUT,"expected_native_baseline":BASE,"expected_engine_cl":56057345,"actual_engine_cl":56057345,
       "gt_frame":"9","issues":["CONTACT_FORCE_WRITER_AND_SOLVER_CLOCK_UNVERIFIED"],"bodies":[],"components":[],"constraints":[],
       "pendulum":P,"payload":B,"debugger":{"actor":D,"enabled":False,"actor_tick":False},
       "positive_control_separate_read":{"rod_get_mass_kg":3,"payload_get_mass_kg":60}}
    roster={"pendulum":P,"payload":B,"components":{}}
    def add(id_,owner,slot,mesh,valid):
        path=owner+"."+slot;cls="/Script/Engine.StaticMeshComponent"
        c={"path":path,"owner":owner,"class":cls,"static_mesh":mesh,"component_reports_sim":valid,
           "valid_physics_state":valid,"component_registered":True,"body_setup":mesh+":BodySetup" if valid else ""}
        p["components"].append(c);roster["components"][path]={"owner":owner,"class":cls}
        b={"id":id_ if valid else path,"component":path,"bone":"None","valid_body":valid,"original_instance_present":valid,
           "original_handle_present":valid,"body_instance_id":id_ if valid else "","original_component_matches":valid}
        if valid:
            actor="h0" if id_=="rod" else "h1"
            # Local principal X points along body Y (90 degrees around Z).
            # Actual body yaw about Y does not change the required world Y axis.
            b.update({"snapshot_handle_id":actor,"welded":False,"weld_root_id":id_,
                "original_body_setup":c["body_setup"],"native_external_state":"SIMULATED","kinematic":False,
                "mass_kg":3 if id_=="rod" else 60,"principal_inertia_kg_cm2":[10000,20000,30000],
                "body_world":transform((100,0,400),(0,S,0,S)),
                "mass_local":transform((1,2,3),(0,0,S,S)),
                "mass_world":transform((103,2,399),(.5,.5,.5,.5)),
                "component_response64":[0]*64,"linear_velocity_cm_s":[0,0,0],"angular_velocity_rad_s":[0,0,0],
                "native_external_linear_ether_drag":.01,"native_external_angular_ether_drag":.15,
                "shapes":[{"index":0,"actual_actor_id":actor,"original_body_id":id_,"filter_valid":True,"sim_filter_valid":True,
                    "block_mask64":"8000000000000000","overlap_mask64":"0000000000000000","channel_mask64":"8000000000000000",
                    "object_channel":63,"filter_flags":1,"mask_filter":0,"simulation_shape":True,"query_shape":True}]})
        p["bodies"].append(b)
    add("rod",P,"PhysicsRod",ROOTS["rod"][1],True)
    add("payload",B,"PullPushObject",ROOTS["payload"][1],True)
    for i in range(43):
        add("",B if i>=4 else W+f":PersistentLevel.BP_PullpushObject_C_{i}",f"fixture{i}","" if i<4 else "/Fixture/Mesh.Mesh",False)
    return p,expected,roster
def run(p,e,r):
    return evaluate(json.dumps(p),e,r)

class TestM0(unittest.TestCase):
    def test_rotated_actual_principal_axes_not_unrotated_yy(self):
        p,e,r=fixture();v=run(p,e,r)
        self.assertEqual(v["status"],"GT_ROOTS_OBSERVED_PARTIAL_ONLY")
        a=v["roots"]["rod"]
        self.assertAlmostEqual(a["inertiaAboutCOM_Y_kgm2"],1.)
        self.assertEqual(a["localComXZ_m"],[.01,.03])
        self.assertAlmostEqual(a["discardedLocalComY_m"],.02)
        self.assertEqual(len(v["nullMeshRows"]),4)
        self.assertFalse(v["admission"]);self.assertFalse(v["isolationProven"])
        self.assertIsNone(v["calibratedDamping"])
    def test_quaternion_sign_does_not_change_physical_basis(self):
        p,e,r=fixture();p["bodies"][0]["mass_world"]["rotation_xyzw"]=[-.5,-.5,-.5,-.5]
        self.assertAlmostEqual(run(p,e,r)["roots"]["rod"]["inertiaAboutCOM_Y_kgm2"],1.)
    def test_wrong_com_world_or_basis_blocked(self):
        for k,v in [("translation_cm",[103.1,2,399]),("rotation_xyzw",[0,0,0,1])]:
            p,e,r=fixture();p["bodies"][0]["mass_world"][k]=v
            self.assertEqual(run(p,e,r)["roots"]["rod"]["status"],"BLOCKED_FIELDS")
    def test_offplane_mass_mapping_denied(self):
        p,e,r=fixture();b=p["bodies"][0]
        b["body_world"]=transform(rotation=(S,0,0,S));b["mass_local"]=transform();b["mass_world"]=transform(rotation=(S,0,0,S))
        self.assertEqual(run(p,e,r)["roots"]["rod"]["status"],"BLOCKED_FIELDS")
    def test_independent_mass_control_required(self):
        p,e,r=fixture();p["positive_control_separate_read"]["rod_get_mass_kg"]=4
        self.assertEqual(run(p,e,r)["roots"]["rod"]["status"],"BLOCKED_FIELDS")
    def test_shape_owner_unknown_and_missing_filter_blocked(self):
        for k,v in [("original_body_id",""),("filter_valid",False),("simulation_shape",False)]:
            p,e,r=fixture();p["bodies"][0]["shapes"][0][k]=v
            self.assertEqual(run(p,e,r)["roots"]["rod"]["status"],"BLOCKED_FIELDS")
    def test_body_owner_alias_and_missing_setup_blocked(self):
        for k,v in [("original_component_matches",False),("original_body_setup",""),("welded",True),("original_handle_present",False)]:
            p,e,r=fixture();p["bodies"][0][k]=v
            self.assertEqual(run(p,e,r)["roots"]["rod"]["status"],"BLOCKED_FIELDS")
        p,e,r=fixture();q=p["bodies"][2];q.update({"valid_body":True,"snapshot_handle_id":"h0","measurement_gap":"ALIASED"})
        self.assertEqual(run(p,e,r)["roots"]["rod"]["status"],"BLOCKED_FIELDS")
    def test_roster_missing_wrong_owner_or_class_denied(self):
        p,e,r=fixture();p["components"].pop()
        with self.assertRaises(ValueError):run(p,e,r)
        p,e,r=fixture();r["components"][P+".PhysicsRod"]["owner"]=B
        with self.assertRaises(ValueError):run(p,e,r)
        p,e,r=fixture();r["components"][P+".PhysicsRod"]["class"]="/Fixture/Wrong"
        with self.assertRaises(ValueError):run(p,e,r)
    def test_no_fake_clock_even_with_good_snapshot(self):
        p,e,r=fixture();p["solver_dt_s"]=1/60
        with self.assertRaises(ValueError):run(p,e,r)
    def test_debugger_enabled_not_isolation_pass(self):
        p,e,r=fixture();p["debugger"]["enabled"]=True
        v=run(p,e,r);self.assertTrue(v["debugger"]["enabled"]);self.assertFalse(v["isolationProven"])
        p,e,r=fixture();p.pop("debugger")
        self.assertFalse(run(p,e,r)["debugger"]["observed"])
    def test_historical_mass_drift_observed_not_forced(self):
        p,e,r=fixture();p["bodies"][0]["mass_kg"]=3.5;p["positive_control_separate_read"]["rod_get_mass_kg"]=3.5
        a=run(p,e,r)["roots"]["rod"];self.assertEqual(a["massKg"],3.5);self.assertFalse(a["historicalMassWithinDiagnosticTolerance"])
    def test_component_mesh_scale_does_not_enter_physical_mapping(self):
        p,e,r=fixture();p["components"][0]["component_world"]={"scale":[.08,.08,3]}
        self.assertAlmostEqual(run(p,e,r)["roots"]["rod"]["inertiaAboutCOM_Y_kgm2"],1.)
if __name__=="__main__":unittest.main(verbosity=2)
