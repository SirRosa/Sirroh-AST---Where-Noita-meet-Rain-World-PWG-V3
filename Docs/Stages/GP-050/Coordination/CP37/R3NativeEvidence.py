"""Read-only final R3 evidence binder, for a FUTURE full native pilot.

No launcher, UI input, pose writes, process control, WAL writes or repair.
Collect full bridge state JSON from the existing permitted observer in
host-passage-states.jsonl / client-passage-states.jsonl AFTER final R3 grant
and BEFORE the single Tx5 tool request. Retain the exact source/build pins,
process identities, ready receipts, closed-process logs and trace hashes.
This code cannot make missing runtime evidence pass.
"""
from pathlib import Path
import datetime as dt
import hashlib,json,math,re,runpy
from R3MixedWalOracle import InvalidEvidence,need,verify,load,record,PREFIX
UTC=dt.timezone.utc
MARKER=re.compile(r"^\[(\d{4}\.\d{2}\.\d{2}-\d{2}\.\d{2}\.\d{2}:\d{3})\]\[\s*\d+\].*?\b")
SHA=re.compile(r"[0-9a-f]{64}")
HEX40=re.compile(r"[0-9a-f]{40}")
HEX32=re.compile(r"[0-9a-fA-F]{32}")
def sha(raw):return hashlib.sha256(raw).hexdigest()
def stamp(v):
    x=dt.datetime.fromisoformat(v.replace("Z","+00:00"))
    need(x.tzinfo is not None,"naive bridge time");return x.astimezone(UTC)
def fields(text):return dict(re.findall(r"(\w+)=([^\s]+)",text))
def marked(log,name,**expected):
    out=[]
    for line in log.splitlines():
        if name+" " not in line or "Command Line:" in line:continue
        pos=line.index(name+" ");f=fields(line[pos:])
        if not all(f.get(k)==str(v) for k,v in expected.items()):continue
        m=MARKER.match(line);need(m is not None,"missing UTC log time "+name)
        when=dt.datetime.strptime(m[1],"%Y.%m.%d-%H.%M.%S:%f").replace(tzinfo=UTC)
        out.append((when,f,line))
    return out
def one(log,name,**expected):
    rows=marked(log,name,**expected)
    need(len(rows)==1,"missing/duplicate marker "+name+" "+str(expected))
    return rows[0]
def numeric(v):return type(v) in (float,int) and math.isfinite(v)
def positive(v):return type(v) is int and v>0
def read_json(path):return json.loads(Path(path).read_text(encoding="utf-8-sig"))
def read_verified(path,pin,limit=64*1024*1024):
    p=Path(path);need(p.is_file() and not p.is_symlink() and p.stat().st_size<=limit,"unsafe evidence file")
    raw=p.read_bytes();need(isinstance(pin,str) and SHA.fullmatch(pin) and sha(raw)==pin,"evidence hash "+p.name)
    return raw
def proof_helper(name):
    # Reuse the already accepted proof code exactly; CP12 local layout and
    # repository CP37 coordination layout are both supported.
    pins={"I1-native-identity.py":("CP18","c3147f72a92f15ee9e5002512a78d66c927ef200808ef2a99828de0a83ec69fa"),
          "I1-capsule-section-proof.py":("CP20","3f22749ddee6c860aec71ebcce01be47f5c5288907f04e31af4da1bfe58c4b21")}
    sub,pin=pins[name];here=Path(__file__).parent
    local=here/name;f=local if local.exists() else here.parent/sub/name
    read_verified(f,pin,65536)
    return runpy.run_path(str(f))
def compact(s,role):
    v=s["state"];d=v["dynamic2d"]
    return dict(seq=s["seq"],epoch=s["pawn_epoch"],ready=s["ready_epoch"],role=role,
                pos=v["position_cm"],vel=v["velocity_cm_s"],half=v["capsule_half_height_cm"],
                grounded=v["grounded"],active=d["active"],sequence=d["sequence"],roots=d["actual_roots"])
