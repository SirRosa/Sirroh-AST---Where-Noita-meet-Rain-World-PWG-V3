"""INT16 actual CP19 role save and denial, exact verified window input (RIG-SP-WRITER-11). No global keyboard, no focus change, no force termination."""
import int13_cp19_oracle as cp19
import pathlib,hashlib,json,shutil,os,stat,subprocess,datetime,time,ctypes as C,ctypes.wintypes as W,msvcrt,re,uuid,traceback
P=pathlib.Path
r=P('D:/PWGT/INT01');p=P('D:/PWGT/R5CP64/P');base=P('D:/PWG')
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
build=readjson(r/'build-result-int16.json')
pins=readjson(P('D:/PWGT/R5CP64/CP80/candidate-inputs.json'))
candidate=readjson(r/'integration-manifest-int16.json')
assert build['exit']==0 and build['commit']=='389be5a9355bf1d5c073cf94869d75db77442d53'
build['dllSHA256']=build['dlls']['Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll']
build['gameSHA256']=build['dlls']['Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll']
assert build['dllSHA256']!='3b15c2239c152615abc940a632c8e7deb24bb3529764293eaba7e77b614d8b9a'
assert sha(manifest_path)=='7bb2eb7a10b90c7d7cbc11b6bfda8486a13f9e4fc0b6f0e01c083eb0cf050cfa'
manifest=readjson(manifest_path)
DLL=p/'Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll';GAME=p/'Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll'
def guard():
 assert shutil.disk_usage(p).free>=20*1024**3,'disk reserve'
 assert sha(DLL)==build['dllSHA256'] and sha(GAME)==build['gameSHA256'],'DLL mismatch'
 assert not list((p/'Saved/SaveGames').rglob('*.sav')) and not (p/'Saved/PWGv3Persistence').exists(),'working-copy saves'
for x in (p,base,r):safe(x)
assert len(candidate['candidateInputs'])==124 and all(sha(p/k)==v for k,v in candidate['candidateInputs'].items())
assert all(sha(p/k)==v and sha(base/k)==v for k,v in pins['anchors'].items())
assert all(sha(p/k)==v for k,v in pins['asset'].items())
guard();assert census()==0,'UE/BUILD slot not free'
run='20261205-INT16-ROLE-SAVE-'+uuid.uuid4().hex[:8];out=r/run;out.mkdir()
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
 args+=['-PWGv3J1Terrain','-PWGv3J1WorldId=17','-PWGv3J1FloorBottom=2','-PWGv3J1FloorThickness=1','-PWGv3J3AttachedPilot','-PWGv3J1RemovalHalfCells=20','-PWGv3J3TerrainMP','-PWGv3J3PhaseTrace','-PWGv3Fix001Diagnostic','-trace=net,NetworkPrediction','-NetTrace=1','-tracefile='+str(rr/'NPNet.utrace')]
 args=[x if not x.startswith('-PWGv3Seed=') else '-PWGv3Seed=847' for x in args]
 args+=['-PWGv3D2RoleEvidence','-PWGv3D2RoleBootstrap']
 if role=='host':args+=['-PWGv3D2Pilot','-PWGv3Persistence']
 else:args+=['-PWGv3CombatRigSlicedStartup','-PWGv3CombatPrewarmPilot','-LogCmds=LogStreaming Verbose','-PWGv3D2DenyPilot']
 args+=['-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=256,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0,r.Lumen.DiffuseIndirect.Allow=0,r.Lumen.Reflections.Allow=0']
 assert not any('D:/PWG/' in x.replace('\\','/') for x in args)
 (rr/'launch.json').write_text(json.dumps(args,indent=2))
 with (rr/'stdout.log').open('wb') as f:proc=subprocess.Popen(args,cwd=str(p),stdout=f,stderr=subprocess.STDOUT)
 q=dict(role=role,proc=proc,root=rr,bridge=bridge,private=private,save=save,log=rr/'UE.log',nonce=nonce,seq=0);roles.append(q)
 log('LAUNCH',role=role,pid=proc.pid,run=run)
 q['initial']=wait(lambda: (s if c_ready(q,s) else None) if (s:=state(q)) else None,220,role+' C-ready')
 return q
