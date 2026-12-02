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

MARKER = re.compile(r"\b(J3_INITIAL_FIELD_PACK|J3_INITIAL_FIELD_UNPACK|J3_SERVER_TRANSFER|J3_FIELD_ENCODE|J3_CUTOVER_PRESENTED|J3H_NP_CONN|J3H_NP_PROXY|J3H_NP_TRACE|J3H_NP_OUTPUT|J3H_NP_TICK|J3H_NP_VIEW|J3H_NP_REP_PROPERTY|J3H_NP_ARCHIVE|J3H_NP_SERIALIZE_REFUSED|J3_NP_DESERIALIZED|J3_NP_RECEIPT_TX|J3H_READY|J3H_CLIENT_AGREEMENT|J3H_FINALIZED|J3H_HOST_SOLVER|J3H_CLIENT_PREDICT|J3H_HOST_PRESENT|J3H_CLIENT_PRESENT|J3_SERVER_CONTENT|J3_CLIENT_CONTENT|J3_SERVER_CLIENT_INSTALLED|J3_CLIENT_INSTALLED|J3_CUTOVER_NP_ALIGNED|GP020D32_DOMAIN_ORIGIN|GP020D32_COMMIT|GP020D32_PAIR)\s+(.*)")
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

SEND_TRACE_TAGS = frozenset(('J3H_NP_TRACE','J3H_NP_OUTPUT','J3H_NP_TICK','J3H_NP_VIEW','J3H_NP_REP_PROPERTY','J3H_NP_CONN','J3H_NP_PROXY','J3_INITIAL_FIELD_PACK','J3_INITIAL_FIELD_UNPACK','J3_SERVER_TRANSFER','J3_FIELD_ENCODE','J3_CUTOVER_PRESENTED'))

def events(text, compact_np5=False, send_trace=False):
    out = {}
    for n, line in enumerate(text.splitlines(), 1):
        m = MARKER.search(line)
        if not m:
            continue
        tag, tail = m.groups()
        # Ignore quoted launch command / harness echo. Require actual UE category.
        if tag in COMPACT_TAGS and not (compact_np5 or send_trace):
            continue
        if tag in SEND_TRACE_TAGS and not send_trace:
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


