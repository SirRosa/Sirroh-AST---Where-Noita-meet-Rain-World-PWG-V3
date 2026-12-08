"""Native UE automation, owned disposable project, no ATI invocation or profile edits."""
import pathlib, json, hashlib, shutil, subprocess, sys, os, time, stat, ipaddress
ROOT=pathlib.Path(__file__).resolve().parent
DEP=pathlib.Path(r"D:/0 Sirro/ATI-H1-20261201/Deployment")
STAGE=DEP/"Stage/4.0.17/NeoStackAI"
TEMPLATE=DEP/"Workspaces/ATI-D/ready"
ENGINE=pathlib.Path(r"D:/0 Sirro/UE 5.8.1/UE_5.8/Engine")
PROJECT=ROOT/"VendorTests"
TESTS=["NeoStack.ControlRig.PinBridgeUndo","NeoStack.ControlRig.NestedRefusalPreservesOuter","NeoStack.IKRetarget.OverrideSetUndo","NeoStack.IKRetarget.OverrideRefusals","NeoStack.IKRetarget.OverrideSetHierarchy","NeoStack.IKRetarget.BatchGate"]
def require(b,s):
    if not b: raise RuntimeError(s)
def read(p): return json.loads(p.read_text(encoding="utf-8-sig"))
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def save(p,v): p.write_text(json.dumps(v,indent=2),encoding="utf-8")
def safe(p):
    for q in (p,*p.parents):
        if q.exists():
            require(not (getattr(q.lstat(),"st_file_attributes",0)&stat.FILE_ATTRIBUTE_REPARSE_POINT),"reparse point: "+str(q))
def hashes(p):
    safe(p)
    out={}
    for f in p.rglob("*"):
        require(not (getattr(f.lstat(),"st_file_attributes",0)&stat.FILE_ATTRIBUTE_REPARSE_POINT),"reparse point in stage")
        if f.is_file(): out[f.relative_to(p).as_posix()]=sha(f)
    return out
def ps(code):
    p=subprocess.run(["powershell","-NoProfile","-NonInteractive","-Command",code],capture_output=True,text=True,timeout=15,creationflags=subprocess.CREATE_NO_WINDOW)
    require(p.returncode==0,"process census failed")
    return p.stdout.strip()
def census():
    s=ps(r"""$ErrorActionPreference='Stop'; $p=@(Get-CimInstance Win32_Process | Where-Object { $_.Name -match '^(UnrealEditor.*|UnrealBuildTool|ShaderCompileWorker|AutomationTool|MSBuild|cl|link)\.exe$' -or ($_.Name -match '^(python.*|dotnet)\.exe$' -and $_.CommandLine -match 'neostack_native\.py|ati_neostack\.py|UnrealBuildTool|GP-040|gp040|D:[/\\]PWG' -and $_.ProcessId -ne """+str(os.getpid())+r""") } | Select-Object ProcessId,Name); ConvertTo-Json -InputObject $p -Compress""")
    require(json.loads(s)==[],"UE/BUILD/client occupied: "+s)
    require(not (DEP/"active.lock").exists(),"ATI lock exists")
def tcp():
    p=subprocess.run(["netstat","-ano"],capture_output=True,text=True,errors="replace",creationflags=subprocess.CREATE_NO_WINDOW,timeout=10)
    require(p.returncode==0,"netstat failed")
    return [x for l in p.stdout.splitlines() if len(x:=l.split())==5 and x[0].upper()=="TCP" and x[-1].isdigit()]
def host(s):
    return ipaddress.ip_address(s.rsplit(":",1)[0].strip("[]").split("%")[0])
def local(s):
    i=host(s); return i.is_loopback or i.is_unspecified or bool(getattr(i,"ipv4_mapped",None) and i.ipv4_mapped.is_loopback)
