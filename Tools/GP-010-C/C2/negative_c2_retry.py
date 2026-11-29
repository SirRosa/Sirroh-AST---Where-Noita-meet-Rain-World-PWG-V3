"""C2 scoped negative gate pilot. Fresh role roots only, no physical input."""
import argparse, hashlib, json, os, re, subprocess, time, uuid
from pathlib import Path
from win import Windows, OwnedJob
from core import require

ap=argparse.ArgumentParser()
ap.add_argument("--project",type=Path,required=True)
ap.add_argument("--engine",type=Path,required=True)
ap.add_argument("--run",required=True)
ap.add_argument("--commit",required=True)
ap.add_argument("--dll-sha",required=True)
ap.add_argument("--cases",required=True,help="Comma-separated case names")
ap.add_argument("--attempt-offset",type=int,required=True)
ap.add_argument("--timeout",type=float,default=240)
a=ap.parse_args()
require(10<=a.attempt_offset<=70 and 120<=a.timeout<=360,"invalid retry budget")
P=a.project.absolute()
require(re.fullmatch(r"[A-Za-z0-9_-]{1,80}",a.run),"invalid run")
R=P/"Saved"/"ChatGPT"/"PWGv3"/"GP-010"/a.run/"GP-010-C2"
BASE=R.parent/"GP-010-B"/"roles"
EXE=a.engine/"Engine"/"Binaries"/"Win64"/"UnrealEditor.exe"
MAP="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
DLL=P/"Plugins"/"AST_PWGv3"/"Binaries"/"Win64"/"UnrealEditor-AST_PWGv3.dll"
w=Windows()
before={x["path"]:x["sha256"].lower() for x in json.loads((R/"before-build-private.json").read_text(encoding="utf-8-sig")) if x["path"].startswith("Saved\\SaveGames\\")}
def hashes():
    return {str(x.relative_to(P)):w.shared_digest(x) for x in (P/"Saved"/"SaveGames").rglob("*") if x.is_file()}
def guard():
    require(hashes()==before,"production saves baseline drift")
    require(w.shared_digest(DLL)==a.dll_sha,"DLL mismatch")
require(len(before)==3,"unexpected protected saves count")
require(not w.busy(),"UE slot occupied")
guard()
out=R/("negative-runtime-retry-"+str(a.attempt_offset));out.mkdir(exist_ok=False)
cases=[
 ("no-opt-in","standalone",3,"missing_opt_in"),
 ("wrong-expected","standalone",4,"save_root_mismatch_or_reparse"),
 ("bad-attempt","standalone",100,"save_root_mismatch_or_reparse"),
 ("bad-role","unknown",1,"save_root_mismatch_or_reparse"),
 ("wrong-bridge","standalone",5,"bridge_root_mismatch"),
 ("client-host","client",9,"client_cannot_host"),
 ("standalone-listen","standalone",6,"role_net_mode_mismatch"),
]
requested=set(a.cases.split(","))
require(requested and requested <= {row[0] for row in cases},"unknown cases")
rows=[]
for name,role,attempt,reason in cases:
    if name not in requested:continue
    attempt+=a.attempt_offset
    require(not w.busy(),"UE slot occupied")
    guard()
    root=BASE/role/str(attempt)
    require(not root.exists(),"existing role root")
    for q in (root,*root.parents):
        if q.exists(): require(not q.lstat().st_file_attributes & 1024,"reparse")
    root.mkdir(parents=True,exist_ok=False)
    bridge=root/"bridge";bridge.mkdir()
    evidence=bridge if name!="wrong-bridge" else root/"OtherBridge"
    expected=root/"Saved" if name!="wrong-expected" else root/"OtherSaved"
    dest=MAP+("?listen" if name=="standalone-listen" else "")
    args=[str(EXE),str(P/"AST_V1_18.uproject"),dest,"-game","-UserDir="+str(root),
          "-PWGv3Harness","-PWGv3ExpectedSavedDir="+str(expected),"-PWGv3Run="+a.run,
          "-PWGv3Role="+role,"-PWGv3Evidence="+str(evidence),"-PWGv3Nonce="+uuid.uuid4().hex,
          "-PWGv3Commit="+a.commit,"-PWGv3Build="+a.dll_sha,"-DisablePlugins=LudusAI",
          "-windowed","-ResX=640","-ResY=360","-nullrhi","-unattended","-nosplash","-nosound",
          "-SCCProvider=None","-MULTIHOME=127.0.0.1","-Port=17781","-abslog="+str(root/"UE.log")]
    if name!="no-opt-in":args.append("-PWGv3Sandbox")
    (root/"launch.json").write_text(json.dumps(args,indent=2))
    p=None;job=OwnedJob();forced=False
    try:
        with (root/"stdout.log").open("wb") as f:p=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(P))
        job.add(p)
        print("LAUNCH",name,p.pid,flush=True)
        end=time.monotonic()+a.timeout
        while p.poll() is None and time.monotonic()<end:
            require(hashes()==before,"production saves drift")
            time.sleep(.5)
        if p.poll() is None:forced=True
    finally:
        if p is not None and p.poll() is None:
            forced=True
            w.close(p)
            try:p.wait(15)
            except subprocess.TimeoutExpired:p.kill();p.wait(10)
        job.close()
    log=(root/"UE.log").read_text(encoding="utf-8",errors="replace") if (root/"UE.log").exists() else ""
    deny="PWGv3_GATE_DENIED reason="+reason in log
    no_pawn=all(x not in log for x in ("PWGv3_GATE_OPEN","PWGv3_POSSESS","PWGv3_PHYSICAL_PROBE","PWGv3_C_INPUT_READY","PWGv3_WORLD_READY"))
    no_files=not any(root.rglob("*.sav")) and not any(root.rglob("state.json")) and not any(root.rglob("*input-ready.json"))
    fatal=bool(re.search(r"Fatal error:|LogWindows: Error:.*Critical error|Unhandled Exception|Couldn't spawn player:",log,re.I))
    # UE 5.8.1 editor -game requests exit 42 but can return 0 after normal shutdown.
    # Require explicit denial, native RequestExitWithStatus, no activation, and normal teardown.
    controlled="FPlatformMisc::RequestExitWithStatus(0, 42, PWGv3SandboxGateDenied)" in log
    clean_shutdown="LogExit: Exiting." in log and "Log file closed," in log
    row=dict(case=name,reason=reason,denied=deny,no_activation=no_pawn,no_bridge_or_save=no_files,
             controlled_request=controlled,clean_shutdown=clean_shutdown,
             fatal=fatal,forced=forced,pid=p.pid,exit=p.returncode,production_saves_match=hashes()==before,
             status="PASS" if deny and no_pawn and no_files and not fatal and not forced and controlled and clean_shutdown and p.returncode in (0,42) else "FAIL")
    rows.append(row)
    print(json.dumps(row),flush=True)
    (out/"results.json").write_text(json.dumps(rows,indent=2))
    guard()
require(all(x["status"]=="PASS" for x in rows),"negative gate failure")
print("ALL_NEGATIVE_PASS",len(rows),flush=True)
