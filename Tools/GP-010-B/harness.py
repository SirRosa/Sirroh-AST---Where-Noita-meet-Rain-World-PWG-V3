"""GP-010-B supervisor. Windows only for live run; offline analyze/submit are separate.
No arbitrary process attach, no Unreal console calls, no direct mechanism invocation.
"""
import argparse, json, os, re, secrets, shutil, subprocess, sys, time, traceback, threading
from datetime import datetime, timezone
from pathlib import Path
from core import *

def load(p):
    return json.loads(Path(p).read_text(encoding="utf-8-sig"))
def load_status(p):
    # The supervisor status is a replace-in-place publication, not a config.
    # Readers use the same bounded share-delete protocol as native bridge reads.
    if os.name=="nt":
        from win import Windows
        from b2_bridge import retry_read
        v=retry_read(p,Windows().shared_bytes)
        require(v is not None,"supervisor status unavailable")
        return v
    return load(p)
def read_optional(p):
    if not p.exists():return None
    clean_path(p);return load(p)
def unique_json(p,v):
    with p.open("x",encoding="utf-8") as f:json.dump(v,f,indent=2,allow_nan=False)
def timed_rows(p):
    if not p.exists():return []
    clean_path(p)
    # Producers must flush complete lines. Ignore only an in-progress final line.
    b=p.read_bytes()
    return [json.loads(x) for x in b.splitlines(keepends=True) if x.strip() and x.endswith(b"\n")]

