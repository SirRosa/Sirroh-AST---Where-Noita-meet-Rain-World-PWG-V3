"""CP115: fail-closed classification of H03 observations, NOT acceptance.
No execution, input, physics, or launcher changes. The caller must independently
verify the two owned role logs, launch flag/build, epoch/incarnation/capsule,
single posted SPACE and complete capture window (capture_verified=True).
COMMIT and PAIR observations are checked against the trace, not just summaries.
"""
import math
import re

INT=re.compile(r"-?(?:0|[1-9][0-9]*)\Z")
REAL=re.compile(r"-?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?\Z")
IDENT="player generation"
NATIVE=IDENT+" epoch capsule common native"
SCHEMA={
    "KEY":(IDENT+" engine event","","gate"),
    "ACTION":(IDENT+" engine space mapping instance event bp_edge paused","value",""),
    "AUTH":(NATIVE+" target_native resim cmd edge held support accepted duplicate","intent_z jump",""),
    "USED":(NATIVE+" source_native missing witness held applied","jump z vz",""),
    "CLIENT":(NATIVE+" engine resim cmd edge held support","intent_z prior_jump next_jump z vz",""),
}
def _rows(raw,token,ints,reals,strings="",exact=True):
    ints,reals,strings=map(str.split,(ints,reals,strings))
    required=set(ints+reals+strings)
    rows=[]
    for number,line in enumerate(raw.splitlines()):
        if token not in line:continue
        row={}
        for p in line.split(token,1)[1].split():
            k,sep,v=p.partition("=")
            if not sep or not k or not v or k in row:raise ValueError("malformed/duplicate trace field")
            row[k]=v
        if not required<=row.keys() or (exact and set(row)!=required):
            raise ValueError("unexpected/missing trace field")
        for k in ints:
            if not INT.fullmatch(row[k]):raise ValueError("noninteger "+k)
            row[k]=int(row[k])
            if not -(2**63)<=row[k]<2**64:raise ValueError("integer range "+k)
        for k in reals:
            if not REAL.fullmatch(row[k]):raise ValueError("invalid real "+k)
            row[k]=float(row[k])
            if not math.isfinite(row[k]):raise ValueError("nonfinite "+k)
        row["_line"]=number
        rows.append(row)
    return rows

def parse(raw,kind):
    return _rows(raw,"H03J_"+kind+" ",*SCHEMA[kind])

def _unique(rows,key):
    result={}
    for row in rows:
        k=row[key]
        if k in result:raise ValueError("duplicate forward frame")
        result[k]=row
    return result

def _bit(*v):return all(x in (0,1) for x in v)
def _close(a,b):return abs(a-b)<=.001
def _number(v):return type(v) in (int,float) and math.isfinite(v)
def _integer(v):return type(v) is int
def _jump(v):return 0<=v<=700

def paired_commits(host,client,*,player,epoch,first,last):
    """Actual independent role3/role2 forward COMMITs in inclusive range.
    Caller establishes archive/launch/roster identity; COMMIT has no generation
    or capsule field. Never shift CLIENT native frames to make them match.
    """
    def commits(raw,role):
        rows=_rows(raw,"GP020D32_COMMIT ",
                   "player_id role native_frame resim seed_epoch seed_frame",
                   "x y z vx vz",exact=False)
        return _unique((r for r in rows if r["player_id"]==player and
                        r["seed_epoch"]==epoch and r["role"]==role and
                        r["resim"]==0 and first<=r["seed_frame"]<=last),"seed_frame")
    h,c=commits(host,3),commits(client,2)
    if set(h)!=set(range(first,last+1)) or set(c)!=set(h):raise ValueError("incomplete COMMIT pairing")
    offsets={r["native_frame"]-f for rows in (h,c) for f,r in rows.items()}
    if len(offsets)!=1 or min(offsets)<-1 or any(r["native_frame"]<0 for rows in (h,c) for r in rows.values()):
        raise ValueError("inconsistent COMMIT native origin")
    return h,c,offsets.pop()

