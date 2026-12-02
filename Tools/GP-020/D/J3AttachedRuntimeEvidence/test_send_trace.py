"""CP97 synthetic controls for R04 observations. Not native runtime."""
import unittest
from review import analyze
from test_review import logs

def trace(phase,seq=1,loading=0,saving=1,protocol=5,own=2,epoch=9,frame=15,authority=1,error=0,success=0):
    return (f"LogPWGv3Physics2D: Display: J3H_NP_TRACE phase={phase} seq={seq} loading={loading} saving={saving}"
            f" protocol={protocol} authority={authority} epoch={epoch} frame={frame} geometry=1 own={own}"
            f" bytes=1286 error={error} success_known={int(phase=='exit')} success={success} pos=-1 monotonic=1.0")
def output(native=514,own=2,player=257,protocol=5,seed=1,typ="PWGv3D32SyncState"):
    return (f"LogPWGv3Physics2D: Display: J3H_NP_OUTPUT player={player} role=3 native={native} prior=1"
            f" count=2 types=MoverDefaultSyncState,{typ} seed={seed} protocol={protocol} epoch=9 frame=15 own={own} raw=1286 authority=1")
def tick(sample=1,authority=0,ap=511,sp=511,pending=60,offset=500,active=1):
    return (f"LogGP020C: Display: J3H_NP_TICK sample={sample} authority={authority} active={active} sequence=8 pending={pending}"
            f" offset={offset} confirmed=20 latest_ap={ap} latest_sp={sp} in_total=100 out_total=200 monotonic=1.1")
def view(kind="pending",own=2,player=257,sample=1,role=3):
    return (f"LogGP020C: Display: J3H_NP_VIEW sample={sample} role={role} remote=2 player={player} kind={kind}"
            f" view=514 last=514 count=2 types=MoverDefaultSyncState,PWGv3D32SyncState seed=1 protocol=5 epoch=9 frame=15 own={own} raw=1286")
def call(seq=1,**kw):
    return "\n".join([trace(p,seq=seq,**kw) for p in ("enter","protocol","header")]+[trace("exit",seq=seq,success=1,**kw)])
def report(h=(),c=()):
    a,b=logs()
    return analyze(a+"\n"+"\n".join(h),b+"\n"+"\n".join(c),9,256,257,1,2,send_trace=True)["send_trace"]
