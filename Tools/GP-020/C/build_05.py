from preflight import *
import shutil,sys
idle();guard()
candidate=json.loads((R/"candidate-04.json").read_text())
assert len(candidate)==66 and all(sha(P/k)==v for k,v in candidate.items())
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private")
changes=[base/"Physics2D/PWGv3DynamicPlayground.cpp",base/"Physics2D/PWGv3DynamicPlayground.h",base/"PWGv3SandboxGameMode.cpp",base/"Physics2D/PWGv3PlanarMode.cpp"]
for path in changes:
 safe(P/path);shutil.copyfile(R/"Stage"/path,P/path)
args=[r"D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Build\BatchFiles\Build.bat","AST_V1_18Editor","Win64","Development","-Project="+str(P/"AST_V1_18.uproject"),"-WaitMutex","-NoHotReloadFromIDE"]
with (R/"build-05.log").open("wb") as f:
 q=subprocess.Popen(args,cwd=P,stdout=f,stderr=subprocess.STDOUT); print("BUILD_PID",q.pid,flush=True);code=q.wait()
guard();print("BUILD_EXIT",code,flush=True)
changed={k:[v,sha(P/k)] for k,v in candidate.items() if sha(P/k)!=v}
print("DIFF",json.dumps(changed),flush=True)
assert set(changed)<={x.as_posix() for x in changes}|{"Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll","Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor.modules"}
if code==0:
 new={k:sha(P/k) for k in candidate}
 (R/"candidate-05.json").write_text(json.dumps(new,indent=2))
 print("CANDIDATE_SHA",sha(R/"candidate-05.json"),"DLL",new["Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll"],flush=True)
sys.exit(code)
