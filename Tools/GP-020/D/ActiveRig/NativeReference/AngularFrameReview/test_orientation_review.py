import json,sys,math,unittest
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
import orientation_review as o
import authored_getup_plan as gp

class AngularFrameTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.p=json.loads((HERE.parents[5]/"Docs/Stages/GP-020/Tasks/GP-020-RIG/B010-CompleteAuthoredReference.json").read_text(encoding="utf-8"))
        cls.r=o.report(cls.p)
    def test_exact_22_and_axis_classification(self):
        r=self.r;self.assertEqual((r["pureAxisCount"],r["mixedAxisCount"],r["targetCount"]),(8,14,3))
        self.assertEqual(len(r["joints"]),22)
        self.assertTrue(all(j["planarLimitRad"] is None and j["nativeAxisMode"]=="UNKNOWN" and not j["solverAdmission"] for j in r["joints"]))
        self.assertTrue(all(j["aligned"]=={"localAxis":2,"sign":-1} for j in r["joints"] if j["aligned"]))
        print("ANGULAR_AUTHORED pure",r["pureAxisCount"],"mixed",r["mixedAxisCount"],"target_rotations",sum(len(j["targets"]) for j in r["joints"]),"repair_max",max(j["basisRepairMax"] for j in r["joints"]))
    def test_actual_direct_world_rotation_equivalence(self):
        for j in self.p["joints"]:
            A,_=o.orthonormal_frame(j["aFrame"]);B,_=o.orthonormal_frame(j["bFrame"])
            for ca,pa in ((.7,-.3),(-1.3,1.1),(2.8,-2.9)):
                direct=[[o.dot(o.rotate(v,pa),o.rotate(u,ca)) for u in A] for v in B]
                m=o.relative(A,B,ca-pa)
                self.assertLess(max(abs(m[i][k]-direct[i][k]) for i in range(3) for k in range(3)),1e-12)
    def test_bind_offset_not_zeroed(self):
        j=next(j for j in self.r["joints"] if j["child"]=="spine_02")
        self.assertGreater(abs(j["bindAngleRad"]),.1)
        for t in j["targets"]:
            self.assertAlmostEqual(gp.wrapped(t["signedLocalAxisAngleRad"]-j["bindAngleRad"]+t["deltaRad"]),0.,places=10)
        print("ANGULAR_BIND_OFFSET spine_02_rad",j["bindAngleRad"])
    def test_oblique_limb_not_assigned_scalar_mode(self):
        for j in self.r["joints"]:
            if j["child"].startswith(("upperarm","lowerarm","calf","foot","thigh","hand","clavicle")):
                self.assertEqual(j["classification"],"MIXED_AXIS_AUTHORING")
                self.assertTrue(all(t["signedLocalAxisAngleRad"] is None for t in j["targets"]))
    def test_reject_reflection_or_degenerate_basis(self):
        j=self.p["joints"][0]["aFrame"]
        bad=dict(j);bad["crossInCapsule"]=[-x for x in j["crossInCapsule"]]
        with self.assertRaises(ValueError):o.orthonormal_frame(bad)
        bad=dict(j);bad["secondaryInCapsule"]=j["primaryInCapsule"]
        with self.assertRaises(ValueError):o.orthonormal_frame(bad)
    def test_positive_plane_sign(self):
        self.assertEqual(o.rotate((1,0,0),0),(1,0,0))
        v=o.rotate((1,0,0),math.pi/2);self.assertAlmostEqual(v[2],1)
        # Standard right-handed basis sees pure negative local Y.
        I=((1.,0.,0.),(0.,1.,0.),(0.,0.,1.))
        self.assertEqual(o.alignment(I,I),{"localAxis":1,"sign":-1})
        self.assertAlmostEqual(o.axis_angle(o.relative(I,I,.3),1),-.3)
if __name__=="__main__":unittest.main(verbosity=2)
