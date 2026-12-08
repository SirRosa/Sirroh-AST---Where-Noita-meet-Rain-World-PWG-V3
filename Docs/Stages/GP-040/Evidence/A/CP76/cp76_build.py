from pathlib import Path
import hashlib,json,subprocess,sys,os
r=Path(r'D:/0 Sirro/Reports/GP-040-A');p=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
def blob(b):return hashlib.sha1(f'blob {len(b)}\0'.encode()+b).hexdigest()
post=json.loads((r/'CP76-live-post.json').read_text())
assert all(blob((p/f).read_bytes())==v for f,v in post.items())
assert subprocess.check_output(['powershell','-NoProfile','-Command','@(Get-Process UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,MSBuild,cl,KingdomTwoCrowns -ErrorAction SilentlyContinue).Count'],text=True).strip()=='0','occupied slot'
env=os.environ.copy();env['PWGV3_BOX2D_VERSION']='3.2.0'
args=[r'D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Build/BatchFiles/Build.bat','AST_V1_18Editor','Win64','Development',r'-Project=D:/PWG/AST_V1_18.uproject','-WaitMutex','-NoHotReloadFromIDE']
with (r/'cp76-build.log').open('xb') as f:
    proc=subprocess.Popen(args,env=env,stdout=f,stderr=subprocess.STDOUT,cwd=r'D:/PWG')
    print('BUILD_PID',proc.pid,flush=True)
    code=proc.wait()
(r/'cp76-build-exit.txt').write_text(str(code))
print('BUILD_EXIT',code,flush=True)
sys.exit(code)
