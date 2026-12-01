"""Read-only analysis of a completed GP021 reset probe. UIDs are process-local."""
from collections import Counter, defaultdict
from pathlib import Path
import argparse, hashlib, json, re

ap=argparse.ArgumentParser()
ap.add_argument("log",type=Path)
ap.add_argument("--out",type=Path)
a=ap.parse_args()
rows=defaultdict(list)
ahead=[]
counts=Counter()
last_generate={}
pairs=defaultdict(list)
h=hashlib.sha256()
for n,raw in enumerate(a.log.open("rb"),1):
    h.update(raw)
    line=raw.decode("utf-8",errors="replace")
    if "RollbackFrame" in line and "AHEAD of PendingFrame" in line:
        ahead.append(dict(line=n,text=line.strip()))
    if "GP020_RESOLVE_FAIL" in line:
        counts["resolve_fail"]+=1
    if "GP021_RESET_PROBE " not in line:
        continue
    body=line.split("GP021_RESET_PROBE ",1)[1]
    head=body.split(" root=(",1)[0]
    row=dict(re.findall(r"(\w+)=([^\s]+)",head))
    row.update(line=n,poses=dict(re.findall(r"(root|updated|start|native|cached|pending_pose|presentation)=\((.*?)\)",body)))
    for k in ("uid","record","mask","pawn_epoch","ready_epoch","captured_pawn_epoch","captured_ready_epoch","frame","view","pending","offset","confirmed","latest_ap","latest_sp","pending_read","presentation_read","seed_epoch","seed_frame"):
        row[k]=int(row[k])
    row["bits"]=[i for i in range(19) if row["mask"] & (1<<i)]
    row["resim"]=bool(row["mask"] & (1<<14))
    uid=row["uid"]; rows[uid].append(row)
    key=(uid,row["frame"],row["resim"])
    if row["phase"]=="generate_enter":
        last_generate[key]=row
    elif row["phase"]=="tick_enter" and key in last_generate:
        g=last_generate[key]
        # Never reuse a generation entry to pair a second tick.
        del last_generate[key]
        pairs[uid].append((g,row))
result=dict(log_sha256=h.hexdigest(),ahead_count=len(ahead),first_ahead=ahead[:3],last_ahead=ahead[-3:],resolve_fail=counts["resolve_fail"],uids=[])
for uid,rs in rows.items():
    ps=pairs[uid]
    def first(pred):
        return next((r for r in rs if pred(r)),None)
    def zero(r): return 9 in r["bits"]
    failures=[r for r in rs if r["phase"]=="resolve_fail"]
    contradictions=[r for r in rs if r["phase"] in ("generate_enter","tick_enter") and all(b in r["bits"] for b in (0,2,9,10,11,18)) and 12 not in r["bits"]]
    result["uids"].append(dict(uid=uid,phases=dict(Counter(r["phase"] for r in rs)),epochs=sorted(set(r["pawn_epoch"] for r in rs)),offsets=sorted(set(r["offset"] for r in rs)),install=first(lambda r:r["phase"]=="install"),first_generate=first(lambda r:r["phase"]=="generate_enter"),first_tick=first(lambda r:r["phase"]=="tick_enter"),first_zero_generate=first(lambda r:r["phase"]=="generate_enter" and zero(r)),first_zero_tick=first(lambda r:r["phase"]=="tick_enter" and zero(r)),first_failure=failures[0] if failures else None,last_failure=failures[-1] if failures else None,first_contradiction=contradictions[0] if contradictions else None,pair_count=len(ps),paired_both_zero=sum(zero(g) and zero(t) for g,t in ps),paired_nonzero_to_zero=sum(not zero(g) and zero(t) for g,t in ps),first_both_zero=next((dict(generate=g,tick=t) for g,t in ps if zero(g) and zero(t)),None),first_nonzero_to_zero=next((dict(generate=g,tick=t) for g,t in ps if not zero(g) and zero(t)),None)))
out=json.dumps(result,indent=2)
if a.out:
    a.out.write_text(out+"\n",encoding="utf-8")
print(out)
