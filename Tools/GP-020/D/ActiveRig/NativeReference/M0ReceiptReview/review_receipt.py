"""Postprocess exact B035 M0 R02 evidence; never launch or mutate UE.
Keep reflected observations, native C++ guard evidence and image review
distinct. Do not patch the immutable fixture contract or fabricate flags.
The caller supplies independently observed launch, raw packet and roster
hashes; this tool does not attest that external evidence was authentic.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"M0MassProjection"))
sys.path.insert(0,str(HERE.parent/"M0FixtureR02"))
import mass_projection as mp
import fixture_contract as fc
import rig_diagnostic_contract as rd

MAP_SHA="bad0617dba36230d30f5ee333225445abc389adcb56f15f84b932abab687d91c"
CPP_BLOB="28754edf9cda61e5891bc86e1fc2a43e40a3ea56"
FIXTURE_BLOB="f0831fb29cb9222db15f34ed87403a365b31af3c"
UNREFLECTED=("pawn.initialized","pawn.begunPlay","mesh.registered","mesh.begunPlay")
NATIVE_ONLY=("mesh.meshTemplate","mesh.bodyCount","mesh.jointCount")
FATAL_PREFIX=("GT_OR_MESH","RUN_IDENTITY_MISSING","RIG_SCOPE_NOT_ENABLED",
              "RIG_FIXTURE_OR_IDENTITY","RIG_SKELETON_IDENTITY","RIG_TEMPLATE_LINEAGE_UNPROVEN",
              "RIG_ANIM_CLASS_IDENTITY","AMBIGUOUS_SKELETAL_COMPONENT","AMBIGUOUS_RIG_ACTOR",
              "RIG_EFFECTIVE_ASSET_OR_COUNTS")
END_ISSUES={"LIVE_PAIR_SUPPRESSION_ACTION_AND_SOLVER_CLOCK_UNVERIFIED",
            "SHAPE_MATERIAL_EXACT_DIMENSIONS_AND_ACTIVE_PROFILE_NAME_UNAVAILABLE"}
def req(ok,why):
    if not ok:raise ValueError(why)
def digest(raw,expected):
    req(type(raw) is bytes and rd.digest(expected) and hashlib.sha256(raw).hexdigest()==expected,
        "independent raw evidence hash mismatch")
def decode(raw):
    req(type(raw) is bytes and len(raw)<=512*1024,"bounded JSON bytes")
    def unique(pairs):
        out={}
        for k,v in pairs:
            req(k not in out,"duplicate JSON key")
            out[k]=v
        return out
    def constant(x):raise ValueError("nonfinite JSON constant")
    x=json.loads(raw,object_pairs_hook=unique,parse_constant=constant)
    req(type(x) is dict,"object evidence")
    return x
def observed_fields(o):
    """Use only the actual independent enumeration. UNKNOWN must be explicit."""
    P=fc.P
    req(o.get("schema")=="GP020-RIG-M0-R02-observed-v1","observation schema")
    req(type(o.get("world")) is str and re.fullmatch(
        r"/Game/__PWGv3_Tester02_RIG_M0_R02/UEDPIE_[0-9]{1,4}_L_RigNativeReference\.L_RigNativeReference",o["world"]),
        "exact R02 world")
    req(o.get("role")=="authority_sp" and o.get("netMode")=="NM_Standalone" and
        o.get("gameMode")==P["gameMode"] and o.get("gameInstance")==P["gameInstance"],"exact modes")
    req(o.get("observationSource")=="INDEPENDENT_ACTOR_ENUMERATION" and
        type(o.get("placedPawnCount")) is int and o["placedPawnCount"]==0 and
        type(o.get("originalClassCount")) is int and type(o.get("pawns")) is list and
        o["originalClassCount"]==len(o["pawns"]),"independent roster")
    req(len(o["pawns"])==1,"original pawn count not one")
    p=o["pawns"][0];prefix=o["world"]+":PersistentLevel."
    req(p.get("class")==P["pawnClass"] and type(p.get("path")) is str and
        p["path"].startswith(prefix+"BP_SirrohCharacter_C_") and p.get("authority") is True,
        "exact original authority pawn")
    req(p.get("controllerClass")==P["controllerClass"] and type(p.get("controllerPath")) is str and
        p["controllerPath"].startswith(prefix) and p.get("controllerPawnPath")==p["path"] and
        p.get("locallyControlled") is True,"independent reciprocal controller")
    req(type(p.get("meshes")) is list and len(p["meshes"])==1,"one actual mesh")
    m=p["meshes"][0]
    req(m.get("owner")==p["path"] and type(m.get("path")) is str and
        m["path"].startswith(p["path"]+".") and m.get("class")=="/Script/Engine.SkeletalMeshComponent",
        "exact actual mesh")
    req(all(m.get(k)==P[k] for k in ("mesh","skeleton","physicsAsset","animClass")),
        "independently observed effective asset identities")
    unavailable=o.get("unavailable",{})
    req(type(unavailable) is dict and set(unavailable)<=set(UNREFLECTED+NATIVE_ONLY) and
        all(type(v) is str and v in ("NOT_UFUNCTION","REFLECTED_GETTER_UNAVAILABLE") for v in unavailable.values()),
        "typed independent unavailable evidence")
    known={};unknown=[]
    for field in UNREFLECTED+NATIVE_ONLY:
        prefix,k=field.split(".");row=p if prefix=="pawn" else m
        req(k in row,"missing explicit independent observation "+field)
        expected=True if field in UNREFLECTED else {"meshTemplate":P["meshTemplate"],"bodyCount":23,"jointCount":22}[k]
        value=row[k]
        if value is None:
            req(field in unavailable,"missing explicit unavailability reason "+field);unknown.append(field)
        else:
            req(type(value) is type(expected) and value==expected and field not in unavailable,
                "contradictory independent observation "+field)
            known[field]=value
    req(set(unknown)==set(unavailable),"unavailability roster")
    req(fc.finite_vec(p.get("locationCm"),3) and fc.finite_vec(m.get("boundsMinCm"),3) and
        fc.finite_vec(m.get("boundsMaxCm"),3) and all(a<b for a,b in zip(m["boundsMinCm"],m["boundsMaxCm"])),
        "actual nondegenerate mesh bounds")
    v=o.get("visual",{});actors=v.get("actors",[])
    labels=[a.get("label") for a in actors]
    visual=(len(labels)==6 and set(labels)==set(P["expectedActors"]) and
        v.get("viewTargetLabel")==P["camera"]["label"] and v.get("backgroundNoncolliding") is True and
        v.get("floorCollision") is True and v.get("bothLightsEnabledPositiveIntensity") is True and
        v.get("pawnBoundsInViewport") is True and m.get("visible") is True and
        m.get("hiddenInGame") is False and p.get("hiddenInGame") is False)
    return p,m,known,unknown,visual
def review(raw_bytes,observation_bytes,launch,expected,receiver,cpp):
    # exact immutable producer and fixture. No claims of verifying the
    # actual loaded module solely from source or synthetic JSON.
    req(mp.blob(Path(cpp).read_bytes())==CPP_BLOB,"exact B035 CaptureRig source")
    req(mp.blob((HERE.parent/"M0FixtureR02/fixture.json").read_bytes())==FIXTURE_BLOB,"exact approved fixture")
    digest(raw_bytes,launch["rawSha256"]);digest(observation_bytes,launch["observationSha256"])
    req(launch.get("sourceCommit")==mp.NATIVE_SOURCE and launch.get("loadedDllSha256")==mp.NATIVE_DLL and
        launch.get("mapSha256")==MAP_SHA and launch.get("engineCL")==56057345 and launch.get("buildId")=="55116800",
        "exact independently reported B035/B039 launch pins")
    req(type(launch.get("pid")) is int and launch["pid"]>0 and
        type(launch.get("loadedModulePath")) is str and launch["loadedModulePath"].endswith("UnrealEditor-GP020Measurement.dll"),
        "independent process/module observation")
    req(launch.get("observationPid")==launch["pid"] and launch.get("capturePid")==launch["pid"],
        "same observed process")
    req(launch.get("captureCount")==1 and type(launch.get("captureCount")) is int and
        launch.get("calledWithActualMesh") is True,"one actual mesh call")
    req(launch.get("generalMeasurementFlag") is True and launch.get("rigFixtureFlag") is True and
        launch.get("clockFlag") is False and type(launch.get("rigMeasurementFlag")) is bool,
        "exact scoped flags")
    peer=mp.load_receiver(receiver);raw=peer.load(raw_bytes);o=decode(observation_bytes)
    p,m,known,unknown,visual=observed_fields(o)
    req(launch.get("world")==o["world"] and launch.get("pawn")==p["path"] and launch.get("meshComponent")==m["path"],
        "independent launch/observation binding")
    req(expected=={"mode":"RIG","run":launch.get("run"),"nonce":launch.get("nonce"),"world":o["world"],"role":"authority_sp"},
        "expected raw identity from independent observation")
    req(all(type(expected[k]) is str and peer.TOKEN.fullmatch(expected[k]) for k in ("run","nonce")),"bounded run tokens")
    req(all(raw.get(k)==expected[k] for k in ("mode","run","nonce")),"actual capture tokens")
    req(raw.get("schema")=="GP020Measurement.v1" and raw.get("status")=="PARTIAL_OR_BLOCKED" and
        raw.get("actual_engine_cl")==56057345 and raw.get("expected_engine_cl")==56057345 and
        raw.get("filter_layout")==peer.LAYOUT and raw.get("expected_native_baseline")==peer.BASE and
        raw.get("scope")=="GT_SCENE_READ_SNAPSHOT_NOT_SOLVER_STEP" and
        raw.get("coherence")=="NONCOHERENT_GROUPS_NO_SOLVER_STEP" and
        all(raw.get(k) is False for k in ("admission","force_free_proven","solver_time_verified")) and
        raw.get("solver_time_s") is None and raw.get("solver_dt_s") is None and
        type(raw.get("gt_frame")) is str and re.fullmatch(r"[0-9]{1,20}",raw["gt_frame"]),"native header")
    out={"schema":"GP020-RIG-M0-R02-EVIDENCE-REVIEW-v1","rawSha256":launch["rawSha256"],
        "observationSha256":launch["observationSha256"],"run":expected["run"],"nonce":expected["nonce"],
        "pid":launch["pid"],"independentIdentity":"EXACT_ROSTER_REPORTED",
        "independentKnown":known,"independentUnavailable":unknown,
        "nativeGuardCorroboration":[],"visualMetadataReady":visual,
        "visualAcceptance":False,"originalStrictContractPassed":False,
        "runtimeAttestationVerifiedByThisTool":False,"solverAdmission":False}
    try:
        # Never populate independent observation with native data.
        out["originalStrictContractPassed"]=fc.validate_observation(o)["captureAllowed"]
    except (ValueError,TypeError,KeyError):pass
    if not launch["rigMeasurementFlag"]:
        req(raw.get("issues")==["RIG_SCOPE_NOT_ENABLED"] and
            all(raw.get(k)==[] for k in ("bodies","components","constraints")) and
            not any(k in raw for k in ("world","role","pawn","mesh_component","rendered_pose")),
            "control must be exact early scope rejection with no physical/identity rows")
        out["status"]="CONTROL_SCOPE_REJECTION_ONLY"
        return out
    peer.validate(raw,expected)
    issues=raw["issues"]
    req(not any(i.startswith(FATAL_PREFIX) for i in issues),"native precondition rejection")
    req(raw.get("pawn")==p["path"] and raw.get("mesh_component")==m["path"] and
        all(raw.get(k)==m[j] for k,j in (("mesh","mesh"),("skeleton","skeleton"),("physics_asset","physicsAsset"),("animation_class","animClass"))) and
        raw.get("mesh_template_verified")==fc.P["meshTemplate"],"native independent cross-binding")
    # These fields are emitted only after the actual C++ initialization,
    # original class, owner, possession, asset and count checks. The
    # inferred evidence is conditional on independently attested real DLL
    # and raw call provenance. Not an independent Python getter result.
    out["nativeGuardCorroboration"]=[{"field":k,"basis":"B035_POST_GUARD_IDENTITY_FIELDS","valueProvenByProducer":True} for k in unknown]
    out["status"]="POSITIVE_NATIVE_GUARD_IDENTITY_ONLY"
    out["nativeEndMarkerSeen"]=END_ISSUES<=set(issues)
    out["nativePhysicalRows"]=len(raw["bodies"]);out["nativeJointRows"]=len(raw["constraints"])
    out["physicalParametersComplete"]=False
    return out

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("raw","observation","launch","expected","receiver","cpp"):
        p.add_argument("--"+name,type=Path,required=True)
    a=p.parse_args()
    print(json.dumps(review(a.raw.read_bytes(),a.observation.read_bytes(),decode(a.launch.read_bytes()),
             decode(a.expected.read_bytes()),a.receiver,a.cpp),indent=2,allow_nan=False))
if __name__=="__main__":main()