def scope(ready,roles,run,commit,build,session,world):
    need(HEX40.fullmatch(commit) and SHA.fullmatch(build),"external source/build pin")
    need(set(ready)==set(roles)=={"host","client"},"two exact roles")
    need(HEX32.fullmatch(session) and HEX32.fullmatch(world) and session!=world,"live session/world identity")
    out={}
    for role in ("host","client"):
        s=ready[role];v=s["state"]
        need(s["run_id"]==run and s["commit"]==commit and s["build_id"]==build and s["role"]==role,"ready source/process scope")
        need(positive(s["pid"]) and s["pid"]==roles[role]["pid"] and HEX32.fullmatch(s["nonce"]),"ready PID/nonce")
        need(v["session_id"]==session and v["world_id"]==world and s["phase"]=="gameplay" and s["possessed"] and s["input_enabled"],"ready session/possession")
        need(positive(s["pawn_epoch"]) and positive(s["seq"]) and s["player_id"] and s["pawn_id"],"ready owner")
        out[role]={k:s[k] for k in ("version","pid","run_id","role","nonce","map","commit","build_id","scenario","seed","pawn_epoch","ready_epoch","player_id","pawn_id")}
    need(out["host"]["pid"]!=out["client"]["pid"] and out["host"]["nonce"]!=out["client"]["nonce"] and out["host"]["player_id"]!=out["client"]["player_id"],"fresh pair identity")
    return out
def checked_state(s,role,expected,binding,session,world,after,before):
    need(all(s.get(k)==v for k,v in expected[role].items()),"bridge scope changed")
    need(s.get("phase")=="gameplay" and s.get("possessed") is True and s.get("input_enabled") is True,"bridge possession not live")
    v=s["state"];d=v["dynamic2d"]
    need(v["session_id"]==session and v["world_id"]==world and v["fixture_ready"] is True and v["persistence_enabled"] is False,"bridge session changed")
    need(v["net_role"]==("ROLE_Authority" if role=="host" else "ROLE_AutonomousProxy") and d["active"] is True and d["authority"]==(role=="host"),"native role/activation")
    when=stamp(s["utc"]);observed=stamp(d["np_observation_utc"])
    need(after<when<before and abs((when-observed).total_seconds())<=2,"bridge sample outside live pre-mutation interval")
    need(positive(s["seq"]) and positive(d["sequence"]),"bridge sequence")
    need(v["capsule_radius_cm"]==30 and abs(v["capsule_half_height_cm"]-86)<.1,"actual capsule")
    need(all(numeric(v[k][a]) for k in ("position_cm","velocity_cm_s") for a in ("x","y","z")) and abs(v["position_cm"]["y"])<1,"nonfinite/off-plane pose")
    roots={r["player_id"]:r for r in d["actual_roots"]}
    need(len(roots)==len(d["actual_roots"])==2 and set(roots)=={x["native"] for x in binding.values()},"native roster changed")
    own=binding[role]["native"]
    for r in roots.values():
        nr=3 if role=="host" else 2 if r["player_id"]==own else 1
        need(r["role"]==nr and all(numeric(r[k]) for k in ("x","y","z","vx","vz")),"native root role/pose")
        if role=="host" or r["player_id"]==own:
            need(r["mover_cached_sync"]["seed_epoch"]==2 and positive(r["mover_cached_sync"]["seed_world_frame"]) and positive(r["mover_last_tick_frame"]),"historical/non-native NP seed")
    need(all(abs(roots[own][a]-v["position_cm"][a])<2 for a in ("x","y","z")),"own root/actor mismatch")
    objects=[o for o in d["objects"] if o.get("pawn")]
    need(len(objects)==2 and {o["player_id"] for o in objects}==set(roots) and all(o["world_epoch"]==2 and positive(o["world_frame"]) for o in objects),"actual solver domain")
    return when,roots
def collect(stream,s,role,expected,binding,session,world,after,before,last):
    """Call from the existing observer with its fresh real state. Never changes state.
    Caller owns a newly created JSONL stream and last=(seq,utc) or None.
    Duplicate polling samples are ignored; identity/time violations fail closed.
    """
    when,_=checked_state(s,role,expected,binding,session,world,after,before)
    if last and s["seq"]==last[0]:return last
    need(last is None or s["seq"]>last[0] and when>last[1],"nonmonotonic live sample")
    stream.write(json.dumps(s,separators=(",",":"),allow_nan=False)+"\n");stream.flush()
    return s["seq"],when
def trace(raw,role,expected,binding,session,world,after,before):
    rows=[json.loads(line) for line in raw.splitlines() if line.strip()]
    need(3<=len(rows)<=20000,"trace size")
    result=[];prev=None
    for s in rows:
        when,roots=checked_state(s,role,expected,binding,session,world,after,before)
        need(prev is None or s["seq"]>prev[0] and when>prev[1],"trace duplicate/reordered frame")
        prev=s["seq"],when
        result.append((s,when,roots))
    return result
