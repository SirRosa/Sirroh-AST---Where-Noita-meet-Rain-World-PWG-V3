import copy
import unittest
from joint_receipt import *
from test_measurement_receipt import pendulum, ident, T, PREFIX, body, component

def fixture():
    p=pendulum();r=PREFIX+"BP_Pendulum_C_0";b=PREFIX+"BP_Pushable_U_Crate_C_0";a=r+".Anchor"
    p.update({"pendulum":r,"payload":b})
    p["components"].append(component(a));p["bodies"].append(body(a,a,"h2"))
    for j,end,h in [("AnchorJoint",a,"h2"),("PayloadJoint","payload","h1")]:
        d={"id":j,"endpoint_a":"rod","endpoint_b":end,"bone_a":"None","bone_b":"None",
           "instance_frame_a":copy.deepcopy(T),"instance_frame_b":copy.deepcopy(T),
           "instance_terminated":False,"valid_joint_handle":True,"native_handle_present":True,
           "native_endpoint_binding_verified":True,"native_instance_userdata_matches":True,"native_joint_solver_matches":True,
           "native_endpoint_a_matches":True,"native_endpoint_b_matches":True,"legacy_scene_relation":"NULL",
           "native_joint_read_lock":"EXACT_FIXTURE_SCENE_EXTERNAL","native_endpoint_a_handle_id":"h0","native_endpoint_b_handle_id":h,
           "native_proxy_frame_a":copy.deepcopy(T),"native_proxy_frame_b":copy.deepcopy(T),"force_step_verified":False,
           "native_proxy_linear_limit_cm":0.0,"parent_inverse_mass_scale":1.0,
           "linear_position_drive_enabled":[False]*3,"linear_velocity_drive_enabled":[False]*3,
           "linear_drive_force_mode":0,"angular_drive_force_mode":0,"angular_drive_target_xyzw":[0,0,0,1]}
        d.update({k:False for k in BOOLEAN})
        d.update({k:[0,0,0] for k in VECTOR})
        d.update({k:[0,1,2] for k in MOTION})
        p["constraints"].append(d)
    return p,ident("PENDULUM"),{"pendulum":r,"payload":b}
def run(p,e,pair):return check(p,e,pair)
class TestJointReceipt(unittest.TestCase):
    def test_legacy_null_allowed_only_actual_proof(self):
        p,e,q=fixture();v=run(p,e,q)
        self.assertEqual(v["status"],"GT_JOINTS_BOUND_PARTIAL_ONLY")
        self.assertFalse(v["admission"]);self.assertFalse(v["clockVerified"]);self.assertFalse(v["solverPairSuppressionProven"])
        self.assertEqual(v["joints"]["PayloadJoint"]["actualEndpointHandles"],["h0","h1"])
    def test_match_legacy_scene_accepted(self):
        p,e,q=fixture();p["constraints"][0]["legacy_scene_relation"]="MATCH"
        self.assertEqual(run(p,e,q)["status"],"GT_JOINTS_BOUND_PARTIAL_ONLY")
    def test_wrong_legacy_scene_and_lock_rejected(self):
        for k,v in [("legacy_scene_relation","OTHER"),("native_joint_read_lock","LEGACY_CONSTRAINT_LOCK")]:
            p,e,q=fixture();p["constraints"][0][k]=v
            with self.assertRaises(ValueError):run(p,e,q)
    def test_missing_native_identity_denied(self):
        for k in ("native_handle_present","native_endpoint_binding_verified","native_instance_userdata_matches","native_joint_solver_matches","native_endpoint_a_matches","native_endpoint_b_matches"):
            p,e,q=fixture();p["constraints"][0][k]=False
            with self.assertRaises(ValueError):run(p,e,q)
    def test_swap_alias_foreign_handle_denied(self):
        for k,v in [("native_endpoint_a_handle_id","h2"),("native_endpoint_b_handle_id","h0"),("native_endpoint_b_handle_id","h99")]:
            p,e,q=fixture();p["constraints"][0][k]=v
            with self.assertRaises(ValueError):run(p,e,q)
    def test_body_weld_or_owner_unknown_denied(self):
        for k,v in [("welded",True),("original_component_matches",False),("original_handle_present",False)]:
            p,e,q=fixture();p["bodies"][2][k]=v
            with self.assertRaises(ValueError):run(p,e,q)
    def test_actual_broken_not_success(self):
        p,e,q=fixture();p["constraints"][1]["broken"]=True
        self.assertEqual(run(p,e,q)["status"],"BLOCKED_OR_BROKEN_JOINTS")
    def test_invalid_proxy_keeps_configured_only(self):
        p,e,q=fixture();j=p["constraints"][0]
        j["valid_joint_handle"]=False;j["native_endpoint_binding_verified"]=False
        for k in ("native_proxy_frame_a","native_proxy_frame_b","last_published_force_raw","last_published_torque_raw"):j.pop(k)
        self.assertEqual(run(p,e,q)["joints"]["AnchorJoint"]["status"],"BLOCKED_FIELDS")
        j["last_published_force_raw"]=[0,0,0]
        with self.assertRaises(ValueError):run(p,e,q)
    def test_last_published_force_not_step_proof(self):
        p,e,q=fixture();p["constraints"][0]["force_step_verified"]=True
        with self.assertRaises(ValueError):run(p,e,q)
    def test_roster_missing_wrong_pair_denied(self):
        p,e,q=fixture();p["constraints"].pop()
        with self.assertRaises(ValueError):run(p,e,q)
        p,e,q=fixture();q["payload"]=q["pendulum"]
        with self.assertRaises(ValueError):run(p,e,q)
    def test_wrong_native_settings_types_denied(self):
        for k,v in [("linear_motion_raw",[True,0,0]),("broken",0),("linear_drive_target_cm",[0,0,float("inf")]),("linear_position_drive_enabled",[0,0,0])]:
            p,e,q=fixture();p["constraints"][0][k]=v
            with self.assertRaises(ValueError):run(p,e,q)
if __name__=="__main__":unittest.main(verbosity=2)
