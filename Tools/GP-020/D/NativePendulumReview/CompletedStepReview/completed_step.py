"""Portable verification of a proposed source-backed single-integration Chaos
clock observer. Does not observe physics, register native delegates, run UE or
grant force-free calibration. Synthetic records are not native evidence.
"""
import hashlib
import json
import math
import re

SCHEMA="GP020.CompletedStepReview.v1"
SOURCE="fd4babbb48126a16336de46900845f70f8530acc3afa210117f658252e765525"
EVOLUTION="c4095c6681f4480a1141de4e05a692a3977b5445e64608d9d7eb0bf3d301e42a"
PHASES=("PRE_SIMULATE","PRE_INTEGRATE","POST_INTEGRATE","POST_SOLVE","PRE_BUFFER","POST_ADVANCE")
ROLES=("rod","payload")
MAX_UPDATES=4096
MAX_BYTES=16*1024*1024
TOKEN=re.compile(r"[A-Za-z0-9_-]{1,64}")

def require(ok,why):
    if not ok:
        raise ValueError(why)
def finite(v):
    try:
        return type(v) in (float,int) and math.isfinite(v)
    except OverflowError:
        return False
def integer(v):
    return type(v) is int and 0<=v<=2147483647
def near(a,b):
    # FReal is represented as double in this proposed schema; source and
    # actual native serialization precision must be proved separately.
    # No tolerance in interval coverage inequality or settings equality.
    return finite(a) and finite(b) and abs(a-b)<=max(1e-12,8*math.ulp(float(a)),8*math.ulp(float(b)))
def vector(v):
    return type(v) is list and len(v)==3 and all(finite(x) for x in v)
def token(v):
    return type(v) is str and TOKEN.fullmatch(v) is not None
def strict_load(raw):
    require(type(raw) in (str,bytes),"raw observer packet")
    if type(raw) is str:raw=raw.encode("utf-8")
    require(len(raw)<=MAX_BYTES,"observer byte cap")
    def pairs(xs):
        d={}
        for k,v in xs:
            require(k not in d,"duplicate JSON key")
            d[k]=v
        return d
    def constant(x):raise ValueError("nonfinite JSON constant")
    p=json.loads(raw,object_pairs_hook=pairs,parse_constant=constant)
    require(type(p) is dict,"observer object")
    return p
def body_read(event,expected_ids):
    bodies=event.get("bodies")
    require(type(bodies) is list and len(bodies)==2,"actual paired PT body count")
    result={}
    for index,x in enumerate(bodies):
        require(type(x) is dict and x.get("role")==ROLES[index],"ordered exact role")
        role=x["role"]
        require(x.get("body_token")==expected_ids[role],"body incarnation mismatch")
        require(x.get("valid") is True and x.get("original_owner_verified") is True and x.get("same_solver_verified") is True,"body lifetime/owner unproved")
        require(x.get("state")=="DYNAMIC" and x.get("disabled") is False,"body not active dynamic")
        require(vector(x.get("v_cm_s")) and vector(x.get("w_rad_s")),"invalid PT velocity")
        result[role]=(x["v_cm_s"],x["w_rad_s"])
    return result

