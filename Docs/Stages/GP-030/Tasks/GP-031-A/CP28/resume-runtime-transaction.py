import pathlib,hashlib,json,shutil,os,stat,subprocess,datetime,sys,traceback
P=pathlib.Path
p=P("D:/PWG");r=P("D:/PWGT/A2CP28")
def sha(f):
 with f.open("rb") as s:return hashlib.file_digest(s,"sha256").hexdigest()
def read(f):return json.loads(f.read_text(encoding="utf-8-sig"))
def safe(f):
 for a in (f,*f.parents):
  if a.exists():assert not a.is_symlink() and not a.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT,str(a)
def stamp():return datetime.datetime.now().astimezone().isoformat()
def saves():return {f.relative_to(p).as_posix():sha(f) for n in ("Saved/SaveGames","Saved/PWGv3Persistence") for f in (p/n).rglob("*") if f.is_file()}
def census():
 cmd="$p=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\\.exe$|^link\\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance')}); Write-Output $p.Count; $p | Select-Object ProcessId,ParentProcessId,Name,CommandLine | Format-List"
 raw=subprocess.check_output(["powershell","-NoProfile","-NonInteractive","-Command",cmd],text=True,timeout=25)
 with (o/"census.log").open("a",encoding="utf-8") as f:f.write(stamp()+"\n"+raw+"\n")
 return int(raw.splitlines()[0].strip())
def record(state,**kw):
 x=dict(state=state,time=stamp(),side=side,**kw);(o/"transaction.json").write_text(json.dumps(x,indent=2));print(json.dumps(x),flush=True)
assert len(sys.argv)==2 and sys.argv[1] in ("128","256");side=int(sys.argv[1]);assert side in (128,256)
assert sha(r/"candidate-manifest.json")=="892bfd85b4ef723ee5c8c5fd696446891b82483fdffc5187fb8b01c7e356159f"
assert sha(r/"transaction.json")=="aa3eabdd7db7eb7a82de2e1abd89837ee2ed7cf78070735a196b2901a9d2e9f1"
assert sha(r/"resume-mp.py")=="b97249ec1fbdbcb07fcfc56e04867953946b13adb618b58943838e7573570dcd"
assert sha(r/"manifest.json")=="12256d609ed7e03be2e631229ea335da5874c3b737d8b982fcc9cef427b6b1cc"
q=read(r/"candidate-manifest.json");m=read(r/"manifest.json");t=read(r/"transaction.json")
assert q["sourceIdentity"]=="e030fdfb73c25cc90f2f2b8a06ae17f3d0ee1db4" and q["buildExit"]==0 and q["actualPluginLink"] and q["box2d"]=="3.2.0"
assert t["state"]=="RESTORED_SLOT_RELEASED" and t["buildExit"]==0
assert all(sha(r/"Candidate"/n)==x["sha256"] for n,x in q["outputs"].items())
assert all(sha(r/"Stage"/x["path"])==x["after"] for x in m["files"])
assert all(sha(p/x["path"])==x["sha256"] for x in m["base"])
assert all(not (p/x["path"]).exists() for x in m["files"] if x["before"] is None)
pins=read(P("D:/PWG-TestResults/GP-030/GP030-POSTASTRA-MP-01/physical-inputs.json"))
assert all(sha(p/n)==v for n,v in pins.items())
before=saves();assert before=={"Saved/SaveGames/PWGv2_asd.sav":"e968af6ad68a9f5034ce86fc8128ed8950174387fdd8866bc458c1627b831d68","Saved/SaveGames/SirrohCharacter.sav":"7855e71d5b468f8f9841ad297b6af23779d55eb1511fc1e8e0d32de5ffae1513"}
dllrel="Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll";dll=p/dllrel
desc="Plugins/AST_PWGv3/AST_PWGv3.uplugin"
delta={x["path"]:x for x in m["files"]}
assert desc in delta and delta[desc]["before"]==sha(p/desc)
assert all(sha(p/n)==v for n,v in m["assets"].items())
changed_paths={n:(r/"Candidate"/n,x["baselineSHA256"],x["sha256"]) for n,x in q["outputs"].items() if x["sha256"]!=x["baselineSHA256"]}
assert dllrel in changed_paths
changed_paths[desc]=(r/"Stage"/desc,delta[desc]["before"],delta[desc]["after"])
assert all(sha(p/n)==x["baselineSHA256"] for n,x in q["outputs"].items())
safe(p);safe(dll);safe(r)
assert not (r/("RecoveredMP"+str(side))).exists()
o=r/("RecoveredMP"+str(side)+"-transaction");o.mkdir(exist_ok=False)
assert census()==0,"UE/BUILD occupied"
free=shutil.disk_usage(p).free;assert free>=23*1024**3
backups={}
for i,(n,(src,pre,post)) in enumerate(changed_paths.items()):
 dst=p/n;safe(dst);safe(src);assert sha(dst)==pre and sha(src)==post
 backup=o/("original-"+str(i));staged=o/("candidate-"+str(i))
 shutil.copy2(dst,backup);shutil.copy2(src,staged);assert sha(backup)==pre and sha(staged)==post
 backups[n]=(backup,staged,pre,post)