class TraceReview(unittest.TestCase):
    def test_seeded_pending_without_save(self):
        r=report([output(),tick(authority=1),view(),view("cached")],[tick()])
        self.assertEqual(r["region"],"HOST_OUTPUT_AND_PENDING_SEEDED_NO_NP5_SAVE_OBSERVED")
        self.assertEqual(r["first_output_minus_latest_ap_frames"],3)
        self.assertFalse(r["host"]["coverage"]["save"]["total_invocations_known"])
    def test_wrong_mapping(self):
        self.assertEqual(report([output(native=515),view()])["region"],"NO_MAPPED_HOST_CLIENT_KEY_OUTPUT_OBSERVED")
    def test_wrong_owner(self):
        self.assertEqual(report([output(own=1),view(own=1)])["actual_mapped_host_output"]["count"],0)
    def test_success_without_compact(self):
        self.assertEqual(report([call()])["region"],"HOST_NP5_SUCCESS_TRACE_WITHOUT_COMPACT_MARKER")
    def test_early_failure(self):
        r=report([trace("enter"),trace("protocol",error=1),trace("exit",error=1)])
        self.assertEqual(r["region"],"HOST_NP5_SERIALIZER_FAILURE_OBSERVED")
        self.assertTrue(r["host"]["calls"][0]["failed_before_header_observed"])
    def test_entry_no_exit(self):
        self.assertEqual(report([trace("enter")])["region"],"HOST_NP5_ENTRY_OBSERVED_RESULT_UNCONFIRMED")
    def test_load_entry_not_wire(self):
        r=report([], [trace("enter",loading=1,saving=0),trace("protocol",loading=1,saving=0,protocol=3),trace("exit",loading=1,saving=0,protocol=3)])
        self.assertEqual(r["client_np5_client_key_calls"]["count"],0)
        self.assertEqual(r["client"]["calls"][0]["observed_protocol"],3)
    def test_load_preheader_not_attributed(self):
        r=report([], [trace("enter",loading=1,saving=0),trace("protocol",loading=1,saving=0),trace("exit",loading=1,saving=0)])
        self.assertEqual(r["client_np5_client_key_calls"]["count"],0)
        self.assertEqual(r["unattributed_client_np5_failures"]["count"],1)
    def test_load_complete(self):
        r=report([call()],[call(loading=1,saving=0)])
        self.assertEqual(r["client_np5_client_key_calls"]["count"],1)
        self.assertEqual(r["region"],"HOST_NP5_SUCCESS_TRACE_WITHOUT_COMPACT_MARKER")
    def test_other_owner_not_client_save(self):
        self.assertEqual(report([call(own=1)])["host_np5_client_key_calls"]["count"],0)
    def test_sparse_counter(self):
        r=report([call(seq=1),call(seq=128)])
        self.assertTrue(r["host"]["coverage"]["save"]["sparse_sampling_beyond_64"])
        self.assertEqual(len(r["host"]["coverage"]["save"]["missing_expected_samples_through_observed_max"]),63)
    def test_wrong_sample_serial(self):
        with self.assertRaises(ValueError):report([call(seq=65)])
    def test_duplicate_phase(self):
        with self.assertRaises(ValueError):report([trace("enter"),trace("enter")])
    def test_order(self):
        with self.assertRaises(ValueError):report([trace("exit"),trace("enter")])
    def test_invalid_collection(self):
        with self.assertRaises(ValueError):report([output(typ="Other")])
    def test_echo_not_observation(self):
        self.assertEqual(report([output().replace("LogPWGv3Physics2D: Display:","python echo")])["actual_mapped_host_output"]["count"],0)
    def test_same_sample_multiple_worlds(self):
        r=report([tick(authority=1),tick(authority=1),view()])
        self.assertIsNone(r["host"]["views"][0]["unambiguous_tick_line"])
    def test_archive_uses_exact_existing_parser(self):
        h="LogPWGv3Physics2D: Display: J3H_NP_ARCHIVE loading=0 epoch=9 frame=15 geometry=1 own=2 raw=1286 packed=701 codec=1"
        self.assertEqual(report([h])["region"],"NO_CLIENT_LOAD")
    def test_opt_in_only(self):
        a,b=logs()
        r=analyze(a+"\n"+output(typ="Other"),b,9,256,257,1,2)
        self.assertIsNone(r["send_trace"])
    def test_signed_negative_offset(self):
        r=report([output()],[tick(pending=700,offset=-180)])
        self.assertEqual(r["client"]["ticks"][0]["offset"],-180)
        self.assertTrue(r["client_frame_coordinate_coverage"]["all_covered_both_below"])
    def test_offset_out_of_range(self):
        for v in (-(2**31)-1,2**31):
            with self.assertRaises(ValueError):report([output()],[tick(offset=v)])
    def test_no_coverage(self):
        for row in (tick(pending=1),tick(active=0),tick(authority=1),tick(pending=-1)):
            self.assertFalse(report([output()],[row])["client_frame_coordinate_coverage"]["all_covered_both_below"])
    def test_either_header_reaches(self):
        r=report([output()],[tick(),tick(sample=2,ap=514)])
        self.assertFalse(r["client_frame_coordinate_coverage"]["all_covered_both_below"])
        self.assertEqual(r["client_frame_coordinate_coverage"]["either_header_reached"]["count"],1)
    def test_unknown_header_not_stall(self):
        r=report([output()],[tick(sp=-1)])
        self.assertFalse(r["client_frame_coordinate_coverage"]["all_covered_both_below"])
    def test_duplicate_world_samples_excluded(self):
        r=report([output()],[tick(),tick()])
        self.assertEqual(r["client_frame_coordinate_coverage"]["covered"]["count"],0)
    def test_no_output_no_coverage(self):
        r=report([],[tick()])
        self.assertEqual(r["client_frame_coordinate_coverage"]["covered"]["count"],0)
if __name__=="__main__":unittest.main(verbosity=2)
