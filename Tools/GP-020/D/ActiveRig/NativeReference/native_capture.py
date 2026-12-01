"""DEC-006 read-only editor probe. No asset save, spawn, play or input.
Run only in Tester-authorized isolated editor; native API availability
and actual effective assets must be confirmed by Tester. A capture is
NOT a static/runtime acceptance result. Standard-library mock tested.
"""
import hashlib
import json
import math
import os
from pathlib import Path
import stat

PAWN = "/Game/SirrohIntegration/BP_SirrohCharacter"
GRAPHS = (
    PAWN,
    "/AST_StateManager/Blueprints/MovementModes/BP_Ragdoll",
    "/AST_StateManager/Blueprints/MovementModes/BP_TransitionToRagdoll",
    "/AST_StateManager/Blueprints/MovementModes/BP_TransitionFromRagdoll",
    "/Game/Blueprints/MovementModes/BP_MovementMode_Ragdoll",
    "/AST_StateManager/Blueprints/ActorComponent/BPC_StateManager",
)
MAX_ITEMS = 512
MAX_GRAPH_BYTES = 16 * 1024 * 1024

def digest(data):
    return hashlib.sha256(data).hexdigest()

def clean_path(value):
    p = Path(value)
    if not p.is_absolute() or ".." in p.parts:
        raise ValueError("absolute non-traversing path required")
    for q in (p, *p.parents):
        if q.exists() or q.is_symlink():
            st = q.lstat()
            if q.is_symlink() or getattr(st, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400):
                raise ValueError("reparse/symlink path refused")
    return p.resolve()

def guard(u, expected_saved, expected_project, output):
    saved = clean_path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))
    project = clean_path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
    if saved != clean_path(expected_saved) or project != clean_path(expected_project):
        raise ValueError("isolated project/Saved mismatch")
    out = clean_path(output)
    if out.parent != saved / "GP020RigNativeReference" or out.exists():
        raise ValueError("fresh output under isolated Saved/GP020RigNativeReference required")
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    if not world or not world.get_path_name().startswith("/Temp/"):
        raise ValueError("not isolated temporary editor world")
    if "LudusAI" in list(u.PluginBlueprintLibrary.get_enabled_plugin_names()):
        raise ValueError("unexpected enabled plugin")
    return out, world.get_path_name()

def path_of(x):
    try:
        p = x.get_path_name()
        return p if isinstance(p, str) and p.startswith("/") else None
    except Exception:
        return None

def read(obj, prop):
    if obj is None:
        return None, "NO_OBJECT"
    try:
        return obj.get_editor_property(prop), None
    except Exception as e:
        return None, type(e).__name__

def call(obj, method, *args):
    try:
        return getattr(obj, method)(*args), None
    except Exception as e:
        return None, type(e).__name__

def scalar(x):
    # No generic object dump. Selected reflected scalar fields only.
    if x is None or isinstance(x, (bool, str, int)):
        return x
    if isinstance(x, float):
        if not math.isfinite(x):
            raise ValueError("nonfinite")
        return x
    p = path_of(x)
    if p:
        return {"object": p}
    if type(x).__name__ in ("Name", "Text") or hasattr(type(x), "__members__"):
        return str(x)
    # Native Unreal math structs. Preserve raw UE units; do not convert.
    for names in (("x", "y", "z", "w"), ("x", "y", "z"), ("pitch", "yaw", "roll"),
                  ("r", "g", "b", "a"), ("translation", "rotation", "scale3d")):
        try:
            values = [getattr(x, n) for n in names]
        except (AttributeError, TypeError):
            continue
        return dict(zip(names, (scalar(v) for v in values)))
    raise TypeError("not a supported scalar/transform")

def fields(obj, names):
    present, missing = {}, {}
    for name in names:
        value, error = read(obj, name)
        if error:
            missing[name] = error
            continue
        try:
            present[name] = scalar(value)
        except Exception as e:
            missing[name] = type(e).__name__
    return {"read": present, "unavailable": missing}

