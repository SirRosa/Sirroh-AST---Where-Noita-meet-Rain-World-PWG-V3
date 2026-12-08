"""One new project, vendor-supported loopback MCP; only three fixed documented fixture operations.
Run ONLY in newly coordinated UE/BUILD window. Never replays prior refused operations.
No profile inspection/modification, no ATI workflow, no arbitrary external script argument.
"""
import pathlib, sys, json, time, subprocess, threading, importlib.util, hashlib, shutil, os
from prepare_cp06 import ROOT,DEP,STAGE,NEO,sha,read,hashes,require
ENGINE=pathlib.Path(r"D:/0 Sirro/UE 5.8.1/UE_5.8/Engine")
PROJECT=NEO/"NeoFixture.uproject"
SCRIPTS=("01_fixture.lua","02_retarget.lua","03_readback.lua")
PORT=9315
def save(p,v):p.write_text(json.dumps(v,indent=2,ensure_ascii=True),encoding="utf-8")
def ps(code):
    p=subprocess.run(["powershell","-NoProfile","-NonInteractive","-Command",code],capture_output=True,text=True,timeout=15,creationflags=subprocess.CREATE_NO_WINDOW)
    require(p.returncode==0,"process census failed");return p.stdout.strip()
def census():
    s=ps(r"""$ErrorActionPreference='Stop'; $p=@(Get-CimInstance Win32_Process | Where-Object { $_.Name -match '^(UnrealEditor.*|UnrealBuildTool|ShaderCompileWorker|AutomationTool|MSBuild|cl|link)\.exe$' -or ($_.Name -match '^(python.*|dotnet)\.exe$' -and $_.CommandLine -match 'neostack_native\.py|ati_neostack\.py|UnrealBuildTool|GP-040|gp040|D:[/\\]PWG' -and $_.ProcessId -ne """+str(os.getpid())+r""") } | Select-Object ProcessId,Name); ConvertTo-Json -InputObject $p -Compress""")
    require(json.loads(s)==[],"UE/BUILD/client occupied");require(not (DEP/"active.lock").exists(),"ATI lock exists")
