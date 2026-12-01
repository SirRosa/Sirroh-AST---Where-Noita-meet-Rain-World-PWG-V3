"""DEC-008 B001 static descriptor/projection math, never a runtime rig.
No inferred pose, mass, inertia, constraint interval or actual contact.
Shape-frame input must be independently measured in common X/Y/Z.
All numerical geometry is in cm until explicit solver SI conversion.
"""
import math
import json
from pathlib import Path
import argparse
import sys

def number(v):
    return isinstance(v,(int,float)) and not isinstance(v,bool) and math.isfinite(v)

def vector(v,n):
    return isinstance(v,list) and len(v)==n and all(number(x) for x in v)

def dot(a,b):
    return sum(x*y for x,y in zip(a,b))

def cross(a,b):
    return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]

def validate_authored(p):
    """Checks the actual pinned B001 *static metadata* only."""
    if p.get("schema")!="GP020-RIG-AUTHORED-B001-v1" or p.get("status")!="AUTHORED_PARTIAL_NOT_RUNTIME_DESCRIPTOR":
        raise ValueError("not B001 static descriptor")
    if p["assets"]["effectiveBindingVerified"] is not False or p["assets"]["capsuleEffectiveMassKg"] is not None:
        raise ValueError("effective data not part of B001")
    bodies=p["bodies"];joints=p["joints"];summary=p["summary"]
    if len(bodies)!=23 or len(joints)!=22:
        raise ValueError("actual B001 counts")
    by={b["bone"]:b for b in bodies}
    if len(by)!=len(bodies) or len({b["setup"] for b in bodies})!=len(bodies):
        raise ValueError("duplicate identity")
    count={"CAPSULE":0,"BOX":0}
    mass=[];missing=[]
    for b in bodies:
        if any(b[k] is not None for k in ("effectiveMassKg","effectiveComCm","effectiveInertiaKgM2")):
            raise ValueError("B001 does not contain effective measurements")
        if type(b["overrideEnabled"]) is not bool:
            raise ValueError("unknown override state")
        if b["overrideEnabled"]:
            m=b["authoredMassOverrideKg"]
            if not number(m) or m<=0 or b["disabledOverrideValueKg"] is not None:
                raise ValueError("invalid active authored override")
            mass.append(m)
        else:
            if b["authoredMassOverrideKg"] is not None:
                raise ValueError("disabled mass override must not be used")
            missing.append(b["bone"])
        s=b["shape"];typ=s["type"]
        if typ not in count or not vector(s["centerInBoneCm"],3) or not vector(s["ueRotatorDegrees"],3):
            raise ValueError("unsupported authored shape")
        dims=s["dimensionsCm"]
        if not vector(dims,3 if typ=="BOX" else 2) or any(x<=0 for x in dims):
            raise ValueError("bad authored dimensions")
        count[typ]+=1
    if count!={"CAPSULE":19,"BOX":4} or len(mass)!=22 or missing!=["neck_02"] or abs(sum(mass)-72.5)>1e-6:
        raise ValueError("B001 authored geometry/override coverage mismatch")
    if not math.isclose(summary["enabledMassOverrideSumKg"],sum(mass),abs_tol=1e-6):
        raise ValueError("authored override sum mismatch")
    parents={}
    ids=set()
    for j in joints:
        a,b=j["a"],j["b"]
        if j["id"] in ids or a==b or a not in by or b not in by or a in parents:
            raise ValueError("constraint closure/identity")
        ids.add(j["id"]);parents[a]=b
        if j["effectivePlanarLimitRad"] is not None:
            raise ValueError("B001 cannot establish planar joint interval")
        for key in ("aAnchorCm","bAnchorCm","aPrimary","aSecondary","bPrimary","bSecondary"):
            val=j[key]
            if val is not None and not vector(val,3):
                raise ValueError("invalid authored frame field")
        if {p["name"] for p in j["profiles"]}!={"Expanded","NoLimit"} or len(j["profiles"])!=2:
            raise ValueError("authored profile closure")
        for axes in [j["defaultAxes"],*(p["axes"] for p in j["profiles"])]:
            if len(axes)!=3 or {a["axis"] for a in axes}!={"Swing1","Swing2","Twist"}:
                raise ValueError("authored 3D axis closure")
            for a in axes:
                deg,rad=a["limitDegrees"],a["limitRad"]
                if deg is None:
                    if rad is not None: raise ValueError("missing serialized limit")
                elif not number(deg) or not number(rad) or not math.isclose(rad,math.radians(deg),abs_tol=1e-12):
                    raise ValueError("angle unit conversion")
                # Null motion is deliberately not interpreted as FREE.
                if a["motion"] not in (None,"ACM_Limited","ACM_Free","ACM_Locked"):
                    raise ValueError("unknown authored motion")
    roots=set(by)-set(parents)
    if roots!={"pelvis"}:
        raise ValueError("actual constraint root")
    def chain(n):
        out=[n]
        while n in parents:
            n=parents[n]
            if n in out: raise ValueError("constraint cycle")
            out.append(n)
        if out[-1]!="pelvis":raise ValueError("disconnected body")
        return out
    for name in by:chain(name)
    support=p["supportCandidates"]
    if len(support)!=4 or {x["bone"] for x in support}!={"foot_l","foot_r","hand_l","hand_r"}:
        raise ValueError("actual support mapping")
    for s in support:
        name=s["bone"];dims=by[name]["shape"]["dimensionsCm"]
        if by[name]["shape"]["type"]!="BOX" or s["chainToPelvis"]!=chain(name) or s["boxDimensionsCm"]!=dims:
            raise ValueError("support chain/dimensions")
        if not vector(s["intrinsicWidthBoundsCm"],2) or not math.isclose(s["intrinsicWidthBoundsCm"][0],min(dims)) or not math.isclose(s["intrinsicWidthBoundsCm"][1],math.hypot(*dims)):
            raise ValueError("intrinsic width bound")
        if s["actualXZSupportWidthCm"] is not None or s["actualContact"] is not None:
            raise ValueError("B001 did not measure support/contact")
    if summary["explicitAnchor1Count"]!=sum(j["aAnchorCm"] is not None for j in joints) or summary["explicitAnchor2Count"]!=sum(j["bAnchorCm"] is not None for j in joints):
        raise ValueError("serialized anchor coverage")
    return {"bodyCount":len(bodies),"constraintCount":len(joints),"root":"pelvis",
            "authoredOverrideSumKg":sum(mass),"unknownEffectiveMassCount":len(bodies),
            "missingSerializedAnchorA":sum(j["aAnchorCm"] is None for j in joints),
            "shapeCounts":count,"status":"AUTHORED_STRUCTURE_PASS_NOT_NATIVE_RUNTIME"}