def sequence(obj, name):
    v, e = read(obj, name)
    if e or v is None:
        return None, e or "NULL"
    try:
        if len(v) > MAX_ITEMS:
            return None, "CAP_EXCEEDED"
        return list(v), None
    except Exception as e:
        return None, type(e).__name__

def nested(obj, name, names):
    v, e = read(obj, name)
    return {"unavailable": e or "NULL"} if e or v is None else fields(v, names)

def geometry(obj):
    agg, e = read(obj, "agg_geom")
    if e or agg is None:
        return {"unavailable": e or "NULL"}
    out = {}
    for key in ("sphere_elems", "box_elems", "sphyl_elems", "convex_elems",
                "tapered_capsule_elems", "level_set_elems", "skinned_level_set_elems"):
        items, error = sequence(agg, key)
        if error:
            out[key] = {"unavailable": error}
            continue
        out[key] = [fields(it, ("name", "center", "rotation", "transform", "radius",
                               "length", "x", "y", "z", "radius0", "radius1",
                               "collision_enabled", "contribute_to_mass")) for it in items]
        # Never upload vertices/skin/animation raw arrays. Counts only.
        if key == "convex_elems":
            for entry, item in zip(out[key], items):
                vertices, err = read(item, "vertex_data")
                try:
                    entry["vertex_count"] = len(vertices) if err is None else None
                except TypeError:
                    entry["vertex_count"] = None
    return out

BODY = ("bone_name", "physics_type", "collision_trace_flag", "phys_material",
        "collision_reponse", "collision_response", "mass_in_kg", "mass_in_kg_override")
INSTANCE = ("mass_in_kg_override", "override_mass", "mass_scale", "com_nudge",
            "inertia_tensor_scale", "linear_damping", "angular_damping", "enable_gravity",
            "simulate_physics", "collision_profile_name", "collision_enabled",
            "object_type", "collision_responses", "phys_material_override")
CONSTRAINT = ("joint_name", "constraint_bone1", "constraint_bone2", "pos1", "pos2",
              "pri_axis1", "pri_axis2", "sec_axis1", "sec_axis2", "angular_rotation_offset",
              "profile_instance")
PROFILE = ("disable_collision", "linear_limit", "cone_limit", "twist_limit",
           "linear_drive", "angular_drive", "projection_linear_tolerance",
           "projection_angular_tolerance", "enable_projection")
LIMIT = ("motion", "swing1_motion", "swing2_motion", "twist_motion",
         "swing1_limit_degrees", "swing2_limit_degrees", "twist_limit_degrees",
         "limit", "soft_constraint", "stiffness", "damping", "restitution",
         "contact_distance")
DRIVE = ("position_target", "velocity_target", "orientation_target",
         "angular_velocity_target", "angular_drive_mode", "slerp_drive",
         "twist_drive", "swing_drive", "x_drive", "y_drive", "z_drive",
         "stiffness", "damping", "max_force", "enable_position_drive", "enable_velocity_drive")

def constraint(item):
    out = fields(item, ("name",))
    inst, e = read(item, "default_instance")
    if e or inst is None:
        out["instance"] = {"unavailable": e or "NULL"}
        return out
    out["instance"] = fields(inst, CONSTRAINT[:-1])
    profile, e = read(inst, "profile_instance")
    if e or profile is None:
        out["profile"] = {"unavailable": e or "NULL"}
        return out
    out["profile"] = fields(profile, ("disable_collision", "enable_projection",
                                      "projection_linear_tolerance", "projection_angular_tolerance"))
    for name in ("linear_limit", "cone_limit", "twist_limit"):
        out["profile"][name] = nested(profile, name, LIMIT)
    for name in ("linear_drive", "angular_drive"):
        drive, e = read(profile, name)
        if e or drive is None:
            out["profile"][name] = {"unavailable": e or "NULL"}
            continue
        out["profile"][name] = fields(drive, DRIVE[:5] + DRIVE[-5:])
        for axis in DRIVE[5:11]:
            out["profile"][name][axis] = nested(drive, axis, DRIVE[-5:])
    return out

