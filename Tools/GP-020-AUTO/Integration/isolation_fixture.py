"""AUTO-S: bounded Windows CI feasibility fixture, NOT a UE launcher.
Only fixed trusted Python children. No switch, elevation, OS input or UI on original station.
"""
import ctypes as C
from ctypes import wintypes as W
import json, os, re, secrets, struct, subprocess, sys, time, traceback
from pathlib import Path
if len(sys.argv)==5 and os.environ.get("AUTO_S_FIXTURE")=="1":
    Path(sys.argv[2],sys.argv[1]+"-entered.txt").write_text("Python entered before USER32 import",encoding="utf-8")
from transport import gait_matches
from protocol import require, publish, read
from win_contained import OwnedNative, VisibilityAudit, Process

def ci_only():
    require(os.name=="nt" and os.environ.get("GITHUB_ACTIONS")=="true"
            and os.environ.get("RUNNER_OS")=="Windows"
            and os.environ.get("AUTO_S_FIXTURE")=="1","hosted Windows fixture only")
ci_only()
u=C.WinDLL("user32",use_last_error=True)
k=C.WinDLL("kernel32",use_last_error=True)
a=C.WinDLL("advapi32",use_last_error=True)
P=C.c_void_p
D=W.DWORD
H=W.HANDLE
B=W.BOOL
S=W.LPWSTR
ENUM=C.WINFUNCTYPE(B,W.HWND,W.LPARAM)
class SA(C.Structure):
    _fields_=[("length",D),("sd",P),("inherit",B)]
class Flags(C.Structure):
    _fields_=[("inherit",B),("reserved",B),("flags",D)]
class SI(C.Structure):
    _fields_=[("cb",D),("reserved",S),("desktop",S),("title",S)]+[(n,D) for n in
       ("x","y","xsize","ysize","xchars","ychars","fill","flags")]+[
       ("show",W.WORD),("reserved2size",W.WORD),("reserved2",P),("stdin",H),("stdout",H),("stderr",H)]
class PI(C.Structure):
    _fields_=[("process",H),("thread",H),("pid",D),("tid",D)]
def bind(lib,name,args,ret):
    f=getattr(lib,name);f.argtypes=args;f.restype=ret;return f
for name,args,ret in [
 ("GetProcessWindowStation",[],H),("GetThreadDesktop",[D],H),
 ("GetDesktopWindow",[],W.HWND),("GetUserObjectInformationW",[H,C.c_int,P,D,C.POINTER(D)],B),
 ("CreateWindowStationW",[S,D,D,C.POINTER(SA)],H),("SetProcessWindowStation",[H],B),
 ("CreateDesktopW",[S,S,P,D,D,C.POINTER(SA)],H),("SetThreadDesktop",[H],B),
 ("OpenWindowStationW",[S,B,D],H),("CloseWindowStation",[H],B),
 ("EnumDesktopWindows",[H,ENUM,W.LPARAM],B),("GetWindowThreadProcessId",[W.HWND,C.POINTER(D)],D),
 ("IsWindowVisible",[W.HWND],B),("GetForegroundWindow",[],W.HWND),
 ("CreateWindowExW",[D,S,S,D,C.c_int,C.c_int,C.c_int,C.c_int,W.HWND,H,H,P],W.HWND)]:
    bind(u,name,args,ret)
for name,args,ret in [
 ("GetCurrentThreadId",[],D),("GetCurrentProcess",[],H),("CloseHandle",[H],B),
 ("LocalFree",[P],P),("CreateProcessW",[S,S,P,P,B,D,P,S,C.POINTER(SI),C.POINTER(PI)],B),
 ("ProcessIdToSessionId",[D,C.POINTER(D)],B)]:
    bind(k,name,args,ret)
for name,args,ret in [
 ("OpenProcessToken",[H,D,C.POINTER(H)],B),("GetTokenInformation",[H,C.c_int,P,D,C.POINTER(D)],B),
 ("ConvertSidToStringSidW",[P,C.POINTER(S)],B),
 ("ConvertStringSecurityDescriptorToSecurityDescriptorW",[S,D,C.POINTER(P),C.POINTER(D)],B),
 ("GetSecurityInfo",[H,C.c_int,D,P,P,C.POINTER(P),P,C.POINTER(P)],D),
 ("GetSecurityDescriptorControl",[P,C.POINTER(W.WORD),C.POINTER(D)],B),
 ("GetAce",[P,D,C.POINTER(P)],B)]:
    bind(a,name,args,ret)
