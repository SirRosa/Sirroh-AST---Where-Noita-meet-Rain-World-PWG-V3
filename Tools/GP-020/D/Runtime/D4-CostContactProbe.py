"""D4 lifecycle runner: separate connection GUIDs from numeric domain player IDs.
No engine/source changes. Run only after exclusive slot admission.
"""
from pathlib import Path
import argparse, ast, hashlib, subprocess, sys
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=Path,required=True,help="GP-020 evidence parent")
ap.add_argument("--run",default="20261201-GP020D4-CostMP01")
ap.add_argument("--execute",action="store_true")
ap.add_argument("--control",action="store_true",help="Disable only idle-stamp optimization; retain measurements")
ap.add_argument("--reset-probe",action="store_true",help="Target active reset separately instead of retirement")
a=ap.parse_args()
if not a.reset_probe: ap.error("This pinned candidate is reset-only")
# Child processes inherit the same executable through sys.executable.
# Fail before creating a run directory or staging the live project.
try:
    from PIL import ImageGrab, ImageStat
    import PIL
except ImportError as e:
    ap.error(f"{sys.executable}: Pillow unavailable ({e}); use verified py -3.10")
print("PYTHON_PREFLIGHT",sys.executable,"Pillow",PIL.__version__,flush=True)
base=a.root.resolve()
old=base/"20261130-GP020D2-P2-MP04"/"run.py"
src=old.read_text(encoding="utf-8-sig")
def rep(s,x,y):
    assert s.count(x)==1, x[:100]
    return s.replace(x,y)
assert "20261130-GP020D2-P2-02" in src and "85fe333e2be3a399918684bc883050aab71bff66" in src
# The supervisor's prior validated transaction, exact binary manifest, fresh
# preprobes, process ownership and rollback stay unchanged.
src=src.replace("20261130-GP020D2-P2-MP04",a.run)
# Use the exact retained D4 pre-input bootstrap candidate.
for old_pin,new_pin in [
    ("20261130-GP020D2-P2-02","20261201-GP020D4-CostBuild01"),
    ("85fe333e2be3a399918684bc883050aab71bff66","9a3f4d4499c86f4ff1464ad59f73de1f862ed7b2"),
    ("cc529fc5682e6e796bd4b8a54b3099c25993fe2a2119e59bdb3e4a6331fcfcc2","6f880b0b7a319668447f86500d593db873fefede8d27e872a95cd28df6a2403e"),
    ("411847c1aef68449755b70ce3160ba5d8ef45320311ab0caf019952a9d391d28","21b4ce51bcaa18d03d020374018c716a2e7fe13173cbb639f164204cec77be4a")]:
    src=rep(src,old_pin,new_pin)
