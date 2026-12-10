#!/usr/bin/env python3
"""Read-only pairing of CP39 surface/bone and CP05 actual rig observations.
No contact threshold, no runtime, no inferred skin contact. An absent witness
is reported as absent; historic CP39 traces remain usable for geometry only.
"""
import argparse
import collections
import json
import math
import re
from pathlib import Path

NUMBER = r"[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?"
TAG = re.compile(r"\bGP040_AST_(CONTACT_SURFACE|CONTACT_BONE|IK_TRACE|RIG_CONTACT|RIG_CONTACT_UNAVAILABLE|RIG_LIMB_UNAVAILABLE|RIG_FINALIZED) ")
LIMBS = ("hand_l", "hand_r", "foot_l", "foot_r")


def token(line, key):
    match = re.search(r"(?<!\S)" + re.escape(key) + r"=(\S+)", line)
    if not match:
        raise ValueError(f"missing {key}")
    return match[1]


def scalar(line, key):
    value = float(token(line, key))
    if not math.isfinite(value):
        raise ValueError(f"nonfinite {key}")
    return value


def vec(line, key):
    match = re.search(
        r"(?<!\S)" + re.escape(key) + r"=X=(" + NUMBER +
        r") Y=(" + NUMBER + r") Z=(" + NUMBER + r")", line)
    if not match:
        raise ValueError(f"invalid vector {key}")
    value = tuple(map(float, match.groups()))
    if not all(map(math.isfinite, value)):
        raise ValueError(f"nonfinite vector {key}")
    return value


def segment_distance(a, b):
    d = tuple(y-x for x,y in zip(a,b))
    n = sum(x*x for x in d)
    t = max(0., min(1., -sum(x*y for x,y in zip(a,d))/n)) if n else 0.
    return math.hypot(*(x+t*y for x,y in zip(a,d)))


def finger_metrics(bones, side):
    chains = collections.defaultdict(list)
    points = []
    for name, pos in bones.items():
        match = re.fullmatch(r"(.+)_(\d+)_" + side, name.lower())
        if not match:
            continue
        chains[match[1]].append((int(match[2]), pos))
        points.append(pos)
    if not points:
        return None
    segments = []
    for chain in chains.values():
        chain.sort()
        for (i,a),(j,b) in zip(chain,chain[1:]):
            if j == i+1:
                segments.append(segment_distance(a,b))
    return dict(joints=len(points), closest_joint_cm=min(map(lambda p:math.hypot(*p),points)),
                closest_segment_cm=min(segments) if segments else None,
                max_inward_cm=max(p[0] for p in points), max_above_cm=max(p[1] for p in points))


def put_once(bucket, key, value):
    if key in bucket and bucket[key] != value:
        raise ValueError(f"conflicting duplicate {key}")
    bucket[key] = value


def load(path):
    frames = collections.defaultdict(lambda:dict(bones={},rig={},unavailable=[]))
    malformed = []
    with path.open(encoding="utf-8-sig",errors="replace") as stream:
        for index,line in enumerate(stream,1):
            match = TAG.search(line)
            if not match:
                continue
            tag = match[1]
            sample = None
            try:
                key = token(line,"pawn"), int(token(line,"frame"))
                sample = frames[key]
                if tag in ("CONTACT_SURFACE","CONTACT_BONE","IK_TRACE"):
                    put_once(sample,"state",int(token(line,"state")))
                if tag == "CONTACT_SURFACE":
                    surf = {k:vec(line,k) for k in ("anchor","forward","top_pos","top_normal","wall_pos","wall_normal")}
                    surf.update({k:int(token(line,k)) for k in ("top","wall")})
                    surf.update({k:token(line,k) for k in ("top_component","wall_component")})
                    put_once(sample,"surface",surf)
                elif tag == "CONTACT_BONE":
                    put_once(sample["bones"],token(line,"bone"),(scalar(line,"inward_cm"),scalar(line,"above_cm")))
                elif tag == "IK_TRACE":
                    data = {k:scalar(line,k) for k in ("lh","rh","lf","rf","main_lh","main_rh","main_lf","main_rf")}
                    put_once(sample,"curves",data)
                elif tag == "RIG_FINALIZED":
                    data={k:int(token(line,k)) for k in ("armed_frame","player_id","pawn_epoch","sequence","tick","current_tick","tx","body","instance","pose_frame","revision_before","revision_after","fresh","world_exact")}
                    data.update({k:scalar(line,k) for k in ("rig_time_before","rig_time_after","anchor_delta_cm")})
                    put_once(sample,"finalized",data)
                elif tag == "RIG_CONTACT":
                    limb = token(line,"limb")
                    if limb not in LIMBS:
                        raise ValueError("unexpected limb")
                    data = {k:vec(line,k) for k in ("anchor","target_cs","target_world","control_cs","control_world","rig_bone_world","mesh_bone_cs")}
                    data.update({k:scalar(line,k) for k in ("alpha","curve","target_control_cm","solve_cm","output_cm","solve_deg","output_deg")})
                    data.update({k:int(token(line,k)) for k in ("alpha_valid","curve_valid","target_valid")})
                    put_once(sample["rig"],limb,data)
                else:
                    sample["unavailable"].append(tag if tag.endswith("CONTACT_UNAVAILABLE") else token(line,"limb"))
            except (ValueError,KeyError) as err:
                malformed.append(dict(line=index,error=str(err)))
                if sample is not None:
                    sample["invalid"]=True
    return frames,malformed


