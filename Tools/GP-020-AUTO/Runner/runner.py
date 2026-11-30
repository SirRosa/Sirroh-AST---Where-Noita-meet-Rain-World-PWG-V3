"""Finite fixture-only controller. Run without manual input or desktop ownership."""
import argparse, os, re, secrets, sys, time
from pathlib import Path
from protocol import *
from ownership import Owned

BEHAVIORS={"normal","delay","exit","never","stale","wrong_nonce","descendant","mutate"}
def validate(plan):
    require(set(plan)=={"schema_version","run_id","mode","sp_reason","profile","commit","ready_timeout_s","session_timeout_s","behaviors","cases"},"plan schema")
    require(type(plan["schema_version"]) is int and plan["schema_version"]==1 and plan["profile"]=={"input_backend":"fixture","display":"headless_logic","evidence":"none","persistence":"disabled"},"unsupported profile; native/physical denied")
    token(plan["run_id"]); require(re.fullmatch("[a-f0-9]{40}",plan["commit"]),"commit")
    roles=("host","client") if plan["mode"]=="mp" else ("standalone",)
    require(plan["mode"] in ("mp","sp") and (plan["mode"]=="mp" or bool(plan["sp_reason"])),"SP justification required")
    require(set(plan["behaviors"])==set(roles) and set(plan["behaviors"].values())<=BEHAVIORS,"role behavior")
    require(all(type(plan[k]) in (int,float) for k in ("ready_timeout_s","session_timeout_s")) and 0<plan["ready_timeout_s"]<=10 and plan["ready_timeout_s"]<plan["session_timeout_s"]<=60,"bounded timeout")
    require(isinstance(plan["cases"],list) and 1<=len(plan["cases"])<=16,"bounded cases")
    names=set()
    for c in plan["cases"]:
        require(set(c)=={"id","role","action","expected","expected_negative","fault"},"case schema")
        token(c["id"]);require(c["id"] not in names,"duplicate case");names.add(c["id"])
        require(c["role"] in roles and c["action"] in ("left","right"),"case role/action")
        require(type(c["expected_negative"]) is bool and c["fault"] in ("none","stale_epoch","replay","expired","cancel","lease"),"case flags")
        require(isinstance(c["expected"],list) and 1<=len(c["expected"])<=8,"oracle bounds")
        for rule in c["expected"]:
            require(rule.get("at") in ("before","during","after") and rule.get("path")==["state","position"] and rule.get("op") in ("eq","range","delta_range"),"oracle rule")
            evaluate([rule],{k:{"state":{"position":0}} for k in ("before","during","after")})
    return roles

