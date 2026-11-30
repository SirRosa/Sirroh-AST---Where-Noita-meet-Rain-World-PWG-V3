"""Windows native process containment + passive visibility audit.
No activation, hiding, desktop capture, injected OS input or foreign process kill.
Only Windows hosted tests may exercise this module before approved UE pilot.
"""
import ctypes as C
from ctypes import wintypes as W
import json, os, subprocess, threading, time
from pathlib import Path
from protocol import require, utc
from win import Windows, OwnedJob, ExtendedLimit
from focus_policy import STRICT, TOLERATED, policy, FocusLedger

class PassiveFiles(Windows):
    # Reuse tested B2 shared-file operations, busy, loopback and memory.
    # Do NOT initialize physical-input/desktop backend.
    def __init__(self): pass
    @staticmethod
    def ps(script):
        return subprocess.check_output(["powershell","-NoProfile","-NonInteractive","-Command",script],
            text=True,encoding="utf-8",timeout=15,creationflags=subprocess.CREATE_NO_WINDOW).strip()
    def private_acl(self,path):
        import re
        path.mkdir(exist_ok=False)
        sid=self.ps("[Security.Principal.WindowsIdentity]::GetCurrent().User.Value")
        require(re.fullmatch(r"S-\d(-\d+)+",sid),"operator SID")
        subprocess.run(["icacls",str(path),"/inheritance:r","/grant:r",
            f"*{sid}:(OI)(CI)F","*S-1-5-18:(OI)(CI)F"],check=True,capture_output=True,timeout=15,
            creationflags=subprocess.CREATE_NO_WINDOW)
        # Exact effective ACL identities, no inherited ACEs or permissive deny workaround.
        env=dict(os.environ,D2_ACL_PATH=str(path))
        script=("$a=Get-Acl -LiteralPath $env:D2_ACL_PATH; if(!$a.AreAccessRulesProtected){exit 7};"
            "$a.Access | ForEach-Object {$_.IdentityReference.Translate([Security.Principal.SecurityIdentifier]).Value}")
        out=subprocess.check_output(["powershell","-NoProfile","-NonInteractive","-Command",script],
            env=env,text=True,timeout=15,creationflags=subprocess.CREATE_NO_WINDOW).split()
        require(set(out)=={sid,"S-1-5-18"},"unexpected private DACL")
    def check_root_acl(self,path):
        # Preprobed root itself may inherit project ACL. Restrict its explicit
        # run-local control subdirectories; never modify production ACLs.
        require(path.is_dir(),"role root absent")

class Process:
    def __init__(self,handle,pid):
        self._handle=handle; self.pid=pid; self.returncode=None; self.closed=False
    def poll(self):
        import _winapi as w
        if self.returncode is None and w.WaitForSingleObject(self._handle,0)==w.WAIT_OBJECT_0:
            self.returncode=w.GetExitCodeProcess(self._handle)
        return self.returncode
    def wait(self,timeout=5):
        import _winapi as w
        if w.WaitForSingleObject(self._handle,int(timeout*1000))!=w.WAIT_OBJECT_0:
            raise TimeoutError("owned process wait")
        return self.poll()
    def close(self):
        import _winapi as w
        if not self.closed:w.CloseHandle(self._handle);self.closed=True

class Accounting(C.Structure):
    _fields_=[("user",C.c_longlong),("kernel",C.c_longlong),("period_user",C.c_longlong),
        ("period_kernel",C.c_longlong),("faults",W.DWORD),("total",W.DWORD),("active",W.DWORD),("terminated",W.DWORD)]
class Memory(C.Structure):
    _fields_=[("cb",W.DWORD),("faults",W.DWORD)]+[(n,C.c_size_t) for n in
        ("peak_ws","ws","quota_peak_paged","quota_paged","quota_peak_nonpaged","quota_nonpaged","pagefile","peak_pagefile","private_usage")]
