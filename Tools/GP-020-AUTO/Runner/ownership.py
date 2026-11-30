"""Containment for trusted fixture children only. No desktop API or PID adoption."""
import os, signal, subprocess, sys, time
from pathlib import Path
from protocol import require
if os.name=="nt":
    import ctypes as C
    from ctypes import wintypes as W
    from win import OwnedJob
    class Accounting(C.Structure):
        _fields_=[("total_user",C.c_longlong),("total_kernel",C.c_longlong),
                  ("period_user",C.c_longlong),("period_kernel",C.c_longlong),
                  ("faults",W.DWORD),("total",W.DWORD),("active",W.DWORD),("terminated",W.DWORD)]

def linux_group(pgid):
    members=[]
    for p in Path("/proc").iterdir():
        if not p.name.isdigit(): continue
        try:
            row=(p/"stat").read_text().rsplit(")",1)[1].split()
            if int(row[2])==pgid and row[0]!="Z": members.append(int(p.name))
        except (FileNotFoundError,ProcessLookupError,PermissionError,ValueError,IndexError): pass
    return members

class Owned:
    def __init__(self):
        require(os.name=="nt" or sys.platform.startswith("linux"),"unsupported containment OS")
        self.children=[]
        self.job=OwnedJob() if os.name=="nt" else None
    def launch(self,root):
        log=(root/"role.log").open("xb")
        try:
            p=subprocess.Popen([sys.executable,str(Path(__file__).with_name("fixture.py")),str(root)],
                stdin=subprocess.PIPE,stdout=log,stderr=subprocess.STDOUT,
                **({"creationflags":subprocess.CREATE_NO_WINDOW} if self.job else {"start_new_session":True}))
        finally: log.close()
        self.children.append(p)
        try:
            if self.job: self.job.add(p)
            # Trusted bootstrap cannot spawn worker children before containment.
            p.stdin.write(b"G"); p.stdin.flush(); p.stdin.close()
        except BaseException:
            p.kill(); p.wait(timeout=5)
            if p.stdin and not p.stdin.closed: p.stdin.close()
            raise
        return p
    def exited(self,p):
        if self.job:return p.poll()
        if p.returncode is not None:return p.returncode
        r=os.waitid(os.P_PID,p.pid,os.WEXITED|os.WNOHANG|os.WNOWAIT)
        if r is None:return None
        return r.si_status if r.si_code==os.CLD_EXITED else -r.si_status
    def sample(self,p):
        rc=self.exited(p)
        if rc is not None:return {"exit_code":rc}
        if os.name!="nt":
            try:
                row=Path("/proc/%d/stat"%p.pid).read_text().rsplit(")",1)[1].split()
                return {"rss_bytes":int(row[21])*os.sysconf("SC_PAGE_SIZE"),
                        "cpu_s":(int(row[11])+int(row[12]))/os.sysconf("SC_CLK_TCK"),"creation_boot_ticks":int(row[19])}
            except (OSError,ValueError,IndexError): pass
        if self.job:
            try:
                class PMC(C.Structure):
                    _fields_=[("cb",W.DWORD),("faults",W.DWORD)]+[(n,C.c_size_t) for n in ("peak_ws","ws","quota_peak_paged","quota_paged","quota_peak_nonpaged","quota_nonpaged","pagefile","peak_pagefile","private_usage")]
                f=C.WinDLL("psapi",use_last_error=True).GetProcessMemoryInfo
                f.argtypes=[W.HANDLE,C.POINTER(PMC),W.DWORD];f.restype=W.BOOL
                m=PMC();m.cb=C.sizeof(m)
                require(f(int(p._handle),C.byref(m),m.cb),"memory query")
                t=[W.FILETIME() for _ in range(4)]
                q=self.job.k.GetProcessTimes;q.argtypes=[W.HANDLE]+[C.POINTER(W.FILETIME)]*4;q.restype=W.BOOL
                require(q(int(p._handle),*(C.byref(x) for x in t)),"CPU query")
                cpu=sum((x.dwHighDateTime<<32)+x.dwLowDateTime for x in t[2:])/1e7
                return {"rss_bytes":m.ws,"private_commit_bytes":m.private_usage,"cpu_s":cpu,
                        "creation_filetime":(t[0].dwHighDateTime<<32)+t[0].dwLowDateTime}
            except Exception as e:return {"rss_bytes":None,"cpu_s":None,"reason":str(e)}
        return {"rss_bytes":None,"cpu_s":None,"reason":"OS metric unavailable; fixture process_cpu_s in state"}
    def stop(self):
        remaining=[]; errors=[]
        if self.job:
            try:
                k=self.job.k
                k.TerminateJobObject.argtypes=[W.HANDLE,W.UINT];k.TerminateJobObject.restype=W.BOOL
                k.QueryInformationJobObject.argtypes=[W.HANDLE,C.c_int,W.LPVOID,W.DWORD,C.POINTER(W.DWORD)]
                k.QueryInformationJobObject.restype=W.BOOL
                require(k.TerminateJobObject(self.job.h,1),"TerminateJobObject failed")
                until=time.monotonic()+5
                while True:
                    a=Accounting()
                    require(k.QueryInformationJobObject(self.job.h,1,C.byref(a),C.sizeof(a),None),"job accounting unavailable")
                    if a.active==0:break
                    if time.monotonic()>=until:
                        remaining=["job-active:"+str(a.active)];break
                    time.sleep(.05)
            except Exception as e: errors.append(str(e))
            finally:
                try:self.job.close()
                except Exception as e:errors.append(str(e))
        else:
            for p in self.children:
                # The unreaped original child pins its process-group identity.
                # If already reaped, never signal an arbitrary recycled group.
                if p.returncode is None:
                    try:os.killpg(p.pid,signal.SIGKILL)
                    except ProcessLookupError:pass
                    except OSError as e:errors.append(str(e))
        for p in self.children:
            try:p.wait(timeout=5)
            except subprocess.TimeoutExpired:remaining.append(p.pid)
            if os.name!="nt":
                until=time.monotonic()+2
                while linux_group(p.pid) and time.monotonic()<until:time.sleep(.03)
                remaining.extend(linux_group(p.pid))
        return {"owned_remaining":remaining,"cleanup_errors":errors,
                "exit_codes":{str(p.pid):p.returncode for p in self.children}}