def ok(v,what):
    if not v:raise OSError(C.get_last_error(),what)
    return v
def sid_string(ptr):
    s=S();ok(a.ConvertSidToStringSidW(ptr,C.byref(s)),"ConvertSidToStringSidW")
    try:return s.value
    finally:k.LocalFree(C.cast(s,P))
def token_info():
    h=H();ok(a.OpenProcessToken(k.GetCurrentProcess(),8,C.byref(h)),"OpenProcessToken")
    try:
        n=D();a.GetTokenInformation(h,1,None,0,C.byref(n))
        require(n.value>0,"TokenUser size")
        buf=C.create_string_buffer(n.value)
        ok(a.GetTokenInformation(h,1,buf,n,C.byref(n)),"TokenUser")
        sid=sid_string(C.cast(buf,C.POINTER(P))[0])
        elevated=D();ok(a.GetTokenInformation(h,20,C.byref(elevated),4,C.byref(n)),"TokenElevation")
        return sid,bool(elevated.value)
    finally:k.CloseHandle(h)
SID,ELEVATED=token_info()
# Explicit limited access, no clipboard, screen read, exit windows, desktop switch,
# hooks, journal or WRITE_DAC/WRITE_OWNER. Owner can nevertheless modify own ACL.
STATION=0x20000|0x1|0x2|0x8|0x20|0x100
DESKTOP=0x20000|0x1|0x2|0x4|0x40|0x80
def descriptor(mask):
    sddl="D:P"+"".join("(A;;0x%08x;;;%s)"%(mask,s) for s in sorted({SID,"S-1-5-18"}))
    p=P();ok(a.ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl,1,C.byref(p),None),"SDDL")
    return p,SA(C.sizeof(SA),p,False)
def acl(h,mask):
    dacl=P();sd=P()
    rc=a.GetSecurityInfo(h,7,4,None,None,C.byref(dacl),None,C.byref(sd))
    require(rc==0,"GetSecurityInfo: "+str(rc))
    try:
        require(dacl.value,"null DACL")
        ctl=W.WORD();rev=D()
        ok(a.GetSecurityDescriptorControl(sd,C.byref(ctl),C.byref(rev)),"security descriptor control")
        require(ctl.value&0x1000,"DACL not protected")
        count=struct.unpack_from("<H",C.string_at(dacl,8),4)[0]
        found={}
        for i in range(count):
            ptr=P();ok(a.GetAce(dacl,i,C.byref(ptr)),"GetAce")
            typ,flags,size,rights=struct.unpack("<BBHI",C.string_at(ptr,8))
            require(typ==0 and flags==0 and size>=16,"unexpected ACE type/flags")
            who=sid_string(ptr.value+8)
            require(who not in found,"duplicate ACE");found[who]=rights
        require(found=={s:mask for s in {SID,"S-1-5-18"}},"unexpected ACL masks")
        return {"protected":True,"ace_count":count,"mask":hex(mask),"principal_set":"operator and SYSTEM only"}
    finally:k.LocalFree(sd)
def name(h):
    buf=C.create_unicode_buffer(512);n=D()
    ok(u.GetUserObjectInformationW(h,2,buf,C.sizeof(buf),C.byref(n)),"UOI_NAME")
    return buf.value
def flags(h):
    f=Flags();n=D()
    ok(u.GetUserObjectInformationW(h,1,C.byref(f),C.sizeof(f),C.byref(n)),"UOI_FLAGS")
    return {"visible":bool(f.flags&1),"inheritable":bool(f.inherit)}
def identity():
    # Read-only USER connection, no window creation.
    ok(u.GetDesktopWindow(),"GetDesktopWindow")
    w=ok(u.GetProcessWindowStation(),"GetProcessWindowStation")
    d=ok(u.GetThreadDesktop(k.GetCurrentThreadId()),"GetThreadDesktop")
    session=D();ok(k.ProcessIdToSessionId(os.getpid(),C.byref(session)),"session")
    return {"station":name(w),"desktop":name(d),"pid":os.getpid(),"session":session.value,
            **flags(w),"token_elevated":ELEVATED}
