"""Read-only C20 evidence reducer. No gameplay/input or save operations.
Do not infer movement from a base name or call stationary startup a carry test.
Captured Mover base and current component transform are distinct clocks.
"""
import argparse
import collections
import hashlib
import json
import math
import re
from pathlib import Path

MARKER = re.compile(r"\b(GP040_LEGACY_(?:SAMPLE|BASE_FRAME|INPUT|ANIM|IK|WARP_COUNT|WARP|WITNESS_LIMIT|BPC_EVENT|CANDIDATE|CANDIDATES)|GP040_AST_BPC_ENTRY|GP040_AST_HOOKS)\s+")
# Unreal vector/quaternion ToString uses spaces; keep nested X= Y= Z= W=
# attached to the named field rather than treating them as top-level keys.
KEY = re.compile(r"(?<!\S)([a-z][a-z0-9_]*)=")
NUMBER = r"[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?"

def fields(s):
    keys = list(KEY.finditer(s))
    return {m[1]: s[m.end():keys[i+1].start() if i+1<len(keys) else len(s)].strip()
            for i,m in enumerate(keys)}

def vector(s, quat=False):
    if not s:
        return None
    fmt = "X=(" + NUMBER + r")\s+Y=(" + NUMBER + r")\s+Z=(" + NUMBER + ")"
    if quat:
        fmt += r"\s+W=(" + NUMBER + ")"
    m = re.fullmatch(fmt,s)
    if not m:
        return None
    v = tuple(float(x) for x in m.groups())
    return v if all(math.isfinite(x) for x in v) else None

def add(a,b): return tuple(x+y for x,y in zip(a,b))
def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def mul(a,k): return tuple(x*k for x in a)
def length(a): return math.sqrt(sum(x*x for x in a))
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def rotate(q,v):
    # Printed quaternion precision is nine decimals. Reject malformed or
    # materially nonunit rotations rather than normalizing arbitrary input.
    if abs(length(q)-1.)>1.e-5: return None
    q=mul(q,1./length(q))
    t=mul(cross(q[:3],v),2.)
    return add(v,add(mul(t,q[3]),cross(q[:3],t)))
def transform(p,q,v):
    r=rotate(q,v)
    return add(p,r) if r is not None else None
def same_angle(a,b):
    # q and -q encode the same rotation.
    if abs(length(a)-1.)>1.e-5 or abs(length(b)-1.)>1.e-5:return None
    dot=abs(sum(x*y for x,y in zip(a,b))/(length(a)*length(b)))
    return math.degrees(2*math.acos(min(1.,dot)))

