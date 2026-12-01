"""Changed-risk tests: actual B010 geometry, synthetic proof controls."""
import json,sys,math,unittest
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
import path_review as pr
import authored_getup_plan as gp
import geometric_support as gs
from itertools import combinations

class PathTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        p=json.loads((HERE.parents[5]/"Docs/Stages/GP-020/Tasks/GP-020-RIG/B010-CompleteAuthoredReference.json").read_text(encoding="utf-8"))
        cls.tree=gp.Tree(p);cls.names=sorted(cls.tree.bodies)
        cls.fits=[cls.tree.fit({t["bone"]:t["pelvisRelativeXZCm"] for t in s["targets"]}) for s in p["authoredSparseAction"]["times"]]
        cls.extra={n:.055 if n in ("foot_l","foot_r") else 0. for n in cls.names}
        # .055 cm conservatively bounds reported native foot rounding
        # 0.0548384cm; this is a geometric envelope, not production tolerance.
    def test_sweep_crossing_clear_endpoints(self):
        r=pr.prove_swept_gap(lambda t:abs(-4+8*t)-2,8)
        self.assertEqual(r["status"],"OVERLAP_WITNESS");self.assertEqual(r["t"],.5)
    def test_sweep_positive_certificate(self):
        r=pr.prove_swept_gap(lambda t:3+2*t,2)
        self.assertEqual(r["status"],"SWEEP_CLEAR_GEOMETRIC_ONLY")
        self.assertGreater(r["certifiedMinGapCm"],0)
    def test_tangency_not_proof(self):
        r=pr.prove_swept_gap(lambda t:abs(t-.5),1,4)
        self.assertEqual(r["status"],"UNPROVEN")
    def test_unknown_pair_policy_and_limits_fail_closed(self):
        q=pr.Path(self.tree,self.fits[0]["candidateBindAlignedAnglesRad"],self.fits[1]["candidateBindAlignedAnglesRad"],self.extra)
        pairs={k:"UNKNOWN" for k in combinations(self.names,2)}
        r=q.audit(pairs,None);self.assertEqual((r["status"],r["unknownPairs"],r["pairsChecked"]),("BLOCKED_PAIR_POLICY",253,0))
        pairs={k:"CONTACT" for k in pairs}
        self.assertEqual(q.audit(pairs,None)["status"],"BLOCKED_LIMITS")
        pairs.pop(next(iter(pairs)))
        with self.assertRaises(ValueError):q.audit(pairs,None)
    def test_actual_b010_anchor_motion_bound(self):
        q=pr.Path(self.tree,self.fits[1]["candidateBindAlignedAnglesRad"],self.fits[2]["candidateBindAlignedAnglesRad"],self.extra)
        for t,u in ((0.,.1),(.1,.45),(.45,1.)):
            p=q.pose(t);s=q.pose(u)
            for n in self.names:
                for x,y in zip(p[n][0],s[n][0]):
                    self.assertLessEqual(math.dist(x,y),q.motion[n]*abs(t-u)+1e-8)
    def test_actual_authored_pose_hypothesis_rejected(self):
        # Explicit HYPOTHESIS for review only: enable all nonadjacent pairs,
        # suppress adjacent; broad synthetic limits. No real pair policy or
        # effective interval inferred. Endpoints tested independently even
        # when path would require an unsupported winding.
        adj={tuple(sorted((j["a"],j["b"]))) for j in self.tree.edges.values()}
        policy={k:"SUPPRESS" if k in adj else "CONTACT" for k in combinations(self.names,2)}
        intervals={n:(-math.pi,math.pi) for n in self.tree.edges}
        for i,fit in enumerate(self.fits):
            angles=fit["candidateBindAlignedAnglesRad"];angles=dict(angles)
            # Establish equivalent unwrapped representatives along actual tree,
            # only for this synthetic no-extra-turn interval hypothesis.
            for child in self.tree.order[1:]:
                parent=self.tree.edges[child]["b"];angles[child]=angles[parent]+gp.wrapped(angles[child]-angles[parent])
            q=pr.Path(self.tree,angles,angles,self.extra);r=q.audit(policy,intervals)
            self.assertEqual(r["status"],"ENDPOINT_OVERLAP");self.assertFalse(r["solverAdmission"])
            self.assertEqual(r["pairsChecked"],231);self.assertGreater(len(r["witnesses"]),0)
            print("PATH_B010_HYPOTHESIS",i,"conflicts",len(r["witnesses"]),"max_cm",r["maxOverlapCm"])
    def test_joint_intervals_are_not_wrapped_or_clamped(self):
        angles={n:0. for n in self.names};end=dict(angles);child=self.tree.order[1];end[child]=.3
        q=pr.Path(self.tree,angles,end,self.extra)
        pairs={k:"CONTACT" for k in combinations(self.names,2)}
        intervals={n:(-.1,.1) for n in self.tree.edges}
        r=q.audit(pairs,intervals);self.assertEqual(r["status"],"JOINT_INTERVAL_CONFLICT");self.assertIn(child,r["jointConflicts"])
if __name__=="__main__":unittest.main(verbosity=2)