def expected_station(s):
    require(isinstance(s,str) and re.fullmatch(r"AST_AUTO_S_[0-9a-f]{24}",s),"invalid/nonprivate station")
    return s
def check_identity(v,s,d):
    require(v["station"].lower()==s.lower() and v["desktop"].lower()==d.lower()
            and v["visible"] is False,"wrong station/desktop or interactive")
def windows(h):
    hits=[];errors=[]
    @ENUM
    def cb(hwnd,_):
        try:
            pid=D();ok(u.GetWindowThreadProcessId(hwnd,C.byref(pid)),"window PID")
            hits.append({"pid":pid.value,"hwnd":int(hwnd),"visible":bool(u.IsWindowVisible(hwnd))})
        except Exception as e:errors.append(str(e))
        return True
    C.set_last_error(0)
    rc=u.EnumDesktopWindows(h,cb,0);err=C.get_last_error()
    require(rc or err==0,"EnumDesktopWindows error "+str(err))
    require(not errors,"window callback failed")
    return hits
def station_helper(root,s,d):
    expected_station(s)
    original=identity()
    sd,sa=descriptor(STATION)
    try:
        # CWF_CREATE_ONLY; no existing station reuse even with a random name.
        w=ok(u.CreateWindowStationW(s,1,STATION,C.byref(sa)),"CreateWindowStationW")
    finally:k.LocalFree(sd)
    require(name(w).lower()==s.lower() and not flags(w)["visible"] and not flags(w)["inheritable"],"new station not private")
    ws_acl=acl(w,STATION)
    # This process is a dedicated trusted helper; never called in supervisor.
    ok(u.SetProcessWindowStation(w),"SetProcessWindowStation helper")
    sd,sa=descriptor(DESKTOP)
    try:desk=ok(u.CreateDesktopW(d,None,None,0,DESKTOP,C.byref(sa)),"CreateDesktopW")
    finally:k.LocalFree(sd)
    ok(u.SetThreadDesktop(desk),"SetThreadDesktop helper")
    ident=identity();check_identity(ident,s,d)
    require(not flags(desk)["inheritable"],"inheritable desktop")
    publish(root/"station.json",{"original":original,"identity":ident,"station_acl":ws_acl,
        "desktop_acl":acl(desk,DESKTOP),"lpDesktop":s+"\\"+d})
    end=time.monotonic()+35
    while time.monotonic()<end:
        hit=[x for x in windows(desk) if x["visible"]]
        if hit:
            publish(root/"private-event.json",{"station":s,"desktop":d,"events":hit,"time_ns":time.time_ns()})
            # Remain alive until supervisor kills the owned job.
            while time.monotonic()<end:time.sleep(.03)
            return
        time.sleep(.025)
    raise RuntimeError("helper deadline")
def args_for(root,mode,s,d):
    return [sys.executable,str(Path(__file__).resolve()),mode,str(root),s,d]
def verified_target(root,s,d,helper_pid):
    expected_station(s)
    require(re.fullmatch(r"Desk_[0-9a-f]{24}",d),"invalid desktop")
    v=read(root/"station.json")
    check_identity(v["identity"],s,d)
    require(v["identity"]["pid"]==helper_pid and v["lpDesktop"]==s+"\\"+d,"helper binding")
    require(v["station_acl"]["protected"] and v["desktop_acl"]["protected"],"ACL proof absent")
    w=ok(u.OpenWindowStationW(s,False,0x20000|0x2),"open verified station")
    try:
        require(name(w).lower()==s.lower() and not flags(w)["visible"],"interactive station")
        acl(w,STATION)
    finally:ok(u.CloseWindowStation(w),"close station verification handle")
    return v["lpDesktop"]
