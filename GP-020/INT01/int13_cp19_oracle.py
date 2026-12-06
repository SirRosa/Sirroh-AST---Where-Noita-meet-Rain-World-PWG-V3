"""CP19 initial role-evidence validation. Pure read-only validation; no launch,
broker, input, proof creation or observation publication in this module.
Unit tests use synthetic parser samples only, never actual readiness evidence."""
import hashlib
import math
import re
from datetime import datetime, timezone
PAWN="/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"
GI="/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"
def require(ok,message):
    if not ok: raise RuntimeError(message)

def age(s,now=None):
    try:
        dt=datetime.fromisoformat(s["utc"].replace("Z","+00:00"))
        return ((now or datetime.now(timezone.utc))-dt).total_seconds()
    except (ValueError,TypeError,KeyError,AttributeError):return math.inf

def scoped(s,phase="gameplay"):
    if not s:return False
    st=s["state"]
    return (s["phase"]==phase and s["possessed"] is True and
            s["input_enabled"] is (phase=="gameplay") and
            st.get("physical_probe") is True and st.get("imc_active") is True and
            st.get("legacy_actor_count")==0 and st.get("pawn_class")==PAWN and st.get("game_instance")==GI and
            st.get("panel_open") is (phase=="panel"))


MODE = "CP19_ROLE_V2_INITIAL"
J3_FLAGS = ("-PWGv3Physics2DDynamic", "-PWGv3D32", "-PWGv3D32Diagnostics",
            "-PWGv3D32FixedNP", "-PWGv3J1Terrain", "-PWGv3J3AttachedPilot",
            "-PWGv3J3TerrainMP", "-PWGv3J3PhaseTrace", "-PWGv3Fix001Diagnostic",
            "-PWGv3D2RoleEvidence", "-PWGv3D2RoleBootstrap", "-notraceserver")
ID = re.compile(r"[0-9a-f]{32}\Z")

def ident(x):
    return isinstance(x,str) and ID.fullmatch(x) is not None and x!="0"*32

def fixture_pair(states, principals, world, session, host_phase="gameplay"):
    require(set(states)==set(principals)=={"host","client"} and ident(world) and
            ident(session) and world!=session,"CP19 role/session scope")
    ids=[world,session]
    for role,phase in (("host",host_phase),("client","gameplay")):
        s=states[role];st=s["state"];p=principals[role]
        require(scoped(s,phase) and st.get("fixture_ready") is True and
                st.get("persistence_enabled") is True and
                st.get("authority") is (role=="host") and
                (s["seed"],s["scenario"],s["ready_epoch"])==(847,"GP010A_Control",0) and
                type(s["pawn_epoch"]) is int and s["pawn_epoch"]>0 and
                (st.get("world_id"),st.get("session_id"))==(world,session) and
                (st.get("profile_id"),st.get("persistent_player_id"))==tuple(p),
                "CP19 current fixture/principal mismatch")
        ids.extend((s["player_id"].lower(),*p))
    require(all(ident(i) for i in ids) and len(ids)==len(set(ids)),"CP19 distinct actual identities")
    for role,other in (("host","client"),("client","host")):
        peer=states[other];p=principals[other]
        matches=[x for x in states[role]["state"].get("peers",[]) if x.get("player_id")==peer["player_id"]]
        require(len(matches)==1 and matches[0].get("pawn_epoch")==peer["pawn_epoch"] and
                (matches[0].get("profile_id"),matches[0].get("persistent_player_id"))==tuple(p),
                "CP19 actual bilateral principal mismatch")
    return states

def role_context(s,kind):
    st=s["state"]
    return dict(kind=kind,pid=s["pid"],connection_id=s["player_id"],
                world_id=st["world_id"],session_id=st["session_id"],
                commit=s["commit"],build_id=s["build_id"],scenario=s["scenario"],
                seed=s["seed"],pawn_epoch=s["pawn_epoch"],ready_epoch=s["ready_epoch"])

def host_pair(rows,prior,s):
    records=[x for x in rows if x.get("operation")=="save" and x.get("operation_id") not in prior]
    require(len(records)==2,"CP19 exactly one new save begin/end")
    a,z=records;op=a.get("operation_id")
    require(ident(op) and z.get("operation_id")==op and
            (a.get("event"),z.get("event"))==("save_begin","save_end") and
            z.get("status")=="PASS" and type(z.get("bytes")) is int and 0<z["bytes"]<=65536,
            "CP19 real successful save lifecycle absent")
    context=role_context(s,"host_save")
    for row in records:
        require(row.get("version")==1 and row.get("role")=="host" and
                row.get("run_id")==s["run_id"] and row.get("nonce")==s["nonce"] and
                -.5<=age(row)<=110 and isinstance(row.get("role_evidence"),dict) and
                all(row["role_evidence"].get(k)==v for k,v in context.items()),
                "CP19 save lifecycle context or freshness mismatch")
    require(all(type(x.get("mono_ms")) in (float,int) and math.isfinite(x["mono_ms"]) for x in records)
            and 0<=a["mono_ms"]<=z["mono_ms"],"CP19 invalid native save timing")
    e=z["role_evidence"]
    require(e.get("fixture_current") is True and e.get("commit_readback") is True and
            isinstance(e.get("physical_file"),str) and e["physical_file"],"CP19 committed readback absent")
    return a,z

