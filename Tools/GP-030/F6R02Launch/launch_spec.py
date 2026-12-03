"""DEC028 A2 inert specification: emits argument templates, never launches UE.

No command execution, environment mutation, file staging or native verdict.
All <...> tokens are unresolved; D10 owns the future concrete candidate.
"""
import argparse
import copy
import itertools
import json
from fractions import Fraction

DECISION = "2330656cb2b1c051cf186d02f70b7dc4c368d161"
COMMON = "ac191e7facf3d3a5a2d3bbcc4bce1ae82c7dac6a"
WORLD, SEED, EPOCH = 17, 847, 1
BOTTOM, THICKNESS, HALF = 2, 1, 6
ORTHO_CM, MIN_SEPARATION_CM = 2680, 10
MIN_WIDTH, WIDTH, HEIGHT = 1600, 1600, 900
MAX_PIXELS = 4194304
CAMERA_Z = 440
NP_OVERRIDE = (
    "-ini:NetworkPrediction:[/Script/NetworkPrediction.NetworkPredictionSettingsObject]:"
    "Settings=(PreferredTickingPolicy=Fixed,ReplicatedManagerClassOverride=None,"
    "FixedTickFrameRate=60,bForceEngineFixTickForcePhysics=True,"
    "SimulatedProxyNetworkLOD=Interpolated,FixedTickInterpolationBufferedMS=100,"
    "IndependentTickInterpolationBufferedMS=100,IndependentTickInterpolationMaxBufferedMS=250,"
    "FixedTickInputSendCount=6,IndependentTickInputSendCount=6,MaximumRemoteInputFaultLimit=6)"
)
RENDER_OVERRIDE = (
    "-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=256,"
    "r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0,"
    "r.Lumen.DiffuseIndirect.Allow=0,r.Lumen.Reflections.Allow=0"
)
COMMON_FLAGS = (
    "-game", "-PWGv3Harness", "-PWGv3Sandbox", "-PWGv3Physics2DDynamic",
    "-PWGv3D32", "-PWGv3D32Diagnostics", "-PWGv3D32FixedNP", "-PWGv3J1Terrain",
    "-PWGv3J1WorldId=17", "-PWGv3J1FloorBottom=2",
    "-PWGv3J1FloorThickness=1", "-PWGv3J1RemovalHalfCells=6",
    "-PWGv3J3TerrainMP", "-PWGv3J3PhaseTrace", NP_OVERRIDE,
    "-PWGv3Fix001Diagnostic", "-PWGv3D2WriterPilot",
    "-DisablePlugins=LudusAI", "-windowed", "-d3d12", "-nosplash", "-nosound",
    RENDER_OVERRIDE, "-trace=net,NetworkPrediction", "-NetTrace=1",
    "-SCCProvider=None", "-MULTIHOME=127.0.0.1", "-Port=<FRESH_PORT>",
    "-PWGv3Run=<FRESH_RUN_ID>", "-PWGv3Commit=<D10_SOURCE>",
    "-PWGv3Build=<D10_BUILD>",
)
# The export opt-in argument name and ABI are intentionally NOT invented here.
# D10 must supply the actual admitted hook contract and qualified private paths.

REQUIRED_EVIDENCE = (
    "qualified_candidate_and_loaded_module", "effective_both_role_config",
    "actual_both_role_viewport_projection", "actual_tx1_snapshot_export",
    "actual_tx1_cutover_export", "actual_tx1_peer_receipt",
    "actual_tx2_delta_export", "actual_tx2_cutover_export",
    "actual_tx2_authority_activation_receipt", "independent_canonical_decode_reencode",
    "actual_tx2_matching_peer_install_np_presentation",
    "actual_tx2_support_loss_fall_unaffected_peer", "measurement_coverage",
    "normal_cleanup_restore",
)


def positive_int(x):
    return type(x) is int and x > 0


def role_args(role, width=WIDTH, height=HEIGHT):
    """Symbolic argv only. No shell command, no Popen and no substitution."""
    if role not in ("host", "client"):
        raise ValueError("role")
    if not positive_int(width) or not positive_int(height):
        raise ValueError("resolution")
    root = "<PRIVATE_" + role.upper() + "_ROOT>"
    endpoint = ("/AST_PWGv3/Maps/L_PWGv3_Sandbox?listen" if role == "host"
                else "127.0.0.1:<FRESH_PORT>")
    args = ["<QUALIFIED_UE_EXE>", "<QUALIFIED_PROJECT>", endpoint]
    args.extend(COMMON_FLAGS)
    args.extend([
        "-ResX=" + str(width), "-ResY=" + str(height),
        "-UserDir=" + root, "-PWGv3ExpectedSavedDir=" + root + "/Saved",
        "-PWGv3Role=" + role, "-PWGv3Evidence=" + root + "/bridge",
        "-PWGv3Nonce=<FRESH_" + role.upper() + "_NONCE>",
        "-tracefile=" + root + "/NPNet.utrace", "-abslog=" + root + "/UE.log",
        "-WinX=<QUALIFIED_" + role.upper() + "_WINDOW_X>",
        "-WinY=<QUALIFIED_" + role.upper() + "_WINDOW_Y>",
    ])
    if role == "host":
        args.append("-PWGv3D2Pilot")
    return args


