"""Native UE oracle build/run in separately coordinated slot; no NeoStack or profile operations."""
import pathlib, json, sys, os, subprocess, time, ipaddress
from prepare_cp06 import ROOT,ORACLE,read,hashes,sha,require
from run_neo_fixture import census,ENGINE
PROJECT=ORACLE/"CP06Oracle.uproject"
TESTS=("CP06.IK.ActualSolve","CP06.IK.RetargetOutput")
def save(path,value):path.write_text(json.dumps(value,indent=2),encoding="utf-8")
def verify():
    prepared=read(ROOT/"prepared.json")
    require(hashes(ORACLE/"Source")==prepared["oracle_sources"],"oracle source drift")
    require(sha(PROJECT)==prepared["oracle_descriptor"],"oracle descriptor drift")
    require(not (ORACLE/"Plugins/NeoStackAI").exists(),"oracle must be independent of NeoStack")
    require(hashes(ORACLE/"Content/_CP06")==read(ROOT/"oracle-assets.json"),"oracle assets drift")
def run_build():
    require(not (ROOT/"oracle-build.json").exists(),"build receipt exists; no blind replay")
    census();verify()
    build=ENGINE/"Build/BatchFiles/Build.bat"
    require(build.is_file(),"installed build tool absent")
    args=[str(build),"CP06OracleEditor","Win64","Development","-Project="+str(PROJECT),"-NoEngineChanges","-NoHotReloadFromIDE"]
    log=ROOT/"oracle-build.log"
    with log.open("xb") as out:
        p=subprocess.Popen(args,stdout=out,stderr=subprocess.STDOUT,stdin=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW)
        save(ROOT/"oracle-build.json",{"pid":p.pid,"exit":None,"args":args})
        print("BUILD_PID",p.pid,flush=True)
        started=time.monotonic()
        # Do not interrupt an active compile. The operator can inspect the persistent PID/log.
        code=p.wait()
    verify()
    save(ROOT/"oracle-build.json",{"pid":p.pid,"exit":code,"elapsed":round(time.monotonic()-started,2),"log_sha256":sha(log),"args":args})
    print("BUILD_EXIT",code,flush=True)
    return code
def network(pid):
    r=subprocess.run(["netstat","-ano"],capture_output=True,text=True,errors="replace",creationflags=subprocess.CREATE_NO_WINDOW,timeout=10)
    require(r.returncode==0,"netstat failed")
    rows=[a for s in r.stdout.splitlines() if len(a:=s.split())==5 and a[0].upper()=="TCP" and a[4]==str(pid)]
    for a in rows:
        h=ipaddress.ip_address(a[2].rsplit(":",1)[0].strip("[]").split("%")[0])
        require(h.is_loopback or h.is_unspecified or bool(getattr(h,"ipv4_mapped",None) and h.ipv4_mapped.is_loopback),"non-loopback TCP")
    return len(rows)
def run_tests():
    require(read(ROOT/"oracle-build.json")["exit"]==0,"oracle build not accepted")
    require(not (ROOT/"oracle-run.json").exists(),"run receipt exists; no blind replay")
    census();verify()
    exe=ENGINE/"Binaries/Win64/UnrealEditor.exe"
    log=ROOT/"oracle-ue.log"; report=ROOT/"OracleReport"
    args=[str(exe),str(PROJECT),"-unattended","-nop4","-nosplash","-nosound","-NoLiveCoding","-NoAnalytics","-ddc=InstalledNoZenLocalFallback","-windowed","-ResX=1000","-ResY=600","-abslog="+str(log),"-ReportExportPath="+str(report),"-ExecCmds=Automation RunTest "+"+".join(TESTS)+";Quit"]
    si=subprocess.STARTUPINFO();si.dwFlags|=subprocess.STARTF_USESHOWWINDOW;si.wShowWindow=6
    proc=subprocess.Popen(args,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,startupinfo=si)
    state={"pid":proc.pid,"exit":None,"tests":list(TESTS),"tcp_samples":0,"error":None}
    save(ROOT/"oracle-run.json",state);print("ORACLE_UE_PID",proc.pid,flush=True)
    started=time.monotonic()
    try:
        while proc.poll() is None:
            state["tcp_samples"]+=network(proc.pid)
            require(time.monotonic()-started<720,"owned oracle time limit")
            time.sleep(.5)
    except Exception as e:
        state["error"]=str(e)[:200]
    finally:
        if proc.poll() is None:proc.terminate();proc.wait(timeout=20)
        state["exit"]=proc.returncode
        state["elapsed"]=round(time.monotonic()-started,2)
        verify()
        if log.exists():state["log_sha256"]=sha(log)
        if (report/"index.json").exists():state["report_sha256"]=sha(report/"index.json")
        save(ROOT/"oracle-run.json",state)
        print(json.dumps(state),flush=True)
    return 0 if state["exit"]==0 and not state["error"] and "report_sha256" in state else 1
def main():
    require(len(sys.argv)==3 and sys.argv[1] in ("build","test") and sys.argv[2]=="--coordinated-slot","requires coordinated UE/BUILD window; choose build or test")
    return run_build() if sys.argv[1]=="build" else run_tests()
if __name__=="__main__":
    try:sys.exit(main())
    except Exception as e:print("STOP:",str(e)[:200]);sys.exit(1)
