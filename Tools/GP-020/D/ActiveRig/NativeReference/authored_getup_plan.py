"""Anchor-preserving planar target synthesis from actual authored reference.
This is kinematic planning (no physics state writes, not a dynamic trajectory).
Effective limits/mass, collision filters, actual contacts and action time remain
required before a target may be used for bounded native actuation.
"""
import math
import copy
import authored_projection as a
import complete_reference as cr

def req(ok,why):
    if not ok: raise ValueError(why)
def add(a,b):return [a[0]+b[0],a[1]+b[1]]
def sub(a,b):return [a[0]-b[0],a[1]-b[1]]
def rotate(v,theta):
    c,s=math.cos(theta),math.sin(theta)
    return [c*v[0]-s*v[1],s*v[0]+c*v[1]]
def dot(a,b):return a[0]*b[0]+a[1]*b[1]
def cross(a,b):return a[0]*b[1]-a[1]*b[0]
def wrapped(theta):return math.remainder(theta,math.tau)
def max_delta(a,b):return max(abs(x-y) for x,y in zip(a,b))

def validate_b010(p,b008,b004,b001):
    cr.validate(b008,b004,b001)
    req(p["schema"]=="GP020-RIG-B010-COMPLETE-AUTHORED-v1" and p["status"]=="AUTHORED_REFERENCE_COMPLETE_NOT_SOLVER" and p["solverAdmission"] is False,"static scope")
    req(p["source"]["b010RawSha256"]=="7be412498267ab3d4f858e00cebfa146e7d1661e60a07661682bf7bbf3dd2805" and
        p["source"]["b010ResultCommit"]=="d259a39191d56068939503eabbef0c70e12fb0af","exact B010 receipt")
    req(all(p[k]==b008[k] for k in ("bodies","frame","overlapReview","authoredSparseAction")),"accepted geometry changed")
    by={b["bone"]:dict(originCm=b["sourceReferenceOriginCm"],axes=b["referenceBoneAxesCapsule"],uniformScale=1.) for b in p["bodies"]}
    prev={j["id"]:j for j in b008["joints"]};seen=set();axes=[]
    req(len(p["joints"])==22,"joint count")
    for j in p["joints"]:
        jid=j["id"];req(jid in prev and jid not in seen,"joint identity");seen.add(jid)
        o=prev[jid]
        if jid not in cr.MISSING_AXES:req(j==o,"prior measured joint changed")
        else:
            req(all(j[k]==v for k,v in o.items() if k not in ("authoredLocalFields","aFrame","bFrame","correspondingAxisAngleRad")),"prior joint changed")
            fields=j["authoredLocalFields"];req(all(fields[k]==v for k,v in o["authoredLocalFields"].items() if v is not None),"prior field changed")
            # These explicit values, not assumed defaults, are from hash-pinned
            # B010 raw native GETALL _39/_40 packets.
            req(fields["aPrimary"]==[1,0,0] and fields["aSecondary"]==[0,1,0],"B010 explicit vectors")
            receipts={"PhysicsConstraintTemplate_39":"78de5bf147e7587d51c953285cf054df6244f0da104f91588725262b4a706576",
                      "PhysicsConstraintTemplate_40":"4a08b19a1193e8fe5e1c723bbf5508edbe4267aecf04f9b4f1666a96b07ed71a"}
            req(j["orientationSupplement"]==dict(source="B010_NATIVE_GETALL_EXPLICIT",logWindowSha256=receipts[jid]),"B010 actual source receipt")
            fs=[]
            for side,bone in (("a",j["a"]),("b",j["b"])):
                v=cr.basis(fields[side+"Primary"],fields[side+"Secondary"],by[bone]);got=j[side+"Frame"]
                req(all(cr.near(got[k],x) if isinstance(x,list) else cr.eq(got[k],x) for k,x in v.items()),"basis rederive")
                fs.append(v)
            ang=[cr.angle(fs[0][k],fs[1][k]) for k in ("primaryInCapsule","secondaryInCapsule","crossInCapsule")]
            req(cr.near(j["correspondingAxisAngleRad"],ang),"orientation diagnostic")
        req(j["planarLimitRad"] is None and j["effectiveConstraint"] is None and j["solverAdmission"] is False,"no live limit admission")
        axes+=j["correspondingAxisAngleRad"]
    s=p["summary"]
    req(s["completeAuthoredOrientationPairs"]==22 and s["missingAuthoredOrientationIds"]==[] and cr.eq(max(axes),s["maxCorrespondingAxisAngleRad"]),"complete authored basis coverage")
    req(all(s[k]==v for k,v in b008["summary"].items() if k not in ("completeAuthoredOrientationPairs","missingAuthoredOrientationIds","maxCorrespondingAxisAngleRad","maxSerializedBasisNormError","maxSerializedBasisDotError")),"accepted summary changed")
    return {"bodies":23,"anchorPairs":22,"orientationPairs":22,"solverAdmission":False}

