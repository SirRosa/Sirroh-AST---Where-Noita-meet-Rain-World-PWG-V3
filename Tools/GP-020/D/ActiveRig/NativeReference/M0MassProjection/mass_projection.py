"""Use the exact B035 common receiver to extract partial planar mass evidence.
Read only, per original actor, no solver admission or new capture. The
independently observed Tester identity/hash/plane must be supplied separately.
A GT snapshot is not a coherent completed physics step or active calibration.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
import authored_projection as a
import rig_diagnostic_contract as rd

PEER_BLOB="cdd988d510d0453973099d2ca4314db3f8d3dab3"
SPEC_BLOB="9d56e9c9d6b92090d73297a6dae883cb5d48da36"
NATIVE_SOURCE="dbef9fe1e9ed4c414e718f3be8338a2536b224d4"
NATIVE_DLL="8af9e624b2a1589c4d64a33c6fe9551b9b6886b9223ae57336410291a30c17d2"
# Numerical cross-check of one actor's raw body/COM-local/COM-world
# transforms; not a product tolerance, contact or allowed joint error.
POSITION_CHECK_CM=.001
AXIS_CHECK=3e-6

def req(ok,why):
    if not ok: raise ValueError(why)
def blob(data):
    return hashlib.sha1(("blob "+str(len(data))+"\0").encode()+data).hexdigest()
def load_receiver(path):
    path=Path(path).resolve()
    req(blob(path.read_bytes())==PEER_BLOB,"exact B035 peer receiver bytes required")
    # Execute only the known pinned source bytes, not a cached .pyc or
    # another dynamically selected adapter. Keep the existing owner API.
    source=path.read_bytes()
    req(blob(source)==PEER_BLOB,"receiver bytes changed")
    import types
    module=types.ModuleType("gp020_b035_exact_receiver")
    module.__file__=str(path)
    exec(compile(source,str(path),"exec"),module.__dict__)
    return module

def rigid(frame):
    c,axes,scale=a.frame_data(frame)
    req(abs(scale-1)<1e-6,"rigid scale required")
    return c,axes

def compose(body,local):
    origin,basis=rigid(body);offset,local_basis=rigid(local)
    def rotate(v):
        return [sum(v[j]*basis[j][i] for j in range(3)) for i in range(3)]
    p=rotate(offset)
    return [x+y for x,y in zip(origin,p)],[rotate(v) for v in local_basis]

def unavailable(row,reason):
    return {"bone":row["bone"],"nativeState":row["state"],"status":"UNAVAILABLE",
            "massKg":row["massKg"]["value"] if row["massKg"]["status"]=="MEASURED" else None,
            "projection":None,"reason":reason,"solverAdmission":False}

def project_row(row,raw,plane,peer):
    # The normalized owner already refuses missing, aliased or welded
    # handles. Recheck exact independence explicitly before projecting.
    if row["state"] not in ("SIMULATED","SLEEPING","KINEMATIC"):
        return unavailable(row,"no independent valid original actor")
    if row["actorId"]["status"]!="MEASURED" or row["bodyInstanceId"]["status"]!="MEASURED" or \
       row["weldParentId"]["status"]!="NOT_APPLICABLE" or row["weldParentId"].get("reason")!="PROVEN_NO_WELD":
        return unavailable(row,"actor/instance/weld evidence incomplete")
    fields=("massKg","principalInertiaKgCm2","bodyFrameWorld","massFrameWorld")
    missing=[name for name in fields if row[name]["status"]!="MEASURED"]
    if missing:return unavailable(row,"missing "+",".join(missing))
    try:
        # The existing native helper reads these three transforms under the
        # body scene read lock. Verify composition for this one actor;
        # never promote the complete receipt's NONCOHERENT_GROUPS status.
        body=row["bodyFrameWorld"]["value"];mass=row["massFrameWorld"]["value"]
        local=peer.frame(raw["mass_local"])
        predicted,predicted_axes=compose(body,local)
        body_p,body_axes=rigid(body);mass_p,mass_axes=rigid(mass)
        pos_error=math.dist(predicted,mass_p)
        axis_error=max(math.dist(a0,a1) for a0,a1 in zip(predicted_axes,mass_axes))
        req(pos_error<=POSITION_CHECK_CM and axis_error<=AXIS_CHECK,
            "COM local/world/body closure inconsistent")
        plane_p,plane_axes=rigid(plane)
        ex,ez,n=plane_axes
        offset=[m-b for m,b in zip(mass_p,body_p)]
        inertia=row["principalInertiaKgCm2"]["value"]
        # I about the actual COM and explicit world plane normal; no
        # parallel-axis term. Source B008 actual BodyInstance mass-space
        # contract; kg cm^2 -> kg m^2. Snapshot angle=0, not B010 bind.
        pn=math.fsum(i*a.dot(n,v)**2 for i,v in zip(inertia,mass_axes))*1e-4
        req(a.number(pn) and pn>0,"invalid projected inertia")
        project=lambda v:[a.dot(v,ex),a.dot(v,ez)]
        origin=project([b-p for b,p in zip(body_p,plane_p)])
        com=project([m-p for m,p in zip(mass_p,plane_p)])
        local_xz=project(offset)
        req(all(a.vector(v,2) for v in (origin,com,local_xz)),"invalid projected position")
        req(math.dist([x+y for x,y in zip(origin,local_xz)],com)<=POSITION_CHECK_CM,
            "projected COM closure")
        return {"bone":row["bone"],"nativeState":row["state"],
                "status":"GT_KINEMATIC_PROJECTION_ONLY" if row["state"]=="KINEMATIC" else "GT_DYNAMIC_ACTOR_PROJECTION_ONLY",
                "massKg":row["massKg"]["value"],"reason":None,"solverAdmission":False,
                "projection":{"bodyOriginPlaneCm":origin,"comPlaneCm":com,
                    "localComAtSnapshotAngleZeroCm":local_xz,"inertiaAboutCOMKgM2":pn,
                    "snapshotAngleRad":0.0,"bodyFrameAxesWorld":body_axes,
                    "massFrameAxesWorld":mass_axes,"rawMassLocalFrame":local,
                    "normalWorld":n,"localWorldCOMClosureCm":pos_error,"localWorldAxisClosure":axis_error,
                    "bindAlignedTransferProven":False}}
    except (ValueError,TypeError,KeyError,OverflowError) as e:
        return unavailable(row,str(e))

def read_capsule(raw,expect,known_mass):
    result={"status":"UNAVAILABLE","massKg":None,"observedDifferenceKg":None,
            "reason":"independent capsule component identity not supplied","massMatchProven":False}
    path=expect.get("capsule_path")
    if not isinstance(path,str) or not path.startswith(raw["pawn"]+"."):return result
    rows=[b for b in raw["bodies"] if b["id"]=="capsule"]
    components=[c for c in raw["components"] if c["path"]==path]
    if len(rows)!=1 or len(components)!=1:
        result["reason"]="exact capsule body/component missing";return result
    row,c=rows[0],components[0]
    handle=row.get("snapshot_handle_id")
    m=row.get("mass_kg")
    independent=(c.get("owner")==raw["pawn"] and c.get("class")=="/Script/Engine.CapsuleComponent" and
        c.get("valid_physics_state") is True and row.get("component")==path and row.get("bone")=="None" and
        all(row.get(k) is True for k in ("valid_body","original_instance_present","original_handle_present","original_component_matches")) and
        row.get("body_instance_id")=="capsule" and row.get("welded") is False and row.get("weld_root_id")=="capsule" and
        isinstance(row.get("original_body_setup"),str) and bool(row["original_body_setup"]) and
        row["original_body_setup"]==c.get("body_setup") and rd.token(handle) and
        sum(b.get("snapshot_handle_id")==handle for b in raw["bodies"])==1 and not row.get("measurement_gap") and
        row.get("native_external_state") in ("KINEMATIC","SIMULATED","SLEEPING") and a.number(m) and m>0)
    if not independent:
        result["reason"]="capsule actor identity, independence or measured positive mass unproved";return result
    result.update(status="GT_SEPARATE_CAPSULE_MASS_ONLY",massKg=m,reason=None,
                  nativeState=row["native_external_state"])
    if len(known_mass)==23:
        difference=math.fsum(known_mass)-m
        req(a.number(difference),"nonfinite mass comparison")
        result["observedDifferenceKg"]=difference
    return result

def read_joint(specrow,rawrow,by,peer):
    result={"template":specrow["template"],"child":specrow["child"],"parent":specrow["parent"],
            "status":"UNAVAILABLE","proxy":None,"reason":"actual ordered native GT joint binding unavailable",
            "planarLimitRad":None,"solverPairDecision":"UNKNOWN","forceStepVerified":False,"solverAdmission":False}
    if not rawrow:return result
    # Native B035 ReadJoint verifies exact original constraint/proxy/solver
    # user-data and ordered physics objects. Bind those receipt-local
    # handles back to the independently normalized body rows.
    child,parent=by[specrow["child"]],by[specrow["parent"]]
    actor_a,actor_b=child["actorId"]["value"],parent["actorId"]["value"]
    required_true=("native_handle_present","native_instance_userdata_matches","native_joint_solver_matches",
                   "native_endpoint_a_matches","native_endpoint_b_matches","native_endpoint_binding_verified","valid_joint_handle")
    if (child["actorId"]["status"]!="MEASURED" or parent["actorId"]["status"]!="MEASURED" or
        actor_a==actor_b or not actor_a or not actor_b or rawrow.get("endpoint_a")!=specrow["child"] or
        rawrow.get("endpoint_b")!=specrow["parent"] or rawrow.get("native_endpoint_a_handle_id")!=actor_a or
        rawrow.get("native_endpoint_b_handle_id")!=actor_b or not all(rawrow.get(k) is True for k in required_true) or
        rawrow.get("native_joint_read_lock")!="EXACT_FIXTURE_SCENE_EXTERNAL" or
        rawrow.get("legacy_scene_relation") not in ("MATCH","NULL") or rawrow.get("instance_terminated") is not False or
        rawrow.get("broken") is not False or rawrow.get("breaking") is not False or
        rawrow.get("force_step_verified") is not False):return result
    try:
        # Keep configured instance frame and native proxy connector frame
        # separate. They are not asserted to share a coordinate basis or
        # the same capture group as body-world. No inferred scalar limit.
        frames={name:peer.frame(rawrow[name]) for name in
                ("instance_frame_a","instance_frame_b","native_proxy_frame_a","native_proxy_frame_b")}
        for frame in frames.values():rigid(frame)
        motion={name:rawrow[name] for name in ("linear_motion_raw","angular_motion_raw")}
        req(all(isinstance(v,list) and len(v)==3 and all(type(x) is int and 0<=x<=255 for x in v)
                for v in motion.values()),"typed raw native motion enums")
        angular=rawrow["native_proxy_angular_limits_raw_rad"]
        linear=rawrow["native_proxy_linear_limit_cm"]
        req(a.vector(angular,3) and a.number(linear),"finite raw native limits")
        flags={name:rawrow[name] for name in ("native_proxy_collision_enabled","profile_disable_collision",
              "projection_enabled","mass_conditioning_enabled","shock_propagation_enabled")}
        req(all(type(v) is bool for v in flags.values()),"typed native/configured flags")
        result.update(status="GT_ORDERED_PROXY_BOUND_READ_ONLY",reason=None,
                      proxy={"endpointActorIds":[actor_a,actor_b],"frames":frames,"motionEnumsRaw":motion,
                             "angularLimitsRawRad":angular,"linearLimitRawCm":linear,"flags":flags,
                             "activeSolverConstraintProven":False,"effectiveProfileProven":False,
                             "frameBasisEquivalenceProven":False,"completedStepForceProven":False})
    except (ValueError,KeyError,TypeError,OverflowError) as e:
        result["reason"]=str(e)
    return result

def extract(raw_bytes,raw_sha256,spec_bytes,expect,receiver_path):
    req(isinstance(raw_bytes,bytes) and rd.digest(raw_sha256) and hashlib.sha256(raw_bytes).hexdigest()==raw_sha256,
        "actual independently supplied raw packet hash mismatch")
    req(blob(spec_bytes)==SPEC_BLOB,"exact original RIG requirements bytes required")
    peer=load_receiver(receiver_path)
    spec=json.loads(spec_bytes)
    raw=peer.load(raw_bytes)
    expected=expect["rig_expected"];identity=expected["identity"]
    req(expected["scope"]=="M0" and identity["sourceCommit"]==NATIVE_SOURCE and
        identity["candidateDllSha256"]==NATIVE_DLL and identity["role"]=="authority_sp",
        "only exact B035 isolated M0")
    # Exact explicit plane convention from independently verified fixture.
    # X,Z,-Y is proper and matches existing Box2D X/Z orientation; no
    # camera direction or rendered bone pose inference.
    plane=expect["plane_frame"]
    _,axes=rigid(plane)
    req(axes==[[1,0,0],[0,0,1],[0,-1,0]],"expected exact gameplay X/Z plane axes")
    normalized=peer.normalize_rig(raw,spec,expect["raw_expected"],expected)
    result=rd.validate(normalized,spec,expected)
    by={b["id"]:b for b in raw["bodies"]}
    rows=[project_row(row,by.get(row["bone"],{}),plane,peer) for row in normalized["bodies"]]
    projected=[row for row in rows if row["projection"] is not None]
    known_mass=[row["massKg"] for row in rows if row["massKg"] is not None]
    normalized_by={row["bone"]:row for row in normalized["bodies"]}
    raw_joints={row["id"]:row for row in raw["constraints"]}
    joints=[read_joint(row,raw_joints.get(row["template"]),normalized_by,peer) for row in spec["constraintIds"]]
    capsule=read_capsule(raw,expect,known_mass);
    # Per-body field evidence can be useful while constraints, profiles,
    # contacts and effective pair policy are UNKNOWN. No whole-rig COM,
    # capsule matching, gravity transfer or common frame/clock inference.
    return {"schema":"GP020-RIG-M0-PLANAR-MASS-REVIEW-v1","nativeSource":NATIVE_SOURCE,
            "nativeDllSha256":NATIVE_DLL,"rawSha256":raw_sha256,"scope":"GT_ROW_PROJECTION_ONLY",
            "identity":identity,"planeFrame":plane,"oracleResult":result,
            "bodyCount":len(rows),"projectedCount":len(projected),
            "projectedKinematicCount":sum(r["nativeState"]=="KINEMATIC" for r in projected),
            "observedIndependentMassCount":len(known_mass),"observedIndependentMassSumKg":math.fsum(known_mass) if known_mass else None,
            "capsule":capsule,"jointCount":len(joints),"orderedProxyReadCount":sum(r["proxy"] is not None for r in joints),
            "joints":joints,
            "wholeRigMassMatchProven":False,"coherentCompletedStep":False,"nativeAttestationVerifiedByThisTool":False,
            "solverAdmission":False,"rows":rows}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--raw",type=Path,required=True)
    p.add_argument("--raw-sha256",required=True)
    p.add_argument("--expected",type=Path,required=True,help="independent Tester raw_expected, rig_expected, plane_frame")
    p.add_argument("--spec",type=Path,required=True)
    p.add_argument("--peer-receiver",type=Path,required=True)
    v=p.parse_args()
    report=extract(v.raw.read_bytes(),v.raw_sha256,v.spec.read_bytes(),
                   json.loads(v.expected.read_bytes()),v.peer_receiver)
    print(json.dumps(report,indent=2,allow_nan=False))

if __name__=="__main__":main()
