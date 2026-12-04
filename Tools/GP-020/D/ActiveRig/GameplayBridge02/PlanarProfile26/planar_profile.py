#!/usr/bin/env python3
"""Offline, data-only planar constraint profile. No UE/solver API or admission.
Generate and validate against the exact CP38 native log and canonical capture code.
All angles describe the captured pose (NOT asset bind/rest pose).
"""
import argparse, copy, hashlib, json, math, re, pathlib
from math import sin, cos, atan2, acos, sqrt, pi, hypot, radians, tan
LOG_SHA="46d39f05f3dde7e2d2b2876050b459e95b14c9e567200757b363d8cb61485c3e"
CAPTURE_SHA="abc39c3d75bb3c61e95e7a6e58b1a729fa93cba89fa2e147808f2f701f991045"
STAMP=(123,1,1,14,2)
AXIS=(0.,-1.,0.)
def require(x,msg):
    if not x: raise ValueError(msg)
def sha(b): return hashlib.sha256(b).hexdigest()
def nums(s,n):
    v=tuple(map(float,s.split(",")))
    require(len(v)==n and all(math.isfinite(x) for x in v),"bad finite vector")
    return v
def add(a,b): return tuple(x+y for x,y in zip(a,b))
def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def norm(a): return math.sqrt(sum(x*x for x in a))
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def conj(q): return (-q[0],-q[1],-q[2],q[3])
def mul(a,b):
    x,y,z,w=a; X,Y,Z,W=b
    return (w*X+x*W+y*Z-z*Y,w*Y-x*Z+y*W+z*X,w*Z+x*Y-y*X+z*W,w*W-x*X-y*Y-z*Z)
def normalized(q):
    n=norm(q);require(n>1e-14,"singular quaternion")
    return tuple(x/n for x in q)
def rotate(q,v): return mul(mul(q,(*v,0.)),conj(q))[:3]
def ue_quat(pyr):
    # UE 5.8.1 FRotator::Quaternion: Pitch, Yaw, Roll (degrees).
    p,y,r=(radians(x)/2 for x in pyr)
    sp,cp,sy,cy,sr,cr=sin(p),cos(p),sin(y),cos(y),sin(r),cos(r)
    return normalized((cr*sp*sy-sr*cp*cy,-cr*sp*cy-sr*cp*sy,cr*cp*sy-sr*sp*cy,cr*cp*cy+sr*sp*sy))
def transform(s):
    t,r,k=s.split("|"); pos,pyr,scale=nums(t,3),nums(r,3),nums(k,3)
    require(scale==(1.,1.,1.),"printed frame not unit scale")
    return pos,ue_quat(pyr)
def compose(body,local):
    p,q=body; v,r=local
    return add(p,rotate(q,v)),normalized(mul(q,r))
def relative(a,b,t):
    # A (child) held fixed; B (parent) changes by positive X->Z about world -Y.
    return normalized(mul(mul(conj(a),(0.,-sin(t/2),0.,cos(t/2))),b))
def angles(q):
    if q[3]<0: q=tuple(-x for x in q)
    d=hypot(q[0],q[3])
    if d<1e-14: return None
    twist=normalized((q[0],0.,0.,q[3]))
    swing=normalized(mul(q,conj(twist)))
    return (2*atan2(twist[0],twist[3]),2*atan2(hypot(swing[1],swing[2]),swing[3]),
            4*atan2(swing[2],1+swing[3]),4*atan2(swing[1],1+swing[3]))
def margins(q,limits):
    a=angles(q)
    if a is None:return (-pi,-pi)
    t,s,z,y=a; lt,l1,l2=limits
    cone=l1-abs(s) if abs(l1-l2)<=1e-3 else 1-(y/l2)**2-(z/l1)**2
    return lt-abs(t),cone
def roots(a,b,c):
    # a+b*cos(theta)+c*sin(theta)=0. Closed interval over [-pi,pi].
    r=hypot(b,c)
    if r<1e-14 or abs(a)>r+1e-14:return []
    phase=atan2(c,b); delta=acos(max(-1.,min(1.,-a/r)))
    return sorted(set((x+pi)%(2*pi)-pi for x in (phase-delta,phase+delta)))
def quad_coeff(u,v,weights,constant=0.):
    return (sum(w*(x*x+y*y)/2 for x,y,w in zip(u,v,weights))+constant,
            sum(w*(x*x-y*y)/2 for x,y,w in zip(u,v,weights)),
            sum(w*x*y for x,y,w in zip(u,v,weights)))
