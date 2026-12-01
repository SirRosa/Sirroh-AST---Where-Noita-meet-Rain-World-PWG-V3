"""Read-only authored animation sample candidate; actual UE API not run.
Explicit graph-resolved AnimationSequence only, no montage guessing,
runtime pose reads, asset modification, input or playback.
"""
import json
import math
import os
from pathlib import Path
from native_capture import guard, clean_path, digest, path_of, call, scalar

MAX_BONES = 64
MAX_TIMES = 64

def check_plan(plan):
    if not isinstance(plan, dict) or plan.get("schema") != "gp020-rig-authored-sample-v1":
        raise ValueError("unsupported plan")
    asset = plan.get("asset")
    if not isinstance(asset, str) or not asset.startswith("/") or "." not in asset:
        raise ValueError("exact object path required")
    evidence = plan.get("graph_sha256", "")
    if not isinstance(evidence, str) or len(evidence) != 64 or any(c not in "0123456789abcdef" for c in evidence):
        raise ValueError("graph evidence hash required")
    bones, times = plan.get("bones"), plan.get("times_s")
    if not isinstance(bones, list) or not 1 <= len(bones) <= MAX_BONES or any(
        not isinstance(b, str) or not b or len(b) > 128 for b in bones
    ) or len(set(bones)) != len(bones):
        raise ValueError("invalid explicit bone list")
    if not isinstance(times, list) or not 1 <= len(times) <= MAX_TIMES or any(
        isinstance(t, bool) or not isinstance(t, (int, float)) or not math.isfinite(t) or t < 0 for t in times
    ) or any(a >= b for a, b in zip(times, times[1:])):
        raise ValueError("invalid ordered sample times")
    return asset, bones, times

def sample(u, plan):
    path, bones, times = check_plan(plan)
    seq, e = call(u, "load_asset", path)
    if e or path_of(seq) != path or not isinstance(seq, u.AnimationSequence):
        raise ValueError("not exact graph-resolved AnimationSequence")
    length, e = call(seq, "get_play_length")
    if e or isinstance(length, bool) or not isinstance(length, (int, float)) or not math.isfinite(length) or length <= 0:
        raise ValueError("sequence length unavailable")
    if times[-1] > length:
        raise ValueError("sample exceeds actual sequence length")
    lib = getattr(u, "AnimationLibrary", None)
    if lib is None:
        raise ValueError("AnimationLibrary unavailable; independent verified read route required")
    actual_names, e = call(lib, "get_bone_names", seq)
    if e or actual_names is None:
        raise ValueError("actual animation bone enumeration unavailable")
    actual_names = set(map(str, actual_names))
    if any(b not in actual_names for b in bones):
        raise ValueError("bone missing from actual animation")
    result = {"schema": "gp020-rig-authored-samples-v1", "asset": path,
              "graph_sha256": plan["graph_sha256"], "length_s": length,
              "space": "API_RETURNED_UNVERIFIED", "root_motion_extraction_requested": False,
              "status": "COLLECTED_REVIEW_REQUIRED", "samples": [], "gaps": []}
    for t in times:
        frame = {"time_s": t, "bones": {}}
        for b in bones:
            value, error = call(lib, "get_bone_pose_for_time", seq, b, t, False)
            if error or value is None:
                result["gaps"].append({"time_s": t, "bone": b, "error": error or "NULL"})
                continue
            try:
                transform = scalar(value)
                if not isinstance(transform, dict) or not {"translation", "rotation", "scale3d"} <= transform.keys():
                    raise ValueError("not a transform")
                frame["bones"][b] = transform
            except Exception as exc:
                result["gaps"].append({"time_s": t, "bone": b, "error": type(exc).__name__})
        result["samples"].append(frame)
    if result["gaps"]:
        result["status"] = "PARTIAL"
    return result

def main():
    import unreal as u
    out, _ = guard(u, os.environ["GP020_RIG_EXPECTED_SAVED"],
                   os.environ["GP020_RIG_EXPECTED_PROJECT"], os.environ["GP020_RIG_RESULT"])
    plan_path = clean_path(os.environ["GP020_RIG_SAMPLE_PLAN"])
    saved = clean_path(os.environ["GP020_RIG_EXPECTED_SAVED"])
    if saved not in plan_path.parents or not plan_path.is_file() or plan_path.stat().st_size > 65536:
        raise ValueError("bounded sample plan under isolated Saved required")
    plan = json.loads(plan_path.read_text(encoding="utf-8"))
    data = sample(u, plan)
    out.mkdir(parents=True, exist_ok=False)
    raw = json.dumps(data, allow_nan=False, indent=2).encode("utf-8")
    (out / "authored-samples.json").write_bytes(raw)
    u.log("GP020_RIG_AUTHORED_SAMPLES_REVIEW_REQUIRED sha256=" + digest(raw))

if __name__ == "__main__":
    main()
