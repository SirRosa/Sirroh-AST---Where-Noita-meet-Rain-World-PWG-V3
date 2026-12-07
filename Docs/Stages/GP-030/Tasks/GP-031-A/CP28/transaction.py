import pathlib,hashlib,json,shutil,os,stat,subprocess,datetime,sys,time,traceback,re
P=pathlib.Path
p=P("D:/PWG");package=P("D:/PWGT/A2CP28");r=package;stage=package/"Stage"
def sha(f):
 with f.open("rb") as s:return hashlib.file_digest(s,"sha256").hexdigest()
def safe(f):
 assert not f.is_symlink() and not (f.exists() and f.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT),str(f)
def stamp():return datetime.datetime.now().astimezone().isoformat()
def save(n,x):
 dest=r/n;tmp=dest.with_suffix(dest.suffix+".tmp");tmp.write_text(json.dumps(x,indent=2),encoding="utf-8");os.replace(tmp,dest)
def state(s,**kw):
 x=dict(state=s,time=stamp(),**kw);save("transaction.json",x);print(json.dumps(x),flush=True)
def inventory(root):
 out={}
 if root.exists():
  safe(root)
  for f in root.rglob("*"):
   safe(f)
   if f.is_file():out[f.relative_to(root).as_posix()]=[f.stat().st_size,sha(f)]
 return out
def census():
 cmd="$p=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\\.exe$|^link\\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance')}); Write-Output $p.Count; $p | Select-Object ProcessId,ParentProcessId,Name,CommandLine | Format-List"
 raw=subprocess.check_output(["powershell","-NoProfile","-NonInteractive","-Command",cmd],text=True,timeout=25)
 n=int(raw.splitlines()[0].strip())
 with (r/"census.log").open("a",encoding="utf-8") as f:f.write(stamp()+"\n"+raw+"\n")
 if n:print("CENSUS_BUSY",raw,flush=True)
 return n
def saves():return {n:inventory(p/n) for n in ("Saved/SaveGames","Saved/PWGv3Persistence")}
def pin(f):
 b=f.read_bytes();return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
assert sys.argv==[sys.argv[0],"--cp28-compile-once"]
assert not (r/"transaction.json").exists()
assert sha(package/"manifest.json")=="12256d609ed7e03be2e631229ea335da5874c3b737d8b982fcc9cef427b6b1cc"
m=json.loads((package/"manifest.json").read_text());files=m["files"];base={x["path"]:x["sha256"] for x in m["base"]}
assert m["source"]=="e030fdfb73c25cc90f2f2b8a06ae17f3d0ee1db4" and len(base)==116 and len(files)==57
assert len([x for x in files if x["before"]])==31
safe(p);safe(r);safe(stage);assert census()==0
assert all(sha(p/n)==v for n,v in base.items())
assert all(sha(p/x["path"])==x["sha256"] for x in m["dlls"])
assert {f.relative_to(stage).as_posix() for f in stage.rglob("*") if f.is_file()}=={x["path"] for x in files}
dirs=set()
for x in files:
 n=x["path"];dst=p/n;src=stage/n
 assert dst.resolve().is_relative_to(p/"Plugins/AST_PWGv3/Source/AST_PWGv3") or n=="Plugins/AST_PWGv3/AST_PWGv3.uplugin"
 safe(dst);safe(src);assert sha(src)==x["after"] and pin(src)==x["blob"],n
 assert (not dst.exists()) if x["before"] is None else sha(dst)==x["before"]==base[n],n
 for a in dst.parents:
  if a==p:break
  safe(a)
  if not a.exists():dirs.add(a.relative_to(p).as_posix())
