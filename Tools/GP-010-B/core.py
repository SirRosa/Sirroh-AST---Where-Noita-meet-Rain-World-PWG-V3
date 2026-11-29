"""GP-010-B contract, platform independent. No Unreal imports."""
import csv, hashlib, json, math, os, re, secrets, stat, time
from datetime import datetime, timezone
from pathlib import Path

ROLES = ("standalone", "host", "client")
VERSION = 1
TOKEN = re.compile(r"[A-Za-z0-9][A-Za-z0-9_-]{0,63}\Z")
MAP = re.compile(r"/[A-Za-z0-9_]+/[A-Za-z0-9_]+(?:/[A-Za-z0-9_]+)*\Z")
HEX = re.compile(r"[0-9a-f]{64}\Z")
# E2 integrity.py writer scope, plus A/D any new writer paths.
KNOWN_WRITERS = ("Saved/SaveGames","Saved/Config","Saved/Autosaves","Saved/DebugMenu",
                 "Saved/Ludus","Saved/LudusCache","Saved/.Aura",".Aura","Saved/SourceControl","Saved/Collections")
META_SUFFIXES = {".uasset",".umap",".uexp",".ubulk",".cpp",".h",".hpp",".cs",".inl",
                 ".ini",".py",".ps1",".uplugin",".uproject",".dll",".exe",".modules",".target",".lib",".pdb"}
META_SKIP = {"intermediate","deriveddatacache","__pycache__",".git",".vs"}


def require(ok, reason):
    if not ok:
        raise RuntimeError(reason)

def token(value):
    require(isinstance(value, str) and TOKEN.fullmatch(value), "invalid token")
    return value

def utc():
    return datetime.now(timezone.utc).isoformat()

def digest(path):
    with Path(path).open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()

def write_json(path, value, *, status_publication=False):
    path = Path(path)
    # Unique status temporary files preserve a failed publication and allow
    # final evidence to be written without adopting or deleting that file.
    tmp = (path.with_name(path.name+".tmp-"+secrets.token_hex(8))
           if status_publication else path.with_suffix(path.suffix + ".tmp"))
    with tmp.open("x", encoding="utf-8") as f:
        json.dump(value, f, indent=2, allow_nan=False)
        f.flush()
        os.fsync(f.fileno())
    for attempt in range(6 if status_publication else 1):
        try:
            os.replace(tmp, path)
            return
        except OSError as e:
            if (not status_publication or getattr(e,"winerror",None) not in (5,32,33)
                    or attempt==5):
                raise
            time.sleep(.025)

def append(path, value):
    with Path(path).open("a", encoding="utf-8") as f:
        f.write(json.dumps({"utc":utc(), "mono_ns":time.monotonic_ns(), **value}, allow_nan=False)+"\n")

def clean_path(path):
    p = Path(os.path.abspath(path))
    for node in (p, *p.parents):
        if node.exists() or node.is_symlink():
            s = node.lstat()
            require(not stat.S_ISLNK(s.st_mode) and not
                    (getattr(s, "st_file_attributes", 0) & 0x400), "symlink/reparse point")
    return p

def child(path, parent, strict=True):
    p, q = clean_path(path), clean_path(parent)
    require(p.is_relative_to(q) and (not strict or p != q), "disallowed root")
    return p

def run_root(project, run):
    return child(Path(project)/"Saved/ChatGPT/PWGv3/GP-010"/token(run)/"GP-010-B", project)

def role_root(root, role, attempt):
    require(role in ROLES, "invalid role")
    require(type(attempt) is int and 1 <= attempt <= 99, "invalid attempt")
    return child(Path(root)/"roles"/role/str(attempt), root)

