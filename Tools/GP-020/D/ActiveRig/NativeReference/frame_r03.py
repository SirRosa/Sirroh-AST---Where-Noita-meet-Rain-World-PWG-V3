"""DEC-011 R03: read-only frame supplement; no chooser/animation re-evaluation.
Source-verified UE 5.8.1 CL56057345 routes, actual runtime preflight mandatory.
No mutation, spawn, compile, asset export or PIE. Tester owns host isolation.
Run only from pinned files, with exact prior evidence and fresh isolated Saved.
"""
import json
import math
import os
from pathlib import Path
import traceback
import hashlib
import native_capture as n
import authored_projection as a

B002_SHA="6c23c3f2c3e1912cf60be477ad075ba17386e39db6c450a97964447013ac2a80"
EXPECTED_ENGINE="5.8.1-56057345+++UE5+Release-5.8"
CAPSULE="/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C:Capsule_GEN_VARIABLE"
IDENTITY={"originCm":[0.,0.,0.],"axes":[[1.,0.,0.],[0.,1.,0.],[0.,0.,1.]],"uniformScale":1.}
TOL=1e-5 # arithmetic comparator, NOT acceptance of physical anchor error

def req(condition,why):
    if not condition: raise ValueError(why)

def sha(p):
    p=n.clean_path(str(p))
    req(p.is_file() and p.stat().st_size<=32*1024*1024,"bounded exact evidence file")
    return hashlib.sha256(p.read_bytes()).hexdigest()

def verified_json(p,expected):
    req(sha(p)==expected,"evidence hash mismatch: "+p.name)
    return json.loads(p.read_text(encoding="utf-8-sig"))

def vec(v):
    x=[float(v.x),float(v.y),float(v.z)]
    req(a.vector(x,3),"nonfinite vector")
    return x

def quat(v):
    x=[float(v.x),float(v.y),float(v.z),float(v.w)]
    req(a.vector(x,4),"nonfinite quaternion")
    return x

def rotator(v):
    x=[float(v.pitch),float(v.yaw),float(v.roll)]
    req(a.vector(x,3),"nonfinite rotator")
    return x

def read(o,k):
    return o.get_editor_property(k)

def attempt(label,fn,gaps):
    try:return fn()
    except Exception as e:
        gaps.append({"field":label,"error":type(e).__name__+": "+str(e)})
        return None

def rotator_quat(degrees):
    # UE FRotator3d::Quaternion convention, source verified on CL56057345.
    req(a.vector(degrees,3),"explicit pitch/yaw/roll required")
    p,y,r=[math.radians(math.fmod(x,360))/2 for x in degrees]
    sp,sy,sr=map(math.sin,(p,y,r))
    cp,cy,cr=map(math.cos,(p,y,r))
    return [cr*sp*sy-sr*cp*cy,-cr*sp*cy-sr*cp*sy,
            cr*cp*sy-sr*sp*cy,cr*cp*cy+sr*sp*sy]

def from_quat(origin,q,scale):
    req(a.vector(origin,3) and a.vector(q,4) and a.vector(scale,3),"complete finite transform fields")
    req(abs(sum(x*x for x in q)-1)<1e-5,"unit quaternion required")
    req(min(scale)>0 and max(scale)-min(scale)<1e-6,"positive uniform scale required")
    # Normalize only measured unit-quat rounding error; not arbitrary input.
    norm=math.sqrt(sum(x*x for x in q));x,y,z,w=[v/norm for v in q]
    f={"originCm":list(origin),"axes":[
        [1-2*(y*y+z*z),2*(x*y+w*z),2*(x*z-w*y)],
        [2*(x*y-w*z),1-2*(x*x+z*z),2*(y*z+w*x)],
        [2*(x*z+w*y),2*(y*z-w*x),1-2*(x*x+y*y)]],
        "uniformScale":sum(scale)/3}
    a.frame_data(f)
    return f

def from_native(t):
    return from_quat(vec(t.translation),quat(t.rotation),vec(t.scale3d))

def from_rotator(loc,rot,scale):
    return from_quat(loc,rotator_quat(rot),scale)

