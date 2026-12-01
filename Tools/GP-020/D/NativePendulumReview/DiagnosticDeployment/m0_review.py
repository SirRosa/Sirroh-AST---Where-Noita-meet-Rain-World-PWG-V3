"""Independent M0 interpretation of the exact compiled B012 GT receipt.
Only a prospective evidence receiver; cannot run UE, grant runtime or admit
a physical profile. No solver clock, force-free or calibrated damping claim.
"""
from pathlib import Path
import math
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"SharedMeasurement"))
from measurement_receipt import load, validate, frame, vec, finite, req, mask

ROOTS={"rod":("PhysicsRod","/Engine/BasicShapes/Cube.Cube"),
       "payload":("PullPushObject","/Game/POIKit/Underground/Meshes/SM_Pushable_Crate.SM_Pushable_Crate")}
HISTORICAL_MASS={"rod":3.000000238418579,"payload":60.0}
MASS_TOL_KG=.01
FRAME_TOL_CM=.02
AXIS_TOL=1e-5

def rot(axes,v):
    return [sum(axes[j][i]*v[j] for j in range(3)) for i in range(3)]
def normdiff(a,b):
    return math.dist(a,b)

def projected_mass(b):
    # Frames are actual physical rigid transforms, never scaled component mesh
    # transforms. frame() validates proper unit quaternion and unit scale.
    body=frame(b["body_world"]);local=frame(b["mass_local"]);world=frame(b["mass_world"])
    axes=body["axes"];laxes=local["axes"];waxes=world["axes"]
    pos=rot(axes,local["originCm"])
    expected=[body["originCm"][i]+pos[i] for i in range(3)]
    req(normdiff(expected,world["originCm"])<=FRAME_TOL_CM,"mass frame COM composition")
    req(all(normdiff(rot(axes,laxes[i]),waxes[i])<=AXIS_TOL for i in range(3)),"mass frame basis composition")
    # Intended X/Z plane requires actual body Y aligned with world +Y.
    req(normdiff(axes[1],[0.,1.,0.])<=AXIS_TOL,"out-of-plane body orientation")
    I=b["principal_inertia_kg_cm2"]
    req(vec(I,3) and min(I)>0,"positive actual principal inertia")
    # e_y^T R I R^T e_y at COM, not a component of unrotated inertia
    # or the parallel-axis moment about body origin.
    iy=sum(I[k]*laxes[k][1]**2 for k in range(3))*1e-4
    req(finite(iy) and iy>0,"invalid planar COM inertia")
    x,y,z=local["originCm"]
    return {"massKg":b["mass_kg"],"localComXZ_m":[x*.01,z*.01],
            "discardedLocalComY_m":y*.01,"inertiaAboutCOM_Y_kgm2":iy,
            "frameComposition":"CONSISTENT_GT_SNAPSHOT",
            "planarGeometryAndDragAdmission":False}

