import json, os, subprocess, sys, tempfile, time, unittest, threading
from pathlib import Path
from protocol import *
from runner import Runner,validate

HERE=Path(__file__).parent
ART=Path(os.environ["AUTO_ARTIFACTS"]).resolve() if "AUTO_ARTIFACTS" in os.environ else None
def rule(delta_min=1,delta_max=100):
    return [{"at":"after","from":"before","path":["state","position"],"op":"delta_range","min":delta_min,"max":delta_max}]
def case(name,role="host",action="right",expected=None,negative=False,fault="none"):
    return {"id":name,"role":role,"action":action,"expected":expected or rule(),"expected_negative":negative,"fault":fault}
def plan(name,behaviors=None,cases=None,mode="mp"):
    return {"schema_version":1,"run_id":name,"mode":mode,"sp_reason":"standalone fixture lifecycle test" if mode=="sp" else "",
            "profile":{"input_backend":"fixture","display":"headless_logic","evidence":"none","persistence":"disabled"},
            "commit":os.environ.get("GITHUB_SHA","a"*40),"ready_timeout_s":3,"session_timeout_s":20,
            "behaviors":behaviors or ({"host":"normal","client":"normal"} if mode=="mp" else {"standalone":"normal"}),
            "cases":cases or [case("move",role="host" if mode=="mp" else "standalone")]}
