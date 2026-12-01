"""Offline contract verifier for independent runtime fixture observations.
This is not a native measurement and cannot certify a screenshot by metadata.
"""
import json,math,re
from pathlib import Path
P=json.loads((Path(__file__).parent/"fixture.json").read_text(encoding="utf-8"))
def req(ok,why):
    if not ok:raise ValueError(why)
def finite_vec(x,n):
    return isinstance(x,list) and len(x)==n and all(type(v) in (int,float) and math.isfinite(v) for v in x)
def validate_observation(o):
    req(o["schema"]=="GP020-RIG-M0-R02-observed-v1","schema")
    req(re.fullmatch(r"/Game/__PWGv3_Tester02_RIG_M0_R02/UEDPIE_[0-9]{1,4}_L_RigNativeReference\.L_RigNativeReference",o["world"]) is not None,"exact world")
    req(o["role"]=="authority_sp" and o["netMode"]=="NM_Standalone" and o["gameMode"]==P["gameMode"] and o["gameInstance"]==P["gameInstance"],"mode/role")
    req(o["observationSource"]=="INDEPENDENT_ACTOR_ENUMERATION" and o["placedPawnCount"]==0 and o["originalClassCount"]==len(o["pawns"]),"independent roster")
    if len(o["pawns"])!=1:return {"status":"BLOCKED_FIXTURE","count":len(o["pawns"]),"visualStatus":"NOT_PROVEN","captureAllowed":False}
    p=o["pawns"][0]
    prefix=o["world"]+":PersistentLevel."
    req(p["class"]==P["pawnClass"] and p["path"].startswith(prefix) and p["authority"] is True and p["begunPlay"] is True and p["initialized"] is True,"actual original pawn")
    req(p["controllerClass"]=="/Script/Engine.PlayerController" and p["controllerPath"].startswith(prefix) and p["controllerPawnPath"]==p["path"] and p["locallyControlled"] is True,"ordinary possession")
    req(len(p["meshes"])==1,"unique skeletal component")
    m=p["meshes"][0]
    req(m["owner"]==p["path"] and m["path"].startswith(p["path"]+".") and m["class"]=="/Script/Engine.SkeletalMeshComponent" and m["registered"] is True and m["begunPlay"] is True,"actual mesh owner")
    req(all(m[k]==P[k] for k in ("mesh","skeleton","physicsAsset","animClass","meshTemplate")) and m["bodyCount"]==23 and m["jointCount"]==22,"exact asset/lineage")
    req(finite_vec(p["locationCm"],3) and finite_vec(m["boundsMinCm"],3) and finite_vec(m["boundsMaxCm"],3) and all(a<b for a,b in zip(m["boundsMinCm"],m["boundsMaxCm"])),"actual transform/bounds")
    # Visual fixture is independently judged; black/unlit is never absence.
    v=o.get("visual",{})
    observed=v.get("actors",[])
    labels=[a.get("label") for a in observed]
    fixture_ok=(len(labels)==6 and set(labels)==set(P["expectedActors"]) and
                v.get("viewTargetLabel")==P["camera"]["label"] and
                v.get("backgroundNoncolliding") is True and v.get("floorCollision") is True and
                v.get("bothLightsEnabledPositiveIntensity") is True and
                v.get("pawnBoundsInViewport") is True and m.get("visible") is True and not m.get("hiddenInGame",True) and not p.get("hiddenInGame",True))
    # Pixel inspection remains actual Tester evidence. An asserted hash/boolean
    # alone is never a proof of character visibility.
    visual="READY_FOR_INDEPENDENT_IMAGE_REVIEW" if fixture_ok else "VISUAL_FIXTURE_PARTIAL"
    return {"status":"IDENTITY_READY_FOR_NATIVE_M0","count":1,"visualStatus":visual,"captureAllowed":True,"visualAcceptance":False,"solverAdmission":False}