class Run:
    def __init__(self,c,project,engine):
        self.c=validate_config(c)
        self.project=clean_path(project);self.engine=clean_path(engine)
        require(not any("backup" in p.lower() for p in (*self.project.parts,*self.engine.parts)),
                "backup path is prohibited")
        self.root=run_root(self.project,c["run_id"]);self.prepare_root()
        self.nonce=secrets.token_hex(16);self.children={};self.attempts={}
        self.status="PREFLIGHT";self.started=time.monotonic();self.deadline=self.started+c["session_timeout_s"]
        self.last_save=0.;self.last_full=0.;self.last_beat=0.;self.before=None;self.job=None
        self.results=[];self.exits=[];self.inputs=[];self.error=None;self.backend=None
        (self.root/"commands").mkdir()
        (self.root/"processed").mkdir()
        unique_json(self.root/"config.json",c)
    def prepare_root(self):
        self.root.mkdir(parents=True,exist_ok=False)
    def read_record(self,path):
        return read_optional(path)
    def read_rows(self,path):
        return timed_rows(path)
    def after_launches(self):
        pass
    def reconnect(self):
        self.stop_role("client");self.launch("client")
    def extra_dispatch(self,op,q,ident):
        raise RuntimeError("unknown command")
    def event(self,kind,**data):
        append(self.root/"events.jsonl",{"run_id":self.c["run_id"],"kind":kind,**data})
    def heartbeat(self,force=False):
        now=time.monotonic()
        if force or now-self.last_beat>=1:
            write_json(self.root/"status.json",{"version":VERSION,"run_id":self.c["run_id"],
                "session_nonce":self.nonce,"supervisor_pid":os.getpid(),"utc":utc(),"status":self.status,
                "roles":{r:{"pid":x["process"].pid,"hwnd":x.get("hwnd"),"nonce":x["nonce"],
                           "attempt":x["attempt"],"root":str(x["root"])} for r,x in self.children.items()}},
                       status_publication=True)
            self.last_beat=time.monotonic()
    def protected(self,full):
        paths=set(KNOWN_WRITERS)|set(self.c["protected_paths"])
        if not full:paths={"Saved/SaveGames"}
        return inventory(self.project,paths,self.backend.shared_digest)
    def verify_build(self):
        c=self.c
        ver=load(self.engine/"Engine/Build/Build.version")
        require((ver["MajorVersion"],ver["MinorVersion"],ver["PatchVersion"],ver["Changelist"])==(5,8,1,56057345),
                "actual engine mismatch")
        project_file=child(self.project/c["project_file"],self.project)
        require(project_file.suffix==".uproject" and project_file.is_file(),"project file")
        exe=child(self.engine/"Engine/Binaries/Win64/UnrealEditor.exe",self.engine)
        require(exe.is_file(),"editor executable absent")
        require(c["project_file"] in c["build"]["files"],"missing project hash")
        require(any(k.endswith(".target") for k in c["build"]["files"]) and
                any(k.endswith(".dll") for k in c["build"]["files"]),"receipt/DLL hash required")
        for rel,h in c["build"]["files"].items():
            f=child(self.project/rel,self.project)
            require(f.is_file() and digest(f)==h,"build hash mismatch: "+rel)
        approval=c["isolation_approval"];p=child(self.project/approval["evidence"],self.project/"Saved/ChatGPT/PWGv3")
        require(p.is_file() and digest(p)==approval["sha256"],"isolation approval evidence hash mismatch")
        validate_isolation_proof(load(p),c)
        self.exe,self.uproject=exe,project_file
    def preflight(self):
        require(os.name=="nt","live launch requires Windows")
        from win import Windows,OwnedJob
        self.backend=Windows()
        require(not self.backend.busy(),"local UE/build slot occupied")
        require(shutil.disk_usage(self.project).free>=10*1024**3,"insufficient free disk")
        self.verify_build()
        # Missing Pillow must block before UE start. No pip installs during a session.
        from PIL import ImageGrab
        for k in self.c["bindings"]:
            if k not in ("MOUSE_LEFT","MOUSE_RIGHT","MOUSE_MIDDLE"):self.backend.vk(k)
        self.before={"saves":self.protected(False),"writers":self.protected(True),"metadata":metadata(self.project)}
        self.last_full=time.monotonic()
        # The saves inventory was read before the longer full scan, so leave
        # last_save due for a fresh fast guard before any actual input.
        write_json(self.root/"before-private.json",self.before)
        self.job=OwnedJob()
        self.event("preflight",status="PASS",proof=self.c["isolation_approval"]["sha256"])
    def guard(self,full=False,allow_exit=False,input_held=False):
        def control():
            require(time.monotonic()<self.deadline,"session timeout")
            require(not (self.root/"stop.flag").exists(),"stop requested")
            if not allow_exit:
                for role,x in self.children.items():
                    require(x["process"].poll() is None,"owned process exited: "+role+" "+str(x["process"].returncode))
        control()
        if self.before and (full or time.monotonic()-self.last_save>=.5):
            t=time.perf_counter();cpu=time.process_time()
            require(self.protected(False)==self.before["saves"],"production saves changed")
            self.last_save=time.monotonic()
            self.event("guard_cost",scope="saves",wall_ms=(time.perf_counter()-t)*1000,cpu_ms=(time.process_time()-cpu)*1000)
        if self.before and (full or time.monotonic()-self.last_full>=15):
            # A full scan can take seconds on the real project. Fail closed
            # before blocking with owned downs; Input.hold finally releases.
            require(not input_held,"full integrity audit due during held input; abort before scan")
            t=time.perf_counter();cpu=time.process_time()
            require(self.protected(True)==self.before["writers"],"production writer changed")
            require(metadata(self.project)==self.before["metadata"],"protected project metadata changed")
            self.last_full=time.monotonic()
            self.event("guard_cost",scope="writers_metadata",wall_ms=(time.perf_counter()-t)*1000,cpu_ms=(time.process_time()-cpu)*1000)
        control()
        self.heartbeat()
    def launch(self,role):
        require(role in ROLES and role not in self.children,"role already active")
        self.guard(full=True)
        if role=="client":
            host=self.children["host"]
            self.backend.loopback(host["process"].pid,self.c["port"])
        attempt=self.attempts.get(role,0)+1;self.attempts[role]=attempt
        root=role_root(self.root,role,attempt)
        root.mkdir(parents=True,exist_ok=False);(root/"bridge").mkdir()
        nonce=secrets.token_hex(16)
        args=argv(self.c,self.exe,self.uproject,root,role,nonce)
        t=time.monotonic()
        with (root/"stdout.log").open("xb") as log:
            p=subprocess.Popen(args,cwd=str(self.exe.parent),stdout=log,stderr=subprocess.STDOUT)
        x={"process":p,"root":root,"nonce":nonce,"attempt":attempt,"hwnd":None,"start":t,"state_seq":-1}
        self.children[role]=x
        self.event("launch",role=role,pid=p.pid,argv=args,nonce=nonce,attempt=attempt)
        self.job.add(p) # failure goes to finally; original Popen handle retained
        def read():return read_optional(root/"bridge"/"input-ready.json")
        def valid(v):
            ready_check(v,self.c,role,p.pid,root,nonce)
            require(v.get("ready_epoch")==0,"initial ready epoch")
        wait_ready(p,read,valid,self.guard,self.c["ready_timeout_s"])
        x["ready"]=read();valid(x["ready"])
        # Fresh per-attempt native log, not an old LoadMap marker.
        logpath=child(x["ready"]["actual_log"],root)
        require(logpath.is_file() and logpath.stat().st_size>0,"missing native runtime log")
        x["hwnd"]=self.backend.target(p.pid)
        require(self.backend.owner(x["hwnd"])==p.pid,"window PID mismatch")
        x["startup_ms"]=(time.monotonic()-t)*1000
        unique_json(root/"ready-observed.json",{"utc":utc(),"pid":p.pid,"hwnd":x["hwnd"],
                    "ready":x["ready"],"startup_to_ready_ms":x["startup_ms"]})
        if role=="host":
            unique_json(root/"loopback.json",self.backend.loopback(p.pid,self.c["port"]))
        self.event("ready",role=role,pid=p.pid,hwnd=x["hwnd"],startup_to_ready_ms=x["startup_ms"])
        self.heartbeat(True)
        return x
    def stop_role(self,role):
        x=self.children[role];p=x["process"];t=time.monotonic()
        try:
            rc=owned_stop(p,lambda:self.backend.close(p))
            self.exits.append({"role":role,"pid":p.pid,"attempt":x["attempt"],"exit":rc,
                               "elapsed_ms":(time.monotonic()-t)*1000})
            self.event("closed",**self.exits[-1])
            lifecycle=lifecycle_metrics(self.read_rows(x["root"]/"bridge"/"lifecycle.jsonl"),role,x["nonce"])
            write_json(x["root"]/"lifecycle-summary.json",lifecycle)
        finally:
            # Keep original process handle tracked if cleanup has not succeeded.
            if p.poll() is not None:self.children.pop(role,None)
    def input_for(self,role):
        x=self.children[role];p=x["process"];h=x["hwnd"]
        self.guard()
        require(self.backend.owner(h)==p.pid,"stale HWND")
        owned={v["hwnd"] for v in self.children.values() if v["process"].poll() is None
               and v["hwnd"] and self.backend.owner(v["hwnd"])==v["process"].pid}
        self.backend.activate(h,owned)
        def record(e):
            e={"role":role,"attempt":x["attempt"],**e}
            e={"utc":utc(),"mono_ns":time.monotonic_ns(),**e}
            self.inputs.append(e);self.event("input_trace",**{"event":e})
        inp=Input(self.backend,p,h,record,lambda:self.guard(input_held=bool(inp.held)))
        return inp
    def sample(self,role,inp,phase,path,capture=True,wait_ready_epoch=None):
        x=self.children[role];p=x["process"]
        deadline=time.monotonic()+(self.c["ready_timeout_s"] if wait_ready_epoch is not None else 3)
        while True:
            inp.focus()
            state=read_optional(x["root"]/"bridge"/"state.json")
            if state is not None and type(state.get("seq")) is int and state["seq"]>x["state_seq"]:
                if wait_ready_epoch is None or (state.get("ready_epoch")==wait_ready_epoch and state.get("phase")=="gameplay"):
                    break
            require(time.monotonic()<deadline,"no fresh state")
            time.sleep(.015)
        state_check(state,self.c,role,p.pid,x["nonce"],x["state_seq"])
        x["state_seq"]=state["seq"]
        start=time.perf_counter()
        if capture:
            self.backend.capture(inp.h,path/(phase+".png"))
        inp.focus()
        unique_json(path/(phase+".json"),{"utc":utc(),"phase":phase,"pid":p.pid,"hwnd":inp.h,
                    "foreground":self.backend.foreground(),"capture_ms":(time.perf_counter()-start)*1000,
                    "observation":state})
        return state
    def wait_input(self,inp,seconds,mid=None):
        require(type(seconds) in (float,int) and 0<=seconds<=60,"bad wait")
        t=time.monotonic()
        while time.monotonic()-t<seconds:
            inp.focus()
            if mid and time.monotonic()-t>=seconds/2:mid();mid=None
            time.sleep(.015)
    def action(self,inp,a,mid=None):
        op=a["op"]
        if op=="wait":self.wait_input(inp,a["seconds"],mid);return
        if op=="mouse_move":
            inp.focus();self.backend.move(inp.h,a["x"],a["y"]);inp.focus()
            self.event("mouse_move",pid=inp.p.pid,hwnd=inp.h,x=a["x"],y=a["y"])
            if mid:mid()
            return
        if op=="click":
            inp.focus();self.backend.move(inp.h,a["x"],a["y"]);inp.focus()
            keys=[a.get("button","MOUSE_LEFT")]
        elif op=="hold":keys=a["keys"]
        else:raise RuntimeError("unsupported gameplay action")
        require(isinstance(keys,list) and keys and all(k in self.c["bindings"] for k in keys),"unverified physical binding")
        require("TILDE" not in keys,"console not permitted as gameplay action")
        inp.hold(keys,a.get("seconds",.15),mid)
    def test(self,command,ident):
        role=command["role"];path=self.root/"tests"/token(ident);path.mkdir(parents=True,exist_ok=False)
        scene=getattr(self,"scene",(self.c["seed"],self.c["scenario"]))
        result={"id":ident,"role":role,"run_id":self.c["run_id"],"scenario":scene[1],
                "map":self.c["map"],"seed":scene[0],"build":self.c["build"],"expected":command["expected"],
                "status":"BLOCKED","started":utc()}
        offset=len(self.inputs);inp=None
        try:
            inp=self.input_for(role)
            x=self.children[role]
            result.update({"pid":inp.p.pid,"hwnd":inp.h,"attempt":x["attempt"],"nonce":x["nonce"]})
            actions=command["actions"];repeat=command.get("repeat",1)
            require(isinstance(actions,list) and 1<=len(actions)<=100 and type(repeat)==int and 1<=repeat<=20,"invalid sequence")
            require(any(a["op"] in ("hold","click") for a in actions),"no physical action")
            first=next(i for i,a in enumerate(actions) if a["op"] in ("hold","click"))
            states={"before":self.sample(role,inp,"before",path)}
            result["before"]="before.png"
            def mid():
                if "during" not in states:
                    states["during"]=self.sample(role,inp,"during",path);result["during"]="during.png"
            for j in range(repeat):
                for i,a in enumerate(actions):
                    self.action(inp,a,mid if j==0 and i==first else None)
            require("during" in states,"no during-action capture; hold longer")
            self.wait_input(inp,command.get("settle_s",.25))
            epoch=None
            if command.get("expect_reset") is True:
                epoch=states["before"]["ready_epoch"]+1
            states["after"]=self.sample(role,inp,"after",path,wait_ready_epoch=epoch);result["after"]="after.png"
            require(all(states[k]["player_id"]==states["before"]["player_id"] for k in states),"player identity changed")
            result["actual_state"]=states
            try:result.update(evaluate(command["expected"],states))
            except (RuntimeError,KeyError,TypeError) as e:
                result["missing_oracle"]=str(e)
            result["input_events"]=self.inputs[offset:]
            result["status"]=verdict(result)
        except BaseException as e:
            result.update({"fault":str(e),"status":"FAIL","input_events":self.inputs[offset:]})
            raise
        finally:
            try:
                if inp:inp.release()
            except Exception as e:
                result.update({"fault":"cleanup: "+str(e),"status":"FAIL"})
                raise
            finally:
                result["ended"]=utc();unique_json(path/"result.json",result);self.results.append(result)
                self.event("test_result",id=ident,status=result["status"])
        return result
    def bridge_request(self,role,ident,operation,condition,settings,timeout=10):
        # Telemetry control only; never reset/teleport/invoke test mechanics here.
        x=self.children[role];folder=x["root"]/"bridge"
        req=folder/"requests";req.mkdir(exist_ok=True)
        token(ident);require(operation in ("measure_start","measure_stop"),"bad telemetry operation")
        p=req/(ident+"-"+operation+".json")
        write_json(p,{"version":VERSION,"nonce":x["nonce"],"interval_id":ident,"op":operation,
                      "run_id":self.c["run_id"],"role":role,"condition":condition,"settings":settings})
        ack=folder/"acks"/p.name;deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            self.guard()
            a=self.read_record(ack)
            if a is not None:
                require(a["nonce"]==x["nonce"] and a["interval_id"]==ident and a["op"]==operation and
                        a["phase"]=="gameplay" and a["status"]=="PASS" and a["condition"]==condition and
                        a["actual_settings"]==settings,"invalid telemetry acknowledgement")
                return a
            time.sleep(.1)
        raise RuntimeError("telemetry acknowledgement timeout")
    def segmented_benchmark_workload(self,inp,driver,command,middle,result):
        """Fixed three groups of four bounded physical slots, with all guards active.
        The 60 s target is wall time, not 60 s of continuous movement.
        Idle uses exactly the same group/slot schedule and checks, without key-downs.
        """
        mode=command.get("workload")
        require(mode in ("segmented_idle_v1","segmented_move_v1") and command["seconds"]==60
                and command.get("keys",[])==[] and self.c["display_profile"]=="benchmark",
                "invalid segmented benchmark profile")
        require(all(k in self.c["bindings"] for k in ("D","A")),"unverified movement bindings")
        moving=mode=="segmented_move_v1"
        t=time.monotonic()
        plan=("D","A","D","A")
        workload={"profile":mode,"target_wall_seconds":60,"group_targets_s":[0,20,40],
                  "slot_hold_requested_s":.75,"slot_settle_s":.15,"slots":[],
                  "continuous_movement":False,"actual_key_down_seconds":0.0}
        result["workload"]=workload
        for group,target in enumerate((0,20,40)):
            require(not inp.held,"keys held before group")
            delay=target-(time.monotonic()-t)
            if delay>0:self.wait_input(inp,delay)
            self.guard()
            if time.monotonic()-self.last_full>6:
                self.guard(full=True)
            inp.focus()
            for slot,key in enumerate(plan):
                require(not inp.held,"keys held before slot")
                require(time.monotonic()-t<80,"segmented workload exceeded action budget")
                self.guard()
                # Run a full audit BEFORE a hold if its remaining margin is small.
                # The ordinary guard in Input remains authoritative and aborts
                # on any audit due during held input, focus loss or integrity change.
                if time.monotonic()-self.last_full>8:self.guard(full=True)
                pre=self.verify_full(driver)
                at=time.monotonic()-t
                offset=len(self.inputs)
                if moving:inp.hold([key],.75)
                else:self.wait_input(inp,.75)
                require(not inp.held,"keys still held after slot")
                self.wait_input(inp,.15)
                post=self.verify_full(driver)
                trace=self.inputs[offset:]
                actual=0.
                if moving:
                    require(len(trace)==2 and all(x.get("kind")=="input" and x.get("code")==key for x in trace)
                            and trace[0].get("down") is True and trace[1].get("down") is False,
                            "segmented slot missing balanced physical input trace")
                    require(trace[0].get("role")==trace[1].get("role")==driver and
                            trace[0]["pid"]==trace[1]["pid"] and trace[0]["hwnd"]==trace[1]["hwnd"]==
                            trace[0]["foreground"]==trace[1]["foreground"],"segmented slot input identity drift")
                    actual=(trace[1]["mono_ns"]-trace[0]["mono_ns"])/1e9
                    require(actual>0,"invalid physical hold duration")
                else:require(not trace,"unexpected input during idle slot")
                p0=pre["state"]["position_cm"];p1=post["state"]["position_cm"]
                dx=p1["x"]-p0["x"]
                entry={"group":group,"slot":slot,"key":key if moving else None,
                       "start_s":at,"end_s":time.monotonic()-t,"key_down_seconds":actual,
                       "before":p0,"after":p1,"dx_cm":dx,"before_seq":pre["seq"],"after_seq":post["seq"]}
                workload["slots"].append(entry);workload["actual_key_down_seconds"]+=actual
                require(abs(p0["y"])<=.01 and abs(p1["y"])<=.01,"benchmark Y drift")
                if moving:require(dx>5 if key=="D" else dx < -5,"movement slot did not move in intended direction")
            # Capture only at a released-key boundary, identical workload in all conditions.
            if group==1 and middle:
                require(not inp.held,"held input before capture");middle()
        delay=60-(time.monotonic()-t)
        if delay>0:self.wait_input(inp,delay)
        require(not inp.held,"held input at end of segmented workload")
        elapsed=time.monotonic()-t
        workload["actual_wall_seconds"]=elapsed
        workload["duty_cycle"]=workload["actual_key_down_seconds"]/elapsed
        workload["target_overrun_seconds"]=max(0.,elapsed-60)
        require(elapsed<=85,"segmented workload exceeded native close reserve")

    def benchmark(self,command,ident):
        """One explicitly labelled capture. Repeat 3x per condition via queue."""
        roles=command["roles"];driver=command["driver"];seconds=command["seconds"]
        require(set(roles)==set(self.children) and len(roles)==len(set(roles)) and driver in roles,"role coverage")
        require(type(seconds) in (int,float) and 1<=seconds<=60,"benchmark duration")
        require(command["condition"] in ("baseline","telemetry","telemetry_capture"),"benchmark condition")
        path=self.root/"benchmarks"/ident;path.mkdir(parents=True,exist_ok=False)
        inp=self.input_for(driver);start_cpu=time.process_time();start_wall=time.perf_counter()
        result={"id":ident,"roles":roles,"driver":driver,"condition":command["condition"],"phase":"gameplay",
                "requested_seconds":seconds,"settings":command["settings"],"status":"BLOCKED","metrics":{}}
        started=[];sampler=None;stop_sampling=threading.Event()
        os_rows={r:[] for r in roles};sample_errors=[]
        action_start_ns=action_end_ns=None
        segmented=command.get("workload") is not None
        def sample_os():
            while not stop_sampling.is_set():
                for role in roles:
                    if stop_sampling.is_set():break
                    x=self.children[role];p=x["process"];t=time.perf_counter();sample_start_ns=time.monotonic_ns()
                    try:
                        require(p.poll() is None,"process exited before sample")
                        row=self.backend.memory(p.pid)
                        require(p.poll() is None,"process exited during sample")
                        row.update({"utc":utc(),"mono_ns":time.monotonic_ns(),"role":role,"pid":p.pid,
                                    "nonce":x["nonce"],"sampling_start_mono_ns":sample_start_ns,
                                    "sampling_wall_ms":(time.perf_counter()-t)*1000})
                        os_rows[role].append(row);append(path/(role+"-os.jsonl"),row)
                    except Exception as e:sample_errors.append({"role":role,"error":str(e)})
                stop_sampling.wait(2)
        try:
            if segmented:
                require(command["workload"] in ("segmented_idle_v1","segmented_move_v1") and seconds==60
                        and command.get("keys",[])==[],"invalid segmented benchmark request")
                require(not inp.held,"held input before measurement");self.guard(full=True)
            for role in roles:
                self.bridge_request(role,ident,"measure_start",command["condition"],command["settings"]);started.append(role)
            # Same OS sampler in all comparison conditions; measured overhead kept separate.
            action_start_ns=time.monotonic_ns();t=time.monotonic()
            sampler=threading.Thread(target=sample_os,daemon=True);sampler.start()
            keys=command.get("keys",[])
            require(isinstance(keys,list) and all(k in self.c["bindings"] and k!="TILDE" for k in keys),"benchmark bindings")
            def middle():
                if command["condition"]=="telemetry_capture":
                    self.sample(driver,inp,"during",path)
            if segmented:
                self.segmented_benchmark_workload(inp,driver,command,middle if command["condition"]=="telemetry_capture" else None,result)
            elif keys:inp.hold(keys,seconds,middle)
            else:self.wait_input(inp,seconds,middle)
            result["actual_action_seconds"]=time.monotonic()-t
            action_end_ns=time.monotonic_ns();stop_sampling.set()
            for role in roles:
                ack=self.bridge_request(role,ident,"measure_stop",command["condition"],command["settings"]);started.remove(role)
                x=self.children[role];p=x["process"];root=x["root"]
                csvpath=child(ack["csv_path"],root)
                require(csvpath.is_file() and digest(csvpath)==ack["csv_sha256"],"CSV missing/hash mismatch")
                series=csv_metrics(csvpath,"gameplay")
                require(series["sha256"]==ack["csv_sha256"] and digest(csvpath)==ack["csv_sha256"],"CSV changed while parsing")
                require(series["gameplay_eligible"],"not gameplay series")
                series["native_ack"]=ack
                records=self.read_rows(root/"bridge"/"metrics.jsonl")
                series["bridge"]=metric_records(records,role,x["nonce"],"gameplay",ident)
                series["startup_to_ready_ms"]=x["startup_ms"]
                window=ack["window"]
                require(window["phase"]=="gameplay" and window["contains_loading"] is False and
                        window["contains_menu"] is False and window["frame_count"]==series["metrics"]["FrameTime"]["n"],
                        "capture phase/count not independently attributable")
                series["window"]=window
                result["metrics"][role]=series
            # This is capture collection status, NOT mechanics PASS or performance threshold.
            result["status"]="PASS"
        except BaseException as e:
            result.update({"status":"FAIL","fault":str(e)})
            raise
        finally:
            stop_sampling.set()
            if sampler:
                sampler.join(timeout=20)
                if sampler.is_alive():
                    result.update({"status":"FAIL","fault":"OS sampler did not stop"})
            try:inp.release()
            except Exception as e:result.update({"status":"FAIL","fault":"release: "+str(e)})
            # Keep raw late rows but only aggregate samples entirely within the action window.
            # Join after native stop, so a slow OS query cannot prolong the CSV unnecessarily.
            result["action_start_mono_ns"]=action_start_ns
            result["action_end_mono_ns"]=action_end_ns
            for role,series in result["metrics"].items():
                raw=os_rows[role][:]
                valid=[v for v in raw if action_start_ns is not None and action_end_ns is not None
                       and action_start_ns<=v["sampling_start_mono_ns"]<=v["mono_ns"]<=action_end_ns]
                series["process_memory"]=os_samples(valid)
                series["os_samples"]=len(valid)
                series["os_samples_excluded"]=len(raw)-len(valid)
                series["sampling_wall_ms"]=sum(v["sampling_wall_ms"] for v in raw)
            result["sampling_errors"]=sample_errors
            result.update({"harness_cpu_ms":(time.process_time()-start_cpu)*1000,
                           "harness_wall_ms":(time.perf_counter()-start_wall)*1000,
                           "incomplete_intervals":started,"ended":utc()})
            unique_json(path/"result.json",result)
            self.event("benchmark_result",id=ident,status=result["status"])
            self.results.append(result)
        require(result["status"]=="PASS","benchmark collection failed")
        return result
    def dispatch(self,p):
        require(p.suffix==".json","bad command filename")
        ident=token(p.stem);q=load(p)
        require(q["version"]==VERSION and q["session_nonce"]==self.nonce and q["run_id"]==self.c["run_id"],
                "stale command")
        done=self.root/"processed"/p.name
        require(not done.exists(),"duplicate command")
        p.rename(done);self.status="BUSY";self.heartbeat(True)
        op=q["op"];self.event("command",id=ident,op=op)
        if op=="test":self.test(q,ident)
        elif op=="benchmark":self.benchmark(q,ident)
        elif op=="reconnect_client":
            require(self.c["mode"]=="mp" and "client" in self.children,"no client")
            self.reconnect()
        elif op=="stop":return False
        else:self.extra_dispatch(op,q,ident)
        self.status="READY";self.heartbeat(True)
        return True
    def execute(self):
        self.heartbeat(True)
        try:
            self.preflight()
            self.status="STARTING";self.heartbeat(True)
            for role in (["standalone"] if self.c["mode"]=="sp" else ["host","client"]):self.launch(role)
            self.after_launches()
            self.status="READY";self.heartbeat(True)
            running=True
            while running:
                if (self.root/"stop.flag").exists():break
                self.guard()
                for p in sorted((self.root/"commands").glob("*.json")):
                    clean_path(p)
                    if not self.dispatch(p):running=False;break
                time.sleep(.1)
            self.status="COMPLETE"
        except BaseException as e:
            self.error=str(e);self.status="FAIL"
            self.event("failure",message=str(e),traceback=traceback.format_exc())
        finally:
            self.event("cleanup_begin")
            failures=[]
            for role in list(reversed(self.children)):
                try:self.stop_role(role)
                except BaseException as e:failures.append(str(e))
            if self.job:
                try:self.job.close()
                except BaseException as e:failures.append(str(e))
            for role,x in self.children.items():
                try:x["process"].wait(timeout=10)
                except BaseException as e:failures.append(str(e))
            remaining={r:x["process"].pid for r,x in self.children.items() if x["process"].poll() is None}
            self.children={r:x for r,x in self.children.items() if x["process"].poll() is None}
            integrity="NOT_RUN"
            if self.before:
                try:
                    after={"saves":self.protected(False),"writers":self.protected(True),"metadata":metadata(self.project)}
                    write_json(self.root/"after-private.json",after)
                    integrity="PASS" if self.before==after else "FAIL"
                except BaseException as e:integrity="BLOCKED";failures.append(str(e))
            if failures or remaining or integrity in ("FAIL","BLOCKED") or any(r["status"]=="FAIL" for r in self.results) or any(x["exit"]!=0 for x in self.exits):self.status="FAIL"
            elif any(r["status"]=="BLOCKED" for r in self.results):self.status="BLOCKED"
            try:self.heartbeat(True)
            except Exception as e:
                failures.append("terminal status publication: "+str(e))
                self.status="FAIL"
                self.event("terminal_status_publication_failure",message=str(e))
            write_json(self.root/"result.json",{"status":self.status,"error":self.error,"cleanup_errors":failures,
                       "owned_remaining":remaining,"exits":self.exits,"integrity":integrity,
                       "gameplay_tests":[{"id":r["id"],"status":r["status"]} for r in self.results],
                       "runtime_result_not_stage_acceptance":True,"ended":utc()})
            write_json(self.root/"index.json",evidence_index(self.root))
        return 0 if self.status=="COMPLETE" and all(r["status"]=="PASS" for r in self.results) else 1

