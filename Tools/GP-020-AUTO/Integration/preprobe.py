"""Separate reviewed preprobe stage. Never launch legacy Popen preprobe script.
Uses the actual GP-010-D probe payload script and containment, not gameplay.
"""
import argparse, os, sys, time, shutil, json
from pathlib import Path
from native_session import *

def preprobe_argv(project,engine,root,ev,script):
    # NullRHI is confined to this separately approved PythonScript commandlet.
    # It is never a fallback for the rendered native gameplay profile.
    return [str(engine/"Engine/Binaries/Win64/UnrealEditor-Cmd.exe"),str(project/PROJECT),
        "-run=PythonScript","-Script="+script.as_posix(),"-UserDir="+str(root),
        "-DisablePlugins=LudusAI","-EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer",
        "-unattended","-nullrhi","-RenderOffScreen","-nosound","-nosplash","-SCCProvider=None",
        "-stdout","-FullStdOutLogOutput","-abslog="+str(ev/"UE.log"),
        "-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorLoadingSavingSettings]:bAutoSaveEnable=False,[/Script/UnrealEd.EditorLoadingSavingSettings]:bMonitorContentDirectories=False"]

# Observed real UE5.8.1 commandlet startup files, private UserDir only.
ALLOWED_INTERMEDIATE={
    "PipInstall/extra_urls.txt","PipInstall/merged_requirements.in","PipInstall/pyreqs_plugins.list",
    "PipInstall/Lib/site-packages/plugin_site_package.pth",
    "ShaderAutogen/PCD3D_SM5/AutogenShaderHeaders.ush",
    "ShaderAutogen/PCD3D_SM6/AutogenShaderHeaders.ush"}
def wait_job_empty(owner,audit,deadline):
    rows=[]
    while True:
        audit.check();n=owner.active();rows.append({"utc":utc(),"active":n})
        if n==0:return rows
        require(time.monotonic()<deadline,"commandlet descendants did not self-exit in bounded grace")
        time.sleep(.05)
def archive_intermediate(rr,ev):
    rr=clean_path(rr);ev=clean_path(ev)
    require(set(p.name for p in rr.iterdir())<= {"Saved","Intermediate"} and (rr/"Saved").is_dir(),"unexpected private preprobe artifacts")
    src=child(rr/"Intermediate",rr);dst=child(ev/"startup-intermediate",ev)
    rows=[]
    if src.exists():
        require(src.is_dir() and not dst.exists(),"private Intermediate archive path")
        for f in sorted(src.rglob("*")):
            child(f,src)
            if f.is_file():
                rel=f.relative_to(src).as_posix()
                require(rel in ALLOWED_INTERMEDIATE,"unexpected private startup artifact: "+rel)
                rows.append({"path":rel,"bytes":f.stat().st_size,"sha256":digest(f)})
            else:require(f.is_dir(),"unexpected startup artifact type")
        shutil.move(str(src),str(dst))
        require(all(digest(child(dst/r["path"],dst))==r["sha256"] for r in rows),"archive changed")
    publish(ev/"startup-intermediate.json",rows)
    require({p.name for p in rr.iterdir()}=={"Saved"},"role root not fresh")
    return digest(ev/"startup-intermediate.json")

