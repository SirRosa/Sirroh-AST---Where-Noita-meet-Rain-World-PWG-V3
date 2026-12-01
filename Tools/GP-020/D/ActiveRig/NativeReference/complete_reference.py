"""DEC-017: independently check the combined measured authored reference.
No runtime eligibility; orientation gaps remain explicit.
"""
import math
import authored_projection as a
import planar_reference as prev

MISSING_AXES={"PhysicsConstraintTemplate_39","PhysicsConstraintTemplate_40"}
NEW_ANCHORS={"PhysicsConstraintTemplate_"+str(i) for i in (0,1,34,43,52,54)}
FIELDS=("aAnchorCm","bAnchorCm","aPrimary","aSecondary","bPrimary","bSecondary")

def req(ok,why):
    if not ok: raise ValueError(why)
def eq(x,y,tol=1e-10):
    return abs(x-y)<=tol
def near(x,y,tol=1e-10):
    return a.vector(x,len(y)) and math.dist(x,y)<=tol
def rotation(v,f):
    return [sum(v[j]*f["axes"][j][i] for j in range(3)) for i in range(3)]
def angle(u,v):
    return math.atan2(math.hypot(*a.cross(u,v)),a.dot(u,v))

def basis(p,s,frame):
    req(a.vector(p,3) and a.vector(s,3),"explicit basis")
    err=max(abs(math.hypot(*p)-1),abs(math.hypot(*s)-1))
    orth=abs(a.dot(p,s));req(err<2e-6 and orth<2e-6,"source text basis")
    axes=[rotation(x,frame) for x in (p,s,a.cross(p,s))]
    req(a.dot(a.cross(axes[0],axes[1]),axes[2])>1-1e-5,"right-handed basis")
    return dict(primaryInCapsule=axes[0],secondaryInCapsule=axes[1],crossInCapsule=axes[2],
                sourceNormError=err,sourceOrthogonalityError=orth,
                absoluteNormalAlignment=[abs(x[1]/math.hypot(*x)) for x in axes])

def bounds(b):
    g=b["geometryInBindAlignedXZ"]
    points=g["verticesCm"] if g["type"]=="CONVEX_POLYGON" else [g["aCm"],g["bCm"]]
    radius=0 if g["type"]=="CONVEX_POLYGON" else g["radiusCm"]
    return [[min(p[i] for p in points)+b["referenceOriginXZCm"][i]-radius,
             max(p[i] for p in points)+b["referenceOriginXZCm"][i]+radius] for i in range(2)]
def interval_overlap(a,b):
    return min(a[1],b[1])-max(a[0],b[0])
def overlaps(bodies,parents):
    out=[]
    for i,x in enumerate(bodies):
        for y in bodies[i+1:]:
            b,c=bounds(x),bounds(y)
            dx,dz=[interval_overlap(b[k],c[k]) for k in range(2)]
            dy=interval_overlap(x["shapeDepthIntervalCm"],y["shapeDepthIntervalCm"])
            if dx>0 and dz>0:
                out.append(dict(a=x["bone"],b=y["bone"],overlapXZCm=[dx,dz],
                    depthIntervalOverlapCm=dy,depthSeparated=dy<0,
                    directJoint=parents.get(x["bone"])==y["bone"] or parents.get(y["bone"])==x["bone"]))
    return out

