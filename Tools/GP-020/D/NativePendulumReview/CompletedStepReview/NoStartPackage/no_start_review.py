"""Independent read-only review of ONE restored no-Start transaction.

Never invokes UE, never makes a measurement PASS or admits M0A. Separate
Tester invocation after supervisor terminal; fresh isolated Python process.
"""
import argparse
import ntpath
import re
import struct
import subprocess
import sys
import uuid
import xml.etree.ElementTree as ET
from pathlib import Path
if __name__=="__main__":
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from NoStartPackage import no_start_pins as p
from NoStartPackage import no_start_supervisor as s
import shutdown_control as control

def minidump(raw):
    """Bounded exception and module metadata only; no heap or symbol claim."""
    def take(o,n):
        p.require(type(o) is int and type(n) is int and 0<=o<=len(raw) and 0<=n<=len(raw)-o,"dump bounds")
        return raw[o:o+n]
    def u(o):return struct.unpack("<I",take(o,4))[0]
    def q(o):return struct.unpack("<Q",take(o,8))[0]
    p.require(take(0,4)==b"MDMP" and len(raw)<=32*1024*1024,"dump header")
    count,dr=u(8),u(12);p.require(0<count<=128,"stream count")
    streams={}
    for i in range(count):
        ty,n,o=struct.unpack("<III",take(dr+12*i,12))
        if ty in (4,6):
            p.require(ty not in streams,"duplicate required stream");take(o,n);streams[ty]=(o,n)
    mo,ms=streams[4];eo,es=streams[6];cnt=u(mo)
    p.require(es>=168 and 0<cnt<=4096 and 4+108*cnt==ms,"dump stream size")
    ex={"code":u(eo+8),"ip":q(eo+24),"operation":q(eo+40),"address":q(eo+48),"thread":u(eo)}
    p.require(u(eo+32)>=2,"exception parameters")
    mods={}
    names={"python311.dll","unrealeditor-pythonscriptplugin.dll"}
    for i in range(cnt):
        off=mo+4+108*i;name_rva=u(off+20);sz=u(name_rva)
        p.require(sz<=32768 and sz%2==0,"module name")
        name=ntpath.basename(take(name_rva+4,sz).decode("utf-16-le")).lower()
        if name not in names:continue
        p.require(name not in mods,"duplicate module")
        cvn,cvo=u(off+76),u(off+80);cv=take(cvo,cvn)
        p.require(len(cv)>=24 and cv[:4]==b"RSDS","CodeView identity")
        mods[name]={"base":q(off),"size":u(off+8),"checksum":u(off+12),"timestamp":u(off+16),
                    "guid":str(uuid.UUID(bytes_le=cv[4:20])),"age":struct.unpack("<I",cv[20:24])[0]}
    return ex,mods

