"""B010 authored XZ geometry analysis and dual-sole target construction.

No physical contact, terrain placement, effective pair policy, mass, active
joint interval or native action timing is inferred. All reported floor
contacts are hypothetical geometric extrema in a pelvis-relative frame.
"""
import math
from itertools import combinations
import authored_getup_plan as gp
import authored_projection as a

EPS=1e-8  # numerical geometry tolerance, cm; not an allowed penetration
FEET=("foot_l","foot_r")
HANDS=("hand_l","hand_r")
def req(ok,why):
    if not ok: raise ValueError(why)
def norm(v): return math.hypot(*v)
def scaled(v,s):return [v[0]*s,v[1]*s]
def angle(v):return math.atan2(v[1],v[0])
def cross(o,p,q):return gp.cross(gp.sub(p,o),gp.sub(q,o))

def hull(points):
    """CCW convex core; points/segments are deliberately retained."""
    req(0<len(points)<=64 and all(a.vector(p,2) for p in points),"bounded finite convex core")
    p=sorted(set(tuple(v) for v in points))
    if len(p)<=2:return [list(v) for v in p]
    lo=[];hi=[]
    for v in p:
        while len(lo)>=2 and cross(lo[-2],lo[-1],v)<=1e-12:lo.pop()
        lo.append(v)
    for v in reversed(p):
        while len(hi)>=2 and cross(hi[-2],hi[-1],v)<=1e-12:hi.pop()
        hi.append(v)
    return [list(v) for v in lo[:-1]+hi[:-1]]

def core(geom):
    typ=geom["type"]
    if typ=="CONVEX_POLYGON":
        p=geom["verticesCm"]
        req(3<=len(p)<=8 and len(hull(p))==len(p),"convex measured polygon")
        return hull(p),0.
    req(typ in ("CAPSULE","CIRCLE") and a.vector(geom["aCm"],2) and a.vector(geom["bCm"],2) and
        a.number(geom["radiusCm"]) and geom["radiusCm"]>0,"measured rounded shape")
    u,v=geom["aCm"],geom["bCm"]
    if typ=="CIRCLE":
        req(math.dist(u,v)<=EPS,"circle core not a segment")
        return [scaled(gp.add(u,v),.5)],geom["radiusCm"]
    req(math.dist(u,v)>EPS,"capsule requires nonzero measured core")
    return [u,v],geom["radiusCm"]

def shape(geom,origin,theta):
    req(a.vector(origin,2) and a.number(theta),"pose")
    p,r=core(geom)
    return [gp.add(origin,gp.rotate(v,theta)) for v in p],r

def point_segment_distance(p,u,v):
    d=gp.sub(v,u);s=gp.dot(d,d)
    if s==0:return math.dist(p,u)
    t=max(0.,min(1.,gp.dot(gp.sub(p,u),d)/s))
    return math.dist(p,gp.add(u,scaled(d,t)))

def signed_separation(s1,s2):
    """Signed Euclidean separation of rounded convex XZ sets (cm).

    Compute the exact convex Minkowski difference of point/segment/polygon
    cores and offset by summed rounding radii. Negative is minimum
    translational overlap depth, not a native contact manifold or Y overlap.
    """
    p,r=s1;q,s=s2
    req(a.number(r) and r>=0 and a.number(s) and s>=0 and 1<=len(p)<=8 and 1<=len(q)<=8,"shape")
    m=hull([gp.sub(u,v) for u in p for v in q]);o=[0.,0.]
    if len(m)==1:d=norm(m[0])
    elif len(m)==2:d=point_segment_distance(o,*m)
    else:
        edges=list(zip(m,m[1:]+m[:1]))
        inside=all(cross(u,v,o)>=0 for u,v in edges)
        d=min(point_segment_distance(o,u,v) for u,v in edges)
        if inside:d=-d
    return d-r-s

def bottom(s):
    p,r=s
    z=min(v[1] for v in p)
    xs=[v[0] for v in p if abs(v[1]-z)<=EPS]
    return z-r,min(xs),max(xs)

