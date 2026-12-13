"""Digest-bound NP11 per-pawn presentation and gait observations, no PASS inference."""
import argparse, collections, hashlib, json, math, re, statistics
from pathlib import Path
ROW=re.compile(r"\b([a-z_]+)=([^\s]+)")
def stats(xs):
    if not xs: return dict(n=0)
    xs=sorted(xs)
    return dict(n=len(xs),median=round(statistics.median(xs),4),p95=round(xs[math.ceil(.95*len(xs))-1],4),max=round(xs[-1],4))
def observe(root):
    root=Path(root)
    result=json.loads((root/"result.json").read_bytes())
    views={}
    for role,receipt in result["role"].items():
        raw=(root/role/"1/UE.log").read_bytes()
        if hashlib.sha256(raw).hexdigest()!=receipt["logSHA256"]:
            raise ValueError(role+" log digest mismatch")
        gait=collections.defaultdict(list);pose=collections.defaultdict(list)
        delta=collections.defaultdict(list);contacts=collections.defaultdict(list);remote=collections.defaultdict(list)
        phase=0
        markers=("GP050_STEP_AUTO_PHASE ","GP050_STEP_GAIT_INTENT ","GP050_STEP_RENDER_FRAME ","GP050_STEP_FINAL_DELTA ","GP050_STEP_NATIVE_CONTACT ","GP050_STEP_REMOTE_PRESENT ")
        for line in raw.decode("utf-8-sig",errors="replace").splitlines():
            if "Command Line:" in line: continue
            for marker in markers:
                if marker not in line:continue
                row=dict(ROW.findall(line.split(marker,1)[1]))
                if marker==markers[0]:
                    phase=int(row["phase"]);break
                if "player" not in row:break # CP128 aggregate rows are ambiguous
                if marker==markers[1]:
                    # Only local authority uses the local phase marker; the
                    # other player's gait is reported without a false phase.
                    local=int(row["local"])==1
                    if int(row["active"]):gait[(row["player"],phase if local else -1)].append(row)
                elif marker==markers[2]:pose[(row["player"],row["role"])].append(row)
                elif marker==markers[3] and row.get("active")=="1":delta[(row["player"],row["role"])].append(row)
                elif marker==markers[4]:contacts[(row["player"],row["role"],row["bone"])].append(row)
                elif marker==markers[5]:remote[row["player"]].append(row)
                break
        views[role]=dict(
            gait={f"{k[0]}/{k[1]}":dict(samples=len(v),requested=stats([abs(float(r["requested"])) for r in v]),target=stats([abs(float(r["target"])) for r in v]),actual=stats([abs(float(r["vx"])) for r in v]),planRows=sum(int(r["plan"])>0 for r in v),flatActual=stats([abs(float(r["vx"])) for r in v if r["plan"]=="0"]),cap=stats([float(r["cap_cm"]) for r in v if r["plan"]!="0"])) for k,v in gait.items()},
            rendered={f"{k[0]}/{k[1]}":dict(samples=len(v),nativeFrames=len({r["frame"] for r in v}),readbackError=stats([float(r["error"]) for r in v])) for k,v in pose.items()},
            activeFinalDelta={f"{k[0]}/{k[1]}":dict(samples=len(v),deg=stats([float(r["max_deg"]) for r in v]),cm=stats([float(r["max_cm"]) for r in v]),over45=sum(float(r["max_deg"])>45 for r in v),over10cm=sum(float(r["max_cm"])>10 for r in v)) for k,v in delta.items()},
            contact={f"{k[0]}/{k[1]}/{k[2]}":dict(samples=len(v),hits=sum(int(r["hit"]) for r in v),gap=stats([float(r["gap"]) for r in v if r["hit"]=="1"]),absGap=stats([abs(float(r["gap"])) for r in v if r["hit"]=="1"])) for k,v in contacts.items()},
            remoteRead={k:dict(samples=len(v),nativeFrames=len({r["frame"] for r in v}),renderFrames=len({r["render"] for r in v})) for k,v in remote.items()})
    return dict(status="OBSERVATION_ONLY",run=root.parent.parent.name,runnerStatus=result["status"],role=views,
      limitations=["Rendered samples do not establish continuous natural animation.", "Readback and floor gaps are not actual contact load.", "Remote gait phase not inferred from the host phase."])
if __name__=="__main__":
    a=argparse.ArgumentParser();a.add_argument("roles");print(json.dumps(observe(a.parse_args().roles),indent=2,allow_nan=False))