def normalized_signature(xml_raw,dmp_raw,pid):
    p.require(len(xml_raw)<=4*1024*1024 and b"<!DOCTYPE" not in xml_raw.upper() and b"<!ENTITY" not in xml_raw.upper(),"XML scope")
    xml=ET.fromstring(xml_raw)
    p.require(int(xml.findtext(".//ProcessId"))==pid and xml.findtext(".//CrashType")=="Crash","crash process identity")
    p.require("5.8.1-56057345" in xml.findtext(".//EngineVersion",""),"crash engine identity")
    ex,mods=minidump(dmp_raw)
    py=mods["python311.dll"];pl=mods["unrealeditor-pythonscriptplugin.dll"]
    p.require((py["size"],py["timestamp"],py["checksum"])==(6111232,0x65c2ad06,0x5967e9)
              and (pl["size"],pl["timestamp"],pl["checksum"])==(2625536,0,0x27f6c9),"R04 exact image identities")
    error=xml.findtext(".//ErrorMessage","")
    found=re.search(r"EXCEPTION_ACCESS_VIOLATION (reading|writing) address 0x([0-9a-fA-F]+)",error)
    p.require(found is not None and int(found[2],16)==ex["address"] and ex["operation"]==(0 if found[1]=="reading" else 1),"exception XML/dump mismatch")
    lines=[x.strip() for x in xml.findtext(".//PCallStack","").splitlines() if x.strip()]
    offsets=[]
    p.require(len(lines)>=7,"stack incomplete")
    for line in lines[:7]:
        m=re.fullmatch(r"(\S+)\s+0x([a-fA-F0-9]+)\s+\+\s+([a-fA-F0-9]+)",line)
        p.require(m is not None,"stack row")
        name=m[1].lower().removesuffix(".dll").replace("_","-")
        k="python311.dll" if name=="python311" else "unrealeditor-pythonscriptplugin.dll" if name=="unrealeditor-pythonscriptplugin" else None
        p.require(k in mods and int(m[2],16)==mods[k]["base"],"stack module base")
        offset=int(m[3],16);p.require(0<=offset<mods[k]["size"],"stack RVA")
        offsets.append((k,offset))
    p.require([x[0] for x in offsets]==["python311.dll"]*5+["unrealeditor-pythonscriptplugin.dll"]*2
              and ex["ip"]==py["base"]+offsets[0][1],"stack ordering or exception IP")
    return {"exception_code":format(ex["code"],"08x"),"operation":"read" if ex["operation"]==0 else "write",
            "python_pdb_guid":py["guid"],"python_pdb_age":py["age"],"plugin_pdb_guid":pl["guid"],"plugin_pdb_age":pl["age"],
            "python_rvas":[x[1] for x in offsets[:5]],"plugin_rvas":[x[1] for x in offsets[5:]]}

def fixture(state,prior,identity):
    p.require(state["run"]==identity["run"] and state["nonce"]==identity["nonce"] and state["mode"]=="positive","state identity")
    p.require(state["binding"]=={"clock_start":True,"clock_poll":True,"clock_abort":True},"reflected binding")
    p.require(state["fixture"]==prior["fixture"] and state["fixture"]["world"]==p.MAP and state["fixture"]["map_sha256"]==p.MAP_SHA,"exact fixture/settings")
    p.require(state["actual_world"]=={"world":p.WORLD,"authority":True,"mode":"/Script/Engine.GameModeBase"},"actual authority")
    ident=state["identity"];prev=prior["identity"]
    p.require(ident["expected"]=={"mode":"PENDULUM","run":identity["run"],"nonce":identity["nonce"],"world":p.WORLD,"role":"authority_sp"},"roster identity")
    p.require(ident["roster"]==prev["roster"] and len(ident["roster"]["components"])==45 and ident["slots"]==prev["slots"] and len(ident["slots"])==8,"exact actor/component/slot closure")
    p.require(ident["independent_mass_kg"]==prev["independent_mass_kg"]=={"rod":3.000000238418579,"payload":60.0},"mass identity")
    for k in ("payload_root_observation","clock_root_paths","joint_endpoint_observations","clock_anchor","clock_joints","clock_anchor_token"):
        p.require(state[k]==prior[k],"exact original reflected "+k)
    p.require(state["clock_expected"]=={"run":identity["run"],"nonce":identity["nonce"],"world":p.WORLD,
              "solver_token":"s1","body_tokens":{"rod":"b2","payload":"b3"}},"bound roles")
    return True

def ordinary_quit(log,exit_code,crash):
    cursor=0
    for marker in ("M0_PIE_REQUESTED","BeginTearingDown for /Game/__PWGv3_Tester01_B001/UEDPIE_0_L_NativeReference",
                   "Cmd: QUIT_EDITOR","LogExit: Preparing to exit."):
        cursor=log.find(marker,cursor)
        p.require(cursor>=0,"missing ordinary shutdown marker "+marker);cursor+=len(marker)
    if exit_code==0 and not crash:
        p.require("LogExit: Exiting." in log[cursor:] and "Log file closed" in log[cursor:],"clean process end log absent")
    return True

