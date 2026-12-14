"""CP221: actual TX1->TX2 query swap and old component retirement, independent of route proof."""
import argparse,hashlib,json,math,re
from pathlib import Path
ROW=re.compile(r"\b([a-z_]+)=([^\s]+)")
def records(lines,tag,**where):
    out=[]
    for i,line in enumerate(lines):
        if tag+" " not in line or "Command Line:" in line:continue
        row=dict(ROW.findall(line.split(tag+" ",1)[1]))
        if all(row.get(k)==str(v) for k,v in where.items()):out.append(dict(row,line=i))
    return out
def one(lines,tag,**where):
    rr=records(lines,tag,**where)
    return rr[0] if len(rr)==1 else {}
def exact_probe(p):
    try:return (all(p[k]=="1" for k in ("component_hit","world_hit","exact_component")) and
        all(math.isfinite(float(p[k])) and 0<=float(p[k])<=.1 for k in ("point_error","world_point_error")))
    except (ValueError,KeyError):return False
def check_role(lines):
    gates={};out={}
    for tx in (1,2):
        cook=one(lines,"GP050_CONTOUR_COOK",tx=tx)
        probe=one(lines,"GP050_CONTOUR_PROBE",tx=tx)
        active=one(lines,"GP040_AST_QUERY_ACTIVATE",tx=tx)
        gates["cook"+str(tx)]=cook.get("gameworld")=="1" and int(cook.get("trimeshes","0"))>0
        gates["probe"+str(tx)]=exact_probe(probe)
        gates["channel"+str(tx)]=active.get("enabled")=="1" and active.get("wrong_channel")=="0" and int(active.get("registered","0")) in (1,2)
        gates["order"+str(tx)]=bool(cook and probe and active and cook["line"]<probe["line"]<active["line"])
        out[str(tx)]=dict(cook=cook,probe=probe,active=active)
    retired=one(lines,"GP040_AST_QUERY_RETIRE",tx=1)
    result=one(lines,"GP050_STEP_MP_MUTATION_RESULT",tx=2,complete=1,moved=1)
    gates["retirement"]=retired.get("registered")=="0" and bool(out["2"]["active"]) and retired["line"]>out["2"]["active"]["line"]
    gates["mutation_result"]=bool(result and out["2"]["active"] and result["line"]>out["2"]["active"]["line"])
    gates["native_ready"]=bool(one(lines,"GP050_STEP_MUTATION_ONLY_READY"))
    gates["pixels_tx2"]=bool(records(lines,"J2_VIEWPORT_OBSERVED",result=1,tx=2))
    gates["no_full_route"]=not records(lines,"GP050_STEP_AUTO_ROUTE")
    return dict(gates=gates,transactions=out,retired=retired,result=result)
def observe(root):
    root=Path(root); receipt=json.loads((root/"direct-receipt.json").read_bytes()); logs={};roles={}
    for role in ("host","client"):
        blob=(root/role/"1/UE.log").read_bytes()
        if hashlib.sha256(blob).hexdigest()!=receipt["role"][role]["logSHA256"]:raise ValueError("unbound log "+role)
        logs[role]=blob.decode("utf-8-sig",errors="replace").splitlines()
        roles[role]=check_role(logs[role])
    h,c=logs["host"],logs["client"]
    support=one(h,"J2_SUPPORT_AFTER",old_tx=1,tx=2)
    hd=one(h,"J3_SERVER_CONTENT",tx=2).get("digest")
    cd=one(c,"J3_CLIENT_CONTENT",tx=2).get("digest")
    gates=dict(terminal=receipt.get("status")=="MUTATION_MARKERS_OBSERVED" and receipt.get("protectedUnchanged") is True and receipt.get("buildUnchanged") is True and receipt.get("slotObservation")=="NO_OBSERVED_CONFLICT",
        exact_fixture=receipt.get("mutationOnly") is True and receipt.get("contourWorldCook") is True and receipt.get("nativeAstContour") is True and receipt.get("fieldPerf") is True and receipt.get("phaseSync") is False,
        same_tx2=bool(hd and hd==cd),
        old_support_retired=all(support.get(k)=="1" for k in ("old_lease_rejected","old_feature_rejected","native_key_retired","no_stale_ground","current_controls","next_revision")),
        client_landed=bool(one(c,"GP050_STEP_MP_MUTATION_LANDED",tx=2)),
        terrain_view_restored=bool(records(c,"GP050_STEP_MUTATION_TERRAIN_VIEW",restored=1,skeletal=1)))
    passed=all(gates.values()) and all(all(v["gates"].values()) for v in roles.values())
    return dict(run=receipt["run"],source=receipt["source"],side=receipt["side"],status="PASS_SCOPED_QUERY_LIFECYCLE" if passed else "INCOMPLETE_QUERY_LIFECYCLE",gates=gates,digest=hd,roles=roles)
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("roles");a=p.parse_args()
    result=observe(a.roles);print(json.dumps(result,indent=2,allow_nan=False))
    raise SystemExit(0 if result["status"].startswith("PASS_SCOPED") else 1)
