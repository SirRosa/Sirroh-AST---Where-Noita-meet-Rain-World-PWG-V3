"""Offline receiver for GP020Measurement.v1. Never authorizes native mutation.
Structural checks do not authenticate native source or confer physical admission.
"""
import json
import math
import re
from collections import Counter

CAP = 524288
SCHEMA = "GP020Measurement.v1"
LAYOUT = "UE5.8.1-56057345-Chaos.FShapeFilterData.Block64.Overlap64.Channel.Mask.Flags"
BASE = "09bf7017698135c756debcf22ecaec7b0eaec26d"
WORLD = re.compile(r"/Game/__PWGv3_Tester01_B001/UEDPIE_[0-9]{1,4}_L_NativeReference\.L_NativeReference")
RIG_WORLD = re.compile(r"/Game/__PWGv3_Tester02_RIG_M0_R02/UEDPIE_[0-9]{1,4}_L_RigNativeReference\.L_RigNativeReference")
HEX = re.compile(r"[0-9a-f]{16}")
TOKEN = re.compile(r"[A-Za-z0-9_-]{1,64}")
def req(ok, why):
    if not ok:
        raise ValueError(why)
def finite(v):
    return type(v) in (int,float) and math.isfinite(v)
def vec(v,n):
    return type(v) is list and len(v)==n and all(finite(x) for x in v)
def typed_bool(v):
    return type(v) is bool
def load(raw):
    req(type(raw) in (bytes,str),"raw receipt required")
    if type(raw) is str: raw=raw.encode("utf-8")
    req(len(raw)<=CAP,"UTF8 receipt cap")
    def unique(items):
        d={}
        for k,v in items:
            req(k not in d,"duplicate JSON key")
            d[k]=v
        return d
    def constant(s): raise ValueError("nonfinite JSON constant")
    p=json.loads(raw,object_pairs_hook=unique,parse_constant=constant)
    req(type(p) is dict,"object receipt")
    return p
def frame(t):
    req(type(t) is dict and vec(t.get("translation_cm"),3) and vec(t.get("rotation_xyzw"),4)
        and vec(t.get("scale"),3),"invalid frame")
    x,y,z,w=t["rotation_xyzw"]
    req(abs(math.hypot(x,y,z,w)-1)<=1e-6 and all(abs(v-1)<=1e-6 for v in t["scale"]),"rigid proper quaternion/scale")
    return {"originCm":t["translation_cm"],"axes":[
        [1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w)],
        [2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w)],
        [2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y)]],"uniformScale":1}
def mask(v):
    req(type(v) is str and HEX.fullmatch(v) is not None,"exact fixed-width uint64 mask")
    return int(v,16)