def validate(raw,expected):
    """Expected identity must be independently attested by a future Tester,
    not copied from the packet. Even a valid packet proves only interval math
    under its source/observer assumptions, never authenticity or isolation.
    """
    p=strict_load(raw)
    require(p.get("schema")==SCHEMA and p.get("engine_cl")==56057345 and p.get("solver_source_sha256")==SOURCE
            and p.get("evolution_source_sha256")==EVOLUTION,"exact source/layout")
    require(set(expected)=={"run","nonce","world","solver_token","body_tokens"},"independent expected identity")
    for k in ("run","nonce","solver_token"):
        require(token(expected[k]) and p.get(k)==expected[k],"observer identity "+k)
    world=expected["world"]
    require(type(world) is str and re.fullmatch(r"/Game/__PWGv3_Tester01_B001/UEDPIE_[0-9]{1,4}_L_NativeReference\.L_NativeReference",world)
            and p.get("world")==world and p.get("role")=="authority_sp","exact neutral standalone world")
    ids=expected["body_tokens"]
    require(type(ids) is dict and set(ids)==set(ROLES) and all(token(x) for x in ids.values()) and len(set(ids.values()))==2,"independent distinct body tokens")
    require(p.get("body_tokens")==ids,"packet body identity")
    require(p.get("observation_only") is True and p.get("source_phase")=="PT_POST_ADVANCE_BUFFERED"
            and p.get("force_free_proven") is False and p.get("admission") is False,"clock only, not calibration")
    require(type(p.get("dropped_events")) is int and p["dropped_events"]==0 and p.get("overflow") is False
            and p.get("teardown_invalidated") is False and p.get("settings_change_observed") is False,"loss or lifecycle")
    updates=p.get("updates")
    require(type(updates) is list and 1<=len(updates)<=MAX_UPDATES,"bounded complete update segment")
    # Current proposal only supports non-async-result mode. Actual scheduler
    # quiescence / no concurrent settings writers remains external evidence.
    require(p.get("async_results") is False,"async results unsupported")
    next_sequence=0;prev_frame=None;prev_end=None;stable_settings=None;stable_threading=None
    samples=[];elapsed=0.
    for u in updates:
        require(type(u) is dict and integer(u.get("sequence")),"update sequence")
        seq=u["sequence"]
        require(seq==next_sequence,"skipped/duplicate update or truncated prefix")
        next_sequence=seq+1
        events=u.get("events")
        # No cherry picking substeps. Each expected callback must have occurred
        # exactly once in order, and the final native buffer event observed.
        require(type(events) is list and len(events)==len(PHASES) and
                all(type(x) is dict for x in events) and tuple(x.get("phase") for x in events)==PHASES,
                "not exactly one ordered completed integration")
        begin=events[0];end=events[-1]
        f=begin.get("frame");t=begin.get("time_s");dt=begin.get("outer_dt_s")
        require(integer(f) and f<2147483647 and finite(t) and t>=0 and finite(dt) and dt>0,"invalid begin/frame/dt")
        mn=begin.get("min_dt_s");mx=begin.get("max_dt_s");steps=begin.get("max_substeps")
        require(finite(mn) and mn>=0 and finite(mx) and type(steps) is int and steps>=1,"invalid source settings")
        settings=(mn,mx,steps)
        if stable_settings is None:stable_settings=settings
        require(settings==stable_settings,"changed settings within segment")
        # Source local loop: TimeRemaining > MinDeltaTime, DeltaTime=min
        # (TimeRemaining,MaxDeltaTime) when positive max. If max is positive
        # and outer dt exceeds it, a single observed callback does NOT prove
        # full coverage: could be clipped or a small dropped remainder.
        require(dt>mn and (mx<=0 or dt<=mx),"outer interval not one full executed integration")
        if prev_frame is not None:
            require(f==prev_frame+1 and near(t,prev_end),"noncontiguous solver frame/time")
        t_end=end.get("time_s")
        require(finite(t_end) and t_end>t and near(t_end,t+dt),"completed solver time mismatch")
        for i,event in enumerate(events):
            threading=event.get("threading_mode")
            require(event.get("async_results") is False and threading in ("SingleThread","TaskGraph"),"unsupported actual solver scheduling")
            if stable_threading is None:stable_threading=threading
            require(threading==stable_threading,"threading mode drift")
            require(event.get("solver_token")==expected["solver_token"] and event.get("resim") is False,"wrong solver or resim")
            require(type(event.get("outer_dt_s")) in (float,int) and event["outer_dt_s"]==dt,"outer dt drift")
            require(finite(event.get("min_dt_s")) and finite(event.get("max_dt_s")) and
                    type(event.get("max_substeps")) is int and
                    (event["min_dt_s"],event["max_dt_s"],event["max_substeps"])==settings,"phase settings drift")
            require(integer(event.get("frame")) and event["frame"]==(f if i<4 else f+1),"callback frame phase")
            require(near(event.get("time_s"),t if i<4 else t_end),"callback time phase")
        # PRE_BUFFER and POST_ADVANCE bracket result buffering. Identical
        # PT velocities/identity are required, not external interpolated values.
        pre=body_read(events[-2],ids);post=body_read(end,ids)
        require(pre==post,"body velocity changed during result buffering")
        elapsed+=float(dt)
        samples.append({"sequence":seq,"startFrame":f,"endFrame":f+1,"startSolverTimeS":t,"endSolverTimeS":t_end,
                        "executedDtS":dt,"elapsedIntegrationS":elapsed,
                        "bodyVelocities":{role:{"linearCmS":post[role][0],"angularRadS":post[role][1]} for role in ROLES}})
        prev_frame=f;prev_end=t_end
    return {"status":"SOURCE_CONDITIONED_SINGLE_INTEGRATION_INTERVALS_ONLY","samples":samples,
            "completedIntervals":len(samples),"elapsedIntegrationS":elapsed,
            "nativeAttestationVerified":False,"forceFreeProven":False,"isolationProven":False,
            "calibratedDamping":None,"admission":False}