def validate_config(c):
    require(c["version"] == VERSION, "contract version")
    token(c["run_id"]); token(c["scenario"]); token(c["build"]["id"])
    require(isinstance(c["bindings"], list) and c["bindings"] and len(set(c["bindings"]))==len(c["bindings"]), "actual binding list required")
    require(re.fullmatch(r"[a-f0-9]{40}", c["build"]["commit"]), "commit must be full SHA")
    require(MAP.fullmatch(c["map"]), "explicit map package")
    require(type(c["seed"]) is int and -(2**31) <= c["seed"] < 2**31, "seed")
    require(c["mode"] in ("sp", "mp"), "mode")
    require(type(c["port"]) is int and 1024 <= c["port"] <= 65535, "port")
    require(0 < c["ready_timeout_s"] <= 600 and 0 < c["session_timeout_s"] <= 7200, "timeouts")
    require(c["build"]["files"], "no build hashes")
    require(all(HEX.fullmatch(v) for v in c["build"]["files"].values()), "invalid build hash")
    require(isinstance(c["protected_paths"], list), "protected paths must be list")
    require(c["build"]["engine_version"]=="5.8.1" and c["build"]["changelist"]==56057345, "B1 baseline engine mismatch")
    require(c["isolation_approval"]["approved"] is True and
            c["isolation_approval"]["commit"] == c["build"]["commit"] and
            c["isolation_approval"]["map"] == c["map"] and
            c["isolation_approval"]["run_id"] == c["run_id"] and
            bool(c["isolation_approval"]["evidence"]) and
            HEX.fullmatch(c["isolation_approval"]["sha256"]), "missing pre-BeginPlay isolation proof")
    require(c["exclusive_desktop"] is True, "exclusive input slot required")
    return c

def validate_isolation_proof(proof, c):
    # A conductor-reviewed attestation, not a substitute for the actual early runtime gate.
    for key,value in {"version":VERSION,"run_id":c["run_id"],"commit":c["build"]["commit"],
                      "build_id":c["build"]["id"],"map":c["map"],"root_layout":"B_roles_attempt_v1"}.items():
        require(proof.get(key)==value,"isolation attestation mismatch: "+key)
    require(proof.get("status")=="APPROVED" and proof.get("gate_before_beginplay") is True
            and proof.get("physical_probe_verified") is True and proof.get("legacy_writer_isolation_verified") is True,
            "isolation attestation is not approved/complete")
    expected={"standalone"} if c["mode"]=="sp" else {"host","client"}
    require(isinstance(proof.get("roles"),list) and set(proof["roles"])==expected,
            "isolation attestation role scope")
    refs=proof.get("evidence_refs")
    require(isinstance(refs,list) and refs and all(isinstance(x,str) and x.strip() for x in refs),
            "isolation attestation lacks reviewed evidence references")
    return True

def argv(c, exe, project_file, root, role, nonce):
    require(role in ROLES, "role")
    dest = "127.0.0.1:"+str(c["port"]) if role=="client" else c["map"]+("?listen" if role=="host" else "")
    return [str(exe), str(project_file), dest, "-game", "-UserDir="+str(root),
            "-DisablePlugins=LudusAI", "-SCCProvider=None", "-windowed",
            "-ResX=1280", "-ResY=720", "-MULTIHOME=127.0.0.1",
            "-Port="+str(c["port"]), "-csvGpuStats", "-nosplash",
            "-PWGv3Harness", "-PWGv3Sandbox", "-PWGv3ExpectedSavedDir="+str(root/"Saved"),
            "-PWGv3Run="+c["run_id"], "-PWGv3Role="+role,
            "-PWGv3Seed="+str(c["seed"]), "-PWGv3Scenario="+c["scenario"],
            "-PWGv3Nonce="+nonce, "-PWGv3Commit="+c["build"]["commit"],
            "-PWGv3Build="+c["build"]["id"], "-PWGv3Evidence="+str(root/"bridge")]

