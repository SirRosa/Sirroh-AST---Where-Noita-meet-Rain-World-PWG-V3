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


class CompactArchiveReview(unittest.TestCase):
    def marker(self, loading=0, frame=15, own=2, raw=1286, packed=701, geometry=1):
        return (f"LogPWGv3Physics2D: Display: J3H_NP_ARCHIVE loading={loading} "
                f"epoch=9 frame={frame} geometry={geometry} own={own} raw={raw} packed={packed} codec=1")

    def deserialize(self, frame=15, own=2):
        return f"LogPWGv3Physics2D: Display: J3_NP_DESERIALIZED epoch=9 frame={frame} geometry=1 own={own} bytes=1286"

    def report(self, h_extra="", c_extra="", aligned=True):
        h,c=logs()
        c="\n".join(x for x in c.splitlines() if "J3_CUTOVER_NP_ALIGNED" not in x)
        if aligned:
            c_extra += "\nLogTemp: Display: J3_CUTOVER_NP_ALIGNED tx=1 frame=15"
        return analyze(h+"\n"+h_extra,c+"\n"+c_extra,9,256,257,1,2,compact_np5=True)["compact_np5"]

    def test_no_save(self):
        self.assertEqual(self.report()["region"],"NO_HOST_SAVE_FOR_CLIENT")

    def test_wrong_recipient_save(self):
        self.assertEqual(self.report(self.marker(own=1), self.marker(loading=1))["region"],"NO_HOST_SAVE_FOR_CLIENT")

    def test_no_load(self):
        r=self.report(self.marker())
        self.assertEqual(r["region"],"NO_CLIENT_LOAD")
        self.assertEqual(r["host"]["save"]["max_packed"],701)

    def test_wrong_frame(self):
        self.assertEqual(self.report(self.marker(),self.marker(loading=1,frame=16))["region"],
                         "NO_EXACT_ARCHIVE_STAMP_MATCH")

    def test_wrong_geometry_or_size(self):
        for row in (self.marker(loading=1,geometry=2),self.marker(loading=1,packed=700)):
            self.assertEqual(self.report(self.marker(),row)["region"],"NO_EXACT_ARCHIVE_STAMP_MATCH")

    def test_load_without_deserialized(self):
        self.assertEqual(self.report(self.marker(),self.marker(loading=1))["region"],
                         "NO_ADJACENT_DESERIALIZED_MARKER")

    def receipt(self, frame=15):
        return f"LogTemp: Display: J3_NP_RECEIPT_TX tx=1 frame={frame}"

    def test_load_without_receipt(self):
        r=self.report(self.marker(),self.marker(loading=1)+"\n"+self.deserialize())
        self.assertEqual(r["region"],"LOAD_OBSERVED_RECEIPT_MISSING")
        self.assertEqual(r["adjacent_deserialized_count"],1)

    def test_receipt_without_alignment(self):
        c=self.marker(loading=1)+"\n"+self.deserialize()+"\n"+self.receipt()
        r=self.report(self.marker(),c,aligned=False)
        self.assertEqual(r["region"],"RECEIPT_OBSERVED_ALIGNMENT_MISSING")

    def test_receipt_before_load_or_wrong_frame(self):
        c=self.marker(loading=1)+"\n"+self.deserialize()
        for row in (self.receipt()+"\n"+c,c+"\n"+self.receipt(16)):
            self.assertEqual(self.report(self.marker(),row)["region"],"LOAD_OBSERVED_RECEIPT_MISSING")

    def test_duplicate_invocations_not_packets(self):
        h=self.marker();c=self.marker(loading=1)+"\n"+self.deserialize()
        r=self.report(h+"\n"+h,c+"\n"+c+"\n"+self.receipt())
        self.assertEqual(r["region"],"ARCHIVE_RECEIPT_ALIGNMENT_MARKERS_OBSERVED")
        self.assertEqual(r["matched_load_count"],2)
        self.assertEqual(r["unique_matched_stamps"],1)

    def test_refusal_pre_epoch(self):
        row="LogPWGv3Physics2D: Warning: J3H_NP_SERIALIZE_REFUSED stage=header loading=1 epoch=0 frame=0 own=0 ar_error=1"
        r=self.report(self.marker(),row)
        self.assertEqual(r["region"],"NO_CLIENT_LOAD")
        self.assertEqual(r["client"]["refusals"][0]["stage"],"header")

    def test_invalid_framing(self):
        with self.assertRaises(ValueError):
            self.report(self.marker(packed=65535))

    def test_echo_not_archive(self):
        self.assertEqual(self.report(self.marker().replace("LogPWGv3Physics2D: Display:","python echo"))["region"],
                         "NO_HOST_SAVE_FOR_CLIENT")

    def test_opt_in_only(self):
        h,c=logs()
        malformed=self.marker()+" raw=1"
        self.assertIsNone(run(h+"\n"+malformed,c)["compact_np5"])

if __name__=="__main__":
    unittest.main(verbosity=2)
