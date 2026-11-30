"""Targeted integration tests only; A/B accepted tests not repeated."""
import os, sys, tempfile, subprocess, time, unittest, secrets, json
from pathlib import Path
from transport import *
from native_session import config_validate, approval_check, role_args, PROFILE, REQUIRED_SOURCE, DLL, PROJECT, RUNNER_PATHS, canonical_hash
from b2_bridge import full_pair, state_record, MAP
from ownership import Owned
from win_contained import OwnedNative, VisibilityAudit
from peer_fixture import MOVE,snapshot

BASE=Path(os.environ["AUTO_I_ARTIFACTS"]).resolve() if "AUTO_I_ARTIFACTS" in os.environ else None
def case(name,role="host",kind="move",keys=None,seconds=.45,action=MOVE,negative="",capture=False,gait="",target=0):
    return {"id":name,"role":role,"kind":kind,"keys":keys or ["D"],"seconds":seconds,"gait":gait,"target":target,
        "action":action,"negative":negative,"capture":capture}
def cfg():
    return {"version":1,"run_id":"fixture-proof","mode":"mp","map":MAP,"seed":1000,"scenario":"GP010A_Control","port":17785,
        "profile":PROFILE.copy(),"build":{"commit":"a"*40,"id":"b"*64,"files":{**{k:"b"*64 for k in [PROJECT,*REQUIRED_SOURCE,DLL]},"Binaries/Win64/test.target":"b"*64,**{n:"b"*64 for n in ("L_PWGv3_Sandbox.umap","BP_SirrohCharacter.uasset","IMC_Sandbox.uasset","IMC_AST.uasset","AST_GameInstance.uasset","AST_PWGv3.uplugin")}}},
        "engine_files":{k:"b"*64 for k in ("Engine/Binaries/Win64/UnrealEditor.exe","Engine/Binaries/Win64/UnrealEditor-Cmd.exe","Engine/Build/Build.version")},
        "runner_files":{k:"b"*64 for k in RUNNER_PATHS},"protected_paths":["Config"],"ready_timeout_s":30,"session_timeout_s":120,"max_private_bytes":2*1024**3,
        "min_available_bytes":1024**3,"max_processes":8,"preprobes":{k:{"directory":"placeholder","verified_sha256":"a"*64,"result_sha256":"a"*64,"audit_sha256":"a"*64} for k in ("host:1","client:1")},
        "cases":[case("move")]}