def validate(p, expected):
    req(p.get("schema")==SCHEMA and p.get("status")=="PARTIAL_OR_BLOCKED","exact diagnostic-only receipt")
    req(all(p.get(k) is False for k in ("admission","force_free_proven","solver_time_verified")),"no physics admission")
    req(p.get("solver_time_s") is None and p.get("solver_dt_s") is None,"GT must not invent clock")
    req(p.get("scope")=="GT_SCENE_READ_SNAPSHOT_NOT_SOLVER_STEP" and p.get("coherence")=="NONCOHERENT_GROUPS_NO_SOLVER_STEP","phase")
    req(p.get("filter_layout")==LAYOUT and p.get("expected_native_baseline")==BASE,"layout/baseline pin")
    req(p.get("actual_engine_cl")==56057345 and p.get("expected_engine_cl")==56057345,"engine")
    # Expected is independently supplied from a reviewed Tester launch/fixture manifest.
    req(set(expected)=={"mode","run","nonce","world","role"},"expected fixture identity")
    req(p.get("role")=="authority_sp" and p.get("mode") in ("RIG","PENDULUM"),"current scoped fixture")
    req(all(p.get(k)==v for k,v in expected.items()),"identity mismatch")
    world_pattern=RIG_WORLD if p["mode"]=="RIG" else WORLD
    req(world_pattern.fullmatch(p["world"]) is not None and all(type(p[k]) is str and TOKEN.fullmatch(p[k]) for k in ("run","nonce")),"fixture")
    req(type(p.get("gt_frame")) is str and re.fullmatch(r"[0-9]{1,20}",p["gt_frame"]) is not None,"external frame metadata")
    issues=p.get("issues")
    req(type(issues) is list and 0<len(issues)<=128 and all(type(x) is str and x for x in issues),"explicit missing evidence")
    bodies=p.get("bodies");components=p.get("components");joints=p.get("constraints")
    req(type(bodies) is list and len(bodies)<=64 and type(components) is list and len(components)<=64 and type(joints) is list and len(joints)<=22,"row caps")
    ids=set();components_by_path={};handle_ids=Counter();required={"rod","payload"} if p["mode"]=="PENDULUM" else set()
    for c in components:
        req(type(c) is dict and type(c.get("path")) is str and c["path"].startswith(p["world"]+":PersistentLevel.") and c["path"] not in components_by_path,"component identity")
        components_by_path[c["path"]]=c
    shape_total=0
    for b in bodies:
        req(type(b) is dict and type(b.get("id")) is str and b["id"] and b["id"] not in ids,"duplicate body logical ID")
        ids.add(b["id"])
    shape_keys=set()
    for b in bodies:
        req(b.get("component") in components_by_path and typed_bool(b.get("valid_body")) and typed_bool(b.get("original_instance_present")),"body identity/state")
        if "component_response64" in b:
            a=b["component_response64"]
            req(type(a) is list and len(a)==64 and all(type(x) is int and x in (0,1,2) for x in a),"typed 64 configured responses")
        numeric=("mass_kg","principal_inertia_kg_cm2","mass_world","mass_local","body_world","linear_velocity_cm_s","angular_velocity_rad_s","shapes")
        if not b["valid_body"]:
            req(not any(k in b for k in numeric),"invalid body numeric defaults")
            continue
        actor=b.get("snapshot_handle_id")
        if actor is not None:
            req(type(actor) is str and re.fullmatch(r"h[0-9]{1,3}",actor),"receipt-local physical identity")
            handle_ids[actor]+=1
        if b.get("measurement_gap"):
            req(not any(k in b for k in numeric),"aliased body numeric defaults")
            continue
        # A partial invalid owner receipt may omit all physical values; deny
        # malformed present values, do not manufacture them.
        if "mass_kg" in b:
            req(b["mass_kg"] is None or finite(b["mass_kg"]),"mass")
        for k in ("principal_inertia_kg_cm2","linear_velocity_cm_s","angular_velocity_rad_s"):
            if k in b:req(vec(b[k],3),"native numeric vector "+k)
        for k in ("mass_world","mass_local","body_world"):
            if k in b:frame(b[k])
        if "shapes" not in b:continue
        shapes=b["shapes"]
        req(type(shapes) is list and len(shapes)<=(8 if b.get("bone") not in (None,"None","") else 64),"per body shape cap")
        shape_total+=len(shapes);req(shape_total<=256,"total shape cap")
        for i,s in enumerate(shapes):
            req(type(s.get("index")) is int and s["index"]==i and s.get("actual_actor_id")==actor and actor is not None,"shape index/actual actor")
            key=(actor,i);req(key not in shape_keys,"duplicate actual shape row");shape_keys.add(key)
            owner=s.get("original_body_id")
            req(type(owner) is str and (owner=="" or owner in ids),"original owner ID")
            if "block_mask64" not in s:continue
            block,overlap=mask(s["block_mask64"]),mask(s["overlap_mask64"])
            ch=s.get("object_channel")
            req(type(ch) is int and 0<=ch<64 and mask(s["channel_mask64"])==1<<ch and block&overlap==0,"actual filter channel/masks")
            req(all(typed_bool(s.get(k)) for k in ("simulation_shape","query_shape","filter_valid","sim_filter_valid")),"typed actual shape flags")
            req(type(s.get("filter_flags")) is int and 0<=s["filter_flags"]<=0xffffffff and type(s.get("mask_filter")) is int and 0<=s["mask_filter"]<=255,"actual filter flags")
    ji=set()
    for j in joints:
        req(type(j) is dict and type(j.get("id")) is str and j["id"] not in ji,"joint identity")
        ji.add(j["id"])
        req(j.get("force_step_verified") is False or j.get("force_step_verified") is None,"no force-step claim")
    return {"status":"STRUCTURAL_PARTIAL_ONLY","body_rows":len(bodies),"shape_rows":shape_total,"joint_rows":len(joints),
            "aliased_actor_ids":sorted(k for k,v in handle_ids.items() if v>1),"required_missing":sorted(required-ids),
            "solver_time_verified":False,"admission":False}