def summarize(frames,latest):
    grouped = collections.defaultdict(list)
    for (pawn,frame),sample in sorted(frames.items()):
        if sample.get("invalid") or "surface" not in sample or "curves" not in sample:
            continue
        surface=sample["surface"]
        hands={s:finger_metrics(sample["bones"],s) for s in ("l","r")}
        rig=sample["rig"]
        # These are sample pairing checks, not pose acceptance thresholds.
        complete=all(limb in rig and all(rig[limb][k]==1 for k in ("alpha_valid","curve_valid","target_valid"))
                     and rig[limb]["anchor"]==surface["anchor"] for limb in LIMBS[:2])
        finalized=sample.get("finalized")
        if finalized:
            # Fresh execution plus finalized mesh, exact current owner and
            # matching world sample. Require all active limb observations,
            # not just the two hands when both feet are authored active.
            active=["hand_l","hand_r"]+[limb for limb,key in (("foot_l","lf"),("foot_r","rf")) if sample["curves"][key]>0]
            complete &= (finalized["fresh"]==1 and finalized["world_exact"]==1 and
                         finalized["player_id"]>0 and finalized["pawn_epoch"]>0 and finalized["sequence"]>0 and
                         finalized["tick"]==finalized["current_tick"] and finalized["tx"]>0 and
                         finalized["revision_before"]!=finalized["revision_after"] and
                         finalized["rig_time_after"]>finalized["rig_time_before"] and
                         not sample["unavailable"] and
                         all(limb in rig and all(rig[limb][k]==1 for k in ("alpha_valid","curve_valid","target_valid"))
                             and rig[limb]["anchor"]==surface["anchor"] for limb in active))
        grouped[pawn].append(dict(frame=frame,state=sample["state"],surface=surface,curves=sample["curves"],
            fingers=hands,rig=rig,unavailable=sample["unavailable"],finalized=finalized,
            pairing="BILATERAL_RIG_OBSERVED" if complete else "RIG_INCOMPLETE" if rig or sample["unavailable"] or finalized else "RIG_NOT_OBSERVED"))
    return {pawn:samples[-latest:] for pawn,samples in grouped.items()}


