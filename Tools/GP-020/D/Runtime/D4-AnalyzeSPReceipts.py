"""Read-only comparison against authority commit journal, separate delay from pose integrity.
For presentation, compare actual root to the reported presented native sync state.
For pending sync, compare pose to exact authority seed identity (not wall clock).
The interpolated sync state may legitimately be between frames: its seed is a
discrete metadata choice, not a claim that the fractional pose equals one frame.
"""
import argparse, pathlib, re, json, statistics, math, collections, datetime
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=pathlib.Path,required=True)
ap.add_argument("--run",required=True)
a=ap.parse_args()
p=a.root;f=p.parent/"GP-010"/a.run
def fields(line):return dict(re.findall(r"(\w+)=([-+\w.]+)",line))
def stats(v):
    v=sorted(v)
    return dict(n=len(v),median=statistics.median(v),p95=v[math.ceil(.95*len(v))-1],max=max(v),min=min(v)) if v else {"n":0}
def xyz(x):return [float(x[k]) for k in ("x","y","z")]
commits={};ambiguous=set()
for line in (f/"GP-010-B"/"roles"/"host"/"1"/"UE.log").read_text(encoding="utf-8-sig",errors="replace").splitlines():
    if "GP020D32_COMMIT " not in line:continue
    x=fields(line)
    if x.get("role")!="3" or x.get("resim")!="0" or int(x.get("seed_frame","-1"))<=0:continue
    key=tuple(int(x[k]) for k in ("player_id","seed_epoch","seed_frame"))
    v=xyz(x);native=int(x["native_frame"])
    if key in commits and commits[key]!=(v,native):ambiguous.add(key)
    commits[key]=(v,native)
for k in ambiguous:commits.pop(k,None)
out={"run":a.run,"authority_unique":len(commits),"ambiguous_receipts_excluded":len(ambiguous),"phases":{}}
for label in ("02-before-disconnect","06-host-remote-motion","07-host-release"):
    files=list((f/"GP-010-F").rglob(label+".jsonl"))
    if len(files)!=1:continue
    data=collections.defaultdict(list);count=0;bad=0;missing=0
    for line in files[0].read_text(encoding="utf-8-sig").splitlines():
        row=json.loads(line);c=row["c"]["state"]["dynamic2d"];h=row["h"]["state"]["dynamic2d"]
        n=c.get("np_global",{})
        for x in c.get("actual_roots",[]):
            if x["role"]!=1:continue
            count+=1
            q=x.get("np_pending_sync",{});v=x.get("np_presentation_sync",{})
            if all(k in v for k in ("x","y","z")):
                data["root_to_native_presentation_cm"].append(math.dist(xyz(x),xyz(v)))
                if all(k in x for k in ("visual_x","visual_y","visual_z")):
                    data["visual_xy_to_root_cm"].append(math.hypot(x["visual_x"]-x["x"],x["visual_y"]-x["y"]))
            key=(x["player_id"],q.get("seed_epoch"),q.get("seed_world_frame"))
            if key not in commits or not all(k in q for k in ("x","y","z")):
                missing+=1;continue
            pose,native=commits[key]
            data["pending_to_authority_exact_seed_cm"].append(math.dist(xyz(q),pose))
            view=x.get("np_view_frame",-1)
            data["authority_native_for_pending_minus_view"].append(native-view)
            # Valid presentation identity and bracketing are separate evidence.
            # Do NOT use seed frame as the timestamp of an interpolated pose.
            vk=(x["player_id"],v.get("seed_epoch"),v.get("seed_world_frame"))
            if vk in commits and all(k in v for k in ("x","y","z")):
                data["presentation_to_discrete_seed_cm"].append(math.dist(xyz(v),commits[vk][0]))
            # Check root against envelope of nearby native authoritative poses,
            # when all five exact seed poses exist; not an exact-frame assertion.
            neigh=[commits.get((key[0],key[1],key[2]+i)) for i in range(-2,3)]
            if all(neigh):
                pp=[y[0] for y in neigh];px=xyz(x)
                e=math.sqrt(sum(max(0,min(z[i] for z in pp)-px[i],px[i]-max(z[i] for z in pp))**2 for i in range(3)))
                data["root_outside_nearby_authority_envelope_cm"].append(e)
    out["phases"][label]={"sp_observations":count,"missing_exact_pending_receipts":missing,**{k:stats(v) for k,v in data.items()}}
print(json.dumps(out,indent=2))
