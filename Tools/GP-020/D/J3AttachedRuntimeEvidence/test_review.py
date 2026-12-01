"""Synthetic parser controls only, not runtime evidence."""
import unittest
from review import analyze

def logs(n=12, resim=False, bad_native=False, wrong_epoch=False):
    h=["LogGP020C: Display: GP020D32_DOMAIN_ORIGIN epoch=9 first_native=500 rate_num=60 rate_den=1",
       "LogTemp: Display: J3H_READY player=257 epoch=9 protocol=5",
       "LogGP020C: Display: J3H_FINALIZED frame=5 epoch=9",
       "LogTemp: Display: J3_SERVER_CONTENT tx=1 digest="+"a"*64,
       "LogTemp: Display: J3_SERVER_CLIENT_INSTALLED player=257 tx=1 serial=1"]
    c=["LogGP020C: Display: J3H_CLIENT_AGREEMENT epoch=9 player=257 protocol=5",
       "LogGP020C: Display: J3_CLIENT_CONTENT tx=1 digest="+"a"*64,
       "LogGP020C: Display: J3_CLIENT_INSTALLED tx=1 serial=1",
       "LogTemp: Display: J3_CUTOVER_NP_ALIGNED tx=1 frame=10"]
    for i in range(1,n+1):
        f=i*15
        pose=f"rod_x={i} rod_z=10 rod_a=3.14 bob_x={i*2} bob_z=20 bob_a=0.1"
        h.append(f"LogGP020C: Display: J3H_HOST_SOLVER epoch=9 frame={f} {pose} hinge_a_cm=.01 hinge_b_cm=.02")
        c.append(f"LogGP020C: Display: J3H_CLIENT_PREDICT epoch={8 if wrong_epoch else 9} frame={f} rod_x={i+.1} rod_z=10 rod_a=-3.14 bob_x={i*2+.2} bob_z=20 bob_a=.11")
        for player,role,dest,skip in [(256,3,h,False),(257,3,h,False),(257,2,c,resim)]:
            nf=500+f-1+int(bad_native and dest is c)
            dest.append(f"LogPWGv3Physics2D: Display: GP020D32_COMMIT player_id={player} role={role} native_frame={nf} base_ms=16.000 resim={int(skip)} x={i*3} y=0 z=50 vx=1 vz=0 seed_epoch=9 seed_frame={f} seed_bodies=0 resolve_us=1 cold=0")
        h.append(f"LogGP020C: Display: GP020D32_PAIR epoch=9 frame={f} a={1 if i<=6 else 2} b=12 points=1 impulse_ns=.5 min_sep_cm=-.02 peak_b_cmps=1")
    return "\n".join(h),"\n".join(c)

def run(h,c,windows=()):
    return analyze(h,c,9,256,257,1,2,windows)

class Review(unittest.TestCase):
    def test_exact(self):
        r=run(*logs(),windows=(("host",15,90),("client",105,180)))
        self.assertEqual(r["status"],"MEASURED_SCOPED")
        self.assertEqual(r["sample_counts"]["exact_paired_frames"],12)
        self.assertAlmostEqual(r["metrics"]["bob_cm"]["max"],.2)
        self.assertLess(r["metrics"]["rod_rad"]["max"],.004)
        self.assertEqual([x["contact_frames"] for x in r["action_windows"]],[6,6])
        self.assertEqual([x["capsule_xz_excursion_cm"] for x in r["action_windows"]],[15,15])
    def test_resim_only(self):
        self.assertEqual(run(*logs(resim=True))["sample_counts"]["exact_paired_frames"],0)
    def test_native_mismatch(self):
        self.assertEqual(run(*logs(bad_native=True))["sample_counts"]["exact_paired_frames"],0)
    def test_wrong_epoch(self):
        self.assertEqual(run(*logs(wrong_epoch=True))["sample_counts"]["exact_paired_frames"],0)
    def test_missing_commit(self):
        h,c=logs()
        c="\n".join(x for x in c.splitlines() if "GP020D32_COMMIT" not in x)
        self.assertEqual(run(h,c)["status"],"PARTIAL_EVIDENCE")
    def test_too_few(self):
        self.assertEqual(run(*logs(n=9))["status"],"PARTIAL_EVIDENCE")
    def test_digest_mismatch(self):
        h,c=logs()
        self.assertEqual(run(h,c.replace("a"*64,"b"*64))["status"],"PARTIAL_EVIDENCE")
    def test_serial_mismatch(self):
        h,c=logs()
        self.assertEqual(run(h,c.replace("serial=1","serial=2"))["status"],"PARTIAL_EVIDENCE")
    def test_same_log(self):
        h,_=logs()
        with self.assertRaises(ValueError):run(h,h)
    def test_conflicting_duplicate(self):
        h,c=logs()
        row=next(x for x in c.splitlines() if "J3H_CLIENT_PREDICT" in x)
        with self.assertRaises(ValueError):run(h,c+"\n"+row.replace("rod_x=1.1","rod_x=9.9"))
    def test_duplicate_not_extra_sample(self):
        h,c=logs()
        row=next(x for x in c.splitlines() if "J3H_CLIENT_PREDICT" in x)
        r=run(h,c+"\n"+row)
        self.assertEqual(r["sample_counts"]["identical_duplicates_not_counted"],1)
        self.assertEqual(r["sample_counts"]["exact_paired_frames"],12)
    def test_nonfinite(self):
        h,c=logs()
        with self.assertRaises(ValueError):run(h,c.replace("bob_a=.11","bob_a=nan").replace("bob_a=0.11","bob_a=nan"))
    def test_wrong_role(self):
        h,c=logs()
        self.assertEqual(run(h,c.replace("role=2","role=1"))["sample_counts"]["exact_paired_frames"],0)
    def test_marker_echo_not_telemetry(self):
        h,c=logs()
        h=h.replace("LogGP020C: Display: J3H_HOST_SOLVER","python echo J3H_HOST_SOLVER")
        self.assertEqual(run(h,c)["sample_counts"]["exact_paired_frames"],0)
    def test_no_finalize(self):
        h,c=logs()
        h="\n".join(x for x in h.splitlines() if "J3H_FINALIZED" not in x)
        self.assertEqual(run(h,c)["sample_counts"]["exact_paired_frames"],0)
    def test_no_action_window_not_a_contact_pass(self):
        r=run(*logs())
        self.assertEqual(r["action_windows"],[])
        self.assertTrue(r["actual_contact_samples"])
    def test_late_marker_no_real_commit(self):
        h,c=logs()
        # Moving all predicted markers after commits must not manufacture a matched sample.
        rows=c.splitlines()
        c="\n".join([x for x in rows if "J3H_CLIENT_PREDICT" not in x]+[x for x in rows if "J3H_CLIENT_PREDICT" in x])
        self.assertEqual(run(h,c)["sample_counts"]["exact_paired_frames"],0)

if __name__=="__main__":
    unittest.main(verbosity=2)
