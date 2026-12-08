"""CP109 original Ground Lower Drop, using CP69B grounded-on-top setup. Fresh isolated run, unchanged existing protected saves, no build."""
import struct,zlib,pathlib,hashlib,json,shutil,os,stat,subprocess,datetime,time,ctypes as C,ctypes.wintypes as W,msvcrt,re,uuid,traceback,sys
P=pathlib.Path
r=P('D:/PWGT/INT01');p=P('D:/PWG');base=P('D:/PWG')
manifest_path=P('D:/PWGT/RIG-SP-PREFLIGHT-06/standalone-launch-manifest.json')
def sha(f):
 with f.open('rb') as s:return hashlib.file_digest(s,'sha256').hexdigest()
def safe(f):
 for x in (f,*f.parents):
  if x.exists():assert not x.is_symlink() and not x.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT,str(x)
def readjson(f):return json.loads(f.read_text(encoding='utf-8-sig'))
def utc():return datetime.datetime.now(datetime.timezone.utc)
def fresh(s):
 try:return -.5<=(utc()-datetime.datetime.fromisoformat(s['utc'].replace('Z','+00:00'))).total_seconds()<=2
 except (KeyError,ValueError,TypeError):return False
def log(event,**kw):
 print(event,json.dumps(kw,ensure_ascii=True),flush=True)
 with (out/'events.jsonl').open('a',encoding='utf-8') as f:f.write(json.dumps(dict(event=event,utc=utc().isoformat(),**kw))+'\n')
