"""Conservative swept self-clearance gate for a proposed fixed-root FK path.

Not a contact solver, real-time trajectory or terrain/foreign-body clearance.
No unknown pair decision is substituted, no collision is disabled by this
module. A positive proof only covers geometric separation for enabled pairs.
"""
import math
from itertools import combinations
import authored_getup_plan as gp
import geometric_support as gs
import authored_projection as a

def req(ok,why):
    if not ok:raise ValueError(why)
def prove_swept_gap(evaluate,bound_cm,max_depth=8):
    """evaluate(t): signed geometric separation; bound is a conservative
    Lipschitz bound in cm per unit path parameter, NOT physical velocity.
    At each midpoint separation minus possible relative shape displacement
    lower-bounds true separation for the interval. Never treat finite
    sampling or unresolved tangency as a proof of clearance.
    """
    req(a.number(bound_cm) and bound_cm>=0 and type(max_depth) is int and 0<=max_depth<=10,"bounded sweep")
    samples={}
    def at(t):
        if t not in samples:
            v=evaluate(t);req(a.number(v),"finite separation")
            samples[t]=v
        return samples[t]
    for t in (0.,1.):
        if at(t)<0:return {"status":"OVERLAP_WITNESS","t":t,"separationCm":at(t),"samples":len(samples)}
    stack=[(0.,1.,0)];uncertain=0;lower=math.inf
    while stack:
        l,r,depth=stack.pop()
        mid=(l+r)/2;gap=at(mid)
        if gap<0:return {"status":"OVERLAP_WITNESS","t":mid,"separationCm":gap,"samples":len(samples)}
        certificate=gap-bound_cm*(r-l)/2
        if certificate>gs.EPS:
            lower=min(lower,certificate);continue
        if depth==max_depth:
            uncertain+=1;continue
        stack.extend([(mid,r,depth+1),(l,mid,depth+1)])
    return {"status":"SWEEP_CLEAR_GEOMETRIC_ONLY" if not uncertain else "UNPROVEN",
            "samples":len(samples),"unprovenIntervals":uncertain,
            "certifiedMinGapCm":lower if not uncertain and math.isfinite(lower) else None}

class Path:
    def __init__(self,tree,start,end,extra_radius):
        self.tree=tree;self.names=sorted(tree.bodies)
        req(set(start)==set(end)==set(extra_radius)==set(tree.bodies),"exact path/shape roster")
        req(all(a.number(v) and abs(v)<=4*math.pi for v in [*start.values(),*end.values()]),"explicit finite unwrapped orientations")
        req(all(a.number(v) and 0<=v<=1 for v in extra_radius.values()),"explicit bounded conservative expansion")
        self.start=dict(start);self.delta={n:end[n]-start[n] for n in self.names}
        self.core={n:gs.core(tree.bodies[n]["geometryInBindAlignedXZ"]) for n in self.names}
        self.extra=dict(extra_radius)
        # Bound local core motion via sum of actual parent anchor lever
        # lengths * absolute angle delta. Rounding disks are rotationally
        # invariant, so only core vertices contribute angular displacement.
        self.origin_bound={"pelvis":0.}
        for child in tree.order[1:]:
            edge=tree.edges[child];parent=edge["b"]
            req(edge["aBindAlignedOffsetXZCm"]==[0,0],"zero child-anchor contract")
            self.origin_bound[child]=self.origin_bound[parent]+math.hypot(*edge["bBindAlignedOffsetXZCm"])*abs(self.delta[parent])
        self.motion={n:self.origin_bound[n]+max(math.hypot(*v) for v in self.core[n][0])*abs(self.delta[n]) for n in self.names}
        self.cache={}
    def pose(self,t):
        req(a.number(t) and 0<=t<=1,"path parameter")
        if t not in self.cache:
            theta={n:self.start[n]+t*self.delta[n] for n in self.names};pos=self.tree.fk(theta)
            req(self.tree.closure(pos,theta)<=gs.EPS,"preserved authored anchors")
            self.cache[t]={n:([gp.add(pos[n],gp.rotate(v,theta[n])) for v in self.core[n][0]],
                             self.core[n][1]+self.extra[n]) for n in self.names}
        return self.cache[t]
    def separation(self,pair,t):
        shape=self.pose(t);return gs.signed_separation(shape[pair[0]],shape[pair[1]])
    def audit(self,policy,relative_intervals,max_depth=8):
        keys=set(combinations(self.names,2));req(set(policy)==keys,"exact all pair policy rows")
        req(all(v in ("UNKNOWN","CONTACT","SUPPRESS") for v in policy.values()),"explicit pair policy")
        unknown=sum(v=="UNKNOWN" for v in policy.values())
        out={"solverAdmission":False,"terrainClearance":"NOT_RUN","nativeEffectivePolicy":"NOT_INFERRED",
             "unknownPairs":unknown,"pairCount":len(keys),"effectiveLimitsProvided":relative_intervals is not None}
        if unknown:
            return {**out,"status":"BLOCKED_PAIR_POLICY","pairsChecked":0}
        if relative_intervals is None:
            return {**out,"status":"BLOCKED_LIMITS","pairsChecked":0}
        req(set(relative_intervals)==set(self.tree.edges),"exact unwrapped relative joint interval roster")
        conflicts=[]
        for child,j in self.tree.edges.items():
            parent=j["b"];lo,hi=relative_intervals[child]
            req(a.number(lo) and a.number(hi) and -math.pi<=lo<=hi<=math.pi,"reviewed nonwrapped interval")
            x=self.start[child]-self.start[parent];y=x+self.delta[child]-self.delta[parent]
            if min(x,y)<lo or max(x,y)>hi:conflicts.append(child)
        if conflicts:return {**out,"status":"JOINT_INTERVAL_CONFLICT","jointConflicts":sorted(conflicts),"pairsChecked":0}
        enabled=sorted(k for k in keys if policy[k]=="CONTACT")
        req(bool(enabled),"no enabled internal contact pairs: unsupported policy in this review")
        # Endpoint conflict is already sufficient to deny the whole path;
        # enumerate all endpoint witnesses instead of costly redundant sweeps.
        bad=[]
        for pair in enabled:
            gaps=[self.separation(pair,t) for t in (0.,1.)]
            if min(gaps)<0:
                t=0. if gaps[0]<=gaps[1] else 1.
                bad.append({"pair":pair,"t":t,"separationCm":min(gaps)})
        if bad:
            return {**out,"status":"ENDPOINT_OVERLAP","pairsChecked":len(enabled),"witnesses":bad,
                    "maxOverlapCm":max(-x["separationCm"] for x in bad),"sweptPairs":0}
        results=[]
        for pair in enabled:
            bound=sum(self.motion[n] for n in pair)
            r=prove_swept_gap(lambda t:self.separation(pair,t),bound,max_depth)
            results.append({"pair":pair,"motionBoundCm":bound,**r})
        status="SWEEP_CLEAR_GEOMETRIC_ONLY"
        if any(x["status"]=="OVERLAP_WITNESS" for x in results):status="SWEEP_OVERLAP"
        elif any(x["status"]=="UNPROVEN" for x in results):status="SWEEP_UNPROVEN"
        return {**out,"status":status,"pairsChecked":len(enabled),"sweptPairs":len(enabled),"results":results}
