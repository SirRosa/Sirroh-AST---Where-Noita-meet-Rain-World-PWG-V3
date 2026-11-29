import json,time,subprocess,hashlib,shutil,traceback
from pathlib import Path
from win import Windows,OwnedJob
from core import require
P=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18");R=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-010\20261129-GP010C-01\GP-010-C")
EXE=Path(r"D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe")
E=P/"Saved"/"ChatGPT"/"PWGv3"/"GP-000"/"20261128-GP000A-01"/"GP-000-E"/"E2"/"E2-final-saves"/"Host"
w=Windows();out=R/"v2-regression";out.mkdir(exist_ok=False)
root=out/"isolated";root.mkdir();saved=root/"Saved"/"SaveGames";saved.mkdir(parents=True)
for q in (root,*root.parents):require(not q.lstat().st_file_attributes & 1024,"reparse")
def hashes():return {str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
before=hashes()
expected={x["path"]:x["sha256"].lower() for x in json.loads((R/"before-build-private.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
require(before==expected,"production saves baseline drift")
require(not w.busy(),"UE slot occupied")
source_hashes={"SirrohCharacter.sav":"7fd7e55500f06113497fb27642f7fb22dda8c537ccc47e761d4a1792c1379849","PWGv2_GP000E_Host_01.sav":"39262fb5940a1d7891e54991d8be19dba97e3f62e58f6afffc7b5a410a91d2f2","PWGv2_Test.sav":"bcde22badbfa3e106a44f0e26a1870a9880396e3b1366a3c1c95add04d138a49"}
for name,sha in source_hashes.items():
    require(w.shared_digest(E/name)==sha,"E2 fixture drift")
    shutil.copyfile(E/name,saved/name)
    require(w.shared_digest(saved/name)==sha,"copy mismatch")
args=[str(EXE),str(P/"AST_V1_18.uproject"),"/Game/Levels/L_SirrohGameplay","-game","-UserDir="+str(root),"-SirrohSkipMainMenu","-DisablePlugins=LudusAI","-windowed","-ResX=1280","-ResY=720","-d3d12","-nosplash","-nosound","-SCCProvider=None","-abslog="+str(out/"UE.log")]
(out/"launch.json").write_text(json.dumps(args,indent=2))
job=OwnedJob();p=None;applied=[];err=None
try:
    with (out/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
    job.add(p);print("launch",p.pid,flush=True)
    end=time.monotonic()+120
    while time.monotonic()<end:
        require(hashes()==before,"production saves drift")
        log=(out/"UE.log").read_text(encoding="utf-8",errors="replace") if (out/"UE.log").exists() else ""
        applied=[x for x in log.splitlines() if "CharacterIdentity applied" in x]
        if applied:break
        if p.poll() is not None:break
        time.sleep(.5)
except BaseException as e:err=str(e)
finally:
    if p is not None and p.poll() is None:
        w.close(p)
        try:p.wait(15)
        except subprocess.TimeoutExpired:p.kill();p.wait(10)
    job.close()
    after=hashes()
    log=(out/"UE.log").read_text(encoding="utf-8",errors="replace") if (out/"UE.log").exists() else ""
    actual=dict(pid=p.pid if p else None,exit=p.returncode if p else None,profile_applied=applied,suppressed="PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED" in log,production_saves_match=after==before,source_e2_match=all(w.shared_digest(E/k)==v for k,v in source_hashes.items()),error=err)
    (out/"result.json").write_text(json.dumps(actual,indent=2))
    print(actual,flush=True)
    require(after==before,"production saves drift")