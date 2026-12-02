#!/usr/bin/env python3
"""CP83: read-only CP82 pilot log analysis; never launches UE or declares H2 accepted.
Python 3.10 standard library. Supply original separate host/client UE logs and
identity/epoch/body keys independently observed by the Tester harness.
"""
import argparse
import hashlib
import json
import math
import re
from pathlib import Path

MARKER = re.compile(r"\b(J3H_NP_ARCHIVE|J3H_NP_SERIALIZE_REFUSED|J3_NP_DESERIALIZED|J3_NP_RECEIPT_TX|J3H_READY|J3H_CLIENT_AGREEMENT|J3H_FINALIZED|J3H_HOST_SOLVER|J3H_CLIENT_PREDICT|J3H_HOST_PRESENT|J3H_CLIENT_PRESENT|J3_SERVER_CONTENT|J3_CLIENT_CONTENT|J3_SERVER_CLIENT_INSTALLED|J3_CLIENT_INSTALLED|J3_CUTOVER_NP_ALIGNED|GP020D32_DOMAIN_ORIGIN|GP020D32_COMMIT|GP020D32_PAIR)\s+(.*)")
KV = re.compile(r"([a-zA-Z_][a-zA-Z_0-9]*)=([^\s]+)")
POS = ("rod_x", "rod_z", "rod_a", "bob_x", "bob_z", "bob_a")
LIMIT = 256 * 1024 * 1024

def require(ok, message):
    if not ok:
        raise ValueError(message)

def read_log(path):
    path = Path(path)
    require(path.is_file() and 0 < path.stat().st_size <= LIMIT, "missing/empty/oversized log: " + str(path))
    data = path.read_bytes()
    # UE can emit UTF-8 or UTF-16 BOM; do not silently ignore malformed input.
    encoding = "utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig"
    return data.decode(encoding), hashlib.sha256(data).hexdigest()

COMPACT_TAGS = frozenset(('J3H_NP_ARCHIVE','J3H_NP_SERIALIZE_REFUSED','J3_NP_DESERIALIZED','J3_NP_RECEIPT_TX'))

def events(text, compact_np5=False):
    out = {}
    for n, line in enumerate(text.splitlines(), 1):
        m = MARKER.search(line)
        if not m:
            continue
        tag, tail = m.groups()
        # Ignore quoted launch command / harness echo. Require actual UE category.
        if tag in COMPACT_TAGS and not compact_np5:
            continue
        severity = r"(?:Warning:\s*)?" if tag == "J3H_NP_SERIALIZE_REFUSED" else r"(?:Display:\s*)?"
        if not re.search(r"\bLog(?:GP020C|PWGv3Physics2D|Temp):\s*" + severity + "$", line[:m.start()]):
            continue
        pairs = KV.findall(tail)
        require(len(pairs) == len(dict(pairs)), f"duplicate key {tag} line {n}")
        out.setdefault(tag, []).append((n, dict(pairs)))
    return out

def integer(d, k, lo=0):
    v = d.get(k, "")
    require(re.fullmatch(r"-?\d+", v) is not None, f"invalid/missing {k}")
    x = int(v)
    require(lo <= x <= 2**64 - 1, f"out of range {k}")
    return x

def number(d, k):
    try:
        x = float(d[k])
    except (ValueError, KeyError):
        raise ValueError(f"invalid/missing {k}") from None
    require(math.isfinite(x), "nonfinite " + k)
    return x

def unique(rows, key, value, label):
    result = {}
    duplicates = 0
    for line, row in rows:
        k, v = key(row), value(row)
        if k in result:
            require(result[k][0] == v, f"conflicting duplicate {label} {k} line {line}")
            duplicates += 1
        else:
            result[k] = (v, line)
    return result, duplicates

def stats(values):
    if not values:
        return None
    xs = sorted(values)
    return {"count": len(xs), "min": xs[0], "p95_nearest_rank": xs[math.ceil(.95 * len(xs))-1], "max": xs[-1]}

def angular(a,b):
    return abs(math.remainder(a-b, 2*math.pi))