def validate_native_packet(raw, expected, target, expected_sha256, *, require_force_contact=False, expected_anchor_token=None):
    """Check a detached native-format packet against a separately obtained
    target and raw evidence hash. This checks packet consistency, NOT
    authenticity of the native callbacks or independent runtime evidence.
    The caller must attest the binary, fixture and lifecycle independently.
    """
    require(type(raw) is bytes,"exact native UTF-8 bytes required")
    require(type(target) is int and 1<=target<=256,"independent native target")
    require(type(expected_sha256) is str and re.fullmatch(r"[a-f0-9]{64}",expected_sha256)
            and hashlib.sha256(raw).hexdigest()==expected_sha256,"native raw hash mismatch")
    p=strict_load(raw)
    for k in ("scene_hooks_detached","solver_delegates_detached","callback_destroyed"):
        require(p.get(k) is True,"missing lifecycle marker "+k)
    require(type(p.get("recorded_updates")) is int and p["recorded_updates"]==target,"native target mismatch")
    result=validate(raw,expected)
    require(result["completedIntervals"]==target,"truncated or excessive native segment")
    result["nativePacketConsistencyChecked"]=True
    result["rawSha256"]=expected_sha256
    keys=("force_contact_schema","force_contact_witness","contact_absence_proven","force_writer_closure_proven")
    joint_present=any(k in p for k in ("joint_witness_schema","anchor_token"))
    if require_force_contact or joint_present or expected_anchor_token is not None or any(k in p for k in keys):
        require(p.get("control_hooks_detached") is True and p.get("one_shot_controller") is True,
                "missing actual control hook closure marker")
        result["forceContactWitness"]=validate_force_contact(p,expected,result["samples"],expected_anchor_token)
    return result

# Optional only for older clock-only receipts. A new integrated native
# candidate must call validate_native_packet(..., require_force_contact=True).
# A structurally valid raw witness remains partial evidence, not force-free
# admission. An incomplete view is represented as incomplete, never zeros.
FORCE_SCHEMA="GP020.ForceContactWitness.v1"
INPUT_VECS=("v_cm_s","w_rad_s","acceleration_cm_s2","angular_acceleration_rad_s2",
            "linear_impulse_velocity_cm_s","angular_impulse_velocity_rad_s")
INPUT_NUMS=("linear_drag","angular_drag","max_linear_speed_sq","max_angular_speed_sq")
INPUT_BOOLS=("gravity_enabled","gyro_enabled")
LIST_COUNTS=("expected_slots","visited_slots","null_slots","invalid_slots","rod_foreign",
             "payload_foreign","rod_payload","other","enabled_target_entries","active_target_points")

