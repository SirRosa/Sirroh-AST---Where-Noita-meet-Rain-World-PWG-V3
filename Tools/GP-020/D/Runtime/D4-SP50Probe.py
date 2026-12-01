"""D4 lifecycle runner: separate connection GUIDs from numeric domain player IDs.
No engine/source changes. Run only after exclusive slot admission.
"""
from pathlib import Path
import argparse, ast, hashlib, subprocess, sys
ap=argparse.ArgumentParser()
ap.add_argument("--root",type=Path,required=True,help="GP-020 evidence parent")
ap.add_argument("--run",default="20261201-GP020D4-SP50On01")
ap.add_argument("--execute",action="store_true")
ap.add_argument("--control",action="store_true",help="Disable startup deferral, retain public trace and accepted prediction optimization")
ap.add_argument("--reset-probe",action="store_true",help="Target active reset separately instead of retirement")
a=ap.parse_args()
if not a.reset_probe: ap.error("Use --reset-probe to enable pinned bootstrap/cost flags; no active reset is run")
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
    ("20261130-GP020D2-P2-02","20261201-GP020D4-SP50Build01"),
    ("85fe333e2be3a399918684bc883050aab71bff66","388ba348cf4a677bb0b0efbd1b6cde72295578bd"),
    ("cc529fc5682e6e796bd4b8a54b3099c25993fe2a2119e59bdb3e4a6331fcfcc2","79e8c6050573c197f7ac0eefa4c254157618af1b692e436b57bbc82915b19d5e"),
    ("411847c1aef68449755b70ce3160ba5d8ef45320311ab0caf019952a9d391d28","bd3b6499c82c520b3c4e80051d3358292791bcd89474860ca362a74c4aacfd29")]:
    src=rep(src,old_pin,new_pin)
src=rep(src,"len(candidate)==84","len(candidate)==86").replace("P2_CANDIDATE84","P2_CANDIDATE86").replace("LIVE_P2_84","LIVE_P2_86")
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
    def gate_state(s):
        n=dyn(s).get("np_global",{})
        return n.get("configured_buffer_ms")==50 and n.get("interp_to_frame",-1)>=0 and 0<=n.get("latest_recv_sp_global_frame",-1)-n["interp_to_frame"]<64
    # Gate candidate must actually restore normal 100 ms and initialize SP.
    # Do not score a held/uninitialized presentation as successful.
    if "-PWGv3D4SPDeferStartup" in (c["root"]/"launch.json").read_text():
        cs=wait(c,gate_state,20)
        native=(c["root"]/"UE.log").read_text(encoding="utf-8",errors="replace")
        require("GP020D4_SPGATE phase=release_ready" in native and "GP020D4_SPGATE phase=restore reason=stable_first_receipts ok=1" in native,"gate release receipt missing")
        record("sp_gate_start",True,clock=dyn(cs)["np_global"])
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
    # No active reset here: that case already passed twice on this DLL.
    # Measure host input (remote command at client), pair contacts, release,
    # and final convergence. Background-only target ownership.
    def drive(q,key,label,duration,sign):
        base=state(q)
        hwnd=w.target(q["p"].pid);require(w.owner(hwnd)==q["p"].pid,"remote probe target")
        vk=w.vk(key);scan=u.MapVirtualKeyW(vk,0)
        foreground=w.foreground()
        require(u.PostMessageW(hwnd,0x100,vk,1|(scan<<16)),"remote probe down")
        try:motion=observe(h,c,label,duration)
        finally:
            if w.owner(hwnd)==q["p"].pid:
                require(u.PostMessageW(hwnd,0x101,vk,1|(scan<<16)|(1<<30)|(1<<31)),"remote probe up")
        k="h" if q is h else "c"
        dx=max(sign*(r[k]["state"]["position_cm"]["x"]-base["state"]["position_cm"]["x"]) for r in motion)
        record(label+"-native-input",dx>5,delta_cm=dx,foreground_unchanged=w.foreground()==foreground)
        require(dx>5,"native input not observed")
        return motion
    hmotion=drive(h,"D","06-host-remote-motion",2.5,1)
    observe(h,c,"07-host-release",2.0)
    convergence(h,c,"08-host-settled")
    # Target SP only; accepted opposing-client movement not repeated.
    close(c)
    close(h)
'''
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
patch=patch.replace('"-PWGv3D4CostProbe",','"-PWGv3D4SPStartupTrace","-PWGv3D4CostProbe",')
if not a.control: patch=patch.replace('"-PWGv3D4SPStartupTrace",','"-PWGv3D4SPStartupTrace","-PWGv3D4SPDeferStartup","-PWGv3D4SPBuffer50Probe",')
patch+=r"""s=rep(s,'FixedTickInterpolationBufferedMS=100,IndependentTickInterpolationBufferedMS=100','FixedTickInterpolationBufferedMS=50,IndependentTickInterpolationBufferedMS=100')
"""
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