def circular_intersection(a,b,limits):
    # q(theta)=u*cos(theta/2)+v*sin(theta/2).
    # twist |angle|<=L_t iff tan(L_t/2)^2*w^2-x^2>=0;
    # circular swing <=L_s iff x^2+w^2>=cos(L_s/2)^2.
    lt,l1,l2=limits;require(abs(l1-l2)<=1e-3,"not circular")
    u=relative(a,b,0.);v=relative(a,b,pi)
    # relative(pi) uses sin(pi/2)=1, cos(pi/2)~0; compute coefficient directly.
    v=mul(mul(conj(a),(0.,-1.,0.,0.)),b)
    require(abs(dot(u,v))<1e-12 and abs(norm(v)-1)<1e-12,"trajectory basis")
    cs=[quad_coeff(u,v,(-1.,0.,0.,tan(lt/2)**2)),
        quad_coeff(u,v,(1.,0.,0.,1.),-cos(l1/2)**2)]
    def f(t):return [A+B*cos(t)+C*sin(t) for A,B,C in cs]
    pts=sorted(set([-pi,pi]+[x for c in cs for x in roots(*c)]))
    segments=[]
    for lo,hi in zip(pts,pts[1:]):
        if min(f((lo+hi)/2))>=0:
            if segments and abs(segments[-1][1]-lo)<1e-12:segments[-1][1]=hi
            else:segments.append([lo,hi])
    # Isolated tangencies are not intervals; report explicitly.
    tangencies=[t for t in pts if min(f(t))>=-1e-12 and not any(l-1e-12<=t<=h+1e-12 for l,h in segments)]
    return segments,tangencies,cs
def ellipse_preview(a,b,limits,n=8192):
    # Numerical brackets for the source-defined ellipse; NOT a completeness
    # certificate (could miss tangencies/narrow islands). Never authorize.
    def ok(t):return min(margins(relative(a,b,t),limits))>=0
    prev=-pi; inside=ok(prev); start=prev if inside else None; out=[]
    for i in range(1,n+1):
        t=-pi+2*pi*i/n; new=ok(t)
        if inside!=new:
            lo,hi=prev,t
            for _ in range(52):
                m=(lo+hi)/2
                if ok(m)==inside:lo=m
                else:hi=m
            root=(lo+hi)/2
            if inside:out.append([start,root]);start=None
            else:start=root
        inside=new;prev=t
    if inside:out.append([start,pi])
    return out
def fields(line):
    return dict(re.findall(r"([a-zA-Z0-9_]+)=([^\s]+)",line))
def indexed(lines,kind,key):
    out={}
    for line in lines:
        if kind+" " not in line:continue
        row=fields(line.split(kind+" ",1)[1]);k=row[key]
        require(k not in out,"duplicate "+kind+" "+k);out[k]=row
    return out
