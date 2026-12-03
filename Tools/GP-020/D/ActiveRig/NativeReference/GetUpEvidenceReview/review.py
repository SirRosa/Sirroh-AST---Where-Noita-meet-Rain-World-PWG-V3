"""DEC035-R. Data-only completed-step evidence ledger, not a controller.
No UE, build, replay, actuation, causal inference or runtime admission.
A structured receipt is not authentication of the underlying observation.
"""
import argparse
import json
import math
import re
from pathlib import Path

UNKNOWN="UNKNOWN"
LIMITS={"globalTorqueNm":95,"globalWorkJ":1.25,"individualTorqueNm":100,"individualWorkJ":2}
IDENTITY=("domain","sourceCommit","run","world","actor","role","baseline")
PHASES={"clock":"COMPLETED","supportBefore":"PRE","command":"PRE","actuation":"PRE_APPLY_READBACK",
        "supportAfter":"POST","response":"POST"}
DOMAINS={"SYNTHETIC","PORTABLE_BOX2D","NATIVE_UE"}
STEP_FIELDS=("completedStep","supportBefore","supportAfter","command","actuation","actuatorSaturation","planBudget","response","targetAngleClamp")
AGGREGATES=("drive","native_kinetic_max_J","kinetic_bound_error_J","omega_error","support_models",
 "saturated_targets","max_requested_Nm","ticks","active","loaded","held","rise_cm","final_rise_cm",
 "com_rise_cm","work_max_J","torque_max_Nm","reaction_max","closure_max_cm","slip_max_cm","ready")

def num(x):return type(x) in (int,float) and math.isfinite(x)
def flag(x):return type(x) is bool
def token(x):return type(x) is str and bool(x.strip()) and len(x)<=256
def sha(x,n):return type(x) is str and re.fullmatch("[0-9a-f]{"+str(n)+"}",x) is not None
def digest(x):return sha(x,64)
def identity_ok(e):
    return (type(e) is dict and set(e)==set(IDENTITY)|{"preTick","postTick","limits","bodyIds","jointIds"}
        and type(e["domain"]) is str and e["domain"] in DOMAINS and sha(e["sourceCommit"],40) and all(token(e[k]) for k in ("run","world","actor","baseline"))
        and e["role"]=="AUTHORITY" and type(e["preTick"]) is int and e["preTick"]>=0
        and type(e["postTick"]) is int and e["postTick"]==e["preTick"]+1
        and all(type(e[k]) is list and bool(e[k]) and all(token(v) for v in e[k]) and len(set(e[k]))==len(e[k]) for k in ("bodyIds","jointIds"))
        and type(e["limits"]) is dict and set(e["limits"])==set(LIMITS)
        and all(num(e["limits"][k]) and e["limits"][k]==v for k,v in LIMITS.items()))

def payload(section,name,e):
    if type(section) is not dict:return None,"missing receipt"
    if section.get("identity")!={k:e[k] for k in IDENTITY}:return None,"source/run/world/actor/role/baseline mismatch"
    if type(section.get("preTick")) is not int or type(section.get("postTick")) is not int or (section["preTick"],section["postTick"])!=(e["preTick"],e["postTick"]):
        return None,"wrong completed-step interval"
    if section.get("phase")!=PHASES[name]:return None,"wrong phase"
    if section.get("origin")!=e["domain"]:return None,"modeled, foreign-domain or unspecified origin"
    if not digest(section.get("evidenceSha256")):return None,"missing immutable evidence reference"
    if type(section.get("data")) is not dict:return None,"missing data"
    return section["data"],None

def support(d):
    # CP10A predicates are classification references, not new force/limit rules.
    if d is None:return UNKNOWN,"no support observation"
    required=("contactEnumerationComplete","foreignLoad","points","normalImpulseNs","relativeSpeedCmS","comMarginCm")
    if not all(k in d for k in required) or d["contactEnumerationComplete"] is not True or not flag(d["foreignLoad"]):
        return UNKNOWN,"incomplete contact enumeration/ownership"
    n,j,v,m=(d[k] for k in required[2:])
    if type(n) is not int or n<0 or not num(j) or j<0:return UNKNOWN,"invalid contact count or impulse"
    if d["foreignLoad"]:return "FOREIGN_LOAD",None
    if n==0:
        if j!=0:return UNKNOWN,"contradictory empty contact with nonzero impulse"
        return "SUPPORT_ABSENT",None
    if not num(v) or v<0 or not num(m):return UNKNOWN,"missing same-phase relative contact speed/COM margin"
    if v>20:return "SUPPORT_SLIPPING",None
    if n<2 or j<=.01:return "SUPPORT_INSUFFICIENT_LOAD",None
    if m<0:return "COM_OUTSIDE_SUPPORT",None
    return "LOADED_SUPPORT",None

