"""Read-only CP229 observer for the exact CP227 run and a separately bound visual-witness build.
No modification of either raw receipt or native logs; no new authority or runtime.
"""
import argparse,hashlib,json,re,math
from pathlib import Path
from StepCourseContourMutationEvidence import records,one,check_role
from StepCourseProductStartupCP228 import presentation_ready

ORIGINAL_SOURCE="8da064ee80df95438ab55a8bf9f0464294d3c7d0"
ORIGINAL_EXE="a22e055dfdefc192fa53fab42d1bddc3b0f90671b5bce921675df2d3b4eb773c"
WITNESS_SOURCE="07e58d36a30e6b13a4e1eb09003602317354eade"
def check(root):
    root=Path(root);r=json.loads((root/"direct-receipt.json").read_bytes());roles={};logs={}
    witness=r.get("visualWitness") is True
    gates=dict(terminal=r.get("status")=="MUTATION_MARKERS_OBSERVED" and r.get("protectedUnchanged") is True and r.get("buildUnchanged") is True and r.get("slotObservation")=="NO_OBSERVED_CONFLICT" and not r.get("unresolvedTransients"),
        exact_default_fixture=r.get("side")==128 and r.get("mutationOnly") is True and r.get("defaultContour") is True and r.get("contourWorldCook") is False and r.get("nativeAstContour") is False and r.get("fieldPerf") is True and r.get("phaseSync") is False)
    if witness:
        manifest=json.loads((Path("D:/PWG/Docs/Backups/GP050-MAIN14-CP229")/"game-build-CP229.json").read_bytes())
        gates["exact_build"]=r["source"]==WITNESS_SOURCE==manifest["nativeSourceCommit"] and r["build"]==manifest["exeSHA256"] and r["build"]!=ORIGINAL_EXE
    else:gates["exact_build"]=r["source"]==ORIGINAL_SOURCE and r["build"]==ORIGINAL_EXE
    for role in ("host","client"):
        p=root/role/"1";b=(p/"UE.log").read_bytes()
        if hashlib.sha256(b).hexdigest()!=r["role"][role]["logSHA256"] or len(b)!=r["role"][role]["logBytes"]:raise ValueError("unbound log "+role)
        lines=logs[role]=b.decode("utf-8-sig",errors="replace").splitlines()
        a=json.loads((p/"launch.json").read_bytes());out=check_role(lines);g=out["gates"]
        g["ordinary_native_flags"]=all(x in a for x in ("-PWGv3GP050StepCourseAuto","-PWGv3GP050StepCourseMutation","-PWGv3GP050StepCourseMutationOnly","-PWGv3GP031ScaledSide=128","-PWGv3J3TerrainMP")) and not any(x in a for x in ("-PWGv3GP050R3FullAuto","-PWGv3GP050ContourWorldCook","-PWGv3GP040NativeAstVisual")) and (("-PWGv3GP050MutationVisualEvidence" in a)==witness)
        for tx in (1,2):
            act=out["transactions"][str(tx)]["active"]
            g["audit64_tx"+str(tx)]=act.get("checked_channels")=="64" and act.get("wrong_mode")==act.get("wrong_response")==act.get("wrong_channel")=="0" and act.get("first_wrong_response")=="-1"
            g["native_default_tx"+str(tx)]=bool(one(lines,"GP050_CONTOUR_DEFAULT",tx=tx,np=11,explicit_native=0,explicit_cook=0))
        ready=records(lines,"GP050_STARTUP_VISUAL_READY");cut=out["transactions"]["2"]["active"].get("line",-1)
        g["post_reveal_mutation"]=presentation_ready(lines) and bool(ready and max(x["line"] for x in ready)<cut)
        g["no_repeat_reveal"]=len(ready)==2
        frames=[x for x in records(lines,"GP050_STEP_RENDER_FRAME") if x["line"]>cut]
        hits=[x for x in records(lines,"GP050_STEP_RENDER_CONTACT") if x["line"]>cut]
        gaps=[float(x["gap"]) for x in hits if x["hit"]=="1"]
        g["visible_contacts"]=bool(frames and hits and len(gaps)==len(hits) and all(x["visible"]=="1" for x in frames) and all(math.isfinite(x) and x>=-5 for x in gaps))
        floors=[x for x in records(lines,"GP050_STEP_NATIVE_CONTACT") if x["line"]>cut and x["hit"]=="1" and x.get("player")=="257" and float(x.get("floor","nan"))==10.]
        out["post_contacts"]=dict(frames=len(frames),queries=len(hits),hits=len(gaps),min_gap=min(gaps) if gaps else None,new_floor_samples=len(floors))
        if role=="host":g["new_floor_contact"]=bool(floors)
        if witness:
            samples=[x for x in records(lines,"GP050_MUTATION_PRESENTATION") if ready and x["line"]>max(y["line"] for y in ready)]
            before={x["player"] for x in samples if 2<=int(x["phase"])<=13}
            after={x["player"] for x in samples if 15<=int(x["phase"])<=16}
            g["presentation_all_views"]=before==after=={"256","257"} and all(x["body"]==x["pack"]==x["attached"]=="1" and x["actor_hidden"]=="0" for x in samples)
            g["post_skeletal_draws"]=all(x["skeletal"]=="1" for x in samples if int(x["phase"])>=15)
            out["presentation_samples"]=dict(count=len(samples),before=sorted(before),after=sorted(after),during_cutover=sum(x["skeletal"]=="0" for x in samples))
        roles[role]=out
    h,c=logs["host"],logs["client"];support=one(h,"J2_SUPPORT_AFTER",old_tx=1,tx=2)
    hd=one(h,"J3_SERVER_CONTENT",tx=2).get("digest");cd=one(c,"J3_CLIENT_CONTENT",tx=2).get("digest")
    gates.update(same_tx2=bool(hd and hd==cd),old_support_retired=all(support.get(k)=="1" for k in ("old_lease_rejected","old_feature_rejected","native_key_retired","no_stale_ground","current_controls","next_revision")),
        client_landed=bool(one(c,"GP050_STEP_MP_MUTATION_LANDED",tx=2)),
        terrain_view_restored=bool(records(c,"GP050_STEP_MUTATION_TERRAIN_VIEW",restored=1,skeletal=1)),
        client_native_input=bool(one(c,"GP050_STEP_MP_MUTATION_INPUT",tx=1)))
    passed=all(gates.values()) and all(all(x["gates"].values()) for x in roles.values())
    return dict(status="PASS_SCOPED_NATIVE_INTEGRATION" if passed else "INCOMPLETE_NATIVE_INTEGRATION",run=r["run"],source=r["source"],build=r["build"],visual_witness=witness,gates=gates,digest=hd,roles=roles)
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("roles");a=p.parse_args()
    result=check(a.roles);print(json.dumps(result,indent=2,allow_nan=False))
    raise SystemExit(0 if result["status"].startswith("PASS_SCOPED") else 1)
