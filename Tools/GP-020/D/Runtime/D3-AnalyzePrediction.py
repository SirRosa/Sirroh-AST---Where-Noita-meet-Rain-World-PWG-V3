"""Read-only scoped D32 runtime analysis: no trace-size/network extrapolation."""
import argparse, json, math, re, statistics
from pathlib import Path
ap=argparse.ArgumentParser()
ap.add_argument("--run-root",type=Path,required=True)
ap.add_argument("--attempt",type=int,default=1)
a=ap.parse_args()
root=a.run_root
probe=root/"GP-010-F"/("regression-mp-"+str(a.attempt))
def quant(v):
    if not v:return {"n":0}
    v=sorted(v)
    def pct(p):return round(v[math.ceil(p*len(v))-1],4)
    return dict(n=len(v),p50=pct(.5),p95=pct(.95),p99=pct(.99),maximum=round(v[-1],4))
def d(s):return s["state"]["dynamic2d"]
def xyz(x,p=""):return tuple(x[p+k] for k in ("x","y","z"))
def roots(d):return {r["player_id"]:r for r in d["actual_roots"]}
def epoch(d):
    e={x["world_epoch"] for x in d["objects"]}
    return next(iter(e)) if len(e)==1 else None
phases={}
all_steps={}
for file in sorted(probe.glob("*.jsonl")):
    if file.name=="events.jsonl" or "recovery" in file.name:continue
    values={k:[] for k in ("sample_skew_ms","sp_root_error_cm","sp_visual_error_cm","sp_age_ticks","ap_root_error_cm","ap_visual_error_cm","ap_lead_ticks")}
    seen=set()
    steps={}
    for line in file.open(encoding="utf-8"):
        row=json.loads(line)
        if "h" not in row or "c" not in row:continue
        h,c=d(row["h"]),d(row["c"])
        if not (h.get("active") and c.get("active")) or epoch(h)!=epoch(c):continue
        seq=h["sequence"];key=(epoch(h),seq)
        steps[key]=h["step_us"];all_steps[key]=h["step_us"]
        sk=abs(h["np_observation_monotonic_s"]-c["np_observation_monotonic_s"])*1000
        pair=(row["h"]["seq"],row["c"]["seq"])
        if pair in seen or sk>50:continue
        seen.add(pair);values["sample_skew_ms"].append(sk)
        hr,cr=roots(h),roots(c)
        for pid,x in hr.items():
            y=cr.get(pid)
            if not y or x["role"]!=3 or y["role"] not in (1,2):continue
            label="sp" if y["role"]==1 else "ap"
            values[label+"_root_error_cm"].append(math.dist(xyz(x),xyz(y)))
            values[label+"_visual_error_cm"].append(math.dist(xyz(x,"visual_"),xyz(y,"visual_")))
            hs=x.get("np_pending_sync",{});cs=y.get("np_presentation_sync",{})
            if hs.get("seed_epoch")==cs.get("seed_epoch")==epoch(h) and "seed_world_frame" in hs and "seed_world_frame" in cs:
                lag=hs["seed_world_frame"]-cs["seed_world_frame"]
                values["sp_age_ticks" if label=="sp" else "ap_lead_ticks"].append(lag if label=="sp" else -lag)
    if steps:
        phases[file.stem]={"authority_domain_step_us":quant(list(steps.values())),**{k:quant(v) for k,v in values.items()}}
log=root/"GP-010-B"/"roles"/"client"/str(a.attempt)/"UE.log"
cache=[]
rollbacks=[]
cold=[]
for line in log.open(encoding="utf-8",errors="replace"):
    if "GP020D32_PREDICT_CACHE " in line:
        x={k:int(v) for k,v in re.findall(r"(\w+)=(-?\d+)",line.split("GP020D32_PREDICT_CACHE ",1)[1])}
        cache.append(x)
    elif "GP020_ROLLBACK " in line:
        x={k:float(v) for k,v in re.findall(r"(\w+)=(-?\d+(?:\.\d+)?)",line.split("GP020_ROLLBACK ",1)[1])}
        rollbacks.append(x)
    elif "GP020D32_COMMIT " in line and "role=2 " in line:
        x={k:float(v) for k,v in re.findall(r"(\w+)=(-?\d+(?:\.\d+)?)",line.split("GP020D32_COMMIT ",1)[1])}
        cold.append(x)
epochs={}
for e in sorted({x["epoch"] for x in cache}):
    c=[x for x in cache if x["epoch"]==e]
    commits=[x for x in cold if x.get("seed_epoch")==e]
    epochs[e]=dict(cache_first=c[0],cache_last=c[-1],cache_samples=len(c),
        counter_resets=sum(b["steps"]<a["steps"] for a,b in zip(c,c[1:])),
        ap_commit_rows=len(commits),resim_rows=sum(x.get("resim")==1 for x in commits),
        cold_commit_rows=sum(x.get("cold")==1 for x in commits),
        ap_resolve_us=quant([x["resolve_us"] for x in commits if "resolve_us" in x]))
print(json.dumps(dict(authority_domain_step_us=quant(list(all_steps.values())),
    phases=phases,client_epochs=epochs,rollback_log_rows=len(rollbacks),
    matched_rollback_rows=sum(x.get("matched")==1 for x in rollbacks),
    matched_rollback_error_cm=quant([x["error_cm"] for x in rollbacks if x.get("matched")==1 and "error_cm" in x]),
    limitations=["authority step includes StepDomain validation/solver/telemetry, excludes actor Publish, replication and render",
    "samples are sparse bridge observations, not all ticks; same-sequence duplicates discarded",
    "paired roots and visual components sampled within 50 ms, not exact-frame prediction error",
    "seed frame age measured relative to authority observation, not RTT",
    "AP resolve_us is per-mover resolve, not entire client domain pipeline",
    "actual wire bytes NOT_MEASURED"]),indent=2))
