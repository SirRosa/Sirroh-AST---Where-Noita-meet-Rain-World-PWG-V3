"""DEC-014: exact scoped native GETALL property export; no arbitrary commands.
Source-verified existing UE5.8.1 route; actual capability must pass control
inside authorized isolated Tester editor. No asset mutation or helper deployment.
"""
import json
import math
import os
from pathlib import Path
import re
import time
import hashlib
import native_capture as n
import authored_projection as a
import frame_r03 as f

ASSET="/Game/Characters/UEFN_Mannequin/Rigs/PA_UEFN_Mannequin.PA_UEFN_Mannequin"
CLASS="/Script/Engine.PhysicsConstraintTemplate"
PREFIX="PhysicsConstraintTemplate_"
CONTROL=PREFIX+"35"
MISSING=tuple(PREFIX+str(i) for i in (0,1,34,43,52,54))
IDS=(CONTROL,)+MISSING
B004_SHA="017e514da8588418a2ad704d536517a6bd2885be14f925f74e6d871eea09babf"
DESCRIPTOR_SHA="efa8f3ddd722adef1c95e88149f63cff67b5c887a2a6e73de9224f1d911e034d"
MAX_WINDOW=256*1024
TEXT_TOL=2e-6 # compare serialized text precision, not physical tolerance
FIELDS={"Pos1":"aAnchorCm","Pos2":"bAnchorCm","PriAxis1":"aPrimary",
        "SecAxis1":"aSecondary","PriAxis2":"bPrimary","SecAxis2":"bSecondary"}

def req(ok,why):
    if not ok: raise ValueError(why)

def command(jid):
    req(jid in IDS,"not exact allowlisted constraint")
    return "GETALL "+CLASS+" DefaultInstance OUTER="+ASSET+" NAME="+jid

def split_top(s):
    """Split only top-level commas; never extract Pos1 from nested profile."""
    req(len(s)<=MAX_WINDOW,"oversized property export")
    parts=[];start=0;depth=0;quoted=False;escaped=False
    for i,c in enumerate(s):
        if quoted:
            if escaped:escaped=False
            elif c=="\\":escaped=True
            elif c=='"':quoted=False
        elif c=='"':quoted=True
        elif c=="(":depth+=1
        elif c==")":
            depth-=1;req(depth>=0,"unbalanced export")
        elif c=="," and depth==0:
            parts.append(s[start:i].strip());start=i+1
    req(depth==0 and not quoted and not escaped,"incomplete export")
    parts.append(s[start:].strip())
    return parts

def fields(s):
    req(s.startswith("(") and s.endswith(")"),"complete struct export required")
    out={}
    for v in split_top(s[1:-1]):
        k,sep,val=v.partition("=")
        req(sep and k and val,"invalid struct field")
        req(k not in out,"duplicate field "+k)
        out[k]=val
    return out

NUM=r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?"
VECTOR=re.compile(r"\(?\s*X\s*=\s*("+NUM+r")\s*(?:,\s*|\s+)Y\s*=\s*("+NUM+r")\s*(?:,\s*|\s+)Z\s*=\s*("+NUM+r")\s*\)?")
def vector(s):
    # UE vector text can be delimited with commas or spaces. Require all
    # three named components; omitted components never default to zero.
    req(s.startswith("(")==s.endswith(")"),"unbalanced vector")
    m=VECTOR.fullmatch(s.strip())
    req(m is not None,"complete explicit XYZ required")
    v=[float(x) for x in m.groups()]
    req(a.vector(v,3),"nonfinite vector")
    return v

def parse_export(window,j):
    jid=j["id"];req(jid in IDS,"invalid measurement identity")
    # Full name, exact loaded asset outer and exact constraint object. Reject
    # extra rows (including wrong outer), never accept class-default output.
    rows=[line for line in window.splitlines()
          if re.search(r"\b\d+\)\s+(?:\S*PhysicsConstraintTemplate)\s+",line)]
    req(len(rows)==1,"one exact native result row required")
    pat=r"\b0\)\s+(?:PhysicsConstraintTemplate|/Script/Engine\.PhysicsConstraintTemplate)\s+"+re.escape(ASSET+":"+jid+".DefaultInstance")+r"\s*=\s*(.+)$"
    m=re.search(pat,rows[0]);req(m is not None,"native exact object/property identity mismatch")
    v=fields(m.group(1).strip())
    req(v.get("ConstraintBone1","").strip('"')==j["a"] and
        v.get("ConstraintBone2","").strip('"')==j["b"],"native child/parent identity mismatch")
    req(v.get("JointName","").strip('"')==j["authoredJointName"],"native joint name mismatch")
    result={}
    for k,target in FIELDS.items():
        req(k in v,"native explicit field missing "+k)
        value=vector(v[k]);known=j.get(target)
        if known is not None:
            req(math.dist(value,known)<=TEXT_TOL,"native/B001 field mismatch "+target)
        result[target]=value
    return result

def log_window(log,offset,jid):
    begin="GP020_RIG_GETALL_BEGIN_"+jid
    end="GP020_RIG_GETALL_END_"+jid
    # FORCELOGFLUSH verified in source; bounded read of new bytes only.
    # No retry of console command if log unavailable/truncated.
    for _ in range(10):
        with log.open("rb") as h:
            h.seek(offset);data=h.read(MAX_WINDOW+1)
        req(len(data)<=MAX_WINDOW,"GETALL log window exceeded")
        text=data.decode("utf-8-sig",errors="strict")
        if end in text:
            req(text.count(begin)==1 and text.count(end)==1,"ambiguous log markers")
            i=text.index(begin);k=text.index(end)
            req(i<k,"log marker order")
            return text[i+len(begin):k]
        time.sleep(.1)
    raise ValueError("native result markers not flushed")

