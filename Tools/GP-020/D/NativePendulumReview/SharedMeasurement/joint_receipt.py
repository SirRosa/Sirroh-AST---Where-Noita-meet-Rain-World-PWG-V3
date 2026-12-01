"""Receiver for the targeted B024 joint-read correction.
A verified row proves external native proxy endpoint binding and settings
only; no PT step, constraint reaction provenance, pair suppression or admission.
"""
from measurement_receipt import load, validate, frame, vec, finite, req
REQUIRED=("AnchorJoint","PayloadJoint")
MOTION=("linear_motion_raw","angular_motion_raw")
VECTOR=("native_proxy_angular_limits_raw_rad","last_published_force_raw","last_published_torque_raw",
        "linear_drive_target_cm","linear_drive_velocity_target_raw","angular_drive_velocity_target_raw",
        "linear_drive_stiffness_raw","linear_drive_damping_raw","linear_drive_max_force_raw",
        "angular_drive_stiffness_raw","angular_drive_damping_raw","angular_drive_max_torque_raw")
BOOLEAN=("broken","breaking","native_proxy_collision_enabled","projection_enabled",
         "mass_conditioning_enabled","shock_propagation_enabled","linear_joint_solver",
         "slerp_position_drive","slerp_velocity_drive","twist_position_drive","twist_velocity_drive",
         "swing_position_drive","swing_velocity_drive")
def check(p, expected, pair):
    validate(p,expected)
    req(p.get("mode")=="PENDULUM","wrong measurement mode")
    # Independent actor identity and roster verified separately from actual raw
    # native receipt. Do not copy the pair from raw and call it evidence.
    req(set(pair)=={"pendulum","payload"} and all(type(v) is str and v.startswith(p["world"]+":PersistentLevel.") for v in pair.values())
        and pair["pendulum"]!=pair["payload"] and p.get("pendulum")==pair["pendulum"] and p.get("payload")==pair["payload"],"exact independent pair")
    bodies={b["id"]:b for b in p["bodies"]};anchor=pair["pendulum"]+".Anchor"
    slots={"rod":pair["pendulum"]+".PhysicsRod","payload":pair["payload"]+".PullPushObject",anchor:anchor}
    handle_by_slot={}
    for id_,path in slots.items():
        b=bodies.get(id_,{})
        handle=b.get("snapshot_handle_id")
        if (b.get("component")==path and b.get("valid_body") is True and b.get("original_instance_present") is True
            and b.get("original_handle_present") is True and b.get("original_component_matches") is True
            and b.get("body_instance_id")==id_ and b.get("weld_root_id")==id_ and b.get("welded") is False
            and not b.get("measurement_gap") and type(handle) is str and handle
            and sum(x.get("snapshot_handle_id")==handle for x in bodies.values())==1):
            handle_by_slot[id_]=handle
    joints={j["id"]:j for j in p["constraints"]}
    req(set(joints)==set(REQUIRED),"exact two logical joints")
    result={}
    for jid,end in zip(REQUIRED,(anchor,"payload")):
        j=joints[jid]
        req(j.get("endpoint_a")=="rod" and j.get("endpoint_b")==end,"configured ordered endpoint identity")
        req(type(j.get("valid_joint_handle")) is bool,"typed native joint status")
        # Configured local frame is not an actual PT/mass-space frame.
        configured=[frame(j[k]) for k in ("instance_frame_a","instance_frame_b")]
        if not j["valid_joint_handle"]:
            req(j.get("native_endpoint_binding_verified") is not True and
                not any(k in j for k in ("native_proxy_frame_a","native_proxy_frame_b","last_published_force_raw","last_published_torque_raw")),
                "invalid native joint cannot carry fabricated proxy state")
            result[jid]={"status":"BLOCKED_FIELDS","configuredFrames":configured,
                         "legacySceneRelation":j.get("legacy_scene_relation"),"nativeHandlePresent":j.get("native_handle_present")}
            continue
        req(all(j.get(k) is True for k in ("native_handle_present","native_endpoint_binding_verified",
               "native_instance_userdata_matches","native_joint_solver_matches","native_endpoint_a_matches","native_endpoint_b_matches")),
            "native identity proof missing")
        req(j.get("instance_terminated") is False and j.get("legacy_scene_relation") in ("NULL","MATCH") and
            j.get("native_joint_read_lock")=="EXACT_FIXTURE_SCENE_EXTERNAL","native scene lock/handle")
        req("rod" in handle_by_slot and end in handle_by_slot and handle_by_slot["rod"]!=handle_by_slot[end]
            and j.get("native_endpoint_a_handle_id")==handle_by_slot["rod"] and
            j.get("native_endpoint_b_handle_id")==handle_by_slot[end],"native ordered body handle binding")
        req(j.get("force_step_verified") is False,"force cannot have actual step attestation")
        req(j.get("bone_a")=="None" and j.get("bone_b")=="None","unexpected skeletal endpoint")
        for k in BOOLEAN:req(type(j.get(k)) is bool,"typed native "+k)
        for k in MOTION:
            v=j.get(k);req(type(v) is list and len(v)==3 and all(type(x) is int and x in (0,1,2) for x in v),"native raw motion "+k)
        for k in VECTOR:req(vec(j.get(k),3),"finite native "+k)
        for k in ("native_proxy_linear_limit_cm","parent_inverse_mass_scale"):
            req(finite(j.get(k)),"finite native "+k)
        for k in ("linear_position_drive_enabled","linear_velocity_drive_enabled"):
            v=j.get(k);req(type(v) is list and len(v)==3 and all(type(x) is bool for x in v),"typed native drive "+k)
        for k in ("linear_drive_force_mode","angular_drive_force_mode"):
            req(type(j.get(k)) is int and j[k]>=0,"native force mode "+k)
        frames=[frame(j[k]) for k in ("native_proxy_frame_a","native_proxy_frame_b")]
        q=j.get("angular_drive_target_xyzw")
        req(vec(q,4),"finite raw target orientation")
        result[jid]={"status":"GT_PROXY_BOUND_BROKEN_OR_BREAKING" if j["broken"] or j["breaking"] else "GT_PROXY_BOUND_ONLY",
                     "actualEndpointHandles":[j["native_endpoint_a_handle_id"],j["native_endpoint_b_handle_id"]],
                     "legacySceneRelation":j["legacy_scene_relation"],"configuredFrames":configured,"nativeProxyFrames":frames,
                     "nativeProxyCollisionEnabled":j["native_proxy_collision_enabled"],
                     "linearMotionRaw":j["linear_motion_raw"],"angularMotionRaw":j["angular_motion_raw"],
                     "lastPublishedForceRaw":j["last_published_force_raw"],"lastPublishedTorqueRaw":j["last_published_torque_raw"],
                     "forceStepVerified":False}
    return {"status":"GT_JOINTS_BOUND_PARTIAL_ONLY" if all(v["status"]=="GT_PROXY_BOUND_ONLY" for v in result.values()) else "BLOCKED_OR_BROKEN_JOINTS",
            "joints":result,"clockVerified":False,"forceFreeProven":False,"solverPairSuppressionProven":False,"admission":False}

def evaluate(raw,expected,pair):
    return check(load(raw),expected,pair)
