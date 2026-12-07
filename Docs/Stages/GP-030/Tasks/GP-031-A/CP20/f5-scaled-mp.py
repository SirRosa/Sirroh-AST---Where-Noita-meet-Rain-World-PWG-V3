"""CP17 ordinary scaled matched MP on exact qualified candidate. No build. Binary-only transaction owned by wrapper."""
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
 cmd="$p=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\\.exe$|^link\\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance')}); Write-Output $p.Count"
 return int(subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',cmd],text=True,timeout=25).strip())
assert len(sys.argv)==2 and sys.argv[1] in ('128','256')
side=int(sys.argv[1]);assert side in (128,256)
package=P('D:/PWGT/A17R01')
assert sha(package/'candidate-manifest.json')=='5b0acf7281266526d8df5b3e3952e6079059d454be98c6f95e38c5276fe24f62'
qualified=readjson(package/'candidate-manifest.json')
assert qualified['buildExit']==0 and qualified['sourceIdentity']=='369d84359bb105de2ef81f3d27dce56dfd6df2fc' and qualified['box2d']=='3.2.0'
build=dict(exit=0,commit=qualified['sourceIdentity'],dlls={n:v['sha256'] for n,v in qualified['outputs'].items()},sourceIdentityKind='qualified CP17 binary-only; baseline source unchanged',integratedBuildLog=str(package/'build.stdout.log'),candidateManifestSHA256=sha(package/'candidate-manifest.json'),scaledSide=side)
pins=readjson(P('D:/PWGT/R5CP64/CP80/candidate-inputs.json'))
candidate=readjson(r/'INT25-PWG-deployment.json')
currentPins=readjson(P('D:/PWG-TestResults/GP-030/GP030-POSTASTRA-MP-01/physical-inputs.json'))
currentPins.update(build['dlls'])
source_manifest=readjson(package/'manifest.json')
desc='Plugins/AST_PWGv3/AST_PWGv3.uplugin'
currentPins.update({desc:qualified['inputs'][desc]})
currentPins.update(source_manifest['assets'])
assert candidate['protectedSaveFingerprint']=={'Saved/SaveGames/PWGv2_asd.sav':'e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68','Saved/SaveGames/SirrohCharacter.sav':'7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513'}
candidate['candidateInputs']=currentPins
assert len(currentPins)>124
build['dllSHA256']=build['dlls']['Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll']
build['gameSHA256']=build['dlls']['Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll']
assert build['dllSHA256']!='3b15c2239c152615abc940a632c8e7deb24bb3529764293eaba7e77b614d8b9a'
assert sha(manifest_path)=='7bb2eb7a10b90c7d7cbc11b6bfda8486a13f9e4fc0b6f0e01c083eb0cf050cfa'
manifest=readjson(manifest_path)
DLL=p/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll';GAME=p/'Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll'
def guard():
 assert shutil.disk_usage(p).free>=20*1024**3,'disk reserve'
 assert sha(DLL)==build['dllSHA256'] and sha(GAME)==build['gameSHA256'],'DLL mismatch'
 assert {x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}==candidate['protectedSaveFingerprint'],'protected saves changed'
for x in (p,base,r):safe(x)
assert all(sha(p/k)==v for k,v in currentPins.items())
assert readjson(p/'Binaries/Win64/UnrealEditor.modules')['BuildId']==readjson(p/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor.modules')['BuildId']=='55116800'
assert 'Result: Succeeded' in P(build['integratedBuildLog']).read_text(encoding='utf-8-sig',errors='replace')
assert all(sha(p/k)==v for k,v in pins['asset'].items())
guard();assert census()==0,'UE/BUILD slot not free'
run='20261207-A-CP17-F5-V-'+str(side)+'-R01';out=package/('F5MP'+str(side));out.mkdir(exist_ok=False)
f5root=package/('VJournal'+str(side))/'F5-Isolated'
journal=f5root/'TerrainJournal';safe(journal);assert not f5root.exists();journal.mkdir(parents=True)
assert not list(journal.iterdir())
(out/'journal-before.json').write_text(json.dumps({'root':str(journal),'files':[]}))
(out/'physical-inputs.json').write_text(json.dumps(currentPins,indent=2))
(out/'budget.json').write_text(json.dumps(dict(freeBefore=shutil.disk_usage(p).free,peak=3*1024**3,reserve=20*1024**3,owner='GP-031-A',scope='one matched ordinary scaled MP, qualified binary-only'),indent=2))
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
 args+=['-PWGv3J1Terrain','-PWGv3J1WorldId=17','-PWGv3J1FloorBottom=2','-PWGv3J1FloorThickness=1','-PWGv3J1RemovalHalfCells=12','-PWGv3J3TerrainMP','-PWGv3J3PhaseTrace','-PWGv3Fix001Diagnostic','-PWGv3GP031ScaledSide='+str(side),'-trace=net,NetworkPrediction','-NetTrace=1','-tracefile='+str(out/(role+'.utrace'))]
 assert not any(a.startswith(('-PWGv3J3AttachedPilot','-PWGv3GP031SupportAudit','-PWGv3GP031Metrics','-PWGv3GP031F5Root=','-PWGv3INTTerrainCatchPilot','-PWGv3GP031Style','-PWGv3GP031Showcase','-PWGv3GP031DiagnosticScene')) for a in args)
 args+=['-PWGv3GP031F5Root='+f5root.as_posix(),'-PWGv3GP031Metrics','-PWGv3GP031SupportAudit']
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
   bad=[l for l in native(q).splitlines() if ('Ensure condition failed:' in l or 'LocalFrame - ToFrame' in l or 'LocalFrame-ToFrame' in l or 'J3H_' in l and 'DENY' in l or 'GP020D32_DENY ' in l or 'GP031_SHOWCASE_PRESENTATION_FAILED' in l or 'GP031_SHOWCASE_ASSET_MISSING' in l or 'GP031_F5_OPEN_DENIED' in l or 'GP031_F5_START_DENIED' in l or 'J1_DENY ' in l) and 'Command Line:' not in l]
   if bad:raise RuntimeError(q['role']+': '+bad[-1])
 hs=wait(lambda:(v if (v:=sample(h)) and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1 else None),15,'host stationary')
 cs=wait(lambda:(v if (v:=sample(c)) and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1 else None),15,'client stationary')
 verdict['F9']=key(h,0x78,.08)
 f5open=wait_row(h,'GP031_F5_OPEN ',lambda x:x.get('role')=='host' and x.get('fresh')=='1' and x.get('async')=='1',20)
 res=wait_row(h,'GP031_F5_START_RESERVED ',lambda x:int(x.get('native_first','0'))>0,20)
 rel=wait_row(h,'GP031_F5_START_RELEASE ',lambda x:x.get('logical')=='1',20)
 rr=fields(res);rl=fields(rel)
 assert int(rr['native_first'])-int(rr['native_now'])==90 and rr['native_first']==rl['native'] and rr['epoch']==rl['epoch']
 hraw=native(h);commons=[l for l in hraw.splitlines() if 'GP020D32_COMMON ' in l]
 assert commons and fields(commons[0])['frame']=='1' and fields(commons[0])['native_frame']==rl['native']
 assert hraw.index(res)<hraw.index(commons[0])<hraw.index(rel)
 assert not any(int(fields(l)['native_frame'])<int(rl['native']) for l in commons)
 denial=wait_row(c,'GP031_F5_CLIENT_DENIED ',lambda x:x.get('writer')=='0' and x.get('role')=='client',20)
 assert not rows(c,'GP031_F5_OPEN ') and not rows(c,'GP031_F5_ACK ')
 verdict['f5Start']={'open':f5open,'reserve':res,'release':rel,'firstCommon':commons[0],'clientDenied':denial}
 log('F5_START_VERIFIED',**verdict['f5Start'])
 def verify_wal(tx,field_result):
  ack=wait_row(h,'GP031_F5_ACK ',lambda x:x.get('tx')==str(tx),30)
  io=wait_row(h,'GP031_F5_IO ',lambda x:x.get('tx')==str(tx),10)
  a=fields(ack);i=fields(io);raw=native(h)
  install=next(l for l in rows(h,'J3_SERVER_CLIENT_INSTALLED ') if fields(l).get('player')==str(client_id) and fields(l).get('tx')==str(tx) and fields(l).get('serial')==field_result['serial'])
  auth=next(l for l in rows(h,'J3_AUTHORITY_RECEIPT ') if fields(l).get('player')==str(client_id) and fields(l).get('tx')==str(tx) and fields(l).get('interactive')=='1')
  assert raw.index(install)<raw.index(ack),('ACK before authenticated install',ack,install)
  assert rows(c,'J3_CUTOVER_NP_ALIGNED ') and rows(c,'J3_CUTOVER_PRESENTED ')
  # Independently inspect exact sealed bytes. Record includes base/root and activation;
  # commit and manifest repeat record SHA, root and cumulative ledger.
  records={}
  witness=out/('F5-witness-TX'+str(tx));witness.mkdir(exist_ok=False)
  for suffix in ('record','commit','manifest'):
   f=journal/(str(tx)+'.'+suffix);safe(f);assert f.is_file()
   b=shared(f);assert len(b)>32 and hashlib.sha256(b[:-32]).digest()==b[-32:],('seal',str(f))
   records[suffix]=b
   dst=witness/f.name;dst.write_bytes(b);assert sha(dst)==hashlib.sha256(b).hexdigest()
  b=records['record'];magic,ver,wire=struct.unpack_from('<IHH',b)
  epoch,domain,prior,actual,tick=struct.unpack_from('<QQQQQ',b,40)
  base_hash=b[80:112].hex();root_hash=b[112:144].hex();payload_n=struct.unpack_from('<I',b,144)[0]
  assert magic==0x35465750 and ver==1 and actual==tx and prior==tx-1 and tick>0 and epoch==domain and payload_n==len(b)-148-32
  record_hash=hashlib.sha256(b).hexdigest()
  assert record_hash==a['record'] and root_hash==a['root']
  ledger=(int(a['ledger7']),int(a['ledger42']))
  for suffix,expected in [('commit',0x35434d50),('manifest',0x35464d50)]:
   v=records[suffix];assert len(v)==126 and struct.unpack_from('<IHQ',v)==(expected,1,tx)
   assert v[14:46].hex()==record_hash and v[46:78].hex()==root_hash and struct.unpack_from('<QQ',v,78)==ledger
  if tx==1:assert ledger==(0,0)
  else:
   prev=verdict['f5TX1']
   assert base_hash==prev['root'] and ledger==(12*(side//128)**2,)*2 and tick>prev['activation']
  assert int(i['worker_us'])>0 and int(i['flushes'])==3 and int(i['renames'])==3
  result=dict(ack=ack,io=io,record=record_hash,root=root_hash,base=base_hash,ledger=list(ledger),activation=tick,epoch=epoch,domain=domain,wire=wire,files={k:{'bytes':len(v),'sha256':hashlib.sha256(v).hexdigest()} for k,v in records.items()},installed=install,authority=auth)
  (witness/'receipt.json').write_text(json.dumps(result,indent=2))
  log('F5_WAL_VERIFIED',tx=tx,**result)
  return result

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
 verdict['asyncTX1']={q['role']:async_witness(q,1) for q in (h,c)}
 verdict['f5TX1']=verify_wal(1,verdict['domain'])
 verdict['showcaseTX1']={q['role']:capture(q,1) for q in (h,c)}
 faults()

 # Existing movement primitive, four bounded routes on the intact floor.
 def route(q,label,target,sign):
  pulses=[];states=[]
  for i in range(10):
   v=wait(lambda:stopped(q),5,label+' grounded')
   states.append(v)
   if (v['pos']['x']-target)*sign>=0:break
   pulse=key(q,0x44 if sign>0 else 0x41,.55,
       lambda st:bool(st and (st['state']['position_cm']['x']-target)*sign>=0))
   pulses.append(pulse);states.extend(pulse['samples']);faults()
  else:raise RuntimeError('route target not reached '+label)
  assert all(v['pos']['z']>=112 and v['pos']['z']<=120 for v in states),('floor support',label)
  verdict.setdefault('seamRoutes',{})[label]={'pulses':pulses,'samples':states,'minX':min(v['pos']['x'] for v in states),'maxX':max(v['pos']['x'] for v in states),'minZ':min(v['pos']['z'] for v in states),'maxZ':max(v['pos']['z'] for v in states),'end':states[-1]}
  log('ROUTE',label=label,minX=min(v['pos']['x'] for v in states),maxX=max(v['pos']['x'] for v in states),end=states[-1]['pos'])
  return states[-1]
 route(h,'host_clear',-240,-1)
 route(c,'client_cross',-30,-1)
 route(c,'client_retained',240,1)
 route(h,'host_cross',15,1)
 for label in ('client_cross','host_cross'):
  w=verdict['seamRoutes'][label];assert w['minX']<0<w['maxX'],label
 for q in (h,c):
  st=state(q)['state'];dy=st['dynamic2d'];verdict.setdefault('telemetry',{})[q['role']]={k:dy.get(k) for k in ('step_us','backlog_ms','sequence')}
  verdict['telemetry'][q['role']]['frame_ms']=st.get('dynamic_frame_ms')
 log('SEAM_BOTH',telemetry=verdict['telemetry'])
 a=wait(lambda:v if (v:=sample(h)) and v['active'] and v['grounded'] and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1 and abs(v['pos']['x'])+31<120 and abs(v['pos']['z']-116)<2 else None,20,'actual removal support')
 verdict['before']=a
 # Showcase has its own canonical chamber; do not activate catch pilot.
 verdict['F10']=key(h,0x79,.08)
 removal=wait(lambda:next((l for l in rows(h,'J3_SERVER_REMOVAL ') if 'local=1 ' in l and 'status=5 ' in l and 'tx=1 ' in l),None),20,'server accepted real terrain removal')
 support=wait(lambda:next((l for l in rows(h,'J3_SUPPORT_BEFORE ') if 'resolved=1' in l),None),15,'prior native support')
 after=wait(lambda:next((l for l in rows(h,'J2_SUPPORT_AFTER ') if all(k+'=1' in l for k in ('old_lease_rejected','old_feature_rejected','native_key_retired','no_stale_ground','current_controls','next_revision')) and 'tx=2 ' in l),None),35,'actual replaced support')
 verdict['mutation']={'accepted':removal,'supportBefore':support,'supportAfter':after}
 verdict['field2']=field(2)
 assert verdict['field2']['digest']!=verdict['domain']['digest']
 log('TERRAIN_MUTATION_ALIGNED',**verdict['field2'])
 verdict['asyncTX2']={q['role']:async_witness(q,2) for q in (h,c)}
 verdict['f5TX2']=verify_wal(2,verdict['field2'])
 verdict['showcaseTX2']={q['role']:capture(q,2) for q in (h,c)}
 for role in ('host','client'):
  a=verdict['showcaseTX1'][role]['decor'];b=verdict['showcaseTX2'][role]['decor']
  assert (int(a['grass']),int(b['grass']),int(a['root']),int(b['root']))==(206,181,24,22),('exact regenerated decor',role,a,b)
  assert all(a[k]==b[k] for k in ('stone','fungi','fire','collision')) and a['collision']=='0'
 for tx in ('showcaseTX1','showcaseTX2'):
  assert verdict[tx]['host']['decor']==verdict[tx]['client']['decor'],('role decor mismatch',tx)
 log('SHOWCASE_DECOR_LEDGER',initial=verdict['showcaseTX1']['host']['decor'],final=verdict['showcaseTX2']['host']['decor'],invalidatedGrass=24,regeneratedLostGrass=25,reference='CP17 portable anchor proof; native counts only')
 # Exact canonical showcase chamber floor, client retains original surface. No collision bypass.
 def catch_landing():
  hs=sample(h);cs=sample(c)
  if not hs or not cs:return None
  if abs(hs['pos']['x'])<89 and abs(hs['pos']['z']+484)<3 and abs(cs['pos']['x'])>200 and abs(cs['pos']['z']-116)<2 and all(q['grounded'] and abs(q['vel']['z'])<1 for q in (hs,cs)):
   return {'host':hs,'client':cs}
 verdict['catchLanding']=wait(catch_landing,8,'real showcase chamber floor')
 log('SHOWCASE_CHAMBER_FLOOR',host=verdict['catchLanding']['host']['pos'],client=verdict['catchLanding']['client']['pos'])
 faults()
 # Changed-risk post-mutation movement on retained client support, verify actual host observation.
 before=wait(lambda:stopped(c),5,'post TX2 stationary client')
 verdict['postTX2Move']=key(c,0x44,.35)
 after=wait(lambda:stopped(c),5,'post TX2 settled client')
 assert after['pos']['x']>before['pos']['x']+5 and abs(after['pos']['z']-116)<2,('post TX2 retained movement',before,after)
 local=[z for z in after['roots'] if z['role']==2]
 assert len(local)==1 and isinstance(local[0]['player_id'],int)
 peerid=local[0]['player_id']
 auth=wait(lambda:next((z for z in sample(h)['roots'] if z['player_id']==peerid and abs(z['x']-after['pos']['x'])<10 and abs(z['z']-after['pos']['z'])<2),None) if sample(h) else None,10,'post TX2 authority position')
 verdict['postTX2Authority']=auth;verdict['postTX2Position']=after
 log('POST_TX2_MOVE',before=before['pos'],after=after['pos'],authorityX=auth['x'])
 faults()
 before=wait(lambda:stopped(h),5,'host on chamber floor')
 verdict['chamberMove']=key(h,0x44,.35)
 after=wait(lambda:stopped(h),8,'host chamber movement')
 assert after['pos']['x']>before['pos']['x']+5 and -535<after['pos']['z']<-450,('host chamber movement',before,after)
 log('SHOWCASE_CHAMBER_MOVE',before=before['pos'],after=after['pos'])
 verdict['chamberSettled']={'host':after,'client':sample(c)}
 log('SHOWCASE_VIEWPOINT_READY',host=after['pos'],client=verdict['chamberSettled']['client']['pos'],hostHwnd=int(window(h)),clientHwnd=int(window(c)))
 time.sleep(6) # brief bounded observation window for external pixels, no simulated receipt
 faults()
 # Visual judgment is independent of the mechanical witness; do not infer from capture alone.
 # Independently verify continuous actual native/common frame sequence.
 commons=[fields(l) for l in rows(h,'GP020D32_COMMON ')]
 frames=[(int(f['frame']),int(f['native_frame'])) for f in commons]
 assert frames and frames[0][0]==1 and all(b[0]==a[0]+1 and b[1]==a[1]+1 for a,b in zip(frames,frames[1:])),('common discontinuity',frames[:3],frames[-3:])
 assert not rows(c,'GP031_F5_OPEN ') and not rows(c,'GP031_F5_ACK ') and not rows(c,'GP031_F5_IO ')
 assert {x.name for x in journal.iterdir()}=={'.writer.lock'}|{str(tx)+'.'+suffix for tx in (1,2) for suffix in ('record','commit','manifest')}
 verdict['f5Common']={'first':frames[0],'last':frames[-1],'count':len(frames),'continuous':True}
 log('F5_COMMON_CONTINUOUS',**verdict['f5Common'])
 status='CP17_SCALED_MP_GAMEPLAY_PASS_SCOPED'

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
 result['visual']='native J2 viewport witnesses and actual per-role showcase PNGs; visual judgment separately'
 result['journalAfter']={x.name:{'bytes':x.stat().st_size,'sha256':sha(x)} for x in journal.iterdir() if x.is_file()} if all(q['proc'].poll() is not None for q in roles) else {'pending':True}
 result['scaledSide']=side
 result['np6Evidence']='raw native traces and exact admitted source/receipt; independent analysis required'
 result['protectedSavesUnchanged']={x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}==candidate['protectedSaveFingerprint']
 result['inputsUnchanged']=all(sha(p/k)==v for k,v in candidate['candidateInputs'].items()) and sha(DLL)==build['dllSHA256'] and sha(GAME)==build['gameSHA256']
 (out/'runtime-result.json').write_text(json.dumps(result,indent=2))
 print('RUNTIME_RESULT',str(out/'runtime-result.json'),status,reason,result['slotReleased'],flush=True)
 if not result['slotReleased']:print('SLOT NOT RELEASED: nie uruchamiaj kolejnego testu.',flush=True)