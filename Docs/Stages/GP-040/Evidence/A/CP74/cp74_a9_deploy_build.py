from pathlib import Path
import hashlib,json,subprocess,os,sys
r=Path(r'D:/0 Sirro/Reports/GP-040-A')
p=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
def blob(b):return hashlib.sha1(f'blob {len(b)}\0'.encode()+b).hexdigest()
def slot():
 return subprocess.check_output(['powershell','-NoProfile','-Command','@(Get-Process UnrealEditor,UnrealEditor-Cmd,UnrealBuildTool,ShaderCompileWorker,MSBuild,cl,KingdomTwoCrowns -ErrorAction SilentlyContinue).Count'],text=True).strip()=='0'
pre=json.loads((r/'CP71-post.json').read_text());pre['Private/Physics2D/GP020Terrain/JointRuntime32.h']='9a5c87ff4297ab537088e96f84379b7d75f9feb3'
post=json.loads((r/'CP74-staged-post.json').read_text())
assert pre.keys()==post.keys()
assert all(blob((p/f).read_bytes())==v for f,v in pre.items()),'CP71 preimage mismatch'
changed=[f for f in pre if pre[f]!=post[f]]
assert len(changed)==5,changed
data={}
for f in changed:
 src=r/('CP73-staged' if f.endswith('J3TraversalDependency32.h') else 'CP74-staged-r02' if f.endswith(('JointBoundary32.h','JointRuntime32.h')) else 'CP72-staged')/f
 data[f]=src.read_bytes();assert blob(data[f])==post[f],f
print('VERIFIED',len(pre),'preimages',changed,flush=True)
assert slot(),'occupied slot'
backup=r/'CP74-A9-deploy-preimages'
assert not backup.exists()
for f in changed:
 dst=backup/f;dst.parent.mkdir(parents=True,exist_ok=True);dst.write_bytes((p/f).read_bytes());assert blob(dst.read_bytes())==pre[f]
assert slot(),'slot occupied after preimages, no project write'
assert all(blob((p/f).read_bytes())==v for f,v in pre.items())
done=[]
try:
 for f in changed:
  done.append(f);(p/f).write_bytes(data[f])
 assert all(blob((p/f).read_bytes())==v for f,v in post.items())
except BaseException:
 for f in done: (p/f).write_bytes((backup/f).read_bytes())
 raise
(r/'CP74-live-post.json').write_text(json.dumps(post,indent=2))
print('CP74 LIVE source exact verified',changed,flush=True)
assert slot(),'slot occupied after source deploy; build not started'
env=os.environ.copy();env['PWGV3_BOX2D_VERSION']='3.2.0'
args=[r'D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Build/BatchFiles/Build.bat','AST_V1_18Editor','Win64','Development',r'-Project=D:/PWG/AST_V1_18.uproject','-WaitMutex','-NoHotReloadFromIDE']
with (r/'cp74-build.log').open('xb') as f:
 proc=subprocess.Popen(args,env=env,stdout=f,stderr=subprocess.STDOUT,cwd=r'D:/PWG')
 print('BUILD_PID',proc.pid,flush=True)
 code=proc.wait()
(r/'cp74-build-exit.txt').write_text(str(code))
print('BUILD_EXIT',code,flush=True)
sys.exit(code)