def witness_inputs(rows,phase,frame,ids):
    require(type(rows) is list and len(rows)==2,"force input pair count")
    for role,x in zip(ROLES,rows):
        require(type(x) is dict and x.get("role")==role and type(x.get("valid")) is bool,"force input identity")
        if not x["valid"]:
            require(set(x)=={"role","valid"},"invalid input must not fabricate fields")
            continue
        extra=("saved_pre_v_cm_s","saved_pre_w_rad_s") if phase=="POST_INTEGRATE" else ()
        keys={"role","valid","body_token","frame","phase",*INPUT_VECS,*INPUT_NUMS,*INPUT_BOOLS,*extra}
        require(set(x)==keys and x.get("body_token")==ids[role] and integer(x.get("frame"))
                and x["frame"]==frame and x.get("phase")==phase,"wrong input phase/frame/identity")
        require(all(vector(x[k]) for k in (*INPUT_VECS,*extra)),"force input vector")
        require(all(finite(x[k]) for k in INPUT_NUMS) and all(type(x[k]) is bool for k in INPUT_BOOLS),"force input scalar")
    return rows

def witness_list(x):
    require(type(x) is dict and set(x)=={*LIST_COUNTS,"max_target_raw_component","overflow","complete_view"},"contact view fields")
    require(all(integer(x[k]) for k in LIST_COUNTS) and type(x["overflow"]) is bool and type(x["complete_view"]) is bool,"contact view counts")
    expected=x["expected_slots"];visited=x["visited_slots"]
    require(visited<=min(expected,4096),"contact slot cap")
    if expected>4096:
        require(x["overflow"] and visited==0,"oversize view must not scan prefix")
    if not x["overflow"]:
        require(visited==expected,"incomplete scan without overflow")
    target=x["rod_foreign"]+x["payload_foreign"]+x["rod_payload"]
    require(target+x["other"]+x["null_slots"]+x["invalid_slots"]==visited,"contact roster accounting")
    require(x["enabled_target_entries"]<=target and x["active_target_points"]<=64*x["enabled_target_entries"],"contact active points accounting")
    raw=x["max_target_raw_component"]
    require(finite(raw) and raw>=0 and (target>0 or raw==0),"contact raw maximum")
    complete=not x["overflow"] and visited==expected and x["null_slots"]==0 and x["invalid_slots"]==0
    require(x["complete_view"] is complete,"misclaimed complete contact view")
    return complete,target