def geometry_report(tree,theta,positions,floor=None):
    req(set(positions)==set(theta)==set(tree.bodies),"exact pose")
    geoms={b:shape(tree.bodies[b]["geometryInBindAlignedXZ"],positions[b],theta[b]) for b in sorted(tree.bodies)}
    low={b:bottom(s) for b,s in geoms.items()}
    f=min(v[0] for v in low.values()) if floor is None else floor
    req(a.number(f),"virtual floor")
    touching=[b for b,v in low.items() if abs(v[0]-f)<=EPS]
    below=[{"bone":b,"depthCm":f-v[0]} for b,v in low.items() if v[0]<f-EPS]
    supports=[{"bone":b,"minXCm":low[b][1],"maxXCm":low[b][2]} for b in touching]
    pairs=[]
    for b,c in combinations(sorted(geoms),2):
        sep=signed_separation(geoms[b],geoms[c])
        i,j=tree.bodies[b]["shapeDepthIntervalCm"],tree.bodies[c]["shapeDepthIntervalCm"]
        # These are AUTHORED BIND Y intervals, not a live 3D or planar filter.
        yg=max(i[0]-j[1],j[0]-i[1],0.)
        direct=(b in tree.edges and tree.edges[b]["b"]==c) or (c in tree.edges and tree.edges[c]["b"]==b)
        pairs.append({"a":b,"b":c,"signedProjectedSeparationCm":sep,"directJoint":direct,
                      "authoredBindYGapCm":yg,"effectivePairDecision":"UNKNOWN"})
    overlaps=[p for p in pairs if p["signedProjectedSeparationCm"]<-EPS]
    req(len(pairs)==253,"all exact unordered pairs")
    return {"scope":"AUTHORING_GEOMETRY_ONLY","solverAdmission":False,"virtualFloorZCm":f,
            "lowestGeometryZCm":min(v[0] for v in low.values()),"geometricFloorTouching":supports,
            "nonpenetratingVirtualPlane":not below,"belowVirtualPlane":below,
            "supportCandidatesFeetHands":[b for b in touching if b in FEET+HANDS],
            "actualLoadedSupport":"UNKNOWN","actualContact":"NOT_RUN","effectivePairDecisionsKnown":0,
            "projectedOverlapPairs":len(overlaps),"directJointOverlapPairs":sum(p["directJoint"] for p in overlaps),
            "nonadjacentOverlapPairs":sum(not p["directJoint"] for p in overlaps),
            "bindDepthSeparatedOverlapPairs":sum(p["authoredBindYGapCm"]>EPS for p in overlaps),
            "maxProjectedOverlapCm":max((-p["signedProjectedSeparationCm"] for p in overlaps),default=0.),
            "pairs":pairs}

def level_sole(geom):
    """Choose supporting polygon edge nearest authored upright orientation.
    CCW oriented edge runs left to right after leveling; interior is above.
    No guess of live contact, sole material, or allowed ankle angle.
    """
    p,r=core(geom);req(geom["type"]=="CONVEX_POLYGON" and r==0,"authored sole polygon")
    candidates=[]
    for u,v in zip(p,p[1:]+p[:1]):
        d=gp.sub(v,u);theta=gp.wrapped(-angle(d))
        rot=[gp.rotate(x,theta) for x in p];z=gp.rotate(u,theta)[1]
        if all(x[1]>=z-EPS for x in rot):
            low,x0,x1=bottom((rot,0.))
            req(abs(low-z)<=EPS and x1-x0>EPS,"nonzero supporting edge")
            candidates.append((abs(theta),-(x1-x0),theta,low,x0,x1))
    req(bool(candidates),"no measured sole")
    _,_,theta,z,x0,x1=min(candidates)
    return {"angleRad":theta,"minZCm":z,"spanCm":x1-x0,"minXCm":x0,"maxXCm":x1}

