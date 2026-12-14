"""Verify actual CP141 screenshot-processed receipts and build inspection sheets.
No acceptance inference. Files remain in the isolated run; no source or saves changed.
"""
import argparse, collections, hashlib, json, math, re, statistics
from pathlib import Path
ROW=re.compile(r"\b([a-z_]+)=([^\s]+)")
NAME=re.compile(r"phase-(\d\d)-temporal-(local|remote)-(\d\d)\.png")
def sha(data):return hashlib.sha256(data).hexdigest()
def obs(root):
    root=Path(root).resolve()
    paired=root/"result.json"
    single=root/"standalone/1/result.json"
    if paired.is_file() and not single.is_file():
        roles=json.loads(paired.read_bytes())["role"]
        if set(roles)!={"host","client"}:raise ValueError("not a completed paired receipt")
    elif single.is_file() and not paired.is_file():
        roles={"standalone":json.loads(single.read_bytes())}
    else:raise ValueError("ambiguous or missing run receipt")
    all_roles={}
    for role,receipt in roles.items():
        folder=root/role/"1"; raw=(folder/"UE.log").read_bytes()
        if sha(raw)!=receipt["logSHA256"]:raise ValueError(role+" log mismatch")
        saved=folder/"Saved/ChatGPT/StepCourseAuto"
        deltas={};draws=[];errors=[]
        for line in raw.decode("utf-8-sig",errors="replace").splitlines():
            if "Command Line:" in line:continue
            if "GP050_STEP_FINAL_DELTA " in line:
                r=dict(ROW.findall(line.split("GP050_STEP_FINAL_DELTA ",1)[1]))
                if all(k in r for k in ("render","player","role")):
                    key=(int(r["render"]),r["player"],r["role"])
                    if key in deltas: deltas[key]=None
                    else:deltas[key]=r
            elif "GP050_STEP_TEMPORAL_DRAW " in line:
                r=dict(ROW.findall(line.split("GP050_STEP_TEMPORAL_DRAW ",1)[1]))
                path=Path(r["file"]).resolve(); match=NAME.fullmatch(path.name)
                if path.parent!=saved.resolve() or not match or r["saved"]!="1" or not path.is_file():
                    errors.append("missing/outside capture "+r["file"]);continue
                phase,kind,index=match.groups()
                if int(phase)!=int(r["phase"]) or int(index)!=int(r["index"]):
                    errors.append("name/receipt mismatch "+path.name);continue
                if int(r["draw"])<int(r["request"]) or int(r["draw"])-int(r["request"])>4 or int(r["player"])<=0 or int(r["generation"])<=0:
                    errors.append("bad draw identity "+path.name);continue
                expected=3 if role in ("host","standalone") else (1 if kind=="remote" else 2)
                if int(r["role"])!=expected or (role in ("host","standalone") and kind!="local"):
                    errors.append("bad subject "+path.name);continue
                import PIL.Image
                with PIL.Image.open(path) as im:
                    if im.size!=(1280,720):errors.append("unexpected dimensions "+path.name);continue
                    im.verify()
                draws.append(dict(file=path.name,sha256=sha(path.read_bytes()),phase=int(phase),kind=kind,index=int(index),
                    draw=int(r["draw"]),request=int(r["request"]),time=float(r["time"]),player=r["player"],generation=r["generation"],role=r["role"],
                    x=float(r["x"]),z=float(r["z"]),vx=float(r["vx"])))
        series=collections.defaultdict(list); seen=set()
        for d in draws:
            if d["file"] in seen:errors.append("duplicate file "+d["file"]);continue
            seen.add(d["file"])
            p=deltas.get((d["draw"],d["player"],d["role"]))
            if p is not None:d.update(native=p["native"],active=int(p["active"]),delta_deg=float(p["max_deg"]),delta_cm=float(p["max_cm"]))
            series[(d["phase"],d["kind"])].append(d)
        summaries={}
        for (phase,kind),rows in sorted(series.items()):
            rows.sort(key=lambda d:d["index"])
            gaps=[b["time"]-a["time"] for a,b in zip(rows,rows[1:])]
            direction=(-1 if phase in (3,7) else 1) if role in ("host","standalone") or kind=="remote" else (1 if phase in (3,7) else -1)
            forward=(rows[-1]["x"]-rows[0]["x"])*direction
            complete=len(rows)==8 and [r["index"] for r in rows]==list(range(8)) and len({(r["player"],r["generation"],r["role"]) for r in rows})==1 and all(b["draw"]>a["draw"] for a,b in zip(rows,rows[1:])) and all(0<g<=.5 for g in gaps) and forward>15
            summaries[f"{phase:02d}-{kind}"]=dict(count=len(rows),complete=complete,span_seconds=round(rows[-1]["time"]-rows[0]["time"],4),
                travel_cm=round(forward,3),max_gap_seconds=round(max(gaps,default=0),4),matched_render_rows=sum("active" in r for r in rows),active_rows=sum(r.get("active")==1 for r in rows),frames=rows)
        expected=[f"{p:02d}-local" for p in (3,5,7,9)]+([f"{p:02d}-remote" for p in (3,7)] if role=="client" else [])
        all_roles[role]=dict(series=summaries,errors=errors,missing_or_incomplete=[s for s in expected if not summaries.get(s,{}).get("complete")],
            actual_draws=len(draws))
    return dict(status="OBSERVATION_ONLY",run=root.parent.parent.name,role=all_roles,
        limitations=["Screenshot callback gives processed engine frame, not GPU bone draw identity.",
        "Actual ordered frames, not continuous video. Screenshot capture can alter render/network cadence.",
        "A missing delta row is unobserved, not PASS; natural motion still requires visual inspection."])
def sheets(root,out,report):
    from PIL import Image,ImageDraw
    root=Path(root);out=Path(out);out.mkdir(parents=True,exist_ok=True)
    for role,v in report["role"].items():
        for key,series in v["series"].items():
            rows=series["frames"]
            if not rows:continue
            tilew,tileh=320,240
            sheet=Image.new("RGB",(4*tilew,math.ceil(len(rows)/4)*tileh),(14,14,14));pen=ImageDraw.Draw(sheet)
            for i,r in enumerate(rows):
                p=root/role/"1/Saved/ChatGPT/StepCourseAuto"/r["file"]
                with Image.open(p) as im:
                    # Followed subject is near viewport center; full PNG retained.
                    crop=im.crop((400,270,880,600)).convert("RGB")
                    crop.thumbnail((tilew,tileh-26))
                x=(i%4)*tilew;y=(i//4)*tileh
                sheet.paste(crop,(x+(tilew-crop.width)//2,y))
                pen.text((x+4,y+tileh-24),f"{r['index']} | {r['draw']} | x={r['x']:.1f} | v={r['vx']:.0f}",fill=(235,235,235))
            sheet.save(out/f"{role}-{key}.png")
if __name__=="__main__":
    a=argparse.ArgumentParser();a.add_argument("roles");a.add_argument("--out")
    args=a.parse_args();r=obs(args.roles)
    if args.out:
        sheets(args.roles,args.out,r)
        (Path(args.out)/"temporal-evidence.json").write_text(json.dumps(r,indent=2,allow_nan=False),encoding="utf-8")
    print(json.dumps({role:{k:v for k,v in q.items() if k!="series"}|{"series":{k:{n:v for n,v in s.items() if n!="frames"} for k,s in q["series"].items()}} for role,q in r["role"].items()},indent=2,allow_nan=False))