def delta(f,g):
    a.frame_data(f);a.frame_data(g)
    return max(abs(x-y) for x,y in zip(f["originCm"]+sum(f["axes"],[])+[f["uniformScale"]],
                                        g["originCm"]+sum(g["axes"],[])+[g["uniformScale"]]))

def compose(outer,inner):
    """Point mapping outer(inner(p)); never UE multiplication-order guess."""
    a.frame_data(outer);a.frame_data(inner)
    o=a.transform(inner["originCm"],outer)
    axes=[[sum(inner["axes"][j][k]*outer["axes"][k][i] for k in range(3))
           for i in range(3)] for j in range(3)]
    result={"originCm":o,"axes":axes,"uniformScale":outer["uniformScale"]*inner["uniformScale"]}
    a.frame_data(result)
    return result

def compare_native(u,t,f):
    """ScriptMethod=TransformLocation, actual bound method call, not alias."""
    method=getattr(t,"transform_location",None)
    req(callable(method),"FTransform.transform_location binding unavailable")
    for p in ([0.,0.,0.],[1.,0.,0.],[0.,1.,0.],[0.,0.,1.],[2.5,-3.,7.]):
        got=vec(method(u.Vector(*p)))
        expected=a.transform(p,f)
        req(math.dist(got,expected)<=TOL,"native/pure point transform mismatch")
    return True

def preflight_math(u):
    # Source: FTransform HasNativeMake -> MakeTransform(Location,Rotation,Scale);
    # FPyWrapperStruct::MakeStruct calls that native make; no MathLibrary alias.
    # Actual callable and numerical behavior checked before any asset read.
    cases=[([0.,0.,0.],[0.,0.,0.],[1.,1.,1.]),
           ([3.,-4.,12.],[0.,90.,0.],[2.,2.,2.]),
           ([-9.,2.,1.],[27.,-61.,13.],[1.,1.,1.])]
    req(callable(getattr(u,"Transform",None)) and callable(getattr(u,"Vector",None))
        and callable(getattr(u,"Rotator",None)),"native struct constructors unavailable")
    checks=[]
    for loc,rot,scale in cases:
        # MakeRotator native argument order is Roll, Pitch, Yaw.
        # Named arguments avoid the positional order trap.
        r=u.Rotator(pitch=rot[0],yaw=rot[1],roll=rot[2])
        req(max(abs(x-y) for x,y in zip(rotator(r),rot))<=TOL,"named native Rotator mismatch")
        t=u.Transform(u.Vector(*loc),r,u.Vector(*scale))
        raw=from_native(t);expected=from_rotator(loc,rot,scale)
        req(delta(raw,expected)<=TOL,"native constructor/rotator mismatch")
        compare_native(u,t,expected)
        checks.append({"location":loc,"rotatorDegrees":rot,"scale":scale,"maxFrameDelta":delta(raw,expected)})
    return {"constructor":"Transform(Vector,Rotator,Vector)","method":"Transform.transform_location",
            "source":"CL56057345 HasNativeMake / ScriptMethod","checks":checks,"status":"PASS"}

def pose_bindings(u):
    ap=u.AnimPoseExtensions;space=u.AnimPoseSpaces
    for name in ("get_reference_pose","get_bone_names","get_ref_bone_pose"):
        req(callable(getattr(ap,name,None)),"missing AnimPoseExtensions."+name)
    req(hasattr(space,"LOCAL") and hasattr(space,"WORLD"),"AnimPoseSpaces missing")
    return ap,space

def template_objects(u,bp,mesh_path):
    lib=u.SubobjectDataBlueprintFunctionLibrary
    sys=u.get_engine_subsystem(u.SubobjectDataSubsystem)
    for name in ("get_data","get_object_for_blueprint"):
        req(callable(getattr(lib,name,None)),"missing subobject binding "+name)
    matches={}
    for handle in sys.k2_gather_subobject_data_for_blueprint(bp):
        data=lib.get_data(handle)
        try:obj=lib.get_object_for_blueprint(data,bp)
        except Exception:continue
        p=n.path_of(obj)
        if p in (mesh_path,CAPSULE):
            if p in matches:req(obj==matches[p][0][0],"distinct objects claim same path")
            matches.setdefault(p,[]).append((obj,data))
    req(mesh_path in matches and CAPSULE in matches,"exact template identity missing")
    return lib,matches

