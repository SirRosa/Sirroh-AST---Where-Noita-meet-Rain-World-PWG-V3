"""CP23 ordinary scaled matched MP on exact qualified candidate. No build. Binary-only transaction owned by wrapper."""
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
package=P('D:/PWGT/A2CP27')
assert sha(package/'candidate-manifest.json')=='56877d16daa8c31cd9f95112f94ce629af63752c2cc2ece3dd691e9d5c840210'
qualified=readjson(package/'candidate-manifest.json')
assert qualified['buildExit']==0 and qualified['sourceIdentity']=='d023b721a1e3f6016f35fba3fad8a1d6d59ad4d9' and qualified['box2d']=='3.2.0'
build=dict(exit=0,commit=qualified['sourceIdentity'],dlls={n:v['sha256'] for n,v in qualified['outputs'].items()},sourceIdentityKind='qualified CP27 binary-only; baseline source unchanged',integratedBuildLog=str(package/'build.stdout.log'),candidateManifestSHA256=sha(package/'candidate-manifest.json'),scaledSide=side)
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
run='20261207-A2-CP27-F5-RESUME-'+str(side)+'-R01';out=package/('RecoveredMP'+str(side));out.mkdir(exist_ok=False)
source=P('D:/PWGT/A17R01')
source_result=readjson(source/('F5MP'+str(side))/'runtime-result.json')
assert source_result['status']=='CP17_SCALED_MP_GAMEPLAY_PASS_SCOPED'
sv=source_result['verdict'];head=sv['f5TX2'];first=sv['f5Common']['first'][1];budget=sv['f5Common']['last'][0]
coldSpec=','.join(map(str,(first,budget,2,head['record'],head['root'],*head['ledger'])))
original=source/('VJournal'+str(side))/'F5-Isolated/TerrainJournal'
f5root=package/('RecoveredJournal'+str(side))/'F5-Isolated'
journal=f5root/'TerrainJournal';safe(journal);assert not f5root.exists()
shutil.copytree(original,journal)
journalBefore={f.name:sha(f) for f in original.iterdir()}
assert journalBefore=={f.name:sha(f) for f in journal.iterdir()}=={k:v['sha256'] for k,v in source_result['journalAfter'].items()}
(out/'journal-before.json').write_text(json.dumps(journalBefore))
(out/'physical-inputs.json').write_text(json.dumps(currentPins,indent=2))
(out/'budget.json').write_text(json.dumps(dict(freeBefore=shutil.disk_usage(p).free,peak=3*1024**3,reserve=20*1024**3,owner='GP-031-A2',scope='one matched ordinary scaled MP, qualified binary-only'),indent=2))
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
 args+=['-PWGv3GP031F5Root='+f5root.as_posix()]
 args+=['-PWGv3GP031F5Replay='+coldSpec,'-PWGv3GP031F5Resume']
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
 cmd(h,'reset',seed=847,x=-440,z=126,scenario='GP010A_Control')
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

 for q,st,x in [(h,hs,-440),(c,cs,-240)]:
  v=st['state'];assert abs(v['position_cm']['x']-x)<=1 and abs(v['position_cm']['z']-126)<=1
  assert abs(v['capsule_radius_cm']-30)<.01 and abs(v['capsule_half_height_cm']-86)<.01
 def witness(q,pat,seconds=25):
  return wait(lambda:re.search(pat,native(q)),seconds,pat).groups()
 def faults():
  check_fault()
  for q in roles:
   bad=[l for l in native(q).splitlines() if ('Ensure condition failed:' in l or 'LocalFrame - ToFrame' in l or 'LocalFrame-ToFrame' in l or 'J3H_' in l and 'DENY' in l or 'GP020D32_DENY ' in l or 'GP031_SHOWCASE_PRESENTATION_FAILED' in l or 'GP031_SHOWCASE_ASSET_MISSING' in l or 'GP031_F5_OPEN_DENIED' in l or 'GP031_F5_START_DENIED' in l or 'GP031_F5_RESUME_DENIED' in l or 'GP031_F5_RESUME_POSE_DENIED' in l or 'J1_DENY ' in l) and 'Command Line:' not in l]
   if bad:raise RuntimeError(q['role']+': '+bad[-1])
 hs=wait(lambda:(v if (v:=sample(h)) and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1 else None),15,'host stationary')
 cs=wait(lambda:(v if (v:=sample(c)) and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1 else None),15,'client stationary')
 verdict['F9']=key(h,0x78,.08)
 cold=wait_row(h,'GP031_F5_REPLAY_OPEN ',lambda x:x.get('head')=='2',45)
 cf=fields(cold);assert int(cf['first'])==first and int(cf['tick'])==head['activation'] and int(cf['budget'])==budget
 denial=wait_row(c,'GP031_F5_CLIENT_DENIED ',lambda x:x.get('writer')=='0' and x.get('role')=='client',45) if rows(c,'GP031_F5_CLIENT_DENIED ') else None
 done=wait_row(h,'GP031_F5_REPLAY_COMPLETE ',lambda x:x.get('tx')=='2',120)
 f=fields(done)
 assert f['root']==head['root'] and f['record']==head['record'] and (int(f['ledger7']),int(f['ledger42']))==tuple(head['ledger'])
 assert int(f['tick'])==head['activation'] and int(f['archived_native'])==first+head['activation']-1 and f['gameplay']=='0' and f['writes']=='0' and int(f['high'])>0 and int(f['runs'])>0
 commits=[fields(x) for x in rows(h,'GP031_F5_REPLAY_COMMIT ')]
 assert [(int(x['tick']),int(x['archived_native'])) for x in commits]==[(1,first),(head['activation'],first+head['activation']-1)]
 ppm=wait_row(h,'J2_VIEWPORT_OBSERVED ',lambda x:x.get('result')=='1' and x.get('tx')=='2',20)
 path=P(ppm.split(' file=',1)[1]);assert path.resolve().is_relative_to((h['root']/'Saved/ChatGPT/J2Viewport').resolve())
 data=path.read_bytes();assert data.startswith(b'P6\n880 540\n255\n') and len(data)==15+880*540*3
 shutil.copy2(path,out/'host-recovered-TX2.ppm')
 # Recovery may produce cosmetics only after the actual final viewport gate.
 cap=wait_row(h,'GP031_SHOWCASE_CAPTURE_COMPLETE ',lambda x:x.get('tx')=='2' and x.get('result')=='1',45)
 png=P(cap.split(' file=',1)[1]);assert png.resolve().is_relative_to((h['root']/'Saved/ChatGPT/GP031Showcase').resolve())
 shutil.copy2(png,out/'host-recovered-TX2.png')
 # Require actual live fixed output at the immutable archived next frame.
 release=wait_row(h,'GP031_F5_RESUME_RELEASE ',lambda x:x.get('tx')=='2',200)
 rf=fields(release);assert int(rf['native'])==first+head['activation'] and int(rf['logical'])==head['activation']+1 and int(rf['origin'])==first and rf['fresh_pair']=='1'
 common=[fields(x) for x in rows(h,'GP020D32_COMMON ')]
 assert common and (int(common[0]['frame']),int(common[0]['native_frame']),int(common[0]['missing']))==(head['activation']+1,first+head['activation'],2)
 assert not rows(h,'GP031_F5_START_RELEASE ')
 textlog=native(h)
 assert textlog.index(done)<textlog.index(release) and textlog.index(release)<textlog.index('J3_SERVER_TRANSFER ')
 transfer=wait_row(h,'J3_SERVER_TRANSFER ',lambda x:x.get('tx')=='2' and x.get('serial')=='1' and x.get('snapshot')=='1',90)
 presented=wait_row(c,'J3_CUTOVER_PRESENTED ',lambda x:x.get('tx')=='2' and x.get('serial')=='1',90)
 installed=wait_row(h,'J3_SERVER_CLIENT_INSTALLED ',lambda x:x.get('tx')=='2' and x.get('serial')=='1' and x.get('player')==str(client_id),90)
 hd=fields(wait_row(h,'J3_SERVER_CONTENT ',lambda x:x.get('tx')=='2',20))['digest']
 cd=fields(wait_row(c,'J3_CLIENT_CONTENT ',lambda x:x.get('tx')=='2',20))['digest']
 assert hd==cd and len(hd)==64
 aligned=wait_row(c,'J3_CUTOVER_NP_ALIGNED ',lambda x:x.get('tx')=='2',30)
 np=wait_row(c,'J3_NP_RECEIPT_TX ',lambda x:x.get('tx')=='2',20)
 assert int(fields(aligned)['frame'])>=head['activation']+1 and int(fields(np)['frame'])>=head['activation']+1
 ack=wait_row(h,'GP031_F5_ACK ',lambda x:x.get('tx')=='2',30)
 af=fields(ack);assert af['record']==head['record'] and af['root']==head['root'] and (int(af['ledger7']),int(af['ledger42']))==tuple(head['ledger'])
 assert not any(fields(x).get('tx')=='1' for x in rows(h,'J3_SERVER_TRANSFER '))
 client_ppm=wait_row(c,'J2_VIEWPORT_OBSERVED ',lambda x:x.get('result')=='1' and x.get('tx')=='2',30)
 path=P(client_ppm.split(' file=',1)[1]);assert path.resolve().is_relative_to((c['root']/'Saved/ChatGPT/J2Viewport').resolve())
 data=path.read_bytes();assert data.startswith(b'P6\n880 540\n255\n') and len(data)==15+880*540*3
 shutil.copy2(path,out/'client-recovered-TX2.ppm')
 client_cap=wait_row(c,'GP031_SHOWCASE_CAPTURE_COMPLETE ',lambda x:x.get('tx')=='2' and x.get('result')=='1',45)
 path=P(client_cap.split(' file=',1)[1]);assert path.resolve().is_relative_to((c['root']/'Saved/ChatGPT/GP031Showcase').resolve())
 shutil.copy2(path,out/'client-recovered-TX2.png')
 verdict['recoveredMP']=dict(release=release,firstCommon=common[0],transfer=transfer,presented=presented,installed=installed,authorityDigest=hd,clientDigest=cd,aligned=aligned,np=np,ack=ack,clientPPM=client_ppm,clientPNG=client_cap)
 for q in (h,c):
  a=wait(lambda:stopped(q),25,q['role']+' recovered grounded')
  assert a['active'] and abs(a['pos']['z']-116)<1
  motion=key(q,65,.55)
  assert motion['exit'] is None and motion['background'] and motion['samples'] and min(x['pos']['x'] for x in motion['samples'])<a['pos']['x']-15
  b=wait(lambda:stopped(q),15,q['role']+' stopped after recovered movement')
  assert b['pos']['x']<a['pos']['x']-15 and abs(b['pos']['z']-116)<1
  verdict['recoveredMP'][q['role']+'Movement']=motion
 faults()
 # The lock inode is deliberately deny-sharing until host exit.
 assert {f.name for f in journal.iterdir()}==set(journalBefore)
 assert {f.name:sha(f) for f in journal.iterdir() if f.name!='.writer.lock'}=={k:v for k,v in journalBefore.items() if k!='.writer.lock'}
 assert {f.name:sha(f) for f in original.iterdir()}==journalBefore
 faults()
 verdict['cold']={'open':cold,'done':done,'commits':commits,'ppm':ppm,'png':cap,'clientDeniedMarker':denial,'journalUnchanged':True}
 log('COLD_RECOVERY_VERIFIED',**verdict['cold'])
 status='CP27_COLD_RECOVERED_MP_PASS_SCOPED'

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
  faults=[l for l in raw.splitlines() if 'Ensure condition failed:' in l or 'GP020D32_DENY ' in l or 'GP020D32_RESOLVE_DENY ' in l or 'GP020_DENY ' in l or 'GP020C_ACTIVATION_REFUSED' in l or 'GP020_RIG_MP78_POSE_REFUSED' in l or 'GP020_RIG_SP70_POSE_REFUSED' in l or 'GP031_SHOWCASE_PRESENTATION_FAILED' in l or 'GP031_SHOWCASE_ASSET_MISSING' in l or 'GP031_F5_RESUME_DENIED' in l or 'GP031_F5_RESUME_POSE_DENIED' in l]
  result['roles'][q['role']]=dict(pid=q['proc'].pid,exit=q['proc'].poll(),logSHA256=sha(dest) if dest.exists() else None,faults=faults,remainingReady=[x.name for x in (q['bridge']/'input-ready.json',q['bridge']/'c-input-ready.json') if x.exists()],saves=[str(x) for x in q['save'].rglob('*.sav')],persistence=(q['root']/'Saved/PWGv3Persistence').exists())
 result['slotReleased']=bool(roles) and all(q['proc'].poll() is not None for q in roles) and census()==0
 result['visual']='native J2 viewport witnesses and actual per-role showcase PNGs; visual judgment separately'
 result['journalAfter']={x.name:{'bytes':x.stat().st_size,'sha256':sha(x)} for x in journal.iterdir() if x.is_file()} if all(q['proc'].poll() is not None for q in roles) else {'pending':True}
 result['scaledSide']=side
 result['np6Evidence']='raw native traces and exact admitted source/receipt; independent analysis required'
 result['protectedSavesUnchanged']={x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}==candidate['protectedSaveFingerprint']
 result['inputsUnchanged']=all(sha(p/k)==v for k,v in candidate['candidateInputs'].items()) and sha(DLL)==build['dllSHA256'] and sha(GAME)==build['gameSHA256']
 if result['slotReleased']:
  result['journalUnchangedAfterExit']={k:x['sha256'] for k,x in result['journalAfter'].items()}==journalBefore=={f.name:sha(f) for f in original.iterdir()}
  if not result['journalUnchangedAfterExit']:
   status='FAIL_RUNTIME';reason='journal bytes changed';result.update(status=status,reason=reason)
 if status=='CP27_COLD_RECOVERED_MP_PASS_SCOPED' and (not result['slotReleased'] or any(v['exit']!=0 or v['faults'] for v in result['roles'].values()) or not result['protectedSavesUnchanged'] or not result['inputsUnchanged']):
  status='FAIL_RUNTIME';reason='terminal process/input/role check';result.update(status=status,reason=reason)
 (out/'runtime-result.json').write_text(json.dumps(result,indent=2))
 print('RUNTIME_RESULT',str(out/'runtime-result.json'),status,reason,result['slotReleased'],flush=True)
 if not result['slotReleased']:print('SLOT NOT RELEASED: nie uruchamiaj kolejnego testu.',flush=True)