def dual_sole(tree,fit,targets):
    """Construct a final upright candidate with both measured soles level.
    Preserve root, all other orientations, target ankle X where reachable,
    and all measured joint anchors. Analytic two-link IK, no new physics.
    """
    theta=dict(fit["candidateBindAlignedAnglesRad"]);pos=tree.fk(theta)
    legs={};floors=[]
    for side in ("l","r"):
        hip,knee,ankle="thigh_"+side,"calf_"+side,"foot_"+side
        req(tree.edges[knee]["b"]==hip and tree.edges[ankle]["b"]==knee and not tree.children[ankle] and
            hip in targets and knee in targets and ankle in targets,"exact two-link leg")
        u=tree.edges[knee]["bBindAlignedOffsetXZCm"];v=tree.edges[ankle]["bBindAlignedOffsetXZCm"]
        l1,l2=norm(u),norm(v);req(min(l1,l2)>EPS,"nondegenerate measured leg")
        sole=level_sole(tree.bodies[ankle]["geometryInBindAlignedXZ"])
        x=targets[ankle][0];dx=x-pos[hip][0];reach=l1+l2;inner=abs(l1-l2)
        if abs(dx)>reach:return {"status":"TARGET_X_UNREACHABLE","solverAdmission":False,"side":side}
        z0=pos[hip][1]-math.sqrt(max(0.,reach**2-dx**2))+sole["minZCm"]
        z1=pos[hip][1]-math.sqrt(max(0.,inner**2-dx**2))+sole["minZCm"]
        legs[side]={"hip":hip,"knee":knee,"ankle":ankle,"u":u,"v":v,"l1":l1,"l2":l2,"sole":sole,"x":x,
                    "floorMinCm":z0,"floorMaxCm":z1}
        floors.append(targets[ankle][1]+sole["minZCm"])
    lo=max(x["floorMinCm"] for x in legs.values());hi=min(x["floorMaxCm"] for x in legs.values())
    if lo>hi:return {"status":"NO_COMMON_FLOOR_REACH","solverAdmission":False,"floorMinCm":lo,"floorMaxCm":hi}
    requested=sum(floors)/len(floors);f=max(lo,min(hi,requested))
    leg_receipts=[]
    for side,k in legs.items():
        h=pos[k["hip"]];ankle=[k["x"],f-k["sole"]["minZCm"]];d=gp.sub(ankle,h);l=norm(d)
        req(l>EPS and abs(k["l1"]-k["l2"])-EPS<=l<=k["l1"]+k["l2"]+EPS,"reachable analytic triangle")
        e=scaled(d,1/l);perp=[-e[1],e[0]]
        along=(k["l1"]**2-k["l2"]**2+l*l)/(2*l)
        height=math.sqrt(max(0.,k["l1"]**2-along**2));base=gp.add(h,scaled(e,along))
        candidates=[gp.add(base,scaled(perp,s*height)) for s in (-1,1)]
        knee=min(candidates,key=lambda v:(math.dist(v,targets[k["knee"]]),v))
        theta[k["hip"]]=gp.wrapped(angle(gp.sub(knee,h))-angle(k["u"]))
        theta[k["knee"]]=gp.wrapped(angle(gp.sub(ankle,knee))-angle(k["v"]))
        theta[k["ankle"]]=k["sole"]["angleRad"]
        leg_receipts.append({"side":side,"reachableFloorRangeCm":[k["floorMinCm"],k["floorMaxCm"]],
                             "targetAnkleCm":ankle,"targetKneeCm":knee,"levelSole":k["sole"]})
    final=tree.fk(theta);closure=tree.closure(final,theta)
    req(closure<=EPS and all(math.dist(final[legs[k["side"]]["ankle"]],k["targetAnkleCm"])<=EPS for k in leg_receipts),"IK closure")
    g=geometry_report(tree,theta,final,f)
    residuals={b:math.dist(final[b],v) for b,v in targets.items()}
    return {"status":"DUAL_SOLE_GEOMETRIC_CANDIDATE","solverAdmission":False,"virtualFloorZCm":f,"requestedFloorZCm":requested,
            "commonFloorRangeCm":[lo,hi],"legs":leg_receipts,"geometry":g,"targetBoneOriginsXZCm":final,
            "candidateBindAlignedAnglesRad":theta,"candidateRelativeAngleRad":{c:gp.wrapped(theta[c]-theta[j["b"]]) for c,j in tree.edges.items()},
            "maxAnchorClosureCm":closure,"rmsObservedPositionErrorCm":math.sqrt(sum(v*v for v in residuals.values())/len(residuals)),
            "maxObservedPositionErrorCm":max(residuals.values()),"effectiveLimitsKnown":False,"actualMassAndComKnown":False}

def report(p):
    tree=gp.Tree(p);z={b:0. for b in tree.bodies}
    samples=[]
    for s in p["authoredSparseAction"]["times"]:
        t={v["bone"]:v["pelvisRelativeXZCm"] for v in s["targets"]};fit=tree.fit(t)
        samples.append({"timeS":s["timeS"],"geometry":geometry_report(tree,fit["candidateBindAlignedAnglesRad"],fit["targetBoneOriginsXZCm"])})
    final=p["authoredSparseAction"]["times"][-1]
    req(final["timeS"]==2.5,"exact measured final sample")
    t={v["bone"]:v["pelvisRelativeXZCm"] for v in final["targets"]}
    return {"schema":"GP020-RIG-B010-GEOMETRIC-SUPPORT-v1","sourceB010Sha256":p["source"]["b010RawSha256"],
            "solverAdmission":False,"bind":geometry_report(tree,z,tree.fk(z)),"sparseFittedSamples":samples,
            "finalDualSole":dual_sole(tree,tree.fit(t),t),
            "requiredBeforePhysicalUse":["effective planar limits and axis mapping","reviewed pair policy including bilateral depth collapse",
                "actual mass, inertia and support contacts","canonical terrain/foreign obstacle clearance","authority-only bounded actuator and real completed-step timing"]}
if __name__=="__main__":
    import argparse,json
    from pathlib import Path
    p=argparse.ArgumentParser();p.add_argument("descriptor",type=Path);a0=p.parse_args()
    print(json.dumps(report(json.loads(a0.descriptor.read_text(encoding="utf-8"))),indent=2,allow_nan=False))
