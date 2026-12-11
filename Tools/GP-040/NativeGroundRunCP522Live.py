"""CP489 actual NP9 AP-origin moving ground traversal; one bounded trial."""
import struct,zlib,pathlib,hashlib,json,shutil,os,stat,subprocess,datetime,time,ctypes as C,ctypes.wintypes as W,msvcrt,re,uuid,traceback,sys
P=pathlib.Path
p=P('D:/PWG');base=p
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
assert len(sys.argv)==3 and sys.argv[1] in ('128','256') and sys.argv[2] in ('vault','vault-host','vertical-braced','vertical-free')
side=int(sys.argv[1]);mode=sys.argv[2];vertical=mode.startswith('vertical');hostOrigin=mode=='vault-host'
package=P(r'D:/0 Sirro/Reports/GP-040-A')
DLL=p/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll';GAME=p/'Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll'
pins=readjson(package/'CP522/build-pins.json')
source=pins['source']
assert source=='bb1a4ba59cf44fba947c23962e97417044a22796' and pins['exit']==0
for k,v in pins['blobs'].items():
 data=(p/'Plugins/AST_PWGv3/Source/AST_PWGv3'/k).read_bytes()
 assert hashlib.sha1(b'blob '+str(len(data)).encode()+b'\0'+data).hexdigest()==v,k
currentPins={x.relative_to(p).as_posix():sha(x) for x in (p/'Plugins/AST_PWGv3/Source/AST_PWGv3').rglob('*') if x.is_file()}
currentPins.update({x.relative_to(p).as_posix():sha(x) for x in (DLL,GAME,p/'Plugins/AST_PWGv3/AST_PWGv3.uplugin')})
for row in readjson(package/'CP06-assets.json'):
 a=p/'Plugins/AST_ParkourSystem/Content'/row['asset']
 assert sha(a).lower()==row['sha256'].lower()
 currentPins[a.relative_to(p).as_posix()]=sha(a)
for foot,digest in [('Lfoot','7e4152b635fc6e032829c93ab22dd9340e9d5e55129d7f4f55f71e575e39c541'),('Rfoot','4caa9320ac6323adc610f96fed526367c8c616bc0cce4e38c566ae6a3c6d4e16')]:
 vaultAsset=p/('Plugins/AST_ParkourSystem/Content/Character/Animation/ClimbAnimations/Vault/AM_M_Neutral_Traversal_Hurdle_1_0_run_F_V2_'+foot+'.uasset')
 assert sha(vaultAsset).lower()==digest
 currentPins[vaultAsset.relative_to(p).as_posix()]=digest
for rel,expected in {
 'Content/POIKit/Catalog/DT_UserUndergroundPOIs.uasset':'ee63e72b0aa2ccf91d886f746a38efad8f35e9d5845da19575c9ec23020cd931',
 'Content/POIKit/Published/L_Pushable_U_247625_Pushable_U_02_Background_e32138287ef6.umap':'cd007f06a27362baba4fde2bd0bed0cb11c2b07c79d5952cb5d41a510a27bd25',
 'Content/POIKit/Underground/Meshes/SM_Pushable_Crate.uasset':'718b68803b106fc72f34cfe941fe887b8c5e482cc597b544c353fd8caf1158cf',
 'Content/POIKit/Underground/Actors/BP_Pushable_U_Crate.uasset':'a2baee4d31c24bc581ae73d75db0ffe956f93a2e00067cdf206ef05a0aa752a9',
 'Plugins/AST_ParkourSystem/Content/Blueprints/Actor/ParkourActor.uasset':'b22dc55c6aba0584e22c1a0eb5e3a5bd689d40f12fc4329ce702d8f10fee7ebe'
}.items():
 assert sha(p/rel)==expected,rel
 currentPins[rel]=expected
