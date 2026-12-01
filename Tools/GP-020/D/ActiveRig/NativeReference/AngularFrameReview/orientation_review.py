"""Exact authored 3D constraint-frame orientation along a planar FK target.
No Chaos Swing1/Swing2/Twist mode semantics or live limits are inferred.
Output is parent-frame-to-child-frame relative SO(3), not a drive command.
"""
import math
import authored_projection as a
import authored_getup_plan as gp

NORMAL=(0.,-1.,0.)  # X/Z right-handed plane: +X cross +Z = -Y
FIELDS=("primaryInCapsule","secondaryInCapsule","crossInCapsule")
# Numerical repair tolerance only, based on the serialized B010 frame
# precision (<1e-6); never a permitted angular constraint error.
SERIALIZED_REPAIR=3e-6
AXIS_ALIGNMENT=1e-6

def req(ok,why):
    if not ok:raise ValueError(why)
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def scale(a,s):return tuple(x*s for x in a)
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def unit(v):
    req(a.vector(list(v),3),"finite basis")
    n=math.sqrt(dot(v,v));req(n>1e-12,"nonzero axis")
    return scale(v,1/n)
def orthonormal_frame(frame):
    p,q,r=[tuple(frame[k]) for k in FIELDS]
    u=unit(p);v=unit(sub(q,scale(u,dot(q,u))));w=unit(cross(u,v))
    axes=(u,v,w)
    repair=max(math.dist(x,y) for x,y in zip((p,q,r),axes))
    req(repair<=SERIALIZED_REPAIR,"serialized frame is not proper rigid basis within numerical repair")
    return axes,repair
def rotate(v,theta):
    # Positive Box2D angle rotates +X toward +Z.
    c,s=math.cos(theta),math.sin(theta);x,y,z=v
    return (c*x-s*z,y,s*x+c*z)
def relative(child,parent,delta):
    req(a.number(delta) and abs(delta)<=8*math.pi,"explicit bounded angle")
    # Columns: actual child frame axes expressed in the parent frame.
    return [[dot(row,rotate(col,delta)) for col in child] for row in parent]
def rotation_det(m):return dot(m[0],cross(m[1],m[2]))
def validate_rotation(m):
    req(abs(rotation_det(m)-1)<1e-10,"proper relative rotation")
    for i in range(3):
        for j in range(3):req(abs(dot(m[i],m[j])-(1 if i==j else 0))<1e-10,"orthonormal relative rotation")
def alignment(child,parent):
    # Only same signed local-axis alignment is reducible to a pure
    # axis rotation. Near-axis and oblique frames are not rounded to it.
    u=[dot(NORMAL,x) for x in child];v=[dot(NORMAL,x) for x in parent]
    for i in range(3):
        if abs(abs(u[i])-1)<=AXIS_ALIGNMENT and abs(abs(v[i])-1)<=AXIS_ALIGNMENT and u[i]*v[i]>0 and all(abs(u[j])<=AXIS_ALIGNMENT and abs(v[j])<=AXIS_ALIGNMENT for j in range(3) if j!=i):
            return {"localAxis":i,"sign":1 if v[i]>0 else -1}
    return None
def axis_angle(m,i):
    j,k=(i+1)%3,(i+2)%3
    return math.atan2(m[k][j]-m[j][k],m[j][j]+m[k][k])
def inspect_joint(j,deltas):
    A,ar=orthonormal_frame(j["aFrame"]);B,br=orthonormal_frame(j["bFrame"])
    aligned=alignment(A,B);bind=relative(A,B,0.)
    validate_rotation(bind)
    rows=[]
    for delta in deltas:
        m=relative(A,B,delta);validate_rotation(m)
        row={"deltaRad":delta,"parentToChildBasis":m}
        if aligned:
            i=aligned["localAxis"];off=axis_angle(bind,i);want=gp.wrapped(off+aligned["sign"]*delta);got=axis_angle(m,i)
            # Guard mathematical reduction, not native motion mode.
            req(abs(gp.wrapped(got-want))<1e-9 and all(abs(m[i][x]-(1 if x==i else 0))<2e-6 and abs(m[x][i]-(1 if x==i else 0))<2e-6 for x in range(3)),"axis reduction inconsistent")
            row["signedLocalAxisAngleRad"]=got
        else:row["signedLocalAxisAngleRad"]=None
        rows.append(row)
    return {"id":j["id"],"child":j["a"],"parent":j["b"],"basisRepairMax":max(ar,br),
            "classification":"PURE_AXIS_AUTHORING" if aligned else "MIXED_AXIS_AUTHORING",
            "aligned":aligned,"bindRelativeBasis":bind,
            "bindAngleRad":axis_angle(bind,aligned["localAxis"]) if aligned else None,
            "planarLimitRad":None,"effectiveProfile":"UNKNOWN","nativeAxisMode":"UNKNOWN",
            "solverAdmission":False,"targets":rows}
def report(p):
    tree=gp.Tree(p);fits=[tree.fit({v["bone"]:v["pelvisRelativeXZCm"] for v in s["targets"]}) for s in p["authoredSparseAction"]["times"]]
    result=[]
    for j in p["joints"]:
        deltas=[fit["candidateRelativeAngleRad"][j["a"]] for fit in fits]
        result.append(inspect_joint(j,deltas))
    return {"schema":"GP020-RIG-AUTHORED-ANGULAR-FRAME-v1","sourceB010Sha256":p["source"]["b010RawSha256"],
            "scope":"AUTHORING_ORIENTATION_ONLY","solverAdmission":False,"pureAxisCount":sum(r["aligned"] is not None for r in result),
            "mixedAxisCount":sum(r["aligned"] is None for r in result),"targetCount":len(fits),"joints":result}
