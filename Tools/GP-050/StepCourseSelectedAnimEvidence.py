"""Read actual selected animation/database in owner-bound CP172+ witnesses.
No inference from clip names: compare actual same-authority-phase observations.
Read-only; never establishes visual acceptance or causality.
"""
import argparse, collections, json, statistics
from pathlib import Path
from StepCourseSprintEvidence import read_bound, fields
from StepCourseAuthoredStateEvidence import observe as authored

TAG="GP050_STEP_SELECTED "
KEYS=("setup","anim","database")
def match(logs, witnesses):
    indexed=collections.defaultdict(list)
    for role, lines in logs.items():
        for line in lines:
            if "Command Line:" in line or TAG not in line:continue
            r=fields(line,TAG)
            if not all(k in r for k in ("player","render","native","role")):continue
            indexed[(role,r["player"],int(r["render"]),int(r["native"]),r["role"])].append(r)
    grouped=collections.defaultdict(list);missing=collections.Counter()
    for w in witnesses:
        role=w["view"].split("/")[0];rr="1" if w["view"]=="client/host-proxy" else "3"
        rows=indexed[(role,w["player"],w["render"],w["native"],rr)]
        if len(rows)!=1:missing[w["view"]+"/non_unique"]+=1;continue
        row=rows[0]
        if row.get("setup")=="1":
            # Use the actual chooser output and state in the active branch.
            # Do not mislabel inactive Motion Matching fields as a null selection.
            row=dict(row,anim=row.get("blend_anim","missing"),database=row.get("state","missing"))
        if not all(k in row for k in KEYS):missing[w["view"]+"/absent_fields"]+=1;continue
        # A null/unavailable clip is a real observation of missing selection,
        # not evidence that the two roles chose the same sequence.
        if any(row[k] in ("none","missing","unavailable") for k in KEYS):
            missing[w["view"]+"/unavailable_selection"]+=1
        band="slow" if w["speed"]<120 else "run" if w["speed"]<300 else "fast"
        key=(w["view"],str(w["phase"]),band,w["gait"],w["stance"],w["movement_state"],w["movement_mode"],w["foot_mode"])
        grouped[key].append(dict(w,**{k:row[k] for k in KEYS}))
    return grouped,dict(missing)

def summarize(grouped):
    result={}
    for k,host in sorted(grouped.items()):
        if k[0]!="host/local":continue
        proxy=grouped.get(("client/host-proxy",*k[1:]),[])
        if min(len(host),len(proxy))<2:continue
        def selections(q):
            rows=collections.defaultdict(list)
            for w in q:rows[tuple(w[x] for x in KEYS)].append(w)
            return rows
        h,p=selections(host),selections(proxy)
        def med(q):return round(statistics.median(w["source_pelvis_actor_z"] for w in q),3)
        def dist(q):return [dict(zip(KEYS,key),n=len(rows),medianPelvis=med(rows)) for key,rows in sorted(q.items())]
        overlap=[dict(zip(KEYS,key),hostN=len(h[key]),proxyN=len(p[key]),
            proxyMinusHost=round(med(p[key])-med(h[key]),3))
            for key in sorted(set(h)&set(p)) if not any(x in ("missing","none","unavailable") for x in key)]
        result["/".join(k[1:])]=dict(hostN=len(host),proxyN=len(proxy),
            proxyMinusHost=round(med(proxy)-med(host),3),host=dist(h),proxy=dist(p),sharedSelections=overlap)
    return result

def observe(root):
    root=Path(root);logs,identity=read_bound(root);a=authored(root)
    if (a["run"],a["source"],a["side"])!=identity:raise ValueError("identity mismatch")
    grouped,missing=match(logs,a["witnesses"]);groups=summarize(grouped)
    return dict(status="OBSERVATION_ONLY" if groups else "NO_COMPARABLE_SELECTION",run=identity[0],
        source=identity[1],side=identity[2],missing=missing,groups=groups,
        limits=["Matched authority phase, gait, stance, speed band; not the same animation time.",
            "Shared clip identity alone does not establish same pose, blend weight, postprocessing or causality.",
            "No visual acceptance inferred."])

if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2,allow_nan=False))