def evaluate(raw,expected,roster):
    """expected: independently observed exact fixture identity (same fields as
    measurement_receipt.validate); roster: separately captured paths/owner/class,
    with actual actor IDs 'pendulum', 'payload' and full components map.
    Preflight/receipt provenance, actual independent readback and native DLL
    are checked separately by Tester. A JSON pass is not authentication.
    """
    p=load(raw);base=validate(p,expected)
    req(p["mode"]=="PENDULUM","wrong measurement mode")
    req(set(roster)=={"pendulum","payload","components"},"independent roster contract")
    components=roster["components"]
    req(type(components) is dict and len(components)==45,"independent exact primitive roster required")
    req(roster["pendulum"]==p.get("pendulum") and roster["payload"]==p.get("payload") and
        roster["pendulum"]!=roster["payload"],"pair binding")
    req(all(type(roster[k]) is str and roster[k].startswith(p["world"]+":PersistentLevel.") for k in ("pendulum","payload")),"pair world")
    actual={x["path"]:x for x in p["components"]}
    req(set(actual)==set(components),"exact independent component closure")
    for path,c in components.items():
        req(type(c) is dict and set(c)=={"owner","class"} and
            actual[path].get("owner")==c["owner"] and actual[path].get("class")==c["class"] and
            type(c["owner"]) is str and path.startswith(c["owner"]+"."),"component owner/class")
    bodies={b["id"]:b for b in p["bodies"]}
    req(len(bodies)==45 and {b["component"] for b in bodies.values()}==set(components),"body/primitive closure")
    req(set(bodies)=={"rod","payload"}|(set(components)-{roster["pendulum"]+".PhysicsRod",roster["payload"]+".PullPushObject"}),"logical body closure")
    for key,b in bodies.items():
        if key not in ROOTS:req(b["component"]==key,"nonroot slot identity")
    controls=p.get("positive_control_separate_read",{})
    debug=p.get("debugger",{})
    issues=list(p["issues"])
    observations={}
    for role,(name,mesh) in ROOTS.items():
        key=roster["pendulum" if role=="rod" else "payload"]+"."+name
        c=actual.get(key,{});b=bodies.get(role,{})
        try:
            req(b.get("component")==key and c.get("class")=="/Script/Engine.StaticMeshComponent" and c.get("static_mesh")==mesh,"exact root/mesh binding")
            req(c.get("owner")==roster["pendulum" if role=="rod" else "payload"],"exact root owner")
            req(c.get("component_reports_sim") is True and c.get("valid_physics_state") is True and c.get("component_registered") is True,"actual sim/state/registration")
            req(b.get("bone")=="None" and b.get("body_instance_id")==role and b.get("original_instance_present") is True and b.get("original_component_matches") is True
                and b.get("original_handle_present") is True and b.get("valid_body") is True and b.get("welded") is False
                and b.get("weld_root_id")==role and not b.get("measurement_gap"),"independent original instance")
            handle=b.get("snapshot_handle_id")
            req(type(handle) is str and handle and sum(q.get("snapshot_handle_id")==handle for q in bodies.values())==1,"unique physical handle")
            req(type(b.get("original_body_setup")) is str and b["original_body_setup"] and b["original_body_setup"]==c.get("body_setup"),"actual BodySetup identity")
            req(b.get("native_external_state") in ("SIMULATED","SLEEPING") and b.get("kinematic") is False,"actual dynamic state")
            mass=b.get("mass_kg");control=controls.get(role+"_get_mass_kg")
            req(finite(mass) and mass>0 and finite(control) and control>0 and abs(mass-control)<=MASS_TOL_KG,"independent mass control mismatch")
            m=projected_mass(b)
            responses=b.get("component_response64")
            req(type(responses) is list and len(responses)==64 and all(type(x) is int and x in (0,1,2) for x in responses),"actual configured 64 response coverage")
            shapes=b.get("shapes")
            req(type(shapes) is list and shapes,"missing actual shape rows")
            for shape in shapes:
                req(shape.get("original_body_id")==role and shape.get("actual_actor_id")==handle,"unproven actual shape owner")
                req(shape.get("filter_valid") is True and "block_mask64" in shape and "overlap_mask64" in shape,"unproven actual shape filter")
                mask(shape["block_mask64"]);mask(shape["overlap_mask64"])
            req(any(q.get("simulation_shape") is True and q.get("sim_filter_valid") is True for q in shapes),"no actual simulation shape")
            m.update({"actualShapeCount":len(shapes),"independentMassControlKg":control,
                      "historicalMassDifferenceKg":mass-HISTORICAL_MASS[role],
                      "historicalMassWithinDiagnosticTolerance":abs(mass-HISTORICAL_MASS[role])<=MASS_TOL_KG,
                      "externalLinearDrag":b.get("native_external_linear_ether_drag"),
                      "externalAngularDrag":b.get("native_external_angular_ether_drag"),
                      "status":"GT_MEASURED_CANDIDATE_ONLY"})
            observations[role]=m
        except (ValueError,KeyError,TypeError) as e:
            observations[role]={"status":"BLOCKED_FIELDS","reason":str(e)}
    # Null-mesh child records remain observations: actual original/weld/valid
    # state, never infer no-body merely from a null asset or zero query overlap.
    null_rows=[{"path":c["path"],"validPhysicsState":c.get("valid_physics_state"),
                "body":next(b for b in bodies.values() if b["component"]==c["path"])}
               for c in actual.values() if c.get("class")=="/Script/Engine.StaticMeshComponent" and c.get("static_mesh")==""]
    debug_known=(type(debug.get("actor")) is str and
                 debug["actor"].startswith(p["world"]+":PersistentLevel.GameplayDebuggerCategoryReplicator_") and
                 type(debug.get("enabled")) is bool and type(debug.get("actor_tick")) is bool)
    return {"status":"GT_ROOTS_OBSERVED_PARTIAL_ONLY" if all(v["status"]=="GT_MEASURED_CANDIDATE_ONLY" for v in observations.values()) else "BLOCKED_ROOT_FIELDS",
            "roots":observations,"debugger":{"observed":debug_known,"enabled":debug.get("enabled") if debug_known else None,
                                            "tick":debug.get("actor_tick") if debug_known else None},
            "nullMeshRows":null_rows,"nativeIssues":issues,"structural":base,
            "clockVerified":False,"isolationProven":False,"nativeParityProven":False,
            "admission":False,"calibratedDamping":None}