def physics_asset(asset):
    out = {"object": path_of(asset), "evidence_kind": "AUTHORED_REFLECTED_NOT_LIVE"}
    bodies, error = sequence(asset, "skeletal_body_setups")
    out["bodies"] = {"unavailable": error} if error else [
        {"body": fields(b, BODY), "instance": nested(b, "default_instance", INSTANCE),
         "geometry": geometry(b)} for b in bodies]
    joints, error = sequence(asset, "constraint_setup")
    out["constraints"] = {"unavailable": error} if error else [constraint(c) for c in joints]
    return out

def mesh_candidate(comp):
    mesh, me = call(comp, "get_skeletal_mesh_asset")
    if me or mesh is None:
        mesh, me = read(comp, "skeletal_mesh_asset")
    if me or mesh is None:
        mesh, me = read(comp, "skeletal_mesh")
    asset, ae = call(comp, "get_physics_asset")
    if ae or asset is None:
        asset, ae = read(comp, "physics_asset_override")
    if asset is None and mesh is not None:
        asset, ae = read(mesh, "physics_asset")
    skeleton, se = read(mesh, "skeleton")
    out = {"component": path_of(comp), "mesh": path_of(mesh), "skeleton": path_of(skeleton),
           "physics_asset": path_of(asset), "identity_errors": {"mesh": me, "asset": ae, "skeleton": se},
           "component_fields": fields(comp, ("relative_location", "relative_rotation", "relative_scale3d",
                                            "physics_asset_override", "animation_mode", "anim_class",
                                            "collision_profile_name", "body_instance"))}
    if asset is not None and path_of(asset):
        out["physics"] = physics_asset(asset)
    # CDO/template enumeration is not evidence that overrides are effective.
    out["effective_binding"] = "REVIEW_REQUIRED"
    return out

def components(u, bp, cdo):
    out, seen, gaps = [], set(), []
    def add(comp, origin):
        name = path_of(comp)
        if not name or (name, origin) in seen:
            return
        seen.add((name, origin))
        cls, _ = call(comp, "get_class")
        class_path = path_of(cls)
        if isinstance(comp, u.SkeletalMeshComponent):
            value = mesh_candidate(comp)
        else:
            value = {"component": name, "class": class_path,
                     "fields": fields(comp, ("relative_location", "relative_rotation",
                                "relative_scale3d", "capsule_radius", "capsule_half_height",
                                "collision_profile_name", "body_instance"))}
            if class_path and "PhysicsControl" in class_path:
                value["control_fields"] = fields(comp, ("control_setups", "body_modifier_setups",
                    "controls", "body_modifiers", "control_profiles", "current_profile"))
                value["control_profiles"] = "REVIEW_EXACT_GRAPH_AND_EFFECTIVE_VALUES"
        out.append({"origin": origin, **value})
    if cdo is not None:
        items, error = call(cdo, "get_components_by_class", u.ActorComponent)
        if error or items is None:
            gaps.append("CDO components: " + str(error))
        else:
            for comp in list(items)[:MAX_ITEMS]:
                add(comp, "CDO")
    try:
        sys = u.get_engine_subsystem(u.SubobjectDataSubsystem)
        handles = sys.k2_gather_subobject_data_for_blueprint(bp)
        if len(handles) > MAX_ITEMS:
            raise ValueError("CAP_EXCEEDED")
        lib = u.SubobjectDataBlueprintFunctionLibrary
        for handle in handles:
            data, error = call(lib, "get_data", handle)
            if error or data is None:
                gaps.append("subobject data: " + str(error))
                continue
            obj, error = call(lib, "get_object_for_blueprint", data, bp)
            if error or obj is None:
                obj, error = call(lib, "get_object", data)
            if error or obj is None:
                gaps.append("subobject object: " + str(error))
            elif isinstance(obj, u.ActorComponent):
                add(obj, "BLUEPRINT_SUBOBJECT_TEMPLATE")
    except Exception as e:
        gaps.append("subobject enumeration unavailable: " + type(e).__name__)
    return out, gaps