def cmd(q,op,**fields):
 assert q['role']=='host' and op in ('init','issue','redeem')
 q['seq']+=1
 request=dict(version=1,pid=q['proc'].pid,seq=q['seq'],run_id=run,nonce=q['nonce'],op=op,**fields)
 write_atomic(q['private']/'request.json',request)
 def poll():
  try:v=json.loads(shared(q['private']/('reply-%d.json'%q['seq'])))
  except (OSError,ValueError):return None
  assert v['seq']==q['seq'] and v['pid']==q['proc'].pid and v['op']==op and v['status']=='PASS',v
  return v
 v=wait(poll,45,op)
 log('COMMAND',role=q['role'],op=op,status=v['status']);return v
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
def protected_saves():
 # Only actual save destinations; no file payload is copied or published.
 inventory={}
 for f in (base/'Saved/SaveGames',base/'Saved/PWGv3Persistence'):
  safe(f)
  if f.exists():
   for x in f.rglob('*'):
    safe(x)
    if x.is_file():inventory[str(x.relative_to(base))]=sha(x)
 return inventory
protected_before=protected_saves()
def full_guard():
 guard()
 assert all(sha(p/k)==v for k,v in candidate['candidateInputs'].items()),'source pin drift'
 assert all(sha(base/k)==v for k,v in pins['anchors'].items()),'protected anchor drift'
 assert protected_saves()==protected_before,'protected saves changed'
 for q in roles:
  safe(q['root'])
  assert not list(q['save'].rglob('*.sav')),'legacy saves'
  if q['role']=='client':assert not (q['root']/'Saved/PWGv3Persistence').exists(),'client store created'
def scoped(q,phase='gameplay'):
 s=state(q)
 if not s or not cp19.scoped(s,phase):return None
 if phase=='gameplay':
  try:v=json.loads(shared(q['bridge']/'c-input-ready.json'))
  except (OSError,ValueError):return None
  assert identity(q,v) and v.get('kind')=='c_input_ready' and paths(q,v),'actual native readiness paths'
  if any(s.get(k)!=v.get(k) for k in ('pawn_id','pawn_epoch','player_id','ready_epoch')):return None
  if v['seq']>s['seq']:return None
  q['observed_paths']=v
 else:
  # Native deliberately unpublishes C-ready when panel opens. Same live
  # process/connection, independently observed actual role root remains bound.
  v=q.get('observed_paths')
  assert v and identity(q,v) and paths(q,v) and v['player_id']==s['player_id']
  assert v['seq']<=s['seq'] and v['pawn_epoch']<=s['pawn_epoch']
  assert q['log'].is_file() and q['proc'].poll() is None
  native_probe(q)
 return s
def native_probe(q):
 raw=native(q)
 matches=re.findall(r'PWGv3_PHYSICAL_PROBE ok=(\d+) bytes=(\d+) file=([^\r\n]+)',raw)
 assert 'PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED opt_in=1' in raw and matches
 assert all(ok=='1' and int(n)>0 and P(f.strip()).parent==q['save'] and not P(f.strip()).exists() for ok,n,f in matches)
 assert not list(q['save'].rglob('*.sav'))
 return len(matches)
def store(q):
 folder=q['root']/'Saved/PWGv3Persistence'
 result={}
 if folder.exists():
  for f in folder.rglob('*'):
   safe(f)
   if f.is_file():
    assert re.fullmatch(r'snapshot-[0-9]+\.pwg',f.name)
    result[f]=sha(f)
 return result
def authority_rows(h):
 f=h['bridge']/'lifecycle.jsonl'
 if not f.exists():return []
 raw=shared(f)
 v=[json.loads(l) for l in raw.splitlines(keepends=True) if l.strip() and l.endswith(b'\n')]
 assert all(x['role']=='host' and x['run_id']==run and x['nonce']==h['nonce'] for x in v)
 return v
def pair(h,c,principals,world,session,phase='gameplay'):
 def get():
  hs=scoped(h,phase);cs=scoped(c)
  if not hs or not cs:return None
  if not all(s['state'].get('fixture_ready') and s['state'].get('persistence_enabled') for s in (hs,cs)):return None
  try:return cp19.fixture_pair({'host':hs,'client':cs},principals,world,session,phase)
  except RuntimeError:return None
 return wait(get,30,'bilateral current fixture/principals '+phase)