protected={n:sha(p/n) for n in ("AST_V1_18.uproject","Config/DefaultEngine.ini","Plugins/AST_PWGv3/AST_PWGv3.uplugin","Plugins/AST_PWGv3/Content/Maps/L_PWGv3_Sandbox.umap","Plugins/AST_PWGv3/Content/GP030A3/M_TerrainA3.uasset","Binaries/Win64/UnrealEditor-AST_V1_18.dll")}
protected.update(m["assets"])
assert all(sha(p/n)==v for n,v in m["assets"].items())
oldpins=json.loads(P("D:/PWG-TestResults/GP-030/GP030-POSTASTRA-MP-01/physical-inputs.json").read_text())
assert all(sha(p/n)==v for n,v in oldpins.items()),"prior actual 134 input drift"
savebefore=saves()
assert {n:v[1] for n,v in savebefore["Saved/SaveGames"].items()}=={"PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68","SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513"}
assert not savebefore["Saved/PWGv3Persistence"]
roots={p}|{f.parent for f in (p/"Plugins").rglob("*.uplugin")}
trees=sorted((q/n).relative_to(p).as_posix() for q in roots for n in ("Binaries","Intermediate") if (q/n).is_dir())
absent=sorted((q/n).relative_to(p).as_posix() for q in roots for n in ("Binaries","Intermediate") if not (q/n).exists())
assert len(trees)==14 and len(set(trees))==len(trees),trees
for n in trees:assert not any((p/n).is_relative_to(p/k) for k in trees if k!=n)
size=sum(f.stat().st_size for n in trees for f in (p/n).rglob("*") if f.is_file());free=shutil.disk_usage(p).free;peak=2*size+4*1024**3
assert free>=40*1024**3 and free-peak>=20*1024**3
save("budget.json",dict(owner="GP-031-A2",trialCount=1,treeBytes=size,freeBefore=free,oneTrialPeak=peak,remaining=free-peak,reserve=20*1024**3))
backup=r/"RollbackTrees";working=r/"WorkingTrees"
assert not backup.exists() and not working.exists()
build=P("D:/0 Sirro/UE 5.8.1/UE_5.8/Engine/Build/BatchFiles/Build.bat")
assert build.is_file()
outpaths=["Binaries/Win64/AST_V1_18Editor.target","Binaries/Win64/UnrealEditor.modules","Binaries/Win64/UnrealEditor-AST_V1_18.dll","Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll","Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor.modules","Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll"]
basebins={n:sha(p/n) for n in outpaths}
orig={};moved=[];overlaid=[];rc=None;failure=None;candidate=None
save("rollback-manifest.json",dict(files=files,dirs=sorted(dirs),trees=trees,absent=absent,protected=protected,savebefore=savebefore,baselineBinaries=basebins,prior134=oldpins))
try:
 for x in files:
  if x["before"]:
   dest=r/"Preimage"/x["path"];dest.parent.mkdir(parents=True,exist_ok=True)
   shutil.copy2(p/x["path"],dest);assert sha(dest)==x["before"]
 state("ADMITTED",source=116,stage=57,treeCount=len(trees),free=free)
 for n in trees:
  orig[n]=inventory(p/n)
 save("tree-preimages.json",dict(trees=orig,absent=absent))
 assert census()==0,"foreign build/runtime present before swap"
 for n in trees:
  src=p/n;dst=backup/n;dst.parent.mkdir(parents=True,exist_ok=True);assert not dst.exists()
  src.rename(dst);moved.append(n);state("TREE_MOVED",moved=moved)
  shutil.copytree(dst,src,copy_function=shutil.copy2);assert inventory(src)==orig[n],n
 state("TREES_SECURED",count=len(moved),inventorySHA256=sha(r/"tree-preimages.json"))
 drift=[n for n,v in base.items() if sha(p/n)!=v]
 assert not drift,("source drift before overlay",drift)
 count=census();assert count==0,("process census before overlay",count)
 for x in files:
  dst=p/x["path"];assert (not dst.exists()) if x["before"] is None else sha(dst)==x["before"]
  dst.parent.mkdir(parents=True,exist_ok=True);overlaid.append(x)
  shutil.copy2(stage/x["path"],dst);os.utime(dst,None);assert sha(dst)==x["after"]
 assert all(sha(p/x["path"])==x["after"] for x in files) and saves()==savebefore
 env=os.environ.copy();env["PWGV3_BOX2D_VERSION"]="3.2.0"
 cmd='"'+str(build)+'" AST_V1_18Editor Win64 Development -Project="D:/PWG/AST_V1_18.uproject" -NoUBTMakefiles -ForceRulesCompile -NoEngineChanges -NoHotReloadFromIDE -MaxParallelActions=2 -Log="D:/PWGT/A2CP28/UBT.log"'
 with (r/"build.stdout.log").open("wb") as log:
  proc=subprocess.Popen(cmd,shell=True,cwd=str(p),env=env,stdout=log,stderr=subprocess.STDOUT);state("BUILD_STARTED",pid=proc.pid,command=cmd,env="PWGV3_BOX2D_VERSION=3.2.0")
  rc=proc.wait()
 state("BUILD_EXIT",exit=rc)
 if rc!=0:raise RuntimeError("UBT_EXIT_"+str(rc))
 raw=(r/"build.stdout.log").read_text(encoding="utf-8-sig",errors="replace");ubt=(r/"UBT.log").read_text(encoding="utf-8-sig",errors="replace")
 assert "Result: Succeeded" in raw or "Result: Succeeded" in ubt
 assert "Link [x64] UnrealEditor-AST_PWGv3.dll" in raw or "Link [x64] UnrealEditor-AST_PWGv3.dll" in ubt
 assert "F5NativeAdapterUE.cpp" in raw or "F5NativeAdapterUE.cpp" in ubt
 proofroot=p/"Plugins/AST_PWGv3/Intermediate/Build/Win64/x64/UnrealEditor/Development/AST_PWGv3"
 assert "Box2D-3.2.0/include" in (proofroot/"AST_PWGv3.Shared.rsp").read_text()
 assert "#define PWGV3_WITH_BOX2D32 1" in (proofroot/"Definitions.AST_PWGv3.h").read_text()
 assert "Box2D-3.2.0/lib/Win64/box2d.lib" in (proofroot/"UnrealEditor-AST_PWGv3.dll.rsp").read_text()
 proof={}
 for n in ("AST_PWGv3.Shared.rsp","Definitions.AST_PWGv3.h","UnrealEditor-AST_PWGv3.dll.rsp","PWGv3DynamicPlayground.cpp.obj.rsp","PWGv3PlanarMode.cpp.obj.rsp","F5NativeAdapterUE.cpp.obj.rsp"):
  f=proofroot/n;dest=r/"BuildProof"/n;dest.parent.mkdir(exist_ok=True);shutil.copy2(f,dest);assert sha(dest)==sha(f);proof[n]=sha(dest)
 assert "Compile [x64] PWGv3DynamicPlayground.cpp" in raw and "Compile [x64] PWGv3PlanarMode.cpp" in raw
 assert sha(p/outpaths[-1])!=basebins[outpaths[-1]]
 out={}
 for n in outpaths:
  f=p/n;dest=r/"Candidate"/n;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(f,dest);assert sha(dest)==sha(f)
  out[n]=dict(sha256=sha(dest),bytes=dest.stat().st_size,baselineSHA256=basebins[n])
 candidate=dict(sourceIdentity=m["source"],stageManifestSHA256=sha(package/"manifest.json"),inputs={**base,**{x["path"]:x["after"] for x in files}},outputs=out,buildExit=rc,buildLogSHA256=sha(r/"build.stdout.log"),UBTLogSHA256=sha(r/"UBT.log"),actualPluginLink=True,box2d="3.2.0",responseHashes=proof,box2dLibSHA256=sha(p/"Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/lib/Win64/box2d.lib"))
 save("candidate-manifest.json",candidate);state("CANDIDATE_RETAINED",manifest=sha(r/"candidate-manifest.json"))