def command(d,e):
    if d is None or not token(d.get("commandId")) or not flag(d.get("nonzeroRequested")) or not flag(d.get("targetClamped")):
        return UNKNOWN,"missing command identity/nonzero demand/target clamp"
    q=d.get("requestedTorqueNmByJoint")
    if type(q) is not dict or set(q)!=set(e["jointIds"]) or not all(num(v) for v in q.values()):
        return UNKNOWN,"missing exact signed per-joint command witness"
    if d["nonzeroRequested"]!=any(v!=0 for v in q.values()):return UNKNOWN,"contradictory nonzero command"
    return ("NONZERO_REQUEST" if d["nonzeroRequested"] else "NO_NONZERO_REQUEST"),None

def actuation(d,c,e):
    if d is None or c is None or not token(c.get("commandId")) or d.get("commandId")!=c["commandId"]:
        return UNKNOWN,"missing or mismatched command/actuation identity"
    # The receipt must contain actual immediate pre-solver resultants,
    # not just the planned impulses or an applied=true assertion.
    if d.get("readbackComplete") is not True or d.get("noInterveningSolverOrWriter") is not True or not flag(d.get("nonzeroApplied")):
        return UNKNOWN,"missing isolated actual applied resultant/readback"
    rows=d.get("bodyReadbacks")
    if type(rows) is not dict or set(rows)!=set(e["bodyIds"]):return UNKNOWN,"missing exact body readback roster"
    observed=[];intended=[]
    for row in rows.values():
        names=("plannedImpulseJs","observedImpulseJs","resolutionJs")
        if type(row) is not dict or not all(num(row.get(k)) for k in names) or row["resolutionJs"]<=0:
            return UNKNOWN,"missing signed actual/plan impulse or measurement resolution"
        planned,actual,resolution=(row[k] for k in names)
        if abs(planned)>resolution:intended.append(True)
        elif planned==0:intended.append(False)
        else:return UNKNOWN,"planned resultant below measurement resolution"
        if abs(actual)>resolution:observed.append(True)
        elif actual==0:observed.append(False)
        else:return UNKNOWN,"actual impulse inside nonzero measurement resolution"
        # A nonzero observed resultant inconsistent with the plan is not
        # evidence that this command was applied as planned.
        if observed[-1] and abs(actual-planned)>resolution:return UNKNOWN,"applied resultant inconsistent with command plan"
    if d["nonzeroApplied"]!=any(observed):return UNKNOWN,"contradictory applied assertion"
    if not any(intended):return "ZERO_RESULTANT_PLANNED",None
    if not any(observed):return "ZERO_APPLIED",None
    if any(p and not a for p,a in zip(intended,observed)):return "PARTIAL_APPLIED",None
    return "NONZERO_APPLIED",None

def saturation(d):
    # Target-angle clamp is distinct. A limit hit is only an explicit
    # reduction with a matching ORIGINAL envelope, not a max==cap inference.
    if d is None or not isinstance(d.get("limiter"),dict):return UNKNOWN,"no explicit limiter observation"
    l=d["limiter"]
    if l.get("kind")=="NONE" and l.get("reduced") is False:return "NOT_REDUCED_REPORTED",None
    key=l.get("kind")
    if type(key) is not str or key not in LIMITS or l.get("reduced") is not True:return UNKNOWN,"unknown or contradictory limiter"
    v,a=l.get("requested"),l.get("allowed")
    if not num(v) or not num(a) or not 0<=a<=LIMITS[key] or v<=a:
        return UNKNOWN,"missing requested/allowed reduction under original cap"
    return "EXPLICIT_LIMIT_REDUCTION",None

def budget(d):
    if d is None or not isinstance(d.get("planBudget"),dict):return UNKNOWN,"missing modeled plan budget"
    b=d["planBudget"]
    if b.get("origin")!="MODEL":return UNKNOWN,"plan bound not labeled MODEL"
    for k,lim in LIMITS.items():
        v=b.get(k)
        if not num(v) or not 0<=v<=lim:return UNKNOWN,"missing/outside original modeled envelope: "+k
    return "WITHIN_ORIGINAL_MODELED_ENVELOPE",None

def response(d):
    names=("rootBeforeCm","rootAfterCm","comBeforeCm","comAfterCm","rootAngleAfterRad")
    if d is None or not all(num(d.get(k)) for k in names):return UNKNOWN,"missing paired root/COM/angle observation"
    rb,ra,cb,ca,angle=(d[k] for k in names)
    if ra<=rb and ca<=cb:return "NO_STEP_RISE",None
    if ra>rb and ca>cb and ra>3 and ca>1 and abs(angle)<.15:return "RISE_CRITERIA_THIS_STEP",None
    return "PARTIAL_OR_BELOW_RISE_CRITERIA",None

