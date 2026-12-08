from pathlib import Path
import hashlib,json,subprocess,os,sys
r=Path(r'D:/0 Sirro/Reports/GP-040-A');p=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
def blob(b):return hashlib.sha1(f'blob {len(b)}\0'.encode()+b).hexdigest()
def slot():return subprocess.check_output(['powershell','-NoProfile','-Command','@(Get-Process UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,MSBuild,cl,KingdomTwoCrowns -ErrorAction SilentlyContinue).Count'],text=True).strip()=='0'
pre=json.loads((r/'CP74-live-post.json').read_text())
assert all(blob((p/f).read_bytes())==v for f,v in pre.items())
assert slot(),'occupied slot'
base='Private/Physics2D/GP020Terrain/'
changed=[base+'J3TraversalDependency32.h',base+'J3GripCutover32.h']
assert not (p/changed[1]).exists()
post=dict(pre);backup=r/'CP75-preimages';backup.mkdir(exist_ok=False)
for f in changed:
    if (p/f).exists():
        dst=backup/f;dst.parent.mkdir(parents=True,exist_ok=True);dst.write_bytes((p/f).read_bytes())
    data=(r/'CP75-staged'/f).read_bytes()
    post[f]=blob(data)
assert slot(),'occupied slot after backup'
for f in changed:(p/f).write_bytes((r/'CP75-staged'/f).read_bytes())
assert all(blob((p/f).read_bytes())==v for f,v in post.items())
(r/'CP75-live-post.json').write_text(json.dumps(post,indent=2))
print('LIVE exact',[(f,post[f]) for f in changed],flush=True)
env=os.environ.copy();env['PWGV3_BOX2D_VERSION']='3.2.0'
args=[r'D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Build/BatchFiles/Build.bat','AST_V1_18Editor','Win64','Development',r'-Project=D:/PWG/AST_V1_18.uproject','-WaitMutex','-NoHotReloadFromIDE']
assert slot(),'occupied slot before build'
with (r/'cp75-build.log').open('xb') as f:
    proc=subprocess.Popen(args,env=env,stdout=f,stderr=subprocess.STDOUT,cwd=r'D:/PWG')
    print('BUILD_PID',proc.pid,flush=True)
    code=proc.wait()
(r/'cp75-build-exit.txt').write_text(str(code))
print('BUILD_EXIT',code,flush=True)
sys.exit(code)
