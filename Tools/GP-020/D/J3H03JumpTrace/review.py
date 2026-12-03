"""Independent classification of H03 evidence. No runtime input, no repair.
Call with independently verified identity, window, and original H03 route/pose
evidence. The new native logs have separate sources; never substitute key-post
success, a positive action value, a duplicate, or a resim for authority use.
"""
import math,re
from collections import defaultdict

def parse(raw,kind):
    rows=[]
    for line in raw.splitlines():
        token="H03J_"+kind+" "
        if token not in line:continue
        pairs=line.split(token,1)[1].split()
        row={}
        for p in pairs:
            k,sep,v=p.partition("=")
            if not sep or not k or not v or k in row:raise ValueError("malformed/duplicate trace field")
            try:
                row[k]=float(v) if "." in v else int(v)
            except ValueError:row[k]=v
        rows.append(row)
    return rows

def assess(host,client,*,player,generation,epoch,capsule,first,last,
           posted,matched_frames,rise_cm,contact_pairs,body_motion_cm):
    """first is takeoff common frame, last is last observed common frame.
    matched_frames is independent exact nonresim host/client pose pairing.
    contact_pairs must already be positive selected capsule/rod or bob pairs.
    No PASS for missing markers or unidentified action stage.
    """
    if not posted:return "NO_POST_EVIDENCE"
    if not (isinstance(first,int) and isinstance(last,int) and last>first and
            len(matched_frames)>=10 and len(set(matched_frames))==len(matched_frames) and
            all(first<f<=last for f in matched_frames) and
            math.isfinite(rise_cm) and math.isfinite(body_motion_cm)):
        return "POSE_COVERAGE_INCOMPLETE"
    try:
        def identity(row):
            return row["player"]==player and row["generation"]==generation
        def native(raw,kind,lo,hi):
            records={}
            for r in parse(raw,kind):
                if not identity(r) or r["epoch"]!=epoch or r["capsule"]!=capsule:continue
                if r.get("resim",0)!=0 or not lo<=r["common"]<=hi:continue
                f=r["common"]
                if f in records:raise ValueError("duplicate forward frame")
                records[f]=r
            return records
        a=native(host,"AUTH",first,last-1)
        u=native(host,"USED",first+1,last)
        c=native(client,"CLIENT",first+1,last)
        expected=set(range(first+1,last+1))
        if set(u)!=expected or set(c)!=expected or set(a)!={f-1 for f in expected}:
            return "TRACE_COVERAGE_INCOMPLETE"
        for f in expected:
            ar,ur,cr=a[f-1],u[f],c[f]
            if (ar["target_native"]!=ar["native"]+1 or ur["native"]!=ar["target_native"] or
                cr["native"]+1!=ur["native"] or ar["cmd"]!=1 or cr["cmd"]!=1 or
                ur["witness"]!=1 or ur["missing"] not in (0,1) or
                any(x not in (0,1) for x in (ar["accepted"],ar["duplicate"],ar["edge"],ar["held"],cr["edge"],cr["held"],ur["held"],ur["applied"])) or
                (ar["accepted"] and ar["duplicate"])):
                return "TRACE_INCONSISTENT"
            if ar["accepted"] and not ur["missing"] and (ur["source_native"]!=ur["native"] or abs(ur["jump"]-ar["jump"])>.001):
                return "TRACE_INCONSISTENT"
        low=min(r["engine"] for r in c.values())
        high=max(r["engine"] for r in c.values())
        # Key and action share engine frame, not the native/common frame number.
        # Allow receipt in the preceding render tick; never substitute OS time.
        keys=[r for r in parse(client,"KEY") if identity(r) and low-1<=r["engine"]<=high]
        actions=[r for r in parse(client,"ACTION") if identity(r) and low-1<=r["engine"]<=high]
        if not actions or len({r["engine"] for r in actions})!=len(actions):
            return "ACTION_COVERAGE_INCOMPLETE"
        action_frames={r["engine"] for r in actions}
        if not set(range(low,high+1))<=action_frames:
            return "ACTION_COVERAGE_INCOMPLETE"
        # EInputEvent: Pressed=0 Released=1. Exactly one received down and up.
        received=[r for r in keys if r["gate"]=="received"]
        if not received:return "POSTED_NO_CONTROLLER_RECEIPT"
        if sorted(r["event"] for r in received)!=[0,1]:
            return "KEY_SEQUENCE_INCOMPLETE"
        for r in received:
            outcomes=[q for q in keys if q["gate"]!="received" and q["event"]==r["event"] and q["engine"]==r["engine"]]
            if len(outcomes)!=1:return "KEY_SEQUENCE_INCOMPLETE"
            if outcomes[0]["gate"]!="forwarded":return "CONTROLLER_GATE_DENIED"
        if not all(r["mapping"]==1 and r["instance"]==1 and r["paused"]==0 for r in actions):
            return "ACTION_MAPPING_OR_INSTANCE_UNCONFIRMED"
        # UE 5.8.1 InputTriggers.h: Triggered=1, Started=2, Ongoing=4.
        # Started is evaluation, not proof of callback or consumption.
        action=any((r["event"]&2) or ((r["event"]&1) and r["value"]>0) for r in actions)
        edge=any(r["edge"]==1 for r in c.values())
        if not action and not edge:return "FORWARDED_NO_ACTION_OBSERVED"
        if not edge:return "ACTION_NO_MOVER_EDGE"
        if not any(r["edge"]==1 for r in a.values()):return "CLIENT_EDGE_NO_AUTHORITY_EDGE"
        submitted=[f for f,r in a.items() if r["accepted"]==1 and r["duplicate"]==0 and r["jump"]>0]
        if not submitted:return "AUTHORITY_EDGE_NO_JUMP_SUBMIT"
        consumed=[f+1 for f in submitted if u[f+1]["missing"]==0 and u[f+1]["jump"]>0]
        if not consumed:return "SUBMITTED_NO_CONSUMPTION"
        applied=any(u[f]["applied"]==1 for f in consumed)
        if rise_cm<=10:return "ADMITTED_NO_RISE_APPLIED" if applied else "ADMITTED_NO_RISE_NOT_APPLIED"
        if not applied:return "RISE_WITHOUT_JUMP_WITNESS"
        if not contact_pairs:return "RISE_NO_CONTACT"
        return "CONTACT_OBSERVED" if body_motion_cm>.1 else "CONTACT_NO_PAYLOAD_RESPONSE"
    except (KeyError,TypeError,ValueError,OverflowError):
        return "TRACE_INVALID"