def landmarks():
    """Only coordinates derived from pinned viewport layout, not field values.

    Group order left control/right control/left seam/right seam/air.
    No root, content hash, pixels, material observation or C++ reimplementation.
    """
    z = BOTTOM + THICKNESS // 2
    air_z = BOTTOM + THICKNESS + (127 - BOTTOM - THICKNESS) // 2

    def p(right, x, row):
        return ((x - (0 if right else 128)) * 10 + 5, row * 10 + 5)

    groups = [[] for _ in range(5)]
    for i in range(1, 4):
        li = (128 - HALF) * i // 4
        ri = HALF + (128 - HALF) * i // 4
        a = 128 - HALF + HALF * i // 4
        c = HALF * i // 4
        groups[0].append(p(False, li, z))
        groups[1].append(p(True, ri, z))
        groups[2].append(p(False, a, z))
        groups[3].append(p(True, c, z))
        groups[4].append(p(i == 3, ri if i == 3 else li, air_z))
    return [point for group in groups for point in group]


def nominal_projection(width, height):
    """Nominal full-width orthographic mapping (not UE projection or pixels).

    Positive screen values rounded half up; exact fractions prevent rounding drift.
    Apply pinned Plan valid() edge and pair guards to all 15 predicted points.
    """
    if not positive_int(width) or not positive_int(height):
        raise ValueError("resolution")
    scale = Fraction(width, ORTHO_CM)
    world = landmarks()
    min_squared = min((a[0]-b[0])**2 + (a[1]-b[1])**2
                      for a, b in itertools.combinations(world, 2))

    def rounded(x):
        return (x + Fraction(1, 2)).__floor__()

    unrounded = [(Fraction(width, 2) + x * scale,
                  Fraction(height, 2) - (z - CAMERA_Z) * scale)
                 for x, z in world]
    pixels = [(rounded(x), rounded(y)) for x, y in unrounded]
    errors = []
    if width < 64 or height < 64 or width * height > MAX_PIXELS:
        errors.append("native_dimension_cap")
    if any(not (0 <= x < width and 0 <= y < height) for x, y in unrounded):
        errors.append("nominal_offscreen")
    if any(not (2 <= x < width-2 and 2 <= y < height-2) for x, y in pixels):
        errors.append("native_edge_guard")
    if any(abs(a[0]-b[0]) <= 4 and abs(a[1]-b[1]) <= 4
           for a, b in itertools.combinations(pixels, 2)):
        errors.append("native_pair_guard")
    min_pixel_chebyshev = min(max(abs(a[0]-b[0]), abs(a[1]-b[1]))
                             for a, b in itertools.combinations(pixels, 2))
    if min_squared != MIN_SEPARATION_CM ** 2:
        errors.append("world_landmark_separation")
    # Independent lower bound over arbitrary common subpixel translation.
    # A horizontal 10cm separation >=5px cannot round to <=4px.
    if MIN_SEPARATION_CM * scale < 5:
        errors.append("nominal_separation_margin")
    return {
        "scope": "NOMINAL_ONLY",
        "width": width, "height": height,
        "ortho_width_cm": ORTHO_CM,
        "landmarks_world_xz_cm": world,
        "nominal_rounded_pixels": pixels,
        "min_world_separation_cm": MIN_SEPARATION_CM,
        "nominal_10cm_pixels": float(MIN_SEPARATION_CM * scale),
        "nominal_min_rounded_chebyshev_px": min_pixel_chebyshev,
        "native_plan_guard_analytical": not errors,
        "errors": errors,
        "actual_projection": "NOT_RUN",
    }


def effective_config():
    return {
        "profile": "Legacy", "np_protocol": 3, "backend": "D32",
        "world": WORLD, "effective_seed": SEED,
        "field_epoch": EPOCH, "domain_epoch": EPOCH,
        "bottom": BOTTOM, "thickness": THICKNESS, "half": HALF,
        "side": 128, "cell_cm": 10, "floor_top_cm": 30,
        "fixed_np_hz": 60, "ortho_width_cm": ORTHO_CM,
        "min_landmark_separation_cm": MIN_SEPARATION_CM,
    }


