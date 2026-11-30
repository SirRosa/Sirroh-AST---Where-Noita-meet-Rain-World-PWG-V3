"""Guarded native MP pilot. Real UE never launched without separate reviewed proof.
Retains B2 writer/full_pair/peer and Run protected inventory guards.
"""
import argparse, hashlib, json, os, re, secrets, shutil, socket, sys, time, traceback
from pathlib import Path
from transport import *
from core import argv, run_root, role_root, metadata, KNOWN_WRITERS, HEX
from b2_bridge import MAP, SCENARIOS, scoped, full_pair, probe_records, retry_read
from b2_runtime import B2Run, UI, UI_BLOB
from harness import Run
from win_contained import PassiveFiles, OwnedNative, VisibilityAudit
from focus_policy import config_policy, review_policy, preprobe_audit_check, preprobe_audit_record, case_focus, focus_report, audit_ok

DLL="Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll"
SOURCE="Plugins/AST_PWGv3/Source/AST_PWGv3/"
REQUIRED_SOURCE=[UI,SOURCE+"Private/PWGv3SandboxGameMode.cpp",SOURCE+"AST_PWGv3.Build.cs",
    SOURCE+"Private/Instrumentation/PWGv3AutoNative.inl",SOURCE+"Private/Instrumentation/PWGv3AutoProtocol.h"]
PROJECT="AST_V1_18.uproject"
TOOLS=Path(__file__).resolve().parents[2]
RUNNER_PATHS=("GP-020-AUTO/Integration/native_session.py","GP-020-AUTO/Integration/preprobe.py","GP-020-AUTO/Integration/transport.py",
    "GP-020-AUTO/Integration/win_contained.py","GP-020-AUTO/Integration/focus_policy.py","GP-020-AUTO/Runner/protocol.py","GP-020-AUTO/Runner/native_wire.py",
    "GP-010-B/core.py","GP-010-B/b2_bridge.py","GP-010-B/b2_runtime.py","GP-010-B/harness.py","GP-010-B/win.py","GP-010-D/D2/probe_d2.py")