def inventory(project, paths, hash_fn=digest):
    result = {}
    for rel in sorted(set(paths)):
        p = child(Path(project)/rel, project)
        require(not p.is_relative_to(Path(project)/"Saved/ChatGPT"), "protected path inside test namespace")
        result[rel] = {"exists":p.exists()}
        if p.exists():
            for f in ([p] if p.is_file() else sorted(p.rglob("*"))):
                clean_path(f)
                if f.is_file():
                    a=f.stat(); h=hash_fn(f); b=f.stat()
                    require((a.st_size,a.st_mtime_ns)==(b.st_size,b.st_mtime_ns), "unstable protected file")
                    result[str(f.relative_to(project))]={"bytes":b.st_size,"sha256":h}
    return result

def ready_check(record, c, role, pid, root, nonce):
    require(record["version"]==VERSION and record["kind"]=="input_ready", "wrong signal")
    for k,v in {"run_id":c["run_id"], "role":role, "pid":pid, "nonce":nonce,
                "map":c["map"], "seed":c["seed"], "scenario":c["scenario"],
                "commit":c["build"]["commit"], "build_id":c["build"]["id"]}.items():
        require(record.get(k)==v, "ready mismatch: "+k)
    require(clean_path(record["actual_user_dir"])==clean_path(root), "actual root mismatch")
    require(clean_path(record["actual_saved_dir"])==clean_path(root/"Saved"), "actual Saved mismatch")
    require(record["possessed"] is True and record["legacy_writers_active"] is False
            and record["input_enabled"] is True, "not safely input-ready")
    require(record["writer_paths"], "no actual writer roots")
    for p in record["writer_paths"]:
        child(p, root)
    return True

def wait_ready(process, read, validate, check, timeout, clock=time.monotonic, sleep=time.sleep):
    start=clock()
    while clock()-start < timeout:
        require(process.poll() is None, "process exited before readiness")
        check()
        v=read()
        if v is not None:
            validate(v)
            return clock()-start
        sleep(.1)
    raise RuntimeError("readiness timeout")

def owned_stop(process, close, timeout=10):
    # Popen retains the original process handle on Windows; never reopen arbitrary PID.
    if process.poll() is None:
        close()
        try:
            process.wait(timeout=timeout)
        except TimeoutError:
            process.terminate()
            process.wait(timeout=timeout)
        except __import__("subprocess").TimeoutExpired:
            process.terminate()
            process.wait(timeout=timeout)
    return process.poll()

class Input:
    def __init__(self, backend, process, hwnd, log, check=lambda:None, down_guard=lambda:None):
        self.b,self.p,self.h,self.log,self.check=backend,process,hwnd,log,check
        self.down_guard=down_guard
        self.held=[]
    def window_guard(self):
        require(self.p.poll() is None, "process dead")
        require(self.b.owner(self.h)==self.p.pid, "invalid HWND/PID")
        require(self.b.foreground()==self.h, "focus lost")
    def focus(self):
        self.window_guard()
        self.check()
        self.window_guard()
    def emit(self, code, down):
        self.focus()
        if down:
            require(code not in self.held, "duplicate down")
            self.b.pre_down(code) # reject physical key already held before taking ownership
            self.focus()
            self.down_guard()
            if code in ("MOUSE_LEFT","MOUSE_RIGHT","MOUSE_MIDDLE"):
                self.b.mouse_target(self.h)
            self.window_guard()
            self.held.append(code) # track before OS call, even on ambiguous delivery
        else:
            require(code in self.held, "up without down")
        self.b.send(code,down)
        if not down: self.held.remove(code)
        self.log({"kind":"input","pid":self.p.pid,"hwnd":self.h,"foreground":self.b.foreground(),
                  "code":code,"down":down})
        self.focus()
    def release(self):
        failures=[]
        for code in reversed(self.held[:]):
            try:
                # Global key-up is emergency cleanup only, never new key-down on focus loss.
                self.b.send(code,False)
                self.held.remove(code)
                self.log({"kind":"emergency_up","code":code,"pid":self.p.pid,"hwnd":self.h,
                          "foreground":self.b.foreground()})
            except Exception as e:
                failures.append(str(e))
        require(not failures,"failed to release: "+str(failures))
    def hold(self, codes, duration, during=None):
        require(0 <= duration <= 60 and codes and len(set(codes))==len(codes), "invalid hold")
        try:
            for k in codes: self.emit(k,True)
            start=time.monotonic()
            while time.monotonic()-start < duration:
                self.focus()
                if during and time.monotonic()-start >= duration/2:
                    during(); during=None
                time.sleep(.015)
            for k in reversed(codes): self.emit(k,False)
        finally:
            self.release()