def _positive_pairs(host,epoch,first,last,capsule):
    rows=_rows(host,"GP020D32_PAIR ","epoch frame a b points","impulse_ns min_sep_cm peak_b_cmps",exact=False)
    hits=[]
    seen=set()
    for r in rows:
        if r["epoch"]!=epoch or not first<=r["frame"]<=last:continue
        if r["points"]<0 or r["a"]<=0 or r["b"]<=0 or r["a"]==r["b"] or r["impulse_ns"]<0:
            raise ValueError("invalid pair")
        if capsule in (r["a"],r["b"]) and ({r["a"],r["b"]}-{capsule})&{11,12} and r["points"]>0 and r["impulse_ns"]>0:
            key=(r["frame"],min(r["a"],r["b"]),max(r["a"],r["b"]))
            if key in seen:raise ValueError("duplicate selected pair")
            seen.add(key);hits.append(r)
    return hits

def _body_motion(host,epoch,first,last,used):
    # Existing route witness: bob X/Z displacement from last pre-takeoff
    # sample (at most 20 frames old). Markers lack explicit resim attestation.
    rows=_unique((r for r in _rows(host,"J3H_HOST_SOLVER ","epoch frame","bob_x bob_z",exact=False)
                  if r["epoch"]==epoch and first-20<=r["frame"]<=last),"frame")
    bases=[f for f in rows if f<=first]
    if not bases or not any(f>=used for f in rows):return None
    b=rows[max(bases)]
    dist=lambda r:math.hypot(r["bob_x"]-b["bob_x"],r["bob_z"]-b["bob_z"])
    return max(dist(r) for f,r in rows.items() if f>first),max(dist(r) for f,r in rows.items() if f>=used)

