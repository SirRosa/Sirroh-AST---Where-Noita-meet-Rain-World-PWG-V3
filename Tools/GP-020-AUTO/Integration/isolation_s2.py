"""AUTO-S2 hosted feasibility only. Reuses accepted S helpers; no old suite."""
import os, sys, time, subprocess, secrets, traceback, json
from pathlib import Path
from isolation_fixture import *

bind(u,"OpenInputDesktop",[D,B,D],H)
bind(u,"OpenDesktopW",[S,D,B,D],H)
bind(u,"CloseDesktop",[H],B)
bind(k,"IsProcessInJob",[H,H,C.POINTER(B)],B)
bind(k,"SetErrorMode",[W.UINT],W.UINT)
# A child inherits this per-process error mode; no global setting change.
k.SetErrorMode(0x8003)
def input_name():
    h=ok(u.OpenInputDesktop(0,False,1),"OpenInputDesktop read-only")
    try:return name(h)
    finally:ok(u.CloseDesktop(h),"CloseDesktop input read-only")
def parent_job():
    b=B();ok(k.IsProcessInJob(k.GetCurrentProcess(),None,C.byref(b)),"parent job query")
    return bool(b.value)
def token_status():
    h=H();ok(a.OpenProcessToken(k.GetCurrentProcess(),8,C.byref(h)),"token query")
    try:
        n=D();v=D();ok(a.GetTokenInformation(h,18,C.byref(v),4,C.byref(n)),"TokenElevationType")
        linked=H();C.set_last_error(0)
        got=a.GetTokenInformation(h,19,C.byref(linked),C.sizeof(linked),C.byref(n));err=C.get_last_error()
        ordinary=False
        if got:
            try:
                elevated=D();ok(a.GetTokenInformation(linked,20,C.byref(elevated),4,C.byref(n)),"linked token elevation")
                ordinary=not bool(elevated.value)
            finally:k.CloseHandle(linked)
        return {"elevated":ELEVATED,"elevation_type":v.value,"linked_query":bool(got),"linked_error":err,
                "linked_ordinary":ordinary}
    finally:k.CloseHandle(h)
def launch(owner,audit,exe,argv,root,target):
    require(target and "\\" in target and not target.lower().endswith("\\default"),"invalid target")
    audit.check();si=SI();si.cb=C.sizeof(si);si.desktop=target
    pi=PI();cmd=C.create_unicode_buffer(subprocess.list2cmdline([str(exe),*argv]))
    ok(k.CreateProcessW(str(exe),cmd,None,None,False,0x4|0x08000000,None,str(root),
                       C.byref(si),C.byref(pi)),"CreateProcessW suspended")
    p=Process(pi.process,pi.pid);owner.children.append(p)
    try:
        b=B();ok(k.IsProcessInJob(pi.process,None,C.byref(b)),"child inherited job query")
        publish(root/"suspended-preassign.json",{"pid":p.pid,"inherited_job":bool(b.value),"lpDesktop":target})
        owner.job.add(p);require(owner.member(p._handle),"suspended Job membership")
        audit.check();publish(root/"suspended.json",{"pid":p.pid,"job_member":True,"lpDesktop":target})
        require(owner.k.ResumeThread(pi.thread)==1,"resume failure")
    except BaseException:
        import _winapi
        _winapi.TerminateProcess(p._handle,1);p.wait()
        raise
    finally:k.CloseHandle(pi.thread)
    return p
def monitor(owner,audit,orig,input0):
    audit.check();require(identity()==orig,"supervisor desktop drift")
    require(input_name()==input0,"input desktop changed")
    h=ok(u.GetThreadDesktop(k.GetCurrentThreadId()),"original desktop")
    require(not any(owner.owns_pid(x["pid"]) for x in windows(h)),"owned HWND on original desktop")
