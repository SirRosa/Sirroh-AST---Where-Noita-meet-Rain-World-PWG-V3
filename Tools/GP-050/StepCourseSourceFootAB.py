"""Controlled source FootPlacement A/B evidence; never a gameplay PASS.
Require two complete ordinary CP169 pairs of the exact same build, terrain
profile and launch options, differing only in the opt-in source-foot flag.
Compare authority phase/gait/speed band and recorded stance/movement state.
"""
import argparse,collections,json,statistics
from pathlib import Path
from StepCourseAuthoredStateEvidence import observe as authored
from StepCourseContactEvidence import observe as contacts
from StepCourseSprintEvidence import read_bound
FLAG="-PWGv3GP050StepCourseSourceFootOff"
VARIABLE=("-PWGv3ExpectedSavedDir=","-PWGv3Evidence=","-PWGv3Run=","-PWGv3Nonce=","-abslog=","-UserDir=")
def need(ok,msg):
    if not ok:raise ValueError(msg)
def normalized(args):
    out=[]
    for a in args:
        if a==FLAG:continue
        prefix=next((x for x in VARIABLE if a.startswith(x)),None)
        out.append(prefix+"<attempt>" if prefix else a)
    return out
def load(root,off):
    root=Path(root);r=json.loads((root/"result.json").read_bytes());logs,identity=read_bound(root)
    need(r["status"]=="OBSERVATION_ONLY" and r["reason"] is None and r["protectedUnchanged"] and r["scope"]=="TEMPORAL","not a complete ordinary temporal trial")
    need(r.get("source_foot_off") is off and r["net_rate"]==100000 and r["interpolation_ms"]==100,"unexpected trial variant")
    options={}
    for role in ("host","client"):
        p=root/role/"1";a=json.loads((p/"attempt.json").read_bytes());argv=json.loads((p/"launch.json").read_bytes());q=r["role"][role]
        need(a.get("source_foot_off") is off and argv.count(FLAG)==int(off),"attempt flag mismatch")
        need(q["active"] and q["writer"] and q["pixels"] and len(q["routes"])==4 and not q["fault"] and not q["netOverflow"],"native route incomplete/fault")
        if off:
            need(any(t[:2]==["1","0"] for t in q["sourceFootTrials"]) and all(t[1]=="0" for t in q["sourceFootTrials"]) and q["sourceFootMoving"]>0 and q["sourceFootUnexpected"]==q["sourceFootMalformed"]==0,"actual source foot switch not attested")
        options[role]=normalized(argv)
    a=authored(root)
    need((a["run"],a["source"],a["side"])==identity and a["witnesses"],"missing authored source witnesses")
    grouped=collections.defaultdict(list);unavailable=collections.Counter()
    for w in a["witnesses"]:
        need(w["foot_mode"]==("0" if off else "1"),"actual AnimBP mode mismatch")
        if any(w[k] in ("missing","unavailable") for k in ("stance","movement_state","movement_mode")):
            unavailable[w["view"]]+=1;continue
        speed=w["speed"];band="slow" if speed<120 else "run" if speed<300 else "fast"
        key=(w["view"],str(w["phase"]),band,w["gait"],w["stance"],w["movement_state"],w["movement_mode"])
        grouped[key].append(w)
    c=contacts(root);p=[z for t in c["role"].values() for a0 in t["pawns"].values() for z in a0["penetration"].values()]
    return dict(identity=identity,options=options,grouped=grouped,unavailable=dict(unavailable),
        foot=dict(hits=sum(z["hits"] for z in p),over5=sum(z["below5"] for z in p),maxDepth=max((z["depth"].get("max",0) for z in p),default=0)))
def compare(baseline,variant):
    a=load(baseline,False);b=load(variant,True)
    need(a["identity"][1:]==b["identity"][1:] and a["identity"][0]!=b["identity"][0],"different source/profile or same run")
    need(a["options"]==b["options"],"launch options differ beyond trial flag/attempt paths")
    result={};ga=a["grouped"];gb=b["grouped"]
    for k in sorted(set(ga)&set(gb)):
        if k[0]!="host/local":continue
        proxy=("client/host-proxy",*k[1:])
        if proxy not in ga or proxy not in gb:continue
        sets=(ga[k],ga[proxy],gb[k],gb[proxy])
        if min(map(len,sets))<2:continue
        def med(q,v):return statistics.median(w[v] for w in q)
        metrics={}
        for v in ("source_pelvis_actor_z","copy_delta_z","base_root_local_z","authored_pelvis_mesh_z","compose_delta_z","base_pelvis_actor_z","composed_pelvis_actor_z"):
            old=med(sets[1],v)-med(sets[0],v);new=med(sets[3],v)-med(sets[2],v)
            metrics[v]=dict(baselineProxyMinusHost=round(old,3),variantProxyMinusHost=round(new,3),difference=round(new-old,3))
        result["/".join(k[1:])]=dict(samples=list(map(len,sets)),metrics=metrics)
    return dict(status="OBSERVATION_ONLY" if result else "NO_COMPARABLE_STRATUM",baseline=a["identity"][0],variant=b["identity"][0],source=a["identity"][1],side=a["identity"][2],
        baselineFoot=a["foot"],variantFoot=b["foot"],missingState={"baseline":a["unavailable"],"variant":b["unavailable"]},groups=result,
        limits=["Same build/profile/rate/launch options; load and actual animation phase may differ.","At least two samples per owner and variant in the same recorded authority phase, gait, speed band and state.","No automatic adoption or natural animation acceptance. Inspect actual rendered sequences."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("baseline");p.add_argument("variant");a=p.parse_args()
    print(json.dumps(compare(a.baseline,a.variant),indent=2,allow_nan=False))