def reduce_log(path):
    raw=path.read_bytes()
    samples=collections.defaultdict(lambda: collections.defaultdict(list))
    hooks, entries, explicit_events, limits, candidates, candidate_counts, malformed=[],[],[],[],[],[],0
    for line in raw.decode(errors="replace").splitlines():
        if "Command Line:" in line: continue
        m=MARKER.search(line)
        if not m: continue
        d=fields(line[m.end():])
        name=m[1]
        if name=="GP040_AST_HOOKS":
            hooks.append(d);continue
        if name=="GP040_AST_BPC_ENTRY":
            entries.append(d);continue
        if name=="GP040_LEGACY_CANDIDATE":
            candidates.append(d);continue
        if name=="GP040_LEGACY_CANDIDATES":
            candidate_counts.append(d);continue
        if name=="GP040_LEGACY_BPC_EVENT":
            explicit_events.append(d);continue
        if name=="GP040_LEGACY_WITNESS_LIMIT":
            limits.append(d);continue
        try:
            n=int(d["sample"])
            if n<=0:raise ValueError()
        except (ValueError,KeyError):
            malformed+=1;continue
        samples[n][name].append(d)
    result=[]
    prev=None
    previous_observed=None
    transitions=[]
    for n, rows in sorted(samples.items()):
        s=rows["GP040_LEGACY_SAMPLE"]
        b=rows["GP040_LEGACY_BASE_FRAME"]
        item=dict(sample=n, records={k:len(v) for k,v in rows.items() if v},
                  available=False, base_frame_available=False)
        if len(s)!=1:
            item["reason"]="missing_or_duplicate_sample";result.append(item);prev=None;previous_observed=None;continue
        s=s[0]
        if any(s.get(k)!="1" for k in ("possessed","begun","sync")):
            item["reason"]="not_possessed_begun_sync";result.append(item);prev=None;previous_observed=None;continue
        item.update(available=True, map=s.get("map"), pawn_class=s.get("pawn_class"), frame=s.get("frame"),
                    native_owned=s.get("native_owned"), native_installed=s.get("native_installed"),
                    mode=s.get("mode"), doing=s.get("doing"), base=s.get("base"),
                    base_owner_class=s.get("base_owner_class"), base_bone=s.get("base_bone"), pawn_id=s.get("pawn_id"))
        # Observe base acquisition/release/switch, including the no-base row.
        # Never connect across a lost sample or a different possessed pawn.
        try: frame=int(s["frame"]);wall=float(s["wall"])
        except (KeyError,ValueError):frame=-1;wall=float("nan")
        identity=(s.get("map"),s.get("pawn_id"))
        base=(s.get("base"),s.get("base_bone"))
        old=previous_observed
        if (old and identity==old["identity"] and all(identity) and n==old["sample"]+1 and
            frame>old["frame"] and math.isfinite(wall) and wall>old["wall"] and
            base[0] and old["base"][0] and base!=old["base"]):
            kind="attach" if old["base"][0]=="none" else "detach" if base[0]=="none" else "switch"
            transitions.append(dict(sample=n,kind=kind,pawn_id=identity[1],before=old["base"],after=base,
                                    before_mode=old["mode"],after_mode=s.get("mode")))
        previous_observed=dict(sample=n,frame=frame,wall=wall,identity=identity,base=base,mode=s.get("mode"))
        commands=rows["GP040_LEGACY_INPUT"]
        item["cached_input"]=commands[0] if len(commands)==1 else None
        command=item["cached_input"]
        move=vector(command.get("move")) if command else None
        item["cached_command_neutral"]=(length(move)==0 and command.get("jump")=="0" and command.get("jump_edge")=="0") if move is not None else None
        item["animation"]=[{k:d.get(k) for k in ("role","class","montage","position","unavailable")}
                           for d in rows["GP040_LEGACY_ANIM"]]
        item["ik"]=[{k:d.get(k) for k in ("class","point_valid","socket_mask")}
                    for d in rows["GP040_LEGACY_IK"]]
        item["warp_counts"]=rows["GP040_LEGACY_WARP_COUNT"]
        item["warp_targets"]=rows["GP040_LEGACY_WARP"]
        pawn=vector(s.get("pawn")); sync=vector(s.get("sync_pos"))
        if pawn is not None and sync is not None:item["pawn_sync_error_cm"]=length(sub(pawn,sync))
        if not s.get("base") or s["base"]=="none":
            item["base_absent"]=True;result.append(item);prev=None;continue
        if len(b)!=1:
            item["reason"]="missing_or_duplicate_captured_base_frame"
            result.append(item);prev=None;continue
        b=b[0]
        cap=vector(b.get("captured_pos"));rot=vector(b.get("captured_rot"),True)
        local=vector(s.get("base_local"));current=vector(s.get("base_pos"));currot=vector(s.get("base_rot"),True)
        if None in (cap,rot,local,sync) or transform(cap,rot,local) is None or not b.get("pawn_id") or (s.get("pawn_id") and s["pawn_id"]!=b["pawn_id"]):
            item["reason"]="invalid_captured_frame";result.append(item);prev=None;continue
        item.update(base_frame_available=True,pawn_id=b["pawn_id"],captured_base_position=cap,
                    captured_base_rotation=rot,base_local=local,sync_position=sync,
                    captured_reconstruction_error_cm=length(sub(transform(cap,rot,local),sync)))
        intent=vector(b.get("intent"));lv=vector(b.get("local_vel"))
        item["intent_magnitude"]=length(intent) if intent is not None else None
        item["local_speed_cm_s"]=length(lv) if lv is not None else None
        if s.get("base_transform_valid")=="1" and b.get("current_valid")=="1" and current is not None and currot is not None:
            current_root=transform(current,currot,local)
            if current_root is not None:
                item["captured_current_base_translation_cm"]=length(sub(current,cap))
                item["captured_current_base_rotation_deg"]=same_angle(currot,rot)
                item["captured_current_root_difference_cm"]=length(sub(current_root,sync))
                reported=vector(b.get("current_root"))
                if reported is not None:item["current_root_reconstruction_error_cm"]=length(sub(current_root,reported))
        if b.get("rigid_valid")=="1":
            com=vector(b.get("com"));lin=vector(b.get("bone_linear"));omega=vector(b.get("bone_omega"));point=vector(b.get("bone_point_velocity"))
            if None not in (com,lin,omega,point):
                item["rigid_point_velocity_error_cm_s"]=length(sub(add(lin,cross(omega,sub(sync,com))),point))
                item["rigid_angular_speed_rad_s"]=length(omega)
                item["rigid_point_speed_cm_s"]=length(point)
        # Compare consecutive samples of the exact same possessed pawn and
        # exact base/bone. The captured frame transform is used for both ends.
        # This decomposes observed motion, NOT a proof of applied motor counts.
        identity=tuple(item.get(k) for k in ("map","pawn_id","base","base_bone"))
        try: frame=int(s["frame"]);wall=float(s["wall"])
        except (KeyError,ValueError):frame=-1;wall=float("nan")
        if prev is not None:
            old=prev
            if (n==old["sample"]+1 and identity==old["identity"] and frame>old["frame"] and
                math.isfinite(wall) and wall>old["wall"]):
                carried=transform(cap,rot,old["local"])
                if carried is not None:
                    base_delta=sub(carried,old["sync"]);observed=sub(sync,old["sync"])
                    relative=rotate(rot,sub(local,old["local"]))
                    if relative is not None:
                        item["interval"]=dict(seconds=wall-old["wall"],
                            base_carry_cm=length(base_delta),relative_motion_cm=length(relative),
                            observed_motion_cm=length(observed),
                            base_rotation_deg=same_angle(rot,old["rot"]),
                            base_translation_cm=length(sub(cap,old["cap"])),
                            closure_error_cm=length(sub(observed,add(base_delta,relative))),
                            relative_without_intent=(item["intent_magnitude"]==0 and old["intent"]==0),
                            cached_neutral_endpoints=(item["cached_command_neutral"] is True and old["command_neutral"] is True))
        prev=dict(sample=n,identity=identity,frame=frame,wall=wall,local=local,sync=sync,rot=rot,cap=cap,intent=item["intent_magnitude"],command_neutral=item["cached_command_neutral"])
        result.append(item)
    good=[s for s in result if s["available"]]
    intervals=[s["interval"] for s in good if "interval" in s]
    # 0.01 cm and 0.01 degrees are visibility floors for rounded logs,
    # not acceptance thresholds for the game or a claim of contact.
    moving=[i for i in intervals if i["base_translation_cm"]>.01 or
            (i["base_rotation_deg"] is not None and i["base_rotation_deg"]>.01)]
    return dict(log=str(path),sha256=hashlib.sha256(raw).hexdigest(),
                malformed_markers=malformed, samples=len(result), possessed_samples=len(good),
                captured_samples=sum(s["base_frame_available"] for s in good),
                based_intervals=len(intervals),moving_base_intervals=len(moving),
                observation="motion_observed" if moving else "no_motion_in_sampled_intervals" if intervals else "insufficient_captured_samples",
                observed_base_transitions=transitions, witness_limit_markers=limits,
                candidate_components=candidates,candidate_counts=candidate_counts,
                hook_markers=hooks,bpc_entries=entries,explicit_bpc_events=explicit_events,
                observed_bases=sorted({s["base"] for s in good if s.get("base") and s["base"]!="none"}),
                scope="Read-only diagnostics. No gameplay PASS from algebraic closure, input intent, timestamps or a base class. Current/captured transforms and point velocity have distinct observation clocks. No direct hook-on/off frame matching.",
                records=result)

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("logs",nargs="+",type=Path)
    a=p.parse_args()
    print(json.dumps([reduce_log(log) for log in a.logs],indent=2,allow_nan=False))
