import json,time,subprocess,hashlib,traceback,uuid,os
from pathlib import Path
from win import Windows,OwnedJob
from core import require
P=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18");R=Path(r"D:\0 Sirro\Unreal Projects\AST_V1_18\Saved\ChatGPT\PWGv3\GP-010\20261129-GP010C-01\GP-010-C")
RUN=R.parent.name; BASE=R.parent/"GP-010-B"/"roles"
EXE=Path(r"D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe")
CMD=EXE.with_name("UnrealEditor-Cmd.exe")
MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
COMMIT="92701ef6ac1ae2829f41467324ab2e80f8bc8887"
w=Windows();out=R/"standalone-preprobe-2";out.mkdir(exist_ok=False);port=17779
build=hashlib.sha256((P/"Plugins"/"AST_PWGv3"/"Binaries"/"Win64"/"UnrealEditor-AST_PWGv3.dll").read_bytes()).hexdigest()
def log(kind,**data):
    with (out/"events.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(dict(kind=kind,utc=time.time(),**data))+"\n")
    print(kind,data,flush=True)
def hashes():
    return {str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
before=hashes()
expected={x["path"]:x["sha256"].lower() for x in json.loads((R/"before-build-private.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
require(before==expected,"production saves baseline drift")
require(not w.busy(),"UE slot occupied")
def guard():
    require(hashes()==before,"production saves drift")
def probe(role,attempt):
    root=BASE/role/str(attempt);root.mkdir(parents=True,exist_ok=False)
    for q in (root,*root.parents):require(not q.lstat().st_file_attributes & 1024,"reparse")
    ev=out/("preprobe-"+role+"-"+str(attempt));ev.mkdir()
    env=dict(os.environ,PWGV3_EXPECTED_SAVED=str(root/"Saved"),PWGV3_EVIDENCE=str(ev))
    args=[str(CMD),str(P/"AST_V1_18.uproject"),"-run=PythonScript","-Script="+(R/"probe_c.py").as_posix(),"-UserDir="+str(root),"-DisablePlugins=LudusAI","-EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer","-unattended","-nullrhi","-nosound","-nosplash","-SCCProvider=None","-stdout","-FullStdOutLogOutput","-abslog="+str(ev/"UE.log"),"-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorLoadingSavingSettings]:bAutoSaveEnable=False,[/Script/UnrealEd.EditorLoadingSavingSettings]:bMonitorContentDirectories=False"]
    with (ev/"stdout.log").open("wb") as f:
        p=subprocess.Popen(args,env=env,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
        log("probe_launch",role=role,attempt=attempt,pid=p.pid)
        try:
            end=time.monotonic()+120
            while p.poll() is None:
                guard();require(time.monotonic()<end,"probe timeout");time.sleep(.5)
            require(p.returncode==0,"probe exit "+str(p.returncode))
        finally:
            if p.poll() is None:p.kill();p.wait(10)
    q=json.loads((ev/"probe-result-private.json").read_text())
    require(q["payload"] and q["delete"] and not Path(q["physical_file"]).exists() and q["root"].casefold()==str(root/"Saved").casefold(),"probe mismatch")
    require(hashlib.sha256((ev/"probe-synthetic.sav").read_bytes()).hexdigest()==q["sha256"],"probe hash mismatch")
    log("probe_verified",role=role,attempt=attempt,size=q["size"],sha256=q["sha256"])
    return root

probe('standalone',2)