def toggle(h,opened):
 full_guard()
 before=wait(lambda:scoped(h,'gameplay' if opened else 'panel'),10,'before F8')
 hwnd=window(h);scan=u.MapVirtualKeyW(0x77,0)
 assert u.PostMessageW(hwnd,0x100,0x77,1|(scan<<16))
 try:time.sleep(.12)
 finally:
  if h['proc'].poll() is None:
   assert window(h)==hwnd
   assert u.PostMessageW(hwnd,0x101,0x77,1|(scan<<16)|(1<<30)|(1<<31))
 s=wait(lambda:scoped(h,'panel' if opened else 'gameplay'),10,'F8 panel transition')
 assert s['seq']>before['seq']
 log('PANEL_TRANSITION',open=opened,seq=s['seq'])
 return s
def click(h,name):
 # Native canvas layout from B2 bridge. No global pointer, focus or keyboard.
 # Native hitbox sequence and label must be observed; no fallback to broker.
 assert name in ('Reset','Save')
 full_guard()
 s=wait(lambda:scoped(h,'panel'),10,'panel ready')
 assert not (h['bridge']/'input-ready.json').exists()
 panel=s['state']['panel'];prior=panel['click_sequence']
 hwnd=window(h);rect=W.RECT()
 assert u.GetClientRect(hwnd,C.byref(rect))
 width,height=rect.right-rect.left,rect.bottom-rect.top
 vw=min(width,height*16/9);vh=min(height,width*9/16)
 scale=min(1.,vw/500.,vh/700.)
 x,y={'Reset':(90,272),'Save':(240,272)}[name]
 px,py=round((width-vw)/2+x*scale),round((height-vh)/2+y*scale)
 assert 0<px<width and 0<py<height
 pt=px|(py<<16)
 prior_ptr=len(rows(h,'PWGv3_F2_POINTER '))
 log('PANEL_CLICK_TARGET',name=name,client=[width,height],point=[px,py],hwnd=int(hwnd))
 assert u.PostMessageW(hwnd,0x200,0,pt)
 time.sleep(.15)
 assert window(h)==hwnd
 assert u.PostMessageW(hwnd,0x201,1,pt)
 try:time.sleep(.1)
 finally:
  if h['proc'].poll() is None:
   assert window(h)==hwnd
   assert u.PostMessageW(hwnd,0x202,0,pt)
 def hit():
  s=state(h)
  if not s:return None
  pp=s['state'].get('panel',{})
  if pp.get('click_sequence',0)<=prior:return None
  assert pp['click_sequence']==prior+1 and pp.get('last_click')==name,('wrong native click',pp)
  return s
 s=wait(hit,12,'native hitbox '+name)
 # Native state publication and buffered UE log flush are independent.
 # Require both witnesses of this exact one input, without clicking again.
 def matching_pointer():
  hits=[]
  for line in rows(h,'PWGv3_F2_POINTER ')[prior_ptr:]:
   m=re.fullmatch(r'PWGv3_F2_POINTER kind=(\d+) x=([-\d.]+) y=([-\d.]+)',line.strip())
   if m and m[1]=='0' and abs(float(m[2])-px)<=1 and abs(float(m[3])-py)<=1:hits.append(line)
  return hits or None
 p=wait(matching_pointer,8,'buffered native pointer '+name)
 now=state(h);assert now and now['state']['panel']['click_sequence']==prior+1 and now['state']['panel']['last_click']==name

 verdict.setdefault('panel',[]).append({'name':name,'pointer':p[-1],'state':s['state']['panel']})
 log('PANEL_CLICK_OBSERVED',name=name,pointer=p[-1],panel=s['state']['panel'])
 return s
