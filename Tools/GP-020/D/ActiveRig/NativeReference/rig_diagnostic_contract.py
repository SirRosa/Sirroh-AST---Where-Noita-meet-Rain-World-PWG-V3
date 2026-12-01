"""Normalized offline RIG diagnostic contract oracle, not native reader or wire.
PENDULUM owns common capture. Adapter must explicitly normalize actual measured
values and missing reasons. Synthetic tests do not establish native capability.
"""
import math
import re
import authored_projection as a
import complete_reference as cr

def req(ok,why):
    if not ok: raise ValueError(why)
def finite(v):return a.number(v)
def vec(v,n):return a.vector(v,n)
def digest(v):return isinstance(v,str) and re.fullmatch(r"[a-f0-9]{64}",v) is not None
def token(v):return isinstance(v,str) and re.fullmatch(r"[A-Za-z0-9_.:-]{1,128}",v) is not None
def frame(v):
    a.frame_data(v);req(abs(v["uniformScale"]-1)<1e-6,"rigid frame must not hide scale")
    return v
def field(row,key,check):
    r=row[key]
    req(isinstance(r,dict) and r.get("status") in ("MEASURED","NOT_APPLICABLE","UNAVAILABLE","INVALID","NOT_RUN"),"typed field "+key)
    req(isinstance(r.get("source"),str) and bool(r["source"]),"source "+key)
    if r["status"]=="MEASURED":
        req("value" in r and check(r["value"]),"invalid measured "+key)
        return r["value"]
    req(r.get("value") is None and isinstance(r.get("reason"),str) and bool(r["reason"]),"missing value/reason "+key)
    return None

def filter_value(v):
    # Raw native filter layout must be independently identified; the oracle
    # never derives effective pair state from a component response mask.
    return (isinstance(v,dict) and type(v.get("objectType")) is int and 0<=v["objectType"]<64 and
        isinstance(v.get("responses"),list) and len(v["responses"])==64 and
        all(type(x) is int and x in (0,1,2) for x in v["responses"]) and
        isinstance(v.get("layout"),str) and bool(v["layout"]) and
        isinstance(v.get("queryWords"),list) and bool(v["queryWords"]) and
        isinstance(v.get("simulationWords"),list) and bool(v["simulationWords"]) and
        all(isinstance(x,str) and re.fullmatch(r"0x(?:[a-fA-F0-9]{8}|[a-fA-F0-9]{16})",x)
            for x in v["queryWords"]+v["simulationWords"]))

