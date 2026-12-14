"""Digest-bound ordinary MP network budget and pawn replication rate observations."""
import argparse, collections, json, statistics, datetime
from pathlib import Path
from StepCourseSprintEvidence import read_bound,fields,STAMP,PHASES
def observe(root):
    logs,identity=read_bound(root);out={}
    for role,lines in logs.items():
        budget=[];pawns=collections.defaultdict(list);archives=collections.defaultdict(list)
        for l in lines:
            if "Command Line:" in l:continue
            m=STAMP.match(l)
            if not m:continue
            stamp=datetime.datetime.strptime(m[1],"%Y.%m.%d-%H.%M.%S:%f")
            if "GP050_STEP_NET_BUDGET " in l:
                r=fields(l,"GP050_STEP_NET_BUDGET ")
                if int(r["phase"]) in PHASES:budget.append((stamp,r))
            elif "GP050_STEP_NET_PAWN " in l:
                r=fields(l,"GP050_STEP_NET_PAWN ")
                if int(r["phase"]) in PHASES:pawns[(r["player"],r["role"])].append(r)
            elif "J3H_NP_ARCHIVE " in l:
                r=fields(l,"J3H_NP_ARCHIVE ")
                if r.get("loading")==("0" if role=="host" else "1"):
                    archives[(r["epoch"],r["own"],r["geometry"])].append((stamp,int(r["frame"])))
        def summary(xs):
            return dict(min=min(xs),median=statistics.median(xs),max=max(xs)) if xs else None
        def num(key):return [int(r[key]) for _,r in budget]
        gaps={}
        for k,q in archives.items():
            n=blocked=covered=0
            for (a,af),(b,bf) in zip(q,q[1:]):
                if bf<=af or (b-a).total_seconds()<=.1:continue
                inside=[r for t,r in budget if a<t<b]
                if not inside:continue
                n+=1;covered+=len(inside)
                blocked+=any(r["ready"]=="0" for r in inside)
            gaps["/".join(k)]=dict(gapsWithBudgetSamples=n,gapsWithBlockedSample=blocked,budgetSamples=covered)
        out[role]=dict(samples=len(budget),peers=sorted(set(r["peer"] for _,r in budget)),
          speeds=summary(num("speed")),queued=summary(num("queued")),notReady=sum(r["ready"]=="0" for _,r in budget),
          outBps=summary(num("out_bps")),inBps=summary(num("in_bps")),
          lossesIn=summary(num("lost_in")),lossesOut=summary(num("lost_out")),
          pawnRates={"/".join(k):dict(samples=len(q),hz=summary([float(r["hz"]) for r in q]),minHz=summary([float(r["min_hz"]) for r in q]),replicated=sorted(set(r["replicated"] for r in q))) for k,q in pawns.items()},
          archiveGaps=gaps)
    return dict(status="OBSERVATION_ONLY" if all(r["samples"] for r in out.values()) else "NO_WITNESS",run=identity[0],source=identity[1],side=identity[2],role=out,
      limitations=["Only sampled connection counters; no claim that ready at sample proves ready at send.",
        "Archive gap co-occurrence is not proof of cause. No per-pawn mapping of archive own ID inferred.",
        "Configured tick rate is not measured listen-server frame rate."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2,allow_nan=False))