def launch_fixture(owner,audit,root,s,d,helper):
    # No generic executable/arguments accepted: fixed CI child only.
    require(helper.poll() is None and owner.member(helper._handle),"helper unavailable")
    target=verified_target(root,s,d,helper.pid)
    audit.check()
    si=SI();si.cb=C.sizeof(si);si.desktop=target
    pi=PI();argv=args_for(root,"child",s,d)
    cmd=C.create_unicode_buffer(subprocess.list2cmdline(argv))
    ok(k.CreateProcessW(sys.executable,cmd,None,None,False,0x4|0x08000000,None,str(root),
                       C.byref(si),C.byref(pi)),"CreateProcessW private suspended")
    p=Process(pi.process,pi.pid);owner.children.append(p)
    try:
        owner.job.add(p);require(owner.member(p._handle),"private child not in job")
        require(not (root/"child.json").exists(),"child ran before resume")
        audit.check()
        publish(root/"suspended.json",{"pid":p.pid,"thread":pi.tid,"job_member":True,"lpDesktop":target})
        require(owner.k.ResumeThread(pi.thread)==1,"resume failure")
    except BaseException:
        import _winapi
        _winapi.TerminateProcess(p._handle,1);p.wait()
        raise
    finally:k.CloseHandle(pi.thread)
    return p
def child(root,s,d,desc=False):
    v=identity();check_identity(v,s,d)
    publish(root/("descendant.json" if desc else "child.json"),v)
    if not desc:
        # Descendant inherits job and station/desktop, no explicit desktop or breakaway.
        p=subprocess.Popen(args_for(root,"descendant",s,d),cwd=root,creationflags=subprocess.CREATE_NO_WINDOW)
        publish(root/"descendant-spawn.json",{"pid":p.pid})
    end=time.monotonic()+25
    while time.monotonic()<end:
        if not desc and (root/"show.flag").exists():
            # Positive test ONLY after both actual identities confirmed by supervisor.
            check_identity(identity(),s,d)
            hwnd=ok(u.CreateWindowExW(0,"STATIC","AUTO-S private fixture",0x10C00000,
                                      0,0,120,60,None,None,None,None),"private WS_VISIBLE window")
            publish(root/"child-window.json",{"pid":os.getpid(),"hwnd":int(hwnd)})
            while time.monotonic()<end:time.sleep(.02)
            return
        time.sleep(.025)
    raise RuntimeError("fixture child deadline")
def wait_for(path,guard,seconds=12):
    end=time.monotonic()+seconds
    while time.monotonic()<end:
        guard()
        if path.is_file():return read(path)
        time.sleep(.03)
    raise TimeoutError(str(path.name))
