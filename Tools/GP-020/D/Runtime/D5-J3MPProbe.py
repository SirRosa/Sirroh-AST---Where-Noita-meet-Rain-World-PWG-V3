# J2 actual standalone scene probe. Run only under admitted Slot04.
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
assert len(b.verifyC())==3 and len(candidate)==126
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
# Reuse the already executed and audited Scene01 runner, not a new process-control implementation.
SOURCE=P/"Saved/ChatGPT/PWGv3/GP-010/20261201-GP020D4-J2Scene01/GP-010-F/j2_scene_probe.py"
sourceRunnerSha=b.sha(SOURCE)
assert sourceRunnerSha=="677d7735ba1e2f578fdf28e58f8e4478c8f08d164b2b416092c0834aa5f0dcea"
s=SOURCE.read_text(encoding="utf-8").replace("20261201-GP020D4-J2Scene01",RUN)
assert s.count('"-PWGv3J2RejectFirstRemoval"')==1
s=s.replace('"-PWGv3J2RejectFirstRemoval"','"-PWGv3J3TerrainMP"')
s=s.replace('choices=("standalone",)','choices=("mp",)')
s=s.replace('width=1280;height=720','width=880;height=540')
s=s.replace('("680" if role=="client" else "10")','("920" if role=="client" else "10")')
i=s.index('def mp():')
j=s.index('guard();protected();require(w.shared_digest(DLL)',i)
assert j>i
s=s[:i]+'''def mp():
    h=launch("host",a.attempt)
    cmd(h,"init",world_id=uuid.uuid4().hex)
    c=launch("client",a.attempt)
    wait(h,lambda s:peer(s,c["initial"]["player_id"]) is not None,45)
    cmd(h,"reset",seed=847,x=-440,z=126,scenario="GP010A_Control")
    hs=writer(h,"J3-host-preactive");cs=writer(c,"J3-client-preactive")
    for q,s,x in ((h,hs,-440),(c,cs,-240)):
        v=s["state"]
        log("J3_actual_ast_descriptor",role=q["role"],radius=v["capsule_radius_cm"],half=v["capsule_half_height_cm"],position=v["position_cm"],pawn=v["pawn_class"],generation=s["pawn_epoch"])
        require(v["capsule_radius_cm"]==30 and v["capsule_half_height_cm"]==86,"actual scaled capsule changed")
        require(abs(v["position_cm"]["x"]-x)<=1 and abs(v["position_cm"]["z"]-126)<=1,"native preactive pose differs")
    post(h,"F9")
    until_log(h,r"J2_VIEWPORT_OBSERVED result=1[^\\r\\n]* tx=1 ",30)
    until_log(c,r"J2_VIEWPORT_OBSERVED result=1[^\\r\\n]* tx=1 ",35)
    until_log(h,r"J3_SERVER_CLIENT_INSTALLED player=\\d+ tx=1 ",20)
    until_log(h,r"J3_AUTHORITY_RECEIPT[^\\r\\n]*tx=1[^\\r\\n]*interactive=1",10)
    record("J3_initial_two_role_viewport_and_ack",True)
    def settled(q):
        return wait(q,lambda s:full(q,s) and s["state"]["grounded"] and abs(s["state"]["velocity_cm_s"]["x"])<3 and abs(s["state"]["position_cm"]["z"]-116)<2,12)
    startH=settled(h);startC=settled(c)
    log("J3_real_grounded",host=startH["state"]["position_cm"],client=startC["state"]["position_cm"])
    post(c,"F10")
    until_log(h,r"J3_SERVER_REMOVAL[^\\r\\n]*local=0 tx=1[^\\r\\n]*status=0 ",10)
    require("J3_SERVER_CLIENT_INSTALLED" in native_log(h),"lost admission")
    record("J3_remote_out_of_range_denied",True)
    post(h,"A",.40,lambda s:s and s["state"]["position_cm"]["x"]<-490)
    hAt=settled(h)
    require(hAt["state"]["position_cm"]["x"]<startH["state"]["position_cm"]["x"]-5,"host native input not observed")
    record("J3_host_native_motion",True)
    for n in range(6):
        at=settled(c);x=at["state"]["position_cm"]["x"]
        if -130<x<130:break
        post(c,"D" if x<=-130 else "A",.65 if n==0 else .30,lambda s:s and -110<s["state"]["position_cm"]["x"]<100)
    at=settled(c);x=at["state"]["position_cm"]["x"]
    require(-130<x<130 and x>startC["state"]["position_cm"]["x"]+5,"client native motion/removal reach")
    record("J3_remote_native_motion",True)
    log("J3_before_removal",host=hAt["state"]["position_cm"],client=at["state"]["position_cm"])
    post(c,"F10")
    until_log(h,r"J3_SERVER_REMOVAL[^\\r\\n]*local=0 tx=1[^\\r\\n]*status=4 request=1",10)
    until_log(h,r"J2_VIEWPORT_OBSERVED result=1[^\\r\\n]* tx=2 ",25)
    until_log(c,r"J2_VIEWPORT_OBSERVED result=1[^\\r\\n]* tx=2 ",35)
    until_log(h,r"J3_SERVER_CLIENT_INSTALLED player=\\d+ tx=2 ",20)
    record("J3_remote_authorized_commit_both_viewports",True)
    afterH=settled(h)
    fallen=wait(c,lambda s:full(c,s) and s["state"]["position_cm"]["z"]<66 and s["state"]["velocity_cm_s"]["z"]<0,8)
    require(abs(afterH["state"]["position_cm"]["z"]-hAt["state"]["position_cm"]["z"])<2,"unaffected host lost ground")
    log("J3_real_fall",host=afterH["state"]["position_cm"],client=fallen["state"]["position_cm"],velocity=fallen["state"]["velocity_cm_s"])
    record("J3_both_real_physics",True)
    from PIL import Image
    for q in (h,c):
        rows=re.findall(r"J2_VIEWPORT_OBSERVED result=1[^\\r\\n]*? tx=(\\d+)[^\\r\\n]*? serial=(\\d+)[^\\r\\n]*? removed=(\\d+)[^\\r\\n]*?file=([^\\r\\n]+)",native_log(q))
        require({tx for tx,serial,removed,path in rows}=={"1","2"},"capture sequence incomplete "+q["role"])
        for tx,serial,removed,path in rows:
            src=Path(path.strip());require(src.is_file(),"capture absent")
            dest=OUT/(q["role"]+"-viewport-"+tx+"-"+serial+".png")
            Image.open(src).convert("RGB").save(dest)
            log("capture_artifact",role=q["role"],tx=tx,serial=serial,removed=removed,sha256=hashlib.sha256(dest.read_bytes()).hexdigest(),path=str(dest))
    close(c)
    close(h)
'''+s[j:]
dst=F/"j3_mp_probe.py";dst.write_text(s,encoding="utf-8");compile(s,str(dst),"exec")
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
    args=[sys.executable,"-B","-u",str(F/"preprobe_f2.py"),"--project",str(P),"--engine",engine,"--run",RUN,"--dll-sha",DLL,"--roles","host:1,client:1"]
    with (T/"preprobe.stdout").open("wb") as o:code=subprocess.call(args,stdout=o,stderr=subprocess.STDOUT)
    print("PREPROBE_EXIT",code,flush=True)
    if code==0:
        args=[sys.executable,"-B","-u",str(dst),"--project",str(P),"--engine",engine,"--run",RUN,"--commit",COMMIT,"--dll-sha",DLL,"--mode","mp","--backend","D32"]
        with (T/"game.stdout").open("wb") as o:code=subprocess.call(args,stdout=o,stderr=subprocess.STDOUT)
        print("J3_GAME_EXIT",code,flush=True)
except BaseException:
    traceback.print_exc()
finally:
    b.pre.idle()
    if assetStaged:
        assert b.sha(P/asset)==assetHash and list((P/asset.parent).iterdir())==[P/asset]
        saved=T/"A3Material"/asset;saved.parent.mkdir(parents=True)
        shutil.move(P/asset,saved);(P/asset.parent).rmdir()
    if (T/"transaction.started").exists():b.restore(m)
    guard_protected();print("J3_RESTORED_C66_SAVE3_SHARED6_AND_A3_PROTECTED",flush=True)
sys.exit(code)