def run(c,project,engine,approval,sha):
    c=config_validate(c,"preprobe")
    project,engine,root=paths(project,engine,c)
    require(os.name=="nt","reviewed preprobe Windows only")
    _,reviews=approval_check(c,project,engine,root,approval,sha,"preprobe")
    # Independent review must cover the exact commandlet and payload BEFORE
    # either process starts. Source review is not a claim of prior runtime proof.
    review=reviews["offscreen_launch_review"]
    script=clean_path(Path(__file__).resolve().parents[2]/"GP-010-D/D2/probe_d2.py")
    require(script.is_file() and review.get("probe_script_sha256")==digest(script)
            and review.get("commandlet_reviewed_safe") is True
            and review.get("commandlet_exe_sha256")==c["engine_files"]["Engine/Binaries/Win64/UnrealEditor-Cmd.exe"],
            "separate commandlet prelaunch safety review missing")
    build_check(project,engine,c)
    backend=PassiveFiles()
    require(not backend.busy(),"UE/build slot occupied")
    require(shutil.disk_usage(project).free>=10*1024**3,"disk preflight");admit_resources(c)
    def protected():
        return {"saves":inventory(project,["Saved/SaveGames"],backend.shared_digest),
            "writers":inventory(project,set(KNOWN_WRITERS)|set(c["protected_paths"]),backend.shared_digest),
            "metadata":metadata(project)}
    before=protected()
    require(before==reviews["protected_baseline"],"preprobe baseline drift")
    require(not root.exists(),"preprobe root already exists; no reuse")
    root.mkdir()
    evbase=root.parent/"GP-010-D/preprobes";evbase.mkdir(parents=True,exist_ok=False)
    publish(evbase/"reservation.json",{"run_id":c["run_id"],"approval_sha256":sha,"config_sha256":canonical_hash(c)})
    owner=None;audit=None;manifest={};rows=[];status="FAIL";error=None
    start=time.monotonic()
    try:
        owner=OwnedNative(c["max_private_bytes"],c["max_processes"])
        audit=VisibilityAudit(owner,start+c["session_timeout_s"],evbase/"stop.flag",
            lambda:resource_guard(c,evbase/"resource-stop.json"),focus_policy=config_policy(c));audit.start()
        for role in roles(c):
            require(not backend.busy(),"UE slot occupied before probe");admission=admit_resources(c)
            rr=role_root(root,role,1);rr.parent.mkdir(parents=True)
            backend.private_acl(rr)
            ev=evbase/(role+"-1");backend.private_acl(ev)
            args=preprobe_argv(project,engine,rr,ev,script)
            publish(ev/"launch.json",args);publish(ev/"resource-admission.json",admission)
            env=dict(os.environ,PWGV3_EXPECTED_SAVED=str(rr/"Saved"),PWGV3_EVIDENCE=str(ev),PWGV3_RUN=c["run_id"])
            p=owner.launch(args,project,audit,env)
            end=min(start+c["session_timeout_s"],time.monotonic()+300)
            samples=[]
            while p.poll() is None:
                audit.check()
                require(time.monotonic()<end and not (evbase/"stop.flag").exists(),"preprobe timeout/cancel")
                m=system_memory();require(memory_ok(c,m),"preprobe physical/commit reserve")
                require(inventory(project,["Saved/SaveGames"],backend.shared_digest)==before["saves"],"production saves changed")
                sample=owner.sample(p);samples.append({**sample,**m})
                require(sample["private_commit_bytes"]<=c["max_private_bytes"],"probe memory budget")
                time.sleep(.25)
            audit.check();require(p.returncode==0,"actual commandlet exit "+str(p.returncode))
            # Process handle can signal before all Job accounting settles. No kill-to-pass.
            publish(ev/"resources.json",samples)
            drain=wait_job_empty(owner,audit,min(end,time.monotonic()+5))
            publish(ev/"job-drain.json",drain);require(owner.active()==0,"unexpected commandlet descendants remain")
            q=read(ev/"probe-result-private.json")
            payload=ev/"probe-synthetic.sav"
            require(payload.stat().st_size==q["size"],"probe payload size")
            v={"pid":p.pid,"exit":p.returncode,"role":role,"attempt":1,"root":str(rr),
                "dll_sha":c["build"]["id"],"sha256":digest(payload),"size":payload.stat().st_size,"production_saves_match":True}
            # Existing real D2 validator (sample, temp world, actual saved file deletion, fresh root).
            probe_records(v,q,rr,c,role,1,digest(payload))
            require(protected()==before,"protected baseline changed in preprobe")
            v["startup_intermediate_manifest_sha256"]=archive_intermediate(rr,ev)
            v["preprobe_approval_sha256"]=sha;v["preprobe_config_sha256"]=canonical_hash(c);v["focus_policy"]=config_policy(c)
            rows.append((role,ev,v))
        build_check(project,engine,c)
        status="COMPLETE_SCOPED"
    except BaseException as e:error=str(e) or type(e).__name__
    finally:
        cleanup=owner.stop(audit=audit) if owner else {}
        try:match=protected()==before
        except Exception:match=False
        vis=cleanup.get("visibility_audit") or {}
        if not match or cleanup.get("owned_remaining") or cleanup.get("cleanup_errors") or not audit_ok(vis,config_policy(c)):
            status="FAIL"
        if status=="COMPLETE_SCOPED":
            # Publish verified marker only after ALL planned clean exits, final audit and protection.
            for role,ev,v in rows:
                publish(ev/"visibility-audit.json",preprobe_audit_record(vis,c,role,v,digest(ev/"probe-result-private.json")))
                publish(ev/"verified.json",v)
                manifest[role+":1"]={"directory":str(ev.relative_to(project)),
                    "verified_sha256":digest(ev/"verified.json"),"result_sha256":digest(ev/"probe-result-private.json"),
                    "audit_sha256":digest(ev/"visibility-audit.json")}
        result={"status":status,"error":error,"scope":"REAL_D2_HOST_COMMANDLET_ONLY" if host_only(c) else "REAL_D2_COMMANDLET_ONLY","UE_GAMEPLAY":"NOT_RUN",
            "protected_match":match,"preprobes":manifest,"focus_policy":config_policy(c),**cleanup}
        result["focus_report"]=focus_report(result,config_policy(c))
        publish(evbase/"result.json",result);publish(evbase/"index.json",index(evbase));verify_index(evbase)
    return result

def main():
    a=argparse.ArgumentParser()
    for name in ("config","project","engine","approval"):a.add_argument("--"+name,required=True,type=Path)
    a.add_argument("--approval-sha256",required=True);a.add_argument("--execute-reviewed-preprobe",action="store_true")
    x=a.parse_args()
    try:
        require(x.execute_reviewed_preprobe,"explicit separate preprobe switch required")
        z=run(read(x.config),x.project,x.engine,x.approval,x.approval_sha256)
    except Exception as e:z={"scope":"preprobe_preflight","status":"BLOCKED","error":str(e)}
    print(json.dumps(z,sort_keys=True),flush=True);return 0 if z["status"]=="COMPLETE_SCOPED" else 1
if __name__=="__main__":sys.exit(main())
