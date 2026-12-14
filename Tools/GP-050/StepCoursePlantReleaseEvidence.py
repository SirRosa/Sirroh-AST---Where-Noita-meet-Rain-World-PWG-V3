"""Read-only CP148 visual lock-release witness for paired and standalone runs.
A release is not a plant, and positive foot clearance after release is not
a failed plant. No contact claim for a missing final render receipt.
"""
import argparse, collections, hashlib, json, re
from pathlib import Path
ROW=re.compile(r"\b([a-z_]+)=([^\s]+)")
ENGINE=re.compile(r"^\[[^]]+\]\[\s*(\d+)\]")
def values(line,tag):return dict(ROW.findall(line.split(tag,1)[1]))
def observe(root):
    root=Path(root);paired=root/"result.json";single=root/"standalone/1/result.json"
    if paired.is_file() and not single.is_file():
        roles=json.loads(paired.read_bytes())["role"]
        if set(roles)!={"host","client"}:raise ValueError("incomplete pair")
    elif single.is_file() and not paired.is_file():roles={"standalone":json.loads(single.read_bytes())}
    else:raise ValueError("ambiguous receipt")
    out={}
    for role,receipt in roles.items():
        folder=root/role/"1";raw=(folder/"UE.log").read_bytes()
        if hashlib.sha256(raw).hexdigest()!=receipt["logSHA256"]:raise ValueError("log digest mismatch")
        released=[];pending=[];stamp=None;current=None
        for line in raw.decode("utf-8-sig",errors="replace").splitlines():
            if "Command Line:" in line:continue
            eng=ENGINE.search(line)
            if not eng:continue
            if eng[1]!=stamp:stamp=eng[1];pending=[];current=None
            if "GP050_STEP_PLANT_RELEASE " in line:
                r=values(line,"GP050_STEP_PLANT_RELEASE ")
                r.update(engine=stamp,targets=[],contacts={})
                released.append(r);pending.append(r)
            elif "GP050_STEP_FLOOR_TARGET " in line and pending:
                r=values(line,"GP050_STEP_FLOOR_TARGET ")
                for q in pending:
                    if q["frame"]==r["frame"] and q["side"]==r["side"]:q["targets"].append(r)
            elif "GP050_STEP_RENDER_FRAME " in line:
                r=values(line,"GP050_STEP_RENDER_FRAME ")
                current=[q for q in pending if all(q.get(k)==r.get(k) for k in ("frame","player","role"))]
                for q in current:q["rendered"]=True
                pending=[]
            elif "GP050_STEP_NATIVE_CONTACT " in line and current:
                r=values(line,"GP050_STEP_NATIVE_CONTACT ")
                for q in current:
                    if all(q.get(k)==r.get(k) for k in ("frame","player","role")):
                        q["contacts"].setdefault(r["bone"],[]).append(r)
        views=collections.defaultdict(list)
        for q in released:
            t=q["targets"];foot="foot_l" if q["side"]=="0" else "foot_r"
            bones=[foot,foot.replace("foot","ball")]
            pair=[q["contacts"].get(k,[]) for k in bones]
            exact=q.get("rendered",False) and len(t)==1 and t[0].get("locked")=="0" and all(len(r)==1 and r[0]["hit"]=="1" for r in pair)
            q["observed"]=bool(exact)
            if exact:q["gaps"]=[float(r[0]["gap"]) for r in pair]
            views[q["player"]+"/"+q["role"]].append(q)
        out[role]={owner:dict(releaseEvents=len(q),matchedRenderAndUnlockedTarget=sum(r["observed"] for r in q),
          unobserved=sum(not r["observed"] for r in q),penetrationOver5=sum(min(r["gaps"])<-5 for r in q if r["observed"]),
          maxDepth=max((max(0.,-min(r["gaps"])) for r in q if r["observed"]),default=None),
          witnesses=[{k:v for k,v in r.items() if k not in ("targets","contacts")} for r in q[:12]]) for owner,q in views.items()}
    return dict(status="OBSERVATION_ONLY",run=root.parent.parent.name,role=out,
      limits=["A release witness reports no current visual plant, not guaranteed natural gait.",
              "Unobserved release events are not accepted; foot/ball gaps are bone proxy values."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2,allow_nan=False))