except BaseException as e:
 failure=type(e).__name__+": "+str(e);print("FIRST_FAILURE",failure,flush=True);(r/"failure.txt").write_text(traceback.format_exc(),encoding="utf-8");traceback.print_exc()
finally:
 try:
  for _ in range(15):
   if census()==0:break
   time.sleep(2)
  else:raise RuntimeError("active UE/BUILD; preserve original rollback trees")
  for x in reversed(overlaid):
   dst=p/x["path"]
   if x["before"] is None:
    if dst.exists():
     assert sha(dst)==x["after"],str(dst)
     dest=r/"ReturnedNewSources"/x["path"];dest.parent.mkdir(parents=True,exist_ok=True);assert not dest.exists();dst.rename(dest)
   else:shutil.copy2(r/"Preimage"/x["path"],dst);assert sha(dst)==x["before"]
  for n in sorted(dirs,key=lambda n:len(P(n).parts),reverse=True):
   q=p/n
   if q.is_dir() and not any(q.iterdir()):q.rmdir()
  for n in reversed(moved):
   dst=p/n;original=backup/n;assert original.is_dir()
   if dst.exists():
    target=working/n;target.parent.mkdir(parents=True,exist_ok=True);assert not target.exists();dst.rename(target)
   original.rename(dst);assert inventory(dst)==orig[n],n
  if moved:
   for n in absent:
    dst=p/n
    if dst.exists():
     target=working/n;target.parent.mkdir(parents=True,exist_ok=True);assert not target.exists();dst.rename(target)
  assert all(sha(p/n)==v for n,v in oldpins.items())
  assert all(sha(p/n)==v for n,v in base.items()) and all(not (p/x["path"]).exists() for x in files if x["before"] is None)
  assert all(sha(p/n)==v for n,v in basebins.items()) and all(sha(p/n)==v for n,v in protected.items()) and saves()==savebefore
  assert census()==0
  state("RESTORED_SLOT_RELEASED",buildExit=rc,failure=failure,source=116,newAbsent=26,restoredTrees=len(moved),processes=0,protected=len(protected),saves=savebefore,baselineBinaries=basebins,freeAfter=shutil.disk_usage(p).free,candidateManifestSHA256=sha(r/"candidate-manifest.json") if candidate else None)
 except BaseException as e:
  state("STOP_ROLLBACK_PENDING",buildExit=rc,failure=failure,rollbackError=str(e),moved=moved);raise
sys.exit(0 if rc==0 and not failure else 2)