def crossing(local,authority,who,binding,aperture,section_proof):
    local_rows=[];auth_rows=[]
    for s,t,roots in local:
        q=compact(s,who);q.pop("roots")
        local_rows.append(q)
    for s,t,roots in authority:
        r=roots[binding[who]["native"]]
        auth_rows.append(dict(seq=s["seq"],active=True,root={k:r[k] for k in ("player_id","role","x","z","vx","vz","mover_last_tick_frame")}))
    # The existing exact capsule-section proof is used, not interpolation.
    proof=section_proof(local_rows,auth_rows,aperture)
    need(proof["passage"],who+" lacks actual local and native authority crossing")
    last=local_rows[-1];a=auth_rows[-1]["root"]
    need(last["grounded"] and last["pos"]["z"]<-250 and abs(last["pos"]["z"]-a["z"])<2 and abs(last["pos"]["x"]-a["x"])<2 and abs(a["vz"])<1 and abs(a["vx"])<1,"landing mismatch "+who)
    # Correlate actual crossed frames to their raw timestamps. Do not accept
    # a historical crossing simply because the player numeric ID was reused.
    byL={s["seq"]:t for s,t,_ in local};byA={s["seq"]:t for s,t,_ in authority}
    first=min([byL[v["sample"]["seq"]] for v in proof["local"]]+[byA[v["sample"]["seq"]] for v in proof["authority"]])
    return dict(role=who,firstCrossUTC=first.isoformat(),localWitnesses=len(proof["local"]),authorityWitnesses=len(proof["authority"]),
                landing=dict(x=last["pos"]["x"],z=last["pos"]["z"]),localRows=len(local_rows),authorityRows=len(auth_rows))
