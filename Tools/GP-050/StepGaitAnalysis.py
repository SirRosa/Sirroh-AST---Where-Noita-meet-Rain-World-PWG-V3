"""Read-only same-frame authored vs composed gait witness."""
import argparse, collections, json, re, runpy
from pathlib import Path
def analyze(root):
    root=Path(root)
    a=runpy.run_path(str(Path(__file__).with_name("StepCourseAnalysis.py")))
    course=a["analyze"](root)
    phase=0;rows=collections.defaultdict(list);fields=collections.defaultdict(collections.Counter)
    for l in (root/"UE.log").read_text(encoding="utf-8-sig",errors="replace").splitlines():
        if m:=re.search(r"GP050_STEP_AUTO_PHASE phase=(\d+)",l):phase=int(m[1])
        if "GP050_STEP_GAIT render=" in l:
            d=dict(re.findall(r"([a-z_]+)=([-\d.]+)",l))
            if all(k in d for k in ("base_lean","final_lean","vx","active")):rows[phase].append(d)
        if "GP050_STEP_GAIT_FIELDS render=" in l:
            fields[phase].update(m[0] for m in re.finditer(r"(?<![A-Za-z_])(Gait|MovementMode)=NewEnumerator\d+",l))
    return dict(gait={k:dict(n=len(v),lean=a["summary"]([float(y["base_lean"]) for y in v]),
       active=sum(y["active"]=="1" for y in v),
       max_delta=max(abs(float(y["base_lean"])-float(y["final_lean"])) for y in v),fields=fields[k]) for k,v in rows.items()},
       floor={k:course["floorPose"][k] for k in ("reachLimited","lockedFrames","lockSameSurface","lockAdjacentHorizontal","proxyPenetration")})
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("root");print(json.dumps(analyze(p.parse_args().root),indent=2))