class Tests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.base=ART or Path(self.tmp.name)
        self.base.mkdir(parents=True,exist_ok=True)
    def tearDown(self):self.tmp.cleanup()
    def run_plan(self,p,expected="PASS"):
        runner=Runner(p,self.base);r=runner.run()
        print(p["run_id"],r["status"],r.get("error"),r["exit_codes"],flush=True)
        self.assertEqual(r["status"],expected,r)
        self.assertEqual(r["owned_remaining"],[],r)
        self.assertEqual(r["cleanup_errors"],[],r)
        self.assertTrue(verify_index(runner.root))
        return runner,r
    def test_mp_group_and_negative(self):
        p=plan("mp-group",{"host":"delay","client":"normal"},[
            case("host-move"),case("client-move","client","left",rule(-100,-1)),
            case("stale-epoch",expected=rule(0,0),fault="stale_epoch"),
            case("replay",expected=rule(0,0),fault="replay"),
            case("expired",expected=rule(0,0),fault="expired"),
            case("cancel",fault="cancel"),case("lease",fault="lease"),
            case("intentional-negative",expected=rule(1000,2000),negative=True)])
        runner,r=self.run_plan(p)
        self.assertEqual(len(r["roles"]),2);self.assertEqual(len(r["cases"]),8)
        self.assertTrue(r["graceful_shutdown"]);self.assertEqual(set(r["exit_codes"].values()),{0})
        resources=[read(x) for x in runner.root.glob("event-*.json") if read(x)["kind"]=="resource"]
        self.assertTrue(any(x.get("rss_bytes",0) for x in resources))
        self.assertGreaterEqual(r["roles"]["host"]["startup_s"],.35)
        self.assertEqual(r["cases"][-1]["raw_status"],"FAIL")
        self.assertEqual(r["cases"][-1]["negative_gate"],"PASS")
        negative=read(runner.root/"case-intentional-negative.json")
        self.assertEqual(negative["oracle"]["oracle"],"MISMATCH")
        print("expected-negative:",negative["raw_status"],negative["negative_gate"],negative["oracle"]["conditions"],flush=True)
        print("resource-sample:",resources[0],flush=True)
        self.assertTrue(all(x["os_creation_identity"] for x in r["roles"].values()))
        self.assertTrue(r["protected_match"])
    def test_real_exit(self):
        _,r=self.run_plan(plan("real-exit",{"host":"exit","client":"normal"}), "FAIL")
        self.assertIn("code=17",r["error"]);self.assertIn(17,r["exit_codes"].values())
    def test_timeout_and_stale(self):
        for behavior in ("never","stale","wrong_nonce"):
            _,r=self.run_plan(plan("ready-"+behavior,{"host":behavior,"client":"normal"}),"FAIL")
            self.assertRegex(r["error"],"timeout|stale|identity")
    def test_descendant_and_nonowned_sentinel(self):
        s=subprocess.Popen([sys.executable,"-c","import time;time.sleep(60)"])
        try:
            root,r=self.run_plan(plan("descendant",{"host":"descendant","client":"normal"}))
            self.assertTrue((root.root/"roles/host/1/descendant.json").is_file())
            self.assertIsNone(s.poll(),"unowned process killed")
            _,failed=self.run_plan(plan("descendant-failure",{"host":"descendant","client":"normal"},[case("impossible",expected=rule(1000,2000))]),"FAIL")
            self.assertIn("oracle mismatch",failed["error"]); self.assertIsNone(s.poll(),"unowned process killed during failure cleanup")
        finally:s.terminate();s.wait(timeout=5)
    def test_lost_heartbeat(self):
        # Actual fixture process, supervisor stops publishing after one heartbeat.
        from ownership import Owned
        run=self.base/"heartbeat-expiry";run.mkdir()
        rr=run/"roles/host/1";rr.mkdir(parents=True);(rr/"auto-control").mkdir()
        ident={"schema_version":1,"run_id":"heartbeat-expiry","attempt":1,"role":"host","nonce":"fixture-nonce","creation_id":"fixture-creation","commit":"a"*40,"build_id":"fixture","map":"fixture-only","seed":1,"scenario":"fixture"}
        publish(rr/"launch.json",{"identity":ident,"behavior":"descendant"})
        publish(run/"heartbeat-000001.json",{"run_id":ident["run_id"],"unix_ms":unix_ms()})
        owner=Owned()
        try:
            proc=owner.launch(rr)
            deadline=time.monotonic()+7
            while owner.exited(proc) is None and time.monotonic()<deadline:time.sleep(.05)
            self.assertEqual(owner.exited(proc),0)
            self.assertIn("fixture_shutdown",(rr/"role.log").read_text())
        finally:
            result=owner.stop()
        self.assertEqual(result["owned_remaining"],[]);self.assertEqual(result["cleanup_errors"],[])
        publish(run/"result.json",{"scope":"fixture-heartbeat-expiry","status":"PASS",**result})
        publish(run/"index.json",index(run));self.assertTrue(verify_index(run))
    def test_cancel(self):
        runner=Runner(plan("cancel-watchdog",{"host":"never","client":"normal"}),self.base)
        t=threading.Timer(.5,lambda:publish(runner.root/"cancel.request",{"cancel":True}))
        t.start()
        try:r=runner.run()
        finally:t.cancel();t.join()
        self.assertEqual(r["status"],"FAIL");self.assertEqual(r["error"],"cancelled")
        self.assertEqual(r["owned_remaining"],[]);self.assertEqual(r["cleanup_errors"],[])
        self.assertTrue(verify_index(runner.root))
    def test_protected_mutation(self):
        _,r=self.run_plan(plan("protected-mutation",{"host":"mutate","client":"normal"}),"FAIL")
        self.assertFalse(r["protected_match"])
    def test_cli_exit_and_tamper(self):
        p=plan("cli-negative",cases=[case("impossible",expected=rule(1000,2000))])
        path=Path(self.tmp.name)/"plan.json";publish(path,p)
        cp=subprocess.run([sys.executable,str(HERE/"runner.py"),str(path),str(self.base)],capture_output=True,text=True,timeout=35)
        print(cp.stdout,cp.stderr,flush=True)
        self.assertEqual(cp.returncode,1)
        root=self.base/p["run_id"];self.assertTrue(verify_index(root))
        self.assertEqual(read(root/"case-impossible.json")["raw_status"],"FAIL")
        self.assertEqual(read(root/"result.json")["owned_remaining"],[])
        import shutil
        copy=Path(self.tmp.name)/"tampered";shutil.copytree(root,copy)
        (copy/"case-impossible.json").write_text("tampered")
        with self.assertRaises(RuntimeError):verify_index(copy)
    def test_schema_and_reuse(self):
        p=plan("standalone",mode="sp")
        r,_=self.run_plan(p)
        with self.assertRaises(FileExistsError):Runner(p,self.base)
        p["sp_reason"]=""
        with self.assertRaises(RuntimeError):validate(p)
        p=plan("invalid");p["profile"]["input_backend"]="native_key"
        with self.assertRaises(RuntimeError):validate(p)
        path=Path(self.tmp.name)/"duplicate.json";path.write_text('{"a":1,"a":2}')
        with self.assertRaises(RuntimeError):read(path)
        path=Path(self.tmp.name)/"immutable.json";publish(path,{"a":1})
        with self.assertRaises(FileExistsError):publish(path,{"a":2})
        self.assertEqual(read(path),{"a":1})
if __name__=="__main__":unittest.main(verbosity=2)
