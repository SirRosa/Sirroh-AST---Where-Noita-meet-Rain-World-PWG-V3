"""Validate committed B004 derived planar reference. No solver admission."""
import math
import authored_projection as a

def req(ok,why):
    if not ok:raise ValueError(why)
def close(a,b,tol=1e-8):return abs(a-b)<=tol
def vec(v,n):return a.vector(v,n)

def validate(p,desc):
    a.validate_authored(desc)
    req(p["schema"]=="GP020-RIG-B004-PLANAR-REFERENCE-v1" and p["status"]=="AUTHORED_GEOMETRY_PARTIAL_NOT_SOLVER" and p["solverAdmission"] is False,"static scope")
    req(p["source"]["rawPacketSha256"]=="017e514da8588418a2ad704d536517a6bd2885be14f925f74e6d871eea09babf","source receipt")
    by={b["bone"]:b for b in p["bodies"]};orig={b["bone"]:b for b in desc["bodies"]}
    req(len(by)==len(p["bodies"])==23 and set(by)==set(orig),"body identity closure")
    counts={"CAPSULE":0,"CIRCLE":0,"CONVEX_POLYGON":0}
    for name,b in by.items():
        ob=orig[name];g=b["geometryInBindAlignedXZ"];typ=g["type"]
        req(b["setup"]==ob["setup"] and typ in counts and vec(b["referenceOriginXZCm"],2)
            and vec(b["shapeCenterOffsetXZCm"],2) and vec(b["shapeDepthIntervalCm"],2)
            and b["shapeDepthIntervalCm"][0]<b["shapeDepthIntervalCm"][1],"shape identity/frame")
        req(b["solverAdmission"] is False and all(b[k] is None for k in ("effectiveMassKg","effectiveComCm","effectivePlanarInertiaKgM2")),"no invented live properties")
        req(b["authoredMassOverrideKg"]==ob["authoredMassOverrideKg"],"mass override source")
        if typ=="CONVEX_POLYGON":
            vertices=g["verticesCm"]
            req(4<=len(vertices)<=8 and all(vec(v,2) for v in vertices),"hull shape")
            hull=a.hull_xz(vertices)
            req(len(hull)==len(vertices) and {tuple(v) for v in hull}=={tuple(v) for v in vertices},"hull convex closure")
            w=max(v[0] for v in vertices)-min(v[0] for v in vertices)
            h=max(v[1] for v in vertices)-min(v[1] for v in vertices)
        else:
            req(vec(g["aCm"],2) and vec(g["bCm"],2) and a.number(g["radiusCm"]) and g["radiusCm"]>0,"capsule dimensions")
            w=abs(g["bCm"][0]-g["aCm"][0])+2*g["radiusCm"]
            h=abs(g["bCm"][1]-g["aCm"][1])+2*g["radiusCm"]
            req((math.dist(g["aCm"],g["bCm"])<=1e-8)==(typ=="CIRCLE"),"projected circle vs capsule")
        req(close(w,b["widthXCm"]) and close(h,b["heightZCm"]),"derived geometry extent")
        counts[typ]+=1
    req(counts==p["summary"]["projectedShapeCounts"]=={"CAPSULE":13,"CIRCLE":6,"CONVEX_POLYGON":4},"shape counts")
    joints={j["id"]:j for j in p["joints"]};original={j["id"]:j for j in desc["joints"]}
    req(len(joints)==len(p["joints"])==22 and set(joints)==set(original),"joint identity closure")
    known=[];blocked=[]
    for jid,j in joints.items():
        ob=original[jid]
        req(j["a"]==ob["a"] and j["b"]==ob["b"] and j["aLocalAuthoredCm"]==ob["aAnchorCm"]
            and j["bLocalAuthoredCm"]==ob["bAnchorCm"] and vec(j["bBindAlignedOffsetXZCm"],2),"authored anchor identity")
        req(j["planarLimitRad"] is None and j["solverAdmission"] is False,"no invented interval")
        if ob["aAnchorCm"] is None:
            req(j["status"]=="BLOCKED_NATIVE_POS1" and all(j[k] is None for k in ("aBindAlignedOffsetXZCm","closureXZCm","closure3DCm")),"blocked anchor cannot infer")
            blocked.append(jid)
        else:
            req(j["status"]=="AUTHORED_PAIR_MEASURED" and vec(j["aBindAlignedOffsetXZCm"],2),"known pair")
            pa=[x+y for x,y in zip(by[j["a"]]["referenceOriginXZCm"],j["aBindAlignedOffsetXZCm"])]
            pb=[x+y for x,y in zip(by[j["b"]]["referenceOriginXZCm"],j["bBindAlignedOffsetXZCm"])]
            req(close(math.dist(pa,pb),j["closureXZCm"],1e-12) and j["closure3DCm"]+1e-12>=j["closureXZCm"]>=0,"reference residual")
            known.append(j)
    req(len(known)==16 and len(blocked)==6 and set(blocked)==set(p["summary"]["blockedIds"]),"anchor coverage")
    unseen=set(by);components=[]
    while unseen:
        c={unseen.pop()}
        while True:
            x={j["a"] for j in known if j["b"] in c}|{j["b"] for j in known if j["a"] in c}
            if x<=c:break
            c|=x;unseen-=x
        components.append(frozenset(c))
    req(len(components)==7 and set(components)=={frozenset(c) for c in p["summary"]["knownComponents"]},"blocked subgraph must stay disconnected")
    req(close(max(j["closure3DCm"] for j in known),p["summary"]["maxClosure3DCm"],1e-12) and close(max(j["closureXZCm"] for j in known),p["summary"]["maxClosureXZCm"],1e-12),"closure max")
    act=p["authoredSparseAction"]
    req(act["runtimeSelected"] is False and act["rootMotionExecuted"] is False,"no live action claim")
    req([x["timeS"] for x in act["times"]]==[0,1.25,2.5],"exact sample times")
    for row in act["times"]:
        req(vec(row["pelvisCapsuleXZCm"],2) and len(row["targets"])==14 and len({x["bone"] for x in row["targets"]})==14,"sample closure")
        for t in row["targets"]:
            req(t["bone"] in by and vec(t["pelvisRelativeXZCm"],2),"target provenance")
            b=by[t["bone"]]
            req(close(t["projectedWidthXCm"]-b["widthXCm"],t["referenceWidthDeltaCm"]) and
                close(t["projectedHeightZCm"]-b["heightZCm"],t["referenceHeightDeltaCm"]),"sparse geometry delta")
    return {"bodies":23,"knownPairs":16,"blockedPairs":6,"components":7,"solverAdmission":False}