def main(root):
    root.mkdir(exist_ok=False)
    s="AST_AUTO_S_"+secrets.token_hex(12);d="Desk_"+secrets.token_hex(12)
    original=identity()
    # Pure targeted regression: exact P mapping, reject real labels/cross gait.
    for gait,n in (("Walk",0),("Run",1),("Sprint",2)):
        require(gait_matches("NewEnumerator"+str(n),gait,"UE_NATIVE_PILOT"),"real gait")
        require(not gait_matches("NewEnumerator"+str((n+1)%3),gait,"UE_NATIVE_PILOT"),"cross gait")
        require(not gait_matches(gait,gait,"UE_NATIVE_PILOT"),"fixture label in native scope")
        require(gait_matches(gait,gait,"WIRE_FIXTURE"),"fixture gait")
    from PIL import Image,ImageStat,__version__
    require(sys.version_info[:2]==(3,12) and struct.calcsize("P")==8 and __version__=="11.3.0","Python/Pillow pin")
    im=Image.new("RGB",(4,4));im.putpixel((0,0),(255,0,0));im.save(root/"pillow.png")
    with Image.open(root/"pillow.png") as img:
        require(img.size==(4,4) and ImageStat.Stat(img).var[0]>0,"Pillow decode")
    print("PASS gait exact 12 assertions; Python",sys.version.split()[0],"Pillow",__version__,flush=True)
    owner=OwnedNative(1024**3,8)
    audit=VisibilityAudit(owner,deadline=time.monotonic()+50)
    sentinel=subprocess.Popen([sys.executable,"-c","import time;time.sleep(60)"],creationflags=subprocess.CREATE_NO_WINDOW)
    result={"scope":"HOSTED_WINDOWS_TRUSTED_FIXTURE_ONLY","original":original,"status":"FAIL"}
    try:
        audit.start()
        for bad in ("WinSta0","",s):
            try:verified_target(root,bad,d,0)
            except Exception:pass
            else:raise RuntimeError("default denial failed")
        require(owner.active()==0,"negative case created process")
        print("PASS default denial and invalid station",flush=True)
        helper=owner.launch(args_for(root,"helper",s,d),root,audit)
        p=None
        def guard():
            audit.check()
            for mode in ("child","descendant"):
                if (root/(mode+"-error.json")).exists():raise RuntimeError(str(read(root/(mode+"-error.json"))))
            if p is not None:
                rc=p.poll()
                require(rc is None,"private child exited early: "+str(rc)+" (hex "+hex(rc or 0)+")")
            if (root/"helper-error.json").exists():raise RuntimeError(str(read(root/"helper-error.json")))
            require(helper.poll() is None,"helper exited")
            require(identity()==original,"supervisor desktop changed")
            # Passive original desktop check; ANY owned HWND, even hidden, is escape.
            h=ok(u.GetThreadDesktop(k.GetCurrentThreadId()),"original desktop")
            require(not any(owner.owns_pid(x["pid"]) for x in windows(h)),"owned HWND on original desktop")
        st=wait_for(root/"station.json",guard);result["station"]=st
        require(st["identity"]["session"]==original["session"],"session mismatch")
        p=launch_fixture(owner,audit,root,s,d,helper)
        v=wait_for(root/"child.json",guard);check_identity(v,s,d)
        require(v["pid"]==p.pid and owner.member(p._handle),"child identity/job")
        desc=wait_for(root/"descendant.json",guard);check_identity(desc,s,d)
        spawn=wait_for(root/"descendant-spawn.json",guard)
        require(desc["pid"]==spawn["pid"] and owner.owns_pid(desc["pid"]),"descendant outside job")
        require(v["session"]==desc["session"]==original["session"],"child session mismatch")
        result["child"]=v;result["descendant"]=desc
        print("PASS actual private station + desktop + ACL + suspended job + inherited descendant",flush=True)
        publish(root/"show.flag",{"allow_trusted_private_window":True})
        event=wait_for(root/"private-event.json",guard)
        require(any(x["pid"]==p.pid and x["visible"] for x in event["events"]),"private visible window not observed")
        require(all(owner.owns_pid(x["pid"]) for x in event["events"]),"foreign private window")
        result["private_event"]=event
        # The positive control is a deliberate private UI attempt; abort only our job.
        owner.emergency()
        print("PASS private visible window attempt detected; owned Job aborted",flush=True)
        result["status"]="PASS_SCOPED"
    finally:
        try:
            cleanup=owner.stop(audit);result["cleanup"]=cleanup
            require(not cleanup["owned_remaining"] and not cleanup["cleanup_errors"],"owned cleanup")
            require(not cleanup["visibility_audit"]["owned_events"] and not cleanup["visibility_audit"]["fault"],"original desktop audit fault")
            require(sentinel.poll() is None,"unowned sentinel killed")
            require(identity()==original,"original desktop drift")
            end=time.monotonic()+5
            while True:
                C.set_last_error(0);w=u.OpenWindowStationW(s,False,2);err=C.get_last_error()
                if not w:
                    require(err in (2,6,123),"station close not proven, error "+str(err))
                    break
                u.CloseWindowStation(w)
                require(time.monotonic()<end,"station handle/name retained")
                time.sleep(.05)
            result["station_released"]=True;result["sentinel_survived"]=True
            print("PASS owned cleanup, station released, unowned sentinel survives",flush=True)
        except BaseException:
            result["status"]="FAIL";result["cleanup_failure"]=traceback.format_exc()
            raise
        finally:
            # Dispose only our test sentinel via its own handle after checking survival.
            if sentinel.poll() is None:sentinel.terminate()
            sentinel.wait(5)
            if sys.exc_info()[0] is not None:result["error"]=traceback.format_exc()
            publish(root/"result.json",result)
            print(json.dumps(result,sort_keys=True),flush=True)

if __name__=="__main__":
    if len(sys.argv)==2:main(Path(sys.argv[1]).resolve())
    else:
        mode,root,s,d=sys.argv[1:];root=Path(root)
        try:
            if mode=="helper":station_helper(root,s,d)
            elif mode in ("child","descendant"):child(root,s,d,mode=="descendant")
            else:raise ValueError("fixed fixture modes only")
        except BaseException:
            publish(root/(mode+"-error.json"),{"error":traceback.format_exc()})
            raise
