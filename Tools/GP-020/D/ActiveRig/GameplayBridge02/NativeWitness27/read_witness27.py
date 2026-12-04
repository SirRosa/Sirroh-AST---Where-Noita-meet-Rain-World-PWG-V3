#!/usr/bin/env python3
"""Read one actual CP40 owner-witness packet; reject missing/foreign/partial data.
No activation, native equivalence or get-up verdict. Geometry-only output may
survive missing PT data, but the overall reader exits nonzero in that case.
Usage: python -I -B read_witness27.py UE.log planar-profile.json planar_profile.py
"""
from pathlib import Path
import argparse,hashlib,json,math,re,runpy,sys
PROFILE_SHA="4ea149f72baa2c692de367a1a8f70e03c069749624a04fab53074e19d8418b2f"
MATH_SHA="c487493a516f03b8039dbf7cc222d65278a4798287cd6e0a92790e7cb554fcbd"
PRIORITY={"foot_r","UserConstraint_4","UserConstraint_9"}
def req(condition,msg):
    if not condition:raise ValueError(msg)
def sha(b):return hashlib.sha256(b).hexdigest()
def n(s,k):
    a=tuple(float(x) for x in s.split(","))
    req(len(a)==k and all(math.isfinite(x) for x in a),"invalid finite tuple")
    return a
def ints(s,k):
    a=tuple(int(x) for x in s.split(","))
    req(len(a)==k,"invalid integer tuple")
    return a
def bits(s,k):
    a=ints(s,k);req(all(x in (0,1) for x in a),"invalid flags");return a
def fields(line,marker):
    # Only these fixed-format packet rows: reject duplicate fields,
    # non-key tokens and truncated values (no partial acceptance).
    p=line.split(marker+" ",1)[1].strip()
    if marker=="GP020_RIG_MESH17":
        # The bounded diagnostic rows are a brace-delimited value, not
        # fields in this identity record. Preserve the final exact gap.
        left,sep,tail=p.partition(" rows={")
        middle,close,gap=tail.rpartition("} gap=")
        req(sep and close and gap and " rows={" not in middle,"invalid mesh row enclosure")
        p=left+" gap="+gap
    out={}
    for token in p.split():
        key,sep,val=token.partition("=")
        req(sep and key and val and key not in out,"malformed/duplicate "+marker)
        out[key]=val
    return out
def one(lines,marker):
    rows=[(i,x) for i,x in enumerate(lines) if marker+" " in x]
    req(len(rows)==1,"expected one "+marker)
    return rows[0][0],fields(rows[0][1],marker)
def many(lines,marker):
    return [(i,fields(x,marker)) for i,x in enumerate(lines) if marker+" " in x]
def keys(row,wanted):
    req(set(row)==set(wanted.split()),"unexpected/missing packet fields "+str(set(row)^set(wanted.split())))
def transform(x,rigid=True):
    req(x!="NA","missing transform")
    parts=x.split(";");req(len(parts)==3,"transform arity")
    pos,q,scale=n(parts[0],3),n(parts[1],4),n(parts[2],3)
    req(abs(sum(v*v for v in q)-1)<1e-6 and all(v>0 for v in scale),"invalid quaternion/scale")
    # Same rigid predicate concept as CP39 owner; never normalize scale to
    # create a runtime permit. Exact values retained separately.
    if rigid:req(scale==(1.,1.,1.),"nonrigid body/mass source frame")
    return pos,q,scale
def source(x):
    req(x!="NA","missing joint settings")
    a=x.split(";");req(len(a)==5,"source settings arity")
    soft=bits(a[0],2);mode=int(a[1]);coef=n(a[2],4);motion=ints(a[3],3);limits=n(a[4],3)
    req(mode in (0,1) and min(coef)>=0 and all(m in (0,1,2) for m in motion),"invalid mode/coeff")
    req(all(0<v<math.pi for v in limits) and motion==(1,1,1),"unsupported angular motion/limit")
    return dict(soft=soft,mode=mode,coeff=coef,motion=motion,limits=limits)
