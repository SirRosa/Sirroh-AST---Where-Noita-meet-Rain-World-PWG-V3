import json,time,subprocess,hashlib,traceback,uuid,os
from pathlib import Path
from win import Windows,OwnedJob
from core import require
P=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18");R=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-010\20261129-GP010C-01\GP-010-C")
RUN=R.parent.name; BASE=R.parent/"GP-010-B"/"roles"
EXE=Path(r"D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe")
MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
w=Windows();out=R/"negative-runtime";out.mkdir(exist_ok=False)
def hashes():return {str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
before=hashes()
expected={x["path"]:x["sha256"].lower() for x in json.loads((R/"before-build-private.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
require(before==expected,"production saves baseline drift")
require(not w.busy(),"UE slot occupied")
cases=[("no-opt-in","standalone","3","missing_opt_in"),("wrong-expected","standalone","4","save_root_mismatch_or_reparse"),("bad-attempt","standalone","100","save_root_mismatch_or_reparse"),("bad-role","unknown","1","save_root_mismatch_or_reparse")]
results=[]
for name,role,attempt,reason in cases:
    root=BASE/role/attempt
    root.mkdir(parents=True,exist_ok=False)
    for q in (root,*root.parents):require(not q.lstat().st_file_attributes & 1024,"reparse")
    bridge=root/"bridge";bridge.mkdir()
    expected_saved=root/"Saved" if name!="wrong-expected" else root/"OtherSaved"
    args=[str(EXE),str(P/"AST_V1_18.uproject"),MAP,"-game","-UserDir="+str(root),"-PWGv3Harness","-PWGv3ExpectedSavedDir="+str(expected_saved),"-PWGv3Run="+RUN,"-PWGv3Role="+role,"-PWGv3Evidence="+str(bridge),"-PWGv3Nonce="+uuid.uuid4().hex,"-DisablePlugins=LudusAI","-windowed","-ResX=640","-ResY=360","-nullrhi","-unattended","-nosplash","-nosound","-SCCProvider=None","-abslog="+str(root/"UE.log")]
    if name!="no-opt-in":args.append("-PWGv3Sandbox")
    job=OwnedJob();p=None;observed=False
    try:
        with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
        job.add(p)
        print(name,p.pid,flush=True)
        end=time.monotonic()+120
        while time.monotonic()<end:
            require(hashes()==before,"production saves drift")
            log=(root/"UE.log").read_text(encoding="utf-8",errors="replace") if (root/"UE.log").exists() else ""
            if "PWGv3_GATE_DENIED reason="+reason in log:
                observed=True;break
            if p.poll() is not None:break
            time.sleep(.5)
    finally:
        if p is not None and p.poll() is None:
            w.close(p)
            try:p.wait(15)
            except subprocess.TimeoutExpired:p.kill();p.wait(10)
        job.close()
    log=(root/"UE.log").read_text(encoding="utf-8",errors="replace") if (root/"UE.log").exists() else ""
    actual=observed and "PWGv3_GATE_OPEN" not in log and "PWGv3_POSSESS" not in log and not (bridge/"state.json").exists() and not list((root/"Saved"/"SaveGames").glob("*.sav"))
    row=dict(case=name,reason=reason,observed=observed,scope_pass=actual,pid=p.pid if p else None,exit=p.returncode if p else None,root=str(root),production_saves_match=hashes()==before)
    print(row,flush=True);results.append(row)
    (out/"results.json").write_text(json.dumps(results,indent=2))
    require(row["production_saves_match"],"production saves drift")