"""Source-conditioned same-step integration residuals, not an inverse fit.

UE 5.8.1 CL56057345 PBDRigidsEvolutionGBF.cpp:897-969:
save V/W, ForceRules, acceleration*dt, impulse velocity then reset,
max(0,1-bodyDrag*dt) or native override, gyro, per-body/global clamps.
The observer does NOT measure the ForceRules intermediate, override,
global speed cap, or per-body solver execution stamp. We intentionally
test a counterfactual, never infer isolation or calibrate from a match.
"""
import math
from completed_step import validate_native_packet, strict_load, finite, ROLES

def sub(a,b):
    v=[x-y for x,y in zip(a,b)]
    if not all(finite(x) for x in v):raise ArithmeticError("nonfinite residual")
    return v

def norm(v):
    a=math.hypot(*v)
    if not finite(a):raise ArithmeticError("nonfinite residual norm")
    return a

def conditional_step(saved,acceleration,impulse,dt,drag,speed_sq):
    """What the installed source predicts IF observed inputs were consumed
    unchanged, there were no overrides/gyro/global caps and the body ran.
    Per-body cap is included. No units conversion or force estimation.
    """
    if drag<0 or speed_sq<0:raise ValueError("unsupported drag or cap")
    decrement=drag*dt
    if not finite(decrement):raise ArithmeticError("drag product")
    factor=max(0.,1.-decrement)
    v=[(u+a*dt+j)*factor for u,a,j in zip(saved,acceleration,impulse)]
    if not all(finite(x) for x in v):raise ArithmeticError("integration arithmetic")
    speed=norm(v);cap=math.sqrt(speed_sq)
    clamped=speed>cap
    if clamped:v=[x*(cap/speed) for x in v]
    if not all(finite(x) for x in v):raise ArithmeticError("cap arithmetic")
    return {"factor":factor,"bodyCapApplied":clamped,"predicted":v}

def axis(pre,post,final,dt,kind):
    if kind=="linear":
        v,sv,acc,imp,d,cap="v_cm_s","saved_pre_v_cm_s","acceleration_cm_s2","linear_impulse_velocity_cm_s","linear_drag","max_linear_speed_sq"
        final_key="linearCmS"
    else:
        v,sv,acc,imp,d,cap="w_rad_s","saved_pre_w_rad_s","angular_acceleration_rad_s2","angular_impulse_velocity_rad_s","angular_drag","max_angular_speed_sq"
        final_key="angularRadS"
    observed=post[v];completed=final[final_key]
    result={"status":"UNAVAILABLE","sourceConditioned":True,
            "consumedInputsProven":False,"effectiveOverrideProven":False,
            "globalCapProven":False,"bodyIntegrationProven":False,
            "forceFreeProven":False,"calibratedDamping":None}
    try:
        # Keep the solve/publication delta separate from integration. It
        # includes constraints, contact, projection and other later effects.
        result["postIntegrateToCompletedDelta"]=sub(completed,observed)
        result["postIntegrateToCompletedNorm"]=norm(result["postIntegrateToCompletedDelta"])
        result["savedPreMatchesEarlierSample"]=pre[v]==post[sv]
        result["accelerationChanged"]=pre[acc]!=post[acc]
        result["postImpulseVelocityZero"]=all(x==0 for x in post[imp])
        if not result["savedPreMatchesEarlierSample"]:
            result["status"]="SAVED_PRE_MISMATCH";return result
        if pre[d]!=post[d] or pre[cap]!=post[cap] or pre["gravity_enabled"]!=post["gravity_enabled"] or pre["gyro_enabled"]!=post["gyro_enabled"]:
            result["status"]="PROPERTY_DRIFT";return result
        if kind=="angular" and post["gyro_enabled"]:
            result["status"]="GYRO_UNMODELED";return result
        if not result["postImpulseVelocityZero"]:
            result["status"]="POST_IMPULSE_NONZERO";return result
        # ForceRules can change acceleration/impulses between these endpoints.
        # These choices are assumptions, not attestations of consumed values.
        model=conditional_step(post[sv],post[acc],pre[imp],dt,post[d],post[cap])
        result.update(model)
        result["integrationResidual"]=sub(observed,model["predicted"])
        result["integrationResidualNorm"]=norm(result["integrationResidual"])
        result["status"]="CONDITIONAL_RESIDUAL_ONLY"
        return result
    except (ArithmeticError,ValueError,OverflowError):
        # Keep raw packet unchanged. Never encode NaN/Inf or fabricated zero.
        return {"status":"UNREPRESENTABLE_CONDITIONAL_ARITHMETIC","sourceConditioned":True,
                "consumedInputsProven":False,"forceFreeProven":False,"calibratedDamping":None}

def review(raw,expected,target,sha256):
    checked=validate_native_packet(raw,expected,target,sha256,require_force_contact=True,expected_anchor_token="b4")
    p=strict_load(raw)
    out=[]
    for sample,w in zip(checked["samples"],p["force_contact_witness"]):
        rows={}
        for i,role in enumerate(ROLES):
            pre=w["pre_integrate"][i];post=w["post_integrate"][i]
            if not pre["valid"] or not post["valid"]:
                rows[role]={"status":"INPUT_UNAVAILABLE","forceFreeProven":False};continue
            final=sample["bodyVelocities"][role]
            rows[role]={kind:axis(pre,post,final,sample["executedDtS"],kind) for kind in ("linear","angular")}
        out.append({"sequence":sample["sequence"],"frame":sample["startFrame"],"dtS":sample["executedDtS"],"bodies":rows})
    return {"status":"SOURCE_CONDITIONED_RESIDUALS_ONLY","samples":out,"rawSha256":sha256,
            "assumptions":["post-integrate acceleration equals consumed acceleration",
                           "pre-integrate impulse velocity equals consumed impulse velocity",
                           "body integrated exactly once; observed properties were used",
                           "no global drag override, no global speed cap; angular gyro disabled"],
            "nativeAttestationVerified":False,"forceWriterClosureProven":False,"contactAbsenceProven":False,
            "forceFreeProven":False,"calibratedDamping":None,"admission":False}
