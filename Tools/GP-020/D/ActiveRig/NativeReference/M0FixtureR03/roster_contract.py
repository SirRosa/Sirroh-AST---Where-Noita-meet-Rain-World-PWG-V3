"""R03 exact original + one observed accessory contract. Review only.
No runtime/fixture mutation. Hidden original remains a visual failure;
read-only measurement and visual-only proof are separate dispositions.
"""
import json,re,sys
from pathlib import Path
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"M0FixtureR02"))
import fixture_contract as r02
P=r02.P;R=json.loads((HERE/"roster.json").read_text(encoding="utf-8"));A=R["accessory"]
def req(ok,why):
    if not ok:raise ValueError(why)
def asset_name(path):
    req(type(path) is str and path.startswith("/") and "." in path.rsplit("/",1)[-1],
        "independently observed full object asset path required")
    return path.rsplit(".",1)[-1]
def select(o):
    req(o.get("schema")=="GP020-RIG-M0-R03-observed-v1","R03 observation schema")
    world=o.get("world")
    req(type(world) is str and re.fullmatch(r"/Game/__PWGv3_Tester02_RIG_M0_R02/UEDPIE_[0-9]{1,4}_L_RigNativeReference\.L_RigNativeReference",world),
        "exact retained B039 map")
    req(o.get("role")=="authority_sp" and o.get("netMode")=="NM_Standalone" and o.get("gameMode")==P["gameMode"] and
        o.get("gameInstance")==P["gameInstance"],"mode/role")
    req(o.get("observationSource")=="INDEPENDENT_ACTOR_ENUMERATION" and
        type(o.get("placedPawnCount")) is int and o["placedPawnCount"]==0 and
        type(o.get("originalClassCount")) is int and o["originalClassCount"]==1 and
        type(o.get("pawns")) is list and len(o["pawns"])==1,"one actual natural original pawn")
    p=o["pawns"][0];prefix=world+":PersistentLevel."
    req(type(p.get("path")) is str and p["path"].startswith(prefix+"BP_SirrohCharacter_C_") and
        p.get("class")==P["pawnClass"] and p.get("authority") is True,"exact authority original pawn")
    req(p.get("controllerClass")==P["controllerClass"] and type(p.get("controllerPath")) is str and
        p["controllerPath"].startswith(prefix) and p.get("controllerPawnPath")==p["path"] and
        p.get("locallyControlled") is True,"actual reciprocal controller")
    req(type(p.get("meshes")) is list and len(p["meshes"])==2,"exact measured two-component roster")
    by={};paths=set()
    for m in p["meshes"]:
        path=m.get("path")
        req(type(path) is str and path.startswith(p["path"]+".") and path not in paths and
            m.get("owner")==p["path"] and m.get("class")=="/Script/Engine.SkeletalMeshComponent","unique exact component owner/class")
        paths.add(path);name=path[len(p["path"])+1:]
        if name==R["originalComponentName"]:
            req(all(m.get(k)==P[k] for k in ("mesh","skeleton","physicsAsset","animClass")),"original exact effective assets")
            role="ORIGINAL"
        else:
            req(re.fullmatch(A["componentNamePattern"],name) and m.get("mesh")==A["mesh"] and
                m.get("animClass")==A["animClass"] and asset_name(m.get("skeleton"))==A["skeletonName"] and
                asset_name(m.get("physicsAsset"))==A["physicsAssetName"],"unreviewed accessory")
            role="OBSERVED_BACKPACK_EXCLUDED"
        req(role not in by,"ambiguous role")
        req(r02.finite_vec(m.get("boundsMinCm"),3) and r02.finite_vec(m.get("boundsMaxCm"),3) and
            all(a<b for a,b in zip(m["boundsMinCm"],m["boundsMaxCm"])),"actual nondegenerate component bounds")
        req(type(m.get("visible")) is bool and type(m.get("hiddenInGame")) is bool,"actual presentation flags")
        by[role]=m
    req(set(by)=={"ORIGINAL","OBSERVED_BACKPACK_EXCLUDED"},"exact role roster")
    m=by["ORIGINAL"]
    # Preserve missing reflected getters. No derived booleans; native
    # CaptureRig independently checks these before any physical read.
    fields={"pawn.initialized":(p,"initialized",True),"pawn.begunPlay":(p,"begunPlay",True),
            "mesh.registered":(m,"registered",True),"mesh.begunPlay":(m,"begunPlay",True),
            "mesh.meshTemplate":(m,"meshTemplate",P["meshTemplate"]),
            "mesh.bodyCount":(m,"bodyCount",23),"mesh.jointCount":(m,"jointCount",22)}
    unknown=o.get("unavailable",{});req(type(unknown) is dict and set(unknown)<=set(fields),"unavailable roster")
    for label,(row,k,want) in fields.items():
        req(k in row,"explicit field "+label)
        if row[k] is None:req(unknown.get(label) in ("NOT_UFUNCTION","REFLECTED_GETTER_UNAVAILABLE"),"explicit unavailable "+label)
        else:req(type(row[k]) is type(want) and row[k]==want and label not in unknown,"contradictory observation "+label)
    req(r02.finite_vec(p.get("locationCm"),3) and type(p.get("hiddenInGame")) is bool,"actual pawn transform/presentation")
    v=o.get("visual",{});labels=[a.get("label") for a in v.get("actors",[])]
    fixture=(len(labels)==6 and set(labels)==set(P["expectedActors"]) and v.get("viewTargetLabel")==P["camera"]["label"] and
        v.get("backgroundNoncolliding") is True and v.get("floorCollision") is True and
        v.get("bothLightsEnabledPositiveIntensity") is True and v.get("pawnBoundsInViewport") is True)
    natural_visible=m["visible"] and not m["hiddenInGame"] and not p["hiddenInGame"]
    return p,by,{"status":"R03_ROSTER_REVIEW_READY_NOT_RUNTIME_ADMISSION","originalMeshPath":m["path"],
        "accessoryPath":by["OBSERVED_BACKPACK_EXCLUDED"]["path"],"independentUnavailable":sorted(unknown),
        "naturalOriginalVisibleProperties":natural_visible,"visualFixtureMetadataReady":fixture,
        "visualStatus":"READY_FOR_INDEPENDENT_IMAGE_REVIEW" if fixture and natural_visible else
           ("ORIGINAL_MESH_HIDDEN_PROPERTY_OBSERVED" if not natural_visible else "VISUAL_FIXTURE_PARTIAL"),
        "visualAcceptance":False,"originalR02ContractPassed":False,"solverAdmission":False,
        "runtimeAdmission":False,"accessoryPhysicalIndependenceProven":False}