def self_test():
    assert segment_distance((-3,0),(2,0))==0
    assert segment_distance((-3,4),(-3,6))==5
    assert segment_distance((0,0),(0,0))==0
    assert finger_metrics({"index_01_l":(-3.,4.),"index_03_l":(-3.,6.)},"l")["closest_segment_cm"] is None
    assert finger_metrics({"index_01_l":(-3.,4.),"index_02_l":(-3.,6.)},"l")["closest_segment_cm"]==5
    assert vec("anchor=X=-2.5 Y=0 Z=3e1","anchor")==(-2.5,0.,30.)
    try:
        scalar("alpha=nan","alpha")
    except ValueError:
        pass
    else:
        raise AssertionError("nonfinite accepted")
    d={};put_once(d,"x",1);put_once(d,"x",1)
    try:
        put_once(d,"x",2)
    except ValueError:
        pass
    else:
        raise AssertionError("conflicting duplicate accepted")
    # Full emitted-format fixture, distinct from real contact evidence.
    from io import StringIO
    prefix="GP040_AST_"
    key=" pawn=ActualFormatOnly frame=30 "
    xyz="X=210.000 Y=0.000 Z=240.000"
    surface=prefix+"CONTACT_SURFACE"+key+"state=3 anchor="+xyz+" forward=X=1 Y=0 Z=0 top=1 top_pos="+xyz+" top_normal=X=0 Y=0 Z=1 top_component=Wall wall=1 wall_pos="+xyz+" wall_normal=X=-1 Y=0 Z=0 wall_component=Wall"
    curves=prefix+"IK_TRACE"+key+"state=3 lh=1 rh=1 lf=1 rf=1 main_lh=1 main_rh=1 main_lf=1 main_rf=1"
    vectors=" ".join(k+"="+xyz for k in ("anchor","target_cs","target_world","control_cs","control_world","rig_bone_world","mesh_bone_cs"))
    tail=" alpha_valid=1 alpha=1 curve_valid=1 curve=1 target_valid=1 target_control_cm=0 solve_cm=0 output_cm=0 solve_deg=0 output_deg=0"
    left=prefix+"RIG_CONTACT"+key+"limb=hand_l "+vectors+tail
    right=prefix+"RIG_CONTACT"+key+"limb=hand_r "+vectors+tail
    class Text:
        def __init__(self,lines): self.lines=lines
        def open(self,**kwargs): return StringIO("\n".join(self.lines))
    def pair(lines):
        frames,bad=load(Text(lines))
        assert not bad,bad
        return summarize(frames,1)["ActualFormatOnly"][0]["pairing"]
    assert pair([surface,curves,left,right])=="BILATERAL_RIG_OBSERVED"
    assert pair([surface,curves,left,right.replace("frame=30","frame=31")])=="RIG_INCOMPLETE"
    assert pair([surface,curves,left,right.replace("anchor="+xyz,"anchor=X=211 Y=0 Z=240")])=="RIG_INCOMPLETE"
    assert pair([surface,curves,left,right.replace("target_valid=1","target_valid=0")])=="RIG_INCOMPLETE"
    finalized=prefix+"RIG_FINALIZED"+key+"armed_frame=30 player_id=257 pawn_epoch=2 sequence=1 tick=688 current_tick=688 tx=2 body=4 instance=2 pose_frame=30 revision_before=10 revision_after=11 rig_time_before=1.0 rig_time_after=1.02 fresh=1 world_exact=1 anchor_delta_cm=0"
    feet=[left.replace("limb=hand_l","limb=foot_l"),right.replace("limb=hand_r","limb=foot_r")]
    full=[surface,curves,left,right,*feet,finalized]
    assert pair(full)=="BILATERAL_RIG_OBSERVED"
    assert pair(full[:-1]+[finalized.replace("fresh=1","fresh=0")])=="RIG_INCOMPLETE"
    assert pair(full[:-1]+[finalized.replace("world_exact=1","world_exact=0")])=="RIG_INCOMPLETE"
    assert pair(full[:-1]+[finalized.replace("current_tick=688","current_tick=689")])=="RIG_INCOMPLETE"
    assert pair([surface,curves,left,right,finalized])=="RIG_INCOMPLETE"
    assert pair(full[:-1]+[finalized.replace("rig_time_after=1.02","rig_time_after=1.0")])=="RIG_INCOMPLETE"
    print("IK_CONTACT_PARSER_UNIT_PASS 18 checks; synthetic only")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs",nargs="*",type=Path)
    parser.add_argument("--latest",type=int,default=5)
    parser.add_argument("--require-rig",action="store_true",help="exit 2 without a paired bilateral observation per supplied log; not a contact verdict")
    parser.add_argument("--self-test",action="store_true")
    args=parser.parse_args()
    if args.self_test:
        self_test()
    if args.latest<1 or (not args.logs and not args.self_test):
        parser.error("provide logs or --self-test; latest must be positive")
    result={};ok=True
    for path in args.logs:
        frames,malformed=load(path)
        samples=summarize(frames,args.latest)
        # Requirement evaluates all samples, not only the displayed tail.
        all_samples=summarize(frames,len(frames) or 1)
        paired=sum(s["pairing"]=="BILATERAL_RIG_OBSERVED" for v in all_samples.values() for s in v)
        result[str(path)]=dict(frames=len(frames),paired=paired,malformed=malformed,samples=samples)
        ok &= bool(samples) and not malformed and (not args.require_rig or paired>0)
    if result:
        print(json.dumps(result,indent=2,allow_nan=False))
    return 0 if ok else 2


if __name__=="__main__":
    raise SystemExit(main())