def cleanup(owner,audit,sentinel):
    r=owner.stop(audit)
    require(not r["owned_remaining"] and not r["cleanup_errors"],"owned cleanup failed")
    require(not r["visibility_audit"]["owned_events"] and not r["visibility_audit"]["fault"],"original desktop audit fault")
    require(sentinel.poll() is None,"unowned sentinel lost")
    return r
def station_probe(root,orig,input0,sentinel):
    root.mkdir();result={"route":"named_station","status":"BLOCKED"}
    s="AST_AUTO_S_"+secrets.token_hex(12);d="Desk_"+secrets.token_hex(12)
    owner=OwnedNative(1024**3,8);audit=VisibilityAudit(owner,deadline=time.monotonic()+35)
    try:
        audit.start()
        helper=owner.launch([sys.executable,str(Path(__file__).with_name("isolation_fixture.py")),"helper",str(root),s,d],root,audit)
        def guard():
            monitor(owner,audit,orig,input0)
            if (root/"helper-error.json").exists():raise RuntimeError(str(read(root/"helper-error.json")))
            require(helper.poll() is None,"station helper exited")
        st=wait_for(root/"station.json",guard);result["station"]=st
        target=verified_target(root,s,d,helper.pid)
        exe=Path(__file__).with_name("s2_kernel.exe").resolve(strict=True)
        p=launch(owner,audit,exe,[],root,target)
        end=time.monotonic()+10
        while p.poll() is None and time.monotonic()<end:
            guard();time.sleep(.03)
        require(p.poll() is not None,"kernel diagnostic timeout")
        result["exit_code"]=p.poll();result["exit_hex"]=hex(p.poll())
        result["stages"]={f.name:f.read_text(encoding="ascii") for f in root.glob("*.txt") if f.name!="helper-entered.txt"}
        for n in ("actual-station.bin","actual-desktop.bin"):
            f=root/n
            if f.exists():result[n]=f.read_bytes().decode("utf-16-le",errors="replace").rstrip("\x00")
        result["status"]="DIAGNOSTIC_COMPLETE"
    except Exception:result["error"]=traceback.format_exc()
    finally:
        try:result["cleanup"]=cleanup(owner,audit,sentinel)
        except Exception:result["cleanup_error"]=traceback.format_exc();result["status"]="FAIL"
        try:
            end=time.monotonic()+4
            while True:
                C.set_last_error(0);h=u.OpenWindowStationW(s,False,2);err=C.get_last_error()
                if not h:
                    require(err in (2,6,123),"station release error "+str(err));break
                u.CloseWindowStation(h);require(time.monotonic()<end,"station retained");time.sleep(.05)
            result["station_released"]=True
        except Exception:result["cleanup_error"]=traceback.format_exc();result["status"]="FAIL"
        publish(root/"result.json",result);print("S2_STATION "+json.dumps(result,sort_keys=True),flush=True)
    return result
def private_helper(root,d,decoy):
    require(d.startswith("S2Desk_") and decoy.startswith("S2Decoy_"),"private names")
    before=input_name();orig=identity();handles=[]
    for n in (d,decoy):
        sd,sa=descriptor(DESKTOP)
        try:h=ok(u.CreateDesktopW(n,None,None,0,DESKTOP,C.byref(sa)),"CreateDesktop private")
        finally:k.LocalFree(sd)
        handles.append(h);require(name(h)==n and input_name()==before and n!=before,"desktop unexpectedly active")
    publish(root/"desktop-proof.json",{"station":orig["station"],"input":before,"desktop":d,"decoy":decoy,
        "desktop_acl":acl(handles[0],DESKTOP),"decoy_acl":acl(handles[1],DESKTOP),"pid":os.getpid()})
    end=time.monotonic()+45
    while time.monotonic()<end:time.sleep(.05)
    raise RuntimeError("helper deadline")
