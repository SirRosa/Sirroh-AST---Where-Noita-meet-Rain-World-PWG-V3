# J2 actual standalone scene probe. Run only under admitted Slot03.
from pathlib import Path
import sys,os,shutil,json,subprocess,traceback,hashlib
R=Path(__file__).parent
B=R/sys.argv[1]
RUN=sys.argv[2]
T=R/RUN
COMMIT=sys.argv[3]
assert (B/"transaction.restored").is_file() and not T.exists()
assert json.loads((B/"baseline.json").read_text())["source_commit"]==COMMIT
T.mkdir()
shutil.copytree(B/"Stage",T/"Stage")
for n in ("source-pins.json","build_restore.py"):shutil.copy2(B/n,T/n)
sys.path.insert(0,str(T))
import build_restore as b
P=b.P; ret=B/"Retained"
candidate=json.loads((B/"candidate.json").read_text())
DLL=candidate["Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll"]
assert len(b.verifyC())==3 and len(candidate)==117
for k,v in candidate.items():assert b.sha(ret/k if (ret/k).is_file() else P/k)==v,k
assert (ret/b.third/"PIN.txt").read_text().strip()=="178495ba35695aefe9c321e569d2277f06db3b90"
A=P/"Saved/ChatGPT/PWGv3/GP-030/20261201-A3-04"
asset=Path("Plugins/AST_PWGv3/Content/GP030A3/M_TerrainA3.uasset")
assetHash="54264da8540a44990bda5f71bba89bf06ccd7d3bae4dde25a75e91f622db77b5"
assert not (P/asset.parent).exists() and b.sha(A/"Retained"/asset)==assetHash
protected=json.loads((A/"baseline.json").read_text())["protected"]
def guard_protected(staged=False):
    assert all((P/k).is_file() and b.sha(P/k)==(candidate[k] if staged and k in b.pin else v) for k,v in protected.items()),"A3 protected drift"
guard_protected()
F=P/"Saved/ChatGPT/PWGv3/GP-010"/RUN/"GP-010-F"
OLD=P/"Saved/ChatGPT/PWGv3/GP-010/20261201-GP020D4-J2Runtime01/GP-010-F"
F.mkdir(parents=True,exist_ok=False)
for k in ["core.py","win.py","preprobe_f2.py","probe_f2.py","production-before.json"]:
    shutil.copyfile(OLD/k,F/k)
shutil.copyfile(B/"candidate.json",F/"candidate.json")
s=(OLD/"j2_standalone_probe.py").read_text(encoding="utf-8")
sourceRunnerSha=b.sha(OLD/"j2_standalone_probe.py")
s=s.replace("20261201-GP020D4-J2Runtime01",RUN)
def rep(a,z):
    global s
    assert s.count(a)==1,a[:150]
    s=s.replace(a,z)
