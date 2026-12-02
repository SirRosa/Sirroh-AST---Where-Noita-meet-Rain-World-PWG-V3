"""Synthetic changed-risk controls only; no runtime evidence."""
import unittest
from review import analyze
from test_review import logs

def trace(phase,seq=1,loading=0,protocol=5,epoch=9,own=2,error=0,success=0):
    return (f"LogPWGv3Physics2D: Display: J3H_NP_TRACE phase={phase} seq={seq} loading={loading} saving={1-loading} "
            f"protocol={protocol} authority=1 epoch={epoch} frame=15 geometry=1 own={own} bytes=1286 error={error} "
            f"success_known={int(phase=='exit')} success={success} pos=-1 monotonic=1.0")
def output(native=514,own=2):
    return (f"LogPWGv3Physics2D: Display: J3H_NP_OUTPUT player=257 role=3 native={native} prior=0 count=2 "
            f"types=MoverDefaultSyncState,PWGv3D32SyncState seed=1 protocol=5 epoch=9 frame=15 own={own} raw=1286 authority=1")
def tick(ap=511,sp=511,pending=20,offset=500):
    return (f"LogGP020C: Display: J3H_NP_TICK sample=1 authority=0 active=1 sequence=1 pending={pending} offset={offset} "
            f"confirmed=1 latest_ap={ap} latest_sp={sp} in_total=100 out_total=200 monotonic=2.0")
def result(h="",c="",enabled=True):
    a,b=logs(n=0)
    return analyze(a+"\n"+h,b+"\n"+c,9,256,257,1,2,send_trace=enabled)
class SendTrace(unittest.TestCase):
    def test_exact_output_no_sample(self):
        r=result(output(),tick())["send_trace"]
        self.assertEqual(r["region"],"VALID_OUTPUT_OBSERVED_NO_SAMPLED_NP5_SAVE_ENTRY")
        self.assertEqual(r["first_selected_output_native"],514)
        self.assertTrue(r["both_headers_below_first_output_within_samples"])
    def test_wrong_output_clock(self):
        self.assertEqual(result(output(native=515),tick())["send_trace"]["region"],"NO_EXACT_SELECTED_NP5_OUTPUT_OBSERVED")
    def test_no_header_stall_inference_outside_samples(self):
        for c in ("",tick(ap=514),tick(pending=1,offset=500)):
            self.assertFalse(result(output(),c)["send_trace"]["both_headers_below_first_output_within_samples"])
    def test_early_failure(self):
        h="\n".join((output(),trace("enter"),trace("protocol"),trace("exit",error=1)))
        self.assertEqual(result(h)["send_trace"]["region"],"SAMPLED_HOST_NP5_EARLY_ERROR")
    def test_success_without_compact(self):
        h="\n".join((output(),trace("enter"),trace("protocol"),trace("header"),trace("exit",success=1)))
        self.assertEqual(result(h)["send_trace"]["region"],"SAMPLED_HOST_NP5_EXIT_SUCCESS_NO_COMPACT_SUCCESS_MARKER")
    def test_load_entry_default_not_wire(self):
        c="\n".join((trace("enter",loading=1,protocol=5,epoch=9,own=2),trace("exit",loading=1,error=1)))
        r=result(output(),c)["send_trace"]
        self.assertEqual(r["sampled_client_np5_load_count"],0)
        self.assertEqual(r["sampled_selected_load_count"],0)
    def test_load_header_actual_stamp(self):
        c="\n".join((trace("enter",loading=1,protocol=2,epoch=0,own=0),
                    trace("protocol",loading=1,epoch=0,own=0),trace("header",loading=1),trace("exit",loading=1,success=1)))
        r=result(output(),c)["send_trace"]
        self.assertEqual(r["sampled_selected_load_count"],1)
    def test_interleaving_and_sampling_gap(self):
        h="\n".join((trace("enter"),trace("enter",seq=128),trace("protocol"),trace("protocol",seq=128),
                    trace("header"),trace("exit",success=1),trace("header",seq=128),trace("exit",seq=128,success=1)))
        self.assertEqual(result(h)["send_trace"]["sampled_selected_save_count"],2)
    def test_duplicate_phase_rejected(self):
        with self.assertRaises(ValueError):result(trace("enter")+"\n"+trace("enter"))
    def test_bad_order_rejected(self):
        with self.assertRaises(ValueError):result(trace("exit")+"\n"+trace("enter"))
    def test_echo_not_sample(self):
        r=result(trace("enter").replace("LogPWGv3Physics2D: Display:","python echo"))["send_trace"]
        self.assertEqual(r["sampled_host_np5_save_count"],0)
    def test_wrong_owner_no_selected_save(self):
        h="\n".join(trace(x,own=1) for x in ("enter","protocol","header","exit"))
        r=result(h)["send_trace"]
        self.assertEqual(r["sampled_selected_save_count"],0)
    def test_existing_compact_evidence_precedence(self):
        h="LogPWGv3Physics2D: Display: J3H_NP_ARCHIVE loading=0 epoch=9 frame=15 geometry=1 own=2 raw=1286 packed=701 codec=1"
        self.assertEqual(result(h)["send_trace"]["region"],"NO_CLIENT_LOAD")
    def test_seedless_and_current_client_views_preserved(self):
        def view(sample,role,seed,protocol,epoch,own,raw,frame,types):
            return (f"LogGP020C: Display: J3H_NP_VIEW sample={sample} role={role} remote=3 player=257 kind=pending view=514 last=514 "
                    f"count={len(types.split(','))} types={types} seed={seed} protocol={protocol} epoch={epoch} frame={frame} own={own} raw={raw}")
        h=view(1,3,1,5,9,2,1286,15,"MoverDefaultSyncState,PWGv3D32SyncState")
        c="\n".join((view(1,2,0,-1,-1,-1,-1,-1,"MoverDefaultSyncState"),
                      view(2,2,1,5,9,2,1286,15,"MoverDefaultSyncState,PWGv3D32SyncState"),
                      view(3,2,1,5,8,2,1286,15,"MoverDefaultSyncState,PWGv3D32SyncState"),
                      view(4,1,1,5,9,2,1286,15,"MoverDefaultSyncState,PWGv3D32SyncState")))
        r=result(h,c)["send_trace"]
        self.assertEqual(len(r["host"]["selected_views"]),1)
        self.assertEqual([x["seed"] for x in r["client"]["selected_views"]],[0,1,1])
        self.assertEqual([x["selected_current_profile"] for x in r["client"]["selected_views"]],[False,True,False])
    def test_signed_native_offset(self):
        r=result(output(),tick(pending=700,offset=-180))["send_trace"]
        self.assertTrue(r["both_headers_below_first_output_within_samples"])
    def test_opt_in_only(self):
        self.assertIsNone(result(trace("enter")+" seq=1",enabled=False)["send_trace"])
if __name__=="__main__":unittest.main(verbosity=2)
