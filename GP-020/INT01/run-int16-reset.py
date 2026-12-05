"""INT16 actual attached reset, exact verified window input (RIG-SP-WRITER-11). No global keyboard, no focus change, no force termination."""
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
run='20261205-INT16-RESET-'+uuid.uuid4().hex[:8];out=r/run;out.mkdir()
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
 if role=='host':args+=['-PWGv3D2Pilot','-PWGv3J3ResetPilot']
 else:args+=['-PWGv3CombatRigSlicedStartup','-PWGv3CombatPrewarmPilot','-LogCmds=LogStreaming Verbose']
 args+=['-ini:Engine:[SystemSettings]:r.Streaming.PoolSize=256,r.Streaming.LimitPoolSizeToVRAM=1,r.ScreenPercentage=100,r.ShadowQuality=0,r.Lumen.DiffuseIndirect.Allow=0,r.Lumen.Reflections.Allow=0']
 assert not any('D:/PWG/' in x.replace('\\','/') for x in args)
 (rr/'launch.json').write_text(json.dumps(args,indent=2))
 with (rr/'stdout.log').open('wb') as f:proc=subprocess.Popen(args,cwd=str(p),stdout=f,stderr=subprocess.STDOUT)
 q=dict(role=role,proc=proc,root=rr,bridge=bridge,private=private,save=save,log=rr/'UE.log',nonce=nonce,seq=0);roles.append(q)
 log('LAUNCH',role=role,pid=proc.pid,run=run)
 q['initial']=wait(lambda: (s if c_ready(q,s) else None) if (s:=state(q)) else None,220,role+' C-ready')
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
def run_reset():
 global status,verdict
 h=launch('host');cmd(h,'init',world_id=uuid.uuid4().hex)
 c=launch('client')
 wait(lambda:(s if any(x.get('player_id')==c['initial']['player_id'] for x in s['state'].get('peers',[])) else None) if (s:=state(h)) else None,45,'peer connected')
 cmd(h,'reset',seed=847,x=-440,z=126,scenario='GP010A_Control')
 hs=writer(h);cs=writer(c)
 assert hs['player_id']!=cs['player_id'] and hs['ready_epoch']==cs['ready_epoch'] and hs['state']['fixture_ready'] and cs['state']['fixture_ready']
 assert "Game class is 'PWGv3SandboxGameMode'" in native(h)
 for q,st,x in [(h,hs,-440),(c,cs,-240)]:
  v=st['state'];assert abs(v['position_cm']['x']-x)<=1 and abs(v['position_cm']['z']-126)<=1
  assert abs(v['capsule_radius_cm']-30)<.01 and abs(v['capsule_half_height_cm']-86)<.01
 def witness(q,pat,seconds=25):
  return wait(lambda:re.search(pat,native(q)),seconds,pat).groups()
 def faults():
  check_fault()
  for q in roles:
   bad=[l for l in native(q).splitlines() if ('Ensure condition failed:' in l or 'LocalFrame - ToFrame' in l or 'LocalFrame-ToFrame' in l or 'J3H_' in l and 'DENY' in l or 'GP020D32_DENY ' in l) and 'Command Line:' not in l]
   if bad:raise RuntimeError(q['role']+': '+bad[-1])
 hs=wait(lambda:(v if (v:=sample(h)) and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1 else None),15,'host stationary')
 cs=wait(lambda:(v if (v:=sample(c)) and abs(v['vel']['x'])<1 and abs(v['vel']['z'])<1 else None),15,'client stationary')
 verdict['F9']=key(h,0x78,.08)
 ready=witness(h,r'J3H_READY player=(\d+) epoch=(\d+) protocol=5',35)
 agree=witness(c,r'J3H_CLIENT_AGREEMENT epoch=(\d+) player=(\d+) protocol=5',20)
 assert ready==(agree[1],agree[0])
 finalized=witness(h,r'J3H_FINALIZED frame=(\d+) epoch=(\d+)',35)
 assert finalized[1]==ready[1] and int(finalized[0])>0
 serial=witness(h,r'J3_SERVER_TRANSFER[^\r\n]*tx=1 serial=(\d+)[^\r\n]*snapshot=1')[0]
 witness(c,r'J3_CUTOVER_PRESENTED serial='+serial+r' tx=1 ',45)
 witness(h,r'J3_SERVER_CLIENT_INSTALLED player=\d+ tx=1 serial='+serial+r'\b')
 hd=witness(h,r'J3_SERVER_CONTENT tx=1 digest=([0-9a-f]{64})')[0]
 cd=witness(c,r'J3_CLIENT_CONTENT tx=1 digest=([0-9a-f]{64})')[0]
 assert hd==cd
 verdict['domain']={'epoch':ready[1],'serial':serial,'finalized':finalized,'digest':hd}
 log('TX1_MATCH',**verdict['domain'])
 ar=r'J3H_NP_ARCHIVE loading=(\d+) epoch=(\d+) frame=(\d+) geometry=(\d+) own=(\d+) raw=(\d+) packed=(\d+) codec=(\d+)'
 def archive():
  saves={m[1:] for m in re.findall(ar,native(h)) if m[0]=='0' and m[1]==ready[1] and m[4]=='2' and int(m[5])>0 and int(m[6])>0}
  return next((m[1:] for m in re.findall(ar,native(c)) if m[0]=='1' and m[1:] in saves),None)
 verdict['np5']=wait(archive,30,'matching actual NP5 archive host save/client load')
 witness(c,r'J3_NP_RECEIPT_TX tx=1 frame=\d+')
 witness(c,r'J3_CUTOVER_NP_ALIGNED tx=1 frame=\d+')
 witness(h,r'J3_AUTHORITY_RECEIPT[^\r\n]*tx=1[^\r\n]*interactive=1')
 witness(c,r'J3H_CLIENT_PREDICT epoch='+ready[1]+r' frame=\d+',20)
 ph=witness(h,r'J3H_HOST_PRESENT frame=(\d+) group=(\d+)')
 pc=witness(c,r'J3H_CLIENT_PRESENT frame=(\d+) group=(\d+)')
 assert ph[1]==pc[1]
 check_fault()
 log('NP5_ALIGNED',np5=verdict['np5'],presentation_group=ph[1])
 (out/'input-observations.json').write_text(json.dumps(verdict,indent=2))
 # Exact historical native reset witness on the current DLL.
 h['p']=h['proc'];c['p']=c['proc']
 OUT=out
 def require(ok,message):
  if not ok:raise RuntimeError(message)
 def ps(cmd):return subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',cmd],text=True,timeout=20).strip()
 def loopback(pid):
  rows=json.loads(ps("Get-NetUDPEndpoint -OwningProcess "+str(pid)+" | Select-Object LocalAddress,LocalPort | ConvertTo-Json -Compress") or '[]')
  if isinstance(rows,dict):rows=[rows]
  return any(q['LocalAddress']=='127.0.0.1' and q['LocalPort']==17785 for q in rows) and not any(q['LocalPort']==17785 and q['LocalAddress']!='127.0.0.1' for q in rows)
 def protected():
  require(all(sha(p/k)==v for k,v in candidate['candidateInputs'].items()),'source pins')
 def dyn(s):return s['state'].get('dynamic2d',{})
 def native_log(q):return native(q)
 def read_shared(path):return json.loads(shared(path))
 def full(q,s):
  if not s or not c_ready(q,s) or not s['state']['fixture_ready']:return False
  try:v=read_shared(q['bridge']/'input-ready.json')
  except (OSError,ValueError):return False
  return identity(q,v) and v.get('kind')=='input_ready' and v.get('legacy_writers_active') is False and paths(q,v) and all(s.get(x)==v.get(x) for x in ('pawn_id','pawn_epoch','player_id','ready_epoch')) and {P(x) for x in v['writer_paths']}=={q['save']}
 def safe(path):
  for x in (path,*path.parents):
   if x.exists():assert not x.is_symlink() and not x.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT
 Path=P
 def record(label,ok,**kw):
  verdict[label]=dict(ok=ok,**kw);log(label,ok=ok,**kw)
 def post(q,k,seconds=.1,stop=None):
  assert k in ('F7','D')
  if k=='F7':assert q is h and not q.get('sent_F7');q['sent_F7']=True
  return key(q,{'F7':0x76,'D':0x44}[k],seconds,stop)
 def ng_clock(s,role,player):
     d=dyn(s)
     if d.get("active") is not True or d.get("authority") is not (role=="host"):return None
     n=d.get("np_global",{})
     roots=[v for v in d.get("actual_roots",[]) if v.get("player_id")==player and v.get("role")== (3 if role=="host" else 2)]
     if len(roots)!=1:return None
     p=roots[0];seed=p.get("np_pending_sync",{})
     if n.get("step_ms")!=16 or not isinstance(n.get("step_real_ms"),(int,float)) or abs(n["step_real_ms"]-1000/60)>.001:return None
     if not all(type(seed.get(k)) is int and seed[k]>0 for k in ("seed_epoch","seed_world_frame","seed_own_id")):return None
     if not all(type(n.get(k)) is int for k in ("pending_local_frame","server_frame_offset","confirmed_local_frame")):return None
     if not all(type(p.get(k)) is int for k in ("mover_last_tick_frame","np_view_frame")):return None
     return {"epoch":seed["seed_epoch"],"seed_frame":seed["seed_world_frame"],"own_id":seed["seed_own_id"],"native_frame":p["mover_last_tick_frame"],"view_frame":p["np_view_frame"],"pending_local_frame":n["pending_local_frame"],"server_frame_offset":n["server_frame_offset"],"confirmed_local_frame":n["confirmed_local_frame"],"step_ms":n["step_ms"],"step_real_ms":n["step_real_ms"]}
 
 def cg_pair(h,c,pidH,pidC):
     # Same actual peer GUID, generation, native role and seed key as both
     # independently observed owned local players. Do not equate GUID to native ID.
     if not h or not c or h.get("role")!="host" or c.get("role")!="client":return None
     if not all(type(q.get("pawn_epoch")) is int and q["pawn_epoch"]>0 and q.get("pawn_id")==q.get("player_id","")+":"+str(q["pawn_epoch"]) for q in (h,c)):return None
     if h["player_id"]==c["player_id"] or pidH==pidC:return None
     hc=ng_clock(h,"host",pidH);cc=ng_clock(c,"client",pidC)
     if not hc or not cc or hc["epoch"]!=cc["epoch"] or hc["own_id"]==cc["own_id"]:return None
     receipts=[]
     for observer in (h,c):
         peers=observer["state"]["peers"];roots=dyn(observer)["actual_roots"]
         if len(peers)!=2 or len(roots)!=2:return None
         for member,native,clock in ((h,pidH,hc),(c,pidC,cc)):
             role=3 if observer is h else (1 if member is h else 2)
             v=[p for p in peers if p.get("player_id")==member["player_id"]]
             root=[r for r in roots if r.get("player_id")==native and r.get("role")==role]
             if len(v)!=1 or len(root)!=1:return None
             p,r=v[0],root[0];seed=r.get("mover_cached_sync",{})
             if p.get("pawn_epoch")!=member["pawn_epoch"] or p.get("net_role")!={1:"ROLE_SimulatedProxy",2:"ROLE_AutonomousProxy",3:"ROLE_Authority"}[role]:return None
             if seed.get("seed_epoch")!=clock["epoch"] or seed.get("seed_own_id")!=clock["own_id"]:return None
             import math
             pos=p.get("position_cm",{})
             if not all(type(pos.get(k)) in (int,float) and math.isfinite(pos[k]) and type(r.get(k)) in (int,float) and math.isfinite(r[k]) for k in ("x","y","z")):return None
             if math.dist([pos[k] for k in ("x","y","z")],[r[k] for k in ("x","y","z")])>.05:return None
             receipts.append({"observer":observer["role"],"native":native,"role":role,"generation":p["pawn_epoch"],"own":seed["seed_own_id"],"epoch":seed["seed_epoch"],"seed_frame":seed.get("seed_world_frame"),"position":pos})
     return receipts
 
 pidC=int(ready[0]);ep=int(ready[1])
 ids={int(i) for i in re.findall(r'J3_AUTHORITY_RECEIPT player=(\d+) frame=',native(h))}
 assert pidC in ids and len(ids)==2
 pidH=next(i for i in ids if i!=pidC)
 archive_re=ar
 archive_pair=next(((tuple(map(int,m)),tuple(map(int,n))) for m in re.findall(ar,native(h)) for n in re.findall(ar,native(c)) if m[0]=='0' and n[0]=='1' and m[1:]==n[1:] and m[1]==ready[1] and m[4]=='2'),None)
 assert archive_pair
 # One physical host-only F7, after fresh bilateral state AND native receipts.
 # CP13 J3H_READY is authority-only; the client emits J3H_CLIENT_AGREEMENT.
 require("Game class is 'PWGv3SandboxGameMode'" in native_log(h),"host game mode")
 require("Load map complete /AST_PWGv3/Maps/L_PWGv3_Sandbox" in native_log(c),"client map")
 require(loopback(h["p"].pid),"host loopback")
 def writer_log(q,s,raw):
     return bool(re.search(r"D2_WRITER_OBSERVATION accepted=1 legacy_active=0 paths=1 pawn_epoch="+str(s["pawn_epoch"])+r" ready_epoch="+str(s["ready_epoch"])+r"\b",raw))
 def live_pair(old=None):
     sh,sc=state(h),state(c)
     if not sh or not sc:return None
     if not all(q["p"].poll() is None for q in (h,c)):raise RuntimeError("owned process exited")
     if old is not None:
         for now,prev in zip((sh,sc),old):
             if now["pid"]!=prev["pid"] or now["player_id"]!=prev["player_id"]:raise RuntimeError("player/PID replaced")
             if now["pawn_epoch"]>prev["pawn_epoch"]+1 or now["ready_epoch"]>prev["ready_epoch"]+1:raise RuntimeError("unexpected extra reset")
             if now["pawn_epoch"]!=prev["pawn_epoch"]+1 or now["ready_epoch"]!=prev["ready_epoch"]+1:return None
     if not full(h,sh) or not full(c,sc):return None
     if not c_ready(h,sh) or not c_ready(c,sc):return None
     if not writer_log(h,sh,native_log(h)) or not writer_log(c,sc,native_log(c)):return None
     pair=cg_pair(sh,sc,pidH,pidC)
     if not pair:return None
     expect=ep+(old is not None)
     if any(x["epoch"]!=expect for x in pair):return None
     return sh,sc,pair
 def owned_census():
     raw=ps("Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^(UnrealEditor.*|UnrealTraceServer|UnrealBuildTool|ShaderCompileWorker|AST_V1_18.*|MSBuild|cl|link|Uba.*)\\.exe$' -or ($_.Name -eq 'dotnet.exe' -and $_.CommandLine -match 'UnrealBuildTool')} | Select-Object ProcessId,Name | ConvertTo-Json -Compress")
     procs=json.loads(raw) if raw else []
     if isinstance(procs,dict):procs=[procs]
     # ShaderCompileWorker may transiently exist: not admissible for input.
     require({x["ProcessId"] for x in procs}=={h["p"].pid,c["p"].pid},"foreign or additional process before input")
 first=None;fresh=None;deadline=time.monotonic()+12
 while time.monotonic()<deadline:
     guard();pair=live_pair()
     if pair:
         if first and all(pair[i]["seq"]>first[i]["seq"] for i in (0,1)):
             fresh=pair;break
         if first is None:first=pair
     time.sleep(.075)
 require(fresh,"fresh full-ready pair plus exact writer/NP5 receipts unavailable")
 sh,sc,pair=fresh
 require(all(x["ready_epoch"]+1==ep for x in (sh,sc)),"old fixture/domain epoch")
 require(archive_pair[1][4]==ng_clock(sc,"client",pidC)["own_id"],"matched wire archive is wrong client capsule")
 owned_census();guard();protected()
 # Re-read after the process query so F7 is never based on stale bridge data.
 fresh=live_pair();require(fresh,"pair lost before F7");sh,sc,pair=fresh
 require(all(x['ready_epoch']+1==ep for x in (sh,sc)), 'fixture changed before trigger')
 old=(sh,sc)
 pre={"host":sh,"client":sc,"observations":pair,
      "host_receipt":read_shared(h["bridge"]/"input-ready.json"),
      "client_receipt":read_shared(c["bridge"]/"input-ready.json"),
      "host_ready":ready,"client_agreement":agree,"matched_np5":archive_pair}
 (OUT/"reset-preflight.json").write_text(json.dumps(pre,indent=2))
 offsets={q["role"]:len(native_log(q)) for q in (h,c)}
 def tail(q):return native_log(q)[offsets[q["role"]]:]
 require(not any("J3_RESET_PILOT_" in native_log(q) for q in (h,c)),"reset already attempted")
 post(h,"F7",.10)
 # While fixture replacement is held, refresh the existing writer observation
 # only from real new state + role-local physical probe and safe saves.
 # This is NOT a reset ACK and never writes synthetic readiness.
 issued=set();rows=[];lastseq={"host":-1,"client":-1}
 def refresh(q,prev,s):
     if q["role"] in issued or not s:return
     if s["player_id"]!=prev["player_id"] or s["pid"]!=prev["pid"]:raise RuntimeError("identity changed")
     if s["pawn_epoch"]!=prev["pawn_epoch"]+1 or s["ready_epoch"]!=prev["ready_epoch"]+1:return
     if not c_ready(q,s) or not s["state"]["fixture_ready"]:return
     try:cv=read_shared(q["bridge"]/"c-input-ready.json")
     except (OSError,ValueError):return
     if cv.get("ready_epoch")!=s["ready_epoch"] or cv.get("pawn_id")!=s["pawn_id"]:return
     if (q["bridge"]/"input-ready.json").exists():return
     native=native_log(q)
     require("PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED opt_in=1" in native,"writer suppression missing")
     matches=re.findall(r"PWGv3_PHYSICAL_PROBE ok=(\d+) bytes=(\d+) file=([^\r\n]+)",native)
     save_dir=q["root"]/"Saved"/"SaveGames";safe(save_dir)
     require(matches and all(ok=="1" and int(n)>0 and Path(path).parent==save_dir and not Path(path).exists() for ok,n,path in matches),"new writer physical evidence mismatch")
     require(save_dir.is_dir() and not list(save_dir.rglob("*.sav")),"new legacy save")
     require(s["state"]["game_instance"]=="/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C" and not s["state"]["persistence_enabled"],"new writer GI/persistence")
     require(not (q["root"]/"Saved"/"PWGv3Persistence").exists() and s["state"]["legacy_actor_count"]==0,"new writer persistence or legacy actor")
     guard()
     # Candidate was verified immediately before F7; recheck current identity before submission.
     now=state(q)
     require(now and now["pawn_id"]==s["pawn_id"] and now["ready_epoch"]==s["ready_epoch"] and c_ready(q,now),"writer observation became stale")
     report=dict(version=1,pid=q["p"].pid,nonce=q["nonce"],run_id=run,role=q["role"],commit=commit,build_id=dllhash,connection_id=now["player_id"],pawn_epoch=now["pawn_epoch"],ready_epoch=now["ready_epoch"],scope="D2_known_writers_observed",legacy_writers_active=False,writer_paths=[str(save_dir)])
     dest=q["private"]/"writer-observation.json";tmp=q["private"]/"writer-observation.pending"
     require(not dest.exists() and not tmp.exists(),"writer observation occupied")
     (OUT/(q["role"]+"-reset-writer-evidence.json")).write_text(json.dumps(dict(report=report,actual_state=now,physical_probes=matches),indent=2))
     with tmp.open("x",encoding="utf-8") as f:json.dump(report,f);f.flush();os.fsync(f.fileno())
     os.replace(tmp,dest);issued.add(q["role"])
     log("new_writer_observation",role=q["role"],generation=now["pawn_epoch"],epoch=now["ready_epoch"])
 def collect():
     guard()
     for q,prev in zip((h,c),old):
         require(q["p"].poll() is None,"owned role exited during reset "+q["role"])
         s=state(q)
         if s and s["seq"]>lastseq[q["role"]]:
             lastseq[q["role"]]=s["seq"];rows.append(s)
             with (OUT/"reset-observations.jsonl").open("a",encoding="utf-8") as f:f.write(json.dumps(s)+"\n")
         refresh(q,prev,s)
     for q in (h,c):
         raw=tail(q)
         m=re.search(r"J3_RESET_(?:PILOT_REFUSED|FAIL_CLOSED)[^\r\n]*",raw)
         require(not m,m.group(0) if m else "")
 deadline=time.monotonic()+60;newpair=None
 while time.monotonic()<deadline:
     collect()
     if "J3_RESET_AUTH_RELEASE " in tail(h) and "J3_RESET_AP_RELEASE " in tail(c):
         newpair=live_pair(old)
         if newpair:break
     time.sleep(.075)
 require(newpair,"reset incomplete: no bilateral native release and new full-ready pair within 45s")
 nh,nc,newobs=newpair
 (OUT/"reset-postpair.json").write_text(json.dumps(dict(host=nh,client=nc,observations=newobs,host_receipt=read_shared(h["bridge"]/"input-ready.json"),client_receipt=read_shared(c["bridge"]/"input-ready.json")),indent=2))
 require(issued=={"host","client"},"new writer observations not both issued")
 H,Cc=tail(h),tail(c)
 def single(raw,pattern,label):
     hits=list(re.finditer(pattern,raw))
     require(len(hits)==1,label+" count="+str(len(hits)))
     return hits[0]
 ep2=ep+1
 used=single(H,r"J3_RESET_PILOT_USED epoch=(\d+)\b","used")
 before_rows=re.findall(r"J3_RESET_PILOT_BEFORE epoch=(\d+) player=(\d+) generation=(\d+) capsule=(\d+) local=(\d+) common=(\d+) next_native=(\d+)",H)
 require(len(before_rows)==2,"pilot before pair count")
 expect_before={(ep,pidH,sh["pawn_epoch"],ng_clock(sh,"host",pidH)["own_id"],1),(ep,pidC,sc["pawn_epoch"],ng_clock(sc,"client",pidC)["own_id"],0)}
 require({tuple(map(int,m[:5])) for m in before_rows}==expect_before and len({m[5:] for m in before_rows})==1,"pilot actual old pair mismatch")
 start=single(H,r"J3_RESET_PILOT_STARTED epoch=(\d+) id=([0-9A-Fa-f-]+)","started")
 rid=start[2];require(int(start[1])==int(used[1])==ep,"old epoch")
 def event(raw,marker,epoch,extra=""):
     return single(raw,marker+r" epoch="+str(epoch)+extra+r" id="+re.escape(rid)+r"\b",marker)
 awaitold=event(H,"J3_RESET_AWAIT_OLD_ACK",ep)
 oldclosed=event(Cc,"J3_RESET_CLIENT_OLD_CLOSED",ep)
 ack=event(H,"J3_RESET_OLD_ACK",ep)
 seal=single(H,r"GP020D32_RESET_SEAL epoch="+str(ep)+r" app_frame=(\d+) players=2 confirmed_events=\d+","old seal")
 fixture=event(H,"J3_RESET_NEW_FIXTURE_READY",ep2,r" seed=847")
 boot=single(H,r"J3_RESET_BOOTSTRAP epoch="+str(ep2)+r" native=(\d+) frame=1 neutral=2","bootstrap")
 snap=event(H,"J3_RESET_SNAPSHOT_INSTALLED",ep2,r" serial=1 tx=1")
 staged=event(H,"J3_RESET_RESUME_STAGED",ep2,r" common=2 native=(\d+) origin=(\d+)")
 observed=event(H,"J3_RESET_NATIVE_PAIR_OBSERVED",ep2,r" publish=(\d+) observed=(\d+)")
 agreed=event(H,"J3_RESET_RESUME_AGREED",ep2,r" common=2 native=(\d+)")
 apwait=event(Cc,"J3_RESET_RESUME_WAIT_NATIVE_AP",ep2,r" common=2 native=(\d+)")
 auth=event(H,"J3_RESET_AUTH_RELEASE",ep2,r" native=(\d+)")
 ap=event(Cc,"J3_RESET_AP_RELEASE",ep2,r" native=(\d+)")
 require(used.start()<seal.start()<awaitold.start()<start.start()<ack.start()<fixture.start()<boot.start()<snap.start()<staged.start()<observed.start()<agreed.start()<auth.start(),"host reset sequence")
 require(oldclosed.start()<apwait.start()<ap.start(),"client reset sequence")
 F=int(auth[1]);require(int(staged[1])==int(agreed[1])==int(apwait[1])==F and int(ap[1])>F and int(observed[2])==int(observed[1])+1 and int(boot[1])==int(staged[2]),"native release/origin mapping")
 ready2=single(H,r"J3H_READY player="+str(pidC)+r" epoch="+str(ep2)+r" protocol=5","new authority ready")
 agree2=single(Cc,r"J3H_CLIENT_AGREEMENT epoch="+str(ep2)+r" player="+str(pidC)+r" protocol=5","new client agreement")
 require(fixture.start()<ready2.start()<snap.start() and oldclosed.start()<agree2.start()<apwait.start(),"new agreement sequence")
 hd2=single(H,r"J3_SERVER_CONTENT tx=1 digest=([0-9a-f]{64})","new field digest")[1]
 cd2=single(Cc,r"J3_CLIENT_CONTENT tx=1 digest=([0-9a-f]{64})","new client field digest")[1]
 require(hd2==cd2,"new field digest mismatch")
 single(H,r"J3_SERVER_CLIENT_INSTALLED player="+str(pidC)+r" tx=1 serial=1\b","new install receipt")
 single(Cc,r"J3_CUTOVER_PRESENTED serial=1 tx=1 ","new presentation")
 require(re.findall(r"GP020D32_COMMON frame=(\d+) native_frame=(\d+) players=(\d+)",H[seal.end():boot.start()])==[("1",boot[1],"2")],"old or premature domain step")
 require(not re.search(r"GP020D32_COMMON frame=\d+",H[boot.end():auth.start()]),"domain advanced during hold")
 # Require real authoritative frame stream after F and live AP prediction.
 def frames():
     H2=tail(h);C2=tail(c)
     after=H2[H2.index("J3_RESET_AUTH_RELEASE "):]
     stream=[tuple(map(int,x)) for x in re.findall(r"GP020D32_COMMON frame=(\d+) native_frame=(\d+) players=(\d+)",after)]
     require(all(p==2 and n==F+k-2 for k,n,p in stream),"non-monotonic common/native continuation")
     require(all(b[0]==a[0]+1 for a,b in zip(stream,stream[1:])),"duplicate or missing common frame")
     if len(stream)<60 or stream[0]!=(2,F,2):return False
     for pid in (pidH,pidC):
         if not re.search(r"GP020D32_COMMIT player_id="+str(pid)+r" role=3 native_frame="+str(F)+r"[^\r\n]*resim=0[^\r\n]*seed_epoch="+str(ep2)+r" seed_frame=2\b",after):return False
     if not re.search(r"J3H_CLIENT_PREDICT epoch="+str(ep2)+r" frame=\d+",C2):return False
     own=ng_clock(nc,"client",pidC)["own_id"]
     archives=lambda raw,loading:[tuple(map(int,x)) for x in re.findall(archive_re,raw) if int(x[0])==loading and int(x[1])==ep2 and int(x[4])==own and int(x[2])>=2 and int(x[7])==1]
     host_saves={x[1:] for x in archives(H2,0)}
     return bool(host_saves.intersection(x[1:] for x in archives(C2,1)))
 deadline=time.monotonic()+8
 while time.monotonic()<deadline:
     collect()
     if frames():break
     time.sleep(.09)
 require(frames(),"60 consecutive resumed frames / pair native commits / actual NP5 save-load not proven")
 record("RESET_NATIVE_RELEASE",True,old_epoch=ep,new_epoch=ep2,reset_id=rid,first_native=F,field_digest=hd2,old_pair=pair,new_pair=newobs)
 # One independent real motion pulse per role; same new generation and native seeds.
 for q,pid in ((h,pidH),(c,pidC)):
     owned_census();z=live_pair(old);require(z,"new live pair lost before movement")
     index=0 if q is h else 1
     state0=z[index];x0=state0["state"]["position_cm"]["x"]
     host0=next(x for x in dyn(z[0])["actual_roots"] if x["player_id"]==pid)["x"]
     base_frame=ng_clock(z[index],q["role"],pid)["seed_frame"]
     driven=False
     def during_pulse(_):
         nonlocal driven
         sample=state(h)
         if sample:
             own=ng_clock(z[index],q["role"],pid)["own_id"]
             driven=driven or any(o.get("pawn") and o.get("player_id")==pid and o.get("id")==own and o.get("world_epoch")==ep2 and o.get("world_frame",0)>base_frame and o.get("drive_intent") and abs(o.get("target_x_mps",0))>.01 for o in dyn(sample).get("objects",[]))
             if driven:
                 (OUT/("reset-motion-drive-"+q["role"]+".json")).write_text(json.dumps(sample,indent=2))
         return False
     post(q,"D",.35,during_pulse)
     deadline=time.monotonic()+3;motion=hostmotion=0.;last=None
     while time.monotonic()<deadline:
         collect();v=live_pair(old)
         if v:
             last=v[index]
             with (OUT/('reset-motion-'+q['role']+'.jsonl')).open('a',encoding='utf-8') as f:f.write(json.dumps(dict(host=v[0],client=v[1]))+'\n')
             motion=max(motion,abs(last["state"]["position_cm"]["x"]-x0))
             hostmotion=max(hostmotion,abs(next(x for x in dyn(v[0])["actual_roots"] if x["player_id"]==pid)["x"]-host0))
             own=ng_clock(v[index],q["role"],pid)["own_id"]
             driven=driven or any(o.get("pawn") and o.get("player_id")==pid and o.get("id")==own and o.get("world_epoch")==ep2 and o.get("world_frame",0)>base_frame and o.get("drive_intent") and abs(o.get("target_x_mps",0))>.01 for o in dyn(v[0]).get("objects",[]))
             if motion>5 and hostmotion>5 and driven:break
         time.sleep(.09)
     record("RESET_NATIVE_MOTION_"+q["role"],motion>5 and hostmotion>5 and driven,local_cm=motion,authority_cm=hostmotion,drive_observed=driven,player=pid,generation=state0["pawn_epoch"])
     require(motion>5 and hostmotion>5 and driven,"real resumed motion not proven "+q["role"])
 require(frames() and live_pair(old),"new pair/continuation lost after movement")
 collect()
 record("RESET_MP_SCOPED",True,reset_id=rid,old_epoch=ep,new_epoch=ep2,host_pid=h["p"].pid,client_pid=c["p"].pid,scope="native reset and bilateral movement; no late join or H04 claim")
 status='RESET_MP_PASS_SCOPED'

try:
 run_reset()
except Exception as e:
 reason=str(e);status='FAIL_RUNTIME' if verdict.get('domain') or verdict.get('F9') else 'NOT_RUN';log('STOP',reason=reason);print(traceback.format_exc(),flush=True)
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
 (out/'runtime-result.json').write_text(json.dumps(result,indent=2))
 print('RUNTIME_RESULT',str(out/'runtime-result.json'),status,reason,result['slotReleased'],flush=True)
 if not result['slotReleased']:print('SLOT NOT RELEASED: nie uruchamiaj kolejnego testu.',flush=True)