rep('except subprocess.TimeoutExpired:log("forced_stop",pid=p.pid);p.kill();p.wait(10)','except subprocess.TimeoutExpired:raise RuntimeError("owned game did not close gracefully")')
# Do not auto-kill game on job object close. A failure leaves owned PID
# and transaction available for graceful recovery, not an unsafe restore.
rep('job=OwnedJob();failure=None','''class ObservedJob:
    def add(self,p): pass
    def close(self):
        require(all(q["p"].poll() is not None for q in owned),"owned game still running; restoration blocked")
job=ObservedJob();failure=None''')
rep('"-PWGv3J2RejectFirstRemoval"','"-PWGv3J2SupportAudit"')
# Reuse the accepted admission and initial viewport; the only additional
# motion gate is settled crossing both ways. Do not reinject the already
# verified negative transaction.
i=s.index('    post(q,"D",.75,')
j=s.index('    close(q)',i)
assert j>i
s=s[:i]+'''    def settled():
        return wait(q,lambda s:full(q,s) and s["state"]["grounded"] and abs(s["state"]["velocity_cm_s"]["x"])<3,8)
    def cross_to(sign):
        for attempt in range(5):
            cur=settled()
            p=cur["state"]["position_cm"]
            if 20<sign*p["x"]<169:
                require(abs(p["z"]-116)<2,"seam grounded Z")
                return cur
            key=("D" if sign>0 else "A") if sign*p["x"]<=20 else ("A" if sign>0 else "D")
            post(q,key,.75 if attempt==0 else .30,lambda st:st and 25<sign*st["state"]["position_cm"]["x"]<125)
        raise RuntimeError("native seam destination not reached")
    right=cross_to(1)
    left=cross_to(-1)
    log("J2_BIDIRECTIONAL_SEAM",initial=ground["state"]["position_cm"],right=right["state"]["position_cm"],left=left["state"]["position_cm"])
    require(right["state"]["position_cm"]["x"]>20 and left["state"]["position_cm"]["x"]<-20,"not crossed both directions")
    record("J2_native_seam_both_directions",True)
    post(q,"F10")
    before_key=until_log(q,r"J2_SUPPORT_BEFORE tx=1 key=(\\d+) resolved=1",10)
    until_log(q,r"J2_VIEWPORT_OBSERVED result=1[^\\r\\n]* tx=2 ",20)
    after_key=until_log(q,r"J2_SUPPORT_AFTER old_tx=1 tx=2 old_key=(\\d+) old_lease_rejected=1 old_feature_rejected=1 native_key_retired=1 no_stale_ground=1 current_controls=1 next_revision=1",12)
    require(before_key==after_key,"support key mismatch")
    record("J2_real_stale_support_rejected",True)
    fallen=wait(q,lambda s:full(q,s) and s["state"]["position_cm"]["z"]<66 and s["state"]["velocity_cm_s"]["z"]<0,8)
    log("J2_support_audit_fall",old_key=before_key,start=left["state"]["position_cm"],after=fallen["state"]["position_cm"],velocity=fallen["state"]["velocity_cm_s"])
    record("J2_scoped_real_fall",True)
    from PIL import Image
    rows=re.findall(r"J2_VIEWPORT_OBSERVED result=1[^\\r\\n]*? tx=(\\d+)[^\\r\\n]*? serial=(\\d+)[^\\r\\n]*? removed=(\\d+)[^\\r\\n]*?file=([^\\r\\n]+)",native_log(q))
    require({tx for tx,serial,removed,path in rows}=={"1","2"},"actual accepted capture sequence incomplete")
    for tx,serial,removed,path in rows:
        src=Path(path.strip());require(src.is_file(),"capture absent")
        dest=OUT/("viewport-"+tx+"-"+serial+".png")
        Image.open(src).convert("RGB").save(dest)
        log("capture_artifact",tx=tx,serial=serial,removed=removed,sha256=hashlib.sha256(dest.read_bytes()).hexdigest(),path=str(dest))
'''+s[j:]
dst=F/"j2_support_probe.py";dst.write_text(s,encoding="utf-8");compile(s,str(dst),"exec")
(T/"runtime-pins.json").write_text(json.dumps({"commit":COMMIT,"candidateManifest":b.sha(B/"candidate.json"),"dll":DLL,"previousRunner":sourceRunnerSha,"newRunner":b.sha(dst)},indent=2))
m=b.prepare();code=99;assetStaged=False
try:
    b.deploy(m)
    for rel in b.dirs:
        for k,v in b.tree(ret/rel).items():b.cp(ret/rel/k,P/rel/k)
        assert all(b.sha(P/rel/k)==v for k,v in b.tree(ret/rel).items())
    assert all(b.sha(P/k)==v for k,v in candidate.items())
    b.cp(A/"Retained"/asset,P/asset);assetStaged=True
    assert b.sha(P/asset)==assetHash
    guard_protected(True)
    print("LIVE_COMBINED_DLL_AND_EXACT_MATERIAL",DLL,flush=True)
    engine=r"D:\0 Sirro\UE 5.8.1\UE_5.8"
    args=[sys.executable,"-B","-u",str(F/"preprobe_f2.py"),"--project",str(P),"--engine",engine,"--run",RUN,"--dll-sha",DLL,"--roles","standalone:1"]
    with (T/"preprobe.stdout").open("wb") as o:code=subprocess.call(args,stdout=o,stderr=subprocess.STDOUT)
    print("PREPROBE_EXIT",code,flush=True)
    if code==0:
        args=[sys.executable,"-B","-u",str(dst),"--project",str(P),"--engine",engine,"--run",RUN,"--commit",COMMIT,"--dll-sha",DLL,"--mode","standalone","--backend","D32"]
        with (T/"game.stdout").open("wb") as o:code=subprocess.call(args,stdout=o,stderr=subprocess.STDOUT)
        print("J2_GAME_EXIT",code,flush=True)
except BaseException:
    traceback.print_exc()
finally:
    b.pre.idle()
    if assetStaged:
        assert b.sha(P/asset)==assetHash and list((P/asset.parent).iterdir())==[P/asset]
        saved=T/"A3Material"/asset;saved.parent.mkdir(parents=True)
        shutil.move(P/asset,saved);(P/asset.parent).rmdir()
    if (T/"transaction.started").exists():b.restore(m)
    guard_protected();print("J2_RESTORED_C66_SAVE3_SHARED6_AND_A3_PROTECTED",flush=True)
sys.exit(code)
