"""Fail-closed process classification for the native MP fixture.
Only the owned UE startup's exact SDK status query is distinct from a
competing build. No unknown process or actual compilation is accepted.
Do not persist command lines or private paths.
"""
import ctypes,json,subprocess
from ctypes import wintypes
from pathlib import Path
def argv_windows(cmd):
    argc=ctypes.c_int()
    f=ctypes.windll.shell32.CommandLineToArgvW
    f.argtypes=[wintypes.LPCWSTR,ctypes.POINTER(ctypes.c_int)]
    f.restype=ctypes.POINTER(wintypes.LPWSTR)
    result=f(cmd,ctypes.byref(argc))
    if not result:raise ValueError("invalid commandline")
    try:return [result[i] for i in range(argc.value)]
    finally:
        free=ctypes.windll.kernel32.LocalFree
        free.argtypes=[wintypes.HLOCAL];free.restype=wintypes.HLOCAL
        free(ctypes.cast(result,wintypes.HLOCAL))
def norm(x):return str(x).replace("\\","/").lower()
def sdk_query(row,ancestors,owned,project,engine):
    # owned maps Popen PID -> its unique isolated role directory.
    if norm(row.get("Name",""))!="dotnet.exe":return None
    if not norm(row.get("ExecutablePath") or "").startswith(norm(engine).rstrip("/")+"/binaries/thirdparty/dotnet/"):return None
    chain=[];parent=row.get("ParentProcessId")
    for a in ancestors:
        if a.get("ProcessId")!=parent:return None
        chain.append(parent)
        if parent in owned:
            if norm(a.get("Name",""))!="unrealeditor.exe":return None
            try:args=argv_windows(row.get("CommandLine") or "")
            except (ValueError,OSError):return None
            if len(args)!=9 or not norm(args[1]).endswith("/unrealbuildtool/unrealbuildtool.dll"):return None
            expected={"-mode=validateplatforms","-outputsdks","-allplatforms","-project="+norm(project),"-log="+norm(Path(owned[parent])/"Saved/Logs/AutoSDKInfo.txt"),"-verbose","-timestamps"}
            if {norm(x) for x in args[2:]}!=expected:return None
            return dict(owner=parent,chain=chain,kind="OWNED_SDK_STATUS_QUERY")
        if norm(a.get("Name","")) not in ("cmd.exe",):return None
        parent=a.get("ParentProcessId")
    return None
def process_rows(pids):
    ids=sorted({int(p) for p in pids if str(p).isdigit() and int(p)>0})
    if not ids:return []
    # Only candidate command line and a short parent chain, held in memory.
    cmd="$out=@();foreach($id0 in @("+",".join(map(str,ids))+")){$p=Get-CimInstance Win32_Process -Filter ('ProcessId = '+$id0);if($p){$parents=@();$par=$p.ParentProcessId;for($i=0;$i -lt 3;$i++){$a=Get-CimInstance Win32_Process -Filter ('ProcessId = '+$par);if(!$a){break};$parents+=($a|Select-Object Name,ProcessId,ParentProcessId);$par=$a.ParentProcessId};$out+=@{row=($p|Select-Object Name,ProcessId,ParentProcessId,ExecutablePath,CommandLine);ancestors=$parents}}};ConvertTo-Json -InputObject $out -Depth 5 -Compress"
    try:
        r=subprocess.run(["powershell.exe","-NoProfile","-NonInteractive","-Command",cmd],capture_output=True,text=True,timeout=4)
        if r.returncode:return []
        rows=json.loads(r.stdout) if r.stdout.strip() else []
        return rows if isinstance(rows,list) else [rows]
    except (OSError,ValueError,subprocess.TimeoutExpired):return []
def classify(conflicts,owned,project,engine):
    found={x["row"]["ProcessId"]:x for x in process_rows([p for _,p in conflicts]) if x.get("row")}
    rejected=[];receipts=[]
    for name,pid in conflicts:
        p=int(pid);data=found.get(p)
        if not data:
            receipts.append(dict(pid=p,status="exited_or_unavailable"));rejected.append((name,pid));continue
        row=data["row"];kind=sdk_query(row,data.get("ancestors",[]),owned,project,engine)
        if kind is not None:receipts.append(dict(pid=p,**kind))
        else:
            receipts.append(dict(pid=p,parent=row.get("ParentProcessId"),name=row.get("Name"),status="UNEXPECTED"))
            rejected.append((name,pid))
    return rejected,receipts
if __name__=="__main__":
    import sys
    print(json.dumps(classify([("unknown",p) for p in sys.argv[1:]],{},"","")[1]))
