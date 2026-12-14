"""Summarize existing CP152+ native/AnimBP owner samples against candidate
Walk <120, Run <300, Sprint >=300 only for actual sprint-intent samples.
No automatic natural animation acceptance, no test execution.
"""
import argparse,collections,json,statistics
from StepCourseOwnerGaitEvidence import observe
def summarize(root):
    q=observe(root);by=collections.defaultdict(list)
    for k,g in q["groups"].items():
        view,intent,_=k.rsplit("/",2)
        for r in g["witnesses"]:
            speed=r["speed"];band="slow" if speed<120 else "run" if speed<300 else "fast"
            by[(view,intent,band)].append(r)
    out={}
    for k,rows in sorted(by.items()):
        view,intent,band=k
        expected="NewEnumerator0" if band=="slow" else "NewEnumerator1" if band=="run" or intent=="walk" else None
        # A fast sprint may legitimately demote under existing circling
        # rule. Record the observed distribution, not a false failure.
        gaits=dict(collections.Counter(r["gait"] for r in rows))
        out["/".join(k)]=dict(samples=len(rows),gaits=gaits,expected=expected,
          matching=sum(r["gait"]==expected for r in rows) if expected is not None else None,
          medianLean=round(statistics.median(r["lean"] for r in rows),3))
    return dict(status=q["status"],run=q["run"],source=q["source"],side=q["side"],unknown=q["unknown"],groups=out,
      limits=["Proposed thresholds are diagnostic, not final motion quality.",
        "Fast sprint retains original circling rule, so no categorical requirement without circling witness."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(summarize(p.parse_args().roles),indent=2))