def run_reset():
 global status,verdict
 h=launch('host');c=launch('client')
 verdict['profile']={}
 for q in (h,c):
  st=state(q);raw=native(q)
  load=[l for l in raw.splitlines() if 'LogLoad: LoadMap:' in l and '/AST_PWGv3/Maps/L_PWGv3_Sandbox' in l]
  world=[l for l in raw.splitlines() if 'LogWorld: Bringing World /AST_PWGv3/Maps/L_PWGv3_Sandbox.L_PWGv3_Sandbox up for play' in l]
  assert load and world and c_ready(q,st)
  assert ('?listen' in load[-1]) if q is h else ('?game=/Script/AST_PWGv3.PWGv3SandboxGameMode' in load[-1])
  verdict['profile'][q['role']]={'load':load[-1],'world':world[-1],'pawn':st['state']['pawn_class'],'netRole':st['state']['net_role']}
 raw=native(c)
 warm=re.search(r'PWGv3_COMBAT_PREWARM_END pre_network=1 tables=(\d+) paths=(\d+) loaded=(\d+) missing=(\d+) ms=([\d.]+)',raw)
 assert warm and tuple(map(int,warm.groups()[:4]))==(2,344,344,0)
 assert raw.index(warm.group(0))<raw.index('UEngine::Browse Started Browse:')
 verdict['warm']=warm.group(0)
 log('ACTUAL_PROFILE_VERIFIED',profile=verdict['profile'],warm=verdict['warm'])

 full_guard()
 world=uuid.uuid4().hex;v=cmd(h,'init',world_id=world)
 session=v['session_id'];assert v['world_id']==world and cp19.ident(session) and session!=world
 principals={}
 for q in (h,c):
  st=wait(lambda:scoped(q),20,'scope')
  conn=st['player_id'];assert cp19.ident(conn.lower())
  wait(lambda:(x if any(z.get('player_id')==conn for z in x['state'].get('peers',[])) else None) if (x:=scoped(h)) else None,20,'actual server peer')
  profile,player=uuid.uuid4().hex,uuid.uuid4().hex;token=uuid.uuid4().hex+uuid.uuid4().hex
  cmd(h,'issue',connection_id=conn.lower(),token=token,profile_id=profile,persistent_player_id=player)
  cmd(h,'redeem',connection_id=conn.lower(),token=token)
  wait(lambda:(z if (z['state'].get('profile_id'),z['state'].get('persistent_player_id'))==(profile,player) else None) if (z:=scoped(q)) else None,20,'bound actual principal')
  principals[q['role']]=(profile,player)
  log('PRINCIPAL_BOUND',role=q['role'])
 for q in (h,c):
  st=wait(lambda:scoped(q),20,'initial role');assert st['state']['fixture_ready'] is False and st['ready_epoch']==0
  assert st['state']['world_id']==world and st['state']['session_id']==session
  assert not (q['bridge']/'input-ready.json').exists() and not store(q)
  native_probe(q)
  (out/(q['role']+'-actual-paths.json')).write_text(json.dumps(q['observed_paths'],indent=2))
 assert not rows(h,'D2_ROLE_WRITE_DENIED ')
 prior={v['operation_id'] for v in authority_rows(h)}
 assert not any(v['operation']=='save' for v in authority_rows(h))
 panel=toggle(h,True)['state']['panel']
 assert (panel['seed'],panel['scenario'],panel['start_x'],panel['start_z'])==(847,'GP010A_Control',-440,126),panel
 status='FAIL_RUNTIME'
 reset=click(h,'Reset')
 # The initial native reset may close/reopen readiness; require actual
 # new fixture and same bilateral synthetic identity before Save.
 st=pair(h,c,principals,world,session,'panel')
 assert not store(h)
 assert st['host']['pawn_epoch']>h['initial']['pawn_epoch'] and st['client']['pawn_epoch']>c['initial']['pawn_epoch']
 saved=click(h,'Save')
 st=pair(h,c,principals,world,session,'panel')
 a,z=cp19.host_pair(authority_rows(h),prior,st['host'])
 snapshot=h['root']/'Saved/PWGv3Persistence/v1'/world/'snapshot-1.pwg'
 safe(snapshot)
 assert P(z['role_evidence']['physical_file'])==snapshot
 raw=shared(snapshot)
 checksum=cp19.snapshot_check(raw,st['host'],principals,z['bytes'])
 assert store(h)=={snapshot:checksum} and not store(c)
 log('HOST_SAVE_VERIFIED',bytes=len(raw),sha256=checksum)
 verdict['hostSave']={'lifecycle':[a,z],'sha256':checksum,'bytes':len(raw)}
 toggle(h,False)
 wait(lambda:(s if s['state'].get('persistence_request_status')=='DENIED' and s['state'].get('d2_role_denied_receipt') else None) if (s:=scoped(c)) else None,20,'actual client refusal')
 st=pair(h,c,principals,world,session)
 denial=cp19.remote_denial(shared(h['log']),st['host'],st['client'])
 assert store(h)=={snapshot:checksum} and not store(c)
 verdict['clientDenial']=denial
 log('CLIENT_DENIED_VERIFIED',operation_id=denial['operation_id'])
 full_guard()
 assert sha(snapshot)==checksum
 paths_by={'host':[h['save'],snapshot],'client':[c['save']]}
 reports={role:cp19.report(st[role],kind,op,paths_by[role]) for role,kind,op in [('host','host_save',z['operation_id']),('client','client_denied',denial['operation_id'])]}
 for q in (h,c):
  assert native_probe(q)>0 and not (q['bridge']/'input-ready.json').exists() and not (q['private']/'writer-observation.json').exists()
 (out/'cp19-initial-role-evidence.json').write_text(json.dumps({'snapshot_sha256':checksum,'lifecycle':[a,z],'denial':denial,'states':st,'protected_saves_equal':True,'reports':reports},indent=2))
 for q in (h,c):write_atomic(q['private']/'writer-observation.json',reports[q['role']])
 for q in (h,c):
  role=q['role']
  def full():
   s=scoped(q)
   if not s:return None
   try:v=json.loads(shared(q['bridge']/'input-ready.json'))
   except (OSError,ValueError):return None
   assert identity(q,v) and paths(q,v) and v.get('kind')=='input_ready' and v.get('legacy_writers_active') is False
   assert all(v.get(k)==s.get(k) for k in ('pawn_epoch','ready_epoch','player_id','pawn_id'))
   assert set(map(P,v['writer_paths']))==set(paths_by[role])
   if v['seq']>s['seq']:return None
   assert v['seq']>=st[role]['seq']
   assert not (q['private']/'writer-observation.json').exists()
   witness=rows(q,'D2_WRITER_OBSERVATION accepted=1 legacy_active=0')
   return (s,v,witness[-1]) if witness else None
  s,v,witness=wait(full,20,'actual v2 native writer '+role)
  verdict['writer_'+role]=witness
  log('V2_WRITER_ACCEPTED',role=role,witness=witness)
 full_guard();assert store(h)=={snapshot:checksum} and not store(c)
 status='ROLE_SAVE_DENIAL_V2_MP_PASS_SCOPED'