def validate(packet,spec,expected):
    req(packet["schema"]=="GP020-RIG-NORMALIZED-DIAGNOSTIC-v1" and packet["solverAdmission"] is False,"measurement only")
    req(packet["scope"] in ("M0","M1","M2","M3") and packet["scope"]==expected["scope"],"exact scenario")
    ident=packet["identity"]
    # expected is independently supplied by approved fixture, never from packet.
    req(set(expected["identity"])==set(ident) and ident==expected["identity"],"identity mismatch")
    req(ident["engineCL"]==spec["baseline"]["engineCL"] and digest(ident["candidateDllSha256"]) and
        ident["sourceCommit"]==expected["identity"]["sourceCommit"] and
        all(token(ident[k]) for k in ("run","nonce","worldId","pawnId","incarnation")),"identity fields")
    req(ident["role"] in ("authority_sp","listen_authority","client"),"role")
    if packet["scope"] in ("M2","M3"):req(ident["role"]!="authority_sp","MP scenario role")
    req(packet["binding"]==expected["binding"],"exact live binding")
    req(all(packet["binding"][k]==spec["assets"][k] for k in ("pawnClass","mesh","skeleton","physicsAsset","animationClass")),"whitelist")
    req(packet["binding"]["componentOwnerId"]==ident["pawnId"],"actual mesh owner")
    timing=packet["timing"]
    req(timing["phase"] in ("GT_SNAPSHOT","POST_SOLVE_PROVEN","PHASE_UNAVAILABLE"),"phase")
    req(type(timing["sequence"]) is int and timing["sequence"]>=0 and type(timing["resim"]) in (bool,type(None)),"sequence")
    if timing["phase"]=="POST_SOLVE_PROVEN":
        req(type(timing["solverFrame"]) is int and timing["solverFrame"]>=0 and type(timing["substep"]) is int and timing["substep"]>=0 and
            finite(timing["solverDtS"]) and timing["solverDtS"]>0 and finite(timing["solverTimeS"]) and timing["solverTimeS"]>=timing["solverDtS"] and
            type(timing["resim"]) is bool and digest(timing["phaseEvidenceSha256"]),"actual clock proof fields")
    else:req(all(timing[k] is None for k in ("solverFrame","substep","solverDtS","solverTimeS","phaseEvidenceSha256")),"GT must not invent solver time")
    req(type(packet["overflow"]) is bool and type(packet["droppedSamples"]) is int and packet["droppedSamples"]>=0,"bounded output status")
    bodies={b["bone"]:b for b in packet["bodies"]};body_spec={b["bone"]:b["setup"] for b in spec["bodyIds"]}
    req(len(bodies)==len(packet["bodies"])==23 and set(bodies)==set(body_spec),"body ID closure")
    unique=set();shape_ids=set();body_complete=0;aliases=[];missing=[]
    for name,b in bodies.items():
        req(b["setup"]==body_spec[name] and b["state"] in ("SIMULATED","SLEEPING","KINEMATIC","ABSENT","INVALID","UNKNOWN"),"body identity/state")
        actor=field(b,"actorId",token)
        weld=field(b,"weldParentId",token)
        # NOT_APPLICABLE explicitly means native check proved no weld.
        no_weld=b["weldParentId"]["status"]=="NOT_APPLICABLE" and b["weldParentId"]["reason"]=="PROVEN_NO_WELD"
        valid=b["state"] in ("SIMULATED","SLEEPING","KINEMATIC")
        if actor is not None:
            if actor in unique:aliases.append(name)
            unique.add(actor)
        if not valid:req(actor is None,"invalid body cannot claim actor identity")
        mass=field(b,"massKg",lambda x:finite(x) and x>0)
        principal=field(b,"principalInertiaKgCm2",lambda x:vec(x,3) and min(x)>0)
        mf=field(b,"massFrameWorld",lambda x:bool(frame(x)))
        bf=field(b,"bodyFrameWorld",lambda x:bool(frame(x)))
        lv=field(b,"linearVelocityCmS",lambda x:vec(x,3))
        av=field(b,"angularVelocityRadS",lambda x:vec(x,3))
        profile=field(b,"profile",lambda x:isinstance(x,str) and bool(x))
        props=field(b,"physicalProperties",lambda x:isinstance(x,dict) and type(x.get("gravity")) is bool and
             finite(x.get("linearDamping")) and x["linearDamping"]>=0 and finite(x.get("angularDamping")) and x["angularDamping"]>=0 and
             isinstance(x.get("dof"),str) and bool(x["dof"]))
        shapes=field(b,"shapes",lambda x:isinstance(x,list) and len(x)<=spec["bounds"]["maxShapeRecordsPerBody"])
        shapes_ok=shapes is not None and len(shapes)>0
        if shapes is not None:
            for s in shapes:
                req(token(s["id"]) and s["id"] not in shape_ids,"shape identity alias")
                shape_ids.add(s["id"])
                req(token(s["originalOwnerId"]) and token(s["actualActorId"]) and s["actualActorId"]==actor,"shape owner identity")
                req(s["geometryType"] in ("BOX","CAPSULE","SPHERE","CONVEX","OTHER_UNSUPPORTED"),"shape geometry")
                local=field(s,"localFrame",lambda x:bool(frame(x)))
                dims=field(s,"geometry",lambda x:isinstance(x,dict) and isinstance(x.get("kind"),str) and bool(x["kind"]) and
                    isinstance(x.get("dimensionsCm"),list) and len(x["dimensionsCm"])>0 and all(finite(v) and v>0 for v in x["dimensionsCm"]))
                filt=field(s,"effectiveFilter",filter_value)
                flags=field(s,"flags",lambda x:isinstance(x,dict) and type(x.get("query")) is bool and type(x.get("simulation")) is bool)
                material=field(s,"material",lambda x:isinstance(x,dict) and finite(x.get("friction")) and x["friction"]>=0 and finite(x.get("restitution")) and x["restitution"]>=0)
                bounds=field(s,"boundsWorldCm",lambda x:isinstance(x,dict) and vec(x.get("min"),3) and vec(x.get("max"),3) and all(lo<=hi for lo,hi in zip(x["min"],x["max"])))
                shapes_ok=shapes_ok and s["originalOwnerId"]==actor and s["geometryType"]!="OTHER_UNSUPPORTED" and all(v is not None for v in (local,dims,filt,flags,material,bounds))
        if not valid:req(all(v is None for v in (mass,principal,mf,bf,lv,av,shapes)),"invalid body cannot supply live numeric defaults")
        if valid and no_weld and actor is not None and shapes_ok and all(v is not None for v in (mass,principal,mf,bf,lv,av,profile,props)):
            body_complete+=1
        else:missing.append("body:"+name)
    joints={j["template"]:j for j in packet["constraints"]};j_spec={j["template"]:j for j in spec["constraintIds"]}
    req(len(joints)==len(packet["constraints"])==22 and set(joints)==set(j_spec),"constraint ID closure")
    joint_complete=0;instance_ids=set()
    for name,j in joints.items():
        o=j_spec[name];req(all(j[k]==o[k] for k in ("child","parent","jointName")),"joint endpoints")
        req(j["state"] in ("VALID_ACTIVE","VALID_INACTIVE","BROKEN","TERMINATED","ABSENT","UNKNOWN"),"constraint state")
        cid=field(j,"instanceId",token)
        if cid is not None:req(cid not in instance_ids,"duplicate live constraint");instance_ids.add(cid)
        endpoints=field(j,"actualActorIds",lambda x:isinstance(x,list) and len(x)==2 and all(token(v) for v in x))
        fa=field(j,"childLocalFrame",lambda x:bool(frame(x)));fb=field(j,"parentLocalFrame",lambda x:bool(frame(x)))
        profile=field(j,"profile",lambda x:isinstance(x,str) and bool(x))
        def limits(v):
            return isinstance(v,list) and len(v)==6 and {x["axis"] for x in v}=={"X","Y","Z","Swing1","Swing2","Twist"} and all(
                x["motion"] in ("FREE","LIMITED","LOCKED") and (finite(x["limit"]) and x["limit"]>=0 if x["motion"]=="LIMITED" else x["limit"] is None) and
                x["unit"]==("cm" if x["axis"] in ("X","Y","Z") else "rad") for x in v)
        lim=field(j,"limits",limits)
        disable=field(j,"disableCollision",lambda x:type(x) is bool)
        drives=field(j,"drives",lambda x:isinstance(x,dict) and bool(x.get("mode")) and isinstance(x.get("axes"),list) and len(x["axes"])==6 and
            {d["axis"] for d in x["axes"]}=={"X","Y","Z","Swing1","Swing2","Twist"} and all(type(d["enabled"]) is bool and isinstance(d.get("unitReceipt"),str) and bool(d["unitReceipt"]) and
            (all(finite(d[k]) for k in ("strength","damping","maxForce")) and min(d[k] for k in ("strength","damping","maxForce"))>=0 and "target" in d if d["enabled"] else True) for d in x["axes"]))
        expected_actors=[bodies[j[k]]["actorId"]["value"] for k in ("child","parent")]
        if endpoints is not None:req(endpoints==expected_actors and endpoints[0]!=endpoints[1],"live endpoints mismatch")
        if j["state"]=="VALID_ACTIVE" and all(v is not None for v in (cid,endpoints,fa,fb,profile,lim,disable,drives)):joint_complete+=1
        else:missing.append("constraint:"+name)
    pairs=packet["pairDecisions"];seen=set();pair_known=0
    for p in pairs:
        req(p["a"] in bodies and p["b"] in bodies and p["a"]!=p["b"],"pair identity")
        k=frozenset((p["a"],p["b"]));req(k not in seen,"duplicate pair");seen.add(k)
        req(p["decision"] in ("ALLOWED","BLOCKED","UNKNOWN") and isinstance(p["source"],str) and bool(p["source"]),"pair evidence")
        if p["decision"]!="UNKNOWN":pair_known+=1
    req(len(seen)==253,"full unordered pair receipt (UNKNOWN permitted)")
    capsule=packet["capsule"]
    req(capsule["separate"] is True and capsule["actorId"] not in unique,"capsule cannot alias skeletal body")
    cap=field(capsule,"state",lambda x:isinstance(x,dict) and finite(x.get("radiusCm")) and x["radiusCm"]>0 and
              finite(x.get("halfHeightCm")) and x["halfHeightCm"]>=x["radiusCm"] and bool(x.get("profile")) and
              type(x.get("simulation")) is bool and type(x.get("collisionEnabled")) is bool and bool(frame(x["worldFrame"])))
    contact=field(packet,"contacts",lambda x:isinstance(x,list) and len(x)<=spec["bounds"]["maxContactRecordsPerSnapshot"] and
                  all(c["bone"] in bodies and token(c["counterpartShapeId"]) and vec(c["pointCm"],3) and vec(c["normalWorld"],3) and abs(math.hypot(*c["normalWorld"])-1)<1e-6 and
                      finite(c["normalImpulseNs"]) and c["normalImpulseNs"]>=0 for c in x))
    # No generic active montage access: exact action values/phase remain
    # separate observations. M0/M1 can omit all action observations.
    pose=field(packet,"pose",lambda x:isinstance(x,dict) and set(x)==set(bodies) and all(bool(frame(f)) for f in x.values()))
    action=field(packet,"action",lambda x:isinstance(x,dict) and isinstance(x.get("mode"),str) and bool(x["mode"]) and
                 isinstance(x.get("profile"),str) and bool(x["profile"]) and x.get("rootMotionConsumedByObserver") is False)
    complete=body_complete==23 and joint_complete==22 and pair_known==253 and not aliases and cap is not None and not packet["overflow"] and packet["droppedSamples"]==0 and timing["phase"]!="PHASE_UNAVAILABLE"
    # This is normalized field completeness only; not scenario acceptance,
    # actual coherence proof, contact proof, MP parity, or live readiness.
    return {"bodyComplete":body_complete,"constraintComplete":joint_complete,"knownPairs":pair_known,
            "aliasBodies":aliases,"missing":missing,"parameterFieldsComplete":complete,
            "contactFieldMeasured":contact is not None,"poseFieldMeasured":pose is not None,"actionFieldMeasured":action is not None,
            "solverClockFieldsPresent":timing["phase"]=="POST_SOLVE_PROVEN","solverAdmission":False}