def capture(u, out, world):
    # out is freshly guarded; local raw graph exports may contain authored
    # content. Never commit them. Only bounded derived metadata/hash receipts.
    out.mkdir(parents=True, exist_ok=False)
    packet = {"schema": "gp020-rig-raw-v1", "world": world,
              "status": "COLLECTED_REVIEW_REQUIRED", "scope": "STATIC_ONLY",
              "graphs": [], "components": [], "gaps": []}
    version, error = call(u.SystemLibrary, "get_engine_version")
    packet["engine_version"] = version if isinstance(version, str) else None
    if error:
        packet["gaps"].append("engine version: " + error)
    for i, path in enumerate(GRAPHS):
        row = {"requested": path}
        asset, error = call(u, "load_asset", path)
        row["object"] = path_of(asset)
        if error or not row["object"]:
            row["status"] = "UNAVAILABLE"
            row["error"] = error or "NULL"
        else:
            try:
                analyzer = u.BlueprintAnalyzerLibrary
                result = analyzer.analyze_blueprint(asset)
                raw = analyzer.export_to_json(result)
                data = raw.encode("utf-8")
                if len(data) > MAX_GRAPH_BYTES:
                    raise ValueError("CAP_EXCEEDED")
                parsed = json.loads(raw)
                if not isinstance(parsed, (dict, list)):
                    raise ValueError("non-graph JSON")
                name = "graph-%02d.json" % i
                (out / name).write_bytes(data)
                row.update(status="EXPORTED_REVIEW_REQUIRED", file=name,
                           sha256=digest(data), bytes=len(data))
            except Exception as e:
                row.update(status="UNAVAILABLE", error=type(e).__name__)
        packet["graphs"].append(row)
        if i == 0 and asset is not None:
            cl, error = call(u, "load_class", None, PAWN + ".BP_SirrohCharacter_C")
            cdo, ce = call(u, "get_default_object", cl) if cl is not None else (None, error or "NULL")
            packet["pawn_class"] = path_of(cl)
            if ce:
                packet["gaps"].append("CDO: " + ce)
            try:
                packet["components"], gaps = components(u, asset, cdo)
                packet["gaps"].extend(gaps)
            except Exception as e:
                packet["gaps"].append("component extraction: " + type(e).__name__)
    # Candidate struct identity only. Finding a name is not proof of
    # producer/consumer or even use by the actual pawn.
    packet["ragdoll_input_candidates"] = []
    try:
        reg = u.AssetRegistryHelpers.get_asset_registry()
        for mount in ("/AST_StateManager", "/Game/Blueprints"):
            items = reg.get_assets_by_path(mount, recursive=True)
            for item in items:
                if str(item.asset_name).casefold() == "s_movercustominputs_ragdoll":
                    packet["ragdoll_input_candidates"].append(str(item.package_name))
                    if len(packet["ragdoll_input_candidates"]) > MAX_ITEMS:
                        raise ValueError("CAP_EXCEEDED")
    except Exception as e:
        packet["gaps"].append("ragdoll input discovery: " + type(e).__name__)
    packet["gaps"] += [
        "Effective inherited/instance overrides require independent confirmation.",
        "Actual mass, COM and inertia are NOT established by static fields.",
        "Constraint/profile semantics and S_MoverCustomInputs_Ragdoll graph linkage require review.",
        "Animation existence, authored targets and native runtime NOT established by this probe.",
        "Package pre/post hashes and build provenance supplied independently by Tester."
    ]
    data = json.dumps(packet, indent=2, allow_nan=False).encode("utf-8")
    (out / "capture.json").write_bytes(data)
    return packet

def main():
    import unreal as u
    # Environment values are identity guards, not a local grant.
    out, world = guard(u, os.environ["GP020_RIG_EXPECTED_SAVED"],
                       os.environ["GP020_RIG_EXPECTED_PROJECT"], os.environ["GP020_RIG_RESULT"])
    capture(u, out, world)
    u.log("GP020_RIG_STATIC_CAPTURE_REVIEW_REQUIRED " + str(out / "capture.json"))

if __name__ == "__main__":
    main()