def attachment(u,bp,lib,matches,mesh_path):
    for name in ("get_parent_handle","is_handle_valid","is_root_component"):
        req(callable(getattr(lib,name,None)),"missing attachment binding "+name)
    mesh=matches[mesh_path][0][0];capsule=matches[CAPSULE][0][0]
    parents=[]
    for _,data in matches[mesh_path]:
        h=lib.get_parent_handle(data)
        req(lib.is_handle_valid(h),"missing actual subobject parent handle")
        par=lib.get_object_for_blueprint(lib.get_data(h),bp)
        parents.append(n.path_of(par))
    req(parents and all(x==CAPSULE for x in parents),"not verified direct capsule parent")
    req(all(lib.is_root_component(data) for _,data in matches[CAPSULE]),"capsule root not verified")
    # A null attach parent on a template is not parent evidence. If actual
    # pointer is present, require agreement with the subobject tree.
    pointer=mesh.get_attach_parent()
    req(pointer is None or n.path_of(pointer)==CAPSULE,"attach parent disagrees")
    req(str(mesh.get_attach_socket_name()).casefold() in ("none",""),"socket attachment unresolved")
    for key in ("absolute_location","absolute_rotation","absolute_scale"):
        req(read(mesh,key) is False,"absolute or unavailable transform flag "+key)
    loc=vec(read(mesh,"relative_location"));rot=rotator(read(mesh,"relative_rotation"));scale=vec(read(mesh,"relative_scale3d"))
    req(vec(read(capsule,"relative_location"))==[0.,0.,0.] and
        rotator(read(capsule,"relative_rotation"))==[0.,0.,0.] and
        vec(read(capsule,"relative_scale3d"))==[1.,1.,1.],"capsule root template transform not identity")
    f=from_rotator(loc,rot,scale)
    return {"frame":f,"parentPaths":parents,"root":CAPSULE,
            "space":"AUTHORED_CAPSULE_LOCAL_POSITIVE_X_REFERENCE",
            "liveFacingVerified":False,"effectiveBindingVerified":False,
            "meshRelative":[loc,rot,scale]}

def mesh_chain(u,comp,name):
    for k in ("get_bone_index","get_bone_name","get_parent_bone","get_ref_pose_transform"):
        req(callable(getattr(comp,k,None)),"missing mesh ref binding "+k)
    chain=[];seen=set();bn=name
    while bn.casefold()!="none" and bn:
        req(bn not in seen and len(seen)<128,"cyclic or oversized reference chain")
        seen.add(bn)
        i=comp.get_bone_index(bn)
        req(i>=0 and str(comp.get_bone_name(i))==bn,"bone index identity mismatch")
        t=comp.get_ref_pose_transform(i)
        f=from_native(t);compare_native(u,t,f)
        chain.append((bn,f))
        bn=str(comp.get_parent_bone(bn))
    req(chain,"empty mesh ref chain")
    result=IDENTITY
    for _,f in chain:result=compose(f,result)
    return chain,result

def reuse_b002(packet):
    ch=packet["chooser"];rep=ch["authored_representative"]
    req(ch["object"]=="/Game/Characters/UEFN_Mannequin/Animations/Ragdoll/CHT_GetUpMontages.CHT_GetUpMontages","actual chooser identity mismatch")
    req(rep["montage"].endswith("AM_M_ragdoll_getup_roll_L.AM_M_ragdoll_getup_roll_L"),"unexpected representative")
    req(rep["segment"]["sequence"].endswith("M_ragdoll_getup_roll_L.M_ragdoll_getup_roll_L"),"unexpected sequence")
    times=[x["time_s"] for x in rep["samples"]]
    req(times==[0.,1.25,2.5],"B002 accepted sample times changed")
    expected={"pelvis","spine_05","foot_l","foot_r","calf_l","calf_r","thigh_l","thigh_r","hand_l","hand_r","lowerarm_l","lowerarm_r","upperarm_l","upperarm_r"}
    for sample in rep["samples"]:
        req(set(sample["bones"])==expected,"B002 sample bone closure")
    return rep