def derive(log,source):
    require(sha(log)==LOG_SHA,"wrong log SHA")
    require(sha(source)==CAPTURE_SHA,"wrong capture code SHA")
    lines=log.decode("utf-8-sig").splitlines();cpp=source.decode()
    table=re.search(r"constexpr JointKey RigJoints\[\]=\{(.*?)\};",cpp,re.S)
    require(table is not None,"missing roster declaration")
    roster=re.findall(r'\{TEXT\("([^"]+)"\),TEXT\("([^"]+)"\),TEXT\("([^"]+)"\),TEXT\("([^"]+)"\)\}',table[1])
    require(len(roster)==22 and len(set(x[3] for x in roster))==22,"canonical roster")
    expected={name:(template,child,parent) for template,child,parent,name in roster}
    bod=indexed(lines,"GP020_RIG_PREP02_BODY","bone")
    raw=indexed(lines,"GP020_RIG_PREP02_JOINT","joint")
    lim=indexed(lines,"GP020_RIG_JOINT_LIMIT24","joint")
    require(len(bod)==23 and set(raw)==set(lim)==set(expected),"22/23 roster closure")
    marker=[fields(x.split("GP020_RIG_MESH17 ",1)[1]) for x in lines if "GP020_RIG_MESH17 " in x]
    require(len(marker)==1 and tuple(int(marker[0][k]) for k in ("native_frame","app_frame","epoch","revision","generation"))==STAMP,"capture identity")
    indices=set(); rows=[]
    for name in sorted(expected,key=lambda k:int(lim[k]["index"])):
        template,child,parent=expected[name];j=raw[name];s=lim[name];i=int(s["index"])
        require(0<=i<22 and i not in indices and int(j["asset_index"])==i,"asset index")
        indices.add(i)
        require((j["child"],j["parent"])==(child,parent) and child in bod and parent in bod and child!=parent,"ordered endpoint identity")
        require(tuple(int(j[k]) for k in ("native_frame","app_frame"))==STAMP[:2] and
                tuple(int(s[k]) for k in ("app_frame","epoch","revision","generation"))==STAMP[1:],"boundary identity")
        require(s["source"]=="1" and s["mapped"]=="0" and s["applied"]=="0","source not CP38")
        for b in (bod[child],bod[parent]):require(tuple(int(b[k]) for k in ("native_frame","app_frame"))==STAMP[:2],"body boundary")
        require(s["linear_modes"]=="2,2,2" and (s["twist"],s["swing1"],s["swing2"])==("1","1","1"),"unsupported motion modes")
        require(s["linear_drives"]==s["angular_drives"]=="0","unsupported drive")
        limits=nums(s["angular_limits_named_rad"],3);require(all(0<x<pi for x in limits),"bad limits")
        a_body=transform(bod[child]["body_world"]);b_body=transform(bod[parent]["body_world"])
        a_mass=transform(bod[child]["mass_world"]);b_mass=transform(bod[parent]["mass_world"])
        a_local=transform(j["native_a"]);b_local=transform(j["native_b"])
        a_pos,a=compose(a_body,a_local);b_pos,b=compose(b_body,b_local)
        # Verify the full Euler reconstruction against independent high-precision
        # X axes in CP38; no inference of rotation about X from those axes.
        err=max(norm(sub(rotate(a,(1.,0.,0.)),nums(s["twist_axis_a"],3))),
                norm(sub(rotate(b,(1.,0.,0.)),nums(s["twist_axis_b"],3))))
        require(err<1e-5,"diagnostic reconstruction disagrees with native axes: "+name) # preview only, NEVER a native admission tolerance
        anchor_a=sub(a_pos,a_mass[0]);anchor_b=sub(b_pos,b_mass[0]);res=sub(b_pos,a_pos)
        start=angles(relative(a,b,0.));require(start is not None,"singular capture")
        circular=abs(limits[1]-limits[2])<=1e-3
        if circular:
            intervals,tangencies,coeff=circular_intersection(a,b,limits)
            # Verify analytic interval closure against independent decomposition.
            for lo,hi in intervals:
                require(min(margins(relative(a,b,(lo+hi)/2),limits))>=-1e-10,"interval interior")
                for t in (lo,hi):
                    require(min(margins(relative(a,b,t),limits))>=-1e-8,"interval endpoint")
                    if abs(t)<pi-1e-7: require(abs(min(margins(relative(a,b,t),limits)))<1e-8,"nonboundary endpoint")
            # Cross-check 721 points, excluding exactly-on-boundary samples.
            for k in range(721):
                t=-pi+2*pi*k/720
                m=min(margins(relative(a,b,t),limits));in_interval=any(lo<=t<=hi for lo,hi in intervals)
                if abs(m)>1e-9:require(in_interval==(m>=0),"interval sample disagreement")
            method="ANALYTIC_CIRCULAR_ROUNDED_FRAMES"
        else:
            intervals=ellipse_preview(a,b,limits);tangencies=None;coeff=None
            method="SAMPLED_ELLIPTICAL_PREVIEW_NOT_COMPLETE"
        # Zero is the captured relative 2D reference, not a measured bind/rest
        # pose. For a hinge holding A's connector, B COM must translate by the
        # projected residual at zero; we report, never perform, that correction.
        flags=tuple(int(x) for x in s["soft"].split(","))
        require(len(flags)==3 and all(x in (0,1) for x in flags),"soft flags")
        rows.append(dict(index=i,name=name,template=template,child=child,parent=parent,
             sourceTransforms=dict(LocalA=j["native_a"],LocalB=j["native_b"],
               BodyWorldA=bod[child]["body_world"],BodyWorldB=bod[parent]["body_world"],
               MassWorldA=bod[child]["mass_world"],MassWorldB=bod[parent]["mass_world"],
               rawScaleA=j["raw_scale_a"],rawScaleB=j["raw_scale_b"]),
             reconstructedConnectorQuaternionA=list(a),reconstructedConnectorQuaternionB=list(b),
             axisCheckMax=err,anchorA_cm_XZ=[anchor_a[0],anchor_a[2]],anchorB_cm_XZ=[anchor_b[0],anchor_b[2]],
             anchorWorldA_cm=list(a_pos),anchorWorldB_cm=list(b_pos),anchorResidual_cm=list(res),
             projectedAnchorResidual_cm=hypot(res[0],res[2]),requiredParentComShiftAtZero_cm=[-res[0],-res[2]],
             zeroRad=0.,zeroDefinition="CAPTURED_WORLD_XZ_BODY_ORIGINS_AT_ZERO_ROTATION; B_RELATIVE_TO_A; NOT_BIND_REST",
             referenceTwistSwingSwing1Swing2Rad=list(start),zeroInGeometricRange=min(margins(relative(a,b,0.),limits))>=0,
             limitsNamedRad=list(limits),geometricIntervalsRad=intervals,isolatedTangenciesRad=tangencies,
             circularInequalityCoefficients=coeff,method=method,softSourceFlags=list(flags),
             softness=dict(policy="REFUSE_HARD_SUBSTITUTION",sourceStiffness=float(s["stiffness"]),
               effectiveSoftTwistStiffness=None,effectiveSoftTwistDamping=None,
               effectiveSoftSwingStiffness=None,effectiveSoftSwingDamping=None,angularSoftForceMode=None,
               solverOverrideProvenance=None),
             sourceGap=s["source_gap"],geometryGap=s["geometry_gap"],
             runtimePlanarLimit=None,runtimeAnchor=None,
             disposition="REJECT_RUNTIME_SOFTNESS_AND_EXACT_FRAME_UNPROVEN"))
    require(indices==set(range(22)),"missing index")
    return dict(schema="GP020-RIG-PLANAR-PROFILE-26/v1",logSHA256=LOG_SHA,captureSHA256=CAPTURE_SHA,
      stamp=dict(zip(("native","tick","epoch","revision","generation"),STAMP)),player=int(marker[0]["player"]),
      capsule=int(marker[0]["capsule"]),rotationAxis=list(AXIS),precision="FTransform::ToString six decimals; not exact quaternions",
      scope="GEOMETRIC_PREVIEW_ONLY",admission=False,rows=rows)
