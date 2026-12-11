"""CP492 distinct authorized far mutation while AP holds Body4. Never retry a denied request."""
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
assert sys.argv[1:] in (['128'],['256'])
side=int(sys.argv[1])
package=P(r'D:/0 Sirro/Reports/GP-040-A')
DLL=p/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll';GAME=p/'Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll'
pins=readjson(package/'CP501/build-pins.json')
source=pins['source']
assert source=='345b7142cb1b7215b2ea7f562e8caa410cd1216a' and pins['exit']==0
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
buildLog=package/'CP501/build.log'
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
assert side==256
run='20261209-GP040-CP502-NP10-BODY4-FAR-TX2-'+str(side)+'-R01';out=package/run.split('20261209-GP040-',1)[1];out.mkdir(exist_ok=False)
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
 args+=['-PWGv3GP040FieldPerf','-PWGv3GP040GroundWitness','-PWGv3GP040GroundMotor','-PWGv3GP040CatchMotor','-PWGv3GP040CatchPresentation','-PWGv3GP040Capture','-PWGv3GP040CatchIngress','-PWGv3GP040NativeAstInput','-PWGv3GP040NativeAstVisual','-PWGv3GP040NativeAstDrop','-PWGv3GP040TraversalNP','-PWGv3GP040TraversalOwnersNP','-PWGv3GP040NP10NativeTest','-PWGv3GP040AuthoredPOI','-PWGv3J1Terrain','-PWGv3J1WorldId=17','-PWGv3J1FloorBottom=2','-PWGv3J1FloorThickness=1','-PWGv3J1RemovalHalfCells=12','-PWGv3J3TerrainMP','-PWGv3J3PhaseTrace','-PWGv3GP031ScaledSide='+str(side)]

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
 assert q['role']=='host' and op in ('init','reset','gp040_np10_activate','gp040_np10_remove')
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
 cmd(h,'reset',seed=847,x=80,z=180,scenario='GP010A_Control')
 hs=writer(h);cs=writer(c)
 assert hs['player_id']!=cs['player_id'] and hs['ready_epoch']==cs['ready_epoch']
 assert not hs['state']['persistence_enabled'] and not cs['state']['persistence_enabled']
 assert hs['state']['net_role']=='ROLE_Authority' and cs['state']['net_role']=='ROLE_AutonomousProxy'
 verdict['possession']={q['role']:sample(q) for q in (h,c)}
 log('BILATERAL_WRITER_AND_POSSESSION',**verdict['possession'])
 # Inactive native owner freezes the reset spawn before activation; grounding is evaluated after activation.
 def stationary_spawn(q,x):
  a=sample(q)
  return a if a and not a['active'] and abs(a['pos']['x']-x)<1 and abs(a['pos']['y'])<1 and abs(a['pos']['z']-180)<1 and all(abs(a['vel'][k])<1 for k in ('x','y','z')) and abs(a['half']-86)<.1 else None
 verdict['preactivation']=phase(lambda:dict(host=a,client=b) if (a:=stationary_spawn(h,80)) and (b:=stationary_spawn(c,280)) else None,15,'both inactive stationary at reset spawn')
 log('NP10_PREACTIVATION_STATIONARY',**verdict['preactivation'])
 cmd(h,'gp040_np10_activate')
 verdict['activation']=phase(lambda:next(iter(rows(h,'GP040_NP10_NATIVE_TEST_ACTIVATE ')),None),25,'native host activation')
 assert 'accepted=1' in verdict['activation']
 log('NP10_NATIVE_ACTIVATED',line=verdict['activation'])
 verdict['owner']=phase(lambda:next(iter(rows(h,'GP040_NP10_NATIVE_OBJECTS ')),None),60,'native object owner')
 assert 'objects=3' in verdict['owner']
 verdict['poiHost']=phase(lambda:next((l for l in rows(h,'GP040_AUTHORED_POI ') if 'role=authority body=5 points=2' in l),None),20,'host actual authored source')
 verdict['poiClient']=phase(lambda:next((l for l in rows(c,'GP040_AUTHORED_POI ') if 'role=autonomous body=5 points=2' in l),None),90,'client independent authored source')
 verdict['agreement']=phase(lambda:next((l for l in rows(h,'GP040_NP_AGREED ') if 'protocol=10' in l),None),60,'NP10 negotiated')
 log('NP10_AGREED',line=verdict['agreement'],owner=verdict['owner'])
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
 def objects(q):
  s=state(q)
  if not s:return None
  d=s['state']['dynamic2d'];items=[x for x in d.get('objects',[]) if not x.get('pawn')]
  if not d.get('active') or len(items)!=3:return None
  m={int(x['id']):x for x in items}
  if set(m)!={3,4,5}:return None
  if abs(m[3]['mass_kg']-40)>0.1 or abs(m[4]['mass_kg']-160)>0.1 or abs(m[5]['mass_kg']-60)>0.1:return None
  return dict(sequence=d['sequence'],objects=m,roots=d['actual_roots'])
 def observe():
  a=objects(h);b=objects(c)
  if a and b:return dict(host=a,client=b)
 verdict['first']=phase(observe,20,'bilateral actual native bodies')
 first=verdict['first']
 verdict['second']=phase(lambda:(o if (o:=observe()) and o['host']['sequence']>first['host']['sequence']+30 and o['client']['sequence']>first['client']['sequence']+30 else None),20,'advancing actual native body receipts')
 log('NP10_NATIVE_BODIES_OBSERVED',first=verdict['first'],second=verdict['second'])
 verdict['np']=rows(c,'J3_NP_DESERIALIZED ')[-10:]
 verdict['exact']=rows(c,'J3_EXACT_CONFIRMED ')[-10:]
 verdict['catalogue']={q['role']:rows(q,'GP040_CATCH_CATALOGUE ') for q in (h,c)}
 # Distinguish exact-equality optimization from real corrective replay; neither is fabricated.
 client_id=next(x['player_id'] for x in verdict['possession']['client']['roots'] if x['role']==2)
 own=next(x for x in verdict['first']['client']['roots'] if x['role']==2)['mover_cached_sync']['seed_own_id']
 def progress_evidence():
  faults()
  cl=native(c)
  admitted=rows(c,'GP040_AST_OWNER_GATE ')
  commits=[fields(l) for l in rows(c,'GP020D32_COMMIT ') if 'player_id='+str(client_id)+' ' in l and 'role=2 ' in l and 'seed_epoch=1 ' in l]
  ap=[v for v in commits if int(v.get('seed_frame','0'))>verdict['field']['alignedFrame']]
  live=[v for v in ap if v.get('resim')=='0']
  replay=[v for v in ap if v.get('resim')=='1']
  np=[fields(l) for l in rows(c,'J3_NP_DESERIALIZED ') if 'own='+str(own)+' ' in l]
  exact=rows(c,'J3_EXACT_CONFIRMED ')
  if not (len(live)>=60 and np and int(np[-1]['frame'])>verdict['field']['alignedFrame']+60 and any('admitted=1 reason=0' in l for l in admitted)):return None
  return dict(apLive=len(live),apReplay=len(replay),lastNative=live[-1],lastAuthority=np[-1],exact=exact,gate=admitted[-1])
 verdict['correction']=phase(progress_evidence,35,'live AP commits and owner gate')
 verdict['np']=rows(c,'J3_NP_DESERIALIZED ')[-10:]
 verdict['exact']=rows(c,'J3_EXACT_CONFIRMED ')
 verdict['rollback']=rows(c,'GP020_ROLLBACK ')[-30:]
 assert verdict['np'] and verdict['correction']['apLive']>=60
 assert verdict['exact'] or (verdict['correction']['apReplay']>0 and any('matched=1' in x for x in verdict['rollback'])),'missing exact AND corrective replay evidence'
 faults()
 # Reuse the repository's existing bounded targeted normal-key input
 # pattern (CP112); never activate/focus, never send global input.
 verdict['beforeGameplay']=phase(observe,10,'native owners before gameplay')
 q=c
 assert c_ready(q,state(q))
 hwnd=window(q)
 keys=set()
 def post(vk,down):
  assert q['proc'].poll() is None and window(q)==hwnd
  owner=W.DWORD();u.GetWindowThreadProcessId(hwnd,C.byref(owner))
  assert owner.value==q['proc'].pid
  scan=u.MapVirtualKeyW(vk,0)
  assert u.PostMessageW(hwnd,0x100 if down else 0x101,vk,1|(scan<<16)|(0 if down else (1<<30)|(1<<31)))
  if down:keys.add(vk)
  else:keys.discard(vk)
  log('KEY',role=q['role'],pid=owner.value,hwnd=int(hwnd),key=vk,down=down)
 markers=('GP040_NATIVE_CATCH_OFFER ','GP040_NATIVE_CATCH_MOTOR ','GP040_AST_MOVER_INPUT ','GP040_AST_BPC_INPUT ','GP040_AST_AUTH_INPUT ',
          'GP040_NATIVE_AP_PREPARE ','GP040_AST_AP_RELEASE_INTENT ','GP040_CATCH_TERMINAL ','GP040_NATIVE_FRONT_REFUSE ','GP040_CATCH_ABORT ','GP040_CATCH_VISUAL_CLEAR ','GP040_CATCH_REFUSE ','GP040_AST_MOVER_GROUND ',
          'GP040_AST_BPC_ENTRY ','GP040_CATCH_CAPTURE ')
 # Distinct setup: host stays stationary inside the previously accepted CP437 seam.
 # Only AP uses ordinary movement to the proven Body4 rising approach.
 start=sample(q);assert start and start['grounded'] and abs(start['pos']['x']-280.)<1.
 approach=[]
 try:
  post(ord('D'),True);end=time.monotonic()+3.
  while time.monotonic()<end:
   a=sample(q)
   if a:
    approach.append(a)
    # CP492: observed 535.97 at release, coast to624.89.
    # Account for the measured stopping distance with actual position,
    # not a new physics constraint or forced transform.
    if not a['grounded'] or a['pos']['x']>=432.:break
   time.sleep(.015)
 finally:
  for vk in tuple(keys):post(vk,False)
 verdict['approach']=approach
 before=phase(lambda:stopped(q),4,'AP stationary after normal approach')
 assert 505.<=before['pos']['x']<=575.,('body4 setup position',before['pos']['x'])
 log('BODY4_SETUP_STOPPED',sample=before)
 log('INPUT_READY',host_pid=h['proc'].pid,client_pid=c['proc'].pid,host=before)
 samples=[]
 try:
  # One real jump. Begin direction on the rising half, because AP
  # starts 40cm further out than the proven CP458 launch. Avoid repeated
  # ground-position setup attempts and retain the original Catch chooser.
  verdict['trigger']=before
  post(32,True);time.sleep(.12);post(32,False)
  end=time.monotonic()+.8
  rising=None
  while time.monotonic()<end:
   a=sample(q)
   if a:
    samples.append(a)
    if not a['grounded'] and a['vel']['z']>40. and a['pos']['z']>=180.:
     rising=a;break
   time.sleep(.015)
  if not rising:raise RuntimeError('stationary jump rising window not observed; no directional attempt')
  verdict['risingTrigger']=rising
  log('RISING_TRIGGER',sample=rising)
  post(ord('D'),True)
  end=time.monotonic()+.65
  while time.monotonic()<end:
   a=sample(q)
   if a:
    samples.append(a)
    if a['grounded']:break
   offer=next((l for l in rows(h,'GP040_NATIVE_CATCH_OFFER ') if 'body=4 ' in l),None)
   if offer:break
   time.sleep(.015)
 finally:
  for vk in tuple(keys):post(vk,False)
 verdict['inputSamples']=samples
 # Only request mutation on a fresh legitimate seam owner and a distinct
 # actual Body4 Attached action, not the refused CP470 Mantle request.
 def attached():
  ha=next((l for l in reversed(rows(h,'GP040_CATCH_VISUAL ')) if 'role=3 ' in l and 'phase=1 ' in l and 'sequence=1 ' in l),None)
  ca=next((l for l in reversed(rows(c,'GP040_CATCH_VISUAL ')) if 'role=2 ' in l and 'phase=1 ' in l and 'sequence=1 ' in l),None)
  offer=next((l for l in rows(h,'GP040_NATIVE_CATCH_OFFER ') if 'body=4 ' in l),None)
  if rows(h,'GP040_CATCH_ABORT ') or rows(h,'GP040_CATCH_TERMINAL '):raise RuntimeError('action ended before authorized mutation')
  return dict(host=ha,client=ca,offer=offer) if ha and ca and offer else None
 verdict['attached']=phase(attached,4,'actual Body4 bilateral Attached')
 gate=sample(h)
 assert gate and gate['grounded'] and abs(gate['pos']['x'])+30.+1.<120. and abs(gate['vel']['x'])<=3. and abs(gate['pos']['z']-116.)<2.,'actual removal requester outside admitted seam; NO REQUEST'
 verdict['removalGate']=gate
 verdict['beforeTX2']=phase(observe,2,'actual native objects before active cutover')
 assert not rows(h,'GP040_CATCH_ABORT ') and not rows(h,'GP040_CATCH_TERMINAL ')
 log('AUTHORIZED_ACTIVE_FAR_TX2',attached=verdict['attached'],gate=gate)
 # One new operation in this independently initialized run; denied is terminal.
 cmd(h,'gp040_np10_remove')
 verdict['removal']=phase(lambda:next((l for l in rows(h,'J3_SERVER_REMOVAL ') if 'local=1 tx=1 ' in l and 'status=5 request=1' in l),None),20,'authenticated pending mutation')
 assert any('accepted=1' in l for l in rows(h,'GP040_NP10_NATIVE_TEST_REMOVE '))
 req_tick=int(fields(verdict['removal'])['tick']);attached_tick=int(fields(verdict['attached']['host'])['tick'])
 assert attached_tick<=req_tick
 deadline=time.monotonic()+240
 def field2():
  hl=native(h);cl=native(c)
  installed=re.search(r'J3_SERVER_CLIENT_INSTALLED player='+str(client_id)+r' tx=2 ',hl)
  aligned=re.search(r'J3_CUTOVER_NP_ALIGNED tx=2 frame=(\d+)',cl)
  hd=re.search(r'J3_SERVER_CONTENT tx=2 digest=([0-9a-f]{64})',hl)
  cd=re.search(r'J3_CLIENT_CONTENT tx=2 digest=([0-9a-f]{64})',cl)
  interactive=re.search(r'J3_AUTHORITY_RECEIPT player='+str(client_id)+r' [^\r\n]*tx=2[^\r\n]*interactive=1',hl)
  if not (installed and aligned and hd and cd and interactive):return None
  assert hd[1]==cd[1] and hd[1]!=verdict['field']['digest']
  return dict(digest=hd[1],alignedFrame=int(aligned[1]),installed=installed[0],interactive=interactive[0])
 verdict['tx2']=phase(field2,max(0,deadline-time.monotonic()),'TX2 bilateral cutover')
 log('NP10_TX2_ALIGNED',**verdict['tx2'])
 verdict['postCutover']=phase(lambda:next((l for l in reversed(rows(c,'GP020D32_COMMIT ')) if 'player_id='+str(client_id)+' ' in l and 'role=2 ' in l and 'resim=0 ' in l and int(fields(l).get('seed_frame','0'))>verdict['tx2']['alignedFrame']+10),None),20,'AP forward after real TX2')
 verdict['afterTX2']=phase(observe,5,'native objects after actual TX2')
 for peer in roles:
  raw=native(peer)
  verdict.setdefault('cutover',{})[peer['role']]=[l for l in raw.splitlines() if any(k in l for k in ('GRIP_CUTOVER','TRAVERSAL_CUTOVER','GP040_CATCH_ABORT ','GP040_CATCH_TERMINAL ','GP040_AST_AP_STEP ','GP040_CATCH_VISUAL ','GP040_NATIVE_CATCH_MOTOR ','J3_CUTOVER_NP_ALIGNED tx=2','J3_SERVER_REMOVAL '))][-250:]
 verdict['gameplay']={peer['role']:{m:rows(peer,m)[-100:] for m in markers} for peer in roles}
 status='ACTIVE_FAR_TX2_OBSERVED_REVIEW_REQUIRED'
 log('ACTIVE_FAR_TX2_EVIDENCE',tx2=verdict['tx2'],removal=verdict['removal'])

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
 result['manualGameplay']='One bounded normal-input attempt; no full gameplay acceptance without reviewed evidence.'
 (out/'runtime-result.json').write_text(json.dumps(result,indent=2))
 print('RUNTIME_RESULT',str(out/'runtime-result.json'),status,reason,result['slotReleased'],flush=True)
 if not(status=='ACTIVE_FAR_TX2_OBSERVED_REVIEW_REQUIRED' and result['slotReleased'] and result['protectedSavesUnchanged'] and result['inputsUnchanged'] and all(v['exit']==0 and not v['faults'] for v in result['roles'].values())):sys.exit(2)
