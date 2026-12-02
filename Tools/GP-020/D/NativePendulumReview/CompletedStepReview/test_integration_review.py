import hashlib
import json
import math
import unittest
from integration_review import review, conditional_step
from test_completed_step import joint_packet, EXPECTED

def run(p):
    raw=json.dumps(p).encode()
    return review(raw,EXPECTED,3,hashlib.sha256(raw).hexdigest())
def axis(p,role="rod",kind="linear"):
    return run(p)["samples"][0]["bodies"][role][kind]
def pair(p,i=0):
    w=p["force_contact_witness"][0]
    return w["pre_integrate"][i],w["post_integrate"][i]

class IntegrationResidual(unittest.TestCase):
    def test_force_order_then_drag(self):
        r=conditional_step([10,0,0],[6,0,0],[2,0,0],.25,2,10000)
        self.assertEqual(r["predicted"],[6.75,0,0]);self.assertEqual(r["factor"],.5)
    def test_body_cap_after_drag(self):
        r=conditional_step([10,0,0],[0,0,0],[0,0,0],.25,2,4)
        self.assertEqual(r["predicted"],[2,0,0]);self.assertTrue(r["bodyCapApplied"])
    def test_payload500_clamp(self):
        r=conditional_step([0,.3,0],[0,1,0],[0,.1,0],1/60,500,1e6)
        self.assertEqual(r["factor"],0);self.assertEqual(r["predicted"],[0,0,0])
        r=conditional_step([0,.3,0],[0,0,0],[0,0,0],.001,500,1e6)
        self.assertAlmostEqual(r["predicted"][1],.15)
    def test_same_step_residual_and_later_delta_separate(self):
        p=joint_packet();pre,post=pair(p)
        pre.update(v_cm_s=[10,0,0],acceleration_cm_s2=[0,0,0],linear_impulse_velocity_cm_s=[2,0,0],linear_drag=6,max_linear_speed_sq=1e6)
        post.update(saved_pre_v_cm_s=[10,0,0],v_cm_s=[11,0,0],acceleration_cm_s2=[6,0,0],linear_drag=6,max_linear_speed_sq=1e6)
        r=axis(p)
        self.assertEqual(r["status"],"CONDITIONAL_RESIDUAL_ONLY")
        self.assertAlmostEqual(r["predicted"][0],(10+2+6/60)*.9)
        self.assertAlmostEqual(r["integrationResidual"][0],11-(10+2+6/60)*.9)
        self.assertTrue(r["accelerationChanged"])
        self.assertNotEqual(r["postIntegrateToCompletedDelta"],r["integrationResidual"])
        self.assertFalse(r["consumedInputsProven"]);self.assertFalse(r["forceFreeProven"])
    def test_matching_zero_not_isolation(self):
        r=run(joint_packet())
        self.assertFalse(r["admission"]);self.assertFalse(r["forceWriterClosureProven"])
        self.assertIsNone(r["calibratedDamping"])
    def test_missing_input_and_saved_pre_mismatch(self):
        p=joint_packet();p["force_contact_witness"][0]["pre_integrate"][0]={"role":"rod","valid":False}
        self.assertEqual(run(p)["samples"][0]["bodies"]["rod"]["status"],"INPUT_UNAVAILABLE")
        p=joint_packet();_,post=pair(p);post["saved_pre_v_cm_s"]=[1,0,0]
        self.assertEqual(axis(p)["status"],"SAVED_PRE_MISMATCH")
    def test_gyro_and_property_drift(self):
        p=joint_packet();pre,post=pair(p);pre["gyro_enabled"]=post["gyro_enabled"]=True
        self.assertEqual(axis(p,kind="angular")["status"],"GYRO_UNMODELED")
        p=joint_packet();_,post=pair(p);post["linear_drag"]=1.
        self.assertEqual(axis(p)["status"],"PROPERTY_DRIFT")
    def test_post_impulse_nonzero(self):
        p=joint_packet();_,post=pair(p);post["linear_impulse_velocity_cm_s"]=[1,0,0]
        self.assertEqual(axis(p)["status"],"POST_IMPULSE_NONZERO")
    def test_unrepresentable_not_fake_zero(self):
        p=joint_packet();pre,post=pair(p)
        pre["v_cm_s"]=[1.7e308,0,0];post["saved_pre_v_cm_s"]=[1.7e308,0,0];pre["linear_impulse_velocity_cm_s"]=[1.7e308,0,0]
        self.assertEqual(axis(p)["status"],"UNREPRESENTABLE_CONDITIONAL_ARITHMETIC")
    def test_negative_native_cap_is_not_assumed_unlimited(self):
        p=joint_packet();pre,post=pair(p)
        pre["max_linear_speed_sq"]=post["max_linear_speed_sq"]=-1
        self.assertEqual(axis(p)["status"],"UNREPRESENTABLE_CONDITIONAL_ARITHMETIC")
if __name__=="__main__":unittest.main(verbosity=2)