def main():
    require(sys.argv[1:]==["--coordinated-slot"],"requires coordinated UE/BUILD window")
    require(not (ROOT/"neo-run-state.json").exists(),"run already exists; no blind replay")
    prepared=read(ROOT/"prepared.json")
    require(not any((NEO/"Content").rglob("*.uasset")),"fixture project not empty")
    for f,h in prepared["neo_controls"].items():require(sha(NEO/f)==h,"control drift")
    for name in SCRIPTS:require(sha(ROOT/"Scripts"/name)==prepared["scripts"][name],"script drift")
    require(hashes(NEO/"Plugins/NeoStackAI")==read(STAGE.parent/"manifest.json")["files"],"plugin drift")
    # Use the existing pinned JSON-RPC transport implementation only (not the ATI launcher,
    # workspace workflow or its profile operations). Official local nonbrowser MCP endpoint.
    companion=DEP/"ati_neostack.py"
    require(sha(companion)=="a2a423ede301c00067cfa2f0fcdd15702637fa13f5d8006cc239989237a6060e","transport preimage mismatch")
    spec=importlib.util.spec_from_file_location("cp06_transport",companion)
    transport=importlib.util.module_from_spec(spec);spec.loader.exec_module(transport)
    census()
    require(not any(transport.endpoint(x[0])[1]==PORT and x[2]=="LISTENING" for x in transport.netrows()),"port occupied")
    si=subprocess.STARTUPINFO();si.dwFlags|=subprocess.STARTF_USESHOWWINDOW;si.wShowWindow=6
    log=ROOT/"neo-ue.log"
    exe=ENGINE/"Binaries/Win64/UnrealEditor.exe"
    args=[str(exe),str(PROJECT),"-unattended","-nop4","-nosplash","-nosound","-NoLiveCoding","-NoAnalytics","-ddc=InstalledNoZenLocalFallback","-windowed","-ResX=1000","-ResY=600","-abslog="+str(log)]
    proc=subprocess.Popen(args,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,startupinfo=si)
    state={"pid":proc.pid,"exit":None,"completed":[],"error":None,"guard_failure":None,"tcp_samples":0}
    save(ROOT/"neo-run-state.json",state);print("UE_PID",proc.pid,flush=True)
    stop=threading.Event()
    start=time.monotonic()
    def check_network():
        require(proc.poll() is None,"owned UE exited")
        rows=[x for x in transport.netrows() if x[3]==proc.pid]
        state["tcp_samples"]+=len(rows)
        require(not any(not transport.allowed_remote(x[1]) for x in rows),"PWG-style non-loopback TCP refusal")
        for x in rows:
            if x[2]=="LISTENING":
                h,p=transport.endpoint(x[0])
                require(h in ("127.0.0.1","::1") or (p!=PORT and transport.allowed_remote(x[0])),"non-loopback listener")
                if p==PORT:require(x[0]=="127.0.0.1:9315","listener/address mismatch")
    def monitor():
        while not stop.is_set() and proc.poll() is None:
            try:check_network()
            except Exception as e:
                if proc.poll() is None:
                    state["guard_failure"]=str(e)[:160]
                    proc.terminate()
                return
            stop.wait(.5)
    mon=threading.Thread(target=monitor,daemon=True);mon.start()
    try:
        # Wait for the owned editor and its real entitlement; no requests before ready.
        while time.monotonic()-start<500:
            require(not state["guard_failure"],"network guard failed")
            check_network()
            if transport.current_listener(PORT,proc.pid) and log.exists():
                t=log.read_text(encoding="utf-8",errors="replace")
                if "Entitlement verified: source build" in t and "Engine is initialized" in t:break
            time.sleep(.5)
        else: raise RuntimeError("startup timeout")
        # Process identity is checked from its actual executable and exact project command.
        code="$p=Get-CimInstance Win32_Process -Filter 'ProcessId="+str(proc.pid)+"'; if($p){$p|Select-Object Name,ExecutablePath,CommandLine|ConvertTo-Json -Compress}"
        ident=json.loads(ps(code))
        require(ident["Name"].lower()=="unrealeditor.exe" and pathlib.Path(ident["ExecutablePath"]).resolve()==exe.resolve(),"wrong executable")
        require(str(PROJECT).replace("\\","/").lower() in ident["CommandLine"].replace("\\","/").lower(),"wrong project")
        def guard():
            require(not state["guard_failure"],"network guard failed")
            check_network();require(transport.current_listener(PORT,proc.pid),"listener PID/address mismatch")
        rpc=transport.RPC(PORT,guard)
        rpc.initialize()
        for name in SCRIPTS:
            require(time.monotonic()-start<650,"window budget exhausted")
            script=(ROOT/"Scripts"/name).read_text(encoding="utf-8")
            require(sha(ROOT/"Scripts"/name)==prepared["scripts"][name],"script drift")
            result=rpc.call("tools/call",{"name":"execute_script","arguments":{"script":script}})
            save(ROOT/(name+".result.json"),result)
            txt="\n".join(x.get("text","") for x in result.get("content",[]) if x.get("type")=="text")
            require(not result.get("isError") and not any(x in txt for x in ("[FAIL]","[ERROR]","# ERRORS","<return serialization error:")),"tool failure/refusal: "+name)
            require("[return] " in txt,"missing return: "+name)
            data=json.JSONDecoder().raw_decode(txt.split("[return] ",1)[1])[0]
            require(isinstance(data,dict),"missing object return")
            save(ROOT/(name+".readback.json"),data)
            state["completed"].append(name);save(ROOT/"neo-run-state.json",state)
            print("COMPLETE",name,flush=True)
    except Exception as e:
        state["error"]=str(e)[:220];print("STOP",state["error"],flush=True)
    finally:
        if proc.poll() is None:
            try:
                ps("$p=Get-Process -Id "+str(proc.pid)+" -ErrorAction SilentlyContinue; if($p){$null=$p.CloseMainWindow()}")
                proc.wait(timeout=45)
            except Exception:
                if proc.poll() is None:proc.terminate();proc.wait(timeout=20)
        stop.set();mon.join(timeout=12)
        state["exit"]=proc.returncode;state["elapsed"]=round(time.monotonic()-start,2)
        state["config_unchanged"]=all(sha(NEO/f)==h for f,h in prepared["neo_controls"].items())
        state["assets"]=hashes(NEO/"Content")
        save(ROOT/"neo-run-state.json",state);print(json.dumps(state),flush=True)
    return 0 if state["completed"]==list(SCRIPTS) and state["exit"]==0 and not state["error"] and not state["guard_failure"] and state["config_unchanged"] else 1
if __name__=="__main__":
    try:sys.exit(main())
    except Exception as e:print("STOP:",str(e)[:220]);sys.exit(1)