def connection_inventory(H,C,h,c,first,host_player,client_player,epoch,final_frame):
    """CP100: bounded R05 connection/proxy evidence on the existing GT sample.
    A readiness sample is not a recorded scheduler call. Never equate
    cached pending frame or a bound callback with the actual sent ring slot.
    """
    def brief(xs):
        return {"count":len(xs),"first":xs[0] if xs else None,"last":xs[-1] if xs else None}
    def bit(d,k,unknown=False):
        v=integer(d,k,-1 if unknown else 0)
        require(v in ((-1,0,1) if unknown else (0,1)),"invalid "+k)
        return v
    def i32(d,k):
        v=integer(d,k,-(2**31))
        require(v<=2**31-1,"invalid signed int32 "+k)
        return v
    def collect(e,side):
        ticks=side["ticks"]
        by_sample={}
        for t in ticks:by_sample.setdefault(t["sample"],[]).append(t)
        def local_tick(row):
            ts=by_sample.get(row["sample"],[])
            if len(ts)!=1 or ts[0]["line"]>=row["line"]:return None
            t=ts[0]
            if any(t["line"]<q["line"]<row["line"] for q in ticks):return None
            return t
        conns,proxies=[],[]
        for n,d in e.get("J3H_NP_CONN",[]):
            row={"line":n,"sample":integer(d,"sample",1),"authority":bit(d,"authority"),
                 "count":integer(d,"count"),"present":bit(d,"present"),"state":integer(d,"state",-1),
                 "ready":bit(d,"ready",True),"queued_bits":i32(d,"queued_bits"),
                 "send_buffer_bits":integer(d,"send_buffer_bits",-1),"net_speed":i32(d,"net_speed")}
            require(row["sample"]<=160,"connection sample budget")
            if row["present"]:
                require(row["count"]==1 and row["state"]>=0 and row["ready"]>=0 and row["send_buffer_bits"]>=0,
                        "incoherent present connection")
            else:
                require(all(row[k]==-1 for k in ("state","ready","queued_bits","send_buffer_bits","net_speed")),
                        "missing connection has invented values")
            t=local_tick(row)
            row["tick_line"]=t["line"] if t and t["authority"]==row["authority"] and t["active"] else None
            row["combined_debt_bits"]=row["queued_bits"]+row["send_buffer_bits"] if row["present"] else None
            # A static arithmetic scenario only; no new traffic, rate change,
            # clamped engine dt or alternate congestion controller assumed.
            row["debt_div_rate_seconds"]=max(0,row["combined_debt_bits"])/(8*row["net_speed"]) if row["present"] and row["net_speed"]>0 else None
            conns.append(row)
        for n,d in e.get("J3H_NP_PROXY",[]):
            row={"line":n,"sample":integer(d,"sample",1),"player":integer(d,"player",-1),
                 "role":integer(d,"role"),"remote":integer(d,"remote"),"kind":d.get("kind"),
                 "typed":bit(d,"typed"),"present":bit(d,"present"),"cached":integer(d,"cached",-1),
                 "callback":bit(d,"callback",True),"sim_proxy":bit(d,"sim_proxy",True)}
            require(row["sample"]<=160 and row["kind"] in ("ap","sp"),"invalid proxy kind/sample")
            require(not row["present"] or row["typed"],"untyped proxy present")
            if row["present"]:
                require(row["callback"]>=0 and row["sim_proxy"]>=0,"missing proxy observation")
            else:
                require(all(row[k]==-1 for k in ("cached","callback","sim_proxy")),"absent proxy has invented values")
            t=local_tick(row)
            row["tick_line"]=t["line"] if t and t["active"] else None
            proxies.append(row)
        return {"connections":conns,"proxies":proxies}
    hosts,clients=collect(H,h),collect(C,c)
    ack=[n for n,d in H.get("J3_SERVER_CLIENT_INSTALLED",[]) if integer(d,"player")==client_player
         and integer(d,"tx")==1 and integer(d,"serial")==1]
    # The candidate is the fixed epoch, tx1/serial1 pilot, not reconnect.
    # Require exactly one actual ACK and matching actual finalized context.
    ack_line=ack[0] if len(ack)==1 and final_frame is not None else None
    hcounts={}
    for t in h["ticks"]:hcounts[t["sample"]]=hcounts.get(t["sample"],0)+1
    covered=[]
    for t in h["ticks"]:
        if not (first and ack_line is not None and t["line"]>ack_line and t["line"]>first["line"] and
                t["active"] and t["authority"] and t["pending"]>=first["native"] and hcounts[t["sample"]]==1):
            continue
        conn=[x for x in hosts["connections"] if x["tick_line"]==t["line"]]
        conn=conn[0] if len(conn)==1 and conn[0]["present"] else None
        observed={}
        for kind,player,remote in (("ap",client_player,2),("sp",host_player,1)):
            ps=[x for x in hosts["proxies"] if x["tick_line"]==t["line"] and x["player"]==player
                and x["role"]==3 and x["remote"]==remote and x["kind"]==kind]
            p=ps[0] if len(ps)==1 else None
            vs=[v for v in h["views"] if v["unambiguous_tick_line"]==t["line"] and
                v["player"]==player and v["role"]==3 and v["remote"]==remote and v["kind"]=="pending" and v["selected"]]
            bound=bool(p and p["present"] and p["typed"] and p["callback"]==1 and p["sim_proxy"]==1)
            observed[kind]={"proxy":p,"bound":bound,"pending_selected":len(vs)==1,
                            "cached_reaches_first_output":bool(bound and p["cached"]>=first["native"]),
                            "pending":vs[0] if len(vs)==1 else None}
        covered.append({"tick":t,"connection":conn,**observed})
    paired=[x for x in covered if x["connection"] is not None]
    ready=[x for x in paired if x["connection"]["ready"]==1]
    blocked=[x for x in paired if x["connection"]["ready"]==0]
    debt_blocked=[x for x in blocked if x["connection"]["combined_debt_bits"]>0]
    bound=[x for x in paired if x["ap"]["bound"] and x["sp"]["bound"] and
           x["ap"]["pending_selected"] and x["sp"]["pending_selected"]]
    missing_ready=[x for x in ready if any(y["pending_selected"] and y["proxy"] is not None and not y["bound"] for y in (x["ap"],x["sp"]))]
    stale_ready=[x for x in ready if any(y["pending_selected"] and y["bound"] and not y["cached_reaches_first_output"] for y in (x["ap"],x["sp"]))]
    current_ready=[x for x in ready if all(y["pending_selected"] and y["cached_reaches_first_output"] for y in (x["ap"],x["sp"]))]
    all_blocked=bool(covered and len(covered)==len(debt_blocked))
    # Do not let a single sampled observation assert continuous saturation;
    # every label below is explicitly scoped to samples.
    if not covered:region="NO_MAPPED_POST_ACK_SAMPLES"
    elif not paired:region="NO_UNAMBIGUOUS_POST_ACK_CONNECTION_OBSERVED"
    elif all_blocked:region="ALL_COVERED_CONNECTION_SAMPLES_NOT_READY_POSITIVE_DEBT"
    elif ready and missing_ready:region="READY_SAMPLE_WITH_OBSERVED_PROXY_ABSENT_OR_UNBOUND"
    elif stale_ready:region="READY_SAMPLE_WITH_PROXY_CACHE_BELOW_FIRST_SEED"
    elif current_ready:region="READY_SAMPLE_WITH_BOUND_PROXY_CACHE_REACHING_SEED"
    else:region="MIXED_OR_PARTIAL_READINESS_OBSERVATIONS"
    span=covered[-1]["tick"]["monotonic"]-covered[0]["tick"]["monotonic"] if covered else None
    return {"region":region,"host":hosts,"client":clients,"fixed_pilot_ack_line":ack_line,
            "covered_post_ack":brief(covered),"paired_connection":brief(paired),
            "ready":brief(ready),"not_ready":brief(blocked),"not_ready_positive_debt":brief(debt_blocked),
            "both_expected_proxies_bound_and_pending":brief(bound),
            "ready_observed_unbound":brief(missing_ready),"ready_observed_stale_cache":brief(stale_ready),
            "ready_observed_current_cache":brief(current_ready),"all_covered_not_ready_positive_debt":all_blocked,
            "covered_sample_span_seconds":span if span is not None and span>=0 else None,
            "debt_bits":stats([x["connection"]["combined_debt_bits"] for x in paired]),
            "observed_net_speed":stats([x["connection"]["net_speed"] for x in paired]),
            "limitations":["Read-only actor-tick samples, not actual scheduler calls; no continuous readiness proof.",
                "Signed queue debt and buffer bits are not wire occupancy. Const readiness may use an alternate congestion controller.",
                "Debt divided by sampled rate is arithmetic, not measured drain time or a prediction.",
                "Only uniquely associated same-world samples and exact pilot role/player; no cross-process time matching.",
                "CachedPendingFrame and bound callbacks do not prove selected native ring slot or actual NetSerialize dispatch.",
                "No transport causality, gameplay acceptance or policy change inferred."]}