def stats(values):
    z=sorted(values)
    require(z and all(math.isfinite(x) for x in z), "empty/nonfinite metric")
    def pct(q):
        i=(len(z)-1)*q; a=math.floor(i)
        return z[a]+(z[min(a+1,len(z)-1)]-z[a])*(i-a)
    return {"n":len(z),"p50":pct(.5),"p95":pct(.95),"p99":pct(.99),"max":z[-1]}

NA=lambda why: {"status":"N/A","reason":why}
REQUIRED_METRICS=("FrameTime","GameThreadTime","RenderThreadTime","GPUTime","ServerTickMs",
    "PhysicalUsedMB","ProcessRAMBytes","ProcessPrivateBytes","ProcessVRAMBytes","ProcessSharedGPUBytes","HarnessCpuMs","TelemetryCpuMs","PeerRTTMs",
    "PeerBytesInPerS","PeerBytesOutPerS","PeerPacketLoss","StartupToReadyMs",
    "ResetToReadyMs","SaveMs","LoadMs","SaveBytes","ActorCount/TotalActorCount",
    "UObjectCount","FixtureCount","HandlerCount","YDriftCm")
def csv_metrics(path, phase):
    require(phase in ("gameplay","menu","loading","mixed"), "explicit capture phase")
    with Path(path).open(newline="",encoding="utf-8-sig") as f: rows=list(csv.reader(f))
    # E2 UE CSV final dynamic EVENTS header is authoritative; earlier header may be shorter.
    headers=[r for r in rows if r and r[0]=="EVENTS" and "FrameTime" in r]
    require(headers,"no UE CSV header")
    keys=headers[-1]
    require(all(keys.count(k)<=1 for k in REQUIRED_METRICS), "ambiguous measured metric")
    frame=keys.index("FrameTime"); cols={k:[] for k in REQUIRED_METRICS}; dropped=0
    for row in rows:
        if not row or row[0]=="EVENTS" or row[0].startswith("["): continue
        try:
            v=float(row[frame])
            require(math.isfinite(v) and v>0,"invalid frame")
        except (ValueError,IndexError,RuntimeError):
            dropped+=1; continue
        for i,k in enumerate(keys):
            if k not in cols or i>=len(row): continue
            try:
                v=float(row[i])
                if math.isfinite(v) and (k=="YDriftCm" or v>=0): cols[k].append(v)
            except ValueError: pass
    require(cols["FrameTime"],"no valid frames")
    metrics={k:stats(v) if v else NA("not present or no valid samples") for k,v in cols.items()}
    for n in (33,33.3,50,100):
        metrics["FrameTime"]["gt_"+str(n)+"ms"]=sum(x>n for x in cols["FrameTime"])
    return {"phase":phase,"sha256":digest(path),"excluded_rows":dropped,"metrics":metrics,
            "gameplay_eligible":phase=="gameplay"}

def verdict(e):
    # Missing evidence cannot be a PASS, even if all OS calls returned success.
    if e.get("fault"): return "FAIL"
    if not all(e.get(k) for k in ("input_events","before","during","after","actual_state","expected","oracle")):
        return "BLOCKED"
    # The supervisor supplies actual computed conditions, never bridge-supplied verdicts.
    return "PASS" if e["oracle"]=="MATCH" else "FAIL"