def reuse_samples(rep,attachment_frame,body_by):
    """Only existing B002 component-space samples; no UE animation sampling.
    Keep pelvis-relative and absolute positions distinct. No root-motion or
    playback claim; these sparse frames cannot define an actual trajectory.
    """
    out=[]
    for sample in rep["samples"]:
        row={"time_s":sample["time_s"],"bones":{}}
        for name,t in sample["bones"].items():
            f=from_quat(t["translation"],t["rotation"],t["scale"])
            sh=body_by[name]["shape"]
            shape=compose(f,from_rotator(sh["centerInBoneCm"],sh["ueRotatorDegrees"],[1.,1.,1.]))
            value={"componentFrame":f,"componentShapeFrame":shape}
            if attachment_frame is not None:
                common=compose(attachment_frame,f);shape_common=compose(attachment_frame,shape)
                value.update(capsuleFrame=common,projectedShape=a.project_shape(sh,shape_common))
            row["bones"][name]=value
        if attachment_frame is not None:
            pelvis=row["bones"]["pelvis"]["capsuleFrame"]["originCm"]
            for val in row["bones"].values():
                p=val["capsuleFrame"]["originCm"]
                val["pelvisRelativeXZCm"]=[p[0]-pelvis[0],p[2]-pelvis[2]]
        out.append(row)
    return out

def resolve_anchor(inst,j):
    # Source-backed read-only editor property route, never FConstraintInstance()
    # default or reconstructed coincident anchor. Preflight on one omitted A.
    out=dict(j);observed={}
    for target,prop in (("aAnchorCm","pos1"),("bAnchorCm","pos2"),
                        ("aPrimary","pri_axis1"),("aSecondary","sec_axis1"),
                        ("bPrimary","pri_axis2"),("bSecondary","sec_axis2")):
        v=vec(read(inst,prop))
        prev=j.get(target)
        if prev is not None:req(math.dist(prev,v)<TOL,"actual getter/T3D mismatch "+target)
        observed[target]=v;out[target]=v
    return out,observed