def compact_archive(H, C, epoch, client_key):
    """R03 evidence inventory only: no wire receipt, causality or gameplay verdict.

    Archives can be invoked repeatedly or for different recipients. Match the
    complete logged stamp, not timestamps, frame alone or aggregate counts.
    Save/load records do not establish packet identity or actual delivery.
    """
    def collect(e, role):
        saves, loads, refusals, decoded = [], [], [], []
        for n, d in e.get("J3H_NP_ARCHIVE", []):
            if integer(d, "epoch") != epoch:
                continue
            loading = integer(d, "loading")
            raw, packed = integer(d, "raw", 180), integer(d, "packed", 1)
            require(loading in (0, 1) and integer(d, "codec") == 1
                    and raw <= 65535 and packed <= 65535
                    and packed <= raw + (raw + 127)//128,
                    "invalid compact archive marker line " + str(n))
            row = {"line": n, "epoch": epoch, "frame": integer(d, "frame", 1),
                   "geometry": integer(d, "geometry", 1), "own": integer(d, "own", 1),
                   "raw": raw, "packed": packed, "codec": 1}
            (loads if loading else saves).append(row)
        for n, d in e.get("J3H_NP_SERIALIZE_REFUSED", []):
            # Early refusal can precede a valid epoch or stamp. Preserve it,
            # even if it is not attributable to the selected epoch.
            stage = d.get("stage", "")
            require(re.fullmatch(r"[a-z_]+", stage) is not None, "invalid refusal stage")
            loading, ar_error = integer(d, "loading"), integer(d, "ar_error")
            require(loading in (0, 1) and ar_error in (0, 1), "invalid refusal flags")
            refusals.append({"line": n, "stage": stage, "loading": loading,
                             "epoch": integer(d, "epoch", -1), "frame": integer(d, "frame", -1),
                             "own": integer(d, "own", -1), "ar_error": ar_error})
        for n,d in e.get("J3_NP_DESERIALIZED", []):
            if integer(d, "epoch") == epoch:
                decoded.append({"line": n, "epoch": epoch, "frame": integer(d, "frame", 1),
                                "geometry": integer(d, "geometry", 1), "own": integer(d, "own", 1),
                                "raw": integer(d, "bytes", 1)})
        def summary(rows):
            return {"count": len(rows), "first": rows[0] if rows else None,
                    "max_raw": max((x["raw"] for x in rows), default=None),
                    "max_packed": max((x["packed"] for x in rows), default=None)}
        return saves, loads, decoded, {"role": role, "save": summary(saves),
                                        "load": summary(loads), "refusals": refusals}
    hs, hl, hd, h = collect(H, "host")
    cs, cl, cd, c = collect(C, "client")
    def stamp(x):
        return tuple(x[k] for k in ("epoch", "frame", "geometry", "own", "raw", "packed", "codec"))
    host_stamps = {stamp(x) for x in hs if x["own"] == client_key}
    client_loads = [x for x in cl if x["own"] == client_key]
    matches = [x for x in client_loads if stamp(x) in host_stamps]
    # Successful compact load and legacy-named deserialize marker are emitted
    # consecutively by the same R03 branch. Require local order and exact stamp.
    def decoded_stamp(x):
        return tuple(x[k] for k in ("epoch", "frame", "geometry", "own", "raw"))
    decoded_pairs = {(decoded_stamp(x), x["line"]) for x in cd}
    confirmed = [x for x in matches if (decoded_stamp(x), x["line"]+1) in decoded_pairs]
    # Receipt is an observed new revision, not one marker per packet. Require
    # a post-load tx1 receipt at the exact common frame. Alignment can occur
    # later on another actually decoded frame of that same transaction.
    receipt = [(n, integer(d,"frame",1)) for n,d in C.get("J3_NP_RECEIPT_TX", [])
               if integer(d,"tx")==1]
    align = [(n, integer(d,"frame",1)) for n,d in C.get("J3_CUTOVER_NP_ALIGNED", [])
             if integer(d,"tx")==1]
    # Use earliest local decode for each frame to avoid quadratic matching.
    first_decode = {}
    for x in confirmed:
        first_decode.setdefault(x["frame"], x["line"]+1)
    receipt_matches = [(n,f) for n,f in receipt if first_decode.get(f,n)<n]
    first_receipt_line = min((n for n,_ in receipt_matches), default=None)
    align_matches = [(n,f) for n,f in align if first_receipt_line is not None
                     and first_receipt_line<n and first_decode.get(f,n)<n]
    def first_marker(rows):
        return {"line":rows[0][0],"frame":rows[0][1],"tx":1} if rows else None
    if not host_stamps:
        region = "NO_HOST_SAVE_FOR_CLIENT"
    elif not client_loads:
        region = "NO_CLIENT_LOAD"
    elif not matches:
        region = "NO_EXACT_ARCHIVE_STAMP_MATCH"
    elif not confirmed:
        region = "NO_ADJACENT_DESERIALIZED_MARKER"
    elif not receipt_matches:
        region = "LOAD_OBSERVED_RECEIPT_MISSING"
    elif not align_matches:
        region = "RECEIPT_OBSERVED_ALIGNMENT_MISSING"
    else:
        region = "ARCHIVE_RECEIPT_ALIGNMENT_MARKERS_OBSERVED"
    return {"region": region, "host": h, "client": c,
            "unique_host_client_key_stamps": len(host_stamps),
            "client_own_load_count": len(client_loads),
            "matched_load_count": len(matches),
            "unique_matched_stamps": len({stamp(x) for x in matches}),
            "first_matched_load": matches[0] if matches else None,
            "adjacent_deserialized_count": len(confirmed),
            "first_adjacent_deserialized": confirmed[0] if confirmed else None,
            "receipt_tx1_count": len(receipt),
            "first_receipt_tx1": first_marker(receipt),
            "first_matched_receipt": first_marker(receipt_matches),
            "align_tx1_count": len(align),
            "first_alignment_tx1": first_marker(align),
            "first_matched_alignment": first_marker(align_matches),
            "limitations": ["Archive markers are not packet/bunch size or delivery proof.",
                            "Repeated serializer calls are not unique network packets.",
                            "Adjacency is a conservative evidence check; interleaved logs may need manual review.",
                            "No matching marker is not proof of no serializer attempt.",
                            "Refusals before epoch attribution are retained; inspect role, line and stage.",
                            "R03 H01 still requires actual independent AP receipt, alignment and forward commits."]}