def inspect(log,profile,m):
    lines=log.decode("utf-8-sig",errors="strict").splitlines()
    oi,owner=one(lines,"GP020_RIG_D32_OWNER25")
    ei,end=one(lines,"GP020_RIG_WITNESS27_END")
    keys(end,"stamp pawn mesh world ref asset_ref bodies joints gt pt priority started rollback fatal before_hash after_hash admission get_up")
    stamp=ints(end["stamp"],7);native,tick,epoch,rev,player,gen,cap=stamp
    req(native>=0 and min(stamp[1:])>0,"invalid stamp")
    req(end["ref"]=="CAPTURED_COM_WORLD_XZ_ZERO" and end["asset_ref"]=="COMPONENT_REST_NOT_PHYSICS_BIND","wrong reference")
    req(end["admission"]=="0" and end["get_up"]=="NOT_RUN","unexpected admission/get-up")
    req(end["started"]==end["rollback"]=="1" and end["fatal"]=="0","owner did not restore")
    req(re.fullmatch(r"[0-9a-fA-F]{16}",end["before_hash"]) and end["before_hash"]==end["after_hash"],"owner hash")
    for k in ("started","rollback","fatal","before_hash","after_hash","admission"):
        req(owner[k]==end[k],"owner/packet mismatch "+k)
    for k,v in (("app_frame",tick),("revision",rev),("epoch",epoch),("generation",gen),("capsule",cap)):
        req(int(owner[k])==v,"owner stamp mismatch "+k)
    req(owner["shapes"]=="23/23" and owner["source_joints"]=="22/22","native disabled probe incomplete")
    # Existing owner proof: 23 actual disabled shape rows before owner END,
    # all same app boundary; no demand for re-measuring 0/22 revolutes.
    shapes=many(lines,"GP020_RIG_D32_NATIVE25")
    req(len(shapes)==23 and {int(r["body"]) for _,r in shapes}==set(range(23)),"disabled shape roster")
    for i,r in shapes:
        req(i<oi and int(r["app_frame"])==tick and int(r["revision"])==rev and
            r["disabled"]=="1" and r["retained"]=="0" and int(r["mask"],16)==0 and int(r["group"])==0,
            "disabled shape boundary/filter")
    # PREP02 includes free-form gap? All actual successful paths use a
    # machine token; read selected identity keys without guessing rest.
    mi,mesh=one(lines,"GP020_RIG_MESH17")
    pi,prep=one(lines,"GP020_RIG_PREP02")
    for k,v in (("native_frame",native),("app_frame",tick),("epoch",epoch),("revision",rev)):
        req(int(prep[k])==int(mesh[k])==v,"preparation stamp mismatch")
    for k,v in (("player",player),("generation",gen),("capsule",cap)):
        req(int(mesh[k])==v,"mesh incarnation mismatch")
    req(mi<pi<oi<ei and mesh["gap"]=="MESH_GATE_PASS" and
        mesh["selected"]==end["mesh"] and mesh["pawn"]==end["pawn"] and
        all(prep[k]==end[k] for k in ("pawn","mesh","world")) and
        prep["capsule_observed"]=="1" and prep["owner_changed"]=="0" and prep["admission"]=="0",
        "original identity/owner boundary")
    req(prep["bodies"]=="23" and prep["joints"]=="22" and end["bodies"]=="23" and end["joints"]=="22","summary roster")
    expected={int(r["index"]):r for r in profile["rows"]}
    bones={r[k] for r in expected.values() for k in ("child","parent")}
    req(len(expected)==22 and len(bones)==23,"invalid pinned profile")
    bodyrows=many(lines,"GP020_RIG_WITNESS27_BODY")
    jointrows=many(lines,"GP020_RIG_WITNESS27_JOINT")
    req(len(bodyrows)==23 and len(jointrows)==22,"packet row counts")
    req(all(oi<i<ei for i,_ in bodyrows+jointrows),"packet outside owner receipt")
    req(max(i for i,_ in bodyrows)<min(i for i,_ in jointrows),"record order")
    bybone={};ids=set()
    for i,r in bodyrows:
        keys(r,"stamp index bone body_world mass_world mass_local asset_rest_component")
        idx=int(r["index"]);bone=r["bone"]
        req(ints(r["stamp"],7)==stamp and idx in range(23) and idx not in ids and bone in bones and bone not in bybone,"body identity")
        ids.add(idx)
        bw=transform(r["body_world"]);mw=transform(r["mass_world"]);ml=transform(r["mass_local"])
        rest=transform(r["asset_rest_component"],rigid=False)
        # Existing BodyWorld/MassLocal are independently sampled; check
        # composition to expose an inconsistent COM convention. Do not repair.
        mp,mq=m["compose"](bw[:2],ml[:2])
        poserr=m["norm"](m["sub"](mp,mw[0]))
        qerr=1-abs(m["dot"](mq,mw[1]))
        req(poserr<=1e-3 and abs(qerr)<=1e-6,"body/COM composition: "+bone)
        bybone[bone]=dict(index=idx,raw=r,body=bw,mass=mw,massLocal=ml,assetRest=rest,comPositionResidualCm=poserr)
    req(ids==set(range(23)) and set(bybone)==bones,"body roster")
    rows=[];seen=set();ptframes=set();gtcount=ptcount=0;gaps=[]
    for _,r in jointrows:
        keys(r,"stamp index joint child parent priority local_a local_b gt pt overrides effective flags tolerances container chaos_frame pt_read gap admission")
        i=int(r["index"]);req(i in expected and i not in seen and ints(r["stamp"],7)==stamp,"joint index/stamp")
        seen.add(i);e=expected[i];name=r["joint"]
        req((name,r["child"],r["parent"])==(e["name"],e["child"],e["parent"]) and
            int(r["priority"])==int(name in PRIORITY) and r["admission"]=="0","joint identity "+name)
        la,lb=transform(r["local_a"],rigid=False),transform(r["local_b"],rigid=False)
        # CP39 preserves raw positive connector scale but uses its exact
        # translation/rotation only (scale is not a joint DOF).
        aa,bb=bybone[r["child"]],bybone[r["parent"]]
        req(r["gt"]!="NA","GT soft source missing: "+name)
        gt=source(r["gt"]);gtcount+=1
        ap,aq=m["compose"](aa["body"][:2],la[:2]);bp,bq=m["compose"](bb["body"][:2],lb[:2])
        # Projection axes are fixed world X/Z in the actual capture.
        aoff=m["sub"](ap,aa["mass"][0]);boff=m["sub"](bp,bb["mass"][0]);res=m["sub"](bp,ap)
        start=m["angles"](m["relative"](aq,bq,0.));req(start is not None,"singular reference "+name)
        limits=gt["limits"];circular=abs(limits[1]-limits[2])<=1e-3
        if circular: seg,tangent,coef=m["circular_intersection"](aq,bq,limits)
        else:seg=m["ellipse_preview"](aq,bq,limits);tangent=None;coef=None
        zero=min(m["margins"](m["relative"](aq,bq,0.),limits))>=0
        # Strict packet validity distinct from geometric agreement; an empty
        # interval or zero outside is a real result, not a missing record.
        pt=None;reason=None
        if r["pt_read"]=="0":
            req(all(r[k]=="NA" for k in ("pt","overrides","effective","flags","tolerances","container")) and r["chaos_frame"]=="-1" and r["gap"]!="PT_CONTAINER_SNAPSHOT_NOT_SOLVED_FORCE","false PT absence")
            reason=r["gap"]
        else:
            req(r["pt_read"]=="1" and r["gap"]=="PT_CONTAINER_SNAPSHOT_NOT_SOLVED_FORCE" and r["container"] in ("LINEAR","NONLINEAR"),"PT provenance")
            ptcount+=1
            p=source(r["pt"]);over=n(r["overrides"],4);eff=n(r["effective"],4);f=bits(r["flags"],6);tol=n(r["tolerances"],3)
            req(min(tol)>=0 and eff==tuple(o if o>=0 else b for o,b in zip(over,p["coeff"])),"effective coefficient mismatch")
            req(f[3]==int(f[0] and p["soft"][0] and not f[2]) and f[4]==int(f[1] and p["soft"][1] and not f[2]),"effective flag mismatch")
            frame=int(r["chaos_frame"]);req(frame>=0,"PT frame");ptframes.add(frame)
            pt=dict(source=p,actualOverrides=over,effectiveCoefficients=eff,solverFlags=f,tolerances=tol,container=r["container"],chaosFrame=frame)
            # A real PT snapshot can differ from GT source. Do not use
            # GT geometric range as if the PT settings were identical.
            if p["motion"]!=gt["motion"] or p["limits"]!=gt["limits"]:reason="GT_PT_LIMIT_OR_MODE_MISMATCH"
            if not f[0] or not f[1]:reason="PT_ANGULAR_LIMITS_DISABLED"
        if reason:gaps.append(dict(index=i,joint=name,gap=reason))
        rows.append(dict(index=i,joint=name,child=r["child"],parent=r["parent"],priority=name in PRIORITY,
            rawLocalA=r["local_a"],rawLocalB=r["local_b"],gt=gt,pt=pt,
            anchorA_cm_XZ=(aoff[0],aoff[2]),anchorB_cm_XZ=(boff[0],boff[2]),anchorResidualCm=res,
            projectedAnchorResidualCm=math.hypot(res[0],res[2]),zeroRad=0.,zeroInside=zero,
            referenceTwistSwingSwing1Swing2Rad=start,intervalsRad=seg,tangenciesRad=tangent,
            method="ANALYTIC_CIRCULAR" if circular else "SAMPLED_ELLIPTICAL_PREVIEW_NOT_COMPLETE",
            runtimeLimit=None,runtimeAnchor=None,admission=False))
    req(seen==set(range(22)) and gtcount==int(end["gt"])==22 and ptcount==int(end["pt"]) and int(end["priority"])==3,"joint summary mismatch")
    req(len(ptframes)<=1,"different Chaos internal frames")
    if ptcount!=22:req(bool(gaps),"missing PT reason")
    return dict(status="COMPLETE_WITNESS_NOT_EQUIVALENCE" if not gaps else "PARTIAL_WITNESS_REJECTED",
        logSHA256=sha(log),stamp=stamp,ownerHash=end["before_hash"],pawn=end["pawn"],mesh=end["mesh"],world=end["world"],
        geometryRows=len(rows),actualPTSettingsRows=ptcount,gaps=gaps,bodyRows=list(bybone.values()),
        joints=sorted(rows,key=lambda x:x["index"]),admission=False,activation="NOT_RUN",getUp="NOT_RUN")
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("log",type=Path);ap.add_argument("profile",type=Path);ap.add_argument("math_source",type=Path)
    args=ap.parse_args()
    try:
        p=args.profile.read_bytes();req(sha(p)==PROFILE_SHA,"wrong CP39 roster")
        req(sha(args.math_source.read_bytes())==MATH_SHA,"wrong CP39 math")
        result=inspect(args.log.read_bytes(),json.loads(p),runpy.run_path(str(args.math_source)))
    except (ValueError,KeyError,IndexError,OSError,UnicodeError,TypeError) as e:
        print(json.dumps(dict(status="INCOMPLETE_OR_FOREIGN_REJECTED",gap=str(e),admission=False,getUp="NOT_RUN")))
        return 2
    print(json.dumps(result,indent=2,allow_nan=False))
    return 0 if result["status"]=="COMPLETE_WITNESS_NOT_EQUIVALENCE" else 2
if __name__=="__main__":sys.exit(main())
