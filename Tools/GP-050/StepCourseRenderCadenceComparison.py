"""Same profile, native binaries and Walk asset; compare corrected fixture renderer.
No production adoption, no inference from mismatched profiles or partial runs."""
import argparse,json
from pathlib import Path
from StepCourseRenderCadenceEvidence import observe as render
from StepCourseInterpolationEvidence import observe as interp
from StepCourseArchiveCadenceEvidence import observe as archive
from StepCourseWalkGaitDelta import summarize as gait
def compare(base,variant):
    p=Path(__file__).resolve().parents[2]/"Docs/Backups"
    a=json.loads((p/"GP050-MAIN10-CP156/build-CP156.json").read_bytes())
    b=json.loads((p/"GP050-MAIN10-CP158/build-CP158.json").read_bytes())
    for k in ("nativeBuildSource","gameSHA256","dllSHA256","assets","logSHA256"):
        assert a[k]==b[k],k+" changed"
    ap=dict(a["pins"]);bp=dict(b["pins"])
    for k in ("Tools/GP-050/StepCourseMP.py","Tools/GP-050/StepCourseContactEvidence.py"):
        ap.pop(k);bp.pop(k)
    assert ap==bp,"unexpected pinned source change"
    out={}
    for name,r,m in (("baseline",base,a),("corrected",variant,b)):
        root=Path(r);q=json.loads((root/"result.json").read_bytes())
        assert q["status"]=="OBSERVATION_ONLY" and q["protectedUnchanged"]
        assert q["interpolation_ms"]==100 and q["net_rate"]==100000
        x=render(root);y=interp(root);z=archive(root);g=gait(root)
        assert all(t["source"]==m["commit"] and t["side"]==128 for t in (x,y,z,g))
        assert all(len(v["routes"])==4 for v in q["role"].values())
        out[name]=dict(run=x["run"],role=x["role"],interpolation={k:y[k] for k in ("omitted","interpolationFaults","matchedAdjacentIntervals","heldSameNative","heldSeconds","longestHoldSeconds","maximumAdjacentXJumpCm")},
            cadence={role:{k:v["advancingGapMs"] for k,v in rows.items()} for role,rows in z["cadence"].items()},
            gait={k:{x:y for x,y in v.items() if x!="witnesses"} for k,v in g["groups"].items()})
    expected={"r.Streaming.PoolSize":"512","r.Streaming.LimitPoolSizeToVRAM":"1","r.ScreenPercentage":"100","r.ShadowQuality":"0"}
    exposure=all(all(v["loggedCvarAssignments"].get(k,[])[-1:]==[val] for k,val in expected.items()) for v in out["corrected"]["role"].values())
    return dict(status="OBSERVATION_ONLY" if exposure else "OVERRIDE_NOT_VERIFIED",trials=out,
       limits=["One same-profile pair per renderer configuration, no controlled GPU/CPU load.",
               "Logged CVar assignments establish startup exposure only, not a final runtime readback.",
               "No production rendering or network setting changed."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("baseline");p.add_argument("variant");a=p.parse_args()
    print(json.dumps(compare(a.baseline,a.variant),indent=2,allow_nan=False))