class OwnedNative:
    def __init__(self,max_private_bytes,max_processes=16):
        require(os.name=="nt","native launch Windows only")
        self.job=OwnedJob();self.k=self.job.k;self.children=[];self.max_processes=max_processes
        for name,args,ret in [
            ("TerminateJobObject",[W.HANDLE,W.UINT],W.BOOL),
            ("QueryInformationJobObject",[W.HANDLE,C.c_int,W.LPVOID,W.DWORD,C.POINTER(W.DWORD)],W.BOOL),
            ("IsProcessInJob",[W.HANDLE,W.HANDLE,C.POINTER(W.BOOL)],W.BOOL),
            ("ResumeThread",[W.HANDLE],W.DWORD),
            ("OpenProcess",[W.DWORD,W.BOOL,W.DWORD],W.HANDLE),
            ("GetProcessTimes",[W.HANDLE]+[C.POINTER(W.FILETIME)]*4,W.BOOL)]:
            f=getattr(self.k,name);f.argtypes=args;f.restype=ret
        info=ExtendedLimit();info.basic.flags=0x2000|0x8|0x200
        info.basic.active_limit=max_processes;info.job_mem=max_private_bytes
        if not self.k.SetInformationJobObject(self.job.h,9,C.byref(info),C.sizeof(info)):
            self.job.close();raise C.WinError(C.get_last_error())
    def member(self,handle):
        b=W.BOOL()
        require(self.k.IsProcessInJob(handle,self.job.h,C.byref(b)),"job membership query")
        return bool(b.value)
    def owns_pid(self,pid):
        if not pid or not self.job.h:return False
        # Query only the owned Job; no opening foreign process handles.
        class Pids(C.Structure):
            _fields_=[("assigned",W.DWORD),("count",W.DWORD),("pids",C.c_size_t*self.max_processes)]
        q=Pids()
        require(self.k.QueryInformationJobObject(self.job.h,3,C.byref(q),C.sizeof(q),None),"job PID list query failed")
        require(q.count<=self.max_processes,"job PID list overflow")
        return pid in q.pids[:q.count]
    def launch(self,args,cwd,audit,env=None):
        import _winapi as w
        require(audit.alive(),"visibility audit not active")
        # No shell, no inherited handles, no STARTF_USESHOWWINDOW trick.
        # CREATE_SUSPENDED guarantees no user code before Job assignment.
        si=subprocess.STARTUPINFO()
        hp,ht,pid,tid=w.CreateProcess(str(args[0]),subprocess.list2cmdline(args),None,None,
            False,0x4|subprocess.CREATE_NO_WINDOW,env,str(cwd),si)
        p=Process(hp,pid);self.children.append(p)
        try:
            self.job.add(p);require(self.member(hp),"process not contained")
            audit.check()
            require(self.k.ResumeThread(ht)==1,"resume failed or unexpected suspension count")
        except BaseException:
            # Original process handle only, including failed assignment.
            w.TerminateProcess(hp,1);p.wait()
            raise
        finally:w.CloseHandle(ht)
        return p
    def sample(self,p):
        f=C.WinDLL("psapi",use_last_error=True).GetProcessMemoryInfo
        f.argtypes=[W.HANDLE,C.POINTER(Memory),W.DWORD];f.restype=W.BOOL
        m=Memory();m.cb=C.sizeof(m)
        require(f(p._handle,C.byref(m),m.cb),"owned memory sample failed")
        t=[W.FILETIME() for _ in range(4)]
        require(self.k.GetProcessTimes(p._handle,*(C.byref(x) for x in t)),"owned CPU sample failed")
        n=lambda v:(v.dwHighDateTime<<32)+v.dwLowDateTime
        return {"rss_bytes":m.ws,"private_commit_bytes":m.private_usage,"cpu_s":(n(t[2])+n(t[3]))/1e7,
                "creation_filetime":n(t[0])}
    def active(self):
        a=Accounting()
        require(self.k.QueryInformationJobObject(self.job.h,1,C.byref(a),C.sizeof(a),None),"job accounting failed")
        return a.active
    def emergency(self):
        if self.job.h:require(self.k.TerminateJobObject(self.job.h,1),"owned job termination failed")
    def stop(self,audit=None):
        errors=[];remaining=[];exits={};visibility=None
        try:
            self.emergency();end=time.monotonic()+10
            while self.active() and time.monotonic()<end:time.sleep(.03)
            n=self.active()
            if n:remaining.append("job-active:"+str(n))
        except Exception as e:errors.append(str(e));remaining.append("unknown")
        finally:
            # Keep hooks active through owned process termination, then join
            # before closing the Job handle used by the audit thread.
            if audit:
                visibility=audit.finish()
                if not visibility['thread_stopped']:errors.append('audit thread did not stop')
            try:self.job.close()
            except Exception as e:errors.append(str(e))
            for p in self.children:
                try:exits[str(p.pid)]=p.wait(5)
                except Exception as e:remaining.append(p.pid);errors.append(str(e))
                finally:p.close()
        return {"owned_remaining":remaining,"cleanup_errors":errors,"exit_codes":exits,
                "termination":"job_terminate_after_native_release_or_on_failure","visibility_audit":visibility}

