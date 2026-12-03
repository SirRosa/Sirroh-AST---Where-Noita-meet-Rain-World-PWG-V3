"""Single future no-Start control supervisor. No launch at import.

NOT an admission. Execute only after separate GP-025 immutable review,
exclusive Tester grant and fresh resource preflight. Use Python 3.11 -I -B.
The user requested offline preparation; this module has not run on UE.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import time
import traceback
import uuid
from pathlib import Path
if __name__=="__main__":
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from NoStartPackage import no_start_pins as p
import shutdown_control as control

CENSUS = "Get-CimInstance Win32_Process | Where-Object { $_.Name -match 'Unreal|UBT|ShaderCompile|MSBuild|^cl.exe$|^link.exe$|dotnet|AST_V1_18' } | Select-Object Name,ProcessId | ConvertTo-Json -Compress"
SCENARIO="CLOCKM0_NO_START_CONTROL"
def ps(cmd):
    a=subprocess.run(["powershell","-NoProfile","-NonInteractive","-Command",cmd],capture_output=True,encoding="utf-8",errors="strict",timeout=10)
    return {"command":cmd,"returncode":a.returncode,"stdout":a.stdout,"stderr":a.stderr}
def empty_census(value):
    return value.get("command")==CENSUS and value.get("returncode")==0 and not value.get("stdout","?").strip() and not value.get("stderr","?").strip()
def census():
    x=ps(CENSUS)
    p.require(empty_census(x),"exclusive process conflict or census failure")
    return x
def query_process(pid):
    p.require(type(pid) is int and pid>0,"PID")
    return ps("Get-CimInstance Win32_Process -Filter 'ProcessId = "+str(pid)+"' | Select-Object ProcessId,Name,ExecutablePath,CommandLine | ConvertTo-Json -Compress")
def query_module(pid):
    p.require(type(pid) is int and pid>0,"PID")
    return ps("(Get-Process -Id "+str(pid)+" -ErrorAction Stop).Modules | Where-Object {$_.ModuleName -eq 'UnrealEditor-GP020Measurement.dll'} | Select-Object ModuleName,FileName | ConvertTo-Json -Compress")
def query_object(raw):
    p.require(raw["returncode"]==0 and not raw["stderr"].strip(),"query failed")
    x=p.obj(raw["stdout"].encode("utf-8"));p.require(type(x) is dict,"unique query row")
    return x
def module_proof(pid,args,live_plugin,process_query,module_query):
    a=query_object(process_query);m=query_object(module_query)
    p.require(a["ProcessId"]==pid and a["Name"]=="UnrealEditor-Cmd.exe" and Path(a["ExecutablePath"])==Path(args[0]),"actual owned process")
    p.require(a["CommandLine"]==subprocess.list2cmdline(args),"actual command line mismatch")
    f=live_plugin/p.DLL
    p.require(m=={"ModuleName":"UnrealEditor-GP020Measurement.dll","FileName":str(f)} and p.sha(f)==p.DLL_SHA,"actual loaded module")
    return {"pid":pid,"path":str(f),"dll_sha256":p.DLL_SHA,"buildId":"55116800","engine_cl":56057345}
def copy_exact(src,dst,raw=None):
    raw=p.read(src) if raw is None else raw;p.safe(dst)
    with dst.open("xb") as f:f.write(raw)
    p.require(p.read(dst)==raw,"copy changed")
def fresh_dir(path):
    p.safe(path);path.mkdir();p.safe(path)
def require_absent(paths):
    for x in paths:
        p.safe(x);p.require(not x.exists() and not x.is_symlink(),"unexpected live path "+str(x))
def admission(path,expected_sha,manifest,manifest_sha):
    p.require(p.sha(path)==expected_sha and p.sha(manifest)==manifest_sha,"externally pinned review inputs")
    d=p.load(path);m=p.load(manifest)
    p.require(d.get("schema")=="GP020.NoStartAdmission.v1" and d.get("scenario")==SCENARIO
              and d.get("manifest_sha256")==manifest_sha and d.get("authorized") is True
              and re.fullmatch(r"[a-f0-9]{40}",d.get("decision_commit","")) is not None
              and d["decision_commit"]!="2b02d6754339020ab39df3155e506c054a71eb2d","separate future review/admission required")
    p.require(m.get("schema")=="GP020.NoStartPackage.v1" and m.get("scenario")==SCENARIO,"manifest")
    expected={"no_start_pins.py","no_start_supervisor.py","no_start_review.py","clock_batch_no_start_control.py.txt","referenceMP05-helper-prefix.py.txt","../shutdown_control.py"}
    p.require(set(m["files"])==expected and all(p.sha(p.HERE/k)==h for k,h in m["files"].items()),"package exact pins")
    run=d.get("run","");p.require(re.fullmatch(r"T03_NOSTART_[A-Z0-9_]{8,40}",run) is not None,"unique control run")
    return d

def copy_inputs(t,root):
    inp=t/"inputs";fresh_dir(inp);helper=inp/"helper";fresh_dir(helper);receiver=inp/"receiver";fresh_dir(receiver)
    batch=inp/"clock_batch_no_start_control.py"
    original=p.read(root/p.R04/"clock_batch_t03_reflected.py")
    raw=control.prepare(original)
    p.require(raw==p.read(p.HERE/"clock_batch_no_start_control.py.txt"),"exact candidate")
    copy_exact(p.HERE/"clock_batch_no_start_control.py.txt",batch,raw)
    copy_exact(root/p.OLD/"referenceMP05.py",helper/"referenceMP05.py")
    for n in p.BLOBS:copy_exact(root/p.R04/"receiver"/(n+".py"),receiver/(n+".py"))
    return batch,helper,receiver

def process_run(t,root,plugin,batch,helper,receiver,run,nonce):
    qdir=t/"run";fresh_dir(qdir);ud=qdir/"userdir";fresh_dir(ud);fresh_dir(ud/"Saved")
    args=p.launch_args(p.load(root/p.PRIOR/"run/launch.json"),qdir,batch,run,nonce)
    env_fields={"GP020_EXPECTED_SAVED":str(ud/"Saved"),"GP020_RESULT":str(qdir),"TESTER_OLD":str(helper),
                "TESTER_MAP_DIR":str(p.PROJECT/"Content/__PWGv3_Tester01_B001"),"M0_MODE":"positive","M0_RUN":run,
                "M0_NONCE":nonce,"M0_DLL_SHA256":p.DLL_SHA,"CLOCK_RECEIVER":str(receiver),"PYTHONDONTWRITEBYTECODE":"1"}
    p.write_new(qdir/"launch.json",args);p.write_new(qdir/"env.json",env_fields)
    p.write_new(qdir/"identity.json",{"run":run,"nonce":nonce,"scenario":SCENARIO,"mode":"positive","target":8})
    rec={"pid":None,"exit":None,"timeout":False,"forced_cleanup":False};q=None
    try:
        # Fresh exclusive slot, no second launch or peer termination.
        p.write_new(qdir/"prelaunch-census.json",census())
        with (qdir/"stdout.log").open("xb") as log:
            si=subprocess.STARTUPINFO();si.dwFlags|=subprocess.STARTF_USESHOWWINDOW;si.wShowWindow=0
            q=subprocess.Popen(args,cwd=p.PROJECT,env={**os.environ,**env_fields},stdout=log,stderr=subprocess.STDOUT,
                               creationflags=subprocess.CREATE_NO_WINDOW,startupinfo=si)
            rec["pid"]=q.pid;p.write_new(qdir/"process-start.json",{"pid":q.pid,"launch_sha256":p.sha(qdir/"launch.json"),"env_sha256":p.sha(qdir/"env.json")})
            deadline=time.monotonic()+210
            while q.poll() is None and time.monotonic()<deadline:
                if not (qdir/"module-verified.json").exists() and (qdir/"state.json").is_file():
                    try:state=p.load(qdir/"state.json")
                    except (OSError,ValueError):state={}
                    if state.get("phase")=="waiting":
                        a=query_process(q.pid);m=query_module(q.pid)
                        if a["returncode"]==0 and a["stdout"].strip() and m["returncode"]==0 and m["stdout"].strip():
                            proof=module_proof(q.pid,args,plugin,a,m)
                            p.write_new(qdir/"process-query.json",a);p.write_new(qdir/"module-query.json",m)
                            p.write_new(qdir/"module-verified.pending",proof)
                            (qdir/"module-verified.pending").rename(qdir/"module-verified.json")
                time.sleep(.5)
            if q.poll() is None:
                rec["timeout"]=True;rec["forced_cleanup"]=True;q.terminate()
            rec["exit"]=q.wait(timeout=20)
    except Exception:rec["error"]=traceback.format_exc()
    finally:
        if q is not None:
            try:
                if q.poll() is None:rec["forced_cleanup"]=True;q.terminate();q.wait(timeout=20)
                rec["exit"]=q.poll()
            except Exception:rec["cleanup_error"]=traceback.format_exc()
        p.write_new(qdir/"process-terminal.json",rec)
    return rec

def transaction(t,root,w,run,nonce,manifest_sha,admission_sha,runner=process_run):
    """One transaction. Injected runner only for synthetic offline tests."""
    v=w["v"];plugin=p.PROJECT/"Plugins/GP020Measurement"
    mapdir=p.PROJECT/"Content/__PWGv3_Tester01_B001"
    extra=[p.PROJECT/"Content/__ExternalActors__/__PWGv3_Tester01_B001",p.PROJECT/"Content/__ExternalObjects__/__PWGv3_Tester01_B001"]
    require_absent([t,plugin,mapdir,*extra])
    before=p.snapshot(w,root);fresh_dir(t)
    p.write_new(t/"before.json",before)
    p.write_new(t/"transaction-plan.json",{"scenario":SCENARIO,"run":run,"nonce":nonce,
        "manifest_sha256":manifest_sha,"admission_sha256":admission_sha,
        "plugin":str(plugin),"map":str(mapdir),"external_absent":[str(x) for x in extra],
        "pre_absent":True,"normal":before["normal"],"map_sha256":p.MAP_SHA})
    rec={"scenario":SCENARIO,"restored":False,"launch_attempts":0,"restore_errors":[]};moved=[]
    try:
        batch,helper,receiver=copy_inputs(t,root)
        staged=t/"plugin-stage";shutil.copytree(root/p.R04/"NormalizedPackage",staged,copy_function=shutil.copy2)
        p.require(v.verify_tree(staged,before["normal"])["files"]==19,"private plugin stage")
        fixture=t/"fixture-stage";fresh_dir(fixture);copy_exact(root/p.B030/"fixture-retained/L_NativeReference.umap",fixture/"L_NativeReference.umap")
        p.require(p.sha(fixture/"L_NativeReference.umap")==p.MAP_SHA,"private map stage")
        census();require_absent([plugin,mapdir,*extra])
        # Exact absent-before, same-volume atomic directory renames. No
        # partial live copy and never remove an unknown/changed tree.
        staged.rename(plugin);moved.append("plugin")
        fixture.rename(mapdir);moved.append("map")
        p.require(v.verify_tree(plugin,before["normal"])["files"]==19 and p.sha(mapdir/"L_NativeReference.umap")==p.MAP_SHA,"live stage")
        rec["launch_attempts"]=1
        rec["process"]=runner(t,root,plugin,batch,helper,receiver,run,nonce)
    except Exception:rec["error"]=traceback.format_exc()
    finally:
        try:
            # Owned trace daemon may take a moment to exit. No kill or
            # interference with any peer; failed census blocks rollback.
            for _ in range(20):
                try:census();break
                except ValueError:time.sleep(.5)
            p.write_new(t/"restore-census-before.json",census())
            require_absent(extra)
            if "map" in moved:
                try:
                    p.safe(mapdir);p.require({x.name for x in mapdir.iterdir()}=={"L_NativeReference.umap"} and p.sha(mapdir/"L_NativeReference.umap")==p.MAP_SHA,"changed fixture; retain for review")
                    dest=t/"fixture-retained";require_absent([dest]);mapdir.rename(dest)
                    p.require(p.sha(dest/"L_NativeReference.umap")==p.MAP_SHA,"map archive")
                except Exception:rec["restore_errors"].append(traceback.format_exc())
            if "plugin" in moved:
                try:
                    p.require(v.verify_tree(plugin,before["normal"])["files"]==19,"changed live plugin; retain for review")
                    dest=t/"plugin-retained";require_absent([dest]);plugin.rename(dest)
                    p.require(v.verify_tree(dest,before["normal"])["files"]==19,"plugin archive")
                except Exception:rec["restore_errors"].append(traceback.format_exc())
            require_absent([plugin,mapdir,*extra])
            after=p.snapshot(w,root);p.write_new(t/"after.json",after)
            p.write_new(t/"restore-census-after.json",census())
            p.require(after==before and not rec["restore_errors"],"restore inequality")
            rec["restored"]=True
        except Exception:rec["restore_errors"].append(traceback.format_exc())
        rec["before_sha256"]=p.sha(t/"before.json")
        if (t/"after.json").is_file():rec["after_sha256"]=p.sha(t/"after.json")
        p.write_new(t/"supervisor-receipt.json",rec)
    return rec

def main():
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("--admission",type=Path,required=True);a.add_argument("--admission-sha256",required=True)
    a.add_argument("--manifest-sha256",required=True);ns=a.parse_args()
    p.require(os.name=="nt" and sys.flags.optimize==0,"Windows Tester Python nonoptimized")
    manifest=p.HERE/"package-manifest.json"
    d=admission(ns.admission,ns.admission_sha256,manifest,ns.manifest_sha256)
    root=p.ROOT;w=p.guard(root,control)
    t=root/p.R04/("runtime-NOSTART-"+d["run"])
    rec=transaction(t,root,w,d["run"],uuid.uuid4().hex,ns.manifest_sha256,ns.admission_sha256)
    # This is only transport/restore completion, not a diagnostic verdict.
    terminal=rec.get("process",{})
    return 0 if (rec["restored"] and rec["launch_attempts"]==1 and "error" not in rec
                 and type(terminal.get("exit")) is int and terminal.get("timeout") is False
                 and terminal.get("forced_cleanup") is False and "error" not in terminal
                 and "cleanup_error" not in terminal) else 2
if __name__=="__main__":sys.exit(main())