def audit(run_dir,wal,source,build):
    O=Path(run_dir);j=read_json(O/"runtime-result.json")
    need(j["status"]=="R3_RUNTIME_PASSAGE_TX5_SCOPED","no completed full R3 runtime")
    need(j["commit"]==source and j["build"]["dllSHA256"]==build and j["build"]["commit"]==source,"runtime source/build pin")
    need(j["slotReleased"] and j["protectedSavesUnchanged"] and j["inputsUnchanged"],"runtime cleanup/protected state")
    roles=j["roles"];need(set(roles)=={"host","client"} and all(q["exit"]==0 and not q["faults"] for q in roles.values()),"runtime terminal roles")
    h=read_verified(O/"host-UE.log",roles["host"]["logSHA256"]).decode("utf-8-sig",errors="strict")
    c=read_verified(O/"client-UE.log",roles["client"]["logSHA256"]).decode("utf-8-sig",errors="strict")
    v=j["verdict"];pins=v["r3EvidenceSHA256"]
    ready={r:json.loads(read_verified(O/(r+"-ready.json"),pins[r+"-ready.json"]))["state"] for r in roles}
    session=ready["host"]["state"]["session_id"];world=ready["host"]["state"]["world_id"]
    expected=scope(ready,roles,j["run"],source,build,session,world)
    # Read only actual archived old scope, never derive the expected LIVE
    # session or owner from successor bytes.
    data=load(wal,5);old=record(data["4.record"])["meta"]
    need(session!=old["session"],"archived session reused")
    native_ids=proof_helper("I1-native-identity.py")
    binding=native_ids["bind"]({r:compact(ready[r],r) for r in ready},ready["host"],ready["client"])
    need(binding==v["nativeBindings"],"runtime native binding mismatch")
    qtime,q,_=one(h,"GP050_R3_OPEN_QUEUED",field_epoch=1,archived_epoch=1,fresh_epoch=2,tx=4,field_tick=5497,domain_base=5498)
    base=int(q["native_base"]);need(base-int(q["native_now"])==1800,"native startup anchor")
    recover,_,_=one(h,"GP050_R3_ARCHIVE_VERIFIED",tx=4,tick=5497,request_high=3)
    durable,_,_=one(h,"GP050_R3_F5_INSTALL_CONFIRMED",tx=4,writes=0,gameplay=0)
    neutral,_,_=one(h,"GP050_R3_NEUTRAL_NATIVE_START",native=base,frame=1,gameplay=0)
    aligned,af,_=one(c,"GP050_R3_AP_NATIVE_ALIGNED",tx=4)
    need(int(af["output"])==int(af["authority"])+1,"AP committed output")
    pair,_,_=one(h,"GP050_R3_PAIR_NATIVE_COMMITTED",tx=4,authority_frame=af["authority"])
    ha,_,_=one(h,"GP050_R3_PAIR_ACTIVE",epoch=2,tx=4)
    ca,_,_=one(c,"GP050_R3_AP_ACTIVE",epoch=2,tx=4)
    need(qtime<=recover<=durable<=neutral<=aligned<=pair<=ha<=ca,"native activation chronology")
    for log in (h,c):
        for bad in ("GP050_R3_DORMANT_DENY","GP050_R3_NEUTRAL_DENY","J1_DENY","J3_CLIENT_CLOSED","GP020D32_RESOLVE_DENY"):
            need(not marked(log,bad),"runtime native fault "+bad)
        for tx,domain in ((4,1),(5,2)):
            at,vp,_=one(log,"J2_VIEWPORT_OBSERVED",result=1,world=17,field_epoch=1,domain_epoch=domain,tx=tx)
            need(int(vp["submitted"])<int(vp["requested"])<=int(vp["captured"]),"viewport ordering")
            need((tx==4 and at<neutral) or (tx==5 and at>ca),"viewport chronology")
    # No recut before both actual descents. The single ordinary owner
    # input must be the AP's first sequence and request4 in the new domain.
    accept,af2,_=one(h,"GP050_D1_ACCEPT",player=binding["client"]["native"],local=0,seq=1,tx=4)
    need(len(marked(h,"GP050_D1_ACCEPT"))==1,"additional accepted tool requests")
    clock,clk,_=one(h,"GP050_R3_TOOL_CLOCK",epoch=2,field=1,request=4)
    need(clock>=accept and int(clk["accepted"])==int(af2["tick"])==5498+int(clk["np"]),"actual tool clock")
    need(not marked(h,"GP050_F5_PUBLISHED",tx=4) and len(marked(h,"GP050_F5_PUBLISHED"))==1,"historical recut/extra F5 publication")
    prepare,prep,_=one(h,"GP050_D4_PREPARED",request=4,base=4,product=1)
    seal,_,_=one(h,"GP050_PRESEAL",request=4,allowed=1)
    pub,published,_=one(h,"GP050_F5_PUBLISHED",tx=5)
    success,_,_=one(h,"GP050_D5_SUCCESS",request=4,tx=5)
    own,ack,_=one(c,"GP050_TOOL_OUTCOME",seq=1,status=1,request=4,tx=5)
    installed,inst,_=one(c,"J3_CLIENT_INSTALLED",tx=5,serial=2)
    installedH,_,_=one(h,"J3_SERVER_CLIENT_INSTALLED",player=binding["client"]["native"],tx=5,serial=2)
    npAligned,npA,_=one(c,"J3_CUTOVER_NP_ALIGNED",tx=5)
    hc,hd,_=one(h,"J3_SERVER_CONTENT",tx=5);cc,cd,_=one(c,"J3_CLIENT_CONTENT",tx=5)
    need(hd["digest"]==cd["digest"] and ack["record"]==published["record"] and ack["root"]==published["root"],"bilateral content/owner receipt mismatch")
    act=int(inst["activation"]);local_act=act-5498
    need(local_act>0 and int(npA["frame"])>=local_act,"actual NP projection")
    native_out=base+local_act-1
    common,_,_=one(h,"GP020D32_COMMON",frame=local_act,native_frame=native_out,players=2)
    for b in binding.values():
        one(h,"GP020D32_COMMIT",player_id=b["native"],role=3,native_frame=native_out,resim=0,seed_epoch=2,seed_frame=local_act)
    need(ca<accept<=clock<=prepare<=seal<=common<=installed<=installedH<=success<=pub<=own and hc<=cc<=installed and npAligned>=installed,"successor causal chain")
    exp=dict(session=session,nativeBase=base,localAccepted=int(clk["np"]),principal=binding["client"]["native"],
             pawn=binding["client"]["epoch"],sequence=1,activation=act,nativeOutput=native_out,
             record=ack["record"],root=ack["root"],cells=int(prep["cells"]))
    terrain=verify(data,exp);need(terrain["records"][-1]["content"]==hd["digest"],"canonical field/NP content mismatch")
    section=proof_helper("I1-capsule-section-proof.py")
    samples={}
    for role in ("host","client"):
        filename=role+"-passage-states.jsonl"
        samples[role]=trace(read_verified(O/filename,pins[filename]),role,expected,binding,session,world,ca,accept)
    # Authority and AP may have different sampling cadence. Verify both
    # actual crossings and final convergence on the same live domain.
    passages={role:crossing(samples[role],samples["host"],role,binding,terrain["aperture"],section["proof"]) for role in ("host","client")}
    need(all(x["localWitnesses"] and x["authorityWitnesses"] for x in passages.values()),"two distinct actual crossings")
    return dict(status="R3_NATIVE_EVIDENCE_CHECK_PASS_SCOPED",terrain=terrain,passages=passages,commit=source,build=build,
                note="Read-only evidence audit; actual UE run and acceptance still separately required.")

if __name__=="__main__":
    import argparse
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("run_dir");p.add_argument("wal");p.add_argument("--commit",required=True);p.add_argument("--build",required=True)
    a=p.parse_args()
    print(json.dumps(audit(a.run_dir,a.wal,a.commit,a.build),indent=2))