def frame_data(frame):
    # Axes are actual measured local +X,+Y,+Z unit directions in the
    # same frame/time. No use of arbitrary Euler order or facing guess.
    if not isinstance(frame,dict):
        raise ValueError("missing measured common frame")
    c,axes,scale=frame.get("originCm"),frame.get("axes"),frame.get("uniformScale")
    if not vector(c,3) or not isinstance(axes,list) or len(axes)!=3 or any(not vector(a,3) for a in axes):
        raise ValueError("missing frame position/orientation")
    if not number(scale) or scale<=0:
        raise ValueError("verified uniform scale required")
    if any(abs(dot(a,a)-1)>1e-6 for a in axes) or any(abs(dot(axes[i],axes[j]))>1e-6 for i in range(3) for j in range(i)):
        raise ValueError("nonorthonormal frame")
    if dot(cross(axes[0],axes[1]),axes[2])<1-1e-6:
        raise ValueError("reflected or invalid frame; mirror convention must be explicit")
    return c,axes,scale

def transform(local,frame):
    if not vector(local,3):
        raise ValueError("explicit local point required")
    c,axes,scale=frame_data(frame)
    return [c[i]+scale*sum(local[j]*axes[j][i] for j in range(3)) for i in range(3)]

def hull_xz(points):
    # Orthogonal projection of an oriented 3D box: convex hull of all 8
    # corners, not an axis-aligned rectangle or cross-section.
    points=sorted(set(tuple(p) for p in points))
    def turn(o,a,b):
        return (a[0]-o[0])*(b[1]-o[1])-(a[1]-o[1])*(b[0]-o[0])
    def half(seq):
        h=[]
        for p in seq:
            while len(h)>1 and turn(h[-2],h[-1],p)<=1e-10:h.pop()
            h.append(p)
        return h
    if len(points)<3:
        raise ValueError("degenerate projection")
    h=half(points)[:-1]+half(reversed(points))[:-1]
    if len(h)<3 or len(h)>8:
        raise ValueError("invalid convex projection")
    return [list(x) for x in h]

def project_shape(shape,frame):
    """Geometry calculation only; frame origin is the *shape center*.
    Native common-frame evidence required independently before use.
    """
    c,axes,scale=frame_data(frame)
    typ=shape.get("type");dims=shape.get("dimensionsCm")
    if typ=="BOX":
        if not vector(dims,3) or any(x<=0 for x in dims):
            raise ValueError("box dimensions")
        from itertools import product
        corners=[transform([sign[i]*dims[i]/2 for i in range(3)],frame)
                 for sign in product((-1,1),repeat=3)]
        hull=hull_xz([[x[0],x[2]] for x in corners])
        return {"type":"CONVEX_POLYGON","verticesCm":hull,
                "widthXCm":max(p[0] for p in hull)-min(p[0] for p in hull),
                "heightZCm":max(p[1] for p in hull)-min(p[1] for p in hull)}
    if typ=="CAPSULE":
        if not vector(dims,2) or any(x<=0 for x in dims):
            raise ValueError("capsule radius/cylinder length")
        radius,length=dims
        a=transform([0,0,-length/2],frame);b=transform([0,0,length/2],frame)
        p,q=[a[0],a[2]],[b[0],b[2]]
        radius*=scale
        return {"type":"CIRCLE" if math.dist(p,q)<=1e-8 else "CAPSULE",
                "aCm":p,"bCm":q,"radiusCm":radius,
                "widthXCm":abs(q[0]-p[0])+2*radius,
                "heightZCm":abs(q[1]-p[1])+2*radius}
    raise ValueError("unsupported shape")

def anchor_closure(joint,frame_a,frame_b):
    """Body/bone frame basis and effective anchor offset must be measured.
    A T3D omitted Pos1 is not a zero vector. No accepted closure inferred.
    """
    a=transform(joint.get("aAnchorCm"),frame_a)
    b=transform(joint.get("bAnchorCm"),frame_b)
    return {"anchorA_XZCm":[a[0],a[2]],"anchorB_XZCm":[b[0],b[2]],
            "closureXZCm":math.hypot(a[0]-b[0],a[2]-b[2]),
            "closure3DCm":math.dist(a,b)}

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("descriptor")
    args=ap.parse_args()
    try:
        p=json.loads(Path(args.descriptor).read_text(encoding="utf-8"))
        print(json.dumps(validate_authored(p),indent=2))
    except Exception as e:
        print("AUTHORED_DESCRIPTOR_INVALID",type(e).__name__,str(e))
        return 1
    print("B001 static evidence only; effective shape frames/mass/COM/inertia/limits/action missing. No production descriptor.")
    return 0

if __name__=="__main__":
    sys.exit(main())
