"""CP31 actual R3 dormant host/AP checkpoint transfer, no gameplay or NP admission."""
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
 cmd="$p=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Kingdom|Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\\.exe$|^link\\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance' -and $_.CommandLine -notmatch 'D:/K8C/Analysis/Test-Production31.ps1' -and $_.CommandLine -notmatch 'D:/K8C/Analysis/Test-Production49.ps1')}); Write-Output $p.Count"
 return int(subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',cmd],text=True,timeout=25).strip())
assert len(sys.argv)==6 and sys.argv[1]=='128' # R02 only after confirmed DX12 startup crash
side=int(sys.argv[1]);mode='vault5';vertical=False;hostOrigin=False
source=sys.argv[2];pinfile=P(sys.argv[3]);buildLog=P(sys.argv[4]);rigSHA=sys.argv[5].lower()
assert re.fullmatch(r'[0-9a-f]{40}',source) and re.fullmatch(r'[0-9a-f]{64}',rigSHA)
assert pinfile.is_absolute() and buildLog.is_absolute()
package=P(r'D:/0 Sirro/Reports/GP-040-A')
DLL=p/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll';GAME=p/'Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll'
pins=readjson(pinfile)
assert pins['exit']==0 and (pins.get('commit')==source or pins.get('source')==source or (pins.get('source')=='CP861' and source=='81964ce5a40662020a03b9b85678868f48464a5c')),'verified MAIN commit must be recorded in final pins'
for rel,expected in {'Private/Physics2D/PWGv3PlanarMode.cpp':'3022b5dc8816cab648de979054fe0ac69fd6b2f0','Private/Physics2D/PWGv3PlanarMode.h':'5ddb9a5372ca17c3635e6b12026a1b87dc525de9','Public/Traversal/NativeAstBlueprintBridge.h':'f95eacc33adf7d00cb6307c6a786bd05b6405ef8'}.items():
 assert pins['blobs'].get(rel)==expected,('B2 integration not pinned',rel)
assert 'Private/Traversal/NativeAstBlueprintBridge.cpp' in pins['blobs']
bridgeSource=(p/'Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Traversal/NativeAstBlueprintBridge.cpp').read_text(encoding='utf-8-sig')
assert 'ScheduleOriginalAstLedgeInput(APawn& Pawn)' in bridgeSource and 'ScheduledLedgeIngress==Parkour' in bridgeSource,'missing CP21 bridge'
for k,v in pins['blobs'].items():
 data=(p/'Plugins/AST_PWGv3/Source/AST_PWGv3'/k).read_bytes()
 assert hashlib.sha1(b'blob '+str(len(data)).encode()+b'\0'+data).hexdigest()==v,k
currentPins={x.relative_to(p).as_posix():sha(x) for x in (p/'Plugins/AST_PWGv3/Source/AST_PWGv3').rglob('*') if x.is_file()}
currentPins.update({x.relative_to(p).as_posix():sha(x) for x in (DLL,GAME,p/'Plugins/AST_PWGv3/AST_PWGv3.uplugin')})
rig=p/'Plugins/AST_ParkourSystem/Content/Character/Animation/Rigs/CR_ParkourIK.uasset'
assert sha(rig)==rigSHA,'original rig does not match final candidate'
currentPins[rig.relative_to(p).as_posix()]=rigSHA
for row in readjson(package/'CP06-assets.json'):
 a=p/'Plugins/AST_ParkourSystem/Content'/row['asset']
 assert sha(a).lower()==pins.get('beamAssets',{}).get(a.relative_to(p).as_posix(),row['sha256']).lower()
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
assert sha(buildLog)==pins['logSHA256'] and b'Result: Succeeded' in buildLog.read_bytes()
# Explicit scheduler reservation extends through completed rollback, not just
# the presence/absence of a game process. Prove before writing run roots.
import runpy
slot=runpy.run_path(str(P(__file__).parent/'mp103-release-gate.py'))
releaseProof=slot['require_release']()
guard();assert census()==0,'UE/BUILD slot not free'
backup=package/'CP440'/'protected-save-preimage'
for rel,digest in candidate['protectedSaveFingerprint'].items():
 target=backup/rel
 if not target.exists():
  target.parent.mkdir(parents=True,exist_ok=True)
  shutil.copy2(p/rel,target)
 assert sha(target)==digest,rel
print('PROTECTED SAVE BACKUP VERIFIED',flush=True)
run='20261211-GP050-D1-'+str(side)+'-'+source[:12]+'-R3-PAIR-A';out=P(__file__).parent/run;out.mkdir(exist_ok=False)
(out/'physical-inputs.json').write_text(json.dumps(currentPins,indent=2))
(out/'MP-103-release.json').write_text(json.dumps(releaseProof,indent=2))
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
 for q in roles:
  assert q['proc'].poll() is None,'UE exited: '+q['role']
  raw=native(q)
  assert 'DXGI_ERROR_DEVICE_REMOVED' not in raw and 'GPU crash detected:' not in raw,'startup renderer device lost: '+q['role']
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
 # Isolated launch option, no persistent engine/project/config change.
 assert args.count('-d3d12')==1
 args[args.index('-d3d12')]='-d3d11'
 args[1]=str(p/'AST_V1_18.uproject');args[2]=manifest['identity']['map']+'?listen' if role=='host' else '127.0.0.1:17785'
 args+=['-notraceserver','-MULTIHOME=127.0.0.1','-Port=17785','-ResX=880','-ResY=540','-WinY=40','-WinX='+('10' if role=='host' else '920'),]
 args+=['-PWGv3GP050Tool','-PWGv3GP050Product','-PWGv3GP040FieldPerf','-PWGv3GP040CapabilityMetrics','-PWGv3GP040GroundWitness','-PWGv3GP040GroundMotor','-PWGv3GP040CatchMotor','-PWGv3GP040CatchPresentation','-PWGv3GP040Capture','-PWGv3GP040CatchIngress','-PWGv3GP040NativeAstInput','-PWGv3GP040NativeAstVisual','-PWGv3GP040NativeAstDrop','-PWGv3GP040TraversalNP','-PWGv3GP040NP9NativeTest','-PWGv3GP040CatchFixture','-PWGv3GP040CatchFixtureAP','-PWGv3GP040VaultRun','-PWGv3J1Terrain','-PWGv3J1WorldId=17','-PWGv3J1FloorBottom=2','-PWGv3J1FloorThickness=1','-PWGv3J1RemovalHalfCells=12','-PWGv3J3TerrainMP','-PWGv3J3PhaseTrace','-PWGv3GP031ScaledSide='+str(side)]

 for option in ('-PWGv3GP040VaultRun','-PWGv3GP040CatchFixture','-PWGv3GP040CatchFixtureAP'):
  args.remove(option)
 args+=['-PWGv3GP040RigWitness','-PWGv3GP040IKTrace','-PWGv3GP050R3PairDormant']
 if vertical:
  args.remove('-PWGv3GP040VaultRun');args+=['-PWGv3GP040VerticalRun','-PWGv3GP040VerticalRunFixture']
  if mode=='vertical-free':args.append('-PWGv3GP040CatchFixtureFree')
 assert not any(a.startswith(('-PWGv3J3AttachedPilot','-PWGv3GP031SupportAudit','-PWGv3GP031Metrics','-PWGv3GP031F5Root=','-PWGv3INTTerrainCatchPilot','-PWGv3GP031Style','-PWGv3GP031Showcase','-PWGv3GP031DiagnosticScene')) for a in args)
 if role=='host':
  wal=P('D:/PWGT')/run/'F5-Isolated'
  safe(wal);assert not wal.exists()
  (wal/'TerrainJournal').mkdir(parents=True)
  archived=P('D:/PWGT/20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-K/F5-Isolated/TerrainJournal')
  recordSHA=['e6e631d2acc47a81a1322d4a197a7a1ebe49b5d23064b44b8d3826db510b5e4d','86cf7b5e37944f82626940cf8d5012f19e74c1e93261e17473be6f985706cd26','324fe38fab06eed76ce83b9cc86cd866af52b7547f7b6e661aa24d9dc69f134b','0a1c7cd4fdc0bd52f5b32d24b59239d34d6a561b4a5df32c6150eb2eac013294']
  oldSession='bc58a9084c99192d99f8bda6f741cd69'
  evidence=readjson(P(__file__).parent/'20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-K/host-ready.json')
  assert evidence['state']['state']['session_id']==oldSession
  before={}
  for n in range(1,5):
   assert sha(archived/(str(n)+'.record'))==recordSHA[n-1]
   for suffix in ('.record','.commit','.manifest'):
    f=archived/(str(n)+suffix);safe(f);before[f.name]=sha(f)
    dst=wal/'TerrainJournal'/f.name;shutil.copy2(f,dst);assert sha(dst)==before[f.name]
  (out/'archive-preimage.json').write_text(json.dumps(before,indent=2))
  spec=P(__file__).parent/'CP26-Startup-182-30359/trusted-startup-spec.txt'
  startup=spec.read_text().strip()
  assert startup.split(',')[:6]==['R3V1','1','1','5497','3',oldSession]
  assert bytes.fromhex(startup.split(',')[6])==(archived/'4.manifest').read_bytes()
  args+=['-PWGv3D2Pilot','-PWGv3GP031F5Root='+str(wal),'-PWGv3GP050R3Dormant='+startup]
 else:
  spec=P(__file__).parent/'CP26-Startup-182-30359/trusted-startup-spec.txt'
  startup=spec.read_text().strip()
  assert startup.split(',')[:6]==['R3V1','1','1','5497','3','bc58a9084c99192d99f8bda6f741cd69']
  assert hashlib.sha256(bytes.fromhex(startup.split(',')[6])).hexdigest()=='4c3582961b833a071545b0f314575bb31a047d2f5c1d262fcb67ff8038c59337'
  args+=['-PWGv3CombatRigSlicedStartup','-PWGv3CombatPrewarmPilot','-PWGv3GP050R3Client='+startup]
  assert not any(a.startswith('-PWGv3GP031F5Root=') for a in args)
 args+=['-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=512,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0']
 assert args[1]==str(p/'AST_V1_18.uproject')
 (rr/'launch.json').write_text(json.dumps(args,indent=2))
 # Re-read complete immutable rollback and ensure only our exact already
 # launched UE process is present immediately before each native launch.
 proof=slot['require_release']([q['proc'].pid for q in roles])
 assert proof['evidenceSHA256']==releaseProof['evidenceSHA256'],'rollback proof changed'
 (out/(role+'-launch-release.json')).write_text(json.dumps(proof,indent=2))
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

# Existing CP522 ordinary background input, only verified owned test windows.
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
 # Safe ordinary fresh reset spawns on intact left platform, outside old hole.
 spawn=-400;spawnZ=126
 cmd(h,'reset',seed=847,x=spawn,z=spawnZ,scenario='GP010A_Control')
 hs=writer(h);cs=writer(c)
 assert hs['player_id']!=cs['player_id'] and hs['ready_epoch']==cs['ready_epoch']
 assert not hs['state']['persistence_enabled'] and not cs['state']['persistence_enabled']
 assert hs['state']['net_role']=='ROLE_Authority' and cs['state']['net_role']=='ROLE_AutonomousProxy'
 verdict['possession']={q['role']:sample(q) for q in (h,c)}
 nativeIds=runpy.run_path(str(P(__file__).parent/'I1-native-identity.py'))
 verdict['nativeBindings']=nativeIds['bind'](verdict['possession'],hs,cs)
 def stationary(q,x):
  a=sample(q)
  return a if a and not a['active'] and abs(a['pos']['x']-x)<1 and abs(a['pos']['z']-spawnZ)<1 and all(abs(a['vel'][k])<1 for k in ('x','y','z')) and abs(a['half']-86)<.1 else None
 verdict['preactivation']=phase(lambda:dict(host=a,client=b) if (a:=stationary(h,spawn)) and (b:=stationary(c,spawn+200)) else None,15,'inactive real spawns')
 cmd(h,'gp040_np9_activate')
 verdict['activate']=wait_row(h,'GP040_NP9_NATIVE_TEST_ACTIVATE ',lambda v:v.get('accepted')=='1',25)
 verdict['queued']=wait_row(h,'GP050_R3_OPEN_QUEUED ',lambda v:v.get('tx')=='4' and v.get('field_epoch')=='1' and v.get('archived_epoch')=='1' and v.get('fresh_epoch')=='2',30)
 q=fields(verdict['queued']);assert int(q['native_base'])-int(q['native_now'])==1800 and int(q['domain_base'])==5498
 verdict['recovered']=wait_row(h,'GP050_R3_ARCHIVE_VERIFIED ',lambda v:v.get('tx')=='4' and v.get('tick')=='5497' and v.get('request_high')=='3',30)
 verdict['installed']=wait_row(h,'GP050_R3_NATIVE_DORMANT_INSTALLED ',lambda v:v.get('tx')=='4' and v.get('epoch')=='2' and v.get('native_base')==q['native_base'],30)
 verdict['viewport']=wait_row(h,'J2_VIEWPORT_OBSERVED ',lambda v:v.get('tx')=='4' and v.get('result')=='1',30)
 verdict['offer']=wait_row(h,'GP050_R3_OFFER ',lambda v:v.get('tx')=='4' and v.get('native_base')==q['native_base'],10)
 verdict['apArm']=wait_row(c,'GP050_R3_CLIENT_ARMED ',lambda v:v.get('tx')=='4' and v.get('fresh_epoch')=='2' and v.get('field_epoch')=='1' and v.get('native_base')==q['native_base'],10)
 verdict['apViewport']=wait_row(c,'J2_VIEWPORT_OBSERVED ',lambda v:v.get('tx')=='4' and v.get('result')=='1',30)
 verdict['apWitness']=wait_row(c,'GP050_R3_AP_DORMANT_WITNESS ',lambda v:v.get('tx')=='4' and v.get('native_base')==q['native_base'] and v.get('fresh_epoch')=='2' and v.get('viewport')=='1' and v.get('gameplay')=='0',8)
 verdict['apReport']=wait_row(h,'GP050_R3_AP_DORMANT_REPORTED ',lambda v:v.get('tx')=='4' and v.get('serial')=='1' and v.get('native_base')==q['native_base'],8)
 verdict['pairWitness']=wait_row(h,'GP050_R3_PAIR_DORMANT_WITNESS ',lambda v:v.get('tx')=='4' and v.get('native')==q['native_base'] and v.get('fresh_epoch')=='2' and v.get('ap_report')=='1' and v.get('steps')=='0' and v.get('gameplay')=='0',45)
 verdict['hostWitness']=wait_row(h,'GP050_R3_HOST_DORMANT_WITNESS ',lambda v:v.get('tx')=='4' and v.get('native')==q['native_base'] and v.get('steps')=='0' and v.get('roster')=='2' and v.get('viewport')=='1' and v.get('ap_install')=='0' and v.get('gameplay')=='0',5)
 sent=[fields(x) for x in rows(h,'GP050_R3_PART_SENT ')]
 recv=[fields(x) for x in rows(c,'GP050_R3_PART_RECEIVED ')]
 assert sent and sent==recv and [int(x['part']) for x in sent]==list(range(len(sent))) and all(x['tx']=='4' for x in sent)
 verdict['parts']=sent
 for role,key in [('host','viewport'),('client','apViewport')]:
  f=P(verdict[key].split(' file=',1)[1]);raw=shared(f)
  assert raw.startswith(b'P6') and len(raw)>=880*540*3
  verdict[role+'Pixels']={'sha256':hashlib.sha256(raw).hexdigest(),'bytes':len(raw)}
  (out/(role+'-viewport.ppm')).write_bytes(raw)
 for rr in (h,c):
  for bad in ('GP050_R3_DORMANT_DENY ','GP050_F5_PUBLISHED ','GP050_D5_SUCCESS ','J3_AUTHORITY_RECEIPT ','J3_CUTOVER_NP_ALIGNED ','J3_CLIENT_INSTALLED '):
   assert not rows(rr,bad),(rr['role'],bad)
 faults()
 assert not rows(h,'GP050_R3_DORMANT_DENY ') and not rows(h,'GP050_F5_PUBLISHED ') and not rows(h,'GP050_D5_SUCCESS ')
 assert not rows(h,'J3_AUTHORITY_RECEIPT ') and not rows(c,'J3_CUTOVER_NP_ALIGNED ')
 verdict['postDormant']=phase(lambda:dict(host=a,client=b) if (a:=stationary(h,spawn)) and (b:=stationary(c,spawn+200)) else None,8,'still dormant')
 wal=P('D:/PWGT')/run/'F5-Isolated'/'TerrainJournal'
 before=readjson(out/'archive-preimage.json')
 assert set(f.name for f in wal.iterdir())==set(before)|{'.writer.lock'}
 assert all(sha(wal/name)==digest for name,digest in before.items())
 verdict['archiveUnchanged']=True
 status='R3_PAIR_DORMANT_SCOPED'

except Exception as e:
 reason=str(e);status='FAIL_RUNTIME' if roles else 'NOT_RUN';log('STOP',reason=reason);print(traceback.format_exc(),flush=True)
finally:
 if 'provenanceOffset' in globals() and 'c' in globals():
  verdict['provenance']=provenance()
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
 if (out/'archive-preimage.json').exists():
  wal=P('D:/PWGT')/run/'F5-Isolated'/'TerrainJournal';before=readjson(out/'archive-preimage.json')
 if 'wal' in globals() and 'before' in globals() and result['slotReleased']:
  result['archivePostCloseUnchanged']=set(f.name for f in wal.iterdir())==set(before)|{'.writer.lock'} and all(sha(wal/name)==digest for name,digest in before.items())
  if not result['archivePostCloseUnchanged']:status=result['status']='FAIL_RUNTIME';result['reason']='post-close WAL mismatch'
 result['protectedSavesUnchanged']={x.relative_to(p).as_posix():sha(x) for k in ('Saved/SaveGames','Saved/PWGv3Persistence') for x in (p/k).rglob('*') if x.is_file()}==candidate['protectedSaveFingerprint']
 result['inputsUnchanged']=all(sha(p/k)==v for k,v in candidate['candidateInputs'].items())
 result['manualGameplay']='R3 host/AP dormant actual UE viewports, native roster and exact host NP callback; no NP admission, gameplay or mutation.'
 (out/'runtime-result.json').write_text(json.dumps(result,indent=2))
 print('RUNTIME_RESULT',str(out/'runtime-result.json'),status,reason,result['slotReleased'],flush=True)
 if not(status=='R3_PAIR_DORMANT_SCOPED' and result['slotReleased'] and result['protectedSavesUnchanged'] and result['inputsUnchanged'] and all(v['exit']==0 and not v['faults'] for v in result['roles'].values())):sys.exit(2)