def send_trace_inventory(H,C,epoch,host_player,client_player,host_key,client_key,origin,final_frame):
    """CP97: actual R04 sampled observations, not a proof of native NetSend.
    Archive counters are process-local and direction-local. Load entry
    values predate deserialization. Never pair cross-process sequence IDs.
    """
    identities={host_player:host_key,client_player:client_key}
    def bit(d,k):
        v=integer(d,k)
        require(v in (0,1),"invalid bit "+k)
        return v
    def brief(rows):
        return {"count":len(rows),"first":rows[0] if rows else None,
                "last":rows[-1] if rows else None}
    def collection(d):
        count=integer(d,"count")
        types=d.get("types","").split(",") if d.get("types","") else []
        require(count==len(types),"collection count/type mismatch")
        present=bit(d,"seed")
        has_type=any(x in ("PWGv3D32SyncState","FPWGv3D32SyncState") for x in types)
        require(bool(present)==has_type,"seed/type presence mismatch")
        return {"count":count,"types":types,"seed":present,
                **{k:integer(d,k,-1) for k in ("protocol","epoch","frame","own","raw")}}
    def selected(row):
        return (row["seed"]==1 and row["protocol"]==5 and row["epoch"]==epoch
                and row["frame"]>0 and row["raw"]>0 and identities.get(row["player"])==row["own"])
    def collect(e,side):
        groups={}
        phase_order={"enter":0,"protocol":1,"header":2,"exit":3}
        for n,d in e.get("J3H_NP_TRACE",[]):
            loading,saving=bit(d,"loading"),bit(d,"saving")
            direction="save" if saving else ("load" if loading else "other")
            seq=integer(d,"seq",1)
            require(seq<=64 or (seq<=8192 and seq%128==0),"unexpected trace sample serial")
            phase=d.get("phase")
            require(phase in phase_order,"unknown archive trace phase")
            known=bit(d,"success_known")
            require(known==int(phase=="exit"),"invalid success-known phase")
            row={"line":n,"phase":phase,"seq":seq,"direction":direction,
                 "loading":loading,"saving":saving,"authority":bit(d,"authority"),
                 "error":bit(d,"error"),"success_known":known,"success":bit(d,"success"),
                 "monotonic":number(d,"monotonic"),
                 **{k:integer(d,k,-1) for k in ("protocol","epoch","frame","geometry","own","bytes","pos")}}
            require(known or not row["success"],"unobserved success value")
            require(0<=row["protocol"]<=255,"invalid protocol byte")
            g=groups.setdefault((direction,seq),{})
            require(phase not in g,"duplicate archive phase "+direction+":"+str(seq))
            g[phase]=row
        calls=[]
        for (direction,seq),g in groups.items():
            ordered=sorted(g.values(),key=lambda x:x["line"])
            require([phase_order[x["phase"]] for x in ordered]==sorted(phase_order[x["phase"]] for x in ordered),
                    "archive phases out of local order")
            require(len({(x["loading"],x["saving"]) for x in ordered})==1,"archive direction flags changed")
            en,proto,header,end=(g.get(k) for k in ("enter","protocol","header","exit"))
            # A save entry already observes the actual input struct. On load
            # only the post-read protocol/header are relevant.
            observed_proto=(proto["protocol"] if proto and not proto["error"] else
                            en["protocol"] if direction=="save" and en else None)
            stamp_source=header if header and not header["error"] else (en if direction=="save" else None)
            own_stamp=(stamp_source and stamp_source["epoch"]==epoch and stamp_source["own"]==client_key
                       and stamp_source["frame"]>0 and stamp_source["authority"]==1)
            complete=bool(en and proto and header and end)
            # A failed exit without header is an observed early refusal/error
            # only when the prefix itself was actually observed.
            calls.append({"direction":direction,"seq":seq,"phases":list(g),
                          "first_line":ordered[0]["line"],"last_line":ordered[-1]["line"],
                          "observed_protocol":observed_proto,"client_authority_stamp":bool(own_stamp),
                          "stamp":({k:stamp_source[k] for k in ("epoch","frame","geometry","own","authority")} if stamp_source else None),
                          "complete":complete,"exit_observed":end is not None,
                          "success":bool(end["success"] and not end["error"]) if end else None,
                          "exit_error":end["error"] if end else None,
                          "failed_before_header_observed":bool(en and proto and end and not header and (end["error"] or not end["success"])),
                          "phase_rows":ordered})
        calls.sort(key=lambda x:x["first_line"])
        coverage={}
        for direction in ("save","load","other"):
            seqs=sorted({x["seq"] for x in calls if x["direction"]==direction})
            mx=max(seqs,default=0)
            expected=set(range(1,min(64,mx)+1))|set(range(128,mx+1,128))
            coverage[direction]={"sampled_invocations":len(seqs),"largest_observed_seq":mx or None,
                "missing_expected_samples_through_observed_max":sorted(expected-set(seqs)),
                "sparse_sampling_beyond_64":mx>64,
                "incomplete_phase_sequences":sum(1 for x in calls if x["direction"]==direction and not x["complete"]),
                "total_invocations_known":False}
        output=[]
        for n,d in e.get("J3H_NP_OUTPUT",[]):
            row={"line":n,"player":integer(d,"player",-1),"role":integer(d,"role"),
                 "native":integer(d,"native",-1),"authority":integer(d,"authority",-1),
                 "prior":bit(d,"prior"),**collection(d)}
            row["selected"]=selected(row)
            row["mapping_matches"]=bool(row["selected"] and origin is not None and row["native"]==origin+row["frame"]-1)
            output.append(row)
        ticks=[]
        for n,d in e.get("J3H_NP_TICK",[]):
            row={"line":n,"sample":integer(d,"sample",1),"authority":bit(d,"authority"),
                 "active":bit(d,"active"),"monotonic":number(d,"monotonic"),
                 **{k:integer(d,k,-1) for k in ("sequence","pending","confirmed","latest_ap","latest_sp","in_total","out_total")},
                 "offset":integer(d,"offset",-(2**31))}
            require(row["offset"]<=2**31-1,"offset outside signed int32")
            require(row["sample"]<=160,"GT sample budget exceeded")
            ticks.append(row)
        views=[]
        tick_by_sample={}
        for t in ticks:tick_by_sample.setdefault(t["sample"],[]).append(t)
        for n,d in e.get("J3H_NP_VIEW",[]):
            kind=d.get("kind")
            require(kind in ("cached","pending","presentation"),"unexpected view kind")
            row={"line":n,"sample":integer(d,"sample",1),"player":integer(d,"player",-1),
                 "role":integer(d,"role"),"remote":integer(d,"remote"),"kind":kind,
                 "view":integer(d,"view",-1),"last":integer(d,"last",-1),**collection(d)}
            row["selected"]=selected(row)
            ts=tick_by_sample.get(row["sample"],[])
            # Different worlds in one process can reuse sample numbers. The
            # trace has no world ID: only unambiguous earlier same-sample tick.
            row["unambiguous_tick_line"]=ts[0]["line"] if len(ts)==1 and ts[0]["line"]<n else None
            views.append(row)
        metadata=[]
        for n,d in e.get("J3H_NP_REP_PROPERTY",[]):
            metadata.append({"line":n,"player":integer(d,"player",-1),"role":integer(d,"role"),
                             "property":d.get("property"),"type":d.get("type")})
        return {"side":side,"coverage":coverage,"calls":calls,"output":output,"ticks":ticks,
                "views":views,"reflected_properties":metadata}
    h,c=collect(H,"host"),collect(C,"client")
    out=[x for x in h["output"] if x["selected"] and x["authority"]==1 and x["role"]==3
         and x["mapping_matches"] and (final_frame is None or x["frame"]>final_frame)]
    pending=[x for x in h["views"] if x["kind"]=="pending" and x["selected"] and x["role"]==3]
    cache=[x for x in h["views"] if x["kind"]=="cached" and x["selected"] and x["role"]==3]
    # Do not silently attribute other owners' saves or failed load entry to AP.
    host_calls=[x for x in h["calls"] if x["direction"]=="save" and x["observed_protocol"]==5 and x["client_authority_stamp"]]
    load_calls=[x for x in c["calls"] if x["direction"]=="load" and x["observed_protocol"]==5 and x["client_authority_stamp"]]
    prefix_errors=[x for x in c["calls"] if x["direction"]=="load" and x["observed_protocol"]==5 and x["success"] is False
                   and not x["client_authority_stamp"]]
    archive=compact_archive(H,C,epoch,client_key)
    out_client=[x for x in out if x["player"]==client_player]
    pending_client=[x for x in pending if x["player"]==client_player]
    cache_client=[x for x in cache if x["player"]==client_player]
    if archive["unique_host_client_key_stamps"]:
        region=archive["region"]
    elif any(x["complete"] and x["success"] for x in host_calls):
        region="HOST_NP5_SUCCESS_TRACE_WITHOUT_COMPACT_MARKER"
    elif any(x["success"] is False for x in host_calls):
        region="HOST_NP5_SERIALIZER_FAILURE_OBSERVED"
    elif host_calls:
        region="HOST_NP5_ENTRY_OBSERVED_RESULT_UNCONFIRMED"
    elif out_client and pending_client:
        region="HOST_OUTPUT_AND_PENDING_SEEDED_NO_NP5_SAVE_OBSERVED"
    elif out_client:
        region="HOST_SEEDED_OUTPUT_PENDING_UNCONFIRMED"
    else:
        region="NO_MAPPED_HOST_CLIENT_KEY_OUTPUT_OBSERVED"
    first=out_client[0] if out_client else None
    latest_ap=max((t["latest_ap"] for t in c["ticks"] if not t["authority"]),default=-1)
    latest_sp=max((t["latest_sp"] for t in c["ticks"] if not t["authority"]),default=-1)
    # Coverage in the *observed native frame coordinate*, not synchronized
    # wall time. Require unambiguous active samples with actual pending >=0
    # and both valid observed AP/SP headers. No conclusion across worlds or
    # when sample coverage is absent; one reached header defeats "both below".
    sample_counts={}
    for t in c["ticks"]:sample_counts[t["sample"]]=sample_counts.get(t["sample"],0)+1
    eligible=[t for t in c["ticks"] if t["active"] and not t["authority"]
              and sample_counts[t["sample"]]==1 and t["pending"]>=0]
    covered=[t for t in eligible if first and t["pending"]+t["offset"]>=first["native"]]
    known=[t for t in covered if t["latest_ap"]>=0 and t["latest_sp"]>=0]
    reached=[t for t in covered if max(t["latest_ap"],t["latest_sp"])>=first["native"]]
    frame_coverage={"coordinate":"client pending+offset vs first observed mapped authority output",
                    "covered":brief(covered),"both_headers_known":brief(known),
                    "either_header_reached":brief(reached),
                    "all_covered_both_below":bool(covered and len(known)==len(covered) and not reached),
                    "not_wall_clock_order_or_continuous_stall_proof":True}
    return {"region":region,"host":h,"client":c,"actual_mapped_host_output":brief(out_client),
            "connection_trace":connection_inventory(H,C,h,c,first,host_player,client_player,epoch,final_frame),
            "client_frame_coordinate_coverage":frame_coverage,
            "host_client_key_pending":brief(pending_client),"host_client_key_cached":brief(cache_client),
            "host_np5_client_key_calls":brief(host_calls),"client_np5_client_key_calls":brief(load_calls),
            "unattributed_client_np5_failures":brief(prefix_errors),
            "client_latest_ap_observed":latest_ap if latest_ap>=0 else None,
            "client_latest_sp_observed":latest_sp if latest_sp>=0 else None,
            "first_output_minus_latest_ap_frames":first["native"]-latest_ap if first and latest_ap>=0 else None,
            "first_output_minus_latest_sp_frames":first["native"]-latest_sp if first and latest_sp>=0 else None,
            "compact_np5":archive,
            "limitations":["Sampled archive entry/exit only, no total invocation count or selected native replication proxy.",
                "Load entry protocol/stamp is pre-read local data, never wire evidence; header bytes field is not actual incoming payload length.",
                "GT pending/cached and reflected properties are observations, not actual NetSend or receiver dispatch.",
                "No cross-process seq matching or time-based packet identity; frame difference is not latency.",
                "Missing samples or markers do not prove absence; no inference beyond observed sample coverage.",
                "No gameplay verdict, actual transport cause, or wire bit count; compare original role logs and existing native evidence."]}

