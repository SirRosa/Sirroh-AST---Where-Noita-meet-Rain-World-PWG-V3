"""Compare exact same-build CP153 and explicitly selected CP154/155-NET rate trials.
The measured negotiated rate, not launch flags alone, establishes exposure.
This is a scoped experiment, not final production acceptance.
"""
import argparse,json
from pathlib import Path
from StepCourseNetBudgetEvidence import observe as budget
from StepCourseInterpolationEvidence import observe as interp
from StepCourseArchiveCadenceEvidence import observe as cadence

def compare(a,b,checkpoint='CP155-NET'):
    assert checkpoint in ('CP154-NET','CP155-NET')
    project=Path(__file__).resolve().parents[2]
    am=json.loads((project/"Docs/Backups/GP050-MAIN10-CP153/build-CP153.json").read_bytes())
    bm=json.loads((project/"Docs/Backups"/("GP050-MAIN10-"+checkpoint)/("build-"+checkpoint+".json")).read_bytes())
    assert all(am[k]==bm[k] for k in ("nativeBuildSource","dllSHA256","gameSHA256","assets","logSHA256"))
    ap=dict(am["pins"]);bp=dict(bm["pins"])
    ap.pop("Tools/GP-050/StepCourseMP.py");bp.pop("Tools/GP-050/StepCourseMP.py")
    assert ap==bp,"unexpected source delta"
    result={}
    for name,root,expected,m in (("baseline",a,100000,am),("variant",b,200000,bm)):
        q=json.loads((Path(root)/"result.json").read_bytes())
        assert q["status"]=="OBSERVATION_ONLY" and q["protectedUnchanged"] and q["interpolation_ms"]==100
        assert q.get("net_rate",100000)==expected
        x=budget(root);y=interp(root);z=cadence(root)
        assert x["source"]==y["source"]==z["source"]==m["commit"] and x["side"]==y["side"]==z["side"]==128
        # Reject unobserved negotiation rather than silently accepting launch flags.
        rate_witness=all(v["samples"]>0 and v["speeds"]["min"]==v["speeds"]["max"]==expected for v in x["role"].values())
        result[name]=dict(run=x["run"],expectedRate=expected,rateWitness=rate_witness,
            connection={k:dict(samples=v["samples"],notReady=v["notReady"],notReadyFraction=round(v["notReady"]/v["samples"],4) if v["samples"] else None,speed=v["speeds"],outBps=v["outBps"],lossesIn=v["lossesIn"],lossesOut=v["lossesOut"]) for k,v in x["role"].items()},
            interpolation={k:y[k] for k in ("omitted","interpolationFaults","matchedAdjacentIntervals","heldSameNative","heldSeconds","longestHoldSeconds","maximumAdjacentXJumpCm")},
            cadence={role:{k:v["advancingGapMs"] for k,v in rows.items()} for role,rows in z["cadence"].items()},
            matchedReceived=z["uniqueReceivedMatched"],received=z["uniqueReceived"])
    return dict(status="OBSERVATION_ONLY" if all(v["rateWitness"] for v in result.values()) else "RATE_NOT_VERIFIED",trials=result,
        limits=["Same native binaries and asset pins; actual CPU/frame scheduling may differ.",
                "One pair per rate does not establish a general network performance guarantee.",
                "No automatic production adoption or natural gait acceptance."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("baseline");p.add_argument("variant");p.add_argument("--checkpoint",choices=("CP154-NET","CP155-NET"),default="CP155-NET");a=p.parse_args()
    print(json.dumps(compare(a.baseline,a.variant,a.checkpoint),indent=2,allow_nan=False))
