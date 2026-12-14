"""Actual native commit coverage inside complete archive publication gaps.
A full native frame series proves simulation produced those states, not why
a connection did not serialize each one. No guessed owner->player mapping.
"""
import argparse,collections,datetime,json,statistics
from pathlib import Path
from StepCourseSprintEvidence import read_bound,fields,STAMP
TAG="J3H_NP_ARCHIVE "
def observe(root):
    logs,identity=read_bound(root);native=collections.Counter();players=set();archives=collections.defaultdict(list)
    for line in logs["host"]:
        if "Command Line:" in line:continue
        m=STAMP.match(line)
        if not m:continue
        when=datetime.datetime.strptime(m[1],"%Y.%m.%d-%H.%M.%S:%f")
        if "GP020D32_COMMIT " in line:
            r=fields(line,"GP020D32_COMMIT ")
            if r.get("resim")=="0" and r.get("role")=="3":
                p=int(r["player_id"]);e=int(r["seed_epoch"]);f=int(r["seed_frame"])
                if e>0 and f>0:players.add(p);native[(p,e,f)]+=1
        elif TAG in line:
            r=fields(line,TAG)
            if r.get("loading")=="0":
                archives[(int(r["epoch"]),int(r["own"]),int(r["geometry"]))].append((int(r["frame"]),when,int(r["packed"])))
    if len(players)!=2:raise ValueError("not exactly two native authority player identities")
    out={}
    for key,q in sorted(archives.items()):
        epoch,own,geo=key
        long=[];count=0
        for a,b in zip(q,q[1:]):
            dt=(b[1]-a[1]).total_seconds()*1000;delta=b[0]-a[0]
            if delta<=0 or dt<=0:continue
            count+=1
            if dt<=100:continue
            # A bounded native interval. Oversized jumps are unknown rather
            # than allocating or counting unbounded missing frames.
            if delta>600:
                long.append(dict(dt=dt,delta=delta,full=False,coverage=None));continue
            frames=range(a[0]+1,b[0]+1)
            coverage={str(p):sum(native[(p,epoch,f)]==1 for f in frames) for p in players}
            long.append(dict(dt=dt,delta=delta,full=all(n==delta for n in coverage.values()),coverage=coverage))
        full=[x for x in long if x["full"]]
        out["/".join(map(str,key))]=dict(advancingIntervals=count,gapsOver100ms=len(long),
            fullBothPlayerCommitCoverage=len(full),unknownOrIncomplete=len(long)-len(full),
            fullGapMedianMs=round(statistics.median(x["dt"] for x in full),3) if full else None,
            fullGapMaxMs=round(max(x["dt"] for x in full),3) if full else None,
            fullGapMedianNativeFrames=statistics.median(x["delta"] for x in full) if full else None)
    return dict(status="OBSERVATION_ONLY",run=identity[0],source=identity[1],side=identity[2],players=sorted(players),streams=out,
        limitations=["Unique non-resimulated authority commit coverage, not byte identity or wire delivery.",
            "No owner-to-player mapping assumed; both player commit streams required.",
            "The cause of sparse serialization is not established by this witness."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2,allow_nan=False))
