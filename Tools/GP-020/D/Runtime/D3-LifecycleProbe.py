"""Generate a reset-independent D32 lifecycle run using the verified MP04 harness.
No engine/source changes. Run only after exclusive slot admission.
"""
from pathlib import Path
import argparse, ast, hashlib, subprocess, sys
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=Path,required=True,help="GP-020 evidence parent")
ap.add_argument("--run",default="20261201-GP020D3-LC03")
ap.add_argument("--execute",action="store_true")
a=ap.parse_args()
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
    old_id=c["initial"]["player_id"]
    wait(h,lambda s:peer(s,old_id) is not None,45)
    writer(c,"MP-client-initial")
    for q in (h,c):stationary(q)
    # No physical fallback or global keyboard injection in this probe.
    require(background_activation(h,c,"01-activate-background"),"background activation not observed")
    for q in (h,c):wait(q,lambda s:full(q,s) and dyn(s).get("active"),15)
    hs=wait(h,lambda s:full(h,s) and str(old_id) in membership(s)["pawns"],15)
    start=membership(hs); host_id=str(hs["player_id"])
    require(len(start["pawns"])==2 and host_id in start["pawns"],"initial pair membership")
    observe(h,c,"02-before-disconnect",2.0)
    start=membership(state(h))
    log("lifecycle_initial",membership=start)
    # No reset, reactivation or fixture init from here onward.
    close(c)
    hs=wait(h,lambda s:full(h,s) and dyn(s).get("active") and peer(s,old_id) is None
            and str(old_id) not in membership(s)["pawns"],20)
    retired=membership(hs)
    ok=continuity(start,retired) and retired["revision"]>start["revision"] and retired["pawns"]=={host_id:start["pawns"][host_id]}
    record("active_disconnect_retired",ok,before=start,after=retired,old_player=old_id)
    require(ok,"retirement boundary or continuity violated")
    time.sleep(1.0)
    hs2=wait(h,lambda s:full(h,s) and dyn(s).get("active"),5)
    after=membership(hs2)
    ok=continuity(retired,after) and after["revision"]==retired["revision"] and after["pawns"]==retired["pawns"]
    record("active_disconnect_host_continues",ok,before=retired,after=after)
    require(ok,"host did not continue")
    try:
        c2=launch("client",2)
        new_id=str(c2["initial"]["player_id"])
        wait(h,lambda s:peer(s,c2["initial"]["player_id"]) is not None,45)
        writer(c2,"03-latejoin")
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
src=src[:i]+scenario+src[j:]
# Actual visible launch is the only point that may steal focus. Notify
# immediately before Popen, not during staging/preprobes. No global input.
needle='dst=F/"gp020p2_manual_probe.py";'
assert src.count(needle)==1
patch=r"""s=rep(s,'    with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))',
'''    voice("GP zero dwadziescia D trzy. Teraz uruchamiam okno Unreal do testu polaczenia. Pusc klawiature i mysz.")
    try:
        # Give the operator a bounded opportunity to finish their input.
        # Never inject physical input or launch while input remains active.
        end=time.monotonic()+25
        time.sleep(2)
        while idle_ms()<1500 and time.monotonic()<end:
            guard();time.sleep(.25)
        require(idle_ms()>=1500,"operator input active before visible launch")
        with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
    except BaseException:
        try:voice("GP zero dwadziescia D trzy. Test okna wstrzymany. Mozesz korzystac z komputera.")
        except Exception as e:log("desktop_release_voice_failure",error=str(e))
        raise''')
s=rep(s,'    q["initial"]=wait(q,lambda s:c_ready(q,s),240)',
'''    try:
        q["initial"]=wait(q,lambda s:c_ready(q,s),240)
    finally:
        try:voice("GP zero dwadziescia D trzy. Nie przejmuje sterowania. Mozesz korzystac z komputera.")
        except Exception as e:log("desktop_release_voice_failure",error=str(e))''')
"""
src=src.replace(needle,patch+needle)
# Disable obsolete optional manual-only fallback; no numeric resource veto.
assert '["physical_available"]<' not in src and '["commit_headroom"]<' not in src
assert "reset(h,[h,c]" not in src
# Validate BOTH layers before any staging. The generated inner script uses
# the already retained original input-probe source.
compile(src,"d3-supervisor","exec")
inner=(base.parents[0]/"GP-010"/"20261130-GP020D2-P2-MP03"/"GP-010-F"/"gp020p2_retry_probe.py").read_text(encoding="utf-8")
compile(inner[:inner.index("def mp():")]+scenario+inner[inner.index('guard();protected();require(w.shared_digest(DLL)'):],"d3-probe","exec")
print("VALIDATED",hashlib.sha256(src.encode()).hexdigest(),"NO_ACTIVE_RESET",flush=True)
if a.execute:
    target=base/a.run
    target.mkdir(exist_ok=False)
    f=target/"run.py";f.write_text(src,encoding="utf-8")
    sys.exit(subprocess.call([sys.executable,"-B","-u",str(f)]))
