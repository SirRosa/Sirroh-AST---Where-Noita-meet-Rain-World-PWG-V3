"""Windows backend. No calls at import; use only with explicit exclusive desktop."""
import ctypes as C
from ctypes import wintypes as W
import subprocess, json
from pathlib import Path
from core import require
import hashlib, os, time

class Mouse(C.Structure):
    _fields_=[("dx",W.LONG),("dy",W.LONG),("data",W.DWORD),("flags",W.DWORD),("time",W.DWORD),("extra",C.c_size_t)]
class Key(C.Structure):
    _fields_=[("vk",W.WORD),("scan",W.WORD),("flags",W.DWORD),("time",W.DWORD),("extra",C.c_size_t)]
class Union(C.Union):
    _fields_=[("mi",Mouse),("ki",Key)]
class Event(C.Structure):
    _fields_=[("type",W.DWORD),("value",Union)]

class Windows:
    def __init__(self):
        self.u=C.WinDLL("user32",use_last_error=True)
        self.u.SetProcessDPIAware()
        for name,args,ret in [
            ("IsWindow",[W.HWND],W.BOOL),("IsWindowVisible",[W.HWND],W.BOOL),
            ("GetWindowThreadProcessId",[W.HWND,C.POINTER(W.DWORD)],W.DWORD),
            ("GetForegroundWindow",[],W.HWND),("SetForegroundWindow",[W.HWND],W.BOOL),
            ("GetClassNameW",[W.HWND,W.LPWSTR,C.c_int],C.c_int),
            ("GetClientRect",[W.HWND,C.POINTER(W.RECT)],W.BOOL),
            ("ClientToScreen",[W.HWND,C.POINTER(W.POINT)],W.BOOL),
            ("SetCursorPos",[C.c_int,C.c_int],W.BOOL),
            ("GetCursorPos",[C.POINTER(W.POINT)],W.BOOL),
            ("WindowFromPoint",[W.POINT],W.HWND),
            ("GetAncestor",[W.HWND,W.UINT],W.HWND),
            ("PostMessageW",[W.HWND,W.UINT,W.WPARAM,W.LPARAM],W.BOOL),
            ("GetAsyncKeyState",[C.c_int],C.c_short),
            ("SendInput",[W.UINT,C.POINTER(Event),C.c_int],W.UINT)]:
            f=getattr(self.u,name);f.argtypes=args;f.restype=ret
    def owner(self,h):
        pid=W.DWORD()
        return pid.value if not self.u.IsWindow(h) else (self.u.GetWindowThreadProcessId(h,C.byref(pid)) and pid.value)
    def foreground(self):return self.u.GetForegroundWindow() or 0
    def windows(self,pid):
        out=[]
        cbtype=C.WINFUNCTYPE(W.BOOL,W.HWND,W.LPARAM)
        @cbtype
        def cb(h,_):
            name=C.create_unicode_buffer(128)
            self.u.GetClassNameW(h,name,128)
            if self.owner(h)==pid and self.u.IsWindowVisible(h) and name.value=="UnrealWindow":
                out.append(h)
            return True
        self.u.EnumWindows.argtypes=[cbtype,W.LPARAM]
        self.u.EnumWindows.restype=W.BOOL
        require(self.u.EnumWindows(cb,0),"EnumWindows failed")
        return out
    def target(self,pid):
        hs=self.windows(pid)
        require(len(hs)==1,"missing/ambiguous UnrealWindow")
        return hs[0]
    def activate(self,h,owned):
        # Never steal focus from an unrelated application or desktop.
        require(self.foreground() in owned and h in owned,"foreign foreground; stop")
        if self.foreground()!=h:
            self.u.SetForegroundWindow(h)
        require(self.foreground()==h,"activation denied")
    def rect(self,h):
        r=W.RECT();p=W.POINT()
        require(self.u.GetClientRect(h,C.byref(r)) and self.u.ClientToScreen(h,C.byref(p)),"client rect")
        require(r.right>0 and r.bottom>0,"empty rect")
        return p.x,p.y,r.right,r.bottom
    def point(self,h,x,y):
        a,b,w,z=self.rect(h)
        require(0<=x<w and 0<=y<z,"mouse outside client")
        hit=self.u.WindowFromPoint(W.POINT(a+x,b+y))
        require(self.u.GetAncestor(hit,2)==h,"mouse obstructed")
        return a+x,b+y
    def mouse_target(self,h):
        p=W.POINT()
        require(self.u.GetCursorPos(C.byref(p)),"cannot read cursor")
        x,y,w,z=self.rect(h)
        require(x<=p.x<x+w and y<=p.y<y+z,"cursor outside owned client")
        hit=self.u.WindowFromPoint(p)
        require(self.u.GetAncestor(hit,2)==h,"cursor over foreign/obstructing window")
    def move(self,h,x,y):
        a,b=self.point(h,x,y)
        require(self.u.SetCursorPos(a,b),"cursor move failed")
    def vk(self,code):
        keys={"SPACE":32,"ESC":27,"ENTER":13,"TAB":9,"SHIFT":16,"CTRL":17,
              "ALT":18,"TILDE":192,"NUM7":103,"UP":38,"DOWN":40,"LEFT":37,"RIGHT":39}
        if code in keys:return keys[code]
        if len(code)==1 and code in "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789":return ord(code)
        if code.startswith("F") and code[1:].isdigit() and 1<=int(code[1:])<=12:return 111+int(code[1:])
        raise RuntimeError("unsupported physical key: "+code)
    def pre_down(self,code):
        vk={"MOUSE_LEFT":1,"MOUSE_RIGHT":2,"MOUSE_MIDDLE":4}.get(code)
        if vk is None:vk=self.vk(code)
        require(not self.u.GetAsyncKeyState(vk)&0x8000,"key/button already physically held")
    def send(self,code,down):
        event=Event()
        if code in ("MOUSE_LEFT","MOUSE_RIGHT","MOUSE_MIDDLE"):
            base={"MOUSE_LEFT":2,"MOUSE_RIGHT":8,"MOUSE_MIDDLE":32}[code]
            vk={"MOUSE_LEFT":1,"MOUSE_RIGHT":2,"MOUSE_MIDDLE":4}[code]
            event.type=0;event.value.mi=Mouse(0,0,0,base if down else base*2,0,0)
        else:
            vk=self.vk(code)
            flags=(0 if down else 2) | (1 if code in ("UP","DOWN","LEFT","RIGHT") else 0)
            event.type=1;event.value.ki=Key(vk,0,flags,0,0)
        require(self.u.SendInput(1,C.byref(event),C.sizeof(event))==1,"SendInput rejected")
    def capture(self,h,path):
        from PIL import ImageGrab
        require(self.foreground()==h,"capture focus")
        x,y,w,z=self.rect(h)
        for a,b in [(0,0),(w-1,0),(0,z-1),(w-1,z-1),(w//2,z//2)]:self.point(h,a,b)
        image=ImageGrab.grab(bbox=(x,y,x+w,y+z),all_screens=True)
        require(self.foreground()==h and self.rect(h)==(x,y,w,z),"capture invalidated")
        for a,b in [(0,0),(w-1,0),(0,z-1),(w-1,z-1),(w//2,z//2)]:self.point(h,a,b)
        require(not Path(path).exists(),"capture exists")
        image.save(path)
    def close(self,p):
        for h in self.windows(p.pid):
            if p.poll() is None and self.owner(h)==p.pid:self.u.PostMessageW(h,16,0,0)
    @staticmethod
    def ps(script):
        return subprocess.check_output(["powershell","-NoProfile","-NonInteractive","-Command",script],
                                       text=True,encoding="utf-8",timeout=15).strip()
    def loopback(self,pid,port):
        require(type(pid)==type(port)==int,"invalid endpoint args")
        raw=self.ps("Get-NetUDPEndpoint -OwningProcess %d | Select-Object LocalAddress,LocalPort | ConvertTo-Json -Compress"%pid)
        data=json.loads(raw);data=data if isinstance(data,list) else [data]
        endpoints=[x for x in data if x["LocalPort"]==port]
        require(endpoints and all(x["LocalAddress"]=="127.0.0.1" for x in endpoints),"host not loopback-only")
        return endpoints
    def memory(self,pid):
        require(type(pid) is int and pid>0,"invalid memory PID")
        script=("$p=Get-Process -Id %d -ErrorAction Stop; "
                "$g=@(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory "
                "-ErrorAction SilentlyContinue | Where-Object Name -Like 'pid_%d_*'); "
                "$o=[ordered]@{ProcessRAMBytes=$p.WorkingSet64;ProcessPrivateBytes=$p.PrivateMemorySize64;"
                "gpu_instances=$g.Count;ProcessVRAMBytes=$null;ProcessSharedGPUBytes=$null}; "
                "if($g.Count -gt 0){$o.ProcessVRAMBytes=($g|Measure-Object -Property DedicatedUsage -Sum).Sum;"
                "$o.ProcessSharedGPUBytes=($g|Measure-Object -Property SharedUsage -Sum).Sum}; "
                "$o|ConvertTo-Json -Compress")%(pid,pid)
        return json.loads(self.ps(script))

    def busy(self):
        return self.ps("Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor.*|UnrealBuildTool|ShaderCompileWorker|AST_V1_18.*|MSBuild|cl)\.exe$' -or ($_.Name -eq 'dotnet.exe' -and $_.CommandLine -match 'UnrealBuildTool')} | Select-Object ProcessId,Name | ConvertTo-Json -Compress")
    def shared_bytes(self,path):
        """Read with FILE_SHARE_READ | WRITE | DELETE, allowing UE atomic replacement."""
        import msvcrt
        k=C.WinDLL("kernel32",use_last_error=True)
        k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE]
        k.CreateFileW.restype=W.HANDLE
        k.CloseHandle.argtypes=[W.HANDLE];k.CloseHandle.restype=W.BOOL
        h=k.CreateFileW(str(path),0x80000000,7,None,3,0x08000000,None)
        if h==C.c_void_p(-1).value:raise C.WinError(C.get_last_error())
        try:fd=msvcrt.open_osfhandle(h,os.O_RDONLY|os.O_BINARY)
        except BaseException:k.CloseHandle(h);raise
        with os.fdopen(fd,"rb") as f:return f.read()
    def shared_digest(self,path):
        import msvcrt
        k=C.WinDLL("kernel32",use_last_error=True)
        k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE]
        k.CreateFileW.restype=W.HANDLE
        for _ in range(8):
            handle=k.CreateFileW(str(path),0x80000000,7,None,3,0x08000000,None)
            if handle!=C.c_void_p(-1).value:
                with os.fdopen(msvcrt.open_osfhandle(handle,os.O_RDONLY|os.O_BINARY),"rb") as f:
                    return hashlib.file_digest(f,"sha256").hexdigest()
            time.sleep(.15)
        raise OSError(C.get_last_error(),"shared read failed")

class BasicLimit(C.Structure):
    _fields_=[("process_time",C.c_longlong),("job_time",C.c_longlong),("flags",W.DWORD),
              ("min_ws",C.c_size_t),("max_ws",C.c_size_t),("active_limit",W.DWORD),
              ("affinity",C.c_size_t),("priority",W.DWORD),("scheduling",W.DWORD)]
class IoCounters(C.Structure):
    _fields_=[(s,C.c_ulonglong) for s in ("read_ops","write_ops","other_ops","read_bytes","write_bytes","other_bytes")]
class ExtendedLimit(C.Structure):
    _fields_=[("basic",BasicLimit),("io",IoCounters),("process_mem",C.c_size_t),
              ("job_mem",C.c_size_t),("peak_process",C.c_size_t),("peak_job",C.c_size_t)]
class OwnedJob:
    """Kill-on-close scoped to only children assigned through their original handles."""
    def __init__(self):
        self.k=C.WinDLL("kernel32",use_last_error=True)
        for name,args,ret in [("CreateJobObjectW",[W.LPVOID,W.LPCWSTR],W.HANDLE),
            ("SetInformationJobObject",[W.HANDLE,C.c_int,W.LPVOID,W.DWORD],W.BOOL),
            ("AssignProcessToJobObject",[W.HANDLE,W.HANDLE],W.BOOL),
            ("CloseHandle",[W.HANDLE],W.BOOL)]:
            f=getattr(self.k,name);f.argtypes=args;f.restype=ret
        self.h=self.k.CreateJobObjectW(None,None)
        require(self.h,"CreateJobObject failed")
        info=ExtendedLimit();info.basic.flags=0x2000
        if not self.k.SetInformationJobObject(self.h,9,C.byref(info),C.sizeof(info)):
            self.close();raise OSError(C.get_last_error(),"job kill-on-close unavailable")
    def add(self,p):
        require(p.poll() is None,"process already exited")
        require(self.k.AssignProcessToJobObject(self.h,int(p._handle)),"job assignment failed")
    def close(self):
        if self.h:
            require(self.k.CloseHandle(self.h),"CloseHandle job failed");self.h=None