def runner_hashes():return {rel:digest(child(TOOLS/rel,TOOLS)) for rel in RUNNER_PATHS}
PROFILE={"input_backend":"native_key","display":"offscreen_rendered","evidence":"game_viewport","profile":"ephemeral"}
REVIEW_KINDS={"early_gate_review","offscreen_launch_review","slot_and_resource_review","protected_baseline"}
def canonical_hash(obj):
    return hashlib.sha256(json.dumps(obj,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
HOST_RSS_REFERENCE=8942084096
PHYSICAL_MARGIN=1024**3
def host_only(c):return c["mode"]=="host_smoke"
def roles(c):return ("host",) if host_only(c) else ("host","client")
def topology_scope(c):return ({2:"UE_NATIVE_HOST_SMOKE",3:"UE_NATIVE_HOST_INPUT_ONLY",4:"UE_NATIVE_HOST_LEASE_CAPTURE"}[c["version"]]) if host_only(c) else "UE_NATIVE_PILOT"
def config_validate(c,stage="game"):
    require(set(c)-{"focus_policy"}=={"version","run_id","mode","map","seed","scenario","port","profile","build","engine_files",
        "protected_paths","ready_timeout_s","session_timeout_s","max_private_bytes","min_available_bytes","max_processes","runner_files",
        "preprobes","cases"},"native config schema")
    require(type(c["version"]) is int and (c["version"],c["mode"]) in ((1,"mp"),(2,"host_smoke"),(3,"host_smoke"),(4,"host_smoke")) and c["profile"]==PROFILE,"explicit MP v1 or host smoke v2 required")
    token(c["run_id"]);require(c["map"]==MAP and c["scenario"] in SCENARIOS and type(c["seed"]) is int and -(2**31)<=c["seed"]<2**31,"fixture config")
    require(type(c["port"]) is int and 1024<=c["port"]<=65535,"port")
    require(type(c["ready_timeout_s"]) is int and 15<=c["ready_timeout_s"]<=600
        and type(c["session_timeout_s"]) is int and c["ready_timeout_s"]<c["session_timeout_s"]<=1800,"finite time")
    require(all(type(c[k]) is int and 1024**3<=c[k]<=128*1024**3 for k in ("max_private_bytes","min_available_bytes")),"resource budget")
    require(type(c["max_processes"]) is int and 2<=c["max_processes"]<=32,"job process budget")
    b=c["build"];require(set(b)=={"commit","id","files"} and re.fullmatch("[a-f0-9]{40}",b["commit"]) and HEX.fullmatch(b["id"]),"build identity")
    require(b["files"].get(DLL)==b["id"] and all(n in b["files"] for n in [PROJECT,*REQUIRED_SOURCE]) and
        any(n.endswith(".target") for n in b["files"]),"missing candidate source/receipt/DLL")
    require(set(c["engine_files"])=={"Engine/Binaries/Win64/UnrealEditor.exe","Engine/Binaries/Win64/UnrealEditor-Cmd.exe","Engine/Build/Build.version"},"engine identity")
    require(set(c["runner_files"])==set(RUNNER_PATHS),"runner manifest incomplete")
    for group in (b["files"],c["engine_files"],c["runner_files"]):
        require(all(isinstance(k,str) and not Path(k).is_absolute() and ".." not in Path(k).parts and HEX.fullmatch(v) for k,v in group.items()),"hash manifest")
    require(all(any(k.replace("\\","/").endswith(s) for k in b["files"]) for s in ("L_PWGv3_Sandbox.umap","BP_SirrohCharacter.uasset","IMC_Sandbox.uasset","IMC_AST.uasset","AST_GameInstance.uasset","AST_PWGv3.uplugin")),"critical runtime assets/descriptor not pinned")
    require(isinstance(c["protected_paths"],list) and "Config" in c["protected_paths"] and all(isinstance(x,str) for x in c["protected_paths"]),"protected Config required")
    require(set(c["preprobes"])==({r+":1" for r in roles(c)} if stage=="game" else set()),"fresh MP preprobes/stage")
    for v in c["preprobes"].values():
        require(set(v)=={"directory","verified_sha256","result_sha256","audit_sha256"} and all(HEX.fullmatch(v[k]) for k in ("verified_sha256","result_sha256","audit_sha256")),"preprobe manifest")
    config_policy(c);validate_cases(c["cases"])
    if host_only(c):
        require(c["min_available_bytes"]>=4*1024**3,"host physical floor")
        require(11*1024**3<=c["max_private_bytes"]<=16*1024**3,"host Job budget")
        validate_host_cases(c["cases"],input_only=c["version"]==3,targeted=c["version"]==4)
    return c

def paths(project,engine,c):
    project,engine=clean_path(project),clean_path(engine)
    require(project.name=="AST_V1_18" and not any("backup" in p.lower() for p in (*project.parts,*engine.parts)),"project/engine or backup path")
    require(project.is_dir() and engine.is_dir(),"project/engine absent")
    return project,engine,run_root(project,c["run_id"])

def build_check(project,engine,c):
    require(runner_hashes()==c["runner_files"],"runner source hash mismatch")
    ver=read(engine/"Engine/Build/Build.version")
    require(tuple(ver[k] for k in ("MajorVersion","MinorVersion","PatchVersion","Changelist"))==(5,8,1,56057345),"actual engine version")
    for root,group in ((project,c["build"]["files"]),(engine,c["engine_files"])):
        for rel,h in group.items():
            f=child(root/rel,root);require(f.is_file() and digest(f)==h,"candidate hash mismatch: "+rel)
    ui=child(project/UI,project).read_bytes()
    require(hashlib.sha1(("blob %d\0"%len(ui)).encode("ascii")+ui).hexdigest()==UI_BLOB,"DEC-015 source mismatch")

def approval_check(c,project,engine,root,approval,sha,stage="game"):
    # Trusted human/conductor review, not a signature against arbitrary same-user code.
    # No proof generated by this function; stage review may occur without a prior game launch.
    require(HEX.fullmatch(sha),"exact external approval SHA256 required")
    approval=child(approval,root.parent)
    require(not approval.is_relative_to(root) and digest(approval)==sha,"approval hash/location mismatch")
    v=read(approval)
    mode=config_policy(c);review_policy(v,mode,risk=True)
    expected={"version":1,"status":"APPROVED","stage":stage,"run_id":c["run_id"],"commit":c["build"]["commit"],
        "build_id":c["build"]["id"],"project":str(project),"engine":str(engine),"config_sha256":canonical_hash(c)}
    if host_only(c):expected["topology_scope"]=topology_scope(c)
    else:require(v.get("topology_scope","UE_NATIVE_PILOT")=="UE_NATIVE_PILOT","MP approval scope")
    require(all(type(v.get(k)) is type(x) and v[k]==x for k,x in expected.items()),"approval does not bind exact config/build/paths")
    require(isinstance(v.get("reviewer"),str) and v["reviewer"].strip() and v.get("slot_authorized") is True
        and v.get("no_desktop") is True,"reviewer/slot approval absent")
    require(set(v.get("artifacts",{}))==REVIEW_KINDS,"independent review artifacts required")
    out={}
    for k,ref in v["artifacts"].items():
        require(set(ref)=={"path","sha256"} and HEX.fullmatch(ref["sha256"]),"review artifact schema")
        f=child(root.parent/ref["path"],root.parent)
        require(not f.is_relative_to(root) and f.is_file() and digest(f)==ref["sha256"],"review artifact hash: "+k)
        # Metadata inventories can be large; reviewed digest is checked first.
        if k=="protected_baseline":
            require(f.stat().st_size<=64*1024*1024,"protected inventory too large")
            data=json.loads(f.read_text(encoding="utf-8-sig"))
        else:data=read(f)
        if k!="protected_baseline":
            require(data.get("status")=="REVIEWED" and data.get("stage")==stage and data.get("run_id")==c["run_id"]
                and data.get("build_id")==c["build"]["id"] and data.get("config_sha256")==canonical_hash(c)
                and isinstance(data.get("findings"),str) and len(data["findings"].strip())>=40,"review record incomplete: "+k)
        if k!="protected_baseline":
            review_policy(data,mode,risk=k=="offscreen_launch_review")
            require(data.get("topology_scope","UE_NATIVE_PILOT")==topology_scope(c),"review topology scope")
        out[k]=data
    require(set(out["protected_baseline"])=={"saves","writers","metadata"},"protected baseline schema")
    return v,out

def role_args(c,project,engine,root,role,nonce):
    # Reuse B2 base argv, remove CSV option not part of B's reviewed pilot.
    b={**c,"profile":"ephemeral"}
    a=argv(b,engine/"Engine/Binaries/Win64/UnrealEditor.exe",project/PROJECT,root,role,nonce)
    a=[x for x in a if x!="-csvGpuStats"]
    return a+["-RenderOffScreen","-d3d12","-unattended","-nosound","-abslog="+str(root/"UE.log"),
        "-PWGv3AutoNative","-PWGv3D2WriterPilot","-PWGv3Fix001Diagnostic","-PWGv3F2CollisionProbe"]

def available_memory():
    import ctypes as C
    from ctypes import wintypes as W
    class MEM(C.Structure):
        _fields_=[("length",W.DWORD),("load",W.DWORD)]+[(k,C.c_ulonglong) for k in
            ("total","available","page_total","page_available","virtual_total","virtual_available","extended")]
    m=MEM();m.length=C.sizeof(m)
    require(C.WinDLL("kernel32").GlobalMemoryStatusEx(C.byref(m)),"available memory query")
    return m.available

COMMIT_RESERVE=3*1024**3
def system_memory():
    import ctypes as C
    from ctypes import wintypes as W
    class INFO(C.Structure):
        _fields_=[("cb",W.DWORD)]+[(k,C.c_size_t) for k in ("commit_total","commit_limit","commit_peak",
            "physical_total","physical_available","system_cache","kernel_total","kernel_paged","kernel_nonpaged","page_size")]+[
            ("handles",W.DWORD),("processes",W.DWORD),("threads",W.DWORD)]
    m=INFO();m.cb=C.sizeof(m)
    f=C.WinDLL("psapi",use_last_error=True).GetPerformanceInfo
    f.argtypes=[C.POINTER(INFO),W.DWORD];f.restype=W.BOOL
    require(f(C.byref(m),m.cb),"system commit query failed")
    require(m.page_size>0 and m.commit_limit>=m.commit_total,"invalid system commit counters")
    return {"available_bytes":m.physical_available*m.page_size,"commit_limit_bytes":m.commit_limit*m.page_size,
        "committed_bytes":m.commit_total*m.page_size,"commit_headroom_bytes":(m.commit_limit-m.commit_total)*m.page_size}
def memory_ok(c,m):
    return m["available_bytes"]>=c["min_available_bytes"] and m["commit_headroom_bytes"]>=COMMIT_RESERVE
def admission_ok(c,m,already_owned=0):
    require(type(already_owned) is int and 0<=already_owned<=c["max_private_bytes"],"owned commit accounting")
    return memory_ok(c,m) and m["commit_headroom_bytes"]>=COMMIT_RESERVE+c["max_private_bytes"]-already_owned
def resource_reason(c,m):
    failures=[]
    if m["available_bytes"]<c["min_available_bytes"]:failures.append("physical_floor")
    if m["commit_headroom_bytes"]<COMMIT_RESERVE:failures.append("commit_reserve")
    return failures
def resource_guard(c,evidence=None):
    m=system_memory();failures=resource_reason(c,m)
    if failures and evidence is not None and not evidence.exists():
        publish(evidence,{"utc":utc(),"sample":m,"reasons":failures,
            "physical_floor":c["min_available_bytes"],"commit_reserve":COMMIT_RESERVE})
    return not failures
def physical_forecast(c,m,role):
    # Observed P04 host RSS, conservative planning estimate for second role, not a measured client peak.
    require(role in roles(c),"forecast role")
    needed=c["min_available_bytes"]+HOST_RSS_REFERENCE+PHYSICAL_MARGIN
    return {"role":role,"available_bytes":m["available_bytes"],"required_bytes":needed,
        "reference_rss":HOST_RSS_REFERENCE,"margin_bytes":PHYSICAL_MARGIN,"admitted":m["available_bytes"]>=needed}

def admit_resources(c,already_owned=0):
    m=system_memory()
    require(admission_ok(c,m,already_owned),"system commit/physical admission failed: "+str(m))
    return m

class NativeSession(B2Run):
    def __init__(self,c,project,engine,approval,approval_sha):
        # Do not call physical Run/B2 constructor: it requires exclusive desktop,
        # physical proof and creates a queue for manual commands. Keep shared guards.
        self.raw=config_validate(c);self.c={**c,"profile":"ephemeral"}
        self.project,self.engine,self.root=paths(project,engine,c)
        self.approval=approval;self.approval_sha=approval_sha
        self.scene=(c["seed"],c["scenario"]);self.epoch=0
        self.principals={};self.pending_reset=None;self.children={};self.attempts={}
        self.status="PREFLIGHT";self.started_utc=utc();self.started=time.monotonic();self.deadline=self.started+c["session_timeout_s"]
        self.last_save=0.;self.last_full=0.;self.last_beat=0.;self.before=None
        self.nonce=secrets.token_hex(16);self.backend=None;self.owner=None;self.audit=None
        self.wires={};self.results=[];self.focus_cases=[];self.last_sample={};self.reserved=False;self.review=None
        self.last_resource=0.;self.resources=[];self.error=None;self.release_observed=False;self.ready_verified=False
    def proof(self):
        v,r=approval_check(self.raw,self.project,self.engine,self.root,self.approval,self.approval_sha)
        return v
    def heartbeat(self,force=False):
        if self.reserved:super().heartbeat(force)
    def guard(self,full=False,allow_exit=False,input_held=False):
        if self.audit:self.audit.check()
        held=input_held or any(w.held or w.uncertain for w in self.wires.values())
        # B2 existing guards: save hashes, all writer paths, metadata, cancel,
        # time budget, original handles; no full inventory while lease may be held.
        super().guard(full,allow_exit,held)
        if self.audit:self.audit.check()
        now=time.monotonic()
        if self.owner and now-self.last_resource>=.25:
            self.last_resource=now
            m=system_memory();require(memory_ok(self.raw,m),"physical/commit reserve below reviewed budget")
            samples={r:self.owner.sample(x["process"]) for r,x in self.children.items() if x["process"].poll() is None}
            require(sum(s["private_commit_bytes"] for s in samples.values())<=self.raw["max_private_bytes"],"private memory budget")
            self.event("resource",roles=samples,**m,owned_processes=self.owner.active())
    def preflight(self):
        require(os.name=="nt","native launch Windows only")
        _,reviews=approval_check(self.raw,self.project,self.engine,self.root,self.approval,self.approval_sha)
        self.backend=PassiveFiles()
        require(not self.backend.busy(),"UE/build slot occupied")
        require(shutil.disk_usage(self.project).free>=10*1024**3,"disk budget");admit_resources(self.raw)
        from PIL import Image # dependency checked before launch
        build_check(self.project,self.engine,self.raw)
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as port:
            if hasattr(socket,"SO_EXCLUSIVEADDRUSE"):port.setsockopt(socket.SOL_SOCKET,socket.SO_EXCLUSIVEADDRUSE,1)
            port.bind(("127.0.0.1",self.raw["port"]))
        # Reuse exact B2 probe verification incl payload, actual role root, emptiness and hashes.
        for r in roles(self.raw):
            self.check_preprobe(r,1)
            spec=self.c["preprobes"][r+":1"];ev=child(self.project/spec["directory"],self.root.parent)
            a=ev/"visibility-audit.json"
            require(digest(a)==spec["audit_sha256"],"preprobe visibility evidence hash")
            z=read(a)
            v=read(ev/"verified.json")
            preprobe_audit_check(z,v,self.raw,r,spec)
        self.before={"saves":self.protected(False),"writers":self.protected(True),"metadata":metadata(self.project)}
        require(self.before==reviews["protected_baseline"],"approved protected baseline differs")
        self.prepare_root();self.reserved=True
        publish(self.root/"auto-config.json",self.raw);publish(self.root/"before-private.json",self.before)
        self.last_full=time.monotonic()
        self.owner=OwnedNative(self.raw["max_private_bytes"],self.raw["max_processes"])
        self.audit=VisibilityAudit(self.owner,self.deadline,self.root/"stop.flag",
            lambda:resource_guard(self.raw,self.root/"resource-stop.json"),focus_policy=config_policy(self.raw));self.audit.start()
        self.event("native_preflight",approval_sha256=self.approval_sha,build_id=self.c["build"]["id"],profile=PROFILE,focus_policy=config_policy(self.raw))
    def launch(self,role):
        require(role in roles(self.raw) and role not in self.children,"role launch")
        self.guard(full=True)
        if role=="client":
            # Actual host UDP loopback only, verified by B2 backend.
            self.guard()
            endpoints=self.backend.loopback(self.children["host"]["process"].pid,self.c["port"])
            publish(self.children["host"]["root"]/"loopback.json",endpoints)
        else:require(not self.backend.busy(),"UE slot occupied before host")
        self.proof()
        root=self.check_preprobe(role,1);self.attempts[role]=1
        publish(root/"attempt-reservation.json",{"utc":utc(),"role":role,"attempt":1})
        (root/"bridge").mkdir();self.backend.private_acl(root/"d2-private");self.backend.private_acl(root/"auto-control")
        nonce=secrets.token_hex(16)
        # Native role proof derived ONLY after external review and independently verified real preprobe.
        proof={"version":1,"status":"PILOT_APPROVED","run_id":self.c["run_id"],"role":role,"nonce":nonce,"attempt":1,
            "commit":self.c["build"]["commit"],"build_id":self.c["build"]["id"],"map":MAP,**PROFILE,
            "role_root":root.as_posix(),"writer_preprobe_reviewed":True,"isolated_launch_reviewed":True,"background_launch_reviewed":True}
        publish(root/"auto-control/proof.json",proof)
        publish(root/"approval-reference.json",{"approval_sha256":self.approval_sha,"config_sha256":canonical_hash(self.raw),
            "preprobe":self.c["preprobes"][role+":1"],"focus_policy":config_policy(self.raw)})
        args=role_args(self.raw,self.project,self.engine,root,role,nonce);publish(root/"launch.json",args)
        self.guard(full=True);build_check(self.project,self.engine,self.raw);self.guard()
        used=sum(self.owner.sample(x["process"])["private_commit_bytes"] for x in self.children.values() if x["process"].poll() is None)
        m=admit_resources(self.raw,used)
        forecast=physical_forecast(self.raw,m,role)
        self.event("role_resource_admission",role=role,already_owned=used,**m,physical_forecast=forecast)
        require(forecast["admitted"],"physical admission forecast: "+str(forecast));t=time.monotonic()
        p=self.owner.launch(args,self.project,self.audit)
        self.children[role]={"process":p,"root":root,"nonce":nonce,"attempt":1,"hwnd":None,"start":t,
            "broker_seq":0,"last_state":None,"state_seq":-1,"writer":None,"paths":None,"full":None}
        self.event("native_launch",role=role,pid=p.pid,creation=self.owner.sample(p),argv=args,
            role_proof_sha256=digest(root/"auto-control/proof.json"))
        # Host can reach its C-scoped state before the client; no full input until pair.
        s=self.wait_state(role,scoped,self.c["ready_timeout_s"])
        if host_only(self.raw):
            assert_host(s)
            self.event("host_topology",peers=len(s["state"]["peers"]),player_id=s["player_id"],authority=s["state"]["authority"])
    def current(self,role,after=-1,timeout=3):
        after=max(after,self.last_sample.get(role,-1))
        s=self.wait_state(role,scoped,timeout=min(3,timeout),after=after)
        s=self.verify_full(role,s);require(s["seq"]>after,"fresh paired state required")
        a=auto_state(s)
        settings=s["state"]["render_profile"]["settings"]
        require(settings["rhi"].lower()=="d3d12" and settings["resolution"]=="1280x720","actual RHI/viewport mismatch")
        require(s["state"]["fix001"]["pawn_local"] is True and s["state"]["persistence_enabled"] is False,"local pawn/persistence")
        if host_only(self.raw):assert_host(s)
        self.last_sample[role]=s["seq"]
        return s
    def stable(self):
        start=time.monotonic();counts={r:0 for r in roles(self.raw)};first={}
        while time.monotonic()-start<12 or min(counts.values())<6:
            pair={r:self.current(r) for r in counts}
            if host_only(self.raw):assert_host(pair["host"])
            else:assert_pair(pair)
            for r in counts:
                if r not in first:first[r]=auto_state(pair[r])["draw_count"]
                counts[r]+=1
            self.guard()
        require(all(auto_state(pair[r])["draw_count"]>first[r] for r in counts),"no advancing native viewport draws")
        publish(self.root/("stable-host.json" if host_only(self.raw) else "stable-pair.json"),{"counts":counts,"seconds":time.monotonic()-start,"states":pair})
        self.ready_verified=True
    def execute_native(self):
        try:
            self.preflight()
            for r in roles(self.raw):self.launch(r)
            self.sync_full();self.stable()
            for r in self.children:
                self.wires[r]=Wire(self.children[r]["root"],lambda after=-1,r=r:self.current(r,after),
                    self.guard,self.read_record,timed_state=lambda after,timeout,r=r:self.current(r,after,timeout),require_texture=self.raw["version"]==4)
            sc=Scenario(self.wires,self.current,self.guard,self.root,topology_scope(self.raw))
            self.status="RUNNING"
            for c in self.raw["cases"]:
                self.guard(full=True)
                self.wires[c["role"]].capture_attempted=False
                before_focus=self.audit.snapshot();raw="ERROR"
                try:
                    z=sc.run(c);raw=z["raw_status"]
                except BaseException as e:
                    if host_only(self.raw):
                        raw="ERROR"
                        self.results.append({"id":c["id"],"kind":c["kind"],"role":c["role"],"raw_status":"FAIL","negative_gate":"NOT_RUN","visual_status":"FAIL" if c["capture"] and self.wires[c["role"]].capture_attempted else "NOT_RUN","error":str(e),"attempted":True})
                    raise
                finally:
                    self.focus_cases.append(case_focus(c,self.children[c["role"]]["process"].pid,
                        before_focus,self.audit.snapshot(),raw))
                self.results.append({"id":c["id"],"kind":c["kind"],"role":c["role"],"raw_status":z["raw_status"],"negative_gate":z["negative_gate"],"visual_status":z["visual_status"]})
                require(z["negative_gate"]=="PASS" if c["kind"]=="impossible" else z["raw_status"]=="PASS","actual oracle failure: "+c["id"])
            # No native shutdown command in B; release all and observe stop then
            # contained termination, never PostMessage/foreground. Exit code preserved.
            for r,w in self.wires.items():
                w.cancel();sc.settle(r)
            self.release_observed=True
            if host_only(self.raw):require(all(z["visual_status"]=="PASS_SCOPED" for z in self.results if z["id"] in {c["id"] for c in self.raw["cases"] if c["capture"]}),"host capture not verified")
            self.status="COMPLETE_SCOPED"
        except BaseException as e:
            self.error=str(e) or type(e).__name__
            self.status="FAIL" if self.owner and self.owner.children else "BLOCKED"
            if self.reserved:self.event("failure",message=self.error,traceback=traceback.format_exc())
        finally:
            result={"scope":topology_scope(self.raw),"status":self.status,"error":self.error,"cases":self.results,
                "source_commit":self.c["build"]["commit"],"build_id":self.c["build"]["id"],"run_id":self.c["run_id"],
                "approval_sha256":self.approval_sha,"profile":PROFILE,"focus_policy":config_policy(self.raw),
                "focus_cases":self.focus_cases,"release_observed":self.release_observed,
                "runtime_attempted":bool(self.owner and self.owner.children),"started_utc":self.started_utc}
            if self.owner:
                result.update(self.owner.stop(audit=self.audit))
            if self.reserved:
                try:
                    after={"saves":self.protected(False),"writers":self.protected(True),"metadata":metadata(self.project)}
                    publish(self.root/"after-private.json",after);result["protected_match"]=after==self.before
                    for r,x in self.children.items():
                        self.writer_paths(r,x.get("last_state") or {})
                    build_check(self.project,self.engine,self.raw)
                except BaseException as e:result.update(protected_match=False,integrity_error=str(e))
                if not result.get("protected_match") or result.get("owned_remaining") or result.get("cleanup_errors") or not audit_ok(result.get("visibility_audit"),config_policy(self.raw)):
                    result["status"]="FAIL"
                result["wall_s"]=time.monotonic()-self.started;result["finished_utc"]=utc()
                result["focus_report"]=focus_report(result,config_policy(self.raw),gameplay=True)
                result["gates"]=(host_gate_summary if host_only(self.raw) else gate_summary)(result,self.ready_verified,self.raw["cases"])
                publish(self.root/"auto-result.json",result);publish(self.root/"index.json",index(self.root));verify_index(self.root)
        return result

def main():
    p=argparse.ArgumentParser(description="Explicit approved native MP pilot; no implicit launch.")
    p.add_argument("--config",required=True,type=Path);p.add_argument("--project",required=True,type=Path)
    p.add_argument("--engine",required=True,type=Path);p.add_argument("--approval",required=True,type=Path)
    p.add_argument("--approval-sha256",required=True);p.add_argument("--execute-reviewed-pilot",action="store_true")
    a=p.parse_args()
    try:
        require(a.execute_reviewed_pilot,"explicit pilot switch required")
        result=NativeSession(read(a.config),a.project,a.engine,a.approval,a.approval_sha256).execute_native()
    except Exception as e:result={"scope":"native_preflight","status":"BLOCKED","runtime_attempted":False,"error":str(e)}
    print(json.dumps(result,sort_keys=True),flush=True)
    return 0 if result["status"]=="COMPLETE_SCOPED" else 1
if __name__=="__main__":sys.exit(main())