def alt_probe(root,orig,input0,sentinel):
    root.mkdir();result={"route":"inactive_desktop","status":"BLOCKED","parent_in_job":parent_job()}
    # A UI-restricted job cannot nest; no breakaway, no attempt to escape parent.
    if result["parent_in_job"]:
        result["blocker"]="Supervisor already in Job; nested Jobs with UI limits unsupported"
        publish(root/"result.json",result);print("S2_DESKTOP "+json.dumps(result),flush=True);return result
    helper_owner=OwnedNative(1024**3,4);helper_audit=VisibilityAudit(helper_owner,deadline=time.monotonic()+45)
    owner=OwnedNative(1024**3,8);audit=VisibilityAudit(owner,deadline=time.monotonic()+45)
    d="S2Desk_"+secrets.token_hex(12);decoy="S2Decoy_"+secrets.token_hex(12)
    desk=None;other=None
    try:
        helper_audit.start();audit.start()
        # DESKTOP, HANDLES, clipboard, system/display parameters, EXITWINDOWS.
        # Leave GLOBALATOMS alone; not relevant to preventing desktop attachment.
        ui=D(0xdf);ok(owner.k.SetInformationJobObject(owner.job.h,4,C.byref(ui),C.sizeof(ui)),"set Job UI limits")
        verified=D();ok(owner.k.QueryInformationJobObject(owner.job.h,4,C.byref(verified),C.sizeof(verified),None),"query Job UI limits")
        require(verified.value==ui.value,"Job UI limit drift");result["ui_limits"]=hex(verified.value)
        helper=helper_owner.launch([sys.executable,str(Path(__file__).resolve()),"helper",str(root),d,decoy],root,helper_audit)
        def guard():
            monitor(owner,audit,orig,input0);monitor(helper_owner,helper_audit,orig,input0)
            require(helper.poll() is None,"desktop helper exited")
            if (root/"desktop-helper-error.json").exists():raise RuntimeError(str(read(root/"desktop-helper-error.json")))
            for mode in ("child","descendant"):
                f=root/(mode+"-error.json")
                if f.exists():raise RuntimeError(str(read(f)))
        proof=wait_for(root/"desktop-proof.json",guard);result["desktop_proof"]=proof
        require(proof["pid"]==helper.pid and proof["station"]=="WinSta0" and proof["input"]==input0 and
                proof["desktop"]==d and proof["decoy"]==decoy,"helper proof mismatch")
        desk=ok(u.OpenDesktopW(d,0,False,DESKTOP),"open private desktop")
        other=ok(u.OpenDesktopW(decoy,0,False,DESKTOP),"open decoy desktop")
        require(name(desk)==d and name(other)==decoy and input_name()==input0,"private desktop identity")
        result["acl"]={"desk":acl(desk,DESKTOP),"decoy":acl(other,DESKTOP)}
        exe=Path(__file__).with_name("s2_desktop.exe").resolve(strict=True)
        p=launch(owner,audit,exe,["child",str(root),"WinSta0",d,decoy],root,"WinSta0\\"+d)
        def child_guard():
            guard();require(p.poll() is None,"child exit "+str(p.poll()))
        v=wait_for(root/"child.json",child_guard);ds=wait_for(root/"descendant.json",child_guard)
        spawn=wait_for(root/"descendant-spawn.json",child_guard)
        for q in (v,ds):
            require(q["station"]=="WinSta0" and q["desktop"]==d and q["session"]==orig["session"] and owner.owns_pid(q["pid"]),"child/descendant identity mismatch")
        require(v["pid"]==p.pid and ds["pid"]==spawn["pid"] and ds["pid"]!=p.pid,"child PID mismatch")
        result["child"]=v;result["descendant"]=ds
        # The decoy is never active and intentionally has the same operator-only ACL.
        publish(root/"decoy.flag",{"allow_private_decoy_test":True})
        neg=wait_for(root/"decoy-result.json",child_guard);result["decoy_test"]=neg
        if neg["opened"] or neg["attached"]:result["blocker"]="Job UI limits do not deny different-desktop open/attach"
        else:result["blocker"]="Decoy denied, but arbitrary same-user/broker escape not established; independent review required"
        # Deliberate UI ONLY from original verified test child, revalidates before creation.
        child_guard();require(not windows(desk) and not windows(other),"unexpected preexisting test windows")
        publish(root/"show.flag",{"allow_trusted_private_window":True})
        end=time.monotonic()+5
        while time.monotonic()<end:
            child_guard();hits=[x for x in windows(desk) if x["visible"]]
            if hits:
                require(all(owner.owns_pid(x["pid"]) for x in hits) and any(x["pid"]==p.pid for x in hits),"private event identity")
                result["private_event"]=hits;owner.emergency();break
            time.sleep(.025)
        require("private_event" in result,"positive private event absent")
        result["status"]="BLOCKED_ANTI_ESCAPE" if neg["opened"] or neg["attached"] else "SCOPED_FIXTURE_REVIEW_REQUIRED"
    except Exception:result["error"]=traceback.format_exc()
    finally:
        for h in (desk,other):
            if h:
                try:ok(u.CloseDesktop(h),"close private desktop")
                except Exception:result["close_error"]=traceback.format_exc()
        for key,o,au in (("cleanup",owner,audit),("helper_cleanup",helper_owner,helper_audit)):
            try:result[key]=cleanup(o,au,sentinel)
            except Exception:result[key+"_error"]=traceback.format_exc();result["status"]="FAIL"
        try:
            require(input_name()==input0 and identity()==orig,"input desktop changed")
            for n in (d,decoy):
                C.set_last_error(0);h=u.OpenDesktopW(n,0,False,1);err=C.get_last_error()
                if h:u.CloseDesktop(h);raise RuntimeError("private desktop retained")
                require(err in (2,6,123),"desktop close not established "+str(err))
            result["desktops_released"]=True
        except Exception:result["release_error"]=traceback.format_exc();result["status"]="FAIL"
        publish(root/"result.json",result);print("S2_DESKTOP "+json.dumps(result,sort_keys=True),flush=True)
    return result
