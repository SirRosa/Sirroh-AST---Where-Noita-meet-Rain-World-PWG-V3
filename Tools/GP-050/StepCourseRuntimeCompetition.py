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
    # Record evidence categories, never raw command lines or private paths.
    # A path or compiler host name alone is not proof of shared UE compilation.
    def dll(x):return any(a==x or a.endswith("/"+x) for a in args)
    ubt=dll("unrealbuildtool.dll");uat=dll("automationtool.dll")
    compiler=any(dll(x) for x in ("msbuild.dll","csc.dll","vbcscompiler.dll"))
    same_project=any(pwg in a or ue in a or a.endswith(".uproject") for a in args[1:])
    verb=args[1] if len(args)>1 else ""
    compile_cmd=verb in ("build","publish","restore","msbuild")
    parent_build=any(norm(a.get("Name","")) in ("msbuild.exe","cl.exe","link.exe","automationtool.exe","unrealbuildtool.exe") for a in parents)
    evidence=dict(ubt=ubt,uat=uat,compiler=compiler,projectReference=same_project,
                  compileVerb=compile_cmd,parentBuild=parent_build)
    base=dict(pid=pid,parent=row.get("ParentProcessId"),evidence=evidence)
    # Engine's documented ValidatePlatforms mode writes SDK status, not game
    # DLLs. When ancestry is not proven, retain uncertainty, not a safe claim.
    if ubt:
        i=next((i for i,a in enumerate(args) if a=="unrealbuildtool.dll" or a.endswith("/unrealbuildtool.dll")),-1)
        flags=args[i+1:]
        valid=flags.count("-mode=validateplatforms")==1 and flags.count("-outputsdks")==1
        allowed=all(a in ("-mode=validateplatforms","-outputsdks","-allplatforms","-verbose","-timestamps") or
                    a.startswith(("-platforms=","-project=","-log=")) for a in flags)
        if valid and allowed and not uat:
            return dict(base,kind="SDK_VALIDATION_OBSERVED",blocking=False,uncertain=True)
        return dict(base,kind="UNREAL_BUILD_TOOL",blocking=True)
    if uat:
        # UE -game actually launches two native Turnkey VerifySdk queries.
        # Require the exact command, engine dotnet executable, project and
        # report/log pair within one owned isolated role. No install/update.
        import re
        i=next((i for i,a in enumerate(args) if a=="automationtool.dll" or a.endswith("/automationtool.dll")),-1)
        flags=args[i+1:]
        engine_dotnet=norm(row.get("ExecutablePath") or "").startswith(ue+"binaries/thirdparty/dotnet/")
        fixed={"turnkey","-command=verifysdk","-utf8output","-waitforuatmutex","-nocompile","-nocompileuat","-nop4"}
        projectflag="-project="+norm(project);scriptflag="-scriptsforproject="+norm(project)
        def allowed(a):
            return a in fixed or a in (projectflag,scriptflag,"-platform=all") or bool(re.fullmatch(r"-device=win64@[a-z0-9._-]+",a)) or a.startswith(("-reportfilename=","-log="))
        exact=engine_dotnet and flags.count("turnkey")==1 and flags.count("-command=verifysdk")==1 and projectflag in flags and scriptflag in flags and all(allowed(a) for a in flags)
        for owner,folder in owned.items():
            dest=norm(Path(folder)/"Intermediate").rstrip("/")+"/"
            for index in ("0","1"):
                log="-log="+dest+"turnkeylog_"+index+".log"
                report="-reportfilename="+dest+"turnkeyreport_"+index+".log"
                if exact and log in flags and report in flags and sum(a.startswith("-log=") for a in flags)==1 and sum(a.startswith("-reportfilename=") for a in flags)==1:
                    # Exact role-bound SDK query; unresolved ancestry remains
                    # observational uncertainty, not exclusive-slot evidence.
                    chain=[a.get("ProcessId") for a in parents]
                    return dict(base,kind="ROLE_BOUND_TURNKEY_VERIFYSDK",owner=owner,ownerInAncestry=owner in chain,blocking=False,uncertain=True)
        return dict(base,kind="UNREAL_AUTOMATION_TOOL",blocking=True)
    if same_project and (compile_cmd or compiler or parent_build or verb in ("run","test")):
        return dict(base,kind="SHARED_PROJECT_COMPILATION",blocking=True)
    foreign=[a for a in args[1:] if a.startswith("d:/k2c-int/") and a.endswith(".csproj")]
    if foreign and not same_project and verb in ("run","test","build","restore","publish"):
        return dict(base,kind="SEPARATE_K8CI_TEST" if verb in ("run","test") else "SEPARATE_K8CI_BUILD",
                    blocking=False,uncertain=True)
    # Unattributed .NET tooling is monitored for real contention and changes
    # to pinned files. Do not equate any managed compilation with shared UE.
    return dict(base,kind="DOTNET_SCOPE_UNRESOLVED",blocking=False,uncertain=True)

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

def memory_pressure(sample,now,low_since=None,launching=False):
    """Stop at immediate hard limits or sustained physical pressure.
    Launch requirements unchanged. One transient sample near 2 GiB is
    not equivalent to exhausted memory. Commit reserve remains mandatory.
    Return (allowed, low_since) with monotonic time only.
    """
    if launching:return enough_memory(sample,True),None
    if sample["commitFree"]<3*GIB or sample["physicalFree"]<GIB:
        return False,low_since
    if sample["physicalFree"]>=2*GIB:return True,None
    since=now if low_since is None else low_since
    return now-since<4,since

def stamp(paths):
    out={}
    for p in paths:
        s=p.stat();out[str(p)]=(s.st_size,s.st_mtime_ns)
    return out
