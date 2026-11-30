from preflight import *
import os,sys,subprocess
root=R/"inspection-2-userdir"
idle();guard()
root.mkdir()
env=dict(os.environ,GP020_EXPECTED_SAVED=str(root/"Saved"),GP020_RESULT=str(R))
args=[r"D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe",str(P/"AST_V1_18.uproject"),"-run=PythonScript","-Script="+(R/"inspect_native_2.py").as_posix(),"-UserDir="+str(root),"-DisablePlugins=LudusAI","-EnablePlugins=PythonScriptPlugin,BlueprintAnalyzer","-unattended","-nullrhi","-nosound","-nosplash","-SCCProvider=None","-stdout","-FullStdOutLogOutput","-abslog="+str(R/"inspect-2-ue.log"),"-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorLoadingSavingSettings]:bAutoSaveEnable=False,[/Script/UnrealEd.EditorLoadingSavingSettings]:bMonitorContentDirectories=False"]
(R/"inspect-2-launch.json").write_text(json.dumps(args,indent=2))
with (R/"inspect-2-stdout.log").open("wb") as f:
    q=subprocess.Popen(args,cwd=P,env=env,stdout=f,stderr=subprocess.STDOUT)
    print("PID",q.pid,flush=True)
    try: code=q.wait(timeout=240)
    finally:
        if q.poll() is None:q.kill();q.wait()
guard()
print("INSPECT_EXIT",code,flush=True)
sys.exit(code)