def review_native(o,raw):
    p,by,result=select(o)
    # This is the positive roster crosscheck only. Old R02 packet must
    # never pass as R03. Actual source/DLL/nonce/phase and raw SHA must
    # separately be validated against independent Tester evidence.
    req(raw.get("mode")=="RIG" and raw.get("world")==o["world"] and raw.get("role")==o["role"] and
        raw.get("pawn")==p["path"] and raw.get("mesh_component")==result["originalMeshPath"] and
        raw.get("rig_roster_scope")=="R03_ORIGINAL_PLUS_ONE_KNOWN_ACCESSORY" and
        raw.get("rig_accessory_measurement_excluded") is True and
        raw.get("rig_accessory_physical_independence_proven") is False,"exact positive R03 raw roster scope")
    req(type(raw.get("rig_component_roster")) is list and len(raw["rig_component_roster"])==2,"raw roster")
    seen=set()
    for n in raw["rig_component_roster"]:
        role=n.get("role");req(role in by and role not in seen,"raw unique role");seen.add(role)
        m=by[role];original=role=="ORIGINAL"
        req(all(n.get(k)==m[k] for k in ("path","owner","class","mesh","skeleton","physicsAsset","animClass")),
            "native and independent full asset/path binding")
        req(n.get("physicalReadSelected") is original and type(n.get("registered")) is bool and
            type(n.get("begunPlay")) is bool,"typed native role/initialization")
        if original:req(n["registered"] is True and n["begunPlay"] is True,"native original guard")
    req(seen==set(by),"complete raw roles")
    allowed={result["originalMeshPath"]}
    # Capsule remains separately identified. No accessor is allowed to
    # consume accessory body rows. Do not infer independence from absence.
    capsule=o.get("capsulePath")
    if capsule is not None:
        req(type(capsule) is str and capsule.startswith(p["path"]+".") and capsule not in
            (result["originalMeshPath"],result["accessoryPath"]),"separate independent capsule path")
        allowed.add(capsule)
    comps=raw.get("components");bodies=raw.get("bodies")
    req(type(comps) is list and type(bodies) is list and all(c.get("path") in allowed and c.get("owner")==p["path"] for c in comps),
        "no foreign/accessory physical component reads")
    calibration_candidates=[]
    for b in bodies:
        req(b.get("component") in allowed and (b.get("id")=="capsule")==
            (capsule is not None and b.get("component")==capsule),"physical row scope")
        if b.get("id")=="capsule":continue
        # A foreign/unknown shape can make the original actor mass include
        # a weld. Retain raw mass evidence, do not call it independently
        # calibrated skeletal mass. This is a conservative eligibility
        # view; exact peer normalized body validity remains mandatory.
        shapes=b.get("shapes")
        if (b.get("valid_body") is True and b.get("original_handle_present") is True and
            b.get("original_component_matches") is True and b.get("welded") is False and
            b.get("weld_root_id")==b.get("id") and not b.get("measurement_gap") and
            type(shapes) is list and shapes and all(s.get("original_body_id")==b.get("id") and
                s.get("actual_actor_id")==b.get("snapshot_handle_id") for s in shapes)):
            calibration_candidates.append(b["id"])
    return {**result,"nativeRosterMatched":True,"rawOriginalShapeOwnershipCandidates":sorted(calibration_candidates),
        "actualIndependentMassCalibrationProven":False,"runtimeAttestationVerifiedByThisTool":False}