class VisibilityAudit:
    """Out-of-context foreground/show event hooks on dedicated message-pump thread.
    Only owned PID/HWND events retained. Enumerate current top-level windows and
    foreground in addition; no claim that destroyed-before-delivery HWND is observable.
    """
    def __init__(self,owner,deadline=None,stop_path=None,budget_check=None,focus_policy=STRICT):
        self.focus_policy=policy(focus_policy);self.ledger=FocusLedger();self.policy_violation=None
        self.deadline=deadline;self.stop_path=stop_path;self.budget_check=budget_check
        self.owner=owner;self.fault=None;self.ready=threading.Event()
        self.done=threading.Event();self.started_utc=utc();self.samples=0;self.thread=None
        self.u=C.WinDLL("user32",use_last_error=True)
        self.cbtype=C.WINFUNCTYPE(None,W.HANDLE,W.DWORD,W.HWND,C.c_long,C.c_long,W.DWORD,W.DWORD)
        self.enumtype=C.WINFUNCTYPE(W.BOOL,W.HWND,W.LPARAM)
        for n,args,ret in [
            ("SetWinEventHook",[W.DWORD,W.DWORD,W.HMODULE,self.cbtype,W.DWORD,W.DWORD,W.DWORD],W.HANDLE),
            ("UnhookWinEvent",[W.HANDLE],W.BOOL),
            ("GetWindowThreadProcessId",[W.HWND,C.POINTER(W.DWORD)],W.DWORD),
            ("GetForegroundWindow",[],W.HWND),("IsWindowVisible",[W.HWND],W.BOOL),
            ("EnumWindows",[self.enumtype,W.LPARAM],W.BOOL),
            ("PeekMessageW",[C.POINTER(W.MSG),W.HWND,W.UINT,W.UINT,W.UINT],W.BOOL),
            ("TranslateMessage",[C.POINTER(W.MSG)],W.BOOL),("DispatchMessageW",[C.POINTER(W.MSG)],W.LPARAM)]:
            f=getattr(self.u,n);f.argtypes=args;f.restype=ret
    def fail(self,reason):
        if self.fault is None:self.fault=reason
        self.owner.emergency()
    def strict_observation(self,event):
        if self.focus_policy==STRICT and self.policy_violation is None:
            self.policy_violation="owned visible/foreground event: "+event
            self.owner.emergency()
    def record_owned(self,pid,hwnd,event):
        # Called by WinEvent/scan and targeted synthetic tests; recheck current Job membership.
        if self.owner.owns_pid(pid):
            self.ledger.record(pid,hwnd,event);self.strict_observation(event)
    def observe(self,h,event):
        if not h:return
        pid=W.DWORD()
        if self.u.GetWindowThreadProcessId(h,C.byref(pid)):
            self.record_owned(pid.value,int(h),event)
    def scan(self):
        @self.enumtype
        def cb(h,_):
            try:
                if self.u.IsWindowVisible(h):self.observe(h,"visible_top_level")
            except Exception as e:self.fail("window enumeration: "+str(e))
            return True
        require(self.u.EnumWindows(cb,0),"EnumWindows failed")
        h=self.u.GetForegroundWindow();pid=W.DWORD()
        known=bool(h and self.u.GetWindowThreadProcessId(h,C.byref(pid)))
        owned=(pid.value,int(h)) if known and self.owner.owns_pid(pid.value) else None
        self.ledger.poll_foreground(owned,known)
        if owned:self.strict_observation("foreground_poll")
        self.samples+=1
    def snapshot(self):return self.ledger.snapshot()
    def _thread(self):
        hooks=[]
        @self.cbtype
        def cb(hook,event,hwnd,obj,child,tid,ms):
            try:
                if event==3 or (event==0x8002 and obj==0 and child==0):self.observe(hwnd,"foreground_event" if event==3 else "show_event")
            except Exception as e:self.fail("audit callback: "+str(e))
        try:
            for event in (3,0x8002):
                h=self.u.SetWinEventHook(event,event,None,cb,0,0,0)
                require(h,"WinEvent hook failed");hooks.append(h)
            msg=W.MSG();self.scan();self.ready.set()
            while not self.done.is_set():
                while self.u.PeekMessageW(C.byref(msg),None,0,0,1):
                    self.u.TranslateMessage(C.byref(msg));self.u.DispatchMessageW(C.byref(msg))
                self.scan()
                if self.deadline is not None and time.monotonic()>=self.deadline:self.fail("independent session watchdog timeout")
                if self.stop_path is not None and self.stop_path.exists():self.fail("independent stop requested")
                if self.budget_check is not None and not self.budget_check():self.fail("independent resource guard")
                if self.fault or self.policy_violation:self.owner.emergency()
                self.done.wait(.05)
        except Exception as e:
            if self.fault is None:self.fault=str(e) or type(e).__name__
            try:self.owner.emergency()
            except Exception:pass
        finally:
            for h in hooks:
                if not self.u.UnhookWinEvent(h):
                    if self.fault is None:self.fault="UnhookWinEvent failed"
                    try:self.owner.emergency()
                    except Exception:pass
            self.ready.set()
    def start(self):
        self.thread=threading.Thread(target=self._thread,daemon=True);self.thread.start()
        require(self.ready.wait(5) and self.alive(),"WinEvent audit failed to initialize")
    def alive(self):return self.thread is not None and self.thread.is_alive() and self.ready.is_set() and not self.fault and not self.policy_violation
    def check(self):require(self.alive(),self.fault or self.policy_violation or "visibility audit not running")
    def finish(self):
        self.done.set()
        if self.thread:self.thread.join(5)
        return {"schema_version":2,"focus_policy":self.focus_policy,"started_utc":self.started_utc,"finished_utc":utc(),
                **self.ledger.evidence(),"poll_samples":self.samples,"fault":self.fault,"policy_violation":self.policy_violation,
                "thread_stopped":not bool(self.thread and self.thread.is_alive())}
