"""DEC-014 offline review oracle; NOT an Unreal harness or a grant.
All fields must be populated from actual typed live readback and pinned source
review, not from component names or defaults. Synthetic tests only exercise
the decision boundary. Tester owns the UE adapter and final evidence.
"""
from collections import Counter
import math

DEBUG_ACTOR = "/Script/GameplayDebugger.GameplayDebuggerCategoryReplicator"
DEBUG_COMPONENT = "/Script/GameplayDebugger.GameplayDebuggerRenderingComponent"
SMART_ACTOR = "/Script/SmartObjectsModule.SmartObjectSubsystemRenderingActor"
SMART_COMPONENT = "/Script/SmartObjectsModule.SmartObjectSubsystemRenderingComponent"
RENDER_PAIRS = {DEBUG_ACTOR: DEBUG_COMPONENT, SMART_ACTOR: SMART_COMPONENT}
# Source is the installed exact build, not a prefix-based trust decision.
SOURCE_PINS = {
    "GameplayDebuggerRenderingComponent.h": "0871c230efd46957b2ae484d45d41d7323699e49d21e39e4edf50048bbfb0317",
    "GameplayDebuggerRenderingComponent.cpp": "de330ac5b60b943886f841023e683afe8c02bb699380fa8511884eb4d5f150a2",
    "DebugDrawComponent.h": "445c3e22555034e71402b01184c868cc0d657c06f159d5fec76b46cb89c3a41a",
    "DebugDrawComponent.cpp": "3d7064be75b6a4b41b7ef0e9bee50d33f51c0afdf646f457918f13a9b2c56395",
    "GameplayDebuggerCategoryReplicator.h": "de6216b3283f12d6f57189b56abc1a79addc45331d934794ee3124a38e9da6ff",
    "GameplayDebuggerCategoryReplicator.cpp": "4bb631bafa38b409985b3925b5659a5ca1960b18fe0861aa72e3ac8e52c6a386",
    "SmartObjectSubsystemRenderingActor.h": "6a799ee17b91f7e9e5a8484a2e098372642c47e61b06757ea3704944bcbc3760",
    "SmartObjectSubsystemRenderingActor.cpp": "3b9a9e8fdec69f6b80dd65dbd48615f57adcd38aaa38f01595f2b4c7072e1f10",
    "SmartObjectDebugRenderingComponent.h": "423efdf88c0754bb56b4e8280058c7931749117948662758307c77290e33db9d",
    "SmartObjectDebugRenderingComponent.cpp": "15c9306bd8be98f4d36098b9388baf41b9e01ffb7a5e51eccb59ecc56da6b9f5",
    "PrimitiveComponent.h": "814841dbc22d80d3ef9d73d87dcbbf8b1e4905bb0fd5b6a34a8c4d64509b939e",
    "PrimitiveComponent.cpp": "5ce231cfef144d2263883a495290108fa7fee0162ed4ed99912c4e34377b39ee",
    "PrimitiveComponentPhysics.cpp": "d78f691187b05f5856e82bbb4e1825b867aff3aa436766970d040a6f5268a912",
    "SceneComponent.h": "a9e1cecc43547fe2dc10bae4cfdcb49d3951e89717c16c8c3e1bd0831030b1d5",
    "BodyInstance.h": "14f98a03b9a70c5bd117d1b76ec190006d7ae5282f9748724830fe2dcb4eeb8d",
    "BodyInstance.cpp": "576add474807e3b9fbe63a735c217f82d4b57de9947f25673bb4b3deb8b2c07a",
    "EngineTypes.h": "0c18d1facb72983298762c752d90fdb761d35084583c8b50e5427b6cd66d9538",
    "PhysUtils.cpp": "93be8935260ad04c0fa59332d6be6af510f5a19f4eb49af64d7905f889388ca1",
    "PhysicsFiltering.cpp": "fabf6b871a36af1fa7d4857f00ba77da94805b027111d31ce42cbc4b352f6b18",
}
def finite(v):
    return type(v) in (float, int) and math.isfinite(v)

def zero3(v):
    return type(v) in (list, tuple) and len(v) == 3 and all(finite(x) and x == 0 for x in v)

def empty(v):
    return type(v) in (list, tuple) and not v

def pinned(pins):
    return type(pins) is dict and all(pins.get(k) == v for k, v in SOURCE_PINS.items())

