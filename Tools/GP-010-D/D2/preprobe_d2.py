"""Fresh-root real SaveGame probe before a C2 role; no gameplay or desktop input."""
import argparse, hashlib, json, os, re, subprocess, time
from pathlib import Path
from win import Windows,OwnedJob
from core import require
ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--engine",type=Path,required=True)
ap.add_argument("--run",required=True)
ap.add_argument("--dll-sha",required=True)
ap.add_argument("--roles",required=True,help="comma-separated role:attempt")
a=ap.parse_args()
P=a.project.absolute()
require(re.fullmatch(r"[A-Za-z0-9_-]{1,80}",a.run),"invalid run")
R=P/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run/"GP-010-D"
BASE=R.parent/"GP-010-B"/"roles"
CMD=a.engine/"Engine"/"Binaries"/"Win64"/"UnrealEditor-Cmd.exe"
DLL=P/"Plugins"/"AST_PWGv3"/"Binaries"/"Win64"/"UnrealEditor-AST_PWGv3.dll"
w=Windows()
before={x["path"]:x["sha256"].lower() for x in json.loads((R/"protected-before-integration-private.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
def hashes():
    return {str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
def guard():
    require(len(before)==3 and hashes()==before,"production saves baseline drift")
require(w.shared_digest(DLL)==a.dll_sha,"DLL mismatch")
guard()
out=R/"preprobes";out.mkdir(exist_ok=True)
for spec in a.roles.split(","):
    role,num=spec.split(":")
    require(role in ("standalone","host","client") and num.isdigit() and 1<=int(num)<=99 and str(int(num))==num,"invalid role")
    require(not w.busy(),"UE slot occupied")
    guard()
    root=BASE/role/num
    require(not root.exists(),"existing role root")
    for q in (root,*root.parents):
        if q.exists(): require(not q.lstat().st_file_attributes & 1024,"reparse")
    root.mkdir(parents=True,exist_ok=False)
    ev=out/(role+"-"+num);ev.mkdir(exist_ok=False)
    env=dict(os.environ,PWGV3_EXPECTED_SAVED=str(root/"Saved"),PWGV3_EVIDENCE=str(ev),PWGV3_RUN=a.run)
    args=[str(CMD),str(P/"AST_V1_18.uproject"),"-run=PythonScript","-Script="+(R/"probe_d2.py").as_posix(),"-UserDir="+str(root),
        "-DisablePlugins=LudusAI","-EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer","-unattended","-nullrhi","-nosound","-nosplash",
        "-SCCProvider=None","-stdout","-FullStdOutLogOutput","-abslog="+str(ev/"UE.log"),
        "-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorLoadingSavingSettings]:bAutoSaveEnable=False,[/Script/UnrealEd.EditorLoadingSavingSettings]:bMonitorContentDirectories=False"]
    (ev/"launch.json").write_text(json.dumps(args,indent=2))
    p=None;job=OwnedJob()
    try:
        with (ev/"stdout.log").open("wb") as f:p=subprocess.Popen(args,env=env,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
        job.add(p)
        print("PROBE_LAUNCH",role,num,p.pid,flush=True)
        end=time.monotonic()+300
        while p.poll() is None:
            guard();require(time.monotonic()<end,"probe timeout");time.sleep(.5)
        require(p.returncode==0,"probe exit "+str(p.returncode))
    finally:
        if p is not None and p.poll() is None:p.kill();p.wait(10)
        job.close()
    q=json.loads((ev/"probe-result-private.json").read_text())
    require(q["payload"] and q["delete"] and not Path(q["physical_file"]).exists() and q["root"].casefold()==str(root/"Saved").casefold(),"probe mismatch")
    require(hashlib.sha256((ev/"probe-synthetic.sav").read_bytes()).hexdigest()==q["sha256"],"probe hash mismatch")
    require(not list((root/"Saved"/"SaveGames").glob("*.sav")),"preexisting saves")
    guard()
    (ev/"verified.json").write_text(json.dumps({"pid":p.pid,"exit":p.returncode,"role":role,"attempt":num,"root":str(root),"dll_sha":a.dll_sha,"sha256":q["sha256"],"size":q["size"],"production_saves_match":True},indent=2))
    print("PROBE_VERIFIED",role,num,q["size"],flush=True)