class Tree:
    def __init__(self,p):
        req(p["schema"]=="GP020-RIG-B010-COMPLETE-AUTHORED-v1" and p["solverAdmission"] is False,"exact authored descriptor only")
        self.bodies={b["bone"]:b for b in p["bodies"]}
        req(len(self.bodies)==len(p["bodies"])==23,"body closure")
        self.edges={j["a"]:j for j in p["joints"]}
        req(len(self.edges)==len(p["joints"])==22 and set(self.bodies)-set(self.edges)=={"pelvis"},"tree identity")
        self.children={name:[] for name in self.bodies}
        for child,j in self.edges.items():
            parent=j["b"]
            req(child in self.bodies and parent in self.bodies and child!=parent and j["status"]=="AUTHORED_PAIR_MEASURED","edge")
            req(a.vector(j["aBindAlignedOffsetXZCm"],2) and a.vector(j["bBindAlignedOffsetXZCm"],2),"measured offsets")
            # All A anchors are explicitly zero; avoid assuming the same for
            # future descriptors or rotating around wrong pivot.
            req(j["aLocalAuthoredCm"]==[0,0,0] and j["aBindAlignedOffsetXZCm"]==[0,0],"this planner requires actual zero child anchors")
            req(j["planarLimitRad"] is None and j["solverAdmission"] is False,"authoring only")
            self.children[parent].append(child)
        for v in self.children.values():v.sort()
        self.order=[];seen=set()
        def visit(name):
            req(name not in seen,"cycle")
            seen.add(name);self.order.append(name)
            for c in self.children[name]:visit(c)
        visit("pelvis");req(len(seen)==23,"disconnected")
        self.descendants={}
        for name in reversed(self.order):
            self.descendants[name]=[name]+[v for c in self.children[name] for v in self.descendants[c]]
    def fk(self,angles,root=(0.,0.)):
        req(set(angles)==set(self.bodies) and all(a.number(v) for v in angles.values()) and a.vector(list(root),2),"complete finite target angles")
        pos={"pelvis":list(root)}
        for child in self.order[1:]:
            j=self.edges[child];parent=j["b"]
            pos[child]=sub(add(pos[parent],rotate(j["bBindAlignedOffsetXZCm"],angles[parent])),
                           rotate(j["aBindAlignedOffsetXZCm"],angles[child]))
        return pos
    def closure(self,poses,angles):
        return max(math.dist(add(poses[c],rotate(j["aBindAlignedOffsetXZCm"],angles[c])),
                 add(poses[j["b"]],rotate(j["bBindAlignedOffsetXZCm"],angles[j["b"]]))) for c,j in self.edges.items())
    def fit(self,targets,sweeps=128):
        """Deterministic block coordinate minimization with hard anchor closure.
        Pure in-plane subtree rotation around measured joint pivots. Root fixed
        at measured pelvis-relative origin; no world placement or capsule move.
        Leaf orientation is unconstrained by positional targets, left unknown.
        """
        req(type(sweeps) is int and 1<=sweeps<=256,"bounded sweeps")
        req(set(targets)<=set(self.bodies) and "pelvis" in targets and targets["pelvis"]==[0,0] and
            len(targets)>=2 and all(a.vector(p,2) for p in targets.values()),"actual pelvis-relative target positions")
        theta={b:0. for b in self.order};pos=self.fk(theta)
        def objective(p):return sum(math.dist(p[b],v)**2 for b,v in targets.items())
        initial=objective(pos);loss=initial;performed=0;observed=set()
        for _ in range(sweeps):
            prev=loss
            for name in reversed(self.order):
                descendants=[d for d in self.descendants[name][1:] if d in targets]
                if not descendants:continue
                center=pos[name];c=s=0.
                for d in descendants:
                    v,w=sub(pos[d],center),sub(targets[d],center)
                    c+=dot(v,w);s+=cross(v,w)
                if math.hypot(c,s)<1e-12:continue
                observed.add(name)
                delta=math.atan2(s,c)
                # Rotating every descendant's orientation by the same delta
                # preserves all descendant joint relations and both anchors.
                candidate=dict(theta)
                for d in self.descendants[name]:candidate[d]=wrapped(theta[d]+delta)
                p=self.fk(candidate);new=objective(p)
                req(new<=loss+1e-8,"nonmonotonic coordinate update")
                if new<loss:
                    theta,pos,loss=candidate,p,new
            performed+=1
            if prev-loss<1e-8:break
        residuals={b:math.dist(pos[b],v) for b,v in targets.items()}
        pair_gaps=[]
        for child,j in self.edges.items():
            parent=j["b"]
            if child in targets and parent in targets:
                length=math.hypot(*j["bBindAlignedOffsetXZCm"])
                desired=math.dist(targets[child],targets[parent])
                pair_gaps.append({"child":child,"parent":parent,"fixedProjectedLengthCm":length,
                                  "sampledProjectedLengthCm":desired,"unavoidablePairMismatchCm":abs(length-desired)})
        # Any pair mismatch gives a lower bound on max positional error via
        # triangle inequality. This is not a contact or dynamics tolerance.
        lower=max((j["unavoidablePairMismatchCm"]/2 for j in pair_gaps),default=0.)
        req(max(residuals.values())+1e-8>=lower,"geometric lower bound")
        return {"scope":"KINEMATIC_TARGET_PROPOSAL_NOT_ACTUATION","solverAdmission":False,
                "effectiveLimitsKnown":False,"physicalContactKnown":False,"sweeps":performed,
                "initialSquaredErrorCm2":initial,"finalSquaredErrorCm2":loss,
                "rmsObservedPositionErrorCm":math.sqrt(loss/len(targets)),"maxObservedPositionErrorCm":max(residuals.values()),
                "maxAnchorClosureCm":self.closure(pos,theta),"lowerBoundMaxPositionErrorCm":lower,
                "pairLengthDiagnostics":pair_gaps,"observedPositionResidualCm":residuals,
                "targetBoneOriginsXZCm":pos,
                "candidateBindAlignedAnglesRad":theta,
                "positionConstrainedRotationBones":sorted(observed),
                "orientationUnconstrainedByDescendantTargets":sorted(set(theta)-observed),
                "candidateRelativeAngleRad":{c:wrapped(theta[c]-theta[j["b"]]) for c,j in self.edges.items()},
                "unresolved":["effective joint limits","actual mass frame and inertia","actual collision/contact feasibility","native action selection/timing and drive targets"]}
def report(p):
    tree=Tree(p)
    return {"schema":"GP020-RIG-GETUP-GEOMETRIC-TARGETS-v1","sourceB010Sha256":p["source"]["b010RawSha256"],
            "sourceB004Sha256":p["source"]["rawPacketSha256"],"status":"PROPOSAL_ONLY_NOT_GETUP",
            "samples":[{"timeS":s["timeS"],**tree.fit({t["bone"]:t["pelvisRelativeXZCm"] for t in s["targets"]})}
                       for s in p["authoredSparseAction"]["times"]]}
if __name__=="__main__":
    import argparse,json
    from pathlib import Path
    parser=argparse.ArgumentParser()
    parser.add_argument("descriptor",type=Path)
    args=parser.parse_args()
    print(json.dumps(report(json.loads(args.descriptor.read_text(encoding="utf-8"))),indent=2,allow_nan=False))
