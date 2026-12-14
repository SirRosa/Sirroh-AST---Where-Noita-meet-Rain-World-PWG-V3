"""Read-only, digest-bound plant error witnesses; not visual acceptance.
Attach ordered floor-target/contact rows by same player/native/render receipt.
"""
import argparse, collections, hashlib, json, re
from pathlib import Path
ROW=re.compile(r"\b([a-z_]+)=([^\s]+)")
ENGINE=re.compile(r"^\[[^]]+\]\[\s*(\d+)\]")
def values(line,tag):return dict(ROW.findall(line.split(tag,1)[1]))
def observe(root):
    root=Path(root);result=json.loads((root/"result.json").read_bytes());views={}
    for role,receipt in result["role"].items():
        raw=(root/role/"1/UE.log").read_bytes()
        if hashlib.sha256(raw).hexdigest()!=receipt["logSHA256"]:raise ValueError("digest mismatch: "+role)
        pending=[];projections=[];guards=[];stamp=None;current=None;allrows=[]
        for line in raw.decode("utf-8-sig",errors="replace").splitlines():
            if "Command Line:" in line:continue
            eng=ENGINE.search(line)
            if not eng:continue
            if eng[1]!=stamp:
                stamp=eng[1];pending=[];projections=[];guards=[];current=None
            if "GP050_STEP_FLOOR_TARGET " in line:
                r=values(line,"GP050_STEP_FLOOR_TARGET ")
                if r["side"]=="0":pending=[];projections=[];guards=[]
                pending.append(r)
            elif "GP050_STEP_CONTACT_PROJECT " in line:projections.append(values(line,"GP050_STEP_CONTACT_PROJECT "))
            elif "GP050_STEP_FLOOR_GUARD " in line:guards.append(values(line,"GP050_STEP_FLOOR_GUARD "))
            elif "GP050_STEP_RENDER_FRAME " in line:
                r=values(line,"GP050_STEP_RENDER_FRAME ")
                if len(pending)==2 and {t["side"] for t in pending}=={"0","1"} and all(t["frame"]==r["frame"] for t in pending):
                    current=dict(owner=r["player"]+"/"+r["role"],native=r["frame"],targets=pending,projections=projections,guards=guards,contacts={})
                    allrows.append(current)
                else:current=None
                pending=[];projections=[];guards=[]
            elif "GP050_STEP_NATIVE_CONTACT " in line and current:
                r=values(line,"GP050_STEP_NATIVE_CONTACT ")
                if r.get("player","")+"/"+r.get("role","")==current["owner"] and r["frame"]==current["native"]:
                    current["contacts"][r["bone"]]=r
        by=collections.defaultdict(list)
        for row in allrows:
            for t in row["targets"]:
                if t.get("locked")!="1":continue
                foot="foot_l" if t["side"]=="0" else "foot_r"
                c=row["contacts"].get(foot);toe=row["contacts"].get(foot.replace("foot","ball"))
                if not c or c["hit"]!="1" or c["key"]!=t["lock_key"]:continue
                ps=[p for p in row["projections"] if p["side"]==t["side"] and p["native"]==row["native"]]
                gs=[g for g in row["guards"] if g["side"]==t["side"] and g["native"]==row["native"]]
                by[row["owner"]].append(dict(native=row["native"],side=t["side"],gap=float(c["gap"]),toeGap=float(toe["gap"]) if toe and toe["hit"]=="1" else None,
                    target=t,project=ps[0] if len(ps)==1 else None,guard=gs[0] if len(gs)==1 else None))
        views[role]={owner:dict(samples=len(rows),above10=sum(r["gap"]>10 for r in rows),above20=sum(r["gap"]>20 for r in rows),
            worst=sorted(rows,key=lambda x:x["gap"],reverse=True)[:3]) for owner,rows in by.items()}
    return dict(status="OBSERVATION_ONLY",role=views)
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2))