def main():
    require(not PROJECT.exists(),"test project already exists; no blind replay")
    census()
    require(not any(x[1].endswith(":9315") and x[3]=="LISTENING" for x in tcp()),"MCP port occupied")
    m=read(STAGE.parent/"manifest.json")
    require(m["version"]=="4.0.17" and m["build_id"]=="55116800","stage pin mismatch")
    require(read(ENGINE/"Binaries/Win64/UnrealEditor.modules")["BuildId"]==m["build_id"],"engine mismatch")
    require(hashes(STAGE)==m["files"],"stage integrity mismatch")
    mark=read(TEMPLATE/"ati-owner.json")
    for rel,h in mark["control"].items(): require(sha(TEMPLATE/rel)==h,"template control mismatch")
    safe(ROOT)
    require(shutil.disk_usage(ROOT).free>40*1024**3,"disk headroom")
    PROJECT.mkdir()
    (PROJECT/"Config").mkdir()
    (PROJECT/"Plugins").mkdir()
    (PROJECT/"Content").mkdir()
    shutil.copyfile(TEMPLATE/"ATIH1.uproject",PROJECT/"VendorTests.uproject")
    for rel in ("Config/DefaultEngine.ini","Config/DefaultNeoStackAI.ini"):
        shutil.copyfile(TEMPLATE/rel,PROJECT/rel)
    shutil.copytree(STAGE,PROJECT/"Plugins/NeoStackAI")
    require(hashes(PROJECT/"Plugins/NeoStackAI")==m["files"],"copied plugin mismatch")
    config_before={str(f.relative_to(PROJECT)):sha(f) for f in [PROJECT/"VendorTests.uproject",*sorted((PROJECT/"Config").glob("*.ini"))]}
    log=ROOT/"ue.log"
    report=ROOT/"AutomationReport"
    args=[str(ENGINE/"Binaries/Win64/UnrealEditor.exe"),str(PROJECT/"VendorTests.uproject"),"-unattended","-nop4","-nosplash","-nosound","-NoLiveCoding","-NoAnalytics","-ddc=InstalledNoZenLocalFallback","-windowed","-ResX=1000","-ResY=600","-abslog="+str(log),"-ReportExportPath="+str(report),"-ExecCmds=Automation RunTest "+"+".join(TESTS)+";Quit"]
    census()
    require(not any(x[1].endswith(":9315") and x[3]=="LISTENING" for x in tcp()),"MCP port occupied")
    save(ROOT/"preflight.json",{"stage_files":len(m["files"]),"stage_version":m["version"],"config_hashes":config_before,"free_bytes":shutil.disk_usage(ROOT).free,"tests":TESTS,"args":args,"profile":"existing profile used normally by vendor; no manual profile operations","slot":"fresh census empty"})
    si=subprocess.STARTUPINFO();si.dwFlags|=subprocess.STARTF_USESHOWWINDOW;si.wShowWindow=6
    proc=subprocess.Popen(args,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,startupinfo=si)
    print("UE_PID",proc.pid,flush=True)
    state={"pid":proc.pid,"exit":None,"tcp_samples":0,"guard_failure":None,"timed_out":False,"elapsed":0}
    save(ROOT/"run-state.json",state)
    start=time.monotonic(); last=0
    try:
        while proc.poll() is None:
            rows=[x for x in tcp() if int(x[4])==proc.pid]
            state["tcp_samples"]+=len(rows)
            if any(not local(x[2]) or (x[3]=="LISTENING" and (not local(x[1]) or (x[1].endswith(":9315") and x[1]!="127.0.0.1:9315"))) for x in rows):
                state["guard_failure"]="non-loopback TCP observed; owned editor stopped"
                break
            elapsed=time.monotonic()-start
            if elapsed>720:
                state["timed_out"]=True
                break
            if elapsed-last>=15:
                print("UE_ALIVE",proc.pid,"seconds",round(elapsed),"log_bytes",log.stat().st_size if log.exists() else 0,flush=True)
                last=elapsed
            time.sleep(.5)
    except Exception as e:
        state["guard_failure"]="monitor error: "+str(e)[:160]
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=20)
        state["exit"]=proc.returncode
        state["elapsed"]=round(time.monotonic()-start,2)
        state["config_after"]={r:sha(PROJECT/r) for r in config_before}
        state["config_unchanged"]=state["config_after"]==config_before
        state["report_exists"]=(report/"index.json").exists()
        state["test_asset_files"]=[f.relative_to(PROJECT).as_posix() for f in (PROJECT/"Content").rglob("*") if f.is_file() and f.suffix==".uasset"]
        save(ROOT/"run-state.json",state)
        print(json.dumps(state),flush=True)
    return 0 if state["exit"]==0 and not state["guard_failure"] and not state["timed_out"] else 1
if __name__=="__main__":
    try: sys.exit(main())
    except Exception as e:
        print("STOP:",str(e),file=sys.stderr,flush=True)
        sys.exit(1)