def validate(p,b004,b001):
    prev.validate(b004,b001)
    req(p["schema"]=="GP020-RIG-B008-COMPLETE-AUTHORED-v1" and
        p["status"]=="AUTHORED_TOPOLOGY_COMPLETE_AXES_PARTIAL_NOT_SOLVER" and p["solverAdmission"] is False,"static scope")
    req(p["source"]["b008RawSha256"]=="772c31821f6bc7c2f4914846d66a5fd7d26d30b7cbf78ac907eb7abce1be3881" and
        p["source"]["rawPacketSha256"]==b004["source"]["rawPacketSha256"],"source receipt")
    req(p["frame"]==b004["frame"] and p["authoredSparseAction"]==b004["authoredSparseAction"],"accepted frames/action changed")
    by={b["bone"]:b for b in p["bodies"]};before={b["bone"]:b for b in b004["bodies"]}
    req(len(by)==len(p["bodies"])==23 and set(by)==set(before),"body closure")
    frames={}
    for name,b in by.items():
        req(all(b[k]==v for k,v in before[name].items()),"accepted projection changed")
        req(all(b[k] is None for k in ("effectiveBodyFrame","effectiveCollision","effectiveProfile")),"live measurement invented")
        f=dict(originCm=b["sourceReferenceOriginCm"],axes=b["referenceBoneAxesCapsule"],uniformScale=1.)
        a.frame_data(f);req(near([f["originCm"][0],f["originCm"][2]],b["referenceOriginXZCm"]) and
           eq(f["originCm"][1],b["referenceDepthYCm"]),"frame origin")
        frames[name]=f
    original={j["id"]:j for j in b001["joints"]};joints={j["id"]:j for j in p["joints"]}
    req(len(joints)==len(p["joints"])==22 and set(joints)==set(original),"joint closure")
    parents={};missing=set();new=set();all_angles=[];all_frames=[]
    for jid,j in joints.items():
        o=original[jid];f=j["authoredLocalFields"]
        req(j["status"]=="AUTHORED_PAIR_MEASURED" and j["solverAdmission"] is False and
            j["effectiveConstraint"] is None and j["planarLimitRad"] is None,"joint admission")
        req(j["a"]==o["a"] and j["b"]==o["b"] and j["a"] not in parents and
            j["authoredJointName"]==o["authoredJointName"],"joint identity")
        parents[j["a"]]=j["b"]
        for k in FIELDS:
            if o[k] is not None:req(near(f[k],o[k],2e-6),"known authored field mismatch")
            elif k=="aAnchorCm":req(a.vector(f[k],3),"native measured anchor required")
            else:req(f[k] is None,"missing basis invented")
        if jid in NEW_ANCHORS:
            req(j["source"]=="B008_NATIVE_GETALL_EXPLICIT" and isinstance(j["sourceLogWindowSha256"],str) and
                len(j["sourceLogWindowSha256"])==64 and f["aAnchorCm"]==[0,0,0],"R04 measured evidence")
            new.add(jid)
        else:req(j["source"]=="B001_T3D_B004_FRAME_CLOSURE" and j["sourceLogWindowSha256"] is None,"known source")
        req(j["aLocalAuthoredCm"]==f["aAnchorCm"] and j["bLocalAuthoredCm"]==f["bAnchorCm"],"anchor duplication mismatch")
        fa,fb=frames[j["a"]],frames[j["b"]]
        for side,frame in (("a",fa),("b",fb)):
            x=a.transform(f[side+"AnchorCm"],frame)
            req(near([x[0]-frame["originCm"][0],x[2]-frame["originCm"][2]],j[side+"BindAlignedOffsetXZCm"]),"bind-aligned anchor")
        v=a.anchor_closure(f,fa,fb)
        req(eq(v["closure3DCm"],j["closure3DCm"],1e-12) and eq(v["closureXZCm"],j["closureXZCm"],1e-12),"actual closure residual")
        sides=[]
        for side,frame in (("a",fa),("b",fb)):
            pp,ss=f[side+"Primary"],f[side+"Secondary"]
            if pp is None or ss is None:
                req(j[side+"Frame"] is None and jid in MISSING_AXES and side=="a","missing frame")
                sides.append(None);missing.add(jid);continue
            expected=basis(pp,ss,frame);got=j[side+"Frame"]
            for k,v in expected.items():
                req(near(got[k],v) if isinstance(v,list) else eq(got[k],v),"basis field "+k)
            sides.append(expected);all_frames.append(expected)
        if all(sides):
            ang=[angle(sides[0][k],sides[1][k]) for k in ("primaryInCapsule","secondaryInCapsule","crossInCapsule")]
            req(near(j["correspondingAxisAngleRad"],ang),"orientation diagnostic");all_angles+=ang
        else:req(j["correspondingAxisAngleRad"] is None,"missing orientation comparison")
        req(j["authoredDefaultAxes"]==o["defaultAxes"] and j["authoredProfiles"]==o["profiles"] and
            j["serializedDisableCollision"]==o["serializedDisableCollision"],"authored limits/profile changed")
    req(new==NEW_ANCHORS and missing==MISSING_AXES and set(by)-set(parents)=={"pelvis"},"source coverage/root")
    for bone in by:
        seen=set();node=bone
        while node in parents:
            req(node not in seen,"cycle")
            seen.add(node);node=parents[node]
        req(node=="pelvis","disconnected topology")
    s=p["summary"]
    req(s["knownPairs"]==22 and s["blockedPairs"]==0 and s["blockedIds"]==[] and
        s["knownComponents"]==[sorted(by)] and s["root"]=="pelvis" and
        s["sourceCounts"]=={"B001_B004":16,"B008_GETALL":6} and
        s["completeAuthoredOrientationPairs"]==20 and set(s["missingAuthoredOrientationIds"])==missing,"summary")
    for k,v in (("maxClosure3DCm",max(j["closure3DCm"] for j in joints.values())),
                ("maxClosureXZCm",max(j["closureXZCm"] for j in joints.values())),
                ("maxCorrespondingAxisAngleRad",max(all_angles)),
                ("maxSerializedBasisNormError",max(f["sourceNormError"] for f in all_frames)),
                ("maxSerializedBasisDotError",max(f["sourceOrthogonalityError"] for f in all_frames))):
        req(eq(s[k],v,1e-10),"summary "+k)
    o=p["overlapReview"];rows=overlaps(p["bodies"],parents)
    req(o["scope"]=="AUTHORED_AABB_CANDIDATES_ONLY_NOT_CONTACT" and o["policy"] is None and o["totalPairs"]==253 and
        len(rows)==len(o["candidates"])==85,"overlap scope")
    for u,v in zip(rows,o["candidates"]):
        req(all(near(v[k],x) if isinstance(x,list) else eq(v[k],x) if isinstance(x,float) else v[k]==x for k,x in u.items()),"overlap receipt")
    req(sum(x["depthSeparated"] for x in rows)==40,"depth separation count")
    for pair in o["mirroredPairs"]:
        name=pair["pair"];x,y=by[name+"_l"],by[name+"_r"]
        z=next(v for v in rows if {v["a"],v["b"]}=={x["bone"],y["bone"]})
        req(eq(pair["depthIntervalGapCm"],max(0,-z["depthIntervalOverlapCm"])) and
            near(pair["overlapXZCm"],z["overlapXZCm"]) and pair["depthSeparated"]==z["depthSeparated"],"mirror receipt")
        ca=[u+v for u,v in zip(x["referenceOriginXZCm"],x["shapeCenterOffsetXZCm"])]
        cb=[u+v for u,v in zip(y["referenceOriginXZCm"],y["shapeCenterOffsetXZCm"])]
        req(eq(pair["centerOffsetXZCm"],math.dist(ca,cb)),"mirror center")
    req(len(o["mirroredPairs"])==7 and sum(x["depthSeparated"] for x in o["mirroredPairs"])==6,"mirrored count")
    return {"bodies":23,"anchors":22,"orientationPairs":20,"components":1,
            "aabbCandidates":85,"depthSeparated":40,"solverAdmission":False}

def planar_inertia(principal_kg_cm2,principal_world_axes,plane_normal):
    """Only for measured mass-frame principal values/axes, not reference.
    Convert kg cm² to kg m². No implicit bone==principal frame."""
    req(a.vector(principal_kg_cm2,3) and min(principal_kg_cm2)>0,"positive actual principal inertia")
    a.frame_data(dict(originCm=[0.,0.,0.],axes=principal_world_axes,uniformScale=1.))
    req(a.vector(plane_normal,3) and abs(math.hypot(*plane_normal)-1)<1e-6,"unit plane normal")
    return 1e-4*sum(I*a.dot(axis,plane_normal)**2 for I,axis in zip(principal_kg_cm2,principal_world_axes))