def census():
 cmd="$p=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\\.exe$|^link\\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance' -and $_.CommandLine -notmatch 'D:/K8C/Analysis/Test-Production31.ps1' -and $_.CommandLine -notmatch 'D:/K8C/Analysis/Test-Production49.ps1')}); Write-Output $p.Count"
 return int(subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',cmd],text=True,timeout=25).strip())
assert sys.argv[1:] in (['128'],['256'])
side=int(sys.argv[1])
package=P(r'D:/0 Sirro/Reports/GP-040-A')
DLL=p/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll';GAME=p/'Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll'
source=(package/'CP111-source.txt').read_text().strip()
assert len(source)==40
post=readjson(package/'CP111-post.json')
for k,v in post.items():
 data=(p/'Plugins/AST_PWGv3/Source/AST_PWGv3'/k).read_bytes()
 assert hashlib.sha1(b'blob '+str(len(data)).encode()+b'\0'+data).hexdigest()==v,k
currentPins={x.relative_to(p).as_posix():sha(x) for x in (p/'Plugins/AST_PWGv3/Source/AST_PWGv3').rglob('*') if x.is_file()}
currentPins.update({x.relative_to(p).as_posix():sha(x) for x in (DLL,GAME,p/'Plugins/AST_PWGv3/AST_PWGv3.uplugin')})
for row in readjson(package/'CP06-assets.json'):
 a=p/'Plugins/AST_ParkourSystem/Content'/row['asset']
 assert sha(a).lower()==row['sha256'].lower()
 currentPins[a.relative_to(p).as_posix()]=sha(a)
build=dict(exit=0,commit=source,dllSHA256=sha(DLL),gameSHA256=sha(GAME),scaledSide=side)
candidate={'protectedSaveFingerprint':{'Saved/SaveGames/PWGv2_asd.sav':'e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68','Saved/SaveGames/SirrohCharacter.sav':'7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513'},'candidateInputs':currentPins}
assert sha(manifest_path)=='7bb2eb7a10b90c7d7cbc11b6bfda8486a13f9e4fc0b6f0e01c083eb0cf050cfa'
manifest=readjson(manifest_path)
def guard():
 assert shutil.disk_usage(p).free>=20*1024**3,'disk reserve'
 assert sha(DLL)==build['dllSHA256'] and sha(GAME)==build['gameSHA256'],'DLL mismatch'
 assert {x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}==candidate['protectedSaveFingerprint'],'protected saves changed'
for x in (p,base,r):safe(x)
assert readjson(p/'Binaries/Win64/UnrealEditor.modules')['BuildId']==readjson(p/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor.modules')['BuildId']
assert 'Result: Succeeded' in (package/'cp111-build.log').read_text(encoding='utf-16-le')
guard();assert census()==0,'UE/BUILD slot not free'
run='20261208-GP040-CP112-LOWER-DROP-R01';out=package/'CP112-LOWER-DROP-R01';out.mkdir(exist_ok=False)
(out/'physical-inputs.json').write_text(json.dumps(currentPins,indent=2))
assert shutil.disk_usage(p).free>=23*1024**3
root=p/'Saved/ChatGPT/PWGv3/GP-010'/run;safe(root);assert not root.exists()
roles=[];commit=build['commit'];dllhash=build['dllSHA256']
k=C.WinDLL('kernel32',use_last_error=True)
k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE];k.CreateFileW.restype=W.HANDLE
k.CloseHandle.argtypes=[W.HANDLE];k.CloseHandle.restype=W.BOOL
def shared(path):
 h=k.CreateFileW(str(path),0x80000000,7,None,3,0x08000000,None)
 if h==C.c_void_p(-1).value:raise OSError(C.get_last_error(),'CreateFileW')
 try:fd=msvcrt.open_osfhandle(h,os.O_RDONLY|os.O_BINARY)
 except BaseException:k.CloseHandle(h);raise
 with os.fdopen(fd,'rb') as f:return f.read()
def native(q):
 try:return shared(q['log']).decode('utf-8-sig',errors='replace')
 except OSError:return ''
def identity(q,s):
 return all(s.get(a)==b for a,b in dict(version=1,pid=q['proc'].pid,nonce=q['nonce'],role=q['role'],run_id=run,commit=commit,build_id=dllhash,map=manifest['identity']['map']).items())
def state(q):
 try:s=json.loads(shared(q['bridge']/'state.json'))
 except (OSError,ValueError):return None
 assert identity(q,s),'bridge identity mismatch'
 return s if fresh(s) else None
def alive():
 guard()
 for q in roles:assert q['proc'].poll() is None,'UE exited: '+q['role']
def wait(fn,seconds,label):
 end=time.monotonic()+seconds
 while time.monotonic()<end:
  alive();v=fn()
  if v:return v
  time.sleep(.15)
 raise RuntimeError('timeout '+label)
def paths(q,v):
 return P(v['actual_saved_dir'])==q['root']/'Saved' and P(v['actual_user_dir'])==q['root'] and P(v['actual_log'])==q['log']
def c_ready(q,s):
 if not s:return False
 v=s['state'];role='ROLE_Authority' if q['role']=='host' else 'ROLE_AutonomousProxy'
 if not (s.get('phase')=='gameplay' and s.get('possessed') and s.get('input_enabled') and v.get('physical_probe') and v.get('imc_active') and v.get('legacy_actor_count')==0 and v.get('pawn_class')==manifest['identity']['pawnClass'] and v.get('net_role')==role):return False
 try:a=json.loads(shared(q['bridge']/'c-input-ready.json'))
 except (OSError,ValueError):return False
 return identity(q,a) and a.get('kind')=='c_input_ready' and a.get('pawn_id')==s['pawn_id'] and a.get('pawn_epoch')==s['pawn_epoch'] and paths(q,a)
def write_atomic(path,data):
 tmp=path.with_suffix('.pending');assert not path.exists() and not tmp.exists()
 with tmp.open('x',encoding='utf-8') as f:json.dump(data,f);f.flush();os.fsync(f.fileno())
 os.replace(tmp,path)
def launch(role):
 guard()
 rr=root/'GP-010-B/roles'/role/'1';safe(rr);assert not rr.exists()
 save=rr/'Saved/SaveGames';bridge=rr/'bridge';private=rr/'d2-private';save.mkdir(parents=True);bridge.mkdir();private.mkdir()
 sid=subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command','[Security.Principal.WindowsIdentity]::GetCurrent().User.Value'],text=True,timeout=10).strip()
 assert re.fullmatch(r'S-\d(-\d+)+',sid)
 subprocess.run(['icacls',str(private),'/inheritance:r','/grant:r',f'*{sid}:(OI)(CI)F','*S-1-5-18:(OI)(CI)F'],check=True,capture_output=True,timeout=15)
 acl=subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',"$a=Get-Acl -LiteralPath '"+str(private)+"';if(!$a.AreAccessRulesProtected){exit 7};$a.Access|ForEach-Object{$_.IdentityReference.Translate([Security.Principal.SecurityIdentifier]).Value}"],text=True,timeout=15).split()
 assert set(acl)=={sid,'S-1-5-18'}
 nonce=uuid.uuid4().hex;subs={'{ROLE_ROOT}':str(rr),'{FRESH_RUN_ID}':run,'{FRESH_NONCE}':nonce,'{NEW_SOURCE_COMMIT}':commit,'{NEW_DLL_SHA256}':dllhash}
 args=[]
 for arg in manifest['launch']['argv']:
  for a,b in subs.items():arg=arg.replace(a,b)
  if arg.startswith('-PWGv3Role='):arg='-PWGv3Role='+role
  if arg.startswith(('-ResX=','-ResY=')):continue
  args.append(arg)
 args=[x for x in args if not x.startswith('-PWGv3Rig')]
 args[1]=str(p/'AST_V1_18.uproject');args[2]=manifest['identity']['map']+'?listen' if role=='host' else '127.0.0.1:17785'
 args+=['-notraceserver','-MULTIHOME=127.0.0.1','-Port=17785','-ResX=880','-ResY=540','-WinY=40','-WinX='+('10' if role=='host' else '920'),]
 args+=['-PWGv3GP040GroundWitness','-PWGv3GP040GroundMotor','-PWGv3GP040CatchMotor','-PWGv3GP040CatchPresentation','-PWGv3GP040Capture','-PWGv3GP040CatchFixture','-PWGv3GP040CatchFixtureAP','-PWGv3GP040CatchFixtureFree','-PWGv3GP040FieldPerf','-PWGv3GP040HangUp','-PWGv3GP040LowerDrop','-PWGv3GP040CloseCapture','-PWGv3GP040CatchIngress','-PWGv3GP040NativeAstInput','-PWGv3GP040NativeAstVisual','-PWGv3GP040IKTrace','-PWGv3GP040NativeAstDrop','-PWGv3GP040TraversalNP','-PWGv3J1Terrain','-PWGv3J1WorldId=17','-PWGv3J1FloorBottom=2','-PWGv3J1FloorThickness=1','-PWGv3J1RemovalHalfCells=12','-PWGv3J3TerrainMP','-PWGv3J3PhaseTrace','-PWGv3Fix001Diagnostic','-PWGv3GP031ScaledSide='+str(side),'-trace=net,NetworkPrediction','-NetTrace=1','-tracefile='+str(out/(role+'.utrace'))]
 assert not any(a.startswith(('-PWGv3J3AttachedPilot','-PWGv3GP031SupportAudit','-PWGv3GP031Metrics','-PWGv3GP031F5Root=','-PWGv3INTTerrainCatchPilot','-PWGv3GP031Style','-PWGv3GP031Showcase','-PWGv3GP031DiagnosticScene')) for a in args)
 if role=='host':args+=['-PWGv3D2Pilot']
 else:args+=['-PWGv3CombatRigSlicedStartup','-PWGv3CombatPrewarmPilot',]
 args+=['-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=512,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0']
 assert args[1]==str(p/'AST_V1_18.uproject')
 (rr/'launch.json').write_text(json.dumps(args,indent=2))
 with (rr/'stdout.log').open('wb') as f:proc=subprocess.Popen(args,cwd=str(p),stdout=f,stderr=subprocess.STDOUT)
 q=dict(role=role,proc=proc,root=rr,bridge=bridge,private=private,save=save,log=rr/'UE.log',nonce=nonce,seq=0);roles.append(q)
 log('LAUNCH',role=role,pid=proc.pid,run=run)
 q['initial']=wait(lambda: (s if c_ready(q,s) else None) if (s:=state(q)) else None,500,role+' C-ready')
 return q
def cmd(q,op,**fields):
 assert q['role']=='host' and op in ('init','reset')
 q['seq']+=1
 request=dict(version=1,pid=q['proc'].pid,seq=q['seq'],run_id=run,nonce=q['nonce'],op=op,**fields)
 write_atomic(q['private']/'request.json',request)
 def poll():
  try:v=json.loads(shared(q['private']/('reply-%d.json'%q['seq'])))
  except (OSError,ValueError):return None
  assert v['seq']==q['seq'] and v['pid']==q['proc'].pid and v['op']==op and v['status']=='PASS',v
  return v
 log('COMMAND',role=q['role'],op=op,reply=wait(poll,45,op))
def writer(q):
 s=wait(lambda:s if (s:=state(q)) and c_ready(q,s) and s['state'].get('fixture_ready') else None,60,q['role']+' fixture')
 raw=native(q)
 assert 'PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED opt_in=1' in raw,'legacy suppression'
 assert s['state']['game_instance']==manifest['identity']['gameInstance'] and s['state']['persistence_enabled'] is False
 probes=re.findall(r'PWGv3_PHYSICAL_PROBE ok=(\d+) bytes=(\d+) file=([^\r\n]+)',raw)
 assert probes and all(ok=='1' and int(n)>0 and P(f).parent==q['save'] and not P(f).exists() for ok,n,f in probes)
 assert not list(q['save'].rglob('*.sav')) and not (q['root']/'Saved/PWGv3Persistence').exists()
 assert not (q['bridge']/'input-ready.json').exists()
 report=dict(version=1,pid=q['proc'].pid,nonce=q['nonce'],run_id=run,role=q['role'],commit=commit,build_id=dllhash,connection_id=s['player_id'],pawn_epoch=s['pawn_epoch'],ready_epoch=s['ready_epoch'],scope='D2_known_writers_observed',legacy_writers_active=False,writer_paths=[str(q['save'])])
 (out/(q['role']+'-writer.json')).write_text(json.dumps(dict(report=report,state=s,physical_probes=probes),indent=2))
 write_atomic(q['private']/'writer-observation.json',report)
 def poll():
  s=state(q)
  if not s or not c_ready(q,s):return None
  try:v=json.loads(shared(q['bridge']/'input-ready.json'))
  except (OSError,ValueError):return None
  assert identity(q,v) and v.get('kind')=='input_ready' and v.get('legacy_writers_active') is False and paths(q,v)
  assert all(s.get(x)==v.get(x) for x in ('pawn_id','pawn_epoch','player_id','ready_epoch'))
  assert s['player_id']==report['connection_id'] and s['pawn_epoch']==report['pawn_epoch'] and s['ready_epoch']==report['ready_epoch']
  assert {P(x) for x in v['writer_paths']}=={q['save']}
  rows=re.findall(r'D2_WRITER_OBSERVATION accepted=(\d+) legacy_active=(\d+) paths=(\d+) pawn_epoch=(\d+) ready_epoch=(\d+)',native(q))
  if not rows:return None
  assert rows[-1]==('1','0','1',str(s['pawn_epoch']),str(s['ready_epoch']))
  (out/(q['role']+'-ready.json')).write_text(json.dumps(dict(state=s,receipt=v,writer=rows[-1]),indent=2));return s
 return wait(poll,45,q['role']+' full writer')
def rows(q,marker):
 return [l[l.index(marker):] for l in native(q).splitlines() if marker in l and 'Command Line:' not in l]
def fields(l):return dict(re.findall(r'(\w+)=([^\s]+)',l))
def wait_row(q,marker,pred,seconds):
 return wait(lambda:next((l for l in reversed(rows(q,marker)) if pred(fields(l))),None),seconds,marker)

u=C.WinDLL('user32',use_last_error=True)
u.GetWindowThreadProcessId.argtypes=[W.HWND,C.POINTER(W.DWORD)]
u.GetWindowThreadProcessId.restype=W.DWORD
u.PostMessageW.argtypes=[W.HWND,W.UINT,W.WPARAM,W.LPARAM]
u.PostMessageW.restype=W.BOOL
u.IsWindowVisible.argtypes=[W.HWND];u.IsWindowVisible.restype=W.BOOL
u.GetWindowTextW.argtypes=[W.HWND,W.LPWSTR,C.c_int]
u.MapVirtualKeyW.argtypes=[W.UINT,W.UINT];u.MapVirtualKeyW.restype=W.UINT
u.GetForegroundWindow.restype=W.HWND
CB=C.WINFUNCTYPE(W.BOOL,W.HWND,W.LPARAM)
u.EnumWindows.argtypes=[CB,W.LPARAM];u.EnumWindows.restype=W.BOOL
def window(q):
 assert q['proc'].poll() is None
 found=[]
 @CB
 def cb(hwnd,lparam):
  pid=W.DWORD();u.GetWindowThreadProcessId(hwnd,C.byref(pid))
  if pid.value==q['proc'].pid and u.IsWindowVisible(hwnd):
   t=C.create_unicode_buffer(512);u.GetWindowTextW(hwnd,t,512)
   if t.value.startswith('AST_V1_18 (64-bit Development'):found.append(hwnd)
  return True
 assert u.EnumWindows(cb,0)
 assert len(found)==1,('window identity',q['role'],found)
 return found[0]
def sample(q):
 s=state(q)
 if not s:return None
 v=s['state'];d=v['dynamic2d']
 return dict(seq=s['seq'],epoch=s['pawn_epoch'],ready=s['ready_epoch'],role=q['role'],pos=v['position_cm'],vel=v['velocity_cm_s'],half=v['capsule_half_height_cm'],grounded=v['grounded'],active=d['active'],sequence=d['sequence'],roots=d['actual_roots'])
def stopped(q):
 a=sample(q)
 return a if a and a['grounded'] and abs(a['vel']['x'])<1 and abs(a['vel']['z'])<1 and abs(a['half']-86)<.1 else None
def check_fault():
 for q in roles:
  bad=rows(q,'GP020D32_RESOLVE_DENY ')+rows(q,'GP020_DENY ')+rows(q,'GP020C_ACTIVATION_REFUSED')
  if bad:
   verdict['fault']={'role':q['role'],'line':bad[-1]}
   raise RuntimeError(bad[-1])
def key(q,vk,seconds,stop=None):
 a=sample(q);assert a and c_ready(q,state(q))
 hwnd=window(q);pid=W.DWORD();u.GetWindowThreadProcessId(hwnd,C.byref(pid))
 assert pid.value==q['proc'].pid
 fg=u.GetForegroundWindow();scan=u.MapVirtualKeyW(vk,0)
 log('KEY',role=q['role'],pid=pid.value,hwnd=int(hwnd),key=vk,foreground=int(fg or 0),background=fg!=hwnd,before=a)
 observations=[a]
 assert u.PostMessageW(hwnd,0x100,vk,1|(scan<<16)),'key press'
 try:
  end=time.monotonic()+seconds
  while time.monotonic()<end:
   if q['proc'].poll() is not None:break
   b=sample(q)
   if b:observations.append(b)
   if stop and stop(state(q)):break
   time.sleep(.04)
 finally:
  if q['proc'].poll() is None:
   owner=W.DWORD();u.GetWindowThreadProcessId(hwnd,C.byref(owner))
   assert owner.value==q['proc'].pid
   assert u.PostMessageW(hwnd,0x101,vk,1|(scan<<16)|(1<<30)|(1<<31)),'key release'
 end=time.monotonic()+1.5
 while time.monotonic()<end:
  if q['proc'].poll() is not None:break
  b=sample(q)
  if b:observations.append(b)
  time.sleep(.10)
 result={'role':q['role'],'vk':vk,'hwnd':int(hwnd),'background':fg!=hwnd,'samples':observations,'exit':q['proc'].poll()}
 log('KEY_RESULT',role=q['role'],key=vk,half=sorted(set(x['half'] for x in observations)),xrange=[min(x['pos']['x'] for x in observations),max(x['pos']['x'] for x in observations)],exit=result['exit'])
 return result

status='NOT_RUN';reason=None;verdict={}
try:
 h=launch('host');cmd(h,'init',world_id=uuid.uuid4().hex)
 c=launch('client')
 wait(lambda:(s if any(x.get('player_id')==c['initial']['player_id'] for x in s['state'].get('peers',[])) else None) if (s:=state(h)) else None,45,'peer connected')
 cmd(h,'reset',seed=847,x=-85,z=126,scenario='GP010A_Control')
 hs=writer(h);cs=writer(c)
 local_roots=[x for x in cs['state']['dynamic2d']['actual_roots'] if x['role']==2]
 assert len(local_roots)==1 and isinstance(local_roots[0]['player_id'],int)
 client_id=local_roots[0]['player_id']
 log('REMOTE_NATIVE_ID',player=client_id)
 assert hs['player_id']!=cs['player_id'] and hs['ready_epoch']==cs['ready_epoch'] and hs['state']['fixture_ready'] and cs['state']['fixture_ready']
 assert "Game class is 'PWGv3SandboxGameMode'" in native(h)
 # Actual loaded world and observed possessed pawn, not Browse address.
 verdict['profile']={}
 for q,st in ((h,hs),(c,cs)):
  raw=native(q)
  load=[l for l in raw.splitlines() if 'LogLoad: LoadMap:' in l and '/AST_PWGv3/Maps/L_PWGv3_Sandbox' in l]
  world=[l for l in raw.splitlines() if 'LogWorld: Bringing World /AST_PWGv3/Maps/L_PWGv3_Sandbox.L_PWGv3_Sandbox up for play' in l]
  pawn=[l for l in raw.splitlines() if 'PWGv3_C_INPUT_READY pawn=/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C' in l]
  assert load and world and pawn and c_ready(q,st)
  assert ('?listen' in load[-1]) if q is h else ('?game=/Script/AST_PWGv3.PWGv3SandboxGameMode' in load[-1])
  verdict['profile'][q['role']]={'load':load[-1],'world':world[-1],'pawnClass':st['state']['pawn_class'],'netRole':st['state']['net_role'],'gameInstance':st['state']['game_instance']}
 raw=native(c)
 warm=re.search(r'PWGv3_COMBAT_PREWARM_END pre_network=1 tables=(\d+) paths=(\d+) loaded=(\d+) missing=(\d+) ms=([\d.]+)',raw)
 assert warm and tuple(map(int,warm.groups()[:4]))==(2,344,344,0)
 assert raw.index(warm.group(0))<raw.index('UEngine::Browse Started Browse:')<raw.index('CLIENT_RIG_PREP_BEGIN')
 verdict['warm']=warm.group(0)
 log('ACTUAL_PROFILE_VERIFIED',profile=verdict['profile'],warm=verdict['warm'])

 for q,st,x in [(h,hs,-85),(c,cs,115)]:
  v=st['state'];assert abs(v['position_cm']['x']-x)<=1 and abs(v['position_cm']['z']-126)<=1
  assert abs(v['capsule_radius_cm']-30)<.01 and abs(v['capsule_half_height_cm']-86)<.01
 def witness(q,pat,seconds=25):
  return wait(lambda:re.search(pat,native(q)),seconds,pat).groups()
 def faults():
  check_fault()
  for q in roles:
   bad=[l for l in native(q).splitlines() if ('Ensure condition failed:' in l or 'LocalFrame - ToFrame' in l or 'LocalFrame-ToFrame' in l or 'J3H_' in l and 'DENY' in l or 'GP020D32_DENY ' in l or 'GP031_SHOWCASE_PRESENTATION_FAILED' in l or 'GP031_SHOWCASE_ASSET_MISSING' in l or 'J1_DENY ' in l) and 'Command Line:' not in l]
   if bad:raise RuntimeError(q['role']+': '+bad[-1])
 hs=wait(lambda:(v if (v:=sample(h)) and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1 else None),15,'host stationary')
 cs=wait(lambda:(v if (v:=sample(c)) and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1 else None),15,'client stationary')
 verdict['F9']=key(h,0x78,.08)
 # Non-attached J3 is the mutable terrain profile. No H3 attached
 # acceptance is inferred from this run. Actual support is verified before F10.
 def field(tx):
  # One transaction deadline, not a fresh timeout for each witness.
  # Native progress logs are sparse (first fragment, 2048B boundaries, completion);
  # no assumption that consecutive logged offsets are contiguous.
  started=time.monotonic();limit=90 if side==128 else 240
  deadline=started+limit; serial=None; parts=None; progress={}; lastProgress=None; finalProgress=None; logIndex=0
  pat=re.compile(r'GP031_SCALED_PROGRESS serial=(\d+) tx=(\d+) part=(\d+) offset=(\d+) bytes=(\d+) total=(\d+)')
  def scan():
   nonlocal serial,parts,lastProgress,finalProgress,logIndex
   alive();faults()
   hl=native(h);cl=native(c)
   deny=re.search(r'^.*(?:GP031_SCALED_PROGRESS_DENIED|GP031_SCALED_TRANSFER_TIMEOUT|GP020_DENY d32_authority_resync_timeout).*$',cl,re.M)
   if deny:raise RuntimeError('client: '+deny.group(0))
   if serial is None:
    m=re.search(r'J3_SERVER_TRANSFER[^\r\n]*tx='+str(tx)+r' serial=(\d+) parts=(\d+)',hl)
    if m:serial=m[1];parts=int(m[2]);assert parts>0
   if serial is not None:
    lines=cl.splitlines()
    for l in lines[logIndex:]:
     m=pat.search(l)
     if not m or m[1]!=serial or int(m[2])!=tx:continue
     part,offset,n,total=map(int,m.groups()[2:])
     assert 0<=part<parts and n>0 and 0<=offset<offset+n<=total,'bad native progress marker'
     prev=progress.get(part)
     if prev is None or offset+n>prev[0]:
      assert prev is None or total==prev[1],'progress total changed'
      progress[part]=(offset+n,total);lastProgress=time.monotonic()
      log('FIELD_PROGRESS',tx=tx,serial=serial,part=part,offset=offset,bytes=n,total=total,elapsed=lastProgress-started)
     if finalProgress is None and len(progress)==parts and all(a==b for a,b in progress.values()):
      finalProgress=time.monotonic()
    logIndex=len(lines)
   # Before the previous 45s limit, retain original wait policy.
   # After it, extend only with fresh accepted progress or bounded install grace.
   now=time.monotonic()
   if now-started>45:
    if finalProgress is not None:
     if now-finalProgress>30:raise RuntimeError('bounded installation grace expired TX'+str(tx))
    elif lastProgress is None or now-lastProgress>10:
     raise RuntimeError('no recent authenticated fragment progress TX'+str(tx))
   return hl,cl
  def await_match(role,pattern):
   while time.monotonic()<deadline:
    hl,cl=scan();m=re.search(pattern,hl if role=='host' else cl)
    if m:return m
    time.sleep(.15)
   raise RuntimeError('transaction deadline TX'+str(tx)+' '+pattern)
  await_match('host',r'J3_SERVER_TRANSFER[^\r\n]*tx='+str(tx)+r' serial=(\d+) parts=(\d+)')
  assert serial is not None
  await_match('client',r'J3_CUTOVER_PRESENTED serial='+serial+r' tx='+str(tx)+r' ')
  await_match('host',r'J3_SERVER_CLIENT_INSTALLED player='+str(client_id)+r' tx='+str(tx)+r' serial='+serial+r'\b')
  hd=await_match('host',r'J3_SERVER_CONTENT tx='+str(tx)+r' digest=([0-9a-f]{64})')[1]
  cd=await_match('client',r'J3_CLIENT_CONTENT tx='+str(tx)+r' digest=([0-9a-f]{64})')[1]
  assert hd==cd
  aligned=await_match('client',r'J3_CUTOVER_NP_ALIGNED tx='+str(tx)+r' frame=(\d+)')[1]
  receipt=await_match('client',r'J3_NP_RECEIPT_TX tx='+str(tx)+r' frame=(\d+)')[1]
  await_match('host',r'J3_AUTHORITY_RECEIPT player='+str(client_id)+r'[^\r\n]*tx='+str(tx)+r'[^\r\n]*interactive=1')
  pack=await_match('host',r'GP031_SCALED_FIELD_PACK tx='+str(tx)+r' kind=(\d+) raw=(\d+) wire=(\d+) version=(\d+)')
  unpack=await_match('client',r'GP031_SCALED_FIELD_UNPACK tx='+str(tx)+r' snapshot=(\d+) raw=(\d+) wire=(\d+) version=(\d+)')
  assert pack.groups()[1:]==unpack.groups()[1:] and pack[4]=='2' and unpack[1]==('1' if tx==1 else '0'),('packing witness',pack.group(0),unpack.group(0))
  assert len(progress)==parts and all(a==b for a,b in progress.values())
  packing={'version':int(pack[4]),'raw':int(pack[2]),'wire':int(pack[3]),'host':pack.group(0),'client':unpack.group(0)}
  log('PACKING_VERIFIED',tx=tx,**packing)
  return {'tx':tx,'serial':serial,'digest':hd,'alignedFrame':aligned,'receiptFrame':receipt,'elapsed':time.monotonic()-started,'observedProgress':progress,'parts':parts,'packing':packing}
 def async_witness(q,tx):
  marker=wait_row(q,'J2_VIEWPORT_OBSERVED ',lambda x:x.get('result')=='1' and x.get('tx')==str(tx),20)
  f=fields(marker)
  matching=[l for l in rows(q,'GP031_VIEWPORT_ASYNC ') if fields(l).get('serial')==f['serial'] and fields(l).get('eligible')=='1']
  assert len(matching)==1,('missing actual async receipt',q['role'],tx,matching)
  a=fields(matching[0])
  assert int(f['captured'])==int(a['frame']) and int(f['captured'])>=int(f['requested'])>int(f['submitted'])
  assert (int(f['w']),int(f['h']))==(880,540)
  expected_version='2' if side==256 else '1'
  st=wait_row(q,'GP031_VIEWPORT_STYLE ',lambda x:x.get('tx')==str(tx) and x.get('result')=='1',10)
  assert fields(st)['version']==expected_version,st
  assert any(fields(l).get('showcase')=='1' and fields(l).get('side')==str(side) and fields(l).get('role')==q['role'] for l in rows(q,'GP031_SCENE_SELECTED ')),('default scene missing',q['role'])
  path=P(marker.split(' file=',1)[1]);expected=q['root']/'Saved/ChatGPT/J2Viewport'
  assert path.resolve().is_relative_to(expected.resolve()) and path.suffix=='.ppm'
  raw=path.read_bytes();header=('P6\n'+f['w']+' '+f['h']+'\n255\n').encode()
  assert raw.startswith(header) and len(raw)==len(header)+880*540*3
  dst=out/(q['role']+'-TX'+str(tx)+'.ppm');assert not dst.exists()
  shutil.copy2(path,dst);assert sha(dst)==sha(path)
  result={'receipt':f,'async':a,'sha256':sha(dst),'bytes':len(raw),'archive':str(dst)}
  log('ASYNC_VIEWPORT_VERIFIED',role=q['role'],tx=tx,**result)
  return result
 verdict['domain']=field(1)
 log('TERRAIN_INITIAL_ALIGNED',**verdict['domain'])
 faults()
 verdict['pace']=rows(h,'J3_INITIAL_PACE_SEND ')
 def png_info(path):
  try:b=path.read_bytes()
  except OSError:return None
  if len(b)<45 or b[:8]!=b'\x89PNG\r\n\x1a\n':return None
  pos=8;w=hh=0;end=False;data=[];types=[]
  while pos+12<=len(b):
   n=int.from_bytes(b[pos:pos+4],'big');typ=b[pos+4:pos+8];last=pos+12+n
   if last>len(b):return None
   chunk=b[pos+8:pos+8+n]
   if zlib.crc32(typ+chunk)&0xffffffff!=int.from_bytes(b[last-4:last],'big'):return None
   types.append(typ)
   if typ==b'IHDR':
    assert n==13 and chunk[8:]==bytes([8,2,0,0,0])
    w,hh=struct.unpack('>II',chunk[:8])
   if typ==b'IDAT':data.append(chunk)
   pos=last
   if typ==b'IEND':assert n==0;end=True;break
  if not (end and data and pos==len(b) and types==[b'IHDR',b'IDAT',b'IEND'] and (w,hh)==(880,540)):return None
  z=zlib.decompressobj();raw=z.decompress(b''.join(data),hh*(1+w*3)+1)
  assert z.eof and not z.unused_data and not z.unconsumed_tail and len(raw)==hh*(1+w*3)
  stride=1+w*3;assert all(raw[y*stride]==0 for y in range(hh))
  rgb=b''.join(raw[y*stride+1:(y+1)*stride] for y in range(hh))
  return {'width':w,'height':hh,'bytes':len(b),'sha256':hashlib.sha256(b).hexdigest(),'decodedRGBSHA256':hashlib.sha256(rgb).hexdigest(),'nonblackPixels':sum(any(rgb[i:i+3]) for i in range(0,len(rgb),3))}
 def capture(q,tx):
  started=time.monotonic()
  dec=wait_row(q,'GP031_SHOWCASE_DECOR ',lambda x:x.get('tx')==str(tx) and x.get('collision')=='0',45)
  assert all(int(fields(dec)[k])>0 for k in ('grass','root','stone','fungi','fire'))
  assert rows(q,'GP031_SHOWCASE_REUSE ')
  complete=wait_row(q,'GP031_SHOWCASE_CAPTURE_COMPLETE ',lambda x:x.get('tx')==str(tx) and x.get('result')=='1',45)
  f=fields(complete);assert f['role']==q['role'] and f['epoch']==fields(dec)['epoch'] and (f['w'],f['h'])==('880','540')
  requests=[l for l in rows(q,'GP031_SHOWCASE_CAPTURE_REQUEST ') if fields(l).get('tx')==str(tx) and l.split(' file=',1)[1]==complete.split(' file=',1)[1]]
  assert requests and fields(requests[-1])['async']=='1'
  cap=requests[-1];assert int(f['frame'])>=int(fields(cap)['frame']) and int(f['frame'])>0 and int(f['format'])>0
  path=P(complete.split(' file=',1)[1]);expected=q['root']/'Saved/ChatGPT/GP031Showcase'
  assert path.resolve().is_relative_to(expected.resolve()) and path.suffix=='.png',str(path)
  v=wait(lambda:png_info(path),20,'actual PNG '+q['role'])
  dst=out/(q['role']+'-TX'+str(tx)+'.png');assert not dst.exists()
  shutil.copy2(path,dst);assert sha(dst)==v['sha256']
  st=state(q)['state'];timing={'frame_ms':st.get('dynamic_frame_ms'),'step_us':st['dynamic2d'].get('step_us'),'backlog_ms':st['dynamic2d'].get('backlog_ms'),'capture_wait_s':time.monotonic()-started}
  result=dict(decor=fields(dec),reuse=rows(q,'GP031_SHOWCASE_REUSE ')[-1],capture=cap,complete=complete,original=str(path),copy=str(dst),timing=timing,**v)
  log('SHOWCASE_CAPTURE',role=q['role'],tx=tx,**result)
  return result

 # GP030: actual viewport acceptance for the coherent initial terrain on both roles.
 # Skip accepted GP030 screenshot test; targeted witness only.
 faults()
 # Neutral live transport proof only, not a traversal action test.
 verdict['agreement']=wait_row(h,'GP040_NP_AGREED ',lambda x:x.get('protocol')=='9',10)
 verdict['np9']=wait_row(c,'J3_NP_DESERIALIZED ',lambda x:int(x.get('frame','0'))>int(verdict['domain']['alignedFrame']),15)
 verdict['confirmed']=rows(c,'J3_EXACT_CONFIRMED ')
 faults()
 verdict['catch']={}
 for q in (h,c):
  expected_role='authority' if q is h else 'client'
  wait(lambda:len(rows(q,'GP040_CATCH_CATALOGUE '))>=2,20,q['role']+' catalogue')
  catalogue=[fields(l) for l in rows(q,'GP040_CATCH_CATALOGUE ')]
  definitions=[fields(l) for l in rows(q,'GP040_CATCH_DEFINITION ')]
  verdict['catch'][q['role']]={'catalogue':catalogue,'definitions':definitions}
  assert len(catalogue)==2 and len({x['player'] for x in catalogue})==2
  log('GROUND_CATALOGUE',role=q['role'],catalogue=catalogue,refusals=rows(q,'GP040_GROUND_CATALOGUE_REFUSE '))
  assert all(x['role']==expected_role and x['status']=='0' and x['count']=='20' for x in catalogue),catalogue
  assert len(definitions)==40 and all(x['role']==expected_role for x in definitions),definitions
  assert all({x['id'] for x in definitions if x['player']==m['player']}=={'2','3','4','5','6','7','8','9','188','189','190','191','50','51','52','53','156','157','158','159'} for m in catalogue)
 def canonical(q):
  return sorted(tuple(x[k] for k in ('player','id','revision','asset','assetrev','side','offset_x','offset_z')) for x in verdict['catch'][q]['definitions'])
 assert canonical('host')==canonical('client'),'independent actual catalogue mismatch'
 # Real reachable column in the canonical initial field, no teleport.
 assert any('column_left=210 right=330 top=240 ap=1 bottom=180 free=1' in x for x in rows(h,'GP040_CATCH_FIXTURE '))
 # One actual client jump near the authored column; no teleport.
 q=c;hwnd=window(q)
 def post(vk,down):
  scan=u.MapVirtualKeyW(vk,0)
  assert u.PostMessageW(hwnd,0x100 if down else 0x101,vk,1|(scan<<16)|(0 if down else (1<<30)|(1<<31)))
 wait(lambda:stopped(h) and stopped(c),12,'both grounded before AP CheckParkour')
 samples=[];post(ord('D'),True)
 try:
  end=time.monotonic()+1.5
  while time.monotonic()<end:
   v=sample(c)
   if v:
    samples.append(v)
    if v['pos']['x']>=130 and v['vel']['x']>=100:break
   time.sleep(.025)
  before=sample(c);assert before and before['grounded'],'not grounded at original input'
  verdict['before']=before
  post(32,True);time.sleep(.12);post(32,False)
  end=time.monotonic()+2.
  while time.monotonic()<end:
   v=sample(c)
   if v:samples.append(v)
   if rows(h,'GP040_GROUND_INGRESS ') or rows(h,'GP040_CATCH_INGRESS '):break
   time.sleep(.025)
 finally:post(ord('D'),False);post(32,False)
 verdict['samples']=samples
 verdict['groundBpc']=rows(c,'GP040_AST_BPC_ENTRY ')
 verdict['groundProducer']=rows(c,'GP040_AST_MOVER_GROUND ')
 verdict['groundRequest']=rows(h,'GP040_GROUND_REQUEST ')
 verdict['groundMeasure']=rows(h,'GP040_GROUND_MEASURE ')
 verdict['groundSelection']=rows(h,'GP040_GROUND_SELECT ')
 verdict['groundIngress']=rows(h,'GP040_GROUND_INGRESS ')
 verdict['airIngress']=rows(h,'GP040_CATCH_INGRESS ')
 offer=next((fields(x) for x in verdict['groundIngress'] if fields(x).get('player')==str(client_id)),None)
 if offer:
  assert offer['type'] in ('3','4'),'original Free ground setup not selected'
  assert verdict['groundProducer'] and any(fields(x).get('player')==str(client_id) for x in verdict['groundRequest'])
  assert any(fields(x).get('status')=='0' and fields(x).get('type')==offer['type'] and fields(x).get('style')=='1' for x in verdict['groundSelection'])
  expectedLead=30
 else:
  offer=next((fields(x) for x in verdict['airIngress'] if fields(x).get('player')==str(client_id)),None)
  assert offer and offer['style']=='1','no original Free air catch'
  offer['type']='95'
  verdict['airProducer']=wait(lambda:rows(c,'GP040_AST_MOVER_INPUT ') or None,5,'original air input producer')
  verdict['airBpc']=rows(c,'GP040_AST_BPC_INPUT ')
  verdict['airAuthority']=rows(h,'GP040_AST_AUTH_INPUT ')
  assert verdict['airBpc'] and any(fields(x).get('player')==str(client_id) and fields(x).get('local')=='0' for x in verdict['airAuthority'])
  expectedLead=12
 log('ACTUAL_FREE_CATCH',offer=offer)
 verdict['motorStart']=wait_row(h,'GP040_CATCH_MOTOR ',lambda x:x.get('phase')=='0' and x.get('player')==str(client_id),8)
 verdict['motorAttached']=wait_row(h,'GP040_CATCH_MOTOR ',lambda x:x.get('phase')=='1' and x.get('player')==str(client_id),8)
 def pair():
  a,b=sample(h),sample(c)
  if not a or not b:return None
  own=next((x for x in a['roots'] if x['player_id']==client_id),None)
  remote=next((x for x in b['roots'] if x['player_id']==client_id),None)
  return (a,b,own,remote) if own and remote else None
 definition=next(x for x in verdict['catch']['host']['definitions'] if x['player']==str(client_id) and x['asset']==offer['type'] and x['side']=='-1')
 tx,tz=210+float(definition['offset_x']),240+float(definition['offset_z'])
 def settled(v):
  if not v:return False
  a,b,own,remote=v
  return all(abs(x['vx'])<1 and abs(x['vz'])<1 and abs(x['x']-tx)<12 and abs(x['z']-tz)<12 for x in (own,remote)) and abs(own['x']-remote['x'])<12 and abs(own['z']-remote['z'])<12
 converged=wait(lambda:v if (v:=pair()) and settled(v) else None,5,'physical convergence')
 verdict['converged']=converged
 verdict['holdSamples']=[]
 end=time.monotonic()+1.
 while time.monotonic()<end:
  v=pair()
  if v:
   verdict['holdSamples'].append(v[:2])
   assert settled(v),'ground motor hold drift'
  time.sleep(.1)
 assert len(verdict['holdSamples'])>=3
 verdict['apStart']=wait(lambda:rows(c,'GP040_AST_AP_START ') or None,3,'actual AP exact start receipt')
 verdict['apSteps']=rows(c,'GP040_AST_AP_STEP ')
 verdict['dependencyAP']=rows(c,'GP040_AST_DEPENDENCY_AP ')
 log('AP_ACTION',starts=verdict['apStart'],dependency=verdict['dependencyAP'])
 assert int(offer['start'])-int(offer['tick'])==expectedLead,'wrong bounded initial lead'
 assert any(fields(x).get('sequence')==offer['sequence'] and int(fields(x)['confirmed'])<int(offer['start']) for x in verdict['dependencyAP']),'dependency not admitted before start'
 assert any(fields(x).get('frame')==offer['start'] and fields(x).get('sequence')==offer['sequence'] for x in verdict['apStart']),'no predicted exact action start'
 verdict['fieldPerf']={q['role']:rows(q,'GP040_MOTOR_FIELD_PERF ') for q in (h,c)}
 verdict['queryBridge']={q['role']:rows(q,'GP040_AST_QUERY_ACTIVATE ') for q in (h,c)}
 for role in ('host','client'):
  assert len(verdict['fieldPerf'][role])>=3,'missing real motor field samples'
  assert verdict['queryBridge'][role],'missing actual IK query activation'
  for line in verdict['queryBridge'][role]:
   f=fields(line)
   assert int(f['enabled'])==1 and int(f['wrong_channel'])==0 and 1<=int(f['registered'])<=2,'query bridge collision/ownership violation'
 verdict['visualRows']={q['role']:rows(q,'GP040_CATCH_VISUAL ') for q in (h,c)}
 verdict['hangCaptures']={}
 for role in (h,c):
  parsed=[fields(x) for x in verdict['visualRows'][role['role']]]
  assert parsed and any(x.get('phase')=='1' for x in parsed),'no actual attached montage'
  found=[]
  for line in rows(role,'GP040_CATCH_CAPTURE '):
   v=fields(line)
   if v.get('result')!='1':continue
   f=P(v['file']).resolve()
   assert f.is_relative_to(role['root'].resolve()),f
   data=f.read_bytes();assert data[:8]==b'\x89PNG\r\n\x1a\n' and len(data)>1000
   target=out/(role['role']+'-hang.png')
   if not target.exists():shutil.copy2(f,target);assert sha(target)==sha(f)
   found.append(dict(receipt=v,sha256=sha(f),archive=str(target)))
  verdict['hangCaptures'][role['role']]=found
 assert all(verdict['hangCaptures'].values()),'no bilateral capture'
 # Real second CheckParkour key edge on already stabilized grip.
 post(32,True)
 try:time.sleep(.12)
 finally:post(32,False)
 verdict['hangBpc']=wait(lambda:rows(c,'GP040_AST_BPC_HANG ') or None,5,'actual attached BPC invocation')
 verdict['hangRequest']=wait(lambda:rows(h,'GP040_HANG_REQUEST ') or None,5,'actual AP attached input authority')
 verdict['hangSelection']=rows(h,'GP040_HANG_SELECT ')
 verdict['hangOffer']=wait(lambda:rows(h,'GP040_HANG_INGRESS ') or None,5,'authored attached selection')
 up=fields(verdict['hangOffer'][-1])
 assert up['previous']==offer['sequence'] and int(up['sequence'])>int(offer['sequence']) and up['type']=='26'
 verdict['hangStart']=wait_row(h,'GP040_HANG_START ',lambda x:x.get('sequence')==up['sequence'],8)
 assert fields(verdict['hangStart'])['tick']==up['start'] if isinstance(verdict['hangStart'],str) else verdict['hangStart']['tick']==up['start']
 log('HANG_START',offer=up,actual=verdict['hangStart'])
 verdict['hangMotor']=[]
 deadline=time.monotonic()+12
 while time.monotonic()<deadline:
  alive();faults()
  v=pair()
  if v:verdict['hangMotor'].append(v[:2])
  failed=rows(h,'GP040_CATCH_ABORT ')
  if any(fields(x).get('sequence')==up['sequence'] for x in failed):raise RuntimeError('climb abort: '+failed[-1])
  complete=rows(h,'GP040_HANG_COMPLETE ')
  if any(fields(x).get('sequence')==up['sequence'] for x in complete):break
  time.sleep(.1)
 verdict['hangComplete']=rows(h,'GP040_HANG_COMPLETE ')
 assert any(fields(x).get('sequence')==up['sequence'] for x in verdict['hangComplete']),'no actual physical finish'
 verdict['upAPStart']=rows(c,'GP040_AST_AP_START ')
 assert any(fields(x).get('frame')==up['start'] and fields(x).get('sequence')==up['sequence'] for x in verdict['upAPStart']),'no exact AP successor'
 verdict['upVisual']={q['role']:[x for x in rows(q,'GP040_CATCH_VISUAL ') if fields(x).get('sequence')==up['sequence']] for q in (h,c)}
 assert all(verdict['upVisual'].values()),'no bilateral actual successor montage'
 def landed(v):
  if not v:return False
  a,b,own,remote=v
  return b['grounded'] and all(240<=x['x']<=300 and abs(x['z']-326)<3 and abs(x['vx'])<2 and abs(x['vz'])<2 for x in (own,remote)) and abs(own['x']-remote['x'])<3 and abs(own['z']-remote['z'])<3
 verdict['motorFinal']=wait(lambda:v if (v:=pair()) and landed(v) else None,6,'both roles actually grounded on top')
 verdict['upCaptures']={}
 for role in (h,c):
  found=[]
  for line in rows(role,'GP040_CATCH_CAPTURE '):
   v=fields(line)
   if v.get('result')!='1' or v.get('sequence')!=up['sequence']:continue
   f=P(v['file']).resolve()
   assert f.is_relative_to(role['root'].resolve()) and f.read_bytes()[:8]==b'\x89PNG\r\n\x1a\n'
   target=out/(role['role']+'-climb.png')
   if not target.exists():shutil.copy2(f,target)
   assert sha(target)==sha(f)
   found.append(dict(receipt=v,sha256=sha(f),archive=str(target)))
  verdict['upCaptures'][role['role']]=found
 assert all(verdict['upCaptures'].values()),'no bilateral actual climbing viewport capture'

 log('HANG_COMPLETE',result=verdict['hangComplete'],landed=verdict['motorFinal'])

 faults()
 # CP109 starts here: the earlier Catch/HangUp is solely a real
 # physical route to the grounded initial pose, not repeated acceptance.
 log('LOWER_DROP_SETUP',grounded=verdict['motorFinal'])
 def neutral():
  v=sample(c)
  return v if v and v['grounded'] and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1 and abs(v['pos']['z']-326)<3 else None
 def stable_after(seq):
  stable=[];last=seq
  end=time.monotonic()+6.
  while time.monotonic()<end:
   assert all(q['proc'].poll() is None for q in roles)
   p=pair()
   if p and p[1]['seq']>last:
    a,v,own,remote=p;last=v['seq']
    ok=v['grounded'] and abs(v['pos']['z']-326)<3 and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1
    ok=ok and abs(own['x']-v['pos']['x'])<2 and abs(own['vx'])<1 and abs(own['z']-v['pos']['z'])<2
    if ok:stable.append(v)
    else:stable=[]
    if len(stable)>=3:
     guard();faults();return stable[-1]
   time.sleep(.025)
  raise RuntimeError('no three fresh bilateral stationary samples')
 def pulse(vk,duration):
  # All expensive checks before/after key hold, never during it.
  # No repeated file/hash/log operations while key is held.
  alive();faults()
  initial=sample(c);assert initial and neutral()
  owner=W.DWORD();u.GetWindowThreadProcessId(hwnd,C.byref(owner));assert owner.value==c['proc'].pid
  assert .04<=duration<=.15 and 225<initial['pos']['x']<315
  t=time.monotonic();post(vk,True)
  try:time.sleep(duration)
  finally:post(vk,False)
  elapsed=time.monotonic()-t
  v=stable_after(initial['seq'])
  log('LOWER_DROP_POSITION',key=vk,requested=duration,actual_hold=elapsed,dx=v['pos']['x']-initial['pos']['x'],state=v)
  assert elapsed<=.22,'key release timing exceeded'
  assert 225<v['pos']['x']<315,'outside safe platform interior'
  return v
 v=stable_after(sample(c)['seq'])
 for _ in range(10):
  if v['pos']['x']>=293:break
  v=pulse(ord('D'),.12 if v['pos']['x']<278 else .07)
 assert 286<=v['pos']['x']<315,('rightward positioning',v)
 for _ in range(6):
  v=pulse(ord('A'),.08 if v['pos']['x']<304 else .12)
  if 276<=v['pos']['x']<=297:break
 assert 276<=v['pos']['x']<=297,('authored source range',v)
 verdict['dropBefore']=v
 log('LOWER_DROP_REAL_INPUT',before=v)
 prior=len(rows(c,'GP040_AST_BPC_DROP '))
 post(ord('X'),True)
 try:time.sleep(.12)
 finally:post(ord('X'),False)
 verdict['dropBpc']=wait(lambda:rows(c,'GP040_AST_BPC_DROP ')[prior:] or None,5,'original X BPC invocation')
 verdict['dropProducer']=wait(lambda:rows(c,'GP040_AST_MOVER_DROP ') or None,5,'original DropCheck input cmd')
 verdict['dropRequest']=wait(lambda:rows(h,'GP040_LOWER_DROP_REQUEST ') or None,5,'actual authority ground DropCheck')
 verdict['dropQuery']=rows(h,'GP040_LOWER_DROP_QUERY ')
 verdict['dropSelection']=wait(lambda:rows(h,'GP040_LOWER_DROP_SELECT ') or None,5,'actual PoseHistory selection')
 verdict['dropOffer']=wait(lambda:rows(h,'GP040_LOWER_DROP_INGRESS ') or None,5,'full witness and offer')
 drop=fields(verdict['dropOffer'][-1])
 assert drop['type']=='79' and int(drop['start'])-int(drop['tick'])==30
 seq=drop['sequence']
 verdict['dropDependency']=wait(lambda:[l for l in rows(c,'GP040_AST_DEPENDENCY_AP ') if fields(l).get('sequence')==seq] or None,8,'AP trusted dependency')
 assert any(int(fields(x)['confirmed'])<int(drop['start']) for x in verdict['dropDependency'])
 verdict['dropStart']=wait_row(h,'GP040_CATCH_MOTOR ',lambda x:x.get('player')==str(client_id) and x.get('sequence')==seq and x.get('phase')=='0',8)
 assert fields(verdict['dropStart'])['tick']==drop['start']
 verdict['dropAPStart']=wait_row(c,'GP040_AST_AP_START ',lambda x:x.get('sequence')==seq and x.get('frame')==drop['start'],8)
 verdict['dropAttached']=wait_row(h,'GP040_CATCH_MOTOR ',lambda x:x.get('player')==str(client_id) and x.get('sequence')==seq and x.get('phase')=='1',8)
 definition=next(x for x in verdict['catch']['host']['definitions'] if x['player']==str(client_id) and x['asset']=='79' and x['side']=='-1')
 tx,tz=210+float(definition['offset_x']),240+float(definition['offset_z'])
 verdict['dropConverged']=wait(lambda:v if (v:=pair()) and settled(v) else None,6,'both roles physical Lower Drop grip convergence')
 verdict['dropHold']=[]
 end=time.monotonic()+1.
 while time.monotonic()<end:
  v=pair()
  if v:
   assert settled(v),'Lower Drop hold drift'
   verdict['dropHold'].append(v[:2])
  time.sleep(.1)
 assert len(verdict['dropHold'])>=3
 verdict['dropVisual']={q['role']:[x for x in rows(q,'GP040_CATCH_VISUAL ') if fields(x).get('sequence')==seq] for q in (h,c)}
 assert all(verdict['dropVisual'].values()),'no bilateral actual Lower Drop montage'
 verdict['dropCaptures']={}
 for role in (h,c):
  found=[]
  for line in rows(role,'GP040_CATCH_CAPTURE '):
   f=fields(line)
   if f.get('result')!='1' or f.get('sequence')!=seq:continue
   path=P(f['file']).resolve()
   assert path.is_relative_to(role['root'].resolve()) and path.read_bytes()[:8]==b'\x89PNG\r\n\x1a\n'
   dst=out/(role['role']+'-lower-drop.png')
   if not dst.exists():shutil.copy2(path,dst)
   assert sha(dst)==sha(path)
   found.append(dict(receipt=f,sha256=sha(path),archive=str(dst)))
  verdict['dropCaptures'][role['role']]=found
 assert all(verdict['dropCaptures'].values()),'no bilateral Lower Drop viewport'
 faults()
 log('LOWER_DROP_COMPLETE',offer=drop,converged=verdict['dropConverged'])
 status='CP112_LOWER_DROP_MP_PASS_SCOPED'

except Exception as e:
 reason=str(e);status='FAIL_RUNTIME' if verdict.get('domain') or verdict.get('F9') else 'NOT_RUN';log('STOP',reason=reason);print(traceback.format_exc(),flush=True)
finally:
 for q in reversed(roles):
  if q['proc'].poll() is None:
   try:
    hwnd=window(q);assert u.PostMessageW(hwnd,0x10,0,0),'close failed'
   except Exception as e:log('CLOSE_ERROR',role=q['role'],reason=str(e))
 deadline=time.monotonic()+60
 while any(q['proc'].poll() is None for q in roles) and time.monotonic()<deadline:time.sleep(.5)
 result=dict(status=status,reason=reason,run=run,commit=commit,build=build,verdict=verdict,roles={})
 for q in roles:
  raw=native(q);dest=out/(q['role']+'-UE.log')
  if q['log'].exists():dest.write_bytes(shared(q['log']))
  faults=[l for l in raw.splitlines() if 'Ensure condition failed:' in l or 'GP020D32_DENY ' in l or 'GP020D32_RESOLVE_DENY ' in l or 'GP020_DENY ' in l or 'GP020C_ACTIVATION_REFUSED' in l or 'GP020_RIG_MP78_POSE_REFUSED' in l or 'GP020_RIG_SP70_POSE_REFUSED' in l or 'GP031_SHOWCASE_PRESENTATION_FAILED' in l or 'GP031_SHOWCASE_ASSET_MISSING' in l]
  result['roles'][q['role']]=dict(pid=q['proc'].pid,exit=q['proc'].poll(),logSHA256=sha(dest) if dest.exists() else None,faults=faults,remainingReady=[x.name for x in (q['bridge']/'input-ready.json',q['bridge']/'c-input-ready.json') if x.exists()],saves=[str(x) for x in q['save'].rglob('*.sav')],persistence=(q['root']/'Saved/PWGv3Persistence').exists())
 result['slotReleased']=bool(roles) and all(q['proc'].poll() is not None for q in roles) and census()==0
 result['visual']='actual bilateral montage receipts plus verified window capture when available; inspect pixels separately; no IK or AnimBP state acceptance'
 result['scaledSide']=side
 result['np6Evidence']='raw native traces and exact admitted source/receipt; independent analysis required'
 result['protectedSavesUnchanged']={x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}==candidate['protectedSaveFingerprint']
 result['inputsUnchanged']=all(sha(p/k)==v for k,v in candidate['candidateInputs'].items()) and sha(DLL)==build['dllSHA256'] and sha(GAME)==build['gameSHA256']
 (out/'runtime-result.json').write_text(json.dumps(result,indent=2))
 print('RUNTIME_RESULT',str(out/'runtime-result.json'),status,reason,result['slotReleased'],flush=True)
 if not result['slotReleased']:print('SLOT NOT RELEASED: nie uruchamiaj kolejnego testu.',flush=True)
 if not (status=='CP112_LOWER_DROP_MP_PASS_SCOPED' and result['slotReleased'] and result['protectedSavesUnchanged'] and result['inputsUnchanged'] and all(v['exit']==0 and not v['faults'] for v in result['roles'].values())):sys.exit(2)
