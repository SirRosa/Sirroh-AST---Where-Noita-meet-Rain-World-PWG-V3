import pathlib,hashlib,json,shutil,os,stat,subprocess,datetime,sys,traceback,zipfile,time
p=pathlib.Path(r'D:\PWG');r=pathlib.Path(r'D:\PWGT\RIG-SP-READY-10')
src=pathlib.Path(r'D:\PWGT\CP116-NATIVE-INPUTS-04');old=pathlib.Path(r'D:\PWGT\H4-CP07-BUILD-06')
def sha(f):
 with f.open('rb') as s:return hashlib.file_digest(s,'sha256').hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
def safe(f):
 assert not f.is_symlink() and not (f.exists() and f.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT),str(f)
def stamp():return datetime.datetime.now().astimezone().isoformat()
def state(s,**kw):
 x=dict(state=s,time=stamp(),**kw);(r/'transaction.json').write_text(json.dumps(x,indent=2),encoding='utf-8');print(json.dumps(x),flush=True)
def inventory(root):
 out={}
 for f in root.rglob('*'):
  safe(f)
  if f.is_file():out[f.relative_to(root).as_posix()]=[f.stat().st_size,sha(f)]
 return out
def census():
 cmd="$p=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\.exe$|^link\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance')}); Write-Output $p.Count"
 return int(subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',cmd],text=True,timeout=25).strip())
def saves():return inventory(p/'Saved/SaveGames')
previous=pathlib.Path(r'D:\PWGT\RIG-SP-RENAME-08')
assert not (r/'transaction.json').exists()
assert census()==0;free=shutil.disk_usage(p).free;assert free>=40*1024**3
assert sha(previous/'transaction.json')=='c3879d5d0cdf62abf5c7fdeac8806215513fb4531270a58f3d01bb5a5c0f0e2a'
receipt=json.loads((previous/'transaction.json').read_text(encoding='utf-8'))
assert receipt['state']=='RESTORED_SLOT_RELEASED' and receipt['exit']==0 and receipt['processes']==0
assert sha(previous/'rollback-manifest.json')=='25c6e07d94d9ec65d0b32e7dc902e60c7aeafd8209e726ab536b600c82c76caf'
prior=json.loads((previous/'rollback-manifest.json').read_text(encoding='utf-8'))
stage=previous/'Stage-v2';files=prior['files'];dirs=set(prior['dirs'])
assert len(files)==97 and sum(x['before']!='ABSENT' for x in files)==7
safe(p);safe(r);safe(stage)
for x in files:
 rel=x['path'];f=p/rel;b=stage/rel
 assert rel.startswith('Plugins/AST_PWGv3/Source/') and '..' not in pathlib.PurePosixPath(rel).parts
 safe(f);safe(b);assert f.resolve().is_relative_to(p)
 for q in f.parents:
  if q==p:break
  safe(q)
 assert b.is_file() and sha(b)==x['afterSHA256'] and b.stat().st_size==x['afterBytes'] and blob(b.read_bytes())==x['afterBlob'],rel
 if x['before']=='ABSENT':assert not f.exists(),rel
 else:
  assert f.is_file() and sha(f)==x['beforeSHA256'] and f.stat().st_size==x['beforeBytes'] and blob(f.read_bytes())==x['before'],rel
  dst=r/'Preimage'/rel;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(f,dst);assert sha(dst)==x['beforeSHA256']
preflight=pathlib.Path(r'D:\PWGT\RIG-SP-PREFLIGHT-06')
dllrel='Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll'
dll=p/dllrel;modules=dll.parent/'UnrealEditor.modules'
baseline='967cab2bcc03f19e6dae6610a9c744b8f9de867272020406e92cb61bf3f24758'
newsha='9bfea6038d9118f7ea153ac44d91323d9daf436631392e1579248e8b26bdcb79'
modsha='6fb0ebfe9e93f1872544c462bc0c91665d9dd617ac5618421756818f637b1685'
newdll=previous/'Candidate'/dll.name;newmodules=previous/'Candidate'/modules.name
assert sha(dll)==baseline and sha(newdll)==newsha and newdll.stat().st_size==2891264
assert sha(modules)==sha(newmodules)==modsha
assert receipt['candidate']['dllSHA256']==newsha and receipt['candidate']['modulesSHA256']==modsha
launch_manifest=json.loads((preflight/'standalone-launch-manifest.json').read_text(encoding='utf-8'))
assert sha(preflight/'standalone-launch-manifest.json')=='7bb2eb7a10b90c7d7cbc11b6bfda8486a13f9e4fc0b6f0e01c083eb0cf050cfa'
for row in launch_manifest['files']:
 f=pathlib.Path(row['path']);safe(f);assert f.stat().st_size==row['bytes'] and sha(f)==row['sha256'],row['path']
for x in files:
 f=stage/x['path'];x['afterSHA256']=sha(f);x['afterBytes']=f.stat().st_size;x['afterBlob']=blob(f.read_bytes())
protected=prior['protected'];assert len(protected)==20
for x in protected:assert sha(p/x['path'])==x['sha256'],x['path']
mapfile=p/'Plugins/AST_PWGv3/Content/Maps/L_PWGv3_Sandbox.umap';maphash=sha(mapfile);assert maphash==prior['mapSHA256']
savebefore=saves();assert len(savebefore)==2
assert len([x for x in protected if x['path']==dllrel and x['sha256']==baseline])==1
backup=r/'RollbackTrees';discard=r/'WorkingTrees';assert not backup.exists() and not discard.exists()
trees=prior['trees'];assert len(trees)==12
allroots=[p]+[q for q in (p/'Plugins').iterdir() if q.is_dir()]
actualtrees=[(q/n).relative_to(p).as_posix() for q in allroots for n in ('Binaries','Intermediate') if (q/n).exists()]
absent=[(q/n).relative_to(p).as_posix() for q in allroots for n in ('Binaries','Intermediate') if not (q/n).exists()]
assert set(actualtrees)==set(trees) and set(absent)==set(prior['absent'])
for name in trees:assert (p/name).is_dir();safe(p/name)
orig={};moved=[];overlaid=[];rc=None;candidate=None;failure=None;runpath=None;runparents=[];runtime_result={'status':'NOT_RUN','F9':0,'exit':None}
def rollback():
 if census()!=0:
  for _ in range(10):
   time.sleep(2)
   if census()==0:break
  else:raise RuntimeError('UE/BUILD still active; preserve rollback trees')
 if runpath is not None and runpath.exists():
  dest=r/'disposable-run';assert not dest.exists();safe(runpath);runpath.rename(dest)
  assert not runpath.exists()
  for q in runparents:
   if q.is_dir() and not any(q.iterdir()):q.rmdir()
 for x in reversed(overlaid):
  dst=p/x['path']
  if x['before']=='ABSENT':
   if dst.exists():
    assert sha(dst)==x['afterSHA256'],str(dst);dst.unlink()
  else:shutil.copy2(r/'Preimage'/x['path'],dst);assert sha(dst)==x['beforeSHA256']
 for name in sorted(dirs,key=lambda x:len(pathlib.PurePosixPath(x).parts),reverse=True):
  q=p/name
  if q.is_dir() and not any(q.iterdir()):q.rmdir()
 for name in reversed(moved):
  dest=p/name;source=backup/name;assert source.is_dir()
  if dest.exists():
   target=discard/name;target.parent.mkdir(parents=True,exist_ok=True);assert not target.exists();dest.rename(target)
  source.rename(dest);assert inventory(dest)==orig[name],name
 for name in absent:
  dest=p/name
  if dest.exists():
   target=discard/name;target.parent.mkdir(parents=True,exist_ok=True);assert not target.exists();dest.rename(target)
 for x in protected:assert sha(p/x['path'])==x['sha256'],x['path']
 assert sha(mapfile)==maphash and saves()==savebefore
 for row in launch_manifest['files']:
  f=pathlib.Path(row['path']);assert sha(f)==row['sha256'],row['path']
 for x in files:assert not (p/x['path']).exists() if x['before']=='ABSENT' else sha(p/x['path'])==x['beforeSHA256'],x['path']
 assert all(not (p/n).exists() for n in absent)
 assert census()==0
 return dict(trees=len(moved),source=len(overlaid),protected=len(protected),saves=len(savebefore),dllSHA256=sha(p/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll'),processes=0,mapSHA256=maphash)
import ctypes as C, ctypes.wintypes as W, msvcrt, re, uuid, math
def runtime_once(dllhash):
 # Called only by the owning build transaction after successful new DLL.
 global runpath, runparents, runtime_result
 assert dllhash not in ('420cc78f746f8059440cdf1ea46ee332ea94ce73875dd471239897887767d4b5','967cab2bcc03f19e6dae6610a9c744b8f9de867272020406e92cb61bf3f24758')
 assert census()==0
 manifest=json.loads((preflight/'standalone-launch-manifest.json').read_text(encoding='utf-8'))
 assert sha(preflight/'standalone-launch-manifest.json')=='7bb2eb7a10b90c7d7cbc11b6bfda8486a13f9e4fc0b6f0e01c083eb0cf050cfa'
 for row in manifest['files']:
  f=pathlib.Path(row['path']);safe(f);assert f.stat().st_size==row['bytes'] and sha(f)==row['sha256'],row['path']
 run='20261204-RIG-SP10-'+uuid.uuid4().hex[:8];nonce=uuid.uuid4().hex
 runpath=p/'Saved/ChatGPT/PWGv3/GP-010'/run
 root=runpath/'GP-010-B/roles/standalone/1';bridge=root/'bridge';private=root/'d2-private';save=root/'Saved/SaveGames';log=root/'UE.log'
 for f in (runpath,*runpath.parents):safe(f)
 assert not runpath.exists()
 runparents=[q for q in runpath.parents if not q.exists()]
 save.mkdir(parents=True);bridge.mkdir();private.mkdir()
 # Same private writer ACL contract, scoped solely to new run.
 sid=subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command','[Security.Principal.WindowsIdentity]::GetCurrent().User.Value'],text=True,timeout=10).strip()
 assert re.fullmatch(r'S-\d(-\d+)+',sid)
 subprocess.run(['icacls',str(private),'/inheritance:r','/grant:r',f'*{sid}:(OI)(CI)F','*S-1-5-18:(OI)(CI)F'],check=True,capture_output=True,timeout=15)
 acl=subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',"$a=Get-Acl -LiteralPath '"+str(private)+"';if(!$a.AreAccessRulesProtected){exit 7};$a.Access|ForEach-Object{$_.IdentityReference.Translate([Security.Principal.SecurityIdentifier]).Value}"],text=True,timeout=15).split()
 assert set(acl)=={sid,'S-1-5-18'}
 commit='d7749b86a3e9bf8fa67813da8ccf562a968206d0'
 substitutions={'{ROLE_ROOT}':str(root),'{FRESH_RUN_ID}':run,'{FRESH_NONCE}':nonce,'{NEW_SOURCE_COMMIT}':commit,'{NEW_DLL_SHA256}':dllhash}
 args=[]
 for arg in manifest['launch']['argv']:
  for k,v in substitutions.items():arg=arg.replace(k,v)
  args.append(arg)
 assert all('{' not in a and '}' not in a for a in args)
 assert not any(b.lower() in a.lower() for a in args for b in manifest['launch']['forbidden'])
 assert pathlib.Path(args[0]).is_file() and census()==0
 (r/'launch.json').write_text(json.dumps(args,indent=2),encoding='utf-8')
 k=C.WinDLL('kernel32',use_last_error=True);u=C.WinDLL('user32',use_last_error=True)
 k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE];k.CreateFileW.restype=W.HANDLE
 k.CloseHandle.argtypes=[W.HANDLE];k.CloseHandle.restype=W.BOOL
 u.GetWindowThreadProcessId.argtypes=[W.HWND,C.POINTER(W.DWORD)]
 u.PostMessageW.argtypes=[W.HWND,W.UINT,W.WPARAM,W.LPARAM];u.PostMessageW.restype=W.BOOL
 u.IsWindowVisible.argtypes=[W.HWND];u.IsWindowVisible.restype=W.BOOL
 u.GetWindowTextW.argtypes=[W.HWND,W.LPWSTR,C.c_int]
 u.MapVirtualKeyW.argtypes=[W.UINT,W.UINT];u.MapVirtualKeyW.restype=W.UINT
 CB=C.WINFUNCTYPE(W.BOOL,W.HWND,W.LPARAM)
 def windows():
  out=[]
  @CB
  def cb(hwnd,lparam):
   pid=W.DWORD();u.GetWindowThreadProcessId(hwnd,C.byref(pid))
   if pid.value==ue.pid and u.IsWindowVisible(hwnd):
    t=C.create_unicode_buffer(512);u.GetWindowTextW(hwnd,t,512)
    if t.value:out.append((hwnd,t.value))
   return True
  u.EnumWindows(cb,0);return out
 def read_shared(path):
  h=k.CreateFileW(str(path),0x80000000,7,None,3,0x08000000,None)
  if h==C.c_void_p(-1).value:raise OSError(C.get_last_error(),'CreateFileW')
  try:fd=msvcrt.open_osfhandle(h,os.O_RDONLY|os.O_BINARY)
  except BaseException:k.CloseHandle(h);raise
  with os.fdopen(fd,'rb') as f:return f.read()
 def readjson(path):return json.loads(read_shared(path))
 def native():
  try:return read_shared(log).decode('utf-8',errors='replace')
  except OSError:return ''
 def ident(s):
  return all(s.get(k)==v for k,v in dict(version=1,pid=ue.pid,run_id=run,role='standalone',nonce=nonce,commit=commit,build_id=dllhash,map=manifest['identity']['map']).items())
 def fresh(s):
  try:return -.5<=(datetime.datetime.now(datetime.timezone.utc)-datetime.datetime.fromisoformat(s['utc'].replace('Z','+00:00'))).total_seconds()<=2
  except (ValueError,KeyError):return False
 first_fresh=None;last_gap='bridge/state.json not observed';events={}
 def event(kind,**data):
  if kind not in events:
   events[kind]=dict(utc=stamp(),elapsed=round(time.monotonic()-started,3),**data)
   (r/'timing.json').write_text(json.dumps(events,indent=2),encoding='utf-8')
   print('OBS',kind,json.dumps(events[kind]),flush=True)
 def miss(reason):
  nonlocal last_gap
  last_gap=reason
  return False
 def getstate():
  try:s=readjson(bridge/'state.json')
  except (OSError,ValueError):
   miss('bridge/state.json absent or unreadable');return None
  assert ident(s),'bridge identity mismatch'
  (r/'last-state.json').write_text(json.dumps(s,indent=2),encoding='utf-8')
  if not fresh(s):
   miss('state UTC not fresh');return None
  event('first_fresh_state',stateUTC=s.get('utc'),phase=s.get('phase'),possessed=s.get('possessed'),fixture=s.get('state',{}).get('fixture_ready'))
  return s
 def same(s,v):
  return ident(v) and fresh(v) and all(v.get(key)==s.get(key) for key in ('pawn_id','player_id','pawn_epoch','ready_epoch'))
 def paths(v):
  return pathlib.Path(v['actual_saved_dir'])==root/'Saved' and pathlib.Path(v['actual_user_dir'])==root and pathlib.Path(v['actual_log'])==log
 def ready(s):
  q=s['state'];dy=q.get('dynamic2d',{});n=dy.get('np_global',{});roots=dy.get('actual_roots',[])
  if not (s.get('phase')=='gameplay' and s.get('possessed') is True and s.get('input_enabled') is True and s.get('pawn_epoch',0)>0 and s.get('ready_epoch',-1)>=0 and s.get('player_id') and s.get('pawn_id')==s['player_id']+':'+str(s['pawn_epoch']) and s.get('scenario')=='GP010A_Control' and s.get('seed')==0):return miss('phase/possessed/input/pawn identity/fixture seed: '+str({k:s.get(k) for k in ('phase','possessed','input_enabled','pawn_epoch','ready_epoch','scenario','seed')}))
  if not (q.get('authority') is True and q.get('net_role')=='ROLE_Authority' and q.get('pawn_class')==manifest['identity']['pawnClass'] and q.get('game_instance')==manifest['identity']['gameInstance'] and q.get('fixture_ready') is True and q.get('physical_probe') is True and q.get('imc_active') is True and q.get('legacy_actor_count')==0 and q.get('persistence_enabled') is False and q.get('panel_open') is False and q.get('plane_enabled') is True and q.get('movement_state') in ('Walking','Falling','Sliding')):return miss('pawn/fixture/controller state: '+str({k:q.get(k) for k in ('authority','net_role','pawn_class','game_instance','fixture_ready','physical_probe','imc_active','legacy_actor_count','persistence_enabled','panel_open','plane_enabled','movement_state')}))
  if not (dy.get('authority') is True and dy.get('active') is False and len(roots)==1 and roots[0].get('role')==3 and roots[0].get('player_id',0)>0 and n.get('step_ms')==16 and abs(n.get('step_real_ms',0)-1000/60)<=.01 and n.get('server_frame_offset')==0):return miss('D32/NP preactivation: '+str({'authority':dy.get('authority'),'active':dy.get('active'),'roots':len(roots),'root_role':roots[0].get('role') if roots else None,'np':n}))
  a=roots[0];b=a.get('mover_cached_sync',{})
  try:
   if abs(a['y'])>.1 or math.hypot(a['vx'],a['vz'])>3 or any(abs(b[z]-a['updated_'+z])>.1 for z in ('x','y','z')):return miss('stationary planar actual/cached pose mismatch')
  except KeyError as e:return miss('actual/cached pose missing '+str(e))
  return True
 def guard():
  assert saves()==savebefore,'working-copy saves drift'
  assert dllhash==newsha,'candidate DLL binding'
  for x in protected:
   expected=newsha if x['path']==dllrel else x['sha256']
   actual=sha(p/x['path'])
   assert actual==expected,f"protected drift {x['path']} expected={expected} actual={actual}"
  assert sha(mapfile)==maphash,'map drift'
  assert sha(dll)==newsha,'candidate DLL drift'
  assert sha(modules)==modsha,'modules drift'
  assert sha(backup/dllrel)==baseline,'baseline DLL backup drift'
 def wait(predicate,seconds):
  end=min(time.monotonic()+seconds,global_deadline-40)
  while time.monotonic()<end:
   assert ue.poll() is None,'UE exited '+str(ue.returncode)
   raw=native()
   if 'PWGv3_GATE_DENIED' in raw or 'GP020_DENY ' in raw or 'GP020D32_DENY ' in raw:raise RuntimeError('native gate/domain denial; see UE.log')
   for tag,needle in (('map_load','LogLoad: LoadMap:'),('game_mode','Game class is'),('physical_probe','PWGv3_PHYSICAL_PROBE'),('gate_open','PWGv3_GATE_OPEN'),('possess','PWGv3_POSSESS'),('world_ready','PWGv3_WORLD_READY'),('map_complete','Load map complete'),('d2_fixture','D2_INITIAL_FIXTURE'),('native_c_ready','PWGv3_C_INPUT_READY')):
    if needle in raw and tag not in events:
     event(tag,line=next(l for l in raw.splitlines() if needle in l))
   s=getstate()
   if s and predicate(s):
    event(predicate.__name__+'_observed');return s
   time.sleep(.15)
  raise RuntimeError('timeout '+predicate.__name__+'; first unmet: '+last_gap)
 def c_ready(s):
  if not ready(s):return False
  try:v=readjson(bridge/'c-input-ready.json')
  except (OSError,ValueError):return miss('c-input-ready.json absent/unreadable')
  # C-ready may have been published before fixture readiness; require matching pawn generation, not stale time.
  return ident(v) and v.get('kind')=='c_input_ready' and v.get('pawn_id')==s['pawn_id'] and v.get('pawn_epoch')==s['pawn_epoch'] and paths(v) or miss('C receipt identity/path mismatch')
 def full(s):
  if not ready(s):return False
  try:v=readjson(bridge/'input-ready.json')
  except (OSError,ValueError):return miss('input-ready.json absent/unreadable')
  # input-ready is one-shot per epoch, current state must be fresh.
  return ident(v) and all(v.get(key)==s.get(key) for key in ('pawn_id','player_id','pawn_epoch','ready_epoch')) and v.get('kind')=='input_ready' and v.get('legacy_writers_active') is False and paths(v) and {pathlib.Path(x) for x in v['writer_paths']}=={save} or miss('full writer receipt identity/paths mismatch')
 runtime_result={'status':'STARTING','run':run,'F9':0,'exit':None}
 ue=None;hwnd=None
 try:
  guard();assert census()==0
  with (r/'UE.stdout.log').open('wb') as stdout:
   started=time.monotonic();global_deadline=started+220
   ue=subprocess.Popen(args,cwd=str(p),stdout=stdout,stderr=subprocess.STDOUT)
  runtime_result.update(pid=ue.pid);state('SP_STARTED',pid=ue.pid,run=run,dll=dllhash)
  s=wait(c_ready,150)
  guard();raw=native()
  assert "Game class is 'PWGv3SandboxGameMode'" in raw and 'PWGv3_GATE_OPEN' in raw and 'pawn=BP_SirrohCharacter_C' in raw,'actual GameMode/pawn gate'
  assert 'PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED opt_in=1' in raw,'DEC015 suppression absent'
  assert 'D2_INITIALIZED enabled=0' in raw and 'D2_INITIAL_FIXTURE status=0' in raw,'initial fixture receipt absent'
  probes=re.findall(r'PWGv3_PHYSICAL_PROBE ok=(\d+) bytes=(\d+) file=([^\r\n]+)',raw)
  assert probes and all(ok=='1' and int(n)>0 and pathlib.Path(path).parent==save and not pathlib.Path(path).exists() for ok,n,path in probes),'physical probe mismatch'
  assert save.is_dir() and not list(save.rglob('*.sav')) and not (root/'Saved/PWGv3Persistence').exists()
  assert not (bridge/'input-ready.json').exists()
  report=dict(version=1,pid=ue.pid,nonce=nonce,run_id=run,role='standalone',commit=commit,build_id=dllhash,connection_id=s['player_id'],pawn_epoch=s['pawn_epoch'],ready_epoch=s['ready_epoch'],scope='D2_known_writers_observed',legacy_writers_active=False,writer_paths=[str(save)])
  (r/'writer-evidence.json').write_text(json.dumps({'report':report,'state':s,'physical_probes':probes,'protected':len(protected),'savesMatch':True},indent=2),encoding='utf-8')
  tmp=private/'writer-observation.pending';dest=private/'writer-observation.json'
  assert not dest.exists()
  with tmp.open('x',encoding='utf-8') as f:json.dump(report,f);f.flush();os.fsync(f.fileno())
  os.replace(tmp,dest)
  s=wait(full,20);raw=native()
  assert 'D2_WRITER_OBSERVATION accepted=1 legacy_active=0' in raw
  (r/'ready.json').write_text(json.dumps({'state':s,'receipt':readjson(bridge/'input-ready.json')},indent=2),encoding='utf-8')
  guard();w=windows();assert len(w)==1,'ambiguous owned window '+str(w)
  hwnd=w[0][0];scan=u.MapVirtualKeyW(0x78,0)
  assert u.PostMessageW(hwnd,0x100,0x78,1|(scan<<16)),'F9 press'
  runtime_result['F9']=1
  try:time.sleep(.12)
  finally:assert u.PostMessageW(hwnd,0x101,0x78,1|(scan<<16)|(1<<30)|(1<<31)),'F9 release'
  state('SP_F9_ONCE',pid=ue.pid,epoch=s['pawn_epoch'],ready=s['ready_epoch'],window=w[0][1])
  deadline=min(time.monotonic()+8,global_deadline-40)
  while time.monotonic()<deadline:
   raw=native()
   markers=re.findall(r'GP020_RIG_PREP02 native_frame=[^\r\n]+',raw)
   if markers:
    assert len(markers)==1
    assert 'GP020D32_DOMAIN_ORIGIN' in raw and re.search(r'GP020D32_COMMON frame=1 native_frame=\d+ players=1\b',raw)
    marker=markers[0];assert 'owner_changed=0 admission=0' in marker and 'BP_SirrohCharacter_C' in marker
    runtime_result.update(status='MARKER_OBSERVED',marker=marker)
    break
   if 'GP020C_ACTIVATION_REFUSED' in raw or 'GP020D32_DENY ' in raw or 'GP020_DENY ' in raw:raise RuntimeError('F9 activation/domain refused')
   if ue.poll() is not None:raise RuntimeError('UE exited before RIG marker '+str(ue.returncode))
   time.sleep(.1)
  else:raise RuntimeError('GP020_RIG_PREP02 timeout after one F9')
 except Exception as e:
  runtime_result.update(status='SP_STOP',reason=str(e));print(traceback.format_exc(),flush=True)
 finally:
  if ue is not None:
   if ue.poll() is None:
    for hwnd,title in windows():u.PostMessageW(hwnd,0x10,0,0)
    try:ue.wait(timeout=max(0.1,min(35,global_deadline-time.monotonic()-5)))
    except subprocess.TimeoutExpired:
     runtime_result['forcedOwnedStop']=True
     subprocess.run(['taskkill','/PID',str(ue.pid),'/T','/F'],timeout=max(.1,min(4,global_deadline-time.monotonic()-1)),capture_output=True);ue.wait(timeout=max(.1,global_deadline-time.monotonic()))
   runtime_result['elapsedSeconds']=round(time.monotonic()-started,3)
   runtime_result['timing']=events
   runtime_result['lastUnmet']=last_gap
   runtime_result['exit']=ue.returncode
   if log.exists():runtime_result['logSHA256']=sha(log)
   runtime_result['remainingReady']=[str(f.name) for f in (bridge/'input-ready.json',bridge/'c-input-ready.json') if f.exists()]
   runtime_result['roleSaves']=[str(f.relative_to(root)) for f in save.rglob('*.sav')]
   runtime_result['persistence']=(root/'Saved/PWGv3Persistence').exists()
  (r/'runtime-result.json').write_text(json.dumps(runtime_result,indent=2),encoding='utf-8')
  print('RUNTIME_RESULT',json.dumps(runtime_result),flush=True)
  assert census()==0,'runtime processes remain'
 if runtime_result.get('exit')!=0 or runtime_result.get('forcedOwnedStop') or runtime_result.get('remainingReady') or runtime_result.get('roleSaves') or runtime_result.get('persistence'):raise RuntimeError('SP cleanup not clean; evidence preserved')
 if runtime_result['status']!='MARKER_OBSERVED':raise RuntimeError(runtime_result.get('reason','SP stopped'))

try:
 (r/'rollback-manifest.json').write_text(json.dumps(dict(files=files,dirs=sorted(dirs),protected=protected,trees=trees,absent=absent,mapSHA256=maphash,saves=savebefore),indent=2),encoding='utf-8')
 state('ADMITTED',free=free,stage=97,preimages=7,absent=90,processes=0,mapSHA256=maphash)
 for name in trees:orig[name]=inventory(p/name)
 (r/'tree-preimages.json').write_text(json.dumps(dict(trees=orig,absent=absent),indent=2),encoding='utf-8')
 assert census()==0
 for name in trees:
  f=p/name;dst=backup/name;dst.parent.mkdir(parents=True,exist_ok=True);assert not dst.exists()
  f.rename(dst);moved.append(name);state('TREE_MOVED',moved=moved)
  shutil.copytree(dst,f,copy_function=shutil.copy2);assert inventory(f)==orig[name] and inventory(dst)==orig[name],name
 state('TREES_SECURED',moved=moved,treeManifestSHA256=sha(r/'tree-preimages.json'))
 for x in files:
  f=p/x['path'];f.parent.mkdir(parents=True,exist_ok=True);overlaid.append(x);shutil.copy2(stage/x['path'],f);assert sha(f)==x['afterSHA256']
 assert sha(mapfile)==maphash and saves()==savebefore and census()==0
 assert sha(backup/dllrel)==baseline and sha(dll)==baseline
 shutil.copy2(newdll,dll);assert sha(dll)==newsha
 shutil.copy2(newmodules,modules);assert sha(modules)==modsha
 for x in files:assert sha(p/x['path'])==x['afterSHA256'],x['path']
 candidate=dict(dllSHA256=newsha,dllBytes=newdll.stat().st_size,modulesSHA256=modsha)
 state('STAGED_RUNTIME_ONLY',candidate=candidate,source=len(overlaid),processes=census())
 assert census()==0
 runtime_once(newsha)
except Exception as e:
 failure=str(e);print(traceback.format_exc(),flush=True)
finally:
 try:
  result=rollback()
  state('RESTORED_SLOT_RELEASED',build='NOT_RUN_REUSED_CP21',exit=rc,failure=failure,candidate=candidate,runtime=runtime_result,ownedRunRemoved=(runpath is None or not runpath.exists()),**result,stdoutSHA256=sha(r/'build.stdout.log') if (r/'build.stdout.log').exists() else None,ubtSHA256=sha(r/'UBT.log') if (r/'UBT.log').exists() else None,disposableTreesRetained=str(discard) if discard.exists() else None)
 except Exception as e:
  print(traceback.format_exc(),flush=True);state('STOP_ROLLBACK_PENDING',exit=rc,failure=failure,error=str(e),moved=moved,overlaid=[x['path'] for x in overlaid]);sys.exit(3)
sys.exit(0 if not failure else 2)