def submit(root,ident,command):
    """No process access, no input, no PID adoption. Requires live supervisor heartbeat."""
    root=clean_path(root);token(ident)
    status=load_status(root/"status.json")
    stamp=datetime.fromisoformat(status["utc"])
    age=(datetime.now(timezone.utc)-stamp).total_seconds()
    require(status["status"]=="READY" and 0<=age<=5,"supervisor not freshly ready; do not adopt stale PID")
    require(not (root/"processed"/(ident+".json")).exists(),"command already processed")
    out=root/"commands"/(ident+".json")
    require(not out.exists(),"command exists")
    write_json(out,{**command,"version":VERSION,"run_id":status["run_id"],"session_nonce":status["session_nonce"]})
def main():
    p=argparse.ArgumentParser(description=__doc__);sub=p.add_subparsers(dest="op",required=True)
    s=sub.add_parser("start");s.add_argument("config");s.add_argument("--project",required=True);s.add_argument("--engine",required=True)
    s=sub.add_parser("submit");s.add_argument("--project",required=True);s.add_argument("--run",required=True);s.add_argument("--id",required=True);s.add_argument("command")
    s=sub.add_parser("stop");s.add_argument("--project",required=True);s.add_argument("--run",required=True)
    s=sub.add_parser("analyze-csv");s.add_argument("csv");s.add_argument("--phase",required=True,choices=["gameplay","menu","loading","mixed"])
    a=p.parse_args()
    if a.op=="start":
        require(os.name=="nt","live start requires Windows")
        from b2_runtime import B2Run
        return B2Run(load(a.config),a.project,a.engine).execute()
    if a.op=="analyze-csv":print(json.dumps(csv_metrics(a.csv,a.phase),indent=2));return 0
    root=run_root(a.project,a.run)
    if a.op=="submit":submit(root,a.id,load(a.command))
    else:
        status=load_status(root/"status.json")
        age=(datetime.now(timezone.utc)-datetime.fromisoformat(status["utc"])).total_seconds()
        require(status["status"] in ("STARTING","READY","BUSY") and 0<=age<=5,"no current supervisor")
        unique_json(root/"stop.flag",{"utc":utc(),"session_nonce":status["session_nonce"]})
    return 0
if __name__=="__main__":sys.exit(main())