def read_one(u,world,log,j):
    jid=j["id"];offset=log.stat().st_size
    u.log("GP020_RIG_GETALL_BEGIN_"+jid)
    u.SystemLibrary.execute_console_command(world,command(jid),None)
    u.log("GP020_RIG_GETALL_END_"+jid)
    window=log_window(log,offset,jid)
    vals=parse_export(window,j)
    return vals,hashlib.sha256(window.encode("utf-8")).hexdigest()

def inspect(u,world,log,desc,raw):
    a.validate_authored(desc)
    req(raw["counts"]=={"meshComponentFrames":23,"crossChecked":23,"capsuleFrames":23,
                       "closureMeasured":16,"omittedAResolved":0},"B004 exact counts")
    req(raw["attachment"]["space"]=="AUTHORED_CAPSULE_LOCAL_POSITIVE_X_REFERENCE","B004 frame space")
    req(callable(getattr(u.SystemLibrary,"execute_console_command",None)),"native console binding unavailable")
    pa=u.load_asset(ASSET);req(n.path_of(pa)==ASSET,"exact loaded PhysicsAsset identity")
    by={j["id"]:j for j in desc["joints"]}
    req(set(j["id"] for j in desc["joints"] if j["aAnchorCm"] is None)==set(MISSING),"missing IDs changed")
    frames={b["bone"]:b["boneCapsuleFrame"] for b in raw["bodies"]}
    out={"schema":"GP020-RIG-R04-ANCHORS-v1","scope":"AUTHORED_STATIC_ONLY",
         "status":"BLOCKED","control":None,"rows":[],"gaps":[],
         "sourceB004Sha256":B004_SHA,"sourceDescriptorSha256":DESCRIPTOR_SHA,
         "nativeRuntime":"NOT_RUN","solverAdmission":False}
    try:
        vals,receipt=read_one(u,world,log,by[CONTROL])
        out["control"]={"id":CONTROL,"fields":vals,"logWindowSha256":receipt,"status":"PASS"}
    except Exception as e:
        out["gaps"].append({"id":CONTROL,"error":type(e).__name__+": "+str(e)})
        return out
    # A successful control proves actual native dispatch, filtering, full
    # export and parser on a real known pair. No helper or fallback mutation.
    for jid in MISSING:
        j=by[jid]
        try:
            vals,receipt=read_one(u,world,log,j)
            q=dict(j,**vals)
            closure=a.anchor_closure(q,frames[j["a"]],frames[j["b"]])
            out["rows"].append({"id":jid,"a":j["a"],"b":j["b"],"fields":vals,
                     "logWindowSha256":receipt,"source":"ACTUAL_NATIVE_GETALL_EXPLICIT_EXPORT",
                     "closure":closure,"scope":"AUTHORED_REFERENCE_ONLY"})
        except Exception as e:
            out["gaps"].append({"id":jid,"error":type(e).__name__+": "+str(e)})
            # No repeat of failed command or extrapolation to other IDs.
    out["status"]="COLLECTED_REVIEW_REQUIRED" if len(out["rows"])==6 and not out["gaps"] else "PARTIAL"
    return out

def main():
    import unreal as u
    out,world_path=n.guard(u,os.environ["GP020_RIG_EXPECTED_SAVED"],
                           os.environ["GP020_RIG_EXPECTED_PROJECT"],os.environ["GP020_RIG_RESULT"])
    req(u.SystemLibrary.get_engine_version()==f.EXPECTED_ENGINE,"exact engine mismatch")
    project=n.clean_path(os.environ["GP020_RIG_EXPECTED_PROJECT"])
    run=n.clean_path(os.environ["GP020_RIG_RUN_ROOT"])
    log=n.clean_path(os.environ["GP020_RIG_EXEC_LOG"])
    req((project/"Saved") in run.parents and run in log.parents and log.is_file()
        and log.suffix.lower()==".log","isolated Tester run log required")
    desc=f.verified_json(n.clean_path(os.environ["GP020_RIG_DESCRIPTOR"]),DESCRIPTOR_SHA)
    raw=f.verified_json(n.clean_path(os.environ["GP020_RIG_B004_PACKET"]),B004_SHA)
    w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    req(n.path_of(w)==world_path,"temporary world changed")
    try:packet=inspect(u,w,log,desc,raw)
    except Exception as e:
        packet={"schema":"GP020-RIG-R04-ANCHORS-v1","status":"BLOCKED","rows":[],
                "gaps":[{"error":type(e).__name__+": "+str(e)}],"nativeRuntime":"NOT_RUN"}
    packet["world"]=world_path;packet["engine"]=f.EXPECTED_ENGINE
    out.mkdir(parents=True,exist_ok=False)
    (out/"rig-r04-anchors.json").write_text(json.dumps(packet,indent=2,allow_nan=False),encoding="utf-8")
    u.log("GP020_RIG_R04 "+packet["status"]+" rows="+str(len(packet["rows"])))

if __name__=="__main__":
    main()
