"""DEC-017 newly identified authored orientation omissions only.
Reuse proven B008 native GETALL route, no repeated accepted anchor campaign.
No arbitrary console command, helper deployment, gameplay, or writes to assets.
"""
import hashlib
import json
import math
import os
import re
import native_capture as n
import authored_projection as a
import frame_r03 as f
import anchor_r04 as ar
import complete_reference as cr

IDS=("PhysicsConstraintTemplate_39","PhysicsConstraintTemplate_40")
B008_SHA="772c31821f6bc7c2f4914846d66a5fd7d26d30b7cbf78ac907eb7abce1be3881"

def command(jid):
    ar.req(jid in IDS,"only new orientation omissions")
    return "GETALL "+ar.CLASS+" DefaultInstance OUTER="+ar.ASSET+" NAME="+jid

def parse(window,j):
    jid=j["id"];ar.req(jid in IDS and j["aPrimary"] is None and j["aSecondary"] is None,"exact new field scope")
    rows=[line for line in window.splitlines() if re.search(r"\b\d+\)\s+(?:\S*PhysicsConstraintTemplate)\s+",line)]
    ar.req(len(rows)==1,"one exact native result row")
    pat=r"\b0\)\s+(?:PhysicsConstraintTemplate|/Script/Engine\.PhysicsConstraintTemplate)\s+"+re.escape(ar.ASSET+":"+jid+".DefaultInstance")+r"\s*=\s*(.+)$"
    m=re.search(pat,rows[0]);ar.req(m is not None,"exact native object identity")
    v=ar.fields(m.group(1).strip())
    ar.req(v.get("ConstraintBone1","").strip('"')==j["a"] and v.get("ConstraintBone2","").strip('"')==j["b"] and
           v.get("JointName","").strip('"')==j["authoredJointName"],"exact endpoint identity")
    values={}
    for k,target in ar.FIELDS.items():
        ar.req(k in v,"explicit field missing "+k)
        x=ar.vector(v[k]);known=j[target]
        if known is not None:ar.req(math.dist(x,known)<=ar.TEXT_TOL,"known field mismatch "+target)
        values[target]=x
    # Previously known anchors and B axes are identity/capability control,
    # not a new acceptance campaign. Only missing A axes become new data.
    cr.basis(values["aPrimary"],values["aSecondary"],f.IDENTITY)
    return values

def inspect(u,world,log,desc,raw,b008):
    a.validate_authored(desc)
    ar.req(b008["status"]=="COLLECTED_REVIEW_REQUIRED" and b008["control"]["status"]=="PASS" and
           len(b008["rows"])==6 and not b008["gaps"] and b008["sourceB004Sha256"]==ar.B004_SHA,
           "prior actual GETALL capability receipt")
    ar.req(raw["counts"]["capsuleFrames"]==23 and raw["counts"]["closureMeasured"]==16,"prior frames")
    ar.req(callable(getattr(u.SystemLibrary,"execute_console_command",None)),"native console binding")
    pa=u.load_asset(ar.ASSET);ar.req(n.path_of(pa)==ar.ASSET,"exact asset")
    by={j["id"]:j for j in desc["joints"]}
    frames={b["bone"]:b["boneCapsuleFrame"] for b in raw["bodies"]}
    out={"schema":"GP020-RIG-R05-AXES-v1","scope":"NEW_ORIENTATION_FIELDS_ONLY","status":"BLOCKED",
         "sourceB008Sha256":B008_SHA,"sourceB004Sha256":ar.B004_SHA,"rows":[],"gaps":[],
         "solverAdmission":False,"nativeRuntime":"NOT_RUN"}
    for jid in IDS:
        j=by[jid]
        try:
            offset=log.stat().st_size
            u.log("GP020_RIG_GETALL_BEGIN_"+jid)
            u.SystemLibrary.execute_console_command(world,command(jid),None)
            u.log("GP020_RIG_GETALL_END_"+jid)
            window=ar.log_window(log,offset,jid)
            values=parse(window,j)
            af=cr.basis(values["aPrimary"],values["aSecondary"],frames[j["a"]])
            bf=cr.basis(values["bPrimary"],values["bSecondary"],frames[j["b"]])
            out["rows"].append({"id":jid,"a":j["a"],"b":j["b"],"newFields":{"aPrimary":values["aPrimary"],"aSecondary":values["aSecondary"]},
                "knownFieldsControl":"PASS","aFrame":af,"bFrame":bf,
                "correspondingAxisAngleRad":[cr.angle(af[k],bf[k]) for k in ("primaryInCapsule","secondaryInCapsule","crossInCapsule")],
                "logWindowSha256":hashlib.sha256(window.encode("utf-8")).hexdigest()})
        except Exception as e:
            out["gaps"].append({"id":jid,"error":type(e).__name__+": "+str(e)})
            # First actual row is the new-field control. Do not retry.
            break
    out["status"]="COLLECTED_REVIEW_REQUIRED" if len(out["rows"])==2 and not out["gaps"] else "PARTIAL" if out["rows"] else "BLOCKED"
    return out

def main():
    import unreal as u
    out,world_path=n.guard(u,os.environ["GP020_RIG_EXPECTED_SAVED"],os.environ["GP020_RIG_EXPECTED_PROJECT"],os.environ["GP020_RIG_RESULT"])
    ar.req(u.SystemLibrary.get_engine_version()==f.EXPECTED_ENGINE,"exact engine mismatch")
    project=n.clean_path(os.environ["GP020_RIG_EXPECTED_PROJECT"])
    run=n.clean_path(os.environ["GP020_RIG_RUN_ROOT"]);log=n.clean_path(os.environ["GP020_RIG_EXEC_LOG"])
    ar.req((project/"Saved") in run.parents and run in log.parents and log.is_file() and log.suffix.lower()==".log","isolated log")
    desc=f.verified_json(n.clean_path(os.environ["GP020_RIG_DESCRIPTOR"]),ar.DESCRIPTOR_SHA)
    raw=f.verified_json(n.clean_path(os.environ["GP020_RIG_B004_PACKET"]),ar.B004_SHA)
    b008=f.verified_json(n.clean_path(os.environ["GP020_RIG_B008_PACKET"]),B008_SHA)
    w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    ar.req(n.path_of(w)==world_path,"temporary world changed")
    try:packet=inspect(u,w,log,desc,raw,b008)
    except Exception as e:packet={"schema":"GP020-RIG-R05-AXES-v1","status":"BLOCKED","rows":[],"gaps":[{"error":str(e)}],"nativeRuntime":"NOT_RUN"}
    packet["world"]=world_path;packet["engine"]=f.EXPECTED_ENGINE
    out.mkdir(parents=True,exist_ok=False)
    (out/"rig-r05-axes.json").write_text(json.dumps(packet,indent=2,allow_nan=False),encoding="utf-8")
    u.log("GP020_RIG_R05 "+packet["status"]+" rows="+str(len(packet["rows"])))

if __name__=="__main__":
    main()
