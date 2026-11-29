"""Synthetic tests only. Never invoke UE, SendInput, capture or user desktop."""
import json,os,subprocess,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
from core import *
from harness import Run,submit

def config():
    return {"version":1,"run_id":"synthetic-01","scenario":"fixture","seed":847,"map":"/Game/Test/Sandbox",
        "mode":"mp","port":17777,"ready_timeout_s":1,"session_timeout_s":20,"exclusive_desktop":True,
        "project_file":"Test.uproject","bindings":["A","D","SPACE","MOUSE_LEFT"],"protected_paths":[],
        "build":{"id":"fixture","commit":"a"*40,"engine_version":"5.8.1","changelist":56057345,"files":{"x":"b"*64}},
        "isolation_approval":{"approved":True,"commit":"a"*40,"run_id":"synthetic-01","map":"/Game/Test/Sandbox",
                              "evidence":"synthetic.json","sha256":"c"*64}}
class FakeProcess:
    def __init__(self,pid=42,exit=None,timeout=False):
        self.pid=pid;self.returncode=exit;self.timeout=timeout;self.terminated=0;self.waits=0
    def poll(self):return self.returncode
    def wait(self,timeout):
        self.waits+=1
        if self.timeout and self.terminated==0:raise subprocess.TimeoutExpired("synthetic",timeout)
        if self.returncode is None:self.returncode=0
        return self.returncode
    def terminate(self):self.terminated+=1;self.returncode=1
class FakeBackend:
    def __init__(self):self.h=99;self.pid=42;self.fg=99;self.sent=[];self.physical=set();self.mouse_hwnd=99
    def owner(self,h):return self.pid if h==self.h else 0
    def foreground(self):return self.fg
    def pre_down(self,key):require(key not in self.physical,"physical key held")
    def mouse_target(self,h):require(self.mouse_hwnd==h,"cursor over foreign window")
    def send(self,key,down):self.sent.append((key,down))
class FakeClock:
    def __init__(self):self.t=0
    def now(self):return self.t
    def sleep(self,s):self.t+=s

