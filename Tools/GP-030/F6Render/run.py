"""F6 R01 Tester-only runner. Use exact grant, baseline and source payload. Never execute on CI/author host."""
from pathlib import Path
import argparse, hashlib, json, re, subprocess, sys, time, traceback
import review

R=Path(__file__).resolve().parent
def blob(raw):return hashlib.sha1(("blob "+str(len(raw))+"\0").encode()+raw).hexdigest()
def demand(ok,why):
    if not ok:raise RuntimeError(why)
def preflight(payload,manifest,tested_sha):
    demand(not sys.flags.optimize,"assertions must remain enabled")
    demand(re.fullmatch(r"[a-f0-9]{40}",tested_sha) and payload["commit"]==tested_sha,"exact tested commit required")
    demand(set(payload["files"])==set(manifest["local_source"]),"unexpected/missing source path")
    for path,sha in manifest["local_source"].items():
        item=payload["files"][path]
        demand(item["sha"]==sha and blob(item["text"].encode("utf-8"))==sha,"bad payload blob "+path)
    for name,sha in manifest["retained_tools"].items():
        demand(blob((R/name).read_bytes())==sha,"bad retained tool "+name)
    return True

def execute(payload,manifest):
    # Import the exact previously verified A3 transaction only after offline preflight.
    import transaction as a3
    import ctypes
    from ctypes import wintypes
    demand(a3.R.resolve()==R and a3.P.exists() and a3.E.exists(),"wrong transaction roots")
    class Counters(ctypes.Structure):
        _fields_=[("cb",wintypes.DWORD),("PageFaultCount",wintypes.DWORD)]+[(k,ctypes.c_size_t) for k in
            ("PeakWorkingSetSize","WorkingSetSize","QuotaPeakPagedPoolUsage","QuotaPagedPoolUsage","QuotaPeakNonPagedPoolUsage",
             "QuotaNonPagedPoolUsage","PagefileUsage","PeakPagefileUsage","PrivateUsage")]
    api=ctypes.WinDLL("psapi",use_last_error=True).GetProcessMemoryInfo
    api.argtypes=(wintypes.HANDLE,ctypes.POINTER(Counters),wintypes.DWORD);api.restype=wintypes.BOOL
    def run_game(name,args):
        a3.idle()
        a3.dump(R/(name+"-args.json"),[str(x) for x in args]);samples=[];misses=0
        with (R/(name+".log")).open("wb") as stream:
            q=subprocess.Popen([str(x) for x in args],cwd=a3.P,stdout=stream,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
            a3.dump(R/(name+"-pid.json"),{"pid":q.pid,"started":time.time()})
            while q.poll() is None:
                c=Counters();c.cb=ctypes.sizeof(c)
                if api(wintypes.HANDLE(int(q._handle)),ctypes.byref(c),c.cb):
                    samples.append({"time":time.time(),"working":c.WorkingSetSize,"peak_working":c.PeakWorkingSetSize,"private":c.PrivateUsage})
                else:misses+=1
                time.sleep(0.1)
            code=q.wait()
        a3.dump(R/(name+"-memory.json"),{"pid":q.pid,"exit":code,"n":len(samples),"misses":misses,
              "peak_working_reported_bytes":max((s["peak_working"] for s in samples),default=None),
              "peak_private_sampled_bytes":max((s["private"] for s in samples),default=None),"samples":samples})
        return code
    def preview(m):
        exe=a3.E/"Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
        common=["-unattended","-nosplash","-nosound","-NoLiveCoding","-DisablePlugins=LudusAI","-SCCProvider=None","-ini:Engine:[/Script/EngineSettings.GameMapsSettings]:GameInstanceClass=/Script/Engine.GameInstance"]
        code=a3.run("material",[exe,a3.P/"AST_V1_18.uproject","-run=pythonscript","-script="+(R/"material.py").as_posix(),"-EnablePlugins=PythonScriptPlugin","-UserDir="+(R/"MaterialUser").as_posix(),"-abslog="+(R/"material-ue.log").as_posix(),*common])
        if code:return code
        demand((a3.P/a3.ASSET/"M_TerrainA3.uasset").is_file(),"material absent")
        a3.dump(R/"material-proof.json",{"sha256":a3.sha(a3.P/a3.ASSET/"M_TerrainA3.uasset")})
        results={}
        for case in review.CASES:
            user=R/("GameUser-"+case);saved=user/"Saved";log=R/(case+"-ue.log")
            demand(not user.exists() and not log.exists(),"run root already used")
            code=run_game(case,[a3.E/"Engine/Binaries/Win64/UnrealEditor.exe",a3.P/"AST_V1_18.uproject",
                "/Engine/Maps/Entry?game=/Script/AST_PWGv3.PWGv3TerrainA3GameMode","-game","-GP030A3","-GP030F6","-GP030F6Case="+case,
                "-GP030A3ExpectedSaved="+saved.as_posix(),"-UserDir="+user.as_posix(),"-abslog="+log.as_posix(),
                "-d3d12","-RenderOffscreen","-windowed","-ResX=1280","-ResY=720","-ForceRes",
                "-ExecCmds=r.AntiAliasingMethod 0,r.MotionBlurQuality 0,r.EyeAdaptationQuality 0",*common])
            try:
                demand(code==0,"nonzero UE exit "+str(code))
                result=review.validate(log,saved,case)
                memory=json.loads((R/(case+"-memory.json")).read_text())
                result["process_memory"]=memory
                results[case]={"exit":code,"review":"PASS_SCOPED","memory":"MEASURED" if memory["n"] else "NOT_MEASURED"}
                a3.dump(R/(case+"-review.json"),result)
            except Exception as e:
                results[case]={"exit":code,"review":"FAIL_OR_INCOMPLETE","reason":str(e)}
            a3.dump(R/"f6-runtime-summary.json",results)
        return 0 if all(v["review"]=="PASS_SCOPED" and v["memory"]=="MEASURED" for v in results.values()) and len(results)==4 else 77
    a3.run_preview=preview
    m=a3.prepare(payload);code=99
    try:
        a3.stage(payload);code=a3.original_build(m)
    except Exception:traceback.print_exc()
    finally:
        if (R/"transaction.started").exists():a3.restore(m)
    return code

if __name__=="__main__":
    parser=argparse.ArgumentParser();parser.add_argument("--tested-sha",required=True);parser.add_argument("--preflight-only",action="store_true")
    args=parser.parse_args()
    payload=json.loads((R/"source-payload.json").read_text(encoding="utf-8-sig"))
    manifest=json.loads((R/"manifest.json").read_text(encoding="utf-8"))
    preflight(payload,manifest,args.tested_sha)
    if args.preflight_only:print("F6 R01 payload preflight PASS");sys.exit(0)
    demand(sys.platform=="win32","Tester Windows only")
    sys.exit(execute(payload,manifest))