class Runner:
    def __init__(self,plan,base):
        self.roles=validate(plan); self.plan=plan
        base=clean_path(base); require(base.is_dir(),"existing disposable output parent required")
        self.root=child(base/token(plan["run_id"]),base); self.root.mkdir()
        self.start=time.monotonic(); self.cpu_start=time.process_time(); self.deadline=self.start+plan["session_timeout_s"]
        self.processes={};self.prior={};self.slots={};self.events=0
        self.result={"scope":"OS_PROCESS_FIXTURE_ONLY","UE_AST":"NOT_RUN","native_profile":"BLOCKED","plan":plan,"cases":[],"status":"FAIL","roles":{},"started_utc":utc()}
        self.owned=None; self.last_heartbeat=0; self.heartbeat_seq=0
    def event(self,kind,**fields):
        self.events+=1;publish(self.root/("event-%06d.json"%self.events),{"kind":kind,"utc":utc(),"elapsed_s":time.monotonic()-self.start,**fields})
    def heartbeat(self):
        now=time.monotonic()
        if now-self.last_heartbeat>=.2:
            self.heartbeat_seq+=1
            publish(self.root/("heartbeat-%06d.json"%self.heartbeat_seq),{"unix_ms":unix_ms(),"run_id":self.plan["run_id"]})
            self.last_heartbeat=now
    def guard(self):
        self.heartbeat()
        require(time.monotonic()<self.deadline,"session timeout")
        require(not (self.root/"cancel.request").exists(),"cancelled")
        for r,(p,_,_) in self.processes.items():
            code=self.owned.exited(p)
            require(code is None,"process exited: %s code=%s"%(r,code))
    def wait(self,func,timeout):
        until=min(self.deadline,time.monotonic()+timeout)
        while time.monotonic()<until:
            self.guard()
            v=func()
            if v is not None:return v
            time.sleep(.025)
        raise RuntimeError("watchdog timeout")
    def state(self,r,after_tick=-1):
        p,root,ident=self.processes[r]
        def attempt():
            paths=sorted((root/"auto-control").glob("state-*.json"))
            if not paths:return None
            s=read(paths[-1]); require(paths[-1].name=="state-%06d.json"%s["seq"],"state filename sequence mismatch"); prev=self.prior.get(r)
            # Identity and freshness checked even for same sequence.
            state_validate(s,ident,root,None)
            if prev and s["seq"]==prev["seq"]:
                require(s==prev,"changed same sequence");return None
            state_validate(s,ident,root,prev)
            self.prior[r]=s
            return s if s["tick"]>after_tick else None
        return self.wait(attempt,self.plan["ready_timeout_s"])
    def send(self,r,s,op,action,fault="none",lease=700):
        p,root,ident=self.processes[r]; slot=self.slots[r]+1;self.slots[r]=slot
        c={**ident,"command_seq":slot,"expected_phase":s["phase"],"pawn_id":s["pawn_id"],
           "pawn_epoch":s["pawn_epoch"],"ready_epoch":s["ready_epoch"],"issued_unix_ms":unix_ms(),
           "ttl_ms":1000,"lease_ms":lease,"action":action,"op":op}
        if fault=="stale_epoch":c["pawn_epoch"]-=1
        if fault=="replay":c["command_seq"]-=1
        if fault=="expired":c["issued_unix_ms"]-=5000
        ctrl=root/"auto-control"; started=time.monotonic()
        publish(ctrl/("command-%06d.json"%slot),c)
        path=ctrl/("ack-%06d.json"%slot)
        a=self.wait(lambda:read(path) if path.exists() else None,2)
        ack_validate(a,c,ident,s,slot)
        self.event("ack",role=r,slot=slot,accepted=a["accepted"],latency_s=time.monotonic()-started)
        return a
    def case(self,c):
        r=c["role"];before=self.state(r);fault=c["fault"]
        if fault=="replay":
            a=self.send(r,before,"cancel",c["action"])
            require(a["accepted"],"replay setup")
            before=self.state(r,after_tick=a["observed_tick"])
        a=self.send(r,before,"hold",c["action"],fault,lease=250 if fault=="lease" else 700)
        rejected=fault in ("stale_epoch","replay","expired")
        require(a["accepted"] is not rejected,"unexpected command verdict")
        during=self.state(r,after_tick=a["observed_tick"]+1)
        if fault=="lease":
            after=self.state(r,after_tick=a["observed_tick"]+8)
        else:
            release=self.send(r,during,"cancel",c["action"])
            require(release["accepted"],"release denied")
            after=self.state(r,after_tick=release["observed_tick"]+1)
        require(after["state"]["held"] is None,"owned lease not released")
        if rejected:require(before["state"]["position"]==after["state"]["position"],"rejected command moved fixture")
        states={"before":before,"during":during,"after":after}
        oracle=evaluate(c["expected"],states)
        raw="PASS" if oracle["oracle"]=="MATCH" else "FAIL"
        outcome={"id":c["id"],"raw_status":raw,"expected_negative":c["expected_negative"],
                 "negative_gate":("PASS" if raw=="FAIL" else "FAIL") if c["expected_negative"] else "NOT_RUN",
                 "oracle":oracle,"states":states,"ack":a}
        publish(self.root/("case-"+c["id"]+".json"),outcome)
        self.result["cases"].append({"id":c["id"],"raw_status":raw,"negative_gate":outcome["negative_gate"]})
        require((raw=="FAIL") if c["expected_negative"] else raw=="PASS","oracle mismatch: "+c["id"])
    def run(self):
        root=self.root;protected=root/"protected"
        try:
            protected.mkdir();(protected/"sentinel.txt").write_text("protected fixture",encoding="utf-8")
            prior=inventory(root,["protected"]);publish(root/"protected-before.json",prior)
            # Exact source files of fixture and unchanged shared validators.
            src=Path(__file__).parent
            shared=src.parents[1]/"GP-010-B"
            paths=[src/n for n in ("runner.py","fixture.py","protocol.py","ownership.py")]+[shared/n for n in ("core.py","b2_bridge.py","win.py")]
            hashes={p.name:digest(p) for p in paths}
            build_id=hashlib.sha256(json.dumps(hashes,sort_keys=True).encode()).hexdigest()
            require(not os.environ.get("GITHUB_SHA") or os.environ["GITHUB_SHA"]==self.plan["commit"],"CI source commit mismatch")
            publish(root/"preflight.json",{"scope":"fixture","source_commit":self.plan["commit"],"commit_provenance":"CI checkout verified by workflow" if os.environ.get("GITHUB_SHA") else "declared ref; verify checkout independently","source_hashes":hashes,"build_id":build_id,
                "roles":self.roles,"max_roles":2,"resource_policy":"fixed role count + bounded wall time; no native memory budget claimed",
                "protected_before":prior,"native_early_gate":"NOT_RUN","D2":"NOT_RUN"})
            self.owned=Owned()
            self.heartbeat()
            for r in self.roles:
                rr=child(root/"roles"/r/"1",root);rr.mkdir(parents=True)
                (rr/"auto-control").mkdir()
                ident={"schema_version":1,"run_id":self.plan["run_id"],"attempt":1,"role":r,
                    "nonce":secrets.token_hex(16),"creation_id":secrets.token_hex(16),"commit":self.plan["commit"],
                    "build_id":build_id,"map":"fixture-only","seed":1,"scenario":"fixture"}
                publish(rr/"launch.json",{"identity":ident,"behavior":self.plan["behaviors"][r]})
                started=time.monotonic();p=self.owned.launch(rr);ident["pid"]=p.pid
                self.processes[r]=(p,rr,ident);self.slots[r]=0
                self.result["roles"][r]={"pid":p.pid,"launch_mono":started,"creation_id":ident["creation_id"]}
                # Exit-before-ready is evidence too; do not mask actual exit code
                # by requiring OS creation metrics from a process that already exited.
                sample=self.owned.sample(p)
                identity={k:sample[k] for k in ("creation_filetime","creation_boot_ticks") if k in sample}
                self.result["roles"][r]["os_creation_identity"]=identity or None
                publish(rr/"manifest.json",{**ident,"role_root":str(rr),"os_creation_identity":identity or None,
                    "expected_saved":str(rr/"Saved"),"expected_log":str(rr/"role.log"),"scope":"fixture"})
            for r in self.roles:
                a=self.state(r);b=self.state(r,after_tick=a["tick"])
                self.result["roles"][r]["startup_s"]=time.monotonic()-self.result["roles"][r]["launch_mono"]
                sample=self.owned.sample(self.processes[r][0]); identity={k:sample[k] for k in ("creation_filetime","creation_boot_ticks") if k in sample}
                require(bool(identity),"OS process creation identity unavailable")
                prior_identity=self.result["roles"][r]["os_creation_identity"]
                require(prior_identity is None or prior_identity==identity,"OS process identity changed")
                self.result["roles"][r]["os_creation_identity"]=identity
                publish(self.processes[r][1]/"ready-observed.json",{"os_creation_identity":identity,"state":b})
                self.event("fixture_ready",role=r,seq=b["seq"])
            for c in self.plan["cases"]:
                self.guard()
                for r in self.roles:self.state(r)
                require(inventory(root,["protected"])==prior,"protected fixture changed")
                self.case(c)
                for r,(p,_,_) in self.processes.items():self.event("resource",role=r,**self.owned.sample(p))
            # Stop normal runs via private fixture request, not desktop or OS input.
            for p,rr,ident in self.processes.values():
                publish(rr/"auto-control/stop.request",{"run_id":ident["run_id"],"nonce":ident["nonce"]})
            until=min(self.deadline,time.monotonic()+3)
            codes=[]
            while time.monotonic()<until:
                self.heartbeat()
                codes=[self.owned.exited(p) for p,_,_ in self.processes.values()]
                if all(c is not None for c in codes):break
                time.sleep(.025)
            require(len(codes)==len(self.roles) and all(c==0 for c in codes),"graceful shutdown failed: "+str(codes))
            self.result["graceful_shutdown"]=True
            self.result["status"]="PASS"
        except (Exception,KeyboardInterrupt) as e:
            self.result["error"]=str(e) or type(e).__name__
        finally:
            t=time.monotonic()
            if self.owned:
                try:self.result.update(self.owned.stop())
                except Exception as e:self.result.update(cleanup_errors=[str(e)],owned_remaining=["unknown"])
            else:self.result.update(owned_remaining=[],cleanup_errors=[],exit_codes={})
            self.result["stop_s"]=time.monotonic()-t
            try:
                after=inventory(root,["protected"]);publish(root/"protected-after.json",after)
                self.result["protected_match"]=after==read(root/"protected-before.json")
            except Exception as e:self.result.update(protected_match=False,integrity_error=str(e))
            if self.result["owned_remaining"] or self.result["cleanup_errors"] or not self.result["protected_match"]:
                self.result["status"]="FAIL"
            self.result.update(finished_utc=utc(),wall_s=time.monotonic()-self.start,controller_cpu_s=time.process_time()-self.cpu_start,manual_intervention_wait_s=0)
            publish(root/"result.json",self.result)
            publish(root/"index.json",index(root));verify_index(root)
        return self.result

def main():
    p=argparse.ArgumentParser();p.add_argument("plan",type=Path);p.add_argument("output_parent",type=Path)
    a=p.parse_args()
    result=Runner(read(a.plan),a.output_parent).run()
    print(json.dumps(result,sort_keys=True),flush=True)
    return 0 if result["status"]=="PASS" else 1
if __name__=="__main__":sys.exit(main())