def evidence_index(root):
    root=clean_path(root)
    return [{"path":str(p.relative_to(root)),"bytes":p.stat().st_size,"sha256":digest(p)}
            for p in sorted(root.rglob("*")) if p.is_file() and p.name!="index.json" and child(p,root)]

def metadata(project):
    project=clean_path(project); result={}
    def walk_error(error):
        raise error
    for name in ("Source","Config","Content","Plugins","Binaries"):
        base=project/name
        if not base.exists():continue
        clean_path(base)
        for parent,dirs,files in os.walk(base,followlinks=False,onerror=walk_error):
            # Validate the full directory ancestry once per batch, not once per
            # asset. Reject every candidate file's own reparse/symlink stat.
            # Like the original polling audit, this is not a kernel I/O lock.
            parent=clean_path(parent)
            dirs[:]=sorted(d for d in dirs if d.lower() not in META_SKIP)
            for d in dirs:clean_path(parent/d)
            for f in files:
                p=parent/f
                if p.suffix.lower() not in META_SUFFIXES:continue
                s=p.lstat()
                require(not stat.S_ISLNK(s.st_mode) and not
                        (getattr(s,"st_file_attributes",0)&0x400),"symlink/reparse point")
                result[str(p.relative_to(project))]=[s.st_size,s.st_mtime_ns]
            clean_path(parent)
    for p in project.glob("*.uproject"):
        clean_path(p);s=p.stat();result[str(p.relative_to(project))]=[s.st_size,s.st_mtime_ns]
    return result

def state_check(record,c,role,pid,nonce,previous=-1):
    for k,v in {"version":VERSION,"run_id":c["run_id"],"role":role,"pid":pid,"nonce":nonce,
                "map":c["map"],"seed":c["seed"],"scenario":c["scenario"],
                "commit":c["build"]["commit"],"build_id":c["build"]["id"]}.items():
        require(record.get(k)==v,"state mismatch: "+k)
    require(type(record["seq"]) is int and record["seq"]>previous,"stale state")
    age=(datetime.now(timezone.utc)-datetime.fromisoformat(record["utc"])).total_seconds()
    require(-.25<=age<=2,"stale state timestamp")
    require(record["phase"]=="gameplay" and record["possessed"] is True and record["input_enabled"] is True,
            "state not gameplay")
    require(bool(record["player_id"]) and bool(record["pawn_id"]) and isinstance(record["state"],dict),
            "missing actual player/pawn/state")
    return record

def get_field(obj,path):
    require(isinstance(path,list) and path and all(isinstance(k,str) and k for k in path),"invalid field")
    for k in path:
        require(isinstance(obj,dict) and k in obj,"missing oracle field: "+k)
        obj=obj[k]
    return obj

def evaluate(expected, states):
    """External oracle; runtime bridge emits observations only, never expected results."""
    require(isinstance(expected,list) and expected,"missing conditions")
    results=[]
    for rule in expected:
        value=get_field(states[rule["at"]],rule["path"]);op=rule["op"]
        if op=="eq": ok=type(value)==type(rule["value"]) and value==rule["value"]
        elif op in ("range","delta_range"):
            require(type(value) in (int,float) and math.isfinite(value),"non-numeric actual")
            if op=="delta_range":
                prior=get_field(states[rule.get("from","before")],rule["path"])
                require(type(prior) in (int,float) and math.isfinite(prior),"non-numeric baseline")
                value-=prior
            require(all(type(rule[k]) in (int,float) and math.isfinite(rule[k]) for k in ("min","max"))
                    and rule["min"]<=rule["max"],"invalid range")
            ok=rule["min"]<=value<=rule["max"]
        else:raise RuntimeError("unsupported oracle")
        results.append({"rule":rule,"actual":value,"match":ok})
    return {"oracle":"MATCH" if all(x["match"] for x in results) else "MISMATCH","conditions":results}

