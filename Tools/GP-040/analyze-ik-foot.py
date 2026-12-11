#!/usr/bin/env python3
"""Read-only CP767 foot transfer audit. A complete bone witness is not skin-contact PASS."""
import argparse
import collections
import json
import math
import re
import runpy
from pathlib import Path

base=runpy.run_path(str(Path(__file__).with_name("analyze-ik-contact.py")))
token,scalar,vec,put_once=(base[k] for k in ("token","scalar","vec","put_once"))
FOOT=re.compile(r"\bGP040_AST_(IK_TRACE|FOOT_CHAIN|FOOT_LEGIK|FOOT_SURFACE) ")
SIDES=("l","r")


def read_extra(path):
    out=collections.defaultdict(lambda:dict(ankles={},chains={},surfaces={},legik=[]))
    with path.open(encoding="utf-8-sig",errors="replace") as stream:
        for i,line in enumerate(stream,1):
            tag=FOOT.search(line)
            if not tag:
                continue
            try:
                row=out[token(line,"pawn"),int(token(line,"frame"))]
                kind=tag[1]
                if kind=="IK_TRACE":
                    for side in SIDES:
                        put_once(row["ankles"],side,vec(line,side+"f_pos"))
                elif kind=="FOOT_CHAIN":
                    data={k:vec(line,k) for k in ("rig_ankle_world","mesh_ankle_world","rig_ball_world","mesh_ball_world")}
                    data.update({k:int(token(line,k)) for k in ("rig_ball_valid","mesh_ball_valid")})
                    data.update(ball=token(line,"ball"),ball_output_cm=scalar(line,"ball_output_cm"))
                    put_once(row["chains"],token(line,"limb"),data)
                elif kind=="FOOT_SURFACE":
                    data={k:vec(line,k) for k in ("bone_world","hit_world","normal")}
                    data.update({k:int(token(line,k)) for k in ("body","bone_valid","support_valid","hit","same_surface","signed_valid")})
                    data.update(component=token(line,"component"),signed_cm=scalar(line,"signed_cm"))
                    put_once(row["surfaces"],token(line,"limb"),data)
                else:
                    data={k:token(line,k) for k in ("limb","owner","node","ik_bone")}
                    data.update({k:int(token(line,k)) for k in ("alpha_valid","actual_alpha_valid","rig_ik_valid","mesh_ik_valid")})
                    data.update({k:scalar(line,k) for k in ("alpha","actual_alpha","rig_fk_to_ik_cm","mesh_fk_to_ik_cm","rig_ik_to_mesh_fk_cm")})
                    data.update({k:vec(line,k) for k in ("rig_ik_world","mesh_ik_world")})
                    row["legik"].append(data)
            except ValueError as err:
                raise ValueError(f"{path}:{i}: {err}") from err
    return out


def sub(a,b):
    return tuple(x-y for x,y in zip(a,b))


def signed_plane(p,hit,n):
    return sum(x*y for x,y in zip(sub(p,hit),n))


def distal_complete(extra,surface,body):
    if not surface["wall"] or not surface["top"] or surface["wall_component"]!=surface["top_component"]:
        return False
    for side in SIDES:
        f,b="foot_"+side,"ball_"+side
        chain=extra["chains"].get(f,{})
        if chain.get("ball")!=b or chain.get("mesh_ball_valid")!=1 or chain.get("rig_ball_valid")!=1:
            return False
        for bone in (f,b):
            s=extra["surfaces"].get(bone,{})
            if (s.get("body")!=body or s.get("component")!=surface["wall_component"] or
                not all(s.get(k)==1 for k in ("bone_valid","support_valid","hit","same_surface","signed_valid"))):
                return False
            expected=chain["mesh_ankle_world" if bone==f else "mesh_ball_world"]
            if math.dist(s["normal"],surface["wall_normal"])>.02 or abs(math.hypot(*s["normal"])-1.)>.01:
                return False
            if math.dist(s["bone_world"],expected)>.01 or abs(signed_plane(s["bone_world"],s["hit_world"],s["normal"])-s["signed_cm"])>.01:
                return False
    return True


def analyze(path,scope,latest):
    frames,bad=base["load"](path)
    if bad:
        raise ValueError(f"{path}: malformed base rows {bad[:3]}")
    extras=read_extra(path)
    result=[]
    for pawn,rows in base["summarize"](frames,len(frames) or 1).items():
        for q in rows:
            f=q["finalized"]
            if q["pairing"]!="BILATERAL_RIG_OBSERVED" or not f or tuple(f[k] for k in ("player_id","pawn_epoch","sequence","body"))!=scope:
                continue
            # Only actual active bilateral foot samples, never Free-climb zero-weight feet.
            if not all(q["curves"][s+"f"]>=.99 for s in SIDES):
                continue
            extra=extras.get((pawn,q["frame"]))
            if not extra or not all(s in extra["ankles"] for s in SIDES):
                continue
            surface=q["surface"]
            feet={}
            for s in SIDES:
                r=q["rig"]["foot_"+s]
                final=extra["ankles"][s]
                delta=sub(final,r["rig_bone_world"])
                feet[s]=dict(target_relative=sub(r["target_world"],surface["anchor"]),
                    final_relative=sub(final,surface["anchor"]),mesh_minus_rig=delta,
                    solve_cm=r["solve_cm"],output_cm=r["output_cm"],output_deg=r["output_deg"],
                    final_ankle_wall_plane_cm=signed_plane(final,surface["wall_pos"],surface["wall_normal"]) if surface["wall"] else None)
            # Bind distal rows to the same actual CP09 rig/mesh positions.
            distal=distal_complete(extra,surface,scope[3]) and all(
                math.dist(extra["chains"]["foot_"+s]["mesh_ankle_world"],extra["ankles"][s])<=.01 and
                math.dist(extra["chains"]["foot_"+s]["rig_ankle_world"],q["rig"]["foot_"+s]["rig_bone_world"])<=.01
                for s in SIDES)
            result.append(dict(pawn=pawn,frame=q["frame"],tick=f["tick"],tx=f["tx"],feet=feet,
                distal_observed=distal,
                chains=extra["chains"],surfaces=extra["surfaces"],legik_candidates=extra["legik"]))
    return dict(paired_active_feet=len(result),distal_observed=sum(r["distal_observed"] for r in result),samples=result[-latest:])


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for key in ("player","epoch","sequence","body"):
        p.add_argument("--"+key,type=int,required=True)
    p.add_argument("--latest",type=int,default=5)
    p.add_argument("--require-distal",action="store_true",help="exit 2 if actual paired distal bone+surface observations are absent; NOT a contact verdict")
    p.add_argument("logs",nargs="+",type=Path)
    a=p.parse_args()
    scope=(a.player,a.epoch,a.sequence,a.body)
    if min(*scope,a.latest)<=0:
        p.error("positive scope and latest required")
    result={str(path):analyze(path,scope,a.latest) for path in a.logs}
    print(json.dumps(result,indent=2,allow_nan=False))
    return 0 if all(r["paired_active_feet"] and (r["distal_observed"] or not a.require_distal) for r in result.values()) else 2


if __name__=="__main__":
    raise SystemExit(main())