def validate(profile,log,source):
    expected=derive(log,source)
    # Compare canonical typed serialization; prevents bool/int equality,
    # null substitutions, reordered identities, extra fields and non-finite.
    a=json.dumps(profile,sort_keys=True,allow_nan=False,separators=(",",":"))
    b=json.dumps(expected,sort_keys=True,allow_nan=False,separators=(",",":"))
    require(a==b,"profile mismatch to pinned source")
    return len(expected["rows"])
def selftest(profile,log,source):
    require(validate(profile,log,source)==22,"positive")
    mutations=[
      ("name",lambda p:p["rows"][0].update(name="other")),
      ("ordered endpoint",lambda p:p["rows"][0].update(child="pelvis",parent="spine_01")),
      ("duplicate index",lambda p:p["rows"][1].update(index=0)),
      ("anchor",lambda p:p["rows"][0]["anchorA_cm_XZ"].__setitem__(0,10.)),
      ("zero",lambda p:p["rows"][0].update(zeroRad=0.1)),
      ("interval",lambda p:p["rows"][0].update(geometricIntervalsRad=[[-.17453292,.17453292]])),
      ("softness",lambda p:p["rows"][0]["softness"].update(policy="HARD_LIMIT")),
      ("runtime authorization",lambda p:p.update(admission=True)),
      ("missing joint",lambda p:p["rows"].pop()),
      ("stamp",lambda p:p["stamp"].update(epoch=2)),
      ("raw transform",lambda p:p["rows"][0]["sourceTransforms"].update(LocalA="0,0,0|0,0,0|1,1,1")),
      ("stale source",lambda p:p.update(logSHA256="0"*64)),
    ]
    for name,change in mutations:
        p=copy.deepcopy(profile);change(p)
        try:validate(p,log,source)
        except ValueError:continue
        raise RuntimeError("accepted tamper: "+name)
    # Direct synthetic mathematical controls are not asset evidence.
    a=(0.,0.,0.,1.);b=a
    seg,_,_=circular_intersection(a,b,(.2,.3,.3))
    require(len(seg)==1 and abs(seg[0][0]+.3)<1e-10 and abs(seg[0][1]-.3)<1e-10,"identity cone control")
    # Positive rotation about -Y produces X->Z, and inverse source order
    # changes the reference angle convention (not a sign-guess).
    require(norm(sub(rotate(relative(a,b,pi/2),(1.,0.,0.)),(0.,0.,1.)))<1e-12,"axis sign")
    return {"positive":1,"tamperRejected":len(mutations),"mathControls":2}
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("log",type=pathlib.Path);ap.add_argument("capture",type=pathlib.Path)
    ap.add_argument("profile",type=pathlib.Path);ap.add_argument("--validate",action="store_true")
    ap.add_argument("--selftest",action="store_true")
    args=ap.parse_args();log=args.log.read_bytes();source=args.capture.read_bytes()
    if args.validate: p=json.loads(args.profile.read_text(encoding="utf-8"));validate(p,log,source)
    else:
        p=derive(log,source)
        with args.profile.open("x",encoding="utf-8",newline="\n") as f:json.dump(p,f,indent=2,allow_nan=False);f.write("\n")
    print(json.dumps({"rows":len(p["rows"]),"first":p["rows"][0],"allMethods":{m:sum(r["method"]==m for r in p["rows"]) for m in set(r["method"] for r in p["rows"])},"tests":selftest(p,log,source) if args.selftest else None},indent=2))
if __name__=="__main__":main()