def make_spec(width=WIDTH, height=HEIGHT):
    return {
        "mode": "DRY_RUN_ONLY",
        "viewport": {"width": width, "height": height},
        "roles": {role: {"argv_template": role_args(role, width, height),
                         "expected_effective": effective_config()}
                  for role in ("host", "client")},
        "future_export_opt_in": "UNSPECIFIED_BY_D10",
        "expected_transition": {"base_tx": 1, "next_tx": 2, "cuts": 1,
                                "removed_per_owner": [6, 6]},
    }


def validate_spec(spec):
    """Strictly validate the inert template, not any supplied runnable argv."""
    errors = []
    if not isinstance(spec, dict):
        return {"status": "DRY_RUN_REJECTED", "errors": ["spec_type"]}
    viewport = spec.get("viewport")
    if not isinstance(viewport, dict):
        return {"status": "DRY_RUN_REJECTED", "errors": ["viewport"]}
    w, h = viewport.get("width"), viewport.get("height")
    if not positive_int(w) or not positive_int(h):
        return {"status": "DRY_RUN_REJECTED", "errors": ["resolution"]}
    if w < MIN_WIDTH:
        errors.append("minimum_requested_viewport_width")
    projection = nominal_projection(w, h)
    errors.extend(projection["errors"])
    expected = make_spec(w, h)
    # Exact schema and lists prevent duplicate/conflicting args or new flags.
    # Role-only tokens cannot migrate across roles; no executable values accepted.
    roles = spec.get("roles")
    if not isinstance(roles, dict) or set(roles) != {"host", "client"}:
        errors.append("role_set")
    else:
        for role in ("host", "client"):
            row = roles[role]
            if not isinstance(row, dict):
                errors.append(role + "_role_type")
                continue
            args = row.get("argv_template")
            if not isinstance(args, list) or any(type(a) is not str for a in args):
                errors.append(role + "_argv_type")
            else:
                if any("attached" in a.casefold() for a in args):
                    errors.append(role + "_attached_forbidden")
                if args != expected["roles"][role]["argv_template"]:
                    errors.append(role + "_argv_mismatch")
            if row.get("expected_effective") != effective_config():
                errors.append(role + "_effective_config_mismatch")
            if set(row) != {"argv_template", "expected_effective"}:
                errors.append(role + "_schema")
    if set(spec) != set(expected) or any(
        spec.get(k) != expected[k] for k in expected if k != "roles"
    ):
        errors.append("spec_contract")
    return {
        "status": "DRY_RUN_REJECTED" if errors else "DRY_RUN_VALIDATED_SCOPED",
        "errors": errors, "projection": projection,
        "actual_viewport_required_min_width": MIN_WIDTH,
        "actual_viewport": "NOT_RUN",
    }


def readiness(observations=None):
    """Reference completeness only: cannot grant admission or native PASS.

    Missing references are UNKNOWN; any complete reference set still requires
    independent source authentication and actual reviewer/D10 admission.
    No hashes, digest values or invented actual observations are embedded.
    """
    if observations is None:
        observations = {}
    if not isinstance(observations, dict):
        raise ValueError("observations")
    missing = [k for k in REQUIRED_EVIDENCE
               if not isinstance(observations.get(k), str) or not observations[k].strip()]
    tx2_keys = [k for k in REQUIRED_EVIDENCE if "tx2" in k]
    return {
        "runtime_readiness": "NOT_READY_FOR_RUNTIME",
        "native_pass": False,
        "evidence_status": "UNKNOWN" if missing else "INDEPENDENT_REVIEW_REQUIRED",
        "missing": missing,
        "tx2_references_complete": all(k not in missing for k in tx2_keys),
        "source_authentication": "NOT_PERFORMED",
        "export_hook": "D10_REQUIRED",
    }


def dry_run(width=WIDTH, height=HEIGHT):
    spec = make_spec(width, height)
    return {"spec": spec, "validation": validate_spec(spec),
            "readiness": readiness()}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--width", type=int, default=WIDTH)
    parser.add_argument("--height", type=int, default=HEIGHT)
    args = parser.parse_args()
    out = dry_run(args.width, args.height)
    print(json.dumps(out, indent=2))
    raise SystemExit(0 if out["validation"]["status"] == "DRY_RUN_VALIDATED_SCOPED" else 2)