def inspect(u,desc,b002):
    a.validate_authored(desc);rep=reuse_b002(b002)
    packet={"schema":"GP020-RIG-R03-FRAMES-v1","scope":"STATIC_REFERENCE_ONLY",
            "status":"PARTIAL","math":None,"attachment":None,"bodies":[],"joints":[],
            "gaps":[],"sourceB002Sha256":B002_SHA,"nativeRuntime":"NOT_RUN",
            "effectiveMassComInertia":"NOT_RUN"}
    gaps=packet["gaps"]
    # Earliest safe binding preflight, before inspecting actual assets.
    packet["math"]=attempt("native math preflight",lambda:preflight_math(u),gaps)
    if packet["math"] is None:return packet
    bindings=attempt("reference pose binding preflight",lambda:pose_bindings(u),gaps)
    # Independent mesh-specific reference route survives unavailable
    # skeleton-level cross-check. Its result cannot count as cross-verified.
    ap,space=bindings if bindings is not None else (None,None)
    asset=desc["assets"]
    def load(p):
        obj=u.load_asset(p);req(n.path_of(obj)==p,"actual asset identity mismatch "+p);return obj
    mesh=load(asset["mesh"]);sk=load(asset["skeleton"]);pa=load(asset["physicsAsset"])
    req(n.path_of(read(mesh,"skeleton"))==asset["skeleton"],"actual mesh skeleton mismatch")
    bp=load("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter")
    lib,matches=template_objects(u,bp,asset["meshComponent"])
    comp=matches[asset["meshComponent"]][0][0]
    req(n.path_of(comp.get_skeletal_mesh_asset())==asset["mesh"],"actual mesh template mismatch")
    # Mesh-specific local reference chain is the primary source; compare
    # skeleton-space reference independently (differences remain evidence).
    pose=attempt("actual reference pose",lambda:ap.get_reference_pose(sk),gaps) if ap is not None else None
    names=set()
    if pose is not None:
        bones=attempt("actual reference names",lambda:list(map(str,ap.get_bone_names(pose))),gaps)
        if bones is not None:names=set(bones)
    packet["attachment"]=attempt("authored attachment",lambda:attachment(u,bp,lib,matches,asset["meshComponent"]),gaps)
    attach=packet["attachment"]["frame"] if packet["attachment"] else None
    if attach is not None:
        loc,rot,scale=packet["attachment"]["meshRelative"]
        req(loc==[0.,0.,asset["meshRelativeZCm"]] and rot==[0.,asset["meshYawDegrees"],0.] and scale==asset["meshScale"],"B002 mesh relative mismatch")
    frames={};by={b["bone"]:b for b in desc["bodies"]}
    for b in desc["bodies"]:
        name=b["bone"];row={"bone":name,"setup":b["setup"],"gaps":[]}
        packet["bodies"].append(row)
        def measure():
            chain,component=mesh_chain(u,comp,name)
            row["meshChain"]=[bn for bn,_ in chain]
            row["meshLocal"]=chain[0][1];row["meshComponentFrame"]=component
            frames[name]=component
            # Preserve mesh measurement independently of optional skeleton check.
            row["crossCheck"]="UNAVAILABLE"
            if name in names:
                def cross_check():
                    local=ap.get_ref_bone_pose(pose,name,space.LOCAL)
                    world=ap.get_ref_bone_pose(pose,name,space.WORLD)
                    lf,wf=from_native(local),from_native(world)
                    compare_native(u,local,lf);compare_native(u,world,wf)
                    row["skeletonLocalDelta"]=delta(lf,chain[0][1])
                    row["skeletonComponentDelta"]=delta(wf,component)
                    return "MATCH" if max(row["skeletonLocalDelta"],row["skeletonComponentDelta"])<=TOL else "MISMATCH"
                row["crossCheck"]=attempt("skeleton reference cross-check",cross_check,row["gaps"]) or "UNAVAILABLE"
            sh=b["shape"];sf=compose(component,from_rotator(sh["centerInBoneCm"],sh["ueRotatorDegrees"],[1.,1.,1.]))
            row["shapeComponentFrame"]=sf
            if attach is not None:
                row["boneCapsuleFrame"]=compose(attach,component)
                row["shapeCapsuleFrame"]=compose(attach,sf)
                row["projected"]=a.project_shape(sh,row["shapeCapsuleFrame"])
            return True
        attempt("body frame",measure,row["gaps"])
    # Actual reference transforms retained even if non-reflected constraint
    # template instance lacks a Python wrapper. Capability-check ONE missing
    # anchor before attempting all missing fields. No loop on same failure.
    constraint_objects={}
    route=None
    missing=[j for j in desc["joints"] if j["aAnchorCm"] is None]
    def prepare_anchors():
        k=u.load_class(None,"/Script/Engine.PhysicsConstraintTemplate")
        req(k is not None,"constraint template class unavailable")
        found={}
        for obj in u.ObjectIterator(k):
            p=n.path_of(obj)
            if not p or not p.startswith(asset["physicsAsset"]+":"):continue
            key=obj.get_name()
            req(p==asset["physicsAsset"]+":"+key,"non-direct nested template")
            if key in found:req(obj==found[key],"different objects share constraint identity")
            found[key]=obj
        req(set(j["id"] for j in desc["joints"])<=found.keys(),"actual template object closure missing")
        probe=missing[0]
        inst=read(found[probe["id"]],"default_instance")
        measured,observed=resolve_anchor(inst,probe)
        return found,(probe["id"],measured,observed)
    prepared=attempt("omitted anchor direct getter capability",prepare_anchors,gaps)
    if prepared is not None:constraint_objects,route=prepared
    for j in desc["joints"]:
        row={"id":j["id"],"a":j["a"],"b":j["b"],"gaps":[],"anchorSource":"B001_EXPLICIT_T3D"}
        packet["joints"].append(row);q=dict(j)
        if route is not None:
            def read_actual():
                if j["id"]==route[0]:return route[1],route[2]
                return resolve_anchor(read(constraint_objects[j["id"]],"default_instance"),j)
            got=attempt("actual constraint fields",read_actual,row["gaps"])
            if got is not None:
                q,observed=got;row["anchorSource"]="ACTUAL_TEMPLATE_GETTER";row["actualFields"]=observed
        row["aAnchorCm"]=q["aAnchorCm"];row["bAnchorCm"]=q["bAnchorCm"]
        if j["a"] in frames and j["b"] in frames:
            def closure():
                fa,fb=frames[j["a"]],frames[j["b"]]
                if attach is not None:fa,fb=compose(attach,fa),compose(attach,fb)
                row["closureSpace"]="AUTHORED_CAPSULE_LOCAL" if attach is not None else "MESH_COMPONENT_ONLY"
                row["closure"]=a.anchor_closure(q,fa,fb)
                return True
            attempt("reference anchor closure",closure,row["gaps"])
    packet["b002Reuse"]=attempt("reuse existing accepted samples",lambda:reuse_samples(rep,attach,by),gaps)
    packet["counts"]={"meshComponentFrames":sum("meshComponentFrame" in x for x in packet["bodies"]),
        "crossChecked":sum(x.get("crossCheck")=="MATCH" for x in packet["bodies"]),
        "capsuleFrames":sum("boneCapsuleFrame" in x for x in packet["bodies"]),
        "closureMeasured":sum("closure" in x for x in packet["joints"]),
        "omittedAResolved":sum(x["id"] in {j["id"] for j in missing} and x["aAnchorCm"] is not None for x in packet["joints"])}
    # Collection completeness, not physical closure acceptance (report raw
    # residuals; no tolerance invented for native joint error).
    if packet["counts"]=={"meshComponentFrames":23,"crossChecked":23,"capsuleFrames":23,"closureMeasured":22,"omittedAResolved":6} and packet["b002Reuse"] is not None and not gaps and all(not row["gaps"] for row in packet["bodies"]+packet["joints"]):
        packet["status"]="COLLECTED_REVIEW_REQUIRED"
    return packet

