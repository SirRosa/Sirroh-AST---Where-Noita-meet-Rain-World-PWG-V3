import pathlib,hashlib,json,shutil,os,stat,subprocess,datetime,sys,traceback,time,zipfile,ast,re
p=pathlib.Path(r'D:\PWG');old=pathlib.Path(r'D:\PWGT\D13-COMMON-BUILD-03');r=pathlib.Path(r'D:\PWGT\D13-CP04-H03-LOGOUT-05')
run='20261204-D13-CP04-H03Logout05';root=p/'Saved/ChatGPT/PWGv3/GP-010'/run;R=root/'GP-010-F'
dllrel='Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll';dl=p/dllrel;new=old/'Candidate/UnrealEditor-AST_PWGv3.dll'
oldsha='967cab2bcc03f19e6dae6610a9c744b8f9de867272020406e92cb61bf3f24758';newsha='69a9e9a7188ed2db8fc7b2ffb5c68c1457435d66234f7ef688f930694455d901'
def sha(f):
 with f.open('rb') as s:return hashlib.file_digest(s,'sha256').hexdigest()
def safe(f):
 assert not f.is_symlink() and not (f.exists() and f.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT),str(f)
def stamp():return datetime.datetime.now().astimezone().isoformat()
def state(s,**kw):
 x=dict(state=s,time=stamp(),**kw);(r/'transaction.json').write_text(json.dumps(x,indent=2),encoding='utf-8');print(json.dumps(x),flush=True)
