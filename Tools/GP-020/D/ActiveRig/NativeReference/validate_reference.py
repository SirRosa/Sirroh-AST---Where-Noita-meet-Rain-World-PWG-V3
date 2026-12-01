"""Offline completeness/provenance/math checks; never native authentication.
Only normalized, reviewer-confirmed measurements; never auto-fill unavailable
fields from fixtures. Strict packet candidate for later representation design.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import sys

SHA = re.compile(r"^[0-9a-f]{64}$")
COMMIT = re.compile(r"^[0-9a-f]{40}$")
UNITS = {"length": "cm", "mass": "kg", "inertia": "kg*m^2",
         "angle": "rad", "time": "s", "force": "N", "torque": "N*m"}
PROVENANCE = {"AUTHORED_MEASURED", "LIVE_MEASURED"}

def finite(v):
    return not isinstance(v, bool) and isinstance(v, (int, float)) and math.isfinite(v)

def vector(v, n):
    return isinstance(v, list) and len(v) == n and all(finite(x) for x in v)

def text(v):
    return isinstance(v, str) and bool(v.strip())

def sha(v):
    return isinstance(v, str) and SHA.fullmatch(v) is not None

def exact_object(v):
    return text(v) and v.startswith("/") and "." in v

def angle_xz(bind, sample, facing):
    # Input is an independently verified common-frame direction vector,
    # never assumed from a raw local bone transform. UE cm cancels in angle.
    if not vector(bind, 3) or not vector(sample, 3) or type(facing) is not int or facing not in (-1, 1):
        raise ValueError("invalid projected direction")
    if min(math.hypot(bind[0], bind[2]), math.hypot(sample[0], sample[2])) < .001:
        raise ValueError("degenerate X/Z direction")
    a = math.atan2(-facing * bind[0], bind[2])
    b = math.atan2(-facing * sample[0], sample[2])
    return math.remainder(b - a, 2 * math.pi)

def relative_target(bind_a, sample_a, bind_b, sample_b, facing, rest):
    if not finite(rest):
        raise ValueError("invalid measured rest angle")
    return math.remainder(angle_xz(bind_b, sample_b, facing) -
                          angle_xz(bind_a, sample_a, facing) + rest, 2 * math.pi)

def validate(p, allow_synthetic=False):
    errors = []
    def require(ok, label):
        if not ok:
            errors.append(label)
        return bool(ok)
    def obj(value):
        return value if isinstance(value, dict) else {}
    def seq(value):
        return value if isinstance(value, list) else []
    if not isinstance(p, dict):
        return ["packet must be an object"]
    require(p.get("schema") == "gp020-rig-reference-v1", "schema")
    require(p.get("units") == UNITS, "explicit normalized units")
    synthetic = p.get("synthetic")
    require(type(synthetic) is bool and (not synthetic or allow_synthetic), "synthetic is not native evidence")
    require(p.get("scope") == "STATIC_REFERENCE", "scope")
    require(p.get("missing") == [], "required evidence missing")
    meta = obj(p.get("provenance"))
    require(isinstance(meta.get("commit"), str) and COMMIT.fullmatch(meta["commit"]), "source SHA")
    for field in ("build", "engine_cl", "reviewer", "isolation"):
        require(text(meta.get(field)), "provenance." + field)
    require(meta.get("baseline_verified") is True, "baseline verified")
    assets = obj(p.get("assets"))
    for name in ("pawn", "component", "mesh", "skeleton", "physics_asset"):
        require(exact_object(assets.get(name)), "actual " + name)
    require(assets.get("effective_binding_verified") is True, "effective asset binding")
    evidence = obj(p.get("evidence"))
    for key, row in evidence.items():
        row = obj(row)
        require(text(key) and text(row.get("locator")) and sha(row.get("sha256")), "evidence " + str(key))
        require(row.get("kind") in ("PACKAGE", "GRAPH", "MEASURED_VALUES", "AUTHORED_SAMPLE", "REVIEW"), "evidence kind " + str(key))
        if row.get("kind") == "PACKAGE":
            require(sha(row.get("pre_sha256")) and row.get("pre_sha256") == row.get("sha256") == row.get("post_sha256"),
                    "package pre/post unchanged " + str(key))
    def refs(x, label, kinds=()):
        valid = require(isinstance(x, list) and bool(x) and all(text(v) and v in evidence for v in x), label + " evidence refs")
        if valid:
            for kind in kinds:
                require(any(obj(evidence[v]).get("kind") == kind for v in x), label + " requires " + kind)
    for k in ("pawn", "mesh", "skeleton", "physics_asset"):
        require(any(obj(row).get("kind") == "PACKAGE" and obj(row).get("locator") == assets.get(k)
                    for row in evidence.values()), "package receipt for " + k)
    refs(assets.get("refs"), "asset binding")
    capsule = obj(p.get("capsule"))
    require(all(finite(capsule.get(k)) and capsule[k] > 0 for k in ("radius_cm", "half_height_cm", "mass_kg")) and
            capsule.get("half_height_cm", 0) >= capsule.get("radius_cm", 1), "capsule geometry/mass")
    require(vector(capsule.get("root_offset_cm"), 3), "capsule root relation")
    refs(capsule.get("refs"), "capsule", ("MEASURED_VALUES",))
    bodies, names = seq(p.get("bodies")), set()
    require(bool(bodies), "measured bodies")
    for row in bodies:
        row = obj(row)
        name = row.get("id")
        if not require(text(name) and name not in names, "unique body"):
            continue
        names.add(name)
        require(text(row.get("bone")) and text(row.get("parent_bone")), name + " bone hierarchy (ROOT explicit)")
        require(row.get("provenance") in PROVENANCE, name + " measurement provenance")
        require(finite(row.get("mass_kg")) and row["mass_kg"] > 0, name + " mass")
        require(vector(row.get("com_local_cm"), 3), name + " COM")
        # Principal moments and axes must have been measured; don't turn
        # inertia_tensor_scale into actual inertia or discard orientation.
        require(vector(row.get("principal_inertia_kg_m2"), 3) and all(v > 0 for v in row["principal_inertia_kg_m2"]), name + " inertia")
        require(vector(row.get("principal_axes_quat"), 4) and abs(sum(v*v for v in row["principal_axes_quat"]) - 1) < .001, name + " inertia axes")
        require(vector(row.get("bone_to_body_translation_cm"), 3), name + " body offset")
        require(vector(row.get("bone_to_body_quat"), 4) and abs(sum(v*v for v in row["bone_to_body_quat"]) - 1) < .001, name + " body orientation")
        require(text(row.get("collision_profile")) and text(row.get("collision_filter_receipt")), name + " collision")
        require(all(finite(row.get(k)) and row[k] >= 0 for k in ("linear_damping", "angular_damping", "friction", "restitution")), name + " material/damping")
        require(type(row.get("gravity")) is bool and type(row.get("simulated")) is bool, name + " simulation flags")
        shapes = seq(row.get("shapes"))
        require(bool(shapes), name + " shapes")
        for shape in shapes:
            shape = obj(shape)
            require(shape.get("type") in ("BOX", "SPHERE", "CAPSULE", "CONVEX", "OTHER_MEASURED"), name + " shape type")
            require(vector(shape.get("offset_cm"), 3), name + " shape offset")
            require(vector(shape.get("rotation_quat"), 4) and abs(sum(v*v for v in shape["rotation_quat"]) - 1) < .001, name + " shape rotation")
            require(vector(shape.get("scale"), 3) and all(v > 0 for v in shape["scale"]), name + " shape scale")
            dims = shape.get("dimensions_cm")
            require(isinstance(dims, dict) and bool(dims) and all(text(k) and finite(v) and v > 0 for k,v in dims.items()), name + " shape dimensions")
            refs(shape.get("refs"), name + " shape")
        refs(row.get("refs"), name, ("MEASURED_VALUES",))
    joint_ids, edges = set(), []
    joints = seq(p.get("constraints"))
    require(bool(joints), "measured constraints")
    for row in joints:
        row = obj(row)
        j = row.get("id")
        if not require(text(j) and j not in joint_ids, "unique constraint"):
            continue
        joint_ids.add(j)
        a,b = row.get("a"), row.get("b")
        if require(text(a) and text(b) and a in names and b in names and a != b, j + " closure"):
            edges.append((a,b))
        for end in ("a", "b"):
            require(vector(row.get(end+"_anchor_cm"), 3), j + " frame " + end)
            q = row.get(end+"_quat")
            require(vector(q,4) and abs(sum(v*v for v in q)-1)<.001, j + " frame orientation " + end)
        limits = obj(row.get("angular_limits_rad"))
        for axis in ("twist", "swing1", "swing2"):
            spec = obj(limits.get(axis))
            require(spec.get("motion") in ("FREE", "LOCKED", "LIMITED"), j+" "+axis+" motion")
            if spec.get("motion") == "LIMITED":
                require(vector(spec.get("range"),2) and spec["range"][0]<=spec["range"][1], j+" "+axis+" range")
        require(text(row.get("linear_limits_receipt")) and text(row.get("drive_receipt")), j+" linear/drive fields")
        require(type(row.get("disable_collision")) is bool, j+" collision rule")
        refs(row.get("refs"), j, ("MEASURED_VALUES",))
    if names:
        connected={next(iter(names))}
        for _ in names:
            for a,b in edges:
                if a in connected or b in connected:
                    connected.update((a,b))
        require(connected==names,"constraint closure disconnected")
    profiles = obj(p.get("profiles"))
    for k in ("Kinematic", "Ragdoll", "PhysicalAnimation"):
        row = obj(profiles.get(k))
        require(row.get("state") in ("MEASURED", "EXPLICITLY_ABSENT"), "profile " + k)
        refs(row.get("refs"), "profile " + k)
    support = obj(p.get("support"))
    for limb in ("foot", "hand"):
        ids = support.get(limb)
        require(isinstance(ids,list) and bool(ids) and all(text(v) and v in names for v in ids), "actual "+limb+" body mapping")
    refs(support.get("refs"), "support geometry")
    transition = obj(p.get("transition"))
    for k in ("state_manager", "mover", "input_producer", "input_consumer", "authority", "gating", "node_pin_chain"):
        require(text(transition.get(k)), "transition "+k)
    refs(transition.get("refs"), "transition", ("GRAPH",))
    action = obj(p.get("action"))
    if action.get("state") == "EXPLICITLY_ABSENT":
        require(text(action.get("absence_reason")), "explicit action absence rationale")
        refs(action.get("refs"), "action absence", ("GRAPH",))
    elif action.get("state") == "MEASURED":
        require(exact_object(action.get("asset")), "actual animation asset")
        require(any(obj(row).get("kind") == "PACKAGE" and obj(row).get("locator") == action.get("asset")
                    for row in evidence.values()), "animation package receipt")
        require(finite(action.get("duration_s")) and action["duration_s"] > 0, "action duration")
        require(text(action.get("root_motion_receipt")) and action.get("space") == "VERIFIED_COMMON_FRAME", "authored sample frame/root")
        frames = seq(action.get("samples"))
        require(len(frames) >= 2, "authored sequence samples")
        previous=-1
        for frame in frames:
            frame=obj(frame)
            t=frame.get("time_s")
            if require(finite(t) and t>previous and t>=0 and finite(action.get("duration_s")) and t<=action["duration_s"], "ordered action sample"):
                previous=t
            endpoints=obj(frame.get("directions"))
            require(bool(endpoints) and all(text(k) and vector(v,3) and math.hypot(v[0],v[2])>=.001 for k,v in endpoints.items()), "actual nondegenerate directions")
            refs(frame.get("refs"), "sample", ("AUTHORED_SAMPLE",))
        refs(action.get("refs"), "action", ("GRAPH", "AUTHORED_SAMPLE"))
    else:
        errors.append("authored action unknown")
    return errors

def main(argv=None):
    ap=argparse.ArgumentParser()
    ap.add_argument("packet")
    ap.add_argument("--allow-synthetic", action="store_true", help="fixture verification only")
    args=ap.parse_args(argv)
    try:
        path=Path(args.packet)
        if path.stat().st_size>8*1024*1024:
            raise ValueError("packet cap exceeded")
        p=json.loads(path.read_text(encoding="utf-8"))
        errors=validate(p,args.allow_synthetic)
    except Exception as exc:
        print("INVALID_PACKET", type(exc).__name__, str(exc))
        return 2
    if errors:
        print("INCOMPLETE_OR_INVALID")
        for e in errors:
            print("-",e)
        return 1
    print("SYNTHETIC_STRUCTURE_PASS" if p["synthetic"] else "STRUCTURE_PASS_REVIEW_REQUIRED")
    print("No native measurement or authenticity verified by validator.")
    return 0

if __name__ == "__main__":
    sys.exit(main())