def classify(expected,receipts):
    out={"classification":UNKNOWN,"domain":expected.get("domain",UNKNOWN) if isinstance(expected,dict) else UNKNOWN,
         "fields":{k:UNKNOWN for k in STEP_FIELDS},"findings":[],"missing":[],"causalConclusion":UNKNOWN,
         "fullGetUpAccepted":False,"nativeUEAcceptance":False,"solverAdmission":False}
    if not identity_ok(expected):
        out["missing"]=["independent expected authority/interval/source/original limits"];return out
    if type(receipts) is not dict:
        out["missing"]=["receipt object"];return out
    data={}
    for name in PHASES:
        d,why=payload(receipts.get(name),name,expected)
        data[name]=d
        if why:out["missing"].append(name+": "+why)
    def mark(name,pair):
        state,why=pair;out["fields"][name]=state
        if why:out["missing"].append(name+": "+why)
        return state
    clk=data["clock"]
    completed=clk is not None and type(clk.get("confirmedTick")) is int and clk["confirmedTick"]==expected["postTick"] and clk.get("completed") is True
    mark("completedStep",("CONFIRMED",None) if completed else (UNKNOWN,"no completed clock witness"))
    pre=mark("supportBefore",support(data["supportBefore"]))
    post=mark("supportAfter",support(data["supportAfter"]))
    cmd=mark("command",command(data["command"],expected))
    act=mark("actuation",actuation(data["actuation"],data["command"],expected))
    sat=mark("actuatorSaturation",saturation(data["actuation"]))
    b=mark("planBudget",budget(data["actuation"]))
    rise=mark("response",response(data["response"]))
    c=data["command"]
    out["fields"]["targetAngleClamp"]=("OBSERVED_CLAMP" if c["targetClamped"] else "NO_CLAMP_REPORTED") if cmd!=UNKNOWN else UNKNOWN
    # Facts may be useful individually; do not combine phases when any
    # required witness is unavailable or not in the same completed step.
    if out["missing"]:return out
    findings=out["findings"]
    for phase,state in (("PRE",pre),("POST",post)):
        if state!="LOADED_SUPPORT":findings.append(phase+"_"+state)
    if cmd=="NONZERO_REQUEST":
        if act=="ZERO_APPLIED":findings.append("COMMAND_NOT_APPLIED")
        elif act=="PARTIAL_APPLIED":findings.append("COMMAND_PARTIALLY_APPLIED")
        elif act=="ZERO_RESULTANT_PLANNED":findings.append("NONZERO_REQUEST_ZERO_RESULTANT_PLAN")
    if cmd=="NO_NONZERO_REQUEST" and act in ("NONZERO_APPLIED","PARTIAL_APPLIED","ZERO_APPLIED"):
        out["missing"].append("nonzero actuation without matching nonzero command");out["findings"]=[];return out
    if sat=="EXPLICIT_LIMIT_REDUCTION":findings.append("ACTUATOR_SATURATION_OBSERVED_NOT_CAUSAL")
    if cmd=="NONZERO_REQUEST" and act=="NONZERO_APPLIED" and pre==post=="LOADED_SUPPORT":
        if rise=="NO_STEP_RISE":findings.append("NO_RISE_DESPITE_APPLIED_COMMAND_AND_LOAD")
        elif rise=="RISE_CRITERIA_THIS_STEP" and b=="WITHIN_ORIGINAL_MODELED_ENVELOPE":
            findings.append("RISE_OBSERVED_UNDER_ORIGINAL_MODELED_LIMITS")
    out["classification"]="SCOPED_STEP_OBSERVATIONS" if findings else "NO_CLASSIFIED_FAILURE_OR_RISE"
    return out

def historical(line):
    # Do NOT synthesize step receipts from a run summary.
    parts=line.split()
    if not parts or parts[0]!="COORDINATED_LEG":raise ValueError("exact CP10A summary prefix")
    values={}
    for p in parts[1:]:
        k,sep,v=p.partition("=")
        if not sep or k in values or k not in AGGREGATES:raise ValueError("unexpected/duplicate aggregate")
        try:n=float(v)
        except ValueError:raise ValueError("invalid aggregate") from None
        if not math.isfinite(n):raise ValueError("nonfinite aggregate")
        values[k]=v
    if set(values)!=set(AGGREGATES):raise ValueError("missing aggregate")
    return {"domain":"PORTABLE_BOX2D_AGGREGATE","emitted":values,"classification":UNKNOWN,
            "fields":{k:UNKNOWN for k in STEP_FIELDS},
            "firstMissing":"same completed-step keyed pre-support/contact, command, applied resultant readback and post-step contact/response",
            "causalConclusion":UNKNOWN,"fullGetUpAccepted":False,"nativeUEAcceptance":False,"solverAdmission":False}

def read_json(path):
    def pairs(xs):
        result={}
        for k,v in xs:
            if k in result:raise ValueError("duplicate key")
            result[k]=v
        return result
    def constant(x):raise ValueError("nonfinite JSON")
    return json.loads(Path(path).read_text(encoding="utf-8"),object_pairs_hook=pairs,parse_constant=constant)

def main():
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument("--historical",action="store_true")
    a.add_argument("--expected",type=Path);a.add_argument("--receipts",type=Path)
    opt=a.parse_args()
    if opt.historical:
        if opt.expected or opt.receipts:a.error("choose historical or step receipts")
        p=read_json(Path(__file__).with_name("cp10a.json"))
        result={job["os"]:historical(job["summary"]) for job in p["jobs"]}
    else:
        if not opt.expected or not opt.receipts:a.error("independent expected and receipts required")
        result=classify(read_json(opt.expected),read_json(opt.receipts))
    print(json.dumps(result,indent=2,allow_nan=False))
if __name__=="__main__":main()
