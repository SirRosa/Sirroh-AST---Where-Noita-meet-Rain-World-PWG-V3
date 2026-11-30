"""AUTO fixture transport; no UE or desktop APIs. Reuse unchanged GP-010 core."""
import hashlib, json, os, secrets, sys, time
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"GP-010-B"))
from core import clean_path, child, digest, require, token, utc, evaluate, inventory
from b2_bridge import state_record, full_pair

MAX_TTL=1000
MAX_LEASE=750
IDENTITY=("schema_version","run_id","attempt","role","pid","nonce","creation_id","commit","build_id","map","seed","scenario")
def unix_ms(): return time.time_ns()//1_000_000

def publish(path, value):
    """Atomic no-replace publication (same-volume hardlink); fail closed if unsupported."""
    path=clean_path(path)
    tmp=path.with_name(".tmp-"+secrets.token_hex(12))
    try:
        with tmp.open("x",encoding="utf-8") as f:
            json.dump(value,f,sort_keys=True,allow_nan=False)
            f.flush(); os.fsync(f.fileno())
        os.link(tmp,path)
    finally:
        if tmp.exists(): tmp.unlink()

def read(path):
    path=clean_path(path)
    with path.open("rb") as f:
        raw=f.read(256*1024+1)
    require(len(raw)<=256*1024,"oversized record")
    def pairs(items):
        d={}
        for k,v in items:
            require(k not in d,"duplicate JSON key"); d[k]=v
        return d
    return json.loads(raw,object_pairs_hook=pairs,parse_constant=lambda x: (_ for _ in ()).throw(ValueError(x)))

def match(record, identity):
    for k in IDENTITY:
        require(type(record.get(k)) is type(identity[k]) and record[k]==identity[k],"identity mismatch: "+k)

def state_validate(s,ident,root,prior=None):
    match(s,ident)
    require(type(s["unix_ms"]) is int and -250<=unix_ms()-s["unix_ms"]<=2000,"stale state")
    require(all(type(s.get(k)) is int and s[k]>=0 for k in ("seq","tick","pawn_epoch","ready_epoch")),"state counters")
    require(s["phase"]=="gameplay" and all(s.get(k) is True for k in ("possessed","input_enabled","local_owned","mapping_ready")),"not ready")
    require(s["player_id"]==ident["role"]+"-fixture" and s["pawn_id"]==s["player_id"]+":"+str(s["pawn_epoch"]),"pawn identity")
    require(clean_path(s["actual_user_dir"])==root and clean_path(s["actual_saved_dir"])==root/"Saved","actual paths")
    require(clean_path(s["actual_log"])==root/"role.log","log path")
    require(s["legacy_writers_active"] is False and s["writer_paths"]==[str(root/"Saved")],"writer scope")
    require((root/"Saved").is_dir() and child(root/"Saved",root),"writer path missing")
    expected={"host":"client","client":"host","standalone":None}[ident["role"]]
    require(s["peer_role"]==expected,"fixture peer label")
    require(isinstance(s["state"],dict),"state payload")
    if prior:
        require(s["seq"]>prior["seq"] and s["tick"]>prior["tick"],"replayed state")
        require(s["pawn_epoch"]==prior["pawn_epoch"] and s["ready_epoch"]==prior["ready_epoch"],"epoch changed; fresh session needed")
    return s

def command_reason(c,ident,s,last):
    try:
        match(c,ident)
        require(type(c.get("command_seq")) is int and c["command_seq"]>last,"replay")
        require(c["expected_phase"]==s["phase"] and all(type(c[k]) is type(s[k]) and c[k]==s[k] for k in ("pawn_id","pawn_epoch","ready_epoch")),"stale epoch/phase")
        require(type(c["issued_unix_ms"]) is int and type(c["ttl_ms"]) is int and 0<c["ttl_ms"]<=MAX_TTL,"TTL bounds")
        require(-250<=unix_ms()-c["issued_unix_ms"]<=c["ttl_ms"],"expired")
        require(type(c["lease_ms"]) is int and 0<c["lease_ms"]<=MAX_LEASE,"lease bounds")
        require(c["action"] in ("left","right") and c["op"] in ("press","hold","release","cancel"),"action allowlist")
        require(set(c)==set(IDENTITY)|{"command_seq","expected_phase","pawn_id","pawn_epoch","ready_epoch","issued_unix_ms","ttl_ms","lease_ms","action","op"},"command schema")
        return "accepted"
    except (RuntimeError,KeyError,TypeError,ValueError) as e:
        return str(e)

def ack_validate(a,c,ident,s,slot):
    match(a,ident)
    require(type(a["file_seq"]) is int and a["file_seq"]==slot and type(a["command_seq"]) is int and a["command_seq"]==c["command_seq"],"ACK sequence")
    require(all(a[k]==s[k] for k in ("pawn_id","pawn_epoch","ready_epoch")),"ACK epoch")
    require(type(a["accepted"]) is bool and isinstance(a["reason"],str) and type(a["observed_tick"]) is int and a["observed_tick"]>=s["tick"],"ACK schema")
    return a

def index(root):
    root=clean_path(root)
    rows=[]
    for p in sorted(root.rglob("*")):
        child(p,root)
        if p.is_file() and p!=root/"index.json":
            rows.append({"path":p.relative_to(root).as_posix(),"bytes":p.stat().st_size,"sha256":digest(p)})
    return rows

def verify_index(root):
    require(read(root/"index.json")==index(root),"evidence index mismatch")
    return True

class NativeAdapter:
    """Explicit seam; no fake B2 physical_probe or D2 proof. Not launchable."""
    def validate_full(self,full,state,config,role,pid,root,nonce,scene,epoch,paths,writer):
        # Actual B2 invariants retained for physical path; native needs reviewed
        # profile-aware scoped predicate and independently observed writer evidence.
        # No fixture identity is valid here. Only a conductor-reviewed native
        # proof and real B2 records can pass the offline candidate validation.
        require(config.get("auto_native_reviewed") is True,"native review missing")
        require(config.get("input_backend") in ("native_key","native_action"),"native input profile")
        require(config.get("display") in ("offscreen_rendered","headless_logic"),"native display profile")
        require(config.get("persistence")=="disabled","persistence pilot not reviewed")
        return full_pair(full,state,config,role,pid,root,nonce,scene,epoch,paths,writer)
    def launch(self,*args,**kwargs):
        raise RuntimeError("BLOCKED: native adapter not integrated")