def main():
    import unreal as u
    out,world=n.guard(u,os.environ["GP020_RIG_EXPECTED_SAVED"],
                      os.environ["GP020_RIG_EXPECTED_PROJECT"],os.environ["GP020_RIG_RESULT"])
    req(u.SystemLibrary.get_engine_version()==EXPECTED_ENGINE,"exact engine version mismatch")
    desc_path=n.clean_path(os.environ["GP020_RIG_DESCRIPTOR"])
    desc_sha=os.environ["GP020_RIG_DESCRIPTOR_SHA256"]
    desc=verified_json(desc_path,desc_sha)
    prior=n.clean_path(os.environ["GP020_RIG_B002_PACKET"])
    b002=verified_json(prior,B002_SHA)
    packet={"schema":"GP020-RIG-R03-FRAMES-v1","status":"BLOCKED","scope":"STATIC_REFERENCE_ONLY","gaps":[]}
    try:packet=inspect(u,desc,b002)
    except Exception as e:packet["gaps"].append({"field":"inspect","error":type(e).__name__+": "+str(e)})
    packet["world"]=world;packet["engine"]=EXPECTED_ENGINE;packet["descriptorSha256"]=desc_sha
    packet["sourceB002Sha256"]=B002_SHA
    packet["nativeRuntime"]="NOT_RUN"
    out.mkdir(parents=True,exist_ok=False)
    (out/"rig-r03-frames.json").write_text(json.dumps(packet,indent=2,allow_nan=False),encoding="utf-8")
    u.log("GP020_RIG_R03 "+packet["status"]+" "+str(packet.get("counts",{})))
    # Caller/Tester's supervisor handles independent package/protected guards
    # and preserves partial results; exit 0 never implies native PASS.

if __name__=="__main__":
    main()