i=src.index("\ndef mp():\n")+1
j=src.index("'''+s[j:]",i)
scenario=r'''def membership(s):
    d=dyn(s)
    assert d.get("active"),"domain inactive"
    objs=d["objects"]
    assert objs and len({o["id"] for o in objs})==len(objs),"duplicate body identity"
    epochs={o["world_epoch"] for o in objs}
    revisions={o["world_revision"] for o in objs}
    assert len(epochs)==len(revisions)==1,"mixed epoch/revision"
    return dict(epoch=next(iter(epochs)),revision=next(iter(revisions)),sequence=d["sequence"],
        pawns={str(o["player_id"]):o["id"] for o in objs if o["pawn"]},
        props=sorted(o["id"] for o in objs if not o["pawn"]))
def continuity(a,b):
    return b["epoch"]==a["epoch"] and b["sequence"]>a["sequence"] and b["props"]==a["props"]
def mp():
    h=launch("host",a.attempt);cmd(h,"init",world_id=uuid.uuid4().hex)
    reset(h,[h],"MP-host-initial",x=-1090)
    time.sleep(2);guard();c=launch("client",a.attempt)
    old_connection=c["initial"]["player_id"]
    wait(h,lambda s:peer(s,old_connection) is not None,45)
    writer(c,"MP-client-initial")
    for q in (h,c):stationary(q)
    # No physical fallback or global keyboard injection in this probe.
    require(background_activation(h,c,"01-activate-background"),"background activation not observed")
    for q in (h,c):wait(q,lambda s:full(q,s) and dyn(s).get("active"),15)
    # Harness connection IDs are GUIDs; domain IDs are native numeric PlayerState IDs.
    def ap_id(s):
        ids={str(o["player_id"]) for o in dyn(s).get("actual_roots",[]) if o["role"]==2}
        return next(iter(ids)) if len(ids)==1 else None
    cs=wait(c,lambda s:full(c,s) and ap_id(s) is not None and ap_id(s) in membership(s)["pawns"],15)
    old_id=ap_id(cs)
    hs=wait(h,lambda s:full(h,s) and peer(s,old_connection) is not None and old_id in membership(s)["pawns"],15)
    start=membership(hs)
    others=set(start["pawns"])-{old_id}
    require(len(start["pawns"])==2 and len(others)==1 and membership(cs)["pawns"]==start["pawns"],"initial pair membership")
    host_id=next(iter(others))
    log("identity_namespaces",connection=old_connection,client_native_id=old_id,host_native_id=host_id)
    observe(h,c,"02-before-disconnect",2.0)
    start=membership(state(h))
    log("lifecycle_initial",membership=start)
    # No reset, reactivation or fixture init from here onward.
    close(c)
    hs=wait(h,lambda s:full(h,s) and dyn(s).get("active") and peer(s,old_connection) is None
            and str(old_id) not in membership(s)["pawns"],20)
    retired=membership(hs)
    ok=continuity(start,retired) and retired["revision"]>start["revision"] and retired["pawns"]=={host_id:start["pawns"][host_id]}
    record("active_disconnect_retired",ok,before=start,after=retired,old_player=old_id,old_connection=old_connection)
    require(ok,"retirement boundary or continuity violated")
    time.sleep(1.0)
    hs2=wait(h,lambda s:full(h,s) and dyn(s).get("active"),5)
    after=membership(hs2)
    ok=continuity(retired,after) and after["revision"]==retired["revision"] and after["pawns"]==retired["pawns"]
    record("active_disconnect_host_continues",ok,before=retired,after=after)
    require(ok,"host did not continue")
    try:
        c2=launch("client",2)
        new_connection=c2["initial"]["player_id"]
        wait(h,lambda s:peer(s,new_connection) is not None,45)
        writer(c2,"03-latejoin")
        cs2=wait(c2,lambda s:full(c2,s) and dyn(s).get("active") and ap_id(s) is not None,15)
        new_id=ap_id(cs2)
        require(new_connection!=old_connection and new_id!=host_id,"latejoin connection/native identity")
        rows=observe(h,c2,"04-latejoin",4.0)
        valid=[]
        for row in rows:
            if not dyn(row["h"]).get("active") or not dyn(row["c"]).get("active"):continue
            hm,cm=membership(row["h"]),membership(row["c"])
            if hm["epoch"]!=after["epoch"] or cm["epoch"]!=after["epoch"]:continue
            if hm["pawns"]!=cm["pawns"] or hm["revision"]!=cm["revision"]:continue
            if hm["props"]!=after["props"] or cm["props"]!=after["props"]:continue
            if set(hm["pawns"])!={host_id,new_id} or hm["pawns"][host_id]!=start["pawns"][host_id]:continue
            if hm["pawns"][new_id]==start["pawns"][str(old_id)] or hm["revision"]<=after["revision"]:continue
            roots=dyn(row["c"]).get("actual_roots",[])
            own=next((x for x in roots if str(x["player_id"])==new_id and x["role"]==2),None)
            seed=own.get("np_pending_sync",{}) if own else {}
            if seed.get("seed_epoch")!=hm["epoch"] or seed.get("seed_own_id")!=hm["pawns"][new_id]:continue
            if seed.get("seed_body_count")!=len(hm["pawns"])+len(hm["props"]):continue
            valid.append((hm,cm))
        record("active_latejoin_same_epoch_and_seed",bool(valid),matched=len(valid),observed=len(rows),
               last=valid[-1] if valid else None)
        require(valid,"latejoin closure not observed")
        # Narrow post-join native input, no OS-wide injection or focus claim.
        hwnd=w.target(c2["p"].pid);require(w.owner(hwnd)==c2["p"].pid,"latejoin target")
        vk=w.vk("D");scan=u.MapVirtualKeyW(vk,0);base=state(c2)
        require(u.PostMessageW(hwnd,0x100,vk,1|(scan<<16)),"latejoin input down")
        try:motion=observe(h,c2,"05-latejoin-input",2.0)
        finally:
            if w.owner(hwnd)==c2["p"].pid:
                require(u.PostMessageW(hwnd,0x101,vk,1|(scan<<16)|(1<<30)|(1<<31)),"latejoin input up")
        dx=max(abs(r["c"]["state"]["position_cm"]["x"]-base["state"]["position_cm"]["x"]) for r in motion)
        record("latejoin_native_input",dx>5,delta_cm=dx)
        require(dx>5,"latejoin input not observed")
        observe(h,c2,"06-latejoin-release",1.3)
        convergence(h,c2,"07-latejoin-settled")
        # A manual session is intentionally not started by this automated-only
        # lifecycle probe. Existing MP04/05 manual protocol remains untouched.
        close(c2)
    except BaseException as e:
        record("latejoin_attempt_failure",False,error=str(e))
        if h["p"].poll() is None:
            s=state(h)
            if s and dyn(s).get("active"):
                record("host_alive_after_latejoin_failure",True,membership=membership(s))
        raise
    close(h)
'''
if a.reset_probe:
    start=scenario.index('    # No reset, reactivation or fixture init from here onward.')
    scenario=scenario[:start]+r"""    # Exact targeted reset with diagnostic flag on the replacement AP.
    try:
        reset(h,[h,c],"03-active-reset",x=-1090)
        record("active_reset_both_ready",True,host=state(h),client=state(c))
        for q in (h,c):stationary(q)
        require(background_activation(h,c,"04-reactivate-background"),"reactivation not observed")
        rows=observe(h,c,"05-post-reset",3.0)
        valid=[]
        for row in rows:
            if not dyn(row["h"]).get("active") or not dyn(row["c"]).get("active"):continue
            hm,cm=membership(row["h"]),membership(row["c"])
            if hm["epoch"]==start["epoch"] or hm["epoch"]!=cm["epoch"]:continue
            if hm["pawns"]!=cm["pawns"] or hm["revision"]!=cm["revision"] or hm["props"]!=cm["props"]:continue
            own=next((x for x in dyn(row["c"]).get("actual_roots",[]) if x["role"]==2),None)
            seed=own.get("np_pending_sync",{}) if own else {}
            if not own or str(own["player_id"]) not in hm["pawns"]:continue
            if seed.get("seed_epoch")!=hm["epoch"] or seed.get("seed_own_id")!=hm["pawns"][str(own["player_id"])]:continue
            if seed.get("seed_body_count")!=len(hm["pawns"])+len(hm["props"]):continue
            valid.append((hm,cm))
        record("active_reset_reactivation",bool(valid),matched=len(valid),observed=len(rows),last=valid[-1] if valid else None)
        require(valid,"reset reactivation new epoch/seed not observed")
        # Scoped movement against the two fixture boxes after replacement.
        # Only exact owned HWND key messages; no fallback to physical input.
        baseline=state(c);host_before=state(h)
        hwnd=w.target(c["p"].pid);require(w.owner(hwnd)==c["p"].pid,"post-reset target")
        vk=w.vk("D");scan=u.MapVirtualKeyW(vk,0)
        foreground=w.foreground()
        require(u.PostMessageW(hwnd,0x100,vk,1|(scan<<16)),"post-reset down")
        try:motion=observe(h,c,"06-post-reset-contact",2.5)
        finally:
            if w.owner(hwnd)==c["p"].pid:
                require(u.PostMessageW(hwnd,0x101,vk,1|(scan<<16)|(1<<30)|(1<<31)),"post-reset up")
        dx=max(r["c"]["state"]["position_cm"]["x"]-baseline["state"]["position_cm"]["x"] for r in motion)
        record("post_reset_native_input",dx>5,delta_cm=dx,foreground_unchanged=w.foreground()==foreground)
        require(dx>5,"post-reset input not observed")
        # Ground contact alone is insufficient: require displacement of one
        # of the two right-side boxes in authority domain after D.
        before={o["id"]:o for o in dyn(host_before)["objects"] if not o["pawn"]}
        pushed={}
        for ident in membership(host_before)["props"][:2]:
            found=[o for r in motion for o in dyn(r["h"])["objects"] if o["id"]==ident]
            if found:
                pushed[str(ident)]={"dx_cm":max(o["x"]-before[ident]["x"] for o in found),
                    "max_contacts":max(o["contacts"] for o in found),
                    "peak_cmps":max(o["peak_speed_cmps"] for o in found)}
        record("post_reset_prop_motion",any(o["dx_cm"]>5 and o["max_contacts"]>0 for o in pushed.values()),objects=pushed)
        observe(h,c,"07-post-reset-release",2.0)
        convergence(h,c,"08-post-reset-settled")
    except Exception as e:
        record("active_reset_probe_failure",False,error=str(e))
        raise
    close(c)
    close(h)
"""
src=src[:i]+scenario+src[j:]
# Operator decision: no keyboard/mouse idle check or numerical resource veto.
# Still use targeted HWND input, never global injection. A window may gain focus.
needle='dst=F/"gp020p2_manual_probe.py";'
assert src.count(needle)==1
patch=r"""s=rep(s,'    with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))',
'''    log("visible_launch_operator_idle_check_disabled",role=role)
    with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))''')
"""
if a.reset_probe:
    patch+=r"""s=rep(s,'"-PWGv3D32Diagnostics","-PWGv3D32FixedNP"','"-PWGv3D32Diagnostics","-PWGv3D32ResetProbe","-PWGv3D4NPPreInputBootstrap","-PWGv3D4CostProbe","-PWGv3D4IdleStampReconcile","-PWGv3D32FixedNP"')
"""
if a.control: patch=patch.replace('"-PWGv3D4IdleStampReconcile",','')
src=src.replace(needle,patch+needle)
# No physical focus fallback even on unexpected call paths.
# Keep focus definition unreachable; generated scenario calls background_activation only.
# Limit the unused recovery role preprobe on reset-only runs.
if a.reset_probe: src=rep(src,'"host:1,client:1,client:2"','"host:1,client:1"')
# Disable obsolete optional manual-only fallback; no numeric resource veto.
assert '["physical_available"]<' not in src and '["commit_headroom"]<' not in src
assert a.reset_probe or "reset(h,[h,c]" not in src
# Validate BOTH layers before any staging. The generated inner script uses
# the already retained original input-probe source.
compile(src,"d3-supervisor","exec")
inner=(base.parents[0]/"GP-010"/"20261130-GP020D2-P2-MP03"/"GP-010-F"/"gp020p2_retry_probe.py").read_text(encoding="utf-8")
compile(inner[:inner.index("def mp():")]+scenario+inner[inner.index('guard();protected();require(w.shared_digest(DLL)'):],"d3-probe","exec")
print("VALIDATED",hashlib.sha256(src.encode()).hexdigest(),"RESET_PROBE" if a.reset_probe else "NO_ACTIVE_RESET",flush=True)
if a.execute:
    target=base/a.run
    target.mkdir(exist_ok=False)
    f=target/"run.py";f.write_text(src,encoding="utf-8")
    sys.exit(subprocess.call([sys.executable,"-B","-u",str(f)]))
