"""Exact owner/render witness for a scoped source post-process A/B test.
No logs altered. Missing or absent instances are not considered disabled.
"""
import argparse,collections,json,statistics
from pathlib import Path
from StepCourseDirectEvidence import observe as direct,verify_role
from StepCourseAuthoredStateEvidence import observe as authored
from StepCourseSprintEvidence import fields
def need(ok,msg):
    if not ok:raise ValueError(msg)
def read(root):
    root=Path(root);r=json.loads((root/"direct-receipt.json").read_bytes())
    q=direct(root)
    need(q["result"]["status"].startswith("OBSERVATION_ONLY"),"incomplete course")
    a=authored(root);idx=collections.defaultdict(list);counts=collections.Counter()
    for role in ("host","client"):
        _,ls=verify_role(root,role,r,(r["run"],r["source"],r["side"]))
        for l in ls:
            if "GP050_SOURCE_POST_PROCESS render=" not in l:continue
            v=fields(l,"GP050_SOURCE_POST_PROCESS ")
            k=(role,v["player"],v["role"],int(v["render"]))
            idx[k].append(v)
            counts[(role,v["role"],v["present"],v["disabled"],v["class"])]+=1
    groups=collections.defaultdict(list);missing=collections.Counter()
    for w in a["witnesses"]:
        role=w["view"].split("/")[0];rr="1" if w["view"]=="client/host-proxy" else "3"
        rows=idx[(role,w["player"],rr,w["render"])]
        if len(rows)!=1:missing["non_unique"]+=1;continue
        v=rows[0];need(v["trial"]==str(int(r["sourcePostProcessOff"])),"variant mismatch")
        if v["present"]!="1":missing["no_postprocess_instance"]+=1;continue
        expected="1" if r["sourcePostProcessOff"] and rr=="1" else "0"
        if v["disabled"]!=expected:missing["unexpected_disable_state"]+=1;continue
        band="slow" if w["speed"]<120 else "run" if w["speed"]<300 else "fast"
        k=(w["view"],str(w["phase"]),band,w["gait"],w["stance"],w["movement_state"],w["movement_mode"],w["foot_mode"])
        groups[k].append(w["source_pelvis_actor_z"])
    out={}
    for k,h in sorted(groups.items()):
        if k[0]!="host/local":continue
        v=groups.get(("client/host-proxy",*k[1:]),[])
        if min(len(h),len(v))>=2:
            out["/".join(k[1:])]=dict(hostN=len(h),proxyN=len(v),hostMedian=statistics.median(h),proxyMedian=statistics.median(v),proxyMinusHost=statistics.median(v)-statistics.median(h))
    return dict(run=r["run"],source=r["source"],build=r["build"],side=r["side"],variant=r["sourcePostProcessOff"],
        instanceCounts=[dict(role=k[0],localRole=k[1],present=k[2],disabled=k[3],animClass=k[4],n=n) for k,n in sorted(counts.items())],
        missing=dict(missing),groups=out,contacts=q.get("contacts"),clips=q.get("clips"),result=q["result"]["status"])
def compare(a,b):
    need(not a["variant"] and b["variant"] and (a["source"],a["build"],a["side"])==(b["source"],b["build"],b["side"]),"A/B identity")
    return dict(status="OBSERVATION_ONLY",baseline=a,variant=b,delta={k:dict(baseline=v["proxyMinusHost"],variant=b["groups"][k]["proxyMinusHost"],improvement=abs(v["proxyMinusHost"])-abs(b["groups"][k]["proxyMinusHost"])) for k,v in a["groups"].items() if k in b["groups"]})
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("baseline");p.add_argument("variant",nargs="?");a=p.parse_args()
    base=read(a.baseline);print(json.dumps(compare(base,read(a.variant)) if a.variant else base,indent=2,allow_nan=False))
