"""AUTO-R targeted focus policy regression; no UE, window creation or OS input."""
import copy, json, os, subprocess, sys, tempfile, time, unittest, threading
from pathlib import Path
from unittest.mock import patch
from focus_policy import *
from win_contained import OwnedNative, VisibilityAudit
from native_session import config_validate, approval_check, canonical_hash, REVIEW_KINDS, MAP, PROFILE, PROJECT, REQUIRED_SOURCE, DLL, RUNNER_PATHS
def case(name,role="host",kind="move",keys=None,seconds=.45,action="/Fixture/Move",negative="",capture=False,gait="",target=0):
    return {"id":name,"role":role,"kind":kind,"keys":keys or ["D"],"seconds":seconds,"gait":gait,"target":target,
        "action":action,"negative":negative,"capture":capture}
def cfg():
    return {"version":1,"run_id":"fixture-proof","mode":"mp","map":MAP,"seed":1000,"scenario":"GP010A_Control","port":17785,
        "profile":PROFILE.copy(),"build":{"commit":"a"*40,"id":"b"*64,"files":{**{k:"b"*64 for k in [PROJECT,*REQUIRED_SOURCE,DLL]},"Binaries/Win64/test.target":"b"*64,**{n:"b"*64 for n in ("L_PWGv3_Sandbox.umap","BP_SirrohCharacter.uasset","IMC_Sandbox.uasset","IMC_AST.uasset","AST_GameInstance.uasset","AST_PWGv3.uplugin")}}},
        "engine_files":{k:"b"*64 for k in ("Engine/Binaries/Win64/UnrealEditor.exe","Engine/Binaries/Win64/UnrealEditor-Cmd.exe","Engine/Build/Build.version")},
        "runner_files":{k:"b"*64 for k in RUNNER_PATHS},"protected_paths":["Config"],"ready_timeout_s":30,"session_timeout_s":120,"max_private_bytes":2*1024**3,
        "min_available_bytes":1024**3,"max_processes":8,"preprobes":{k:{"directory":"placeholder","verified_sha256":"a"*64,"result_sha256":"a"*64,"audit_sha256":"a"*64} for k in ("host:1","client:1")},
        "cases":[case("move")]}

from protocol import publish, digest
from transport import gate_summary
BASE=Path(os.environ["AUTO_R_ARTIFACTS"])
def evidence(ledger,mode=TOLERATED):
    return {"schema_version":2,"focus_policy":mode,**ledger.evidence(),"poll_samples":max(1,ledger.polls),
            "fault":None,"policy_violation":None,"thread_stopped":True}
def output(name,value):
    BASE.mkdir(parents=True,exist_ok=True);publish(BASE/(name+".json"),value)
class FocusPolicyTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name)
    def tearDown(self):self.temp.cleanup()
    def test_strict_default_aborts_owned_not_sentinel(self):
        self.job_case("strict",None,"strict")
    def test_explicit_relaxed_observation_continues(self):
        self.job_case("relaxed",TOLERATED,"normal")
    def test_relaxed_watchdog_timeout_still_fatal(self):
        self.job_case("deadline",TOLERATED,"deadline")
    def test_relaxed_cancel_still_fatal(self):
        self.job_case("cancel",TOLERATED,"cancel")
    def test_relaxed_resource_still_fatal(self):
        self.job_case("resource",TOLERATED,"resource")
    def test_relaxed_audit_malfunction_still_fatal(self):
        self.job_case("fault",TOLERATED,"fault")
    def job_case(self,name,mode,kind):
        owner=OwnedNative(1024**3,4); stop=self.root/"stop.flag"
        ram=threading.Event();broken=threading.Event()
        args={"deadline":time.monotonic()+3 if kind=="deadline" else time.monotonic()+15,
              "stop_path":stop,"budget_check":lambda:not ram.is_set()}
        if mode is not None:args["focus_policy"]=mode
        audit=VisibilityAudit(owner,**args)
        scan=audit.scan
        def checked_scan():
            if broken.is_set():raise RuntimeError("synthetic audit malfunction")
            scan()
        audit.scan=checked_scan
        sentinel=subprocess.Popen([sys.executable,"-c","import time;time.sleep(60)"],creationflags=subprocess.CREATE_NO_WINDOW)
        marker=self.root/"tick.txt"
        try:
            audit.start()
            code="from pathlib import Path;import sys,time;p=Path(sys.argv[1]);i=0\nwhile True:\n i+=1;p.write_text(str(i));time.sleep(.03)"
            p=owner.launch([sys.executable,"-c",code,str(marker)],self.root,audit)
            until=time.monotonic()+2
            while not marker.exists() and time.monotonic()<until:time.sleep(.02)
            self.assertTrue(marker.exists());self.assertTrue(owner.member(p._handle))
            # Synthetic observations use actual owned PID, fake HWND. No Win32 UI API invoked.
            audit.record_owned(sentinel.pid,222,"show_event")
            audit.record_owned(p.pid,111,"foreground_event")
            if kind!="strict":
                audit.record_owned(p.pid,111,"show_event")
                audit.record_owned(p.pid,111,"visible_top_level")
                self.assertIsNone(p.poll());audit.check()
                def tick():
                    for _ in range(10):
                        try:return int(marker.read_text())
                        except (ValueError,OSError):time.sleep(.01)
                    raise RuntimeError("fixture tick unreadable")
                first=tick();time.sleep(.25);self.assertGreater(tick(),first)
                self.assertIsNone(p.poll());audit.check()
                if kind=="cancel":stop.touch()
                if kind=="resource":ram.set()
                if kind=="fault":broken.set()
            if kind!="normal":
                end=time.monotonic()+5
                while p.poll() is None and time.monotonic()<end:time.sleep(.03)
                self.assertIsNotNone(p.poll(),"owned process not terminated")
                with self.assertRaises(RuntimeError):audit.check()
            else:self.assertIsNone(p.poll())
        finally:
            result=owner.stop(audit);alive=sentinel.poll() is None
            if alive:sentinel.terminate()
            sentinel.wait(5)
        z=result["visibility_audit"];result["synthetic_events"]=True;result["sentinel_survived"]=alive
        output(name,result)
        self.assertTrue(alive);self.assertEqual(result["owned_remaining"],[]);self.assertEqual(result["cleanup_errors"],[])
        self.assertTrue(z["thread_stopped"]);self.assertGreater(z["poll_samples"],0)
        self.assertTrue(all(r["pid"]==p.pid for r in z["owned_events"]))
        self.assertGreater(z["observation_count"],0)
        if kind=="strict":
            self.assertEqual(z["focus_policy"],STRICT);self.assertIsNotNone(z["policy_violation"]);self.assertIsNone(z["fault"])
            self.assertFalse(audit_ok(z,STRICT));self.assertTrue(audit_ok(z,STRICT,enforce_policy=False))
            report=focus_report({**result,"status":"FAIL"},STRICT,True)
            self.assertTrue(report["audit_healthy"]);self.assertFalse(report["policy_compliant"]);self.assertFalse(report["audit_gate_passed"])
            self.assertIsNone(report["fault"]);self.assertEqual(report["continuity"],"NOT_VERIFIED_POLICY_VIOLATION")
            output("strict-report",report)
        elif kind=="normal":
            self.assertIsNone(z["fault"]);self.assertIsNone(z["policy_violation"]);validate_audit(z,TOLERATED)
            report=focus_report({**result,"status":"COMPLETE_SCOPED"},TOLERATED,True)
            self.assertTrue(report["audit_healthy"]);self.assertTrue(report["policy_compliant"]);self.assertTrue(report["audit_gate_passed"])
        else:
            self.assertIsNone(z["policy_violation"])
            expected={"deadline":"watchdog timeout","cancel":"stop requested","resource":"resource guard","fault":"synthetic audit malfunction"}[kind]
            self.assertIn(expected,z["fault"]);self.assertFalse(audit_ok(z,TOLERATED))
            report=focus_report({**result,"status":"FAIL"},TOLERATED,True)
            self.assertFalse(report["audit_healthy"]);self.assertIsNone(report["policy_compliant"]);self.assertFalse(report["audit_gate_passed"])
    def test_bounded_dedup_and_schema(self):
        ledger=FocusLedger()
        for _ in range(200):ledger.record(4,8,"show_event")
        for i in range(LIMIT+20):ledger.record(4,100+i,"visible_top_level")
        z=evidence(ledger);validate_audit(z,TOLERATED)
        self.assertEqual(len(z["owned_events"]),LIMIT);self.assertEqual(z["event_counts"]["show_event"],200)
        self.assertEqual(z["observation_count"],200+LIMIT+20);self.assertEqual(z["dropped_observations"],21)
        self.assertEqual(z["owned_events"][0]["count"],200)
        for mutation in ({"observation_count":0},{"event_counts":{}},{"dropped_observations":0},{"owned_events":[]},{"fault":"fault"},
                         {"policy_violation":"strict fault"},{"thread_stopped":False},{"poll_samples":0},{"schema_version":1},{"focus_policy":STRICT}):
            self.assertFalse(audit_ok({**z,**mutation},TOLERATED),mutation)
        self.assertFalse(audit_ok({**z,"focus_policy":STRICT},STRICT))
        output("bounded-evidence",z)
    def make_review(self,c,stage,*,mode=None,risk=None,review_mode=None,review_risk=None):
        root=self.root/("review-"+str(len(list(self.root.iterdir()))))/"run"/"GP-010-B";root.parent.mkdir(parents=True)
        project=self.root/"AST_V1_18";engine=self.root/"UE";expected=config_policy(c)
        record={"version":1,"status":"APPROVED","stage":stage,"run_id":c["run_id"],"commit":c["build"]["commit"],
                "build_id":c["build"]["id"],"project":str(project),"engine":str(engine),"config_sha256":canonical_hash(c),
                "reviewer":"synthetic-test-only","slot_authorized":True,"no_desktop":True,"artifacts":{},
                "focus_policy":expected if mode is None else mode,"operator_focus_risk_accepted":expected==TOLERATED if risk is None else risk}
        for key in REVIEW_KINDS:
            data={"saves":{},"writers":{},"metadata":{}} if key=="protected_baseline" else {
                "status":"REVIEWED","stage":stage,"run_id":c["run_id"],"build_id":c["build"]["id"],
                "config_sha256":canonical_hash(c),"findings":"Synthetic test review only, no real authorization or launch.",
                "focus_policy":expected if review_mode is None else review_mode}
            if key=="offscreen_launch_review":data["operator_focus_risk_accepted"]=expected==TOLERATED if review_risk is None else review_risk
            file=root.parent/(key+".json");publish(file,data)
            record["artifacts"][key]={"path":file.name,"sha256":digest(file)}
        proof=root.parent/"approval.json";publish(proof,record)
        return project,engine,root,proof,digest(proof)
    def test_two_stage_config_and_hash_bound_policy(self):
        for stage in ("preprobe","game"):
            base=cfg()
            if stage=="preprobe":base["preprobes"]={}
            config_validate(base,stage);self.assertEqual(config_policy(base),STRICT)
            strict=self.make_review(base,stage);approval_check(base,*strict,stage)
            for invalid in ("",None,True,"relaxed"):
                with self.assertRaises(RuntimeError):config_validate({**base,"focus_policy":invalid},stage)
            c={**base,"focus_policy":TOLERATED};config_validate(c,stage)
            proof=self.make_review(c,stage);approval_check(c,*proof,stage)
            for kwargs in ({"mode":STRICT},{"risk":False},{"review_mode":STRICT},{"review_risk":False}):
                with self.assertRaises(RuntimeError):approval_check(c,*self.make_review(c,stage,**kwargs),stage)
            with self.assertRaises(RuntimeError):approval_check(c,*strict,stage)
            with self.assertRaises(RuntimeError):approval_check(base,*proof,stage)
            with self.assertRaises(RuntimeError):approval_check(c,*proof,"game" if stage=="preprobe" else "preprobe")
            tampered=proof[2].parent/"offscreen_launch_review.json";tampered.write_text("{}")
            with self.assertRaises(RuntimeError):approval_check(c,*proof,stage)
    def test_preprobe_writer_and_game_reader_policy_schema(self):
        c={**cfg(),"focus_policy":TOLERATED};ledger=FocusLedger();ledger.record(9,99,"show_event")
        v={"pid":9,"exit":0,"production_saves_match":True,"focus_policy":TOLERATED,
            "preprobe_approval_sha256":"a"*64,"preprobe_config_sha256":"b"*64}
        spec={"result_sha256":"c"*64}
        z=preprobe_audit_record(evidence(ledger),c,"host",v,spec["result_sha256"])
        preprobe_audit_check(z,v,c,"host",spec)
        for change in ({"focus_policy":STRICT},{"fault":"watchdog"},{"role":"client"},{"pid":10},{"run_id":"other"},
                       {"build_id":"d"*64},{"result_sha256":"d"*64},{"approval_sha256":"d"*64},{"config_sha256":"d"*64},
                       {"observation_scope":"role_only"},{"stage":"game"},{"thread_stopped":False}):
            with self.assertRaises(RuntimeError):preprobe_audit_check({**z,**change},v,c,"host",spec)
        for change in ({"exit":1},{"production_saves_match":False},{"focus_policy":STRICT}):
            with self.assertRaises(RuntimeError):preprobe_audit_check(z,{**v,**change},c,"host",spec)
        with self.assertRaises(RuntimeError):preprobe_audit_check(z,v,cfg(),"host",spec)
        # strict zero evidence succeeds, strict exposure fails; no fake approvals written to pilot.
        strict=cfg();sv={**v,"focus_policy":STRICT};empty=FocusLedger()
        sz=preprobe_audit_record(evidence(empty,STRICT),strict,"host",sv,spec["result_sha256"])
        preprobe_audit_check(sz,sv,strict,"host",spec)
        with self.assertRaises(RuntimeError):preprobe_audit_record(evidence(ledger,STRICT),strict,"host",sv,spec["result_sha256"])
        output("preprobe-synthetic-audit",z)
    def test_continuity_report_not_ack_or_no_event(self):
        ledger=FocusLedger();c={"id":"move","role":"host","kind":"move"}
        ledger.poll_foreground(None,True);start=ledger.snapshot();ledger.poll_foreground(None,True);end=ledger.snapshot()
        no=case_focus(c,9,start,end,"PASS");self.assertEqual(no["continuity"],"NOT_VERIFIED")
        def result(z,cases,status="COMPLETE_SCOPED"):
            return {"runtime_attempted":True,"cases":[{"id":"move","role":"host","kind":"move","raw_status":"FAIL" if status=="FAIL" else "PASS","visual_status":"NOT_RUN"}],
                    "status":status,"focus_policy":TOLERATED,"visibility_audit":z,"focus_cases":cases,
                    "owned_remaining":[],"cleanup_errors":[],"protected_match":True}
        r=result(evidence(ledger),[no]);self.assertEqual(focus_report(r,TOLERATED,True)["continuity"],"NO_OBSERVED_FOCUS_TRANSITION")
        self.assertEqual(focus_report(r,TOLERATED,True)["exposure"],"NONE_OBSERVED")
        ledger.poll_foreground((9,99),True);ledger.poll_foreground(None,True)
        start=ledger.snapshot();ledger.poll_foreground(None,True);end=ledger.snapshot()
        good=case_focus(c,9,start,end,"PASS");self.assertEqual(good["continuity"],"PASS_SCOPED_AFTER_OBSERVED_TRANSITION")
        bad=case_focus(c,9,start,end,"ERROR");self.assertEqual(bad["continuity"],"NOT_VERIFIED")
        wrong=case_focus(c,10,start,end,"PASS");self.assertEqual(wrong["continuity"],"NOT_VERIFIED")
        neg=case_focus({**c,"kind":"negative"},9,start,end,"PASS");self.assertEqual(neg["continuity"],"NOT_VERIFIED")
        z=evidence(ledger);r=result(z,[good]);g=gate_summary(r,True,[])
        self.assertEqual(g["focus"]["continuity"],"PASS_SCOPED_AFTER_OBSERVED_TRANSITION");self.assertEqual(g["G1"]["status"],"PASS_SCOPED")
        r=result(z,[bad],"FAIL");g=gate_summary(r,True,[])
        self.assertEqual(g["G2"]["status"],"FAIL");self.assertTrue(g["focus"]["failure_with_observations"])
        self.assertEqual(g["focus"]["continuity"],"OBSERVED_TRANSITION_CONTINUITY_NOT_VERIFIED")
        self.assertEqual(focus_report(r,TOLERATED)["continuity"],"NOT_RUN_COMMANDLET")
        # A re-entry, unknown poll, or transition within the case cannot certify continuity.
        ledger.poll_foreground((9,99),True);ledger.poll_foreground(None,True);later=ledger.snapshot()
        self.assertEqual(case_focus(c,9,start,later,"PASS")["continuity"],"NOT_VERIFIED")
        start=ledger.snapshot();ledger.poll_foreground(None,False);ledger.poll_foreground(None,True);later=ledger.snapshot()
        self.assertEqual(case_focus(c,9,start,later,"PASS")["continuity"],"NOT_VERIFIED")
        output("synthetic-continuity",{"no_event":no,"pass_after_loss":good,"failure":bad,"failure_gates":g})
if __name__=="__main__":unittest.main(verbosity=2)