def metric_records(records,role,nonce,phase,interval_id):
    """Bridge metric JSONL; per-peer series are never collapsed across peers."""
    groups={}; rejected=0
    for row in records:
        if row.get("role")!=role or row.get("nonce")!=nonce or row.get("interval_id")!=interval_id:
            continue
        if row.get("phase")!=phase:
            rejected+=1;continue
        name=row.get("metric");v=row.get("value")
        if name not in REQUIRED_METRICS or type(v) not in (int,float) or not math.isfinite(v):
            rejected+=1;continue
        if name.startswith("Peer") and not row.get("peer_id"):
            rejected+=1;continue
        if v<0 and name!="YDriftCm":
            rejected+=1;continue
        groups.setdefault((row.get("peer_id") or "local",name),[]).append(v)
    peers={}
    for (peer,name),samples in groups.items():peers.setdefault(peer,{})[name]=stats(samples)
    return {"phase":phase,"role":role,"interval_id":interval_id,"rejected":rejected,
            "local":{k:peers.get("local",{}).get(k,NA("no matching observation")) for k in REQUIRED_METRICS if not k.startswith("Peer")},
            "per_peer":{k:{m:vs.get(m,NA("no matching peer observation")) for m in REQUIRED_METRICS if m.startswith("Peer")}
                        for k,vs in peers.items() if k!="local"},
            "network_status":"MEASURED" if any(k!="local" for k in peers) else NA("no per-peer samples")}

def lifecycle_metrics(records,role,nonce):
    """Same-process monotonic timestamp pairs, never wall-clock estimates."""
    specs={"reset":("reset_request","input_ready","ResetToReadyMs"),
           "save":("save_begin","save_end","SaveMs"),"load":("load_begin","load_end","LoadMs")}
    groups={};issues=[];measurements={}
    for row in records:
        if row.get("role")!=role or row.get("nonce")!=nonce:continue
        ident=row.get("operation_id");kind=row.get("operation")
        if kind not in specs or not ident:continue
        groups.setdefault((kind,ident),[]).append(row)
    for (kind,ident),events in groups.items():
        begin,end,key=specs[kind]
        a=[x for x in events if x.get("event")==begin]
        b=[x for x in events if x.get("event")==end]
        if len(a)!=1 or len(b)!=1 or b[0].get("status")!="PASS":
            issues.append({"operation":kind,"id":ident,"reason":"missing/duplicate/failed endpoint"});continue
        try:
            t1,t2=a[0]["mono_ms"],b[0]["mono_ms"]
            require(type(t1) in (float,int) and type(t2) in (float,int) and
                    math.isfinite(t1) and math.isfinite(t2) and 0<=t1<=t2,"invalid timing")
            measurements.setdefault(key,[]).append(t2-t1)
            if kind=="save" and type(b[0].get("bytes")) is int and b[0]["bytes"]>=0:
                measurements.setdefault("SaveBytes",[]).append(b[0]["bytes"])
        except (RuntimeError,KeyError,TypeError) as e:
            issues.append({"operation":kind,"id":ident,"reason":str(e)})
    return {"role":role,"metrics":{k:stats(measurements[k]) if measurements.get(k) else NA("no successful paired event")
            for k in ("ResetToReadyMs","SaveMs","LoadMs","SaveBytes")},"issues":issues}

def os_samples(records):
    """Do not confuse GPU dedicated process allocation, shared GPU and global UE memory."""
    groups={}
    for row in records:
        for key in ("ProcessRAMBytes","ProcessPrivateBytes","ProcessVRAMBytes","ProcessSharedGPUBytes"):
            v=row.get(key)
            if type(v) in (int,float) and math.isfinite(v) and v>=0:groups.setdefault(key,[]).append(v)
    return {key:stats(groups[key]) if groups.get(key) else NA("counter unavailable or no sample")
            for key in ("ProcessRAMBytes","ProcessPrivateBytes","ProcessVRAMBytes","ProcessSharedGPUBytes")}