def evaluate(*,state,prior,identity,clock_artifacts,log,process,crash_evidence,signature,
             exact_path,process_proof,module_proof,restore_proof,evidence_refs):
    """Pure independent outcome gate; flags derive from evidence checks, never defaults."""
    checks={}
    def gate(name,fn):
        try:
            p.require(fn() is True,"evidence check failed")
            refs=evidence_refs.get(name,[])
            p.require(type(refs) is list and bool(refs) and all(type(x) is str and x for x in refs),"missing evidence references")
            checks[name]={"valid":True,"refs":refs}
        except Exception as e:checks[name]={"valid":False,"reason":str(e),"refs":evidence_refs.get(name,[])}
    gate("exact_candidate_and_predecessor_verified",lambda:exact_path is True)
    def mod():
        p.require(module_proof is True,"loaded module proof");return fixture(state,prior,identity)
    gate("module_and_fixture_verified",mod)
    # Exact-path audit, no clock artifacts and raw control state all needed.
    gate("zero_native_calls_verified",lambda:exact_path is True and clock_artifacts==[] and state.get("shutdown_control",{}).get("trial_calls")==0)
    gate("ordinary_quit_verified",lambda:ordinary_quit(log,process["exit"],crash_evidence))
    gate("actual_process_terminal_verified",lambda:process_proof is True and type(process.get("exit")) is int and process.get("timeout") is False
         and process.get("forced_cleanup") is False and "error" not in process and "cleanup_error" not in process)
    gate("restore_verified",lambda:restore_proof is True)
    try:out=control.classify(state,clock_artifacts=clock_artifacts,external={k:v["valid"] for k,v in checks.items()},
          exit_code=process.get("exit"),timeout=process.get("timeout"),crash_evidence=crash_evidence,signature=signature)
    except Exception as e:
        out={"status":"CONTROL_INVALID_MALFORMED_EVIDENCE","validControl":False,"matchingSignature":False,
             "activationNotNecessaryForReproducedSignature":False,"rootCauseProven":False,"m0aAdmitted":False,
             "m0pMeasurementsChanged":False,"calibrationAdmitted":False,"error":str(e)}
    return {**out,"checks":checks,"actual_process_exit":process.get("exit"),"shutdown_crash_evidence":crash_evidence,
            "normalized_signature":signature,"measurement_acceptance":"R04_M0P_INTERVAL_NORMAL_LIFECYCLE_PRESERVED"}

