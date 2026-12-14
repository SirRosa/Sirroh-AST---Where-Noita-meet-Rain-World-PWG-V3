"""CP203 read-only A/B evidence: only post-transition, fresh native pose samples.
Old CP200 markers, incomplete courses, pre-disabled defaults, or changed
owner/role are never promoted to a new witness. No raw or derived file writes.
"""
import argparse,collections,hashlib,json,statistics
from pathlib import Path
from StepCourseAuthoredStateEvidence import observe as authored
from StepCourseSprintEvidence import read_bound,fields
from StepCourseExactPoseEvidence import match

def accept_row(v,trial,role,render):
    off=bool(trial and role=="1")
    expected=dict(role=role,trial=str(int(trial)),present="1",fresh="1",
                  disabled=str(int(off)),eligible=str(int(not off)),owns_disable=str(int(off)))
    if any(v.get(k)!=x for k,x in expected.items()):return False
    if v.get("class") in (None,"None","none","missing",""):return False
    try:
        return int(v["render"])==render and 0<=render-int(v["bone_frame"])<=1 and int(v["bone_rev"])>=0 and int(v["anim_update"])!=-1 and int(v["post_update"])!=-1
    except (ValueError,TypeError,KeyError):return False

def observe(root):
    root=Path(root)
    raw=(root/"direct-receipt.json").read_bytes()
    receipt=json.loads(raw)
    if receipt["status"]!="NATIVE_ROUTE_MARKERS_OBSERVED" or receipt.get("reason") or not receipt["protectedUnchanged"] or not receipt["buildUnchanged"]:
        raise ValueError("incomplete or unpinned actual course")
    result=json.loads((root/"result.json").read_bytes())
    if result["directReceiptSHA256"]!=hashlib.sha256(raw).hexdigest() or not result["status"].startswith("OBSERVATION_ONLY"):
        raise ValueError("derived receipt identity")
    trial=receipt["sourcePostProcessOff"]
    if not isinstance(trial,bool):raise ValueError("variant identity")
    for role in ("host","client"):
        folder=root/role/"1"
        a=json.loads((folder/"attempt.json").read_bytes())
        args=json.loads((folder/"launch.json").read_bytes())
        if a["source_postprocess_off"] is not trial or args.count("-PWGv3GP050SourcePostProcessOff")!=int(trial):
            raise ValueError(role+" variant mismatch")
    omitted={};logs,identity=read_bound(root,omitted=omitted);a=authored(root)
    if (a["run"],a["source"],a["side"])!=identity or identity!=(receipt["run"],receipt["source"],receipt["side"]):
        raise ValueError("run identity")
    idx=collections.defaultdict(list);missing=collections.Counter();accepted=[]
    for role,ls in logs.items():
        for l in ls:
            if "Command Line:" in l or "GP050_SOURCE_POST_PROCESS render=" not in l:continue
            v=fields(l,"GP050_SOURCE_POST_PROCESS ")
            idx[(role,v["player"],v["role"],int(v["render"]))].append(v)
    for w in a["witnesses"]:
        role=w["view"].split("/")[0];rr="1" if w["view"]=="client/host-proxy" else "3"
        rows=idx[(role,w["player"],rr,w["render"])]
        if len(rows)!=1:missing["non_unique"]+=1;continue
        if not accept_row(rows[0],trial,rr,w["render"]):missing["not_fresh_or_not_controlled"]+=1;continue
        accepted.append(w)
    q=match(accepted,logs)
    return dict(status="OBSERVATION_ONLY" if q["n"] else "NO_EXACT_FRESH_PAIR",run=identity[0],
        source=identity[1],side=identity[2],build=receipt["build"],variant=trial,
        missing=dict(missing),omitted=omitted,**q)
def group(q):
    g=collections.defaultdict(list)
    for p in q["pairs"]:
        key=(p["player"],p["phase"],p["setup"],p["selectedClip"],tuple(sorted(p["state"].items())))
        g[key].append(p["delta"]["source_pelvis_actor_z"])
    return g
def compare(base,variant):
    if base["variant"] or not variant["variant"] or any(base[k]!=variant[k] for k in ("source","side","build")) or base["run"]==variant["run"]:
        raise ValueError("A/B identity")
    a,b=group(base),group(variant);rows=[]
    for k in sorted(a.keys()&b.keys()):
        x,y=statistics.median(a[k]),statistics.median(b[k])
        rows.append(dict(player=k[0],phase=k[1],setup=k[2],selectedClip=k[3],state=dict(k[4]),
            baselineN=len(a[k]),variantN=len(b[k]),baselineDelta=x,variantDelta=y,improvement=abs(x)-abs(y)))
    return dict(status="OBSERVATION_ONLY" if rows else "NO_COMPARABLE_FRESH_PAIR",
        baseline=base,variant=variant,groups=rows,
        limits="Source update, bone revision, eligibility and counter readbacks do not establish equal animation time or blend weights. No visual or causal PASS.")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("baseline");p.add_argument("variant",nargs="?");a=p.parse_args()
    base=observe(a.baseline);print(json.dumps(compare(base,observe(a.variant)) if a.variant else base,indent=2,allow_nan=False))