def validate_force_contact(p,expected,samples,expected_anchor_token=None):
    require(p.get("force_contact_schema")==FORCE_SCHEMA and p.get("contact_absence_proven") is False
            and p.get("force_writer_closure_proven") is False,"force/contact scope")
    rows=p.get("force_contact_witness")
    require(type(rows) is list and len(rows)==len(samples),"force/contact must cover exact clock window")
    joint_present=any(k in p for k in ("joint_witness_schema","anchor_token"))
    with_joints=joint_present or expected_anchor_token is not None
    if with_joints:
        require(token(expected_anchor_token) and expected_anchor_token not in expected["body_tokens"].values()
                and p.get("anchor_token")==expected_anchor_token and p.get("joint_witness_schema")=="GP020.JointPostSolveWitness.v1",
                "independent original anchor token and joint schema")
    stats={"observedUpdates":len(rows),"validInputRows":0,"missingInputRows":0,
           "completePostSolveViews":0,"incompletePostSolveViews":0,
           "targetCandidateUpdates":0,"savedPreVelocityMismatchRows":0,
           "contactAbsenceProven":False,"forceWriterClosureProven":False,
           "forceFreeProven":False,"admission":False,"nativeAttestationVerified":False}
    if with_joints:
        stats["jointPostSolve"]={"boundPairUpdates":0,"missingPairUpdates":0,"disabledOrBrokenUpdates":0,
                                "collisionEnabledUpdates":0,"currentStepWriterProven":False}
    for row,sample in zip(rows,samples):
        frame=sample["startFrame"]
        keys={"sequence","frame","pre_integrate","post_integrate","post_solve"}
        if with_joints:keys.add("joint_post_solve")
        require(type(row) is dict and set(row)==keys
                and integer(row.get("sequence")) and row["sequence"]==sample["sequence"]
                and integer(row.get("frame")) and row["frame"]==frame,"force/contact clock association")
        pre=witness_inputs(row["pre_integrate"],"PRE_INTEGRATE",frame,expected["body_tokens"])
        post=witness_inputs(row["post_integrate"],"POST_INTEGRATE",frame,expected["body_tokens"])
        for x,y in zip(pre,post):
            stats["validInputRows"]+=int(x["valid"])+int(y["valid"])
            stats["missingInputRows"]+=int(not x["valid"])+int(not y["valid"])
            if x["valid"] and y["valid"] and (x["v_cm_s"]!=y["saved_pre_v_cm_s"] or x["w_rad_s"]!=y["saved_pre_w_rad_s"]):
                stats["savedPreVelocityMismatchRows"]+=1
        if with_joints:
            j=validate_joint_postsolve(row["joint_post_solve"],frame,expected["body_tokens"],expected_anchor_token)
            for k,v in j.items():stats["jointPostSolve"][k]+=v
        c=row["post_solve"]
        require(type(c) is dict and type(c.get("original_pins_verified")) is bool and type(c.get("complete_views")) is bool
                and c.get("isolation_proven") is False,"postsolve witness scope")
        if not c["original_pins_verified"]:
            require(set(c)=={"original_pins_verified","complete_views","isolation_proven"} and c["complete_views"] is False,
                    "unbound contact view must not fabricate fields")
            stats["incompletePostSolveViews"]+=1
            continue
        require(set(c)=={"original_pins_verified","complete_views","isolation_proven","frame","allocator_epoch","ordinary","ccd"}
                and integer(c.get("frame")) and c["frame"]==frame and integer(c.get("allocator_epoch")),"postsolve clock association")
        ca,ta=witness_list(c["ordinary"]);cb,tb=witness_list(c["ccd"])
        require(c["complete_views"] is (ca and cb),"postsolve completeness mismatch")
        stats["completePostSolveViews"]+=int(ca and cb)
        stats["incompletePostSolveViews"]+=int(not(ca and cb))
        # Count updates, never add raw impulse magnitudes or deduplicate by
        # guess across the two allocator views.
        stats["targetCandidateUpdates"]+=int(bool(ta or tb))
    return stats

def validate_joint_postsolve(w,frame,ids,anchor):
    require(type(w) is dict and set(w)=={"complete_proxy_view","slots","visited","current_step_writer_proven","rows"} and
            type(w["complete_proxy_view"]) is bool and w["current_step_writer_proven"] is False,
            "joint scope and writer provenance")
    slots=w["slots"];visited=w["visited"];rows=w["rows"]
    require(integer(slots) and integer(visited) and visited<=min(slots,4096) and type(rows) is list,
            "joint proxy view accounting")
    if slots>4096:require(visited==0,"oversize joint list must not scan prefix")
    if not w["complete_proxy_view"]:
        require(not rows,"unbound pair must not fabricate physical rows")
        return {"boundPairUpdates":0,"missingPairUpdates":1,"disabledOrBrokenUpdates":0,"collisionEnabledUpdates":0}
    require(2<=slots<=4096 and visited==slots and len(rows)==2,"incomplete original joint proxy pair")
    bools=("enabled","broken","breaking","collision_enabled","linear_solver")
    vecs=("linear_solver_result_raw","angular_solver_result_raw")
    nums=("linear_violation_raw","angular_violation_raw")
    for x,name,other in zip(rows,("AnchorJoint","PayloadJoint"),(anchor,ids["payload"])):
        require(type(x) is dict and set(x)=={"id","a","b","frame",*bools,*vecs,*nums} and x["id"]==name
                and x["a"]==ids["rod"] and x["b"]==other and integer(x["frame"]) and x["frame"]==frame,
                "ordered exact joint association")
        require(all(type(x[k]) is bool for k in bools) and all(vector(x[k]) for k in vecs)
                and all(finite(x[k]) and x[k]>=0 for k in nums),"joint raw result types")
    return {"boundPairUpdates":1,"missingPairUpdates":0,
            "disabledOrBrokenUpdates":int(any(not x["enabled"] or x["broken"] or x["breaking"] for x in rows)),
            "collisionEnabledUpdates":int(any(x["collision_enabled"] for x in rows))}