def main(root):
    root.mkdir(exist_ok=False);orig=identity();input0=input_name()
    require(orig["station"]=="WinSta0" and orig["desktop"]==input0,"unexpected original station/input desktop")
    env={"original":orig,"input":input0,"parent_in_job":parent_job(),"token":token_status()}
    publish(root/"environment.json",env);print("S2_ENV "+json.dumps(env),flush=True)
    sentinel=subprocess.Popen([sys.executable,"-c","import time;time.sleep(100)"],creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        ar=station_probe(root/"station",orig,input0,sentinel)
        require(ar["status"]!="FAIL","station cleanup failed; stop")
        br=alt_probe(root/"desktop",orig,input0,sentinel)
        require(sentinel.poll() is None and input_name()==input0 and identity()==orig,"final input/sentinel")
        publish(root/"summary.json",{"station":ar["status"],"desktop":br["status"],"ordinary_token":"CURRENT" if not ELEVATED else "NOT_RUN",
              "sentinel_survived":True,"original_input_unchanged":True,"production":"NOT_ENABLED"})
        # Feasibility gate is not green merely because diagnostic executed.
        return 0 if br["status"]=="SCOPED_FIXTURE_REVIEW_REQUIRED" and not ELEVATED else 1
    finally:
        if sentinel.poll() is None:sentinel.terminate()
        sentinel.wait(5)
if __name__=="__main__":
    if len(sys.argv)==2:sys.exit(main(Path(sys.argv[1]).resolve()))
    else:
        _,mode,r,d,c=sys.argv
        require(mode=="helper","fixed fixture helper only")
        try:private_helper(Path(r),d,c)
        except BaseException:
            publish(Path(r)/"desktop-helper-error.json",{"error":traceback.format_exc()});raise