try:
 run_reset()
except Exception as e:
 reason=str(e);status='FAIL_RUNTIME' if roles else 'NOT_RUN';log('STOP',reason=reason);print(traceback.format_exc(),flush=True)
finally:
 for q in reversed(roles):
  if q['proc'].poll() is None:
   try:
    hwnd=window(q);assert u.PostMessageW(hwnd,0x10,0,0),'close failed'
   except Exception as e:log('CLOSE_ERROR',role=q['role'],reason=str(e))
 deadline=time.monotonic()+180
 while any(q['proc'].poll() is None for q in roles) and time.monotonic()<deadline:time.sleep(.5)
 result=dict(status=status,reason=reason,run=run,commit=commit,build=build,verdict=verdict,roles={})
 for q in roles:
  raw=native(q);dest=out/(q['role']+'-UE.log')
  if q['log'].exists():dest.write_bytes(shared(q['log']))
  faults=[l for l in raw.splitlines() if 'Ensure condition failed:' in l or 'GP020D32_DENY ' in l or 'GP020D32_RESOLVE_DENY ' in l or 'GP020_DENY ' in l or 'GP020C_ACTIVATION_REFUSED' in l or 'GP020_RIG_MP78_POSE_REFUSED' in l or 'GP020_RIG_SP70_POSE_REFUSED' in l]
  result['roles'][q['role']]=dict(pid=q['proc'].pid,exit=q['proc'].poll(),logSHA256=sha(dest) if dest.exists() else None,faults=faults,remainingReady=[x.name for x in (q['bridge']/'input-ready.json',q['bridge']/'c-input-ready.json') if x.exists()],saves=[str(x) for x in q['save'].rglob('*.sav')],persistence=(q['root']/'Saved/PWGv3Persistence').exists())
 result['slotReleased']=bool(roles) and all(q['proc'].poll() is not None for q in roles) and census()==0
 result['visual']='OPERATOR_OBSERVATION_REQUIRED'
 result['protectedSavesEqual']=protected_saves()==protected_before
 if not result['protectedSavesEqual']:result['status']='FAIL_PROTECTED_GUARD'
 (out/'runtime-result.json').write_text(json.dumps(result,indent=2))
 print('RUNTIME_RESULT',str(out/'runtime-result.json'),status,reason,result['slotReleased'],flush=True)
 if not result['slotReleased']:print('SLOT NOT RELEASED: nie uruchamiaj kolejnego testu.',flush=True)
