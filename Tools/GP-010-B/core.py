"""GP-010-B contract, platform independent. No Unreal imports."""
import csv, hashlib, json, math, os, re, stat, time
from datetime import datetime, timezone
from pathlib import Path

ROLES = ("standalone", "host", "client")
VERSION = 1
TOKEN = re.compile(r"[A-Za-z0-9][A-Za-z0-9_-]{0,63}\Z")
MAP = re.compile(r"/Game/[A-Za-z0-9_/]+\Z")
HEX = re.compile(r"[0-9a-f]{64}\Z")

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

def write_json(path, value):
    path = Path(path)
    tmp = path.with_suffix(path.suffix + ".tmp")
    with tmp.open("x", encoding="utf-8") as f:
        json.dump(value, f, indent=2, allow_nan=False)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp, path)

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
    require(re.fullmatch(r"[a-f0-9]{40}", c["build"]["commit"]), "commit must be full SHA")
    require(MAP.fullmatch(c["map"]), "explicit map package")
    require(type(c["seed"]) is int and -(2**31) <= c["seed"] < 2**31, "seed")
    require(c["mode"] in ("sp", "mp"), "mode")
    require(type(c["port"]) is int and 1024 <= c["port"] <= 65535, "port")
    require(0 < c["ready_timeout_s"] <= 600 and 0 < c["session_timeout_s"] <= 7200, "timeouts")
    require(c["build"]["files"], "no build hashes")
    require(all(HEX.fullmatch(v) for v in c["build"]["files"].values()), "invalid build hash")
    require(c["protected_paths"], "no production/writer paths")
    require(c["isolation_approval"]["approved"] is True and
            c["isolation_approval"]["commit"] == c["build"]["commit"] and
            c["isolation_approval"]["map"] == c["map"] and
            c["isolation_approval"]["run_id"] == c["run_id"] and
            bool(c["isolation_approval"]["evidence"]), "missing pre-BeginPlay isolation proof")
    require(c["exclusive_desktop"] is True, "exclusive input slot required")
    return c

def argv(c, exe, project_file, root, role, nonce):
    require(role in ROLES, "role")
    dest = "127.0.0.1:"+str(c["port"]) if role=="client" else c["map"]+("?listen" if role=="host" else "")
    return [str(exe), str(project_file), dest, "-game", "-UserDir="+str(root),
            "-DisablePlugins=LudusAI", "-SCCProvider=None", "-windowed",
            "-ResX=1280", "-ResY=720", "-MULTIHOME=127.0.0.1",
            "-Port="+str(c["port"]), "-csvGpuStats", "-nosplash",
            "-PWGv3Harness", "-PWGv3Run="+c["run_id"], "-PWGv3Role="+role,
            "-PWGv3Seed="+str(c["seed"]), "-PWGv3Scenario="+c["scenario"],
            "-PWGv3Nonce="+nonce, "-PWGv3Evidence="+str(root/"bridge")]

def inventory(project, paths):
    result = {}
    for rel in sorted(set(paths)):
        p = child(Path(project)/rel, project)
        require(not p.is_relative_to(Path(project)/"Saved/ChatGPT"), "protected path inside test namespace")
        result[rel] = {"exists":p.exists()}
        if p.exists():
            for f in ([p] if p.is_file() else sorted(p.rglob("*"))):
                clean_path(f)
                if f.is_file():
                    a=f.stat(); h=digest(f); b=f.stat()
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
    def __init__(self, backend, process, hwnd, log, check=lambda:None):
        self.b,self.p,self.h,self.log,self.check=backend,process,hwnd,log,check
        self.held=[]
    def focus(self):
        self.check()
        require(self.p.poll() is None, "process dead")
        require(self.b.owner(self.h)==self.p.pid, "invalid HWND/PID")
        require(self.b.foreground()==self.h, "focus lost")
    def emit(self, code, down):
        self.focus()
        if down:
            require(code not in self.held, "duplicate down")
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
    "ProcessRAMBytes","ProcessVRAMBytes","HarnessCpuMs","TelemetryCpuMs","PeerRTTMs",
    "PeerBytesInPerS","PeerBytesOutPerS","PeerPacketLoss","StartupToReadyMs",
    "ResetToReadyMs","SaveMs","LoadMs","SaveBytes","ActorCount/TotalActorCount",
    "UObjectCount","FixtureCount","HandlerCount","YDriftCm")
def csv_metrics(path, phase):
    require(phase in ("gameplay","menu","loading","mixed"), "explicit capture phase")
    with Path(path).open(newline="",encoding="utf-8-sig") as f: rows=list(csv.reader(f))
    # E2 UE CSV final dynamic EVENTS header is authoritative; earlier header may be shorter.
    headers=[r for r in rows if r and r[0]=="EVENTS" and "FrameTime" in r]
    require(headers,"no UE CSV header")
    keys=headers[-1]; require(len(keys)==len(set(keys)), "duplicate metric name")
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
    return "PASS" if e["oracle"]=="MATCH" else "FAIL"

def evidence_index(root):
    root=clean_path(root)
    return [{"path":str(p.relative_to(root)),"bytes":p.stat().st_size,"sha256":digest(p)}
            for p in sorted(root.rglob("*")) if p.is_file() and p.name!="index.json" and child(p,root)]