def assess(host,client,*,player,generation,epoch,capsule,first,last,
           posted,matched_frames,rise_cm,contact_pairs,body_motion_cm,
           capture_verified=False):
    """Diagnostic labels only. first is takeoff common frame, not engine tick.
    Exact role/identity/launch/capture attestation is external to these logs.
    Complete matched COMMIT window (including takeoff baseline) is required
    before attribution. Absent trace markers are never proof of missing input.
    """
    try:
        if type(posted) is not bool or type(capture_verified) is not bool:return "TRACE_INVALID"
        if not posted:return "NO_POST_EVIDENCE"
        if (not all(_integer(v) and v>0 for v in (player,generation,epoch,capsule)) or
            not _integer(contact_pairs) or contact_pairs<0 or
            not _number(rise_cm) or not _number(body_motion_cm) or body_motion_cm<0):
            return "TRACE_INVALID"
        if (not _integer(first) or not _integer(last) or first<=0 or
            not 10<=last-first<=10000 or not isinstance(matched_frames,(list,tuple)) or
            not all(_integer(f) for f in matched_frames) or
            list(matched_frames)!=list(range(first+1,last+1))):
            return "POSE_COVERAGE_INCOMPLETE"
        expected=set(matched_frames)
        def identity(r):return r["player"]==player and r["generation"]==generation
        def native(raw,kind,lo,hi):
            selected=[]
            for r in parse(raw,kind):
                if not identity(r) or r["epoch"]!=epoch or r["capsule"]!=capsule or not lo<=r["common"]<=hi:continue
                if kind!="USED":
                    if not _bit(r["resim"]):raise ValueError("invalid resim")
                    if r["resim"]:continue
                selected.append(r)
            return _unique(selected,"common")
        a=native(host,"AUTH",first,last-1)
        u=native(host,"USED",first+1,last)
        c=native(client,"CLIENT",first+1,last)
        if set(u)!=expected or set(c)!=expected or set(a)!={f-1 for f in expected}:
            return "TRACE_COVERAGE_INCOMPLETE"
        # Independent actual output relation: AUTH(f-1) -> USED(f);
        # CLIENT(f) and USED(f) use the SAME native output frame.
        try:
            hp,cp,offset=paired_commits(host,client,player=player,epoch=epoch,first=first,last=last)
        except ValueError:
            return "POSE_COVERAGE_INCOMPLETE"
        if not _close(max(r["z"]-hp[first]["z"] for f,r in hp.items() if f>first),rise_cm):
            return "POSE_EVIDENCE_INCONSISTENT"
        hits=_positive_pairs(host,epoch,first+1,last,capsule)
        if len(hits)!=contact_pairs:return "CONTACT_EVIDENCE_INCONSISTENT"
        for f in sorted(expected):
            ar,ur,cr=a[f-1],u[f],c[f]
            if (ar["native"]!=f-1+offset or ar["target_native"]!=f+offset or
                ur["native"]!=f+offset or cr["native"]!=ur["native"] or
                not _bit(ar["accepted"],ar["duplicate"],ar["cmd"],cr["cmd"],ur["witness"],ur["missing"],ur["held"],ur["applied"]) or
                (ar["accepted"] and ar["duplicate"]) or cr["engine"]<0 or
                any(r["support"]<0 for r in (ar,cr)) or
                not all(_jump(j) for j in (ar["jump"],ur["jump"],cr["prior_jump"],cr["next_jump"]))):
                return "TRACE_INCONSISTENT"
            if ar["cmd"]!=1 or cr["cmd"]!=1 or ur["witness"]!=1:
                return "COMMAND_OR_WITNESS_INCOMPLETE"
            if not _bit(ar["edge"],ar["held"],cr["edge"],cr["held"]):
                return "TRACE_INVALID"
            if (ar["jump"]>0 and (not ar["support"] or ar["intent_z"]<=50 or not _close(ar["jump"],ar["intent_z"]))) or (
                cr["next_jump"]>0 and (not cr["support"] or cr["intent_z"]<=50 or not _close(cr["next_jump"],cr["intent_z"]))):
                return "TRACE_INCONSISTENT"
            if ur["missing"]:
                if ur["source_native"]!=-1 or ur["jump"]!=0 or ur["applied"] or ur["held"]:
                    return "TRACE_INCONSISTENT"
            elif ur["source_native"]!=ur["native"]:
                return "TRACE_INCONSISTENT"
            if ur["held"]!=int(ur["jump"]>0) or (ur["applied"] and not ur["jump"]>0):
                return "TRACE_INCONSISTENT"
            if ar["accepted"] and not ur["missing"] and not _close(ur["jump"],ar["jump"]):
                return "TRACE_INCONSISTENT"
            if not all(_close(x,y) for x,y in ((ur["z"],hp[f]["z"]),(ur["vz"],hp[f]["vz"]),
                                               (cr["z"],cp[f]["z"]),(cr["vz"],cp[f]["vz"]))):
                return "POSE_EVIDENCE_INCONSISTENT"
            if f>first+1 and (cr["engine"]<c[f-1]["engine"] or not _close(cr["prior_jump"],c[f-1]["next_jump"])):
                return "TRACE_INCONSISTENT"
        if not capture_verified:return "CAPTURE_SCOPE_UNCONFIRMED"
        low=min(r["engine"] for r in c.values())
        high=max(r["engine"] for r in c.values())
        keys=[r for r in parse(client,"KEY") if identity(r) and low-1<=r["engine"]<=high]
        actions=[r for r in parse(client,"ACTION") if identity(r) and low-1<=r["engine"]<=high]
        if not actions or len({r["engine"] for r in actions})!=len(actions) or not set(range(low,high+1))<={r["engine"] for r in actions}:
            return "ACTION_COVERAGE_INCOMPLETE"
        if any(not _bit(r["space"],r["instance"],r["paused"]) or r["mapping"] not in (-1,0,1) or
               r["bp_edge"] not in (-1,0,1) or not -1<=r["event"]<=31 or r["value"]<0 for r in actions):
            return "TRACE_INVALID"
        if not all(r["mapping"]==1 and r["instance"]==1 and r["paused"]==0 and r["event"]>=0 for r in actions):
            return "ACTION_MAPPING_OR_INSTANCE_UNCONFIRMED"
        evaluations=[r for r in actions if (r["event"]&2) or ((r["event"]&1) and r["value"]>0)]
        ce=[f for f,r in c.items() if r["edge"]==1]
        ae=[f for f,r in a.items() if r["edge"]==1]
        # Positive evidence anywhere else in the window is not this edge.
        positives={f for f,r in a.items() if r["jump"]>0}
        uses={f for f,r in u.items() if r["jump"]>0 or r["applied"]}
        proposals={f for f,r in c.items() if r["next_jump"]>0}
        if not keys:
            if evaluations or ce or ae or positives or uses or proposals or any(r["space"] for r in actions):
                return "UNRELATED_JUMP_EVIDENCE"
            return "POSTED_NO_CONTROLLER_RECEIPT"
        # Exactly one ordered down/up, each immediately followed in the KEY
        # stream by one matching outcome. Same render tick uses log order.
        if len(keys)!=4:return "KEY_SEQUENCE_INCOMPLETE"
        down,dout,up,uout=keys
        for r,q,ev in ((down,dout,0),(up,uout,1)):
            if (r["gate"]!="received" or r["event"]!=ev or q["event"]!=ev or q["engine"]!=r["engine"] or
                q["gate"] not in ("forwarded","not_interactive","panel")):
                return "KEY_SEQUENCE_INCOMPLETE"
        if down["engine"]>up["engine"] or not down["_line"]<dout["_line"]<up["_line"]<uout["_line"]:
            return "KEY_SEQUENCE_INCOMPLETE"
        if dout["gate"]!="forwarded":return "CONTROLLER_PRESS_DENIED"
        if uout["gate"]!="forwarded":return "CONTROLLER_RELEASE_DENIED"
        # One actual observed evaluation episode inside the forwarded key
        # interval, ordered before the local Mover edge. Same-tick ordering
        # is deliberately conservative; a late PostProcess sample is not proof.
        if any(not (down["engine"]<=r["engine"]<=up["engine"] and dout["_line"]<r["_line"]<up["_line"]) for r in evaluations):
            return "ACTION_KEY_CORRELATION_UNRESOLVED"
        if sum(bool(r["event"]&2) for r in evaluations)>1:return "ACTION_KEY_CORRELATION_UNRESOLVED"
        if not evaluations:
            return "UNRELATED_JUMP_EVIDENCE" if ce or ae or positives or uses or proposals else "FORWARDED_NO_ACTION_OBSERVED"
        if not ce:
            return "UNRELATED_JUMP_EVIDENCE" if ae or positives or uses or proposals else "ACTION_NO_MOVER_EDGE"
        if len(ce)!=1:return "EDGE_CORRELATION_UNRESOLVED"
        f=ce[0];cr=c[f]
        if (not (down["engine"]<=cr["engine"]<=up["engine"] and dout["_line"]<cr["_line"]<up["_line"]) or
            not any(r["engine"]<=cr["engine"] and r["_line"]<cr["_line"] for r in evaluations)):
            return "EDGE_CORRELATION_UNRESOLVED"
        if not ae:
            return "UNRELATED_JUMP_EVIDENCE" if positives or uses else "CLIENT_EDGE_NO_AUTHORITY_EDGE"
        if ae!=[f] or f not in a or f+1 not in u:
            return "EDGE_CORRELATION_UNRESOLVED"
        ar,ur=a[f],u[f+1]
        if ar["held"]!=cr["held"]:return "EDGE_CORRELATION_UNRESOLVED"
        # No global any(edge)+any(jump): only this exact common/native command
        # and its next authoritative step. Separate positive commands remain
        # unresolved even if a real held action could explain them.
        if positives-{f} or uses-{f+1} or proposals-{f} or c[first+1]["prior_jump"]>0:
            return "UNRELATED_JUMP_EVIDENCE"
        if not ar["accepted"] or ar["duplicate"] or not ar["jump"]>0:
            return "AUTHORITY_EDGE_NO_JUMP_SUBMIT"
        if not _close(cr["next_jump"],ar["jump"]) or not _close(c[f+1]["prior_jump"],ar["jump"]):
            return "EDGE_CORRELATION_UNRESOLVED"
        if ur["missing"] or not ur["jump"]>0:
            return "SUBMITTED_NO_CONSUMPTION"
        applied=ur["applied"]==1
        if hits and any(r["frame"]<f+1 for r in hits):return "UNRELATED_CONTACT_EVIDENCE"
        if rise_cm<=10:return "ADMITTED_NO_RISE_APPLIED" if applied else "ADMITTED_NO_RISE_NOT_APPLIED"
        if not applied:return "RISE_WITHOUT_JUMP_WITNESS"
        if not any(hp[t]["z"]-hp[first]["z"]>10 for t in expected if t>=f+1) or any(hp[t]["z"]-hp[first]["z"]>10 for t in expected if t<f+1):
            return "POSE_EVIDENCE_INCONSISTENT"
        if not hits:return "RISE_NO_CONTACT"
        body=_body_motion(host,epoch,first,last,f+1)
        if body is None:return "BODY_COVERAGE_INCOMPLETE"
        if not _close(body[0],body_motion_cm):return "BODY_EVIDENCE_INCONSISTENT"
        if body_motion_cm>.1 and body[1]<=.1:return "UNRELATED_CONTACT_EVIDENCE"
        return "CONTACT_OBSERVED" if body_motion_cm>.1 else "CONTACT_NO_PAYLOAD_RESPONSE"
    except (KeyError,TypeError,ValueError,OverflowError):
        return "TRACE_INVALID"
