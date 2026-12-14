"""Digest-bound fixture render cadence and logged CVar assignments.
No GPU attribution or production settings claim from local two-process data."""
import argparse,collections,datetime,json,re,statistics
from pathlib import Path
from StepCourseSprintEvidence import read_bound,fields,STAMP,PHASES
from StepCourseNetBudgetEvidence import observe as net_budget
CVARS=("r.Streaming.PoolSize","r.Streaming.LimitPoolSizeToVRAM","r.ScreenPercentage","r.ShadowQuality")
def stats(q):
    if not q:return None
    s=sorted(q)
    return dict(n=len(s),median=round(statistics.median(s),3),p95=round(s[min(len(s)-1,int(.95*len(s)))],3),max=round(s[-1],3))
def observe(root):
    root=Path(root);logs,identity=read_bound(root);out={}
    budget=net_budget(root)
    for role,lines in logs.items():
        launch=json.loads((root/role/"1/launch.json").read_bytes())
        intended={k:[a for a in launch if k+"=" in a] for k in CVARS}
        seen=collections.defaultdict(list);samples=[];phases=collections.defaultdict(list)
        for line in lines:
            if "Command Line:" in line or "commandline=" in line:continue
            for k in CVARS:
                m=re.search(r"Set CVar \[\["+re.escape(k)+r":([^\]]+)\]\]",line)
                if m:seen[k].append(m[1])
            if "GP050_STEP_NET_BUDGET " not in line:continue
            m=STAMP.match(line)
            if not m:continue
            q=fields(line,"GP050_STEP_NET_BUDGET ")
            if int(q["phase"]) not in PHASES:continue
            t=datetime.datetime.strptime(m[1],"%Y.%m.%d-%H.%M.%S:%f")
            samples.append((q,t))
        for (a,t),(b,u) in zip(samples,samples[1:]):
            frames=int(b["render"])-int(a["render"])
            if a["phase"]!=b["phase"] or a["peer"]!=b["peer"] or frames!=10:continue
            dt=(u-t).total_seconds()
            if 0<dt<2:phases[b["phase"]].append(dt*1000/frames)
        q=[v for p in phases.values() for v in p]
        out[role]=dict(launchOptions=intended,loggedCvarAssignments=dict(seen),
            movingRenderFrameMs=stats(q),byPhase={k:stats(v) for k,v in phases.items()},
            budgetSamples=budget["role"][role]["samples"],notReady=budget["role"][role]["notReady"])
    return dict(status="OBSERVATION_ONLY",run=identity[0],source=identity[1],side=identity[2],role=out,
      limits=["Logged CVar assignments are not guaranteed final runtime values; later changes may exist.",
      "Real-time interval for ten consecutive observed game render counters, not GPU frame timing.",
      "Local processes compete for resources; same profile/build/asset/config apart from chosen delta required for useful comparisons."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2,allow_nan=False))
