"""Resource/project-aware ordinary gameplay observations (not strict slot acceptance).

Keep strict CP177 runner unchanged. Process name alone is not a build receipt.
Stop on real competing game/native build, identifiable PWG/UE toolchain,
changed pinned inputs, changed protected saves, or actual memory exhaustion.
Unattributed .NET events are uncertainty, not a whitelist or a claim of safety.
No privileges, ACL, security policy, foreign process control or save mutations.
"""
import ctypes, time
from pathlib import Path
from StepCourseConflictWitness import process_rows, sdk_query, argv_windows, norm
GIB=1024**3

def classify_row(name,pid,data,owned,project,engine):
    if name.lower()!="dotnet.exe":
        return dict(pid=pid,kind="COMPETING_GAME_OR_BUILD",blocking=True)
    if not data:
        return dict(pid=pid,kind="DOTNET_IDENTITY_UNAVAILABLE",blocking=False,uncertain=True)
    row=data["row"];parents=data.get("ancestors",[])
    sdk=sdk_query(row,parents,owned,project,engine)
    if sdk:return dict(pid=pid,**sdk,blocking=False)
    try:args=argv_windows(row.get("CommandLine") or "")
    except (ValueError,OSError):args=[]
    args=[norm(a) for a in args]
    pwg=norm(Path(project).parent).rstrip("/")+"/"
    ue=norm(engine).rstrip("/")+"/"
    # Exact executable/command argument evidence of the project/toolchain.
    toolchains=("unrealbuildtool.dll","automationtool.dll","msbuild.dll","csc.dll","vbcscompiler.dll")
    native=any(any(a.endswith("/"+x) or a==x for x in toolchains[:2]) for a in args)
    same_project=any(pwg in a or ue in a or a.endswith(".uproject") for a in args[1:])
    compile_cmd=bool(len(args)>1 and args[1] in ("build","publish","restore","msbuild"))
    parent_build=any(norm(a.get("Name","")) in ("msbuild.exe","cl.exe","link.exe","automationtool.exe","unrealbuildtool.exe") for a in parents)
    if native or same_project or compile_cmd or parent_build:
        return dict(pid=pid,parent=row.get("ParentProcessId"),kind="IDENTIFIED_BUILD_OR_PROJECT_TOOL",blocking=True)
    # A separate K8CI .NET test is not a concurrent UE or Kingdom game.
    # Record that it was observed, without declaring exclusive-slot proof.
    if len(args)>1 and args[1] in ("run","test"):
        for i,a in enumerate(args[:-1]):
            if a=="--project":
                f=args[i+1]
                if f.startswith("d:/k2c-int/") and "/tests/" in f and f.endswith(".csproj"):
                    return dict(pid=pid,parent=row.get("ParentProcessId"),kind="SEPARATE_K8CI_TEST",blocking=False,uncertain=True)
    return dict(pid=pid,parent=row.get("ParentProcessId"),kind="DOTNET_SCOPE_UNRESOLVED",blocking=False,uncertain=True)

def classify_runtime(candidates,owned,project,engine):
    ids=[p for name,p in candidates if name.lower()=="dotnet.exe"]
    rows={x["row"]["ProcessId"]:x for x in process_rows(ids) if x.get("row")}
    return [classify_row(n,int(p),rows.get(int(p)),owned,project,engine) for n,p in candidates]

class MemoryStatus(ctypes.Structure):
    _fields_=[("length",ctypes.c_ulong),("load",ctypes.c_ulong),
        ("totalPhysical",ctypes.c_ulonglong),("availPhysical",ctypes.c_ulonglong),
        ("totalPageFile",ctypes.c_ulonglong),("availPageFile",ctypes.c_ulonglong),
        ("totalVirtual",ctypes.c_ulonglong),("availVirtual",ctypes.c_ulonglong),
        ("availExtendedVirtual",ctypes.c_ulonglong)]
def memory():
    m=MemoryStatus();m.length=ctypes.sizeof(m)
    if not ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m)):
        raise OSError("memory status unavailable")
    return dict(physicalFree=m.availPhysical,commitFree=m.availPageFile)

def enough_memory(sample,launching=False):
    return sample["physicalFree"]>=(4 if launching else 2)*GIB and sample["commitFree"]>=(6 if launching else 3)*GIB

def stamp(paths):
    out={}
    for p in paths:
        s=p.stat();out[str(p)]=(s.st_size,s.st_mtime_ns)
    return out