def census():
 cmd="$p=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\\.exe$|^link\\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance')}); Write-Output $p.Count"
 return int(subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',cmd],text=True,timeout=25).strip())
def saves():return {str(f.relative_to(p)):sha(f) for f in (p/'Saved/SaveGames').rglob('*') if f.is_file()}
assert sys.argv==[sys.argv[0],'--execute-d13-cp04-h03-logout05'],'explicit authorized execution only'
assert not (r/'transaction.json').exists() and not root.exists();safe(p);safe(r)
assert census()==0;free=shutil.disk_usage(p).free;assert free>=30*1024**3
assert (p/'AST_V1_18.uproject').is_file()
enginepath=pathlib.Path(r'D:\0 Sirro\UE 5.8.1\UE_5.8')
for n in ('UnrealEditor.exe','UnrealEditor-Cmd.exe'):assert (enginepath/'Engine/Binaries/Win64'/n).is_file()
subprocess.run(['py','-3.10','-B','-c','import ctypes,msvcrt;print("PY310_OK")'],check=True,timeout=10)
assert sha(old/'transaction.json')=='6fb54771f90ef1f24116a4a2ab20a93828f6ff867a4d8638675578102988e1a7'
assert sha(new)==newsha and sha(dl)==oldsha
assert sha(old/'Candidate/UnrealEditor.modules')==sha(dl.parent/'UnrealEditor.modules')=='6fb0ebfe9e93f1872544c462bc0c91665d9dd617ac5618421756818f637b1685'
assert sha(old/'rollback-manifest.json')=='5d9bc2b2430b67c5737d753fbc80f9dc75296c385f53de66a451c9eda04e70bf'
m=json.loads((old/'rollback-manifest.json').read_text());files=m['files'];assert len(files)==98 and sum(x['before']!='ABSENT' for x in files)==9
asset_rel='Plugins/AST_PWGv3/Content/GP030A3/M_TerrainA3.uasset'
asset_source=r/'M_TerrainA3.uasset'
asset_sha='54264da8540a44990bda5f71bba89bf06ccd7d3bae4dde25a75e91f622db77b5'
assert sha(asset_source)==asset_sha and asset_source.stat().st_size==5843
assert not (p/asset_rel).exists() and not (p/asset_rel).parent.exists()
safe((p/asset_rel).parent);safe(asset_source)
files=files+[dict(path=asset_rel,before='ABSENT',afterSHA256=asset_sha)]
m['dirs']=m['dirs']+[str(pathlib.PurePosixPath(asset_rel).parent)]
def staged(x):return asset_source if x['path']==asset_rel else old/'Stage'/x['path']
protected=m['protected'];assert len(protected)==20
for x in protected:assert sha(p/x['path'])==x['sha256'],x['path']
for x in files:
 f=p/x['path'];safe(f);assert f.resolve().is_relative_to(p)
 for a in f.parents:
  if a==p:break
  safe(a)
 assert sha(staged(x))==x['afterSHA256'],x['path']
 if x['before']=='ABSENT':assert not f.exists(),str(f)
 else:assert sha(f)==sha(old/'Preimage'/x['path'])==x['beforeSHA256'],str(f)
mapfile=p/'Plugins/AST_PWGv3/Content/Maps/L_PWGv3_Sandbox.umap';assert sha(mapfile)==m['mapSHA256']
before=saves();assert before=={x['path']:x['sha256'] for x in json.loads((r/'package'/'production-before.json').read_text())}
for a in root.parents:
 if a==p:break
 safe(a)
created_parent=[a for a in root.parents if a.is_relative_to(p/'Saved') and not a.exists()]
package=r/'package'
manifest=json.loads((r/'package-pins.json').read_text())
assert manifest['build']=='e73ae38bc7a59c8de8d2fa1e9d8027bed8f9b17f'
assert sha(pathlib.Path(__file__))==manifest['runner']
assert manifest["dll"]==newsha and manifest["modules"]==sha(old/"Candidate/UnrealEditor.modules")
for n,h in manifest['files'].items():assert sha(package/n)==h,n
candidate=json.loads((package/'candidate.json').read_text())
assert len(candidate)==156
for x in files:assert candidate[x['path']]==x['afterSHA256'],x['path']
assert candidate[dllrel]==newsha
for rel,expected in candidate.items():
 if rel in {x['path'] for x in files} or rel==dllrel:continue
 assert sha(p/rel)==expected,rel
pre=r/'baseline.dll';shutil.copy2(dl,pre);assert sha(pre)==oldsha
for x in files:
 if x['before']!='ABSENT':
  dest=r/'Preimage'/x['path'];dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(p/x['path'],dest);assert sha(dest)==x['beforeSHA256']
overlaid=[];dll_changed=False;runnerproc=None;phase='STAGING';failure=None;runtime_exit=None;probe_exit=None
def replace_exact(src,dst,expected):
 tmp=dst.with_name(dst.name+'.D13-H03LOGOUT05.pending')
 assert not tmp.exists(),str(tmp)
 try:
  shutil.copy2(src,tmp);assert sha(tmp)==expected,str(tmp)
  os.replace(tmp,dst)
 finally:
  if tmp.exists():
   safe(tmp);tmp.unlink()
def rollback():
 deadline=time.monotonic()+20
 while census()!=0 and time.monotonic()<deadline:time.sleep(1)
 assert census()==0,'active UE/build; rollback blocked'
 if dll_changed:
  assert sha(dl) in (newsha,oldsha);replace_exact(pre,dl,oldsha);assert sha(dl)==oldsha
 for x in reversed(overlaid):
  dst=p/x['path']
  if x['before']=='ABSENT':
   if dst.exists():assert sha(dst)==x['afterSHA256'];dst.unlink()
  else:
   assert sha(dst) in (x['afterSHA256'],x['beforeSHA256']),str(dst)
   replace_exact(r/'Preimage'/x['path'],dst,x['beforeSHA256']);assert sha(dst)==x['beforeSHA256']
 for name in sorted(m['dirs'],key=lambda x:len(pathlib.PurePosixPath(x).parts),reverse=True):
  q=p/name
  if q.is_dir() and not any(q.iterdir()):q.rmdir()
 for x in protected:assert sha(p/x['path'])==x['sha256'],x['path']
 assert sha(mapfile)==m['mapSHA256'] and saves()==before
 for rel,h in candidate.items():
  if rel in {x['path'] for x in files} or rel==dllrel:continue
  assert sha(p/rel)==h,rel
 assert all(not (p/x['path']).exists() if x['before']=='ABSENT' else sha(p/x['path'])==x['beforeSHA256'] for x in files)
 return dict(source=len(overlaid),dll=oldsha,protected=20,saves=len(before),processes=census())
def archive():
 if not root.exists():return dict(evidenceSHA256=None,evidenceFiles=0,ownedRunRemoved=True)
 out=r/'evidence.zip';count=0;raw={}
 with zipfile.ZipFile(out,'x',zipfile.ZIP_DEFLATED,compresslevel=5) as z:
  for f in root.rglob('*'):
   safe(f)
   if f.is_file() and (("Crashes" in f.parts and f.suffix.lower() in (".log",".xml",".json",".txt")) or f.suffix.lower()==".utrace" or (f.name in ("H03-client-PRE.png","H03-client-INPUT.png","H03-client-POST.png","logout-observations.json")) or f.name in ('UE.log','stdout.log','state.json','input-ready.json','c-input-ready.json','launch.json','verified.json','events.jsonl','summary.json','candidate.json','production-before.json') or f.name.startswith(('reset-','H-','host-','client-')) and f.suffix in ('.json','.jsonl')):
    assert f.stat().st_size<=256*1024**2,str(f)
    z.write(f,f.relative_to(root).as_posix());count+=1
    if f.suffix.lower()==".log":raw[f.relative_to(root).as_posix()]=sha(f)
 with zipfile.ZipFile(out) as z:assert z.testzip() is None
 moved=r/'disposable-run';assert not moved.exists();root.rename(moved)
 for q in created_parent:
  if q.is_dir() and not any(q.iterdir()):q.rmdir()
 return dict(evidenceSHA256=sha(out),evidenceBytes=out.stat().st_size,evidenceFiles=count,rawLogSHA256=raw,ownedRunRemoved=not root.exists())
def cleanup_owned():
 # Exact new UserDir token plus project/executable. No foreign PID termination.
 # Command-line inspection is only for the two owned role roots; never kill by process name alone.
 env=dict(os.environ,D12ROOT=str(root),D12PROJECT=str(p/'AST_V1_18.uproject'))
 ps=r"""$root=$env:D12ROOT; $project=$env:D12PROJECT; $targets=@("$root\GP-010-B\roles\host\1","$root\GP-010-B\roles\client\1"); $all=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match '^UnrealEditor(?:-Cmd)?\.exe$'}); foreach($q in $all){$cmd=$q.CommandLine; if(!$cmd -or $cmd.IndexOf($project,[StringComparison]::OrdinalIgnoreCase) -lt 0){continue}; $owned=$false;foreach($dir in $targets){$pat='(?i)(?:^|\s)"?-UserDir='+[regex]::Escape($dir)+'"?(?:\s|$)';if($cmd -match $pat){$owned=$true}};if(!$owned){continue};$current=Get-CimInstance Win32_Process -Filter ("ProcessId="+$q.ProcessId);if(!$current -or $current.CreationDate -ne $q.CreationDate -or $current.CommandLine -ne $cmd){continue};$proc=Get-Process -Id $q.ProcessId -ErrorAction SilentlyContinue;if($proc){Write-Output ("OWNED_CLEANUP "+$q.ProcessId);$proc.WaitForExit(8000) | Out-Null;if(!$proc.HasExited){Write-Output ("OWNED_FORCED_AFTER_TIMEOUT "+$q.ProcessId);$proc.Kill();$proc.WaitForExit(8000) | Out-Null}}}"""
 result=subprocess.run(['powershell','-NoProfile','-NonInteractive','-Command',ps],env=env,timeout=45,check=True,capture_output=True,text=True)
 print(result.stdout,flush=True)
def execute(name,args,seconds):
 global runnerproc
 log=r/(name+'.stdout.log')
 timed_out=False
 with log.open('wb') as f:
  runnerproc=subprocess.Popen(args,stdout=f,stderr=subprocess.STDOUT,cwd=str(p))
  state(name+'_STARTED',pid=runnerproc.pid)
  deadline=time.monotonic()+seconds
  while runnerproc.poll() is None:
   if time.monotonic()>deadline or shutil.disk_usage(p).free<20*1024**3:
    timed_out=True;(R/'resource.stop').touch();print('STOP_REQUESTED',name,flush=True)
    try:runnerproc.wait(timeout=30)
    except subprocess.TimeoutExpired:
     cleanup_owned()
     try:runnerproc.wait(timeout=15)
     except subprocess.TimeoutExpired:runnerproc.terminate();runnerproc.wait(timeout=10)
    break
   time.sleep(1)
  rc=runnerproc.wait();runnerproc=None
 if timed_out or rc!=0:
  cleanup_owned()
  if timed_out and rc==0:rc=124
 print(name+'_EXIT',rc,flush=True);return rc

try:
 (r/'rollback-manifest.json').write_text(json.dumps(dict(files=files,dirs=m['dirs'],protected=protected,mapSHA256=m['mapSHA256'],saves=before,baselineDLL=oldsha,stagedDLL=newsha),indent=2),encoding='utf-8')
 state('ADMITTED',source=99,preimages=9,absent=90,material=asset_sha,dll=newsha,free=free,run=str(root),noBuild=True)
 assert census()==0
 for dst in [dl,*[p/x['path'] for x in files]]:
  assert not dst.with_name(dst.name+'.D13-H03LOGOUT05.pending').exists(),str(dst)
 R.mkdir(parents=True,exist_ok=False)
 for n,h in manifest['files'].items():
  shutil.copy2(package/n,R/n);assert sha(R/n)==h,n
 for x in files:
  f=p/x['path'];assert not f.exists() if x['before']=='ABSENT' else sha(f)==x['beforeSHA256'],x['path']
 for x in files:
  f=p/x['path'];f.parent.mkdir(parents=True,exist_ok=True);overlaid.append(x);replace_exact(staged(x),f,x['afterSHA256']);assert sha(f)==x['afterSHA256']
 dll_changed=True;replace_exact(new,dl,newsha);assert sha(dl)==newsha
 assert all(sha(p/k)==v for k,v in candidate.items()),'candidate pin drift'
 assert census()==0
 engine=r'D:\0 Sirro\UE 5.8.1\UE_5.8';common=['--project',str(p),'--engine',engine,'--run',run,'--dll-sha',newsha]
 phase='PREPROBE';probe_exit=execute('PREPROBE',['py','-3.10','-B','-u',str(R/'preprobe_f2.py'),*common,'--roles','host:1,client:1'],160)
 assert probe_exit==0,'PREPROBE_EXIT_'+str(probe_exit)
 for role in ('host','client'):
  v=json.loads((R/'preprobes'/(role+'-1')/'verified.json').read_text());assert v['exit']==0 and v['dll_sha']==newsha and pathlib.Path(v['root'])==root/'GP-010-B'/'roles'/role/'1'
 assert census()==0
 phase='H03';runtime_exit=execute('H03',['py','-3.10','-B','-u',str(R/'j3_mp_probe.py'),*common,'--commit','e73ae38bc7a59c8de8d2fa1e9d8027bed8f9b17f','--mode','mp','--backend','D32','--h03-jump-trace'],420)
 if runtime_exit:failure='H03_EXIT_'+str(runtime_exit)
 else:
  summary=json.loads((R/'regression-mp-1'/'summary.json').read_text());assert summary['failure'] is None and summary['build']==newsha and any(x['label']=='H03_CP109_CONTACT_OBSERVATIONS' and x['pass_'] is True for x in summary['results']),'missing actual scoped result'
except Exception as e:
 failure=phase+': '+str(e);print(traceback.format_exc(),flush=True)
 if runnerproc is not None and runnerproc.poll() is None:
  (R/'resource.stop').touch();cleanup_owned();runnerproc.terminate();runnerproc.wait(timeout=10)
finally:
 try:
  rec=rollback();ev=archive();state('RESTORED_SLOT_RELEASED',verdict=('PASS_MP_SCOPED' if failure is None and runtime_exit==0 else 'NOT_ACCEPTED'),failure=failure,preprobeExit=probe_exit,runtimeExit=runtime_exit,**rec,**ev,rollbackManifestSHA256=sha(r/'rollback-manifest.json'),free=shutil.disk_usage(p).free)
 except Exception as e:
  print(traceback.format_exc(),flush=True);state('STOP_RESTORE_OR_EVIDENCE_PENDING',failure=failure,error=str(e));sys.exit(3)
sys.exit(0 if not failure else 2)