def measured(value,source):
    return {"status":"MEASURED","value":value,"source":source}
def unavailable(reason,source):
    return {"status":"UNAVAILABLE","value":None,"reason":reason,"source":source}
def na(reason,source):
    return {"status":"NOT_APPLICABLE","value":None,"reason":reason,"source":source}
def maybe(row,key,check,source):
    v=row.get(key)
    return measured(v,source) if check(v) else unavailable("not present or not valid in native receipt",source)
def safe_frame(row,key,source):
    try:return measured(frame(row[key]),source)
    except (ValueError,KeyError,TypeError):return unavailable("rigid frame unavailable",source)
def normalize_rig(p,spec,expected,rig_expected):
    """Build the RIG view from partial native receipt, never manufacture binding or live pair/force.
    Caller must independently check native launch attestation and compare exact fixture identity.
    rig_expected is the independently pinned RIG oracle expected scope/identity/binding.
    """
    validate(p,expected)
    req(p["mode"]=="RIG" and rig_expected["scope"] in ("M0","M1"),"only read-only rig stages")
    ident=rig_expected["identity"];binding=rig_expected["binding"]
    req(ident["run"]==p["run"] and ident["nonce"]==p["nonce"] and ident["role"]==p["role"] and ident["engineCL"]==p["actual_engine_cl"],"independent RIG identity link")
    req(binding["componentOwnerId"]==ident["pawnId"],"expected owner")
    # Binding comes from independent receipt, but must corroborate actual raw paths.
    for field,key in [("mesh","mesh"),("skeleton","skeleton"),("physicsAsset","physics_asset"),("animationClass","animation_class")]:
        req(p.get(key)==binding[field]==spec["assets"][field],"native binding "+key)
    req(p.get("mesh_template_verified")==spec["assets"]["meshTemplate"],"actual template lineage")
    req(type(p.get("pawn")) is str and p["pawn"].startswith(p["world"]+":PersistentLevel.BP_SirrohCharacter_C_"),"actual pawn")
    req(type(p.get("mesh_component")) is str and p["mesh_component"].startswith(p["pawn"]+"."),"mesh owner path")
    # No claim that an opaque world/pawn token identifies actual paths without
    # fixture supplied exact mapping. Require explicit mapping separate from oracle.
    req(rig_expected.get("native_paths")=={"world":p["world"],"pawn":p["pawn"],"mesh_component":p["mesh_component"]},"independent native path binding")
    src="GT external scene read; GP020Measurement.v1"
    js="separate GT joint proxy read; not PT"
    raw={b["id"]:b for b in p["bodies"]};out=[]
    required={b["bone"] for b in spec["bodyIds"]}
    req(set(raw)<=required|{"capsule"},"unexpected rig logical ID")
    component_rows={c["path"]:c for c in p["components"]}
    req(p["mesh_component"] in component_rows and component_rows[p["mesh_component"]].get("owner")==p["pawn"],"actual mesh component owner")
    counts=Counter(b["snapshot_handle_id"] for b in raw.values() if b.get("snapshot_handle_id"))
    for specbody in spec["bodyIds"]:
        bone,setup=specbody["bone"],specbody["setup"];b=raw.get(bone,{})
        setup_path=spec["assets"]["physicsAsset"]+":"+setup
        if b:
            req(b.get("bone")==bone and b.get("component")==p["mesh_component"],"live bone binding")
            if b.get("original_body_setup"):req(b["original_body_setup"]==setup_path,"exact body setup identity")
        present=b.get("original_instance_present") is True
        original_proven=(present and b.get("body_instance_id")==bone and
                         b.get("original_component_matches") is True and
                         b.get("original_body_setup")==setup_path)
        handle=b.get("snapshot_handle_id")
        live=(original_proven and b.get("original_handle_present") is True and
              b.get("valid_body") is True and b.get("welded") is False and
              b.get("weld_root_id")==bone and type(handle) is str and counts[handle]==1 and
              not b.get("measurement_gap") and "mass_kg" in b)
        # Missing row = NOT_RUN/UNKNOWN; ABSENT only on actual typed no-instance
        # and no valid body observation. Welded/aliased handle is not absent.
        if not b: state="UNKNOWN"
        elif not present and b.get("valid_body") is False: state="ABSENT"
        elif live: state=b.get("native_external_state","UNKNOWN")
        elif b.get("valid_body") is False: state="INVALID"
        else: state="UNKNOWN"
        if state not in ("SIMULATED","SLEEPING","KINEMATIC","INVALID","ABSENT"):state="UNKNOWN"
        valid=live and state in ("KINEMATIC","SIMULATED","SLEEPING")
        u=lambda why:unavailable(why,src) if b else {"status":"NOT_RUN","value":None,"reason":"no raw body row","source":src}
        row={"bone":bone,"setup":setup,"state":state,
             "actorId":measured(handle,src) if valid else u("actual independent actor unproved"),
             "bodyInstanceId":measured("bi:"+bone,src) if original_proven else u("original instance binding unproved"),
             "weldParentId":na("PROVEN_NO_WELD",src) if original_proven and b.get("welded") is False else u("weld root unknown or not normalized"),
             "rawOwnership":{"rowObserved":bool(b),"originalInstancePresent":b.get("original_instance_present"),
                             "actualHandleId":handle,"welded":b.get("welded"),"weldRootId":b.get("weld_root_id"),
                             "measurementGap":b.get("measurement_gap"),"handleAlias":type(handle) is str and counts[handle]>1},
             "massKg":maybe(b,"mass_kg",lambda x:valid and finite(x) and x>0,src),
             "principalInertiaKgCm2":maybe(b,"principal_inertia_kg_cm2",lambda x:valid and vec(x,3) and min(x)>0,src),
             "massFrameWorld":safe_frame(b,"mass_world",src) if valid else u("body state unproved"),
             "bodyFrameWorld":safe_frame(b,"body_world",src) if valid else u("body state unproved"),
             "linearVelocityCmS":maybe(b,"linear_velocity_cm_s",lambda x:valid and vec(x,3),src),
             "angularVelocityRadS":maybe(b,"angular_velocity_rad_s",lambda x:valid and vec(x,3),src),
             "profile":maybe(b,"body_profile",lambda x:original_proven and type(x) is str and bool(x),src),
             "physicalProperties":u("effective DOF/damping complete mapping not verified"),
             "shapes":u("native raw shape rows preserved; exact dimensions/material/normalized filter view incomplete")}
        out.append(row)
    # Live constraint endpoints, active state and timing not proven. Preserve
    # source data in raw receipt, do not infer active from nonbroken handle.
    rawj={j["id"]:j for j in p["constraints"]};jrows=[]
    req(set(rawj)<={j["template"] for j in spec["constraintIds"]},"unexpected rig joint logical ID")
    for specj in spec["constraintIds"]:
        j=rawj.get(specj["template"],{})
        if j: req(j.get("joint_name")==specj["jointName"] and j.get("bone_a")==specj["child"] and j.get("bone_b")==specj["parent"],"joint configured identity")
        jr={**specj,"state":"UNKNOWN"}
        for k in ("instanceId","actualActorIds","childLocalFrame","parentLocalFrame","profile","limits","disableCollision","drives","solverFlags","appliedReaction"):
            jr[k]=unavailable("effective live endpoint/phase or normalized field not proven",js)
        jrows.append(jr)
    bones=[b["bone"] for b in spec["bodyIds"]]
    return {"schema":"GP020-RIG-NORMALIZED-DIAGNOSTIC-v1","scope":rig_expected["scope"],
            "identity":ident,"binding":binding,"solverAdmission":False,
            "timing":{"phase":"GT_SNAPSHOT","sequence":int(p["gt_frame"]),"resim":None,"solverFrame":None,"substep":None,"solverDtS":None,
                      "solverTimeS":None,"phaseEvidenceSha256":None,"coherence":"NONCOHERENT"},
            "overflow":("ISSUE_CAP_REACHED" in p["issues"]),"droppedSamples":0,
            "missingRawBodies":sorted(required-set(raw)),"missingRawConstraints":sorted({j["template"] for j in spec["constraintIds"]}-set(rawj)),
            "bodies":out,"constraints":jrows,"pairDecisions":[{"a":a,"b":b,"decision":"UNKNOWN","source":"asset policy not live pair suppression"} for i,a in enumerate(bones) for b in bones[i+1:]],
            "capsule":{"separate":True,"actorId":None,"state":unavailable("capsule effective ownership not normalized",src)},
            "contacts":unavailable("solver contacts not observed",src),"pose":unavailable("presentation pose phase separate",src),
            "action":unavailable("M2/M3 not authorized",src)}
