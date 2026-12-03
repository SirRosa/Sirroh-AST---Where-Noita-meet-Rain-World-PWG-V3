import unittest
from h03_route import *
from prepare_probe import transform
def row(player,role,n,f,x,z=116,vx=0,vz=0,resim=0,ep=1):
    return f"GP020D32_COMMIT player_id={player} role={role} native_frame={n} base_ms=0 resim={resim} x={x} y=0 z={z} vx={vx} vz={vz} seed_epoch={ep} seed_frame={f}"
def raw(h=-440,c=-240,f=100):
    return "\n".join([f"GP020D32_COMMON frame={f} native_frame={f+500} players=2 missing=0",row(256,3,f+500,f,h),row(257,3,f+500,f,c),
        f"J3H_HOST_SOLVER epoch=1 frame={f} rod_x=-640 rod_z=444.85 rod_a=0 bob_x=-640 bob_z=264.71 bob_a=0"])
def snap(h=-440,c=-240):return common_snapshot(raw(h,c),1,256,257)
class Route(unittest.TestCase):
    def test_exact_common(self):self.assertEqual(snap()["frame"],100)
    def test_resim_never_authority(self):
        self.assertIsNone(common_snapshot(raw().replace("resim=0","resim=1"),1,256,257))
    def test_wrong_epoch(self):self.assertIsNone(common_snapshot(raw(),2,256,257))
    def test_mismatched_native(self):
        self.assertIsNone(common_snapshot(raw().replace("player_id=257 role=3 native_frame=600","player_id=257 role=3 native_frame=601"),1,256,257))
    def test_no_common(self):self.assertIsNone(common_snapshot(raw().replace("players=2","players=1"),1,256,257))
    def test_stale_geometry(self):self.assertIsNone(common_snapshot(raw().replace("SOLVER epoch=1 frame=100","SOLVER epoch=1 frame=79"),1,256,257))
    def test_initial_parking(self):
        self.assertEqual(plan(snap(),"host",-640),("A",.30))
        self.assertEqual(plan(snap(),"client",-640)[0],"ABORT")
    def test_old_b043_no_takeoff(self):
        s=snap(-513.25,-452.24)
        self.assertEqual(plan(s,"client",-640)[0],"ABORT")
    def test_parked(self):
        s=snap(-880,-240);self.assertEqual(plan(s,"host",-640)[0],"READY")
        self.assertEqual(plan(s,"client",-640),("A",.30))
    def test_ready(self):self.assertEqual(plan(snap(-880,-590),"client",-640)[0],"READY")
    def test_overshoot(self):self.assertEqual(plan(snap(-880,-750),"client",-640)[0],"ABORT")
    def test_pawn_order(self):self.assertEqual(plan(snap(-240,-440),"host",-640)[0],"ABORT")
    def test_not_settled(self):
        s=snap();s["host"]=Pose(600,-440,0,116,-50,0)
        self.assertEqual(plan(s,"host",-640)[0],"WAIT")
    def test_clearance(self):
        s=snap();s["body"]=(-640,444,0,-640,230,.1)
        self.assertEqual(plan(s,"host",-640)[0],"WAIT")
    def test_positive_pair_strict(self):
        s="\n".join(f"GP020D32_PAIR epoch=1 frame={f} a={a} b={b} points={n} impulse_ns={j}" for f,a,b,n,j in ((99,2,12,1,3),(100,1,12,2,5),(100,2,12,1,0),(101,2,12,1,5),(102,2,1,2,10),(103,2,12,0,5),(104,2,12,1,5)))
        self.assertEqual([x["frame"] for x in positive_pairs(s,1,100,103,2,{11,12})],[101])
    def test_divergent_duplicate(self):
        with self.assertRaises(RuntimeError):common_snapshot(raw()+"\n"+row(257,3,600,100,-241),1,256,257)
    def test_delayed_progress(self):
        self.assertFalse(observed_progress(snap(-440,-240),"host",-440))
        self.assertFalse(observed_progress(snap(-440,-240),"client",-240))
        self.assertTrue(observed_progress(snap(-442,-240),"host",-440))
        self.assertTrue(observed_progress(snap(-880,-570),"client",-240))
    def test_b044_recorded_approach_no_taper(self):
        # Actual settled B044 authority x rows, original mount -639.999939.
        # These are observed past positions, not simulated future responses.
        positions=[-440.0,-465.502167,-487.443817,-521.085327,-546.589294,
            -565.288513,-590.79071,-624.43219,-649.934509,-683.575989,
            -721.811401,-751.215881,-764.375732,-777.536133,-780.679443,
            -786.178711,-791.67804,-795.891663,-797.478271,-802.977478,-803.183472]
        for x in positions:
            self.assertEqual(plan(snap(x,-239.999985),"host",-640),("A",.30))
        self.assertFalse(observed_progress(snap(positions[-1],-240),"host",positions[-2]))
        self.assertEqual(plan(snap(-840,-240),"host",-640),("READY",0))
    def test_client_no_taper_and_same_safe_limits(self):
        self.assertEqual(plan(snap(-880,-569),"client",-640),("A",.30))
        self.assertEqual(plan(snap(-880,-570),"client",-640),("READY",0))
        self.assertEqual(plan(snap(-880,-711),"client",-640),("ABORT",0))
        self.assertEqual(plan(snap(-840,-710),"client",-640),("READY",0))
        self.assertEqual(plan(snap(-840,-715),"client",-640),("ABORT",0))
    def test_pulse_observation_actual_last_b044_samples(self):
        # Actual last nonresim host samples from verified B044 raw archive.
        x=[(1028,-802.986267,-.529420),(1029,-803.012939,-1.605461),
           (1030,-803.070923,-3.486181),(1031,-803.173157,-6.126547),
           (1032,-803.183472,0)]
        raw="\n".join(row(256,3,f+5388,f,p,vx=v) for f,p,v in x)
        # Exclude old frame, another role, resimulation and different epoch.
        raw+="\n"+row(256,3,6396,1008,-900)+"\n"+row(257,3,6421,1033,-900)+"\n"+row(256,3,6421,1033,-900,resim=1)+"\n"+row(256,3,6422,1034,-900,ep=2)
        q=pulse_observations(raw,1,256,1008,-802.977478)
        self.assertEqual(q["count"],5)
        self.assertEqual(q["last_frame"],1032)
        self.assertAlmostEqual(q["max_left_cm"],.205994,places=6)
        self.assertAlmostEqual(q["max_abs_vx_cm_s"],6.126547,places=6)
        self.assertEqual(pulse_observations(raw,1,256,1032,-803.183472),{"count":0})
    def test_patch_scope(self):
        s='def mp():\n    # These are genuine native tx1 viewport images.\n    client=act(c,pidC,cc,"client")\n    close(c)\n    close(h)\n\nguard();protected();require(w.shared_digest(DLL)==a.dll_sha)\n'
        out=transform(s)
        self.assertIn("run_route",out);self.assertNotIn("client=act(",out)
        self.assertTrue(out.endswith("guard();protected();require(w.shared_digest(DLL)==a.dll_sha)\n"))
    def test_patch_requires_exact_anchors(self):
        with self.assertRaises(ValueError):transform("pass")
if __name__=="__main__":unittest.main(verbosity=2)