def render_only(actor, part, pins):
    """Render AABB may be excluded ONLY for these exact proven identities.
    None is accepted for body setup only if getter successfully returned null.
    UNEXPOSED is permitted only with exact source proof and live corroboration;
    an exposed getter error, actual valid body or unknown attachment denies.
    The physics-state-created flag is not equivalent to valid body.
    """
    if not pinned(pins):
        return False
    expected = RENDER_PAIRS.get(actor.get("class"))
    if expected is None or part.get("class") != expected:
        return False
    if not actor.get("path") or not part.get("path") or part.get("owner") != actor["path"]:
        return False
    if actor.get("component_classes") != [expected]:
        return False
    if actor.get("tick") is not False:
        return False
    if actor["class"] == DEBUG_ACTOR and actor.get("debug_enabled") is not False:
        return False
    if part.get("sim") is not False or part.get("mass") != 0 or not finite(part.get("mass")):
        return False
    if not zero3(part.get("inertia")):
        return False
    if not empty(part.get("overlap_actors")) or not empty(part.get("overlap_components")):
        return False
    if part.get("attach_parent_checked") is not True or part.get("attach_parent") is not None:
        return False
    if part.get("num_children") != 0 or type(part.get("num_children")) is not int:
        return False
    if part.get("body_setup_status") not in ("NULL_READBACK", "UNEXPOSED_SOURCE_NULL"):
        return False
    if part.get("valid_body_status") not in ("FALSE_READBACK", "UNEXPOSED_SOURCE_NULL"):
        return False
    # source chain proves GetBodySetup returns null and no override, actual
    # owner/component/attachment/empty physics readback corroborate it.
    return True

def physical_clearance(actor, part, pins, *, clearance_cm, geometry_bound_verified):
    """Never infer contact absence solely from NoCollision, empty overlap,
    a render AABB, or a component's name. Verified render-only is one narrow
    exception; otherwise require conservative effective physical geometry.
    Caller must independently review writer paths and whole-world inventory.
    """
    if render_only(actor, part, pins):
        return "RENDER_ONLY_VERIFIED"
    if geometry_bound_verified is True and finite(clearance_cm) and clearance_cm > 1500:
        return "PHYSICAL_OUTSIDE_SWEEP"
    return "BLOCKED_UNKNOWN_OR_NEAR"

def full64(values):
    """64 actual container entries; no default fill, no truncation."""
    return type(values) is dict and set(values) == set(range(64)) and all(
        type(k) is int and v == "IGNORE" for k,v in values.items()
    )

def pair_scope(targets, others, *, source_pins, actual_scope_complete,
               effective_owner_proof, writer_proof, no_overlap, no_force):
    """Allow BOUND_ONLY sampling on source-backed filter construction + actual
    counterpart channel readback when complete64 reflection is not exposed.
    Inputs 'others' contain every potentially reachable original shape owner
    (including measured roots, Anchor and all relevant owned child primitives).
    Channel tokens are actual canonical enum identities from live getter, not
    guesses from a hidden channel name. Both targets must read actual response
    to every counterpart (incl each other). Unknown owner/object channel or
    observed non-Ignore anywhere -> deny. 'effective_owner_proof' is NOT a
    guessed flag: see pinned contract. No production admission.
    """
    if not pinned(source_pins) or any(x is not True for x in (
            actual_scope_complete,effective_owner_proof,writer_proof,no_overlap,no_force)):
        return "BLOCKED"
    if type(targets) is not list or len(targets) != 2 or type(others) is not list:
        return "BLOCKED"
    if any(type(x) is not dict for x in targets+others):
        return "BLOCKED"
    ids = [x.get("id") for x in targets+others]
    if any(type(i) is not str or not i for i in ids) or len(set(ids)) != len(ids):
        return "BLOCKED"
    channels = [x.get("channel") for x in targets+others]
    if any(type(k) is not str or not k for k in channels):
        return "BLOCKED"
    for t in targets:
        if t.get("all_channel_setter_executed") is not True or t.get("named_all_ignore") is not True:
            return "BLOCKED"
        if t.get("sim") is not True or t.get("invariants") is not True:
            return "BLOCKED"
        # Full reflection may be unavailable, but any actual non-Ignore
        # value is a blocker, even for an otherwise unreachable channel.
        actual = t.get("container_readback")
        if type(actual) is not dict or any(type(k) is not int or not 0 <= k < 64 or v != "IGNORE" for k,v in actual.items()):
            return "BLOCKED"
        responses = t.get("actual_counterpart_responses")
        required = {other["channel"] for other in targets+others if other["id"] != t["id"]}
        if type(responses) is not dict or not required.issubset(responses) or any(v != "IGNORE" for v in responses.values()):
            return "BLOCKED"
    return "COMPLETE64_COMPONENT_READBACK" if all(full64(t["container_readback"]) for t in targets) else "PAIR_SCOPE_SOURCE_BACKED"

def clock_disposition(isolated, actual_solver_time, valid_nonzero_fit, valid_nonzero_holdout):
    if isolated not in ("COMPLETE64_COMPONENT_READBACK","PAIR_SCOPE_SOURCE_BACKED"):
        return "BLOCKED_ISOLATION"
    if actual_solver_time is not True or type(valid_nonzero_fit) is not int or type(valid_nonzero_holdout) is not int or min(valid_nonzero_fit, valid_nonzero_holdout) < 8:
        return "BOUND_ONLY"
    # Eligibility to evaluate fit, not a calibrated coefficient or PASS.
    return "FIT_EVALUATION_ELIGIBLE"