class PeerRun:
    def __init__(self,root,mutate=False):
        self.root=root;root.mkdir();(root/"protected").mkdir();(root/"protected/sentinel.txt").write_text("protected")
        self.before=inventory(root,["protected"]);self.procs={};self.prior={};self.wires={};self.start=time.monotonic()
        self.owner=OwnedNative(2*1024**3,8) if os.name=="nt" else Owned()
        self.audit=VisibilityAudit(self.owner) if os.name=="nt" else None
        self.result=None
        if self.audit:self.audit.start()
        self.mutate=mutate
    def launch(self):
        for role in ("host","client"):
            rr=self.root/"roles"/role/"1";rr.mkdir(parents=True);(rr/"auto-control").mkdir();(rr/"bridge").mkdir()
            ident={"run_id":"wire-fixture","role":role,"attempt":1,"nonce":secrets.token_hex(16),
                "pawn_id":role+"-fixture:1","pawn_epoch":1,"ready_epoch":0}
            publish(rr/"fixture-launch.json",{"identity":ident,"commit":"a"*40,"build_id":"b"*64,"mutate":self.mutate})
            args=[sys.executable,str(Path(__file__).with_name("peer_fixture.py")),str(rr)]
            if self.audit:p=self.owner.launch(args,rr,self.audit)
            else:
                p=subprocess.Popen(args,cwd=rr,start_new_session=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
                self.owner.children.append(p)
            self.procs[role]=(p,rr,ident)
        for r in self.procs:
            self.wires[r]=Wire(self.procs[r][1],lambda after=-1,r=r:self.state(r,after),self.guard)
        until=time.monotonic()+5
        while time.monotonic()<until:
            pair={r:self.state(r) for r in self.procs}
            if all(len(x["state"]["peers"])==1 for x in pair.values()):assert_pair(pair);return
        raise RuntimeError("peer readiness timeout")
    def guard(self):
        require(time.monotonic()-self.start<30,"fixture deadline")
        require(inventory(self.root,["protected"])==self.before,"protected fixture mutation")
        if self.audit:self.audit.check()
        for p,_,_ in self.procs.values():
            code=p.poll() if self.audit else self.owner.exited(p)
            require(code is None,"peer exit")
    def state(self,role,after=-1):
        p,rr,ident=self.procs[role];end=time.monotonic()+3
        while time.monotonic()<end:
            self.guard()
            s=snapshot(rr/"bridge/state.json");full=snapshot(rr/"bridge/input-ready.json")
            if s is None or full is None:time.sleep(.02);continue
            c={"run_id":"wire-fixture","map":MAP,"seed":1000,"scenario":"GP010A_Control","build":{"commit":"a"*40,"id":"b"*64}}
            prev=self.prior.get(role)
            s=state_record(s,c,role,p.pid,ident["nonce"],prev)
            if s and s["seq"]>max(after,prev["seq"] if prev else -1):
                writer={"connection_id":s["player_id"],"pawn_epoch":1,"ready_epoch":0}
                full_pair(full,s,c,role,p.pid,rr,ident["nonce"],(1000,"GP010A_Control"),0,[rr/"Saved/SaveGames"],writer)
                self.prior[role]=s;return s
            time.sleep(.02)
        raise RuntimeError("fixture fresh state timeout")
    def close(self):
        for _,rr,_ in self.procs.values():
            if not (rr/"stop.request").exists():publish(rr/"stop.request",{"fixture":True})
        if self.audit:
            result=self.owner.stop(audit=self.audit)
        else:result=self.owner.stop()
        result.update(scope="WIRE_FIXTURE_ONLY",UE_AST="NOT_RUN",protected_match=inventory(self.root,["protected"])==self.before)
        publish(self.root/"cleanup.json",result);publish(self.root/"index.json",index(self.root));verify_index(self.root)
        self.result=result;return result
class IntegrationTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.base=BASE or Path(self.tmp.name);self.base.mkdir(parents=True,exist_ok=True)
    def tearDown(self):self.tmp.cleanup()
    def test_wire_pair_chord_negative_capture(self):
        r=PeerRun(self.base/"roundtrip")
        try:
            r.launch();sc=Scenario(r.wires,r.state,r.guard,r.root,"WIRE_FIXTURE_ONLY")
            cases=[case("host-run",seconds=1.35,gait="Run",target=375,kind="gait",capture=True),
                   case("client-sprint",role="client",keys=["A","LeftShift"],seconds=.7,gait="Sprint",target=585,kind="gait"),
                   case("lease",kind="lease"),case("impossible",kind="impossible")]
            cases.extend(case("negative-"+n,kind="negative",negative=n) for n in sorted(NEGATIVES))
            for c in cases:
                z=sc.run(c)
                print(c["id"],z["raw_status"],z["negative_gate"],z["visual_status"],flush=True)
                self.assertEqual(z["negative_gate"] if c["kind"]=="impossible" else z["raw_status"],"PASS",z["conditions"])
                if c["capture"]:self.assertEqual(z["visual_status"],"PASS_SCOPED",z["captures"])
            self.assertGreater(r.wires["host"].t,r.wires["host"].q)
        finally:cleanup=r.close()
        self.assertEqual(cleanup["owned_remaining"],[]);self.assertEqual(cleanup["cleanup_errors"],[])
        self.assertTrue(cleanup["protected_match"])
        if r.audit:self.assertFalse(cleanup["visibility_audit"]["fault"])
    def test_protected_mutation_cleanup(self):
        r=PeerRun(self.base/"mutation",mutate=True)
        sentinel=subprocess.Popen([sys.executable,"-c","import time;time.sleep(60)"],**({"creationflags":subprocess.CREATE_NO_WINDOW} if os.name=="nt" else {}))
        try:
            with self.assertRaisesRegex(RuntimeError,"protected fixture mutation"):r.launch()
        finally:
            cleanup=r.close()
            try:self.assertIsNone(sentinel.poll(),"foreign sentinel was killed")
            finally:sentinel.terminate();sentinel.wait(timeout=5)
        self.assertFalse(cleanup["protected_match"]);self.assertEqual(cleanup["owned_remaining"],[])
    def test_proof_default_denied_and_exact_argv(self):
        c=cfg();config_validate(c)
        root=self.base/"proof"/"run"/"GP-010-B";root.parent.mkdir(parents=True)
        project=self.base/"AST_V1_18";engine=self.base/"UE"
        with self.assertRaises(Exception):approval_check(c,project,engine,root,root.parent/"missing.json","a"*64)
        with self.assertRaises(RuntimeError):config_validate({**c,"profile":{**PROFILE,"display":"physical"}})
        with self.assertRaises(RuntimeError):config_validate({**c,"preprobes":{}})
        config_validate({**c,"preprobes":{}},"preprobe")
        # Synthetic review only, no call into native launch/preprobe.
        review={"version":1,"status":"APPROVED","stage":"game","run_id":c["run_id"],"commit":c["build"]["commit"],
                "build_id":c["build"]["id"],"project":str(project),"engine":str(engine),"config_sha256":canonical_hash(c),
                "reviewer":"fixture-only","slot_authorized":True,"no_desktop":True,"artifacts":{}}
        for kind in ("early_gate_review","offscreen_launch_review","slot_and_resource_review","protected_baseline"):
            f=root.parent/(kind+".json")
            data={"saves":{},"writers":{},"metadata":{}} if kind=="protected_baseline" else {
                "status":"REVIEWED","stage":"game","run_id":c["run_id"],"build_id":c["build"]["id"],
                "config_sha256":canonical_hash(c),"findings":"Synthetic test review only, never actual native authorization."}
            publish(f,data);review["artifacts"][kind]={"path":f.name,"sha256":digest(f)}
        proof=root.parent/"approval.json";publish(proof,review)
        approval_check(c,project,engine,root,proof,digest(proof))
        with self.assertRaises(RuntimeError):approval_check({**c,"seed":1001},project,engine,root,proof,digest(proof))
        (root.parent/"early_gate_review.json").write_text("tamper")
        with self.assertRaises(RuntimeError):approval_check(c,project,engine,root,proof,digest(proof))
        a=role_args(c,project,engine,root,"host","c"*32)
        self.assertIn("-RenderOffScreen",a);self.assertIn("-PWGv3AutoNative",a)
        self.assertNotIn("-nullrhi",a);self.assertNotIn("-PWGv3Persistence",a);self.assertNotIn("-csvGpuStats",a)
        p=subprocess.run([sys.executable,str(Path(__file__).with_name("native_session.py")),"--config","missing",
            "--project","missing","--engine","missing","--approval","missing","--approval-sha256","a"*64],
            capture_output=True,text=True,timeout=10)
        self.assertEqual(p.returncode,1);self.assertEqual(json.loads(p.stdout)["status"],"BLOCKED")
    @unittest.skipUnless(os.name=="nt","Windows independent watchdog ABI")
    def test_independent_watchdog(self):
        r=self.base/"watchdog";r.mkdir()
        owner=OwnedNative(1024**3,4);audit=VisibilityAudit(owner,time.monotonic()+1.0);audit.start()
        try:
            p=owner.launch([sys.executable,"-c","import time;time.sleep(30)"],r,audit)
            # Deliberately do not poll guard: watchdog must terminate independently.
            time.sleep(1.5)
            self.assertIsNotNone(p.poll());self.assertIn("watchdog timeout",audit.fault)
        finally:z=owner.stop(audit=audit)
        self.assertEqual(z["owned_remaining"],[]);self.assertEqual(z["cleanup_errors"],[])
        publish(r/"result.json",z)
    @unittest.skipUnless(os.name=="nt","Windows suspended containment ABI")
    def test_suspended_containment(self):
        r=self.base/"suspended";r.mkdir();marker=r/"marker"
        owner=OwnedNative(1024**3,4);audit=VisibilityAudit(owner);audit.start()
        try:
            p=owner.launch([sys.executable,"-c","from pathlib import Path; import sys,time; Path(sys.argv[1]).write_text('started');time.sleep(30)",str(marker)],r,audit)
            until=time.monotonic()+3
            while not marker.exists() and time.monotonic()<until:time.sleep(.025)
            self.assertTrue(marker.exists());self.assertTrue(owner.member(p._handle));self.assertGreater(owner.sample(p)["creation_filetime"],0)
        finally:z=owner.stop(audit=audit)
        self.assertEqual(z["owned_remaining"],[]);self.assertEqual(z["cleanup_errors"],[]);self.assertTrue(z["visibility_audit"]["thread_stopped"])
        publish(r/"result.json",z)
if __name__=="__main__":unittest.main(verbosity=2)