assert sha(DLL).lower()==pins['dllSHA256'] and sha(GAME).lower()==pins['gameSHA256']
build=dict(exit=0,commit=source,dllSHA256=sha(DLL),gameSHA256=sha(GAME),scaledSide=side)
candidate={'protectedSaveFingerprint':{'Saved/SaveGames/PWGv2_asd.sav':'e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68','Saved/SaveGames/SirrohCharacter.sav':'7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513'},'candidateInputs':currentPins}
assert sha(manifest_path)=='7bb2eb7a10b90c7d7cbc11b6bfda8486a13f9e4fc0b6f0e01c083eb0cf050cfa'
manifest=readjson(manifest_path)
def guard():
 assert shutil.disk_usage(p).free>=20*1024**3,'disk reserve'
 assert sha(DLL)==build['dllSHA256'] and sha(GAME)==build['gameSHA256'],'DLL mismatch'
 assert {x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}==candidate['protectedSaveFingerprint'],'protected saves changed'
for x in (p,base):safe(x)
assert readjson(p/'Binaries/Win64/UnrealEditor.modules')['BuildId']==readjson(p/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor.modules')['BuildId']
buildLog=package/'CP522/build.log'
assert sha(buildLog)==pins['logSHA256'] and b'Result: Succeeded' in buildLog.read_bytes()
guard();assert census()==0,'UE/BUILD slot not free'
backup=package/'CP440'/'protected-save-preimage'
for rel,digest in candidate['protectedSaveFingerprint'].items():
 target=backup/rel
 if not target.exists():
  target.parent.mkdir(parents=True,exist_ok=True)
  shutil.copy2(p/rel,target)
 assert sha(target)==digest,rel
print('PROTECTED SAVE BACKUP VERIFIED',flush=True)
run='20261209-GP040-CP522-NP9-'+mode.upper()+'-'+str(side)+'-R01';out=package/run.split('20261209-GP040-',1)[1];out.mkdir(exist_ok=False)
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
startup_deadline=time.monotonic()+500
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
 args+=['-PWGv3GP040FieldPerf','-PWGv3GP040CapabilityMetrics','-PWGv3GP040GroundWitness','-PWGv3GP040GroundMotor','-PWGv3GP040CatchMotor','-PWGv3GP040CatchPresentation','-PWGv3GP040Capture','-PWGv3GP040CatchIngress','-PWGv3GP040NativeAstInput','-PWGv3GP040NativeAstVisual','-PWGv3GP040NativeAstDrop','-PWGv3GP040TraversalNP','-PWGv3GP040NP9NativeTest','-PWGv3GP040CatchFixture','-PWGv3GP040CatchFixtureAP','-PWGv3GP040VaultRun','-PWGv3J1Terrain','-PWGv3J1WorldId=17','-PWGv3J1FloorBottom=2','-PWGv3J1FloorThickness=1','-PWGv3J1RemovalHalfCells=12','-PWGv3J3TerrainMP','-PWGv3J3PhaseTrace','-PWGv3GP031ScaledSide='+str(side)]

 if hostOrigin:
  args.remove('-PWGv3GP040CatchFixtureAP');args.append('-PWGv3GP040HostVaultFixture')
 if vertical:
  args.remove('-PWGv3GP040VaultRun');args+=['-PWGv3GP040VerticalRun','-PWGv3GP040VerticalRunFixture']
  if mode=='vertical-free':args.append('-PWGv3GP040CatchFixtureFree')
 assert not any(a.startswith(('-PWGv3J3AttachedPilot','-PWGv3GP031SupportAudit','-PWGv3GP031Metrics','-PWGv3GP031F5Root=','-PWGv3INTTerrainCatchPilot','-PWGv3GP031Style','-PWGv3GP031Showcase','-PWGv3GP031DiagnosticScene')) for a in args)
 if role=='host':args+=['-PWGv3D2Pilot']
 else:args+=['-PWGv3CombatRigSlicedStartup','-PWGv3CombatPrewarmPilot',]
 args+=['-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=512,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0']
 assert args[1]==str(p/'AST_V1_18.uproject')
 (rr/'launch.json').write_text(json.dumps(args,indent=2))
 with (rr/'stdout.log').open('wb') as f:proc=subprocess.Popen(args,cwd=str(p),stdout=f,stderr=subprocess.STDOUT)
 q=dict(role=role,proc=proc,root=rr,bridge=bridge,private=private,save=save,log=rr/'UE.log',nonce=nonce,seq=0);roles.append(q)
 log('LAUNCH',role=role,pid=proc.pid,run=run)
 q['initial']=wait(lambda: (s if c_ready(q,s) else None) if (s:=state(q)) else None,max(0,startup_deadline-time.monotonic()),role+' C-ready')
 return q
def cmd(q,op,**fields):
 assert q['role']=='host' and op in ('init','reset','gp040_np9_activate')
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

# No physical/synthetic UI input. WM_CLOSE below only closes the two owned test windows.
status='NOT_RUN';reason=None;verdict={}
def faults():
 for q in roles:
  bad=[l for l in native(q).splitlines() if ('Ensure condition failed:' in l or 'GP020D32_DENY ' in l or 'GP020D32_RESOLVE_DENY ' in l or 'GP020_DENY ' in l or 'GP020C_ACTIVATION_REFUSED' in l or 'J1_DENY ' in l or 'GP031_SHOWCASE_PRESENTATION_FAILED' in l or 'GP031_SHOWCASE_ASSET_MISSING' in l) and 'Command Line:' not in l]
  if bad:
   verdict['fault']={'role':q['role'],'line':bad[-1]}
   raise RuntimeError(q['role']+': '+bad[-1])
def phase(fn,seconds,label):
 def poll():
  faults()
  return fn()
 return wait(poll,seconds,label)
try:
 h=launch('host');cmd(h,'init',world_id=uuid.uuid4().hex)
 c=launch('client')
 phase(lambda:(s if any(x.get('player_id')==c['initial']['player_id'] for x in s['state'].get('peers',[])) else None) if (s:=state(h)) else None,45,'peer connected')
 # Host within the existing authenticated seam-removal gate, client outside the gap; bodies +/-700.
 spawn=80 if hostOrigin else -900
 spawnZ=180 if hostOrigin else 126
 cmd(h,'reset',seed=847,x=spawn,z=spawnZ,scenario='GP010A_Control')
 hs=writer(h);cs=writer(c)
 assert hs['player_id']!=cs['player_id'] and hs['ready_epoch']==cs['ready_epoch']
 assert not hs['state']['persistence_enabled'] and not cs['state']['persistence_enabled']
 assert hs['state']['net_role']=='ROLE_Authority' and cs['state']['net_role']=='ROLE_AutonomousProxy'
 verdict['possession']={q['role']:sample(q) for q in (h,c)}
 log('BILATERAL_WRITER_AND_POSSESSION',**verdict['possession'])
 # Inactive native owner freezes the reset spawn before activation; grounding is evaluated after activation.
 def stationary_spawn(q,x):
  a=sample(q)
  return a if a and not a['active'] and abs(a['pos']['x']-x)<1 and abs(a['pos']['y'])<1 and abs(a['pos']['z']-spawnZ)<1 and all(abs(a['vel'][k])<1 for k in ('x','y','z')) and abs(a['half']-86)<.1 else None
 verdict['preactivation']=phase(lambda:dict(host=a,client=b) if (a:=stationary_spawn(h,spawn)) and (b:=stationary_spawn(c,spawn+200)) else None,15,'both inactive stationary at reset spawn')
 log('NP10_PREACTIVATION_STATIONARY',**verdict['preactivation'])
 cmd(h,'gp040_np9_activate')
 verdict['activation']=phase(lambda:next(iter(rows(h,'GP040_NP9_NATIVE_TEST_ACTIVATE ')),None),25,'native host activation')
 assert 'accepted=1' in verdict['activation']
 log('NP10_NATIVE_ACTIVATED',line=verdict['activation'])
 verdict['agreement']=phase(lambda:next((l for l in rows(h,'GP040_NP_AGREED ') if 'protocol=9' in l),None),60,'NP9 negotiated')
 log('NP10_AGREED',line=verdict['agreement'])
 deadline=time.monotonic()+(100 if side==128 else 240)
 def field():
  hl=native(h);cl=native(c)
  installed=re.search(r'J3_SERVER_CLIENT_INSTALLED[^\r\n]*tx=1 ',hl)
  aligned=re.search(r'J3_CUTOVER_NP_ALIGNED tx=1 frame=(\d+)',cl)
  hd=re.search(r'J3_SERVER_CONTENT tx=1 digest=([0-9a-f]{64})',hl)
  cd=re.search(r'J3_CLIENT_CONTENT tx=1 digest=([0-9a-f]{64})',cl)
  client_id=next(x['player_id'] for x in verdict['possession']['client']['roots'] if x['role']==2)
  interactive=re.search(r'J3_AUTHORITY_RECEIPT player='+str(client_id)+r' [^\r\n]*tx=1[^\r\n]*interactive=1',hl)
  if not (installed and aligned and hd and cd and interactive):return None
  assert hd[1]==cd[1]
  return dict(digest=hd[1],alignedFrame=int(aligned[1]),installed=installed[0],interactive=interactive[0])
 verdict['field']=phase(field,max(0,deadline-time.monotonic()),'field tx1 bilateral alignment')
 log('NP10_FIELD_ALIGNED',**verdict['field'])
 verdict['grounded_after_activation']=phase(lambda:dict(host=a,client=b) if (a:=stopped(h)) and (b:=stopped(c)) else None,30,'both grounded stationary after activation')
 # Exact current terrain-only VaultRun fixture and captured original catalogue.
 marker='GP040_VERTICAL_RUN_FIXTURE ' if vertical else 'GP040_VAULTRUN_FIXTURE '
 verdict['fixture']=phase(lambda:next((l for l in rows(h,marker) if ('left=210 right=410 upper=270' if vertical else 'left=-90 right=-40 floor=30 gap=20' if hostOrigin else 'left=40 right=90 floor=30 gap=20') in l),None),20,'actual canonical fixture')
 for q in (h,c):
  phase(lambda:len(rows(q,'GP040_CATCH_CATALOGUE '))>=2,20,'actual catalogue')
  cat=[fields(l) for l in rows(q,'GP040_CATCH_DEFINITION ')]
  if vertical:assert {x['asset'] for x in cat if x['asset'] in ('84','85','86','87')}=={'84','85','86','87'}
  else:assert {x['id'] for x in cat if x['asset'] in ('14','15')}=={'28','29','30','31'}
  verdict.setdefault('catalogue',{})[q['role']]=cat
 q=h if hostOrigin else c;hwnd=window(q);keys=set()
 def post(vk,down):
  assert q['proc'].poll() is None and window(q)==hwnd
  owner=W.DWORD();u.GetWindowThreadProcessId(hwnd,C.byref(owner));assert owner.value==q['proc'].pid
  scan=u.MapVirtualKeyW(vk,0)
  assert u.PostMessageW(hwnd,0x100 if down else 0x101,vk,1|(scan<<16)|(0 if down else (1<<30)|(1<<31)))
  if down:keys.add(vk)
  else:keys.discard(vk)
  log('KEY',role=q['role'],pid=owner.value,hwnd=int(hwnd),key=vk,down=down)
 if hostOrigin:
  # Unlike the unsuccessful positive reset or out-of-field obstacle,
  # start at the previously proven 80 / 280, z180 reset. Position both characters with
  # ordinary input, within the already observed -1280..1280 field.
  # Move AP ahead of the host's run-up, never cross another pawn.
  verdict['setup']={}
  for peer,threshold,lo,hi in ((c,800.,835.,975.),(h,440.,475.,615.)):
   q=peer;hwnd=window(q);assert not keys
   before=sample(q);assert before and before['grounded']
   setup=[];lastSeq=-1;lastFresh=time.monotonic()
   try:
    post(ord('D'),True);end=time.monotonic()+6.
    while time.monotonic()<end:
     assert all(x['proc'].poll() is None for x in roles),'role exited during setup'
     assert time.monotonic()-lastFresh<1.,'stale setup samples'
     a=sample(q)
     if a and a['seq']!=lastSeq:
      lastSeq=a['seq'];lastFresh=time.monotonic();setup.append(a)
      if not a['grounded'] or a['pos']['z']<110. or abs(a['vel']['z'])>50.:
       raise RuntimeError('ground lost during setup')
      if a['pos']['x']>=threshold:break
     time.sleep(.015)
    else:raise RuntimeError('setup approach timeout')
   finally:
    for vk in tuple(keys):post(vk,False)
   rest=phase(lambda:stopped(q),4,'normal setup braking')
   verdict['setup'][q['role']]=dict(samples=setup[-20:],rest=rest)
   assert lo<=rest['pos']['x']<=hi,('setup position',q['role'],rest['pos']['x'])
   log('HOST_VAULT_SETUP',role=q['role'],x=rest['pos']['x'])
  q=h;hwnd=window(q)
  before=sample(q)
  assert before and before['grounded'] and 475.<=before['pos']['x']<=615.
 else:
  before=sample(q);assert before and before['grounded'] and abs(before['pos']['x']-(spawn+200))<1.
 # Actual live motor attempt. Lead the delayed AP bridge sample by
 # approximately 25cm (CP474), using a 33cm sampling window.
 # Native authority still independently validates the exact lead corridor.
 approach=[];lastSeq=None;ready=None
 try:
  post(ord('A' if hostOrigin else 'D'),True)
  # Use actual per-frame AP commits, not the 10Hz bridge snapshot.
  # At CP476 R02 request was evaluated one frame after AP producer.
  # R04 AP frame367 reach290.569 -> authority374 reach246.828.
  # At the measured seven-frame delay, 320..332 maps to 276..288cm.
  # Independently validate the original authority proof; no state injection.
  end=time.monotonic()+6.
  roots=[r for r in before['roots'] if r['role']==(3 if hostOrigin else 2) and abs(r['x']-before['pos']['x'])<1. and abs(r['z']-before['pos']['z'])<1.]
  assert len(roots)==1 and isinstance(roots[0]['player_id'],int),'native root identity'
  pid=roots[0]['player_id'];verdict['nativePlayerId']=pid
  pattern=re.compile(r'GP020D32_COMMIT player_id='+str(pid)+(' role=3 ' if hostOrigin else ' role=2 ')+r'[^\r\n]*resim=0 [^\r\n]*')
  lastFrame=-1;lastFresh=time.monotonic()
  while time.monotonic()<end:
   assert q['proc'].poll() is None and all(x['proc'].poll() is None for x in roles),'role process exited during approach'
   assert time.monotonic()-lastFresh<.75,'stale native movement samples'
   try:
    handle=k.CreateFileW(str(q['log']),0x80000000,7,None,3,0x08000000,None)
    if handle==C.c_void_p(-1).value:raise OSError(C.get_last_error(),'CreateFileW')
    try:fd=msvcrt.open_osfhandle(handle,os.O_RDONLY|os.O_BINARY)
    except BaseException:k.CloseHandle(handle);raise
    with os.fdopen(fd,'rb') as f:
     endpos=f.seek(0,2);f.seek(max(0,endpos-65536));tail=f.read().decode('utf-8',errors='replace')
    # A shared live log can end mid-write. Accept only newline-terminated
    # records with every required numeric field; ignore partial/cold rows.
    complete=tail.rsplit('\n',1)[0] if '\n' in tail else ''
    matches=[]
    for line in pattern.findall(complete):
     v=fields(line)
     if all(key in v for key in ('seed_frame','x','z','vx','vz')) and v.get('cold')=='0':
      matches.append(line)
   except OSError:matches=[]
   if matches:
    v=fields(matches[-1]);frame=int(v['seed_frame'])
    if frame>lastFrame:
     lastFrame=frame;lastFresh=time.monotonic()
     x,z,vx,vz=map(float,(v['x'],v['z'],v['vx'],v['vz']))
     reach=x+40. if hostOrigin else (210. if vertical else 40.)-x
     approach.append(dict(frame=frame,x=x,z=z,vx=vx,vz=vz,reach=reach))
     low,high=(310.,336.) if hostOrigin else (350.,362.) if vertical else (310.,322.)
     if abs(z-116.)<.05 and abs(vz)<1. and abs(vx-(-375. if hostOrigin else 375.))<4. and low<=reach<=high:
      ready=approach[-1];break
     if reach<low-4. or z<110. or abs(vz)>50.:break
   time.sleep(.005)
  verdict['approachFrames']=approach
  assert ready,'per-frame natural gait request window not observed'
  verdict['requestPose']=ready
  log('GAIT_REQUEST_FRAME',sample=ready)
  post(32,True);time.sleep(.12);post(32,False)
  if vertical:
   verdict['offer']=phase(lambda:rows(h,'GP040_VERTICAL_INGRESS ') or None,6,'actual vertical chooser and offer')
   offer=fields(verdict['offer'][-1]);seq=offer['sequence']
   assert offer['type'] in ('84','85') and int(offer['start'])-int(offer['tick'])==30
   verdict['dependency']=phase(lambda:[l for l in rows(c,'GP040_AST_DEPENDENCY_AP ') if fields(l).get('sequence')==seq and fields(l).get('asset')==offer['type']] or None,8,'vertical AP dependency')
   verdict['motorStart']=phase(lambda:next((l for l in rows(h,'GP040_VERTICAL_MOTOR ') if fields(l).get('active')=='1' and fields(l).get('tick')==offer['start']),None),8,'vertical native motor')
  else:
   verdict['selection']=phase(lambda:rows(h,'GP040_VAULT11_SELECT ') or None,1,'actual original chooser')
   def actualOffer():
    deny=rows(h,'GP040_VAULTRUN_OFFER_DENY ')+rows(h,'GP040_VAULT11_INGRESS_DENY ')
    if deny:verdict['offerDeny']=deny;raise RuntimeError(deny[-1])
    return rows(h,'GP040_VAULT11_INGRESS ') or None
   verdict['offer']=phase(actualOffer,1,'actual original offer')
   offer=fields(verdict['offer'][-1]);seq=offer['sequence']
   assert int(offer['start'])-int(offer['tick'])==30
   def actualDependency():
    deny=rows(c,'GP040_VAULT11_ACK_DENY ')
    if deny:verdict['ackDeny']=deny;raise RuntimeError(deny[-1])
    return [l for l in rows(c,'GP040_AST_DEPENDENCY_AP ') if fields(l).get('sequence')==seq and fields(l).get('asset') in ('14','15')] or None
   if not hostOrigin:verdict['dependency']=phase(actualDependency,8,'exact AP dependency')
   else:verdict['dependency']='authority-owned pawn; remote role simulated proxy, not AP'
   verdict['motorStart']=phase(lambda:next((l for l in rows(h,'GP040_VAULT11_MOTOR ') if fields(l).get('sequence')==seq and fields(l).get('active')=='1'),None),2,'actual motor')
 finally:
  for vk in tuple(keys):post(vk,False)
 if vertical:
  verdict['successOffer']=phase(lambda:rows(h,'GP040_VERTICAL_SUCCESS_INGRESS ') or None,12,'authored CheckLedge successor')
  succ=fields(verdict['successOffer'][-1]);seq2=succ['sequence']
  assert succ['previous']==seq and succ['type']==('87' if mode=='vertical-free' else '86')
  verdict['successStart']=phase(lambda:next((l for l in rows(h,'GP040_VERTICAL_SUCCESS_START ') if fields(l).get('sequence')==seq2),None),8,'native successor')
  verdict['successAP']=phase(lambda:[l for l in rows(c,'GP040_AST_AP_START ') if fields(l).get('sequence')==seq2] or None,8,'native AP successor')
  def attached(q,marker):
   return [l for l in rows(q,marker) if fields(l).get('sequence')==seq2 and fields(l).get('phase')=='1']
  verdict['heldAP']=phase(lambda:attached(c,'GP040_AST_AP_STEP ') or None,10,'AP attached')
  verdict['heldHostVisual']=phase(lambda:attached(h,'GP040_CATCH_VISUAL ') or None,10,'authority-side visual attached')
  verdict['checks']=rows(h,'GP040_VERTICAL_CHECK ')
  verdict['motors']=rows(h,'GP040_VERTICAL_MOTOR ')
 else:
  verdict['terminal']=phase(lambda:next((l for l in rows(h,'GP040_VAULT11_MOTOR ') if fields(l).get('sequence')==seq and fields(l).get('active')=='0'),None),15,'native terminal')
  verdict['motors']=rows(h,'GP040_VAULT11_MOTOR ')
 if hostOrigin:
  verdict['remoteVisual']=rows(c,'GP040_CATCH_VISUAL ')
  verdict['remoteRoot']=sample(c)
 verdict['aborts']=rows(h,'GP040_CATCH_ABORT ')
 verdict['clientStarts']=rows(c,'GP040_AST_AP_START ')
 verdict['clientSteps']=rows(c,'GP040_AST_AP_STEP ')
 verdict['hostCommits']=rows(h,'GP020D32_COMMIT ')[-200:]
 verdict['clientCommits']=rows(c,'GP020D32_COMMIT ')[-200:]
 faults()
 status='NP9_REAL_GROUND_RUN_OBSERVED_REVIEW_REQUIRED'
 log('GROUND_RUN_EVIDENCE',mode=mode,offer=verdict['offer'],aborts=verdict['aborts'])

except Exception as e:
 reason=str(e);status='FAIL_RUNTIME' if roles else 'NOT_RUN';log('STOP',reason=reason);print(traceback.format_exc(),flush=True)
finally:
 for q in reversed(roles):
  if q['proc'].poll() is None:
   try:
    hwnd=window(q);assert u.PostMessageW(hwnd,0x10,0,0),'close failed'
   except Exception as e:log('CLOSE_ERROR',role=q['role'],reason=str(e))
 deadline=time.monotonic()+45
 while any(q['proc'].poll() is None for q in roles) and time.monotonic()<deadline:time.sleep(.5)
 result=dict(status=status,reason=reason,run=run,commit=commit,build=build,verdict=verdict,roles={})
 for q in roles:
  raw=native(q);dest=out/(q['role']+'-UE.log')
  if q['log'].exists():dest.write_bytes(shared(q['log']))
  faultsFound=[l for l in raw.splitlines() if 'Ensure condition failed:' in l or 'GP020D32_DENY ' in l or 'GP020D32_RESOLVE_DENY ' in l or 'GP020_DENY ' in l or 'GP020C_ACTIVATION_REFUSED' in l or 'J1_DENY ' in l]
  result['roles'][q['role']]=dict(pid=q['proc'].pid,exit=q['proc'].poll(),logSHA256=sha(dest) if dest.exists() else None,faults=faultsFound)
 result['slotReleased']=bool(roles) and all(q['proc'].poll() is not None for q in roles) and census()==0
 result['protectedSavesUnchanged']={x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}==candidate['protectedSaveFingerprint']
 result['inputsUnchanged']=all(sha(p/k)==v for k,v in candidate['candidateInputs'].items())
 result['manualGameplay']='One actual ground chooser attempt; review native logs and visual evidence. No automatic full PASS.'
 (out/'runtime-result.json').write_text(json.dumps(result,indent=2))
 print('RUNTIME_RESULT',str(out/'runtime-result.json'),status,reason,result['slotReleased'],flush=True)
 if not(status=='NP9_REAL_GROUND_RUN_OBSERVED_REVIEW_REQUIRED' and result['slotReleased'] and result['protectedSavesUnchanged'] and result['inputsUnchanged'] and all(v['exit']==0 and not v['faults'] for v in result['roles'].values())):sys.exit(2)