class Offline(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.p=Path(self.temp.name)
    def tearDown(self):self.temp.cleanup()
    def inp(self,backend=None,proc=None,check=lambda:None):
        b=backend or FakeBackend();p=proc or FakeProcess();events=[]
        return Input(b,p,99,events.append,check),b,events
    def held(self,inp,codes,seconds,mid=None):
        clock=FakeClock()
        with patch("core.time.monotonic",clock.now),patch("core.time.sleep",clock.sleep):
            inp.hold(codes,seconds,mid)
    def ready(self):
        c=config();root=self.p/"role";root.mkdir()
        return c,root,{"version":1,"kind":"input_ready","run_id":c["run_id"],"role":"host","pid":42,
             "nonce":"nonce","map":c["map"],"seed":847,"scenario":"fixture","commit":"a"*40,"build_id":"fixture",
             "actual_user_dir":str(root),"actual_saved_dir":str(root/"Saved"),"writer_paths":[str(root/"Saved/SaveGames")],
             "possessed":True,"legacy_writers_active":False,"input_enabled":True}
    def test_config_approval_fail_closed(self):
        c=config();validate_config(c)
        c["isolation_approval"]["approved"]=False
        with self.assertRaises(RuntimeError):validate_config(c)
    def test_isolation_attestation_binding(self):
        c=config()
        p={"version":1,"run_id":c["run_id"],"commit":c["build"]["commit"],"build_id":c["build"]["id"],
           "map":c["map"],"root_layout":"B_roles_attempt_v1","status":"APPROVED","gate_before_beginplay":True,
           "physical_probe_verified":True,"legacy_writer_isolation_verified":True,
           "roles":["host","client"],"evidence_refs":["synthetic only"]}
        self.assertTrue(validate_isolation_proof(p,c))
        for key,bad in [("root_layout","A_only"),("roles",["host"]),("physical_probe_verified",False),
                        ("legacy_writer_isolation_verified",False),("commit","b"*40),("evidence_refs",[])]:
            with self.subTest(key=key),self.assertRaises(RuntimeError):
                validate_isolation_proof({**p,key:bad},c)
    def test_bad_run_id(self):
        c=config();c["run_id"]="../Production"
        with self.assertRaises(RuntimeError):validate_config(c)
    def test_roots_and_roles(self):
        root=run_root(self.p,"synthetic");a=role_root(root,"host",1);b=role_root(root,"client",1)
        self.assertNotEqual(a,b);self.assertNotEqual(a,role_root(root,"host",2))
        with self.assertRaises(RuntimeError):child(self.p/"Saved/SaveGames",root)
        with self.assertRaises(RuntimeError):role_root(root,"../../Saved",1)
    def test_reparse_or_symlink(self):
        other=self.p/"actual";other.mkdir()
        link=self.p/"link"
        try:link.symlink_to(other,target_is_directory=True)
        except OSError:self.skipTest("symlink privilege unavailable")
        with self.assertRaises(RuntimeError):clean_path(link/"new")
    def test_argv_roles_and_isolation(self):
        c=config();root=run_root(self.p,"synthetic")
        host=argv(c,"editor","project",role_root(root,"host",1),"host","n")
        client=argv(c,"editor","project",role_root(root,"client",1),"client","m")
        standalone=argv(c,"editor","project",role_root(root,"standalone",1),"standalone","s")
        self.assertEqual(host[2],c["map"]+"?listen");self.assertEqual(client[2],"127.0.0.1:17777")
        self.assertEqual(standalone[2],c["map"]);self.assertNotEqual(host[4],client[4])
        self.assertFalse(any("abslog" in x.lower() for x in host))
        self.assertIn("-PWGv3Sandbox",host)
        self.assertIn("-PWGv3ExpectedSavedDir="+str(role_root(root,"host",1)/"Saved"),host)
    def test_ready_pid_nonce_and_writer(self):
        c,root,v=self.ready();self.assertTrue(ready_check(v,c,"host",42,root,"nonce"))
        for k,bad in [("pid",43),("nonce","stale"),("actual_user_dir",str(self.p)),
                      ("actual_saved_dir",str(self.p/"Saved")),
                      ("writer_paths",[str(self.p/"Saved/SaveGames")]),("legacy_writers_active",True),
                      ("possessed",False)]:
            copyv={**v,k:bad}
            with self.subTest(k=k),self.assertRaises(RuntimeError):ready_check(copyv,c,"host",42,root,"nonce")
    def test_timeout(self):
        clock=FakeClock()
        with self.assertRaisesRegex(RuntimeError,"timeout"):
            wait_ready(FakeProcess(),lambda:None,lambda x:None,lambda:None,.3,clock.now,clock.sleep)
    def test_crash_before_ready(self):
        clock=FakeClock()
        with self.assertRaisesRegex(RuntimeError,"exited"):
            wait_ready(FakeProcess(exit=3),lambda:{},lambda x:None,lambda:None,1,clock.now,clock.sleep)
    def test_ready_after_poll(self):
        clock=FakeClock();data=[None,{"fresh":True}]
        self.assertAlmostEqual(wait_ready(FakeProcess(),lambda:data.pop(0),lambda v:self.assertTrue(v["fresh"]),
                                        lambda:None,1,clock.now,clock.sleep),.1)
    def test_wrong_pid_and_hwnd(self):
        inp,b,events=self.inp();b.pid=43
        with self.assertRaisesRegex(RuntimeError,"HWND/PID"):self.held(inp,["D"],.1)
        self.assertEqual(b.sent,[])
        b.pid=42;b.h=98
        with self.assertRaisesRegex(RuntimeError,"HWND/PID"):self.held(inp,["D"],.1)
        self.assertEqual(b.sent,[])
    def test_initial_foreign_focus_no_input(self):
        inp,b,events=self.inp();b.fg=77
        with self.assertRaisesRegex(RuntimeError,"focus"):self.held(inp,["D"],.1)
        self.assertEqual(b.sent,[])
    def test_focus_loss_releases_only_owned_downs(self):
        inp,b,events=self.inp()
        def lost():b.fg=77
        with self.assertRaisesRegex(RuntimeError,"focus"):self.held(inp,["D","SPACE"],.1,lost)
        self.assertEqual(b.sent,[("D",True),("SPACE",True),("SPACE",False),("D",False)])
        self.assertEqual(inp.held,[]);self.assertTrue(any(x["kind"]=="emergency_up" for x in events))
    def test_preheld_never_release_foreign_key(self):
        inp,b,events=self.inp();b.physical.add("D")
        with self.assertRaisesRegex(RuntimeError,"physical key"):self.held(inp,["D"],.1)
        self.assertEqual(b.sent,[])
    def test_foreign_mouse_target_no_down_or_up(self):
        inp,b,events=self.inp();b.mouse_hwnd=777
        with self.assertRaisesRegex(RuntimeError,"cursor over foreign"):
            self.held(inp,["MOUSE_LEFT"],.1)
        self.assertEqual(b.sent,[]);self.assertEqual(inp.held,[])
    def test_focus_changes_during_integrity_check(self):
        b=FakeBackend()
        inp,b,events=self.inp(backend=b,check=lambda:setattr(b,"fg",77))
        with self.assertRaisesRegex(RuntimeError,"focus"):
            self.held(inp,["D"],.1)
        self.assertEqual(b.sent,[])
    def test_process_crash_during_hold(self):
        proc=FakeProcess();inp,b,events=self.inp(proc=proc)
        with self.assertRaisesRegex(RuntimeError,"dead"):self.held(inp,["MOUSE_LEFT"],.1,lambda:setattr(proc,"returncode",3))
        self.assertEqual(b.sent,[("MOUSE_LEFT",True),("MOUSE_LEFT",False)])
    def test_normal_chord_and_release(self):
        inp,b,events=self.inp();self.held(inp,["A","SPACE"],.1)
        self.assertEqual(b.sent,[("A",True),("SPACE",True),("SPACE",False),("A",False)])
        self.assertEqual(inp.held,[])
    def test_stop_only_original_process(self):
        owned=FakeProcess(timeout=True);foreign=FakeProcess(pid=555);closed=[]
        self.assertEqual(owned_stop(owned,lambda:closed.append(owned.pid)),1)
        self.assertEqual(owned.terminated,1);self.assertEqual(foreign.terminated,0);self.assertEqual(closed,[42])
        crashed=FakeProcess(exit=3);self.assertEqual(owned_stop(crashed,lambda:self.fail("closed dead")),3)
    def test_no_evidence_no_pass(self):
        self.assertEqual(verdict({"input_events":[1],"oracle":"MATCH"}),"BLOCKED")
        self.assertEqual(verdict({"fault":"crash"}),"FAIL")
        evidence={k:True for k in ("input_events","before","during","after","actual_state","expected")}
        self.assertEqual(verdict({**evidence,"oracle":"MATCH"}),"PASS")
        self.assertEqual(verdict({**evidence,"oracle":"MISMATCH"}),"FAIL")
    def test_oracle_actual_delta_and_reject_missing(self):
        states={"before":{"state":{"X":1}},"after":{"state":{"X":5}}}
        rule={"at":"after","path":["state","X"],"op":"delta_range","min":3,"max":5}
        self.assertEqual(evaluate([rule],states)["oracle"],"MATCH")
        self.assertEqual(evaluate([{**rule,"min":8,"max":10}],states)["oracle"],"MISMATCH")
        with self.assertRaises(RuntimeError):evaluate([{**rule,"path":["state","Y"]}],states)
    def test_state_stale_and_wrong_player_data(self):
        c=config();v={"version":1,"run_id":c["run_id"],"role":"host","pid":42,"nonce":"n","map":c["map"],
             "seed":847,"scenario":"fixture","commit":"a"*40,"build_id":"fixture","seq":10,
             "utc":utc(),"phase":"gameplay","possessed":True,"input_enabled":True,
             "player_id":"p","pawn_id":"pawn","state":{"X":10}}
        self.assertEqual(state_check(v,c,"host",42,"n",9),v)
        with self.assertRaises(RuntimeError):state_check(v,c,"host",42,"n",10)
        with self.assertRaises(RuntimeError):state_check({**v,"utc":"2000-01-01T00:00:00+00:00"},c,"host",42,"n")
        with self.assertRaises(RuntimeError):state_check({**v,"pawn_id":""},c,"host",42,"n")
    def test_percentiles(self):
        z=stats([10.,20.,30.,40.,50.])
        self.assertEqual(z["n"],5);self.assertEqual(z["p50"],30)
        self.assertAlmostEqual(z["p95"],48.);self.assertAlmostEqual(z["p99"],49.6)
        self.assertEqual(z["max"],50)
        with self.assertRaises(RuntimeError):stats([])
    def test_csv_dynamic_header_and_duplicate_unmeasured(self):
        # Synthetic values, actual E2 layout pattern (initial/final EVENTS + duplicate irrelevant columns).
        f=self.p/"fixture.csv";f.write_text("EVENTS,FrameTime,GameThreadTime\n,10,7\n,20,8\n,60,9,3\n,NaN,2\n,101,4,5\nEVENTS,FrameTime,GameThreadTime,GPUTime,Unused,Unused\n[HasHeaderRowAtEnd],1\n")
        x=csv_metrics(f,"gameplay")
        self.assertEqual(x["metrics"]["FrameTime"]["n"],4)
        self.assertEqual(x["metrics"]["FrameTime"]["p50"],40)
        self.assertEqual(x["metrics"]["FrameTime"]["gt_50ms"],2)
        self.assertEqual(x["metrics"]["FrameTime"]["gt_100ms"],1)
        self.assertEqual(x["metrics"]["GPUTime"]["n"],2)
        self.assertEqual(x["metrics"]["PeerRTTMs"]["status"],"N/A")
        self.assertFalse(csv_metrics(f,"mixed")["gameplay_eligible"])
    def test_csv_duplicate_measured_and_empty_fail(self):
        f=self.p/"bad.csv";f.write_text("EVENTS,FrameTime,FrameTime\n,2,3\n")
        with self.assertRaisesRegex(RuntimeError,"ambiguous"):csv_metrics(f,"gameplay")
        f.write_text("EVENTS,FrameTime\n,NaN\n")
        with self.assertRaisesRegex(RuntimeError,"no valid"):csv_metrics(f,"gameplay")
    def test_peer_metrics_separate_phase_and_nonce(self):
        rows=[{"role":"host","nonce":"n","interval_id":"i","phase":"gameplay","peer_id":peer,"metric":"PeerRTTMs","value":v}
              for peer,v in [("one",2),("one",4),("two",8)]]
        rows.extend([{**rows[0],"phase":"menu","value":500},{**rows[0],"nonce":"old","value":900}])
        x=metric_records(rows,"host","n","gameplay","i")
        self.assertEqual(x["per_peer"]["one"]["PeerRTTMs"]["p50"],3)
        self.assertEqual(x["per_peer"]["two"]["PeerRTTMs"]["p50"],8)
        self.assertEqual(x["rejected"],1)
    def test_lifecycle_missing_and_failed_are_na(self):
        b={"role":"host","nonce":"n","operation_id":"1","operation":"save"}
        v=[{**b,"event":"save_begin","mono_ms":10},{**b,"event":"save_end","mono_ms":12,"status":"PASS","bytes":123}]
        r=lifecycle_metrics(v,"host","n")
        self.assertEqual(r["metrics"]["SaveMs"]["p50"],2)
        self.assertEqual(r["metrics"]["SaveBytes"]["p50"],123)
        self.assertEqual(r["metrics"]["ResetToReadyMs"]["status"],"N/A")
        r=lifecycle_metrics(v[:1],"host","n")
        self.assertEqual(r["metrics"]["SaveMs"]["status"],"N/A");self.assertEqual(len(r["issues"]),1)
    def test_memory_no_fake_zero(self):
        x=os_samples([{"ProcessRAMBytes":20,"ProcessVRAMBytes":None},{"ProcessRAMBytes":40}])
        self.assertEqual(x["ProcessRAMBytes"]["p50"],30)
        self.assertEqual(x["ProcessVRAMBytes"]["status"],"N/A")
    def test_production_inventory_changes(self):
        f=self.p/"Saved/SaveGames/a.sav";f.parent.mkdir(parents=True);f.write_bytes(b"synthetic")
        a=inventory(self.p,["Saved/SaveGames"]);f.write_bytes(b"changed")
        self.assertNotEqual(a,inventory(self.p,["Saved/SaveGames"]))
        with self.assertRaises(RuntimeError):inventory(self.p,["../outside"])
    def test_reconnect_stale_status_and_no_pid_adoption(self):
        root=run_root(self.p,"synthetic");root.mkdir(parents=True);(root/"processed").mkdir();(root/"commands").mkdir()
        status={"utc":"2000-01-01T00:00:00+00:00","status":"READY","run_id":"synthetic","session_nonce":"nonce","roles":{"host":{"pid":999}}}
        write_json(root/"status.json",status)
        with self.assertRaisesRegex(RuntimeError,"freshly ready"):submit(root,"test",{"op":"test"})
        write_json(root/"status.json",{**status,"utc":utc()})
        submit(root,"test",{"op":"test"})
        self.assertEqual(json.loads((root/"commands/test.json").read_text())["session_nonce"],"nonce")
        with self.assertRaises(RuntimeError):submit(root,"test",{"op":"stop"})
    def test_supervisor_mock_crash_cleanup_retains_evidence(self):
        c=config();run=Run(c,self.p,self.p/"engine")
        owned=FakeProcess(exit=3);foreign=FakeProcess(pid=200)
        class Backend(FakeBackend):
            def close(self,p):raise AssertionError("never close exited process")
        run.backend=Backend()
        def launch(role):
            root=role_root(run.root,role,1);root.mkdir(parents=True);(root/"bridge").mkdir()
            run.children[role]={"process":owned,"root":root,"nonce":"n","attempt":1,"hwnd":99}
            raise RuntimeError("synthetic launch crash")
        with patch.object(run,"preflight",lambda:None),patch.object(run,"launch",launch):
            self.assertEqual(run.execute(),1)
        result=json.loads((run.root/"result.json").read_text())
        self.assertEqual(result["status"],"FAIL");self.assertEqual(result["exits"][0]["exit"],3)
        self.assertEqual(result["owned_remaining"],{});self.assertEqual(foreign.terminated,0)
        self.assertTrue((run.root/"index.json").exists())
    @unittest.skipUnless(os.name=="nt","Win64 ABI only; no OS calls")
    def test_win64_input_abi(self):
        import ctypes
        from win import Event,ExtendedLimit
        self.assertEqual(ctypes.sizeof(Event),40)
        self.assertEqual(ctypes.sizeof(ExtendedLimit),144)

if __name__=="__main__":unittest.main(verbosity=2)