def analyze(host_text, client_text, epoch, host_player, client_player, host_key, client_key, windows=(), compact_np5=False):
    require(epoch > 0 and host_player > 0 and client_player > 0 and host_player != client_player,
            "independent epoch and distinct actual player IDs required")
    require({host_key,client_key} == {1,2}, "CP82 exact capsule keys must be 1,2")
    require(host_text != client_text, "host/client logs must differ")
    H,C = events(host_text,compact_np5),events(client_text,compact_np5)
    def matching(e,tag,fields):
        return [(n,d) for n,d in e.get(tag,[]) if all(integer(d,k)==v for k,v in fields.items())]
    ready = matching(H,"J3H_READY",{"epoch":epoch,"player":client_player,"protocol":5})
    agree = matching(C,"J3H_CLIENT_AGREEMENT",{"epoch":epoch,"player":client_player,"protocol":5})
    finalized = matching(H,"J3H_FINALIZED",{"epoch":epoch})
    origins = matching(H,"GP020D32_DOMAIN_ORIGIN",{"epoch":epoch})
    require(len(finalized)<=1 and len(origins)<=1,"multiple epoch start/finalize events; use one exact run")
    origin = integer(origins[0][1],"first_native") if origins else None
    final_frame = integer(finalized[0][1],"frame",1) if finalized else None
    def digest(e,tag):
        ds = set()
        for _,d in e.get(tag,[]):
            if integer(d,"tx")==1:
                x = d.get("digest","")
                require(re.fullmatch("[0-9a-fA-F]{64}",x) is not None,"bad digest " + tag)
                ds.add(x.lower())
        require(len(ds)<=1,"conflicting initial digest " + tag)
        return next(iter(ds),None)
    hd,cd = digest(H,"J3_SERVER_CONTENT"),digest(C,"J3_CLIENT_CONTENT")
    hi = matching(H,"J3_SERVER_CLIENT_INSTALLED",{"player":client_player,"tx":1})
    ci = matching(C,"J3_CLIENT_INSTALLED",{"tx":1})
    al = matching(C,"J3_CUTOVER_NP_ALIGNED",{"tx":1})
    same_serial = bool(hi and ci and integer(hi[-1][1],"serial",1)==integer(ci[-1][1],"serial",1))
    order = bool(ready and finalized and hi and ready[0][0]<finalized[0][0]<hi[0][0]
                 and agree and ci and al and agree[0][0]<ci[0][0]<al[0][0])
    def collect(e,tag,authority):
        rows = [(n,d) for n,d in e.get(tag,[]) if integer(d,"epoch")==epoch]
        return unique(rows,lambda d:integer(d,"frame",1),
                      lambda d:tuple(number(d,k) for k in POS + (("hinge_a_cm","hinge_b_cm") if authority else ())),
                      tag)
    hs,hdp = collect(H,"J3H_HOST_SOLVER",True)
    cs,cdp = collect(C,"J3H_CLIENT_PREDICT",False)
    def commits(e,player,role):
        rows=[]
        for n,d in e.get("GP020D32_COMMIT",[]):
            if integer(d,"player_id",-1)!=player or integer(d,"role")!=role or integer(d,"resim")!=0:
                continue
            if integer(d,"seed_epoch",-1)!=epoch:
                continue
            f=integer(d,"seed_frame",1)
            native=integer(d,"native_frame")
            if origin is not None and native!=origin+f-1:
                # Do not silently pair an off-clock sample.
                continue
            rows.append((n,d))
        return unique(rows,lambda d:integer(d,"seed_frame",1),
                      lambda d:tuple(number(d,k) for k in ("x","y","z","vx","vz")),"native commit")
    # UE ENetRole ROLE_Authority=3, ROLE_AutonomousProxy=2.
    hc,hdup = commits(H,client_player,3)
    cc,cdup = commits(C,client_player,2)
    own,odup = commits(H,host_player,3)
    matched = sorted(hs.keys() & cs.keys() & hc.keys() & cc.keys())
    if final_frame is not None:
        matched=[f for f in matched if f>=final_frame]
    if origin is None or final_frame is None:
        matched=[]
    else:
        # A predicted sample is emitted before A::Commit. Require a later
        # exact actual commit in the same log; never accept receipt-only data.
        matched=[f for f in matched if cs[f][1]<cc[f][1] and hs[f][1]<hc[f][1]]
    pairs=[]
    for f in matched:
        a,b=hs[f][0],cs[f][0]
        u,v=hc[f][0],cc[f][0]
        pairs.append({"frame":f,"host_line":hs[f][1],"client_line":cs[f][1],
                      "host_commit_line":hc[f][1],"client_commit_line":cc[f][1],
                      "rod_cm":math.hypot(a[0]-b[0],a[1]-b[1]),"rod_rad":angular(a[2],b[2]),
                      "bob_cm":math.hypot(a[3]-b[3],a[4]-b[4]),"bob_rad":angular(a[5],b[5]),
                      "capsule_cm":math.dist(u[:3],v[:3]),"hinge_a_cm":abs(a[6]),"hinge_b_cm":abs(a[7])})
    contacts=[]
    for n,d in H.get("GP020D32_PAIR",[]):
        if integer(d,"epoch")!=epoch:
            continue
        f,a,b=integer(d,"frame",1),integer(d,"a",1),integer(d,"b",1)
        if not ({a,b}&{host_key,client_key} and {a,b}&{11,12}):
            continue
        points=integer(d,"points")
        impulse=number(d,"impulse_ns")
        if points and abs(impulse)>0:
            contacts.append({"frame":f,"line":n,"capsule":a if a in (1,2) else b,
                             "body":b if a in (1,2) else a,"points":points,
                             "impulse_ns":impulse,"min_sep_cm":number(d,"min_sep_cm")})
    windows_out=[]
    for name,start,end in windows:
        require(name in ("host","client") and 0<start<=end,"invalid independently observed action window")
        cap=host_key if name=="host" else client_key
        motion=own if name=="host" else cc
        motion_frames=sorted(f for f in motion if start<=f<=end)
        body_frames=sorted(f for f in hs if start<=f<=end)
        relevant=[x for x in contacts if x["capsule"]==cap and start<=x["frame"]<=end]
        window_pairs=[x for x in pairs if start<=x["frame"]<=end]
        def displacement(table,frames,offset):
            if len(frames)<2:
                return None
            initial=table[frames[0]][0]
            return max(math.hypot(table[f][0][offset]-initial[offset],table[f][0][offset+1]-initial[offset+1]) for f in frames)
        windows_out.append({"role":name,"start":start,"end":end,
            "contact_frames":len({x["frame"] for x in relevant}),"contacts":relevant,
            "paired_frames":len(window_pairs),"capsule_xz_excursion_cm":(max(math.hypot(motion[f][0][0]-motion[motion_frames[0]][0][0],motion[f][0][2]-motion[motion_frames[0]][0][2]) for f in motion_frames) if len(motion_frames)>=2 else None),
            "payload_excursion_cm":displacement(hs,body_frames,3)})
    # A report is an evidence inventory, never a gameplay/visual/security verdict.
    return {"compact_np5": compact_archive(H,C,epoch,client_key) if compact_np5 else None,
            "status":"MEASURED_SCOPED" if order and hd and hd==cd and same_serial and len(pairs)>=10 else "PARTIAL_EVIDENCE",
            "epoch":epoch,"host_player":host_player,"client_player":client_player,
            "native_origin":origin,"finalized_frame":final_frame,
            "startup":{"ready":bool(ready),"independent_agreement":bool(agree),"same_digest":bool(hd and hd==cd),
                       "host_digest":hd,"client_digest":cd,"same_install_serial":same_serial,"observed_local_order":order,
                       "np_aligned":bool(al)},
            "sample_counts":{"host_solver":len(hs),"client_prediction":len(cs),"host_authority_commits":len(hc),
                             "client_autonomous_commits":len(cc),"host_local_commits":len(own),
                             "exact_paired_frames":len(pairs),"identical_duplicates_not_counted":hdp+cdp+hdup+cdup+odup},
            "metrics":{k:stats([x[k] for x in pairs]) for k in ("rod_cm","rod_rad","bob_cm","bob_rad","capsule_cm","hinge_a_cm","hinge_b_cm")},
            "pairs":pairs,"actual_contact_samples":contacts,"action_windows":windows_out,
            "limitations":["External Tester must independently validate actual run/PIDs/DLL/role/body mapping and input windows.",
                           "No visual, gameplay, causality, grip/support, authentication, or SLA acceptance inferred.",
                           "Actual committed paired frames only; no nearest-time pairing or interpolation."]}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--host",required=True);p.add_argument("--client",required=True)
    for k in ("epoch","host-player","client-player","host-key","client-key"):
        p.add_argument("--"+k,required=True,type=int)
    p.add_argument("--action-window",action="append",nargs=3,metavar=("ROLE","FIRST","LAST"),default=[])
    p.add_argument("--compact-np5",action="store_true",help="Inventory R03 NP5 archive markers; does not change gameplay verdict")
    a=p.parse_args()
    try:
        h,hh=read_log(a.host);c,ch=read_log(a.client)
        r=analyze(h,c,a.epoch,a.host_player,a.client_player,a.host_key,a.client_key,
                  [(x,int(y),int(z)) for x,y,z in a.action_window],compact_np5=a.compact_np5)
        r["inputs"]={"host_sha256":hh,"client_sha256":ch}
        print(json.dumps(r,indent=2,allow_nan=False))
        return 0 if r["status"]=="MEASURED_SCOPED" else 2
    except (ValueError,OSError) as exc:
        print(json.dumps({"status":"INVALID_EVIDENCE","error":str(exc)}))
        return 1
if __name__=="__main__":
    raise SystemExit(main())