def initial_field_inventory(H,C,client_player,ready,agree,finalized,hd,cd,hi,ci):
    """CP104 exact R06 tx1/serial1 observations. No transport causality."""
    cap,part=1024*1024,16*1024  # existing fixed J3FieldFraming32.h limits
    def take(e,tag,fields,parse):
        result=[]
        for n,d in e.get(tag,[]):
            if all(integer(d,k)==v for k,v in fields.items()):
                result.append({"line":n,**parse(d)})
        return result
    def sizes(d):
        raw,packed=integer(d,"raw",1),integer(d,"packed",1)
        require(0<packed<=raw<=cap,"invalid initial field sizes")
        return {"raw":raw,"packed":packed}
    def pack_row(d):
        a=sizes(d);flag=integer(d,"envelope")
        require(flag in (0,1) and ((a["packed"]<a["raw"]) if flag else (a["packed"]==a["raw"])),
                "incoherent initial field envelope flag")
        return {**a,"envelope":flag}
    def transfer_row(d):
        total,count,snapshot=integer(d,"bytes",1),integer(d,"parts",1),integer(d,"snapshot")
        require(total<=cap and count==(total+part-1)//part and snapshot in (0,1),"invalid transfer part/size")
        return {"bytes":total,"parts":count,"snapshot":snapshot}
    def encode_row(d):
        elapsed=number(d,"elapsed_ms")
        require(elapsed>=0,"negative encode duration")
        return {"elapsed_ms":elapsed,"window":integer(d,"window",1)}
    pack=take(H,"J3_INITIAL_FIELD_PACK",{"tx":1},pack_row)
    unpack=take(C,"J3_INITIAL_FIELD_UNPACK",{"tx":1},sizes)
    transfer=take(H,"J3_SERVER_TRANSFER",{"tx":1,"player":client_player,"serial":1},transfer_row)
    # Pack/unpack markers do not carry serial. Only a single selected run and
    # a single observed initial transfer/pack/unpack are attributable.
    all_transfers=take(H,"J3_SERVER_TRANSFER",{"tx":1,"player":client_player},
                       lambda d:{"serial":integer(d,"serial",1)})
    encode=take(H,"J3_FIELD_ENCODE",{"serial":1},encode_row)
    shown=take(C,"J3_CUTOVER_PRESENTED",{"tx":1,"serial":1},lambda d:{"prepared_frame":integer(d,"prepared_frame",1)})
    host_content=take(H,"J3_SERVER_CONTENT",{"tx":1},lambda d:{"digest":d.get("digest")})
    client_content=take(C,"J3_CLIENT_CONTENT",{"tx":1},lambda d:{"digest":d.get("digest")})
    ack=[n for n,d in hi if integer(d,"serial")==1]
    installed=[n for n,d in ci if integer(d,"serial")==1]
    unique_transfer=len(pack)==len(transfer)==len(all_transfers)==1
    same_transfer=bool(unique_transfer and transfer[0]["bytes"]==pack[0]["packed"] and transfer[0]["snapshot"]==1)
    ordered_host=bool(same_transfer and len(ready)==len(finalized)==len(host_content)==len(hi)==len(ack)==1 and
        ready[0][0]<finalized[0][0]<host_content[0]["line"]<pack[0]["line"]<transfer[0]["line"]<ack[0])
    ordered_client=bool(len(agree)==len(unpack)==len(shown)==len(client_content)==len(ci)==len(installed)==1 and
        agree[0][0]<unpack[0]["line"]<shown[0]["line"]<installed[0] and
        unpack[0]["line"]<client_content[0]["line"]<installed[0])
    same_sizes=bool(unique_transfer and len(unpack)==1 and
                    all(pack[0][k]==unpack[0][k] for k in ("raw","packed")))
    complete=bool(same_sizes and same_transfer and ordered_host and ordered_client and hd and hd==cd and pack[0]["envelope"]==1)
    if not pack:region="NO_INITIAL_PACK_OBSERVED"
    elif not unique_transfer:region="AMBIGUOUS_OR_MISSING_INITIAL_TRANSFER"
    elif not same_transfer:region="PACK_TRANSFER_SIZE_OR_KIND_MISMATCH"
    elif not pack[0]["envelope"]:region="RAW_FALLBACK_OBSERVED"
    elif not unpack:region="PACK_OBSERVED_UNPACK_MISSING"
    elif not same_sizes:region="UNPACK_SIZE_MISMATCH_OR_AMBIGUOUS"
    elif complete:region="PACK_UNPACK_DIGEST_INSTALL_MARKERS_MATCH"
    else:region="PACK_UNPACK_OBSERVED_INSTALL_OR_ORDER_PARTIAL"
    saved=pack[0]["raw"]-pack[0]["packed"] if unique_transfer and same_transfer else None
    return {"region":region,"pack":pack,"unpack":unpack,"transfer":transfer,"all_initial_transfers":all_transfers,
            "encode":encode,"display":shown,"same_sizes":same_sizes,"same_transfer":same_transfer,
            "same_digest":bool(hd and hd==cd),"host_order":ordered_host,"client_order":ordered_client,
            "matched_install_markers":complete,"application_payload_saved_bytes":saved,
            "limitations":["Fixed attached pilot tx1/serial1, unique log observations only; multiple transfers are ambiguous.",
                "Matched application sizes and canonical digest are not actual wire-bit identity or transport causality.",
                "No gameplay/NP alignment acceptance inferred; use the existing independent actual archive and forward-frame gates."]}

def analyze(host_text, client_text, epoch, host_player, client_player, host_key, client_key, windows=(), compact_np5=False, send_trace=False):
    require(epoch > 0 and host_player > 0 and client_player > 0 and host_player != client_player,
            "independent epoch and distinct actual player IDs required")
    require({host_key,client_key} == {1,2}, "CP82 exact capsule keys must be 1,2")
    require(host_text != client_text, "host/client logs must differ")
    H,C = events(host_text,compact_np5,send_trace),events(client_text,compact_np5,send_trace)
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
    return {"initial_field_pack":initial_field_inventory(H,C,client_player,ready,agree,finalized,hd,cd,hi,ci) if send_trace else None,
            "send_trace":send_trace_inventory(H,C,epoch,host_player,client_player,host_key,client_key,origin,final_frame) if send_trace else None,
            "compact_np5": compact_archive(H,C,epoch,client_key) if compact_np5 else None,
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
    p.add_argument("--send-trace",action="store_true",help="Inventory R04 sampled native trace; no gameplay verdict")
    a=p.parse_args()
    try:
        h,hh=read_log(a.host);c,ch=read_log(a.client)
        r=analyze(h,c,a.epoch,a.host_player,a.client_player,a.host_key,a.client_key,
                  [(x,int(y),int(z)) for x,y,z in a.action_window],compact_np5=a.compact_np5,send_trace=a.send_trace)
        r["inputs"]={"host_sha256":hh,"client_sha256":ch}
        print(json.dumps(r,indent=2,allow_nan=False))
        return 0 if r["status"]=="MEASURED_SCOPED" else 2
    except (ValueError,OSError) as exc:
        print(json.dumps({"status":"INVALID_EVIDENCE","error":str(exc)}))
        return 1
if __name__=="__main__":
    raise SystemExit(main())