def review(t,root,w,manifest_sha,admission_sha,d):
    """Re-open files independently; snapshot from actual host after restore.
    No use of old wrapper review() or result status as approval.
    """
    refs={};errors={}
    def file(rel):
        raw=p.read(t/rel);return p.obj(raw),rel+" sha256="+p.digest(raw)
    def note(name,*items):refs.setdefault(name,[]).extend(items)
    def check(name,fn):
        try:return fn()
        except Exception as e:errors[name]=str(e);return False
    plan,planref=file("transaction-plan.json")
    p.require(plan["scenario"]==s.SCENARIO and plan["run"]==d["run"] and plan["manifest_sha256"]==manifest_sha and plan["admission_sha256"]==admission_sha,"transaction identity")
    q=t/"run";state={};identity={};prior={};proc={};log="";art=[];signature=None;crash=False
    def read_case():
        nonlocal state,identity,prior,proc,log,art,crash,signature
        state,sref=file("run/state.json");identity,iref=file("run/identity.json");proc,pref=file("run/process-terminal.json")
        raw=p.read(q/"ue.log");log=raw.decode("utf-8-sig",errors="strict")
        prior=p.load(root/p.PRIOR/"run/state.json")
        art=[str(x.relative_to(q)) for x in q.rglob("clock-*.json")]
        crashroot=q/"userdir/Saved/Crashes";p.safe(crashroot)
        crashdirs=list(crashroot.iterdir()) if crashroot.is_dir() else []
        crash=bool(crashdirs) or any(x in log for x in ("EXCEPTION_ACCESS_VIOLATION","Fatal error!","Critical error:"))
        note("module_and_fixture_verified",sref,iref,"prior state sha256="+p.sha(root/p.PRIOR/"run/state.json"))
        note("zero_native_calls_verified",sref,"raw clock artifact enumeration="+repr(art))
        note("ordinary_quit_verified","ue.log sha256="+p.digest(raw))
        note("actual_process_terminal_verified",pref)
        if len(crashdirs)==1:
            try:
                xml=p.read(crashdirs[0]/"CrashContext.runtime-xml",4*1024*1024);dump=p.read(crashdirs[0]/"UEMinidump.dmp")
                signature=normalized_signature(xml,dump,proc["pid"])
                p.require("RequestExitWithStatus(1, 3," in log and "EXCEPTION_ACCESS_VIOLATION" in log,"actual R04-like terminal log")
                note("actual_process_terminal_verified","crash XML sha256="+p.digest(xml),"minidump sha256="+p.digest(dump))
            except Exception as e:signature=None;errors["crash_signature"]=str(e)
        return True
    check("case",read_case)
    def exact():
        checked=p.checked_inputs(root)
        batch=t/"inputs/clock_batch_no_start_control.py";helper=t/"inputs/helper/referenceMP05.py";receiver=t/"inputs/receiver"
        info=p.verify_path(p.read(batch),p.read(root/p.R04/"clock_batch_t03_reflected.py"),p.read(helper),control)
        p.require(info["helper_sha256"]==p.PINS[p.OLD+"/referenceMP05.py"],"helper full pin")
        p.require({x.name for x in receiver.iterdir()}=={n+".py" for n in p.BLOBS},"receiver copy exact closure")
        for n,h in p.BLOBS.items():p.require(p.blob(p.read(receiver/(n+".py")))==h,"receiver copy blob")
        p.require(identity=={"run":plan["run"],"nonce":plan["nonce"],"scenario":s.SCENARIO,"mode":"positive","target":8},"run identity")
        launch,lref=file("run/launch.json");env,eref=file("run/env.json")
        p.require(launch==p.launch_args(p.load(root/p.PRIOR/"run/launch.json"),q,batch,identity["run"],identity["nonce"]),"actual launch delta")
        expected={"GP020_EXPECTED_SAVED":str(q/"userdir/Saved"),"GP020_RESULT":str(q),"TESTER_OLD":str(helper.parent),
                  "TESTER_MAP_DIR":str(p.PROJECT/"Content/__PWGv3_Tester01_B001"),"M0_MODE":"positive","M0_RUN":identity["run"],
                  "M0_NONCE":identity["nonce"],"M0_DLL_SHA256":p.DLL_SHA,"CLOCK_RECEIVER":str(receiver),"PYTHONDONTWRITEBYTECODE":"1"}
        p.require(env==expected,"exact isolated environment")
        note("exact_candidate_and_predecessor_verified",planref,lref,eref,*[k+"="+v for k,v in info.items() if isinstance(v,str)],"prior packet="+checked[p.PRIOR+"/run/clock-0005-poll.json"])
        note("zero_native_calls_verified","exact full AST transform and pinned helper/receiver; only deferred Start lambda")
        return True
    exact_ok=check("exact_path",exact)
    def process_check():
        start,stref=file("run/process-start.json");a,aref=file("run/process-query.json");launch,_=file("run/launch.json")
        pre,preref=file("run/prelaunch-census.json")
        pid=proc["pid"];p.require(type(pid) is int and pid>0 and start=={"pid":pid,"launch_sha256":p.sha(q/"launch.json"),"env_sha256":p.sha(q/"env.json")} and s.empty_census(pre),"actual owned launch")
        raw=s.query_object(a)
        p.require(a["command"]=="Get-CimInstance Win32_Process -Filter 'ProcessId = "+str(pid)+"' | Select-Object ProcessId,Name,ExecutablePath,CommandLine | ConvertTo-Json -Compress","actual process query command")
        p.require(raw["ProcessId"]==pid and raw["Name"]=="UnrealEditor-Cmd.exe" and Path(raw["ExecutablePath"])==Path(launch[0]) and raw["CommandLine"]==subprocess.list2cmdline(launch),"actual process command line")
        sup,supref=file("supervisor-receipt.json")
        p.require(sup["launch_attempts"]==1 and sup["scenario"]==s.SCENARIO and sup["process"]==proc and "error" not in sup,"one owned terminal process")
        note("actual_process_terminal_verified",stref,aref,preref,supref)
        return True
    process_ok=check("process",process_check)
    def module_check():
        m,mref=file("run/module-query.json");proof,pref=file("run/module-verified.json")
        pid=proc["pid"];live=p.PROJECT/"Plugins/GP020Measurement"/p.DLL
        p.require(m["command"]=="(Get-Process -Id "+str(pid)+" -ErrorAction Stop).Modules | Where-Object {$_.ModuleName -eq 'UnrealEditor-GP020Measurement.dll'} | Select-Object ModuleName,FileName | ConvertTo-Json -Compress","actual module query")
        p.require(s.query_object(m)=={"ModuleName":"UnrealEditor-GP020Measurement.dll","FileName":str(live)}
                  and proof=={"pid":pid,"path":str(live),"dll_sha256":p.DLL_SHA,"buildId":"55116800","engine_cl":56057345},"loaded module identity")
        p.require(p.sha(t/"plugin-retained"/p.DLL)==p.DLL_SHA and p.sha(t/"fixture-retained/L_NativeReference.umap")==p.MAP_SHA,"retained module and map")
        note("module_and_fixture_verified",mref,pref,"retained DLL="+p.DLL_SHA,"retained fixture="+p.MAP_SHA)
        return True
    module_ok=check("module",module_check)
    def restore():
        before,bref=file("before.json");after,aref=file("after.json")
        sup,sref=file("supervisor-receipt.json");c1,c1ref=file("restore-census-before.json");c2,c2ref=file("restore-census-after.json")
        p.require(sup["restored"] is True and sup["restore_errors"]==[] and sup["before_sha256"]==p.sha(t/"before.json") and sup["after_sha256"]==p.sha(t/"after.json"),"supervisor restore receipt")
        p.require(s.empty_census(c1) and s.empty_census(c2),"terminal census receipts")
        fresh=p.snapshot(w,root);last=s.census()
        p.require(before==after==fresh and fresh["normal"]==plan["normal"] and len(fresh["content"])==9450 and fresh["original_dll_sha256"]==p.BASE_DLL,"independent full restored equality")
        s.require_absent([p.PROJECT/"Plugins/GP020Measurement",p.PROJECT/"Content/__PWGv3_Tester01_B001",
                         p.PROJECT/"Content/__ExternalActors__/__PWGv3_Tester01_B001",p.PROJECT/"Content/__ExternalObjects__/__PWGv3_Tester01_B001"])
        p.require(w["v"].verify_tree(t/"plugin-retained",fresh["normal"])["files"]==19 and p.sha(t/"fixture-retained/L_NativeReference.umap")==p.MAP_SHA,"new retained package and map")
        note("restore_verified",bref,aref,sref,c1ref,c2ref,"fresh independent snapshot="+p.digest(__import__("json").dumps(fresh,sort_keys=True).encode()),"fresh census="+repr(last))
        return True
    restore_ok=check("restore",restore)
    out=evaluate(state=state,prior=prior,identity=identity,clock_artifacts=art,log=log,process=proc,crash_evidence=crash,signature=signature,
                 exact_path=exact_ok,process_proof=process_ok,module_proof=module_ok,restore_proof=restore_ok,evidence_refs=refs)
    return {**out,"review_errors":errors,"scenario":s.SCENARIO,"transaction_plan_sha256":p.sha(t/"transaction-plan.json")}

def main():
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("--admission",type=Path,required=True)
    a.add_argument("--admission-sha256",required=True);a.add_argument("--manifest-sha256",required=True);ns=a.parse_args()
    d=s.admission(ns.admission,ns.admission_sha256,p.HERE/"package-manifest.json",ns.manifest_sha256)
    t=p.ROOT/p.R04/("runtime-NOSTART-"+d["run"]);p.safe(t)
    w=p.guard(p.ROOT,control)
    report=review(t,p.ROOT,w,ns.manifest_sha256,ns.admission_sha256,d)
    p.write_new(t/"independent-control-review.json",report)
    print(report["status"],flush=True)
    return 0 if report["validControl"] else 2
if __name__=="__main__":sys.exit(main())