record("ADMITTED",free=free,peak=3*1024**3,reserve=20*1024**3,paths={n:[x[2],x[3]] for n,x in backups.items()})
changed=[];rc=None;failure=None;status=None
try:
 assert census()==0
 for n,(backup,staged,pre,post) in backups.items():
  dst=p/n;assert sha(dst)==pre
  os.replace(staged,dst);changed.append(n);assert sha(dst)==post
 assert all(sha(p/n)==v for n,v in m["assets"].items())
 with (o/"controller.stdout.log").open("wb") as f:
  proc=subprocess.Popen([sys.executable,"-B","-u",str(r/"resume-mp.py"),str(side)],cwd=str(p),stdout=f,stderr=subprocess.STDOUT)
  record("MP_STARTED",pid=proc.pid,run="20261207-A2-CP28-F5-RESUME-"+str(side)+"-R01")
  rc=proc.wait()
 result=read(r/("RecoveredMP"+str(side))/"runtime-result.json");status=result["status"]
 assert result["commit"]==q["sourceIdentity"] and result["scaledSide"]==side and result["slotReleased"] and result["protectedSavesUnchanged"] and result["inputsUnchanged"]
except BaseException as e:
 failure=type(e).__name__+": "+str(e);(o/"failure.txt").write_text(traceback.format_exc());print("FIRST_FAILURE",failure,flush=True)
finally:
 try:
  assert census()==0,"active UE/BUILD: preserve overlay and preimage"
  for n in reversed(changed):
   backup,staged,pre,post=backups[n];dst=p/n
   assert sha(dst)==post,"unexpected candidate modification"
   tmp=backup.with_suffix(".restore");shutil.copy2(backup,tmp);assert sha(tmp)==pre;os.replace(tmp,dst)
  assert all(sha(p/n)==v for n,v in m["assets"].items())
  assert all(sha(p/n)==v for n,v in pins.items())
  assert all(sha(p/n)==x["baselineSHA256"] for n,x in q["outputs"].items())
  assert all(sha(p/x["path"])==x["sha256"] for x in m["base"])
  assert saves()==before and census()==0
  record("RESTORED_SLOT_RELEASED",controllerExit=rc,runtimeStatus=status,failure=failure,baselineDLL=sha(dll),freeAfter=shutil.disk_usage(p).free,processes=0)
 except BaseException as e:
  record("STOP_ROLLBACK_PENDING",controllerExit=rc,runtimeStatus=status,failure=failure,rollbackError=str(e));raise
sys.exit(0 if rc==0 and status=="CP28_COLD_RECOVERED_MP_PASS_SCOPED" and not failure else 2)