def snapshot_check(raw,host,principals,expected_bytes):
    require(isinstance(raw,bytes) and len(raw)==expected_bytes and 0<len(raw)<=65536 and
            raw.endswith(b"\n"),"CP19 raw committed snapshot size")
    lines=raw.decode("ascii").split("\n")
    require(len(lines)==12 and lines[:2]==["PWG3TEST","1"] and lines[-1]=="" and lines[7]=="2",
            "CP19 exact two-principal snapshot format")
    st=host["state"]
    require(lines[2:6]==[st["world_id"],st["session_id"],str(host["seed"]),host["scenario"]],
            "CP19 actual snapshot fixture/session")
    def integer(x,lo,hi):
        require(re.fullmatch(r"0|-?[1-9][0-9]*",x) is not None and lo<=int(x)<=hi,
                "CP19 invalid snapshot integer")
        return int(x)
    integer(lines[6],0,2147483647)
    actual=[]
    for line in lines[8:10]:
        f=line.split(" ")
        require(len(f)==5 and ident(f[0]) and ident(f[1]),"CP19 invalid snapshot principal")
        integer(f[2],-1000000000,1000000000);integer(f[3],-1000000000,1000000000)
        integer(f[4],-2147483648,2147483647);actual.append(tuple(f[:2]))
    require(set(actual)=={tuple(p) for p in principals.values()} and len(set(actual))==2,
            "CP19 snapshot principal mismatch")
    body=("\n".join(lines[:10])+"\n").encode("ascii")
    h=14695981039346656037
    for byte in body:h=((h^byte)*1099511628211)&((1<<64)-1)
    require(lines[10]==str(h),"CP19 snapshot checksum")
    return hashlib.sha256(raw).hexdigest()

def remote_denial(log_delta,host,client):
    marker="D2_ROLE_WRITE_DENIED "
    lines=[x.split(marker,1)[1] for x in log_delta.decode("utf-8",errors="strict").splitlines() if marker in x]
    require(len(lines)==1,"CP19 exactly one actual native denial witness")
    fields={}
    for part in lines[0].split():
        k,sep,v=part.partition("=")
        require(sep and k not in fields and v,"CP19 malformed denial log")
        fields[k]=v
    cs=client["state"];hs=host["state"]
    want={"observer":"host","pid":str(host["pid"]),"subject":"remote",
          "connection":client["player_id"],"pawn_epoch":str(client["pawn_epoch"]),
          "ready_epoch":str(client["ready_epoch"]),"world":cs["world_id"],"session":cs["session_id"],
          "run":host["run_id"],"nonce":host["nonce"],"commit":host["commit"],"build":host["build_id"]}
    require(all(fields.get(k)==v for k,v in want.items()) and
            set(fields)==set(want)|{"mono_ms","operation_id"} and
            ident(fields.get("operation_id")) and math.isfinite(float(fields["mono_ms"])) and
            float(fields["mono_ms"])>=0,"CP19 actual server denial identity mismatch")
    key="|".join(("client_denied",fields["operation_id"],client["player_id"].lower(),cs["world_id"],
                  cs["session_id"],str(client["pawn_epoch"]),str(client["ready_epoch"])))
    require(cs.get("persistence_request_status")=="DENIED" and cs.get("d2_role_denied_receipt")==key and
            hs.get("world_id")==cs["world_id"] and hs.get("session_id")==cs["session_id"],
            "CP19 client did not observe current server refusal")
    return fields

def report(s,kind,operation_id,paths):
    require(ident(operation_id) and kind==("host_save" if s["role"]=="host" else "client_denied") and
            s["role"] in ("host","client") and len(paths)==(2 if s["role"]=="host" else 1),
            "CP19 role witness path scope")
    st=s["state"]
    return {**{k:s[k] for k in ("pid","nonce","run_id","role","commit","build_id","pawn_epoch","ready_epoch")},
            "version":2,"connection_id":s["player_id"],"scope":"D2_role_writers_observed",
            "legacy_writers_active":False,"writer_paths":[str(p) for p in paths],
            "role_evidence_kind":kind,"role_operation_id":operation_id,
            "world_id":st["world_id"],"session_id":st["session_id"]}
