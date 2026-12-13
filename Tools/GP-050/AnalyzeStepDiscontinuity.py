from pathlib import Path
import collections,json,math,re,statistics
root=Path("D:/PWGT/20261213-GP050-R3-MAIN7-G/manual-evidence")
out={}
for role in ("host","client"):
    groups=collections.defaultdict(list)
    for line in (root/(role+"-UE.log")).open(encoding="utf-8-sig",errors="replace"):
        if "GP020D32_COMMIT " not in line:continue
        row=dict(re.findall(r"(\w+)=(-?\d+(?:\.\d+)?)",line))
        if row.get("resim")!="0" or row.get("seed_epoch")!="2":continue
        try:
            q={k:float(row[k]) for k in ("native_frame","base_ms","x","z","vx","vz","seed_frame")}
            groups[int(row["player_id"])].append(q)
        except KeyError:continue
    for player,rows in groups.items():
        events=[];consecutive=0
        for a,b in zip(rows,rows[1:]):
            if b["native_frame"]!=a["native_frame"]+1 or b["seed_frame"]!=a["seed_frame"]+1:continue
            consecutive+=1
            dt=1/60
            dz=b["z"]-a["z"];dx=b["x"]-a["x"]
            rz=dz-(a["vz"]+b["vz"])*dt/2;rx=dx-(a["vx"]+b["vx"])*dt/2
            # This detects movement inconsistent with velocity; it does not
            # claim a particular motor or distinguish all physics contacts.
            if rz>3 and dz>3:
                events.append(dict(frame=int(b["native_frame"]),x0=a["x"],z0=a["z"],dx=dx,dz=dz,rx=rx,rz=rz,vx0=a["vx"],vx1=b["vx"],vz0=a["vz"],vz1=b["vz"]))
        speedLoss=[e for e in events if abs(e["vx0"])>=50 and abs(e["vx1"])<.7*abs(e["vx0"])]
        out[f"{role}:{player}"]={"commits":len(rows),"consecutive":consecutive,"upward_discontinuities":len(events),"speed_loss_on_discontinuity":len(speedLoss),"largest":sorted(events,key=lambda e:e["rz"],reverse=True)[:5],"speed_loss_examples":sorted(speedLoss,key=lambda e:abs(e["vx0"])-abs(e["vx1"]),reverse=True)[:5]}
Path("D:/PWG/Docs/Backups/GP050-MAIN7-CP101/trial-g-discontinuities.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
for k,v in out.items():print(k,"consecutive",v["consecutive"],"upward discontinuities",v["upward_discontinuities"],"speed loss",v["speed_loss_on_discontinuity"],"largest",v["largest"][:1],"speed loss example",v["speed_loss_examples"][:1])
