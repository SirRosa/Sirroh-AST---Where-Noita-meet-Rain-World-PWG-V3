"""Install exact CP28 opt-in common editor build, no production switch.
Run: py -3.11 -B -u install-common.py --install (or --check / --rollback).
Exclusive GP031-A2 UE/BUILD/HOST_MUTATION only; never run with active UE.
"""
from pathlib import Path
import datetime,hashlib,json,os,shutil,stat,subprocess,sys,traceback
P=Path; r=Path(__file__).parent; p=P("D:/PWG"); out=r/"FinalIntegration"
assert r==P("D:/PWGT/A2CP28")
SOURCE="e030fdfb73c25cc90f2f2b8a06ae17f3d0ee1db4"
EVIDENCE="fd4e165c28c6069e5a54f92776f9c2655944eabf"
MANIFEST="12256d609ed7e03be2e631229ea335da5874c3b737d8b982fcc9cef427b6b1cc"
CANDIDATE="892bfd85b4ef723ee5c8c5fd696446891b82483fdffc5187fb8b01c7e356159f"
PLUGIN="Plugins/AST_PWGv3"
DLL=PLUGIN+"/Binaries/Win64/UnrealEditor-AST_PWGv3.dll"
PDB=PLUGIN+"/Binaries/Win64/UnrealEditor-AST_PWGv3.pdb"
PDB_NEW="856b1f0f47a365dc5c3181c6ff4aa6b3d2e43b5ed87f1ab9c0d2e9e6d6ad807e"
def sha(f):
 with f.open("rb") as s:return hashlib.file_digest(s,"sha256").hexdigest()
def blob(f):
 b=f.read_bytes();return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
def js(f):return json.loads(f.read_text(encoding="utf-8-sig"))
def safe(f):
 assert not f.is_symlink() and not (f.exists() and f.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT),str(f)
def checkpath(f,root):
 assert f.is_relative_to(root) and f.resolve().is_relative_to(root.resolve()),str(f)
 for x in (f,*f.parents):
  safe(x)
  if x==root:break
def pin(f,h):
 checkpath(f,p if f.is_relative_to(p) else r)
 assert ((f.is_file() and sha(f)==h) if h is not None else not f.exists()),str(f)
def write_json(f,v):
 t=f.with_suffix(f.suffix+".tmp");assert not t.exists()
 t.write_text(json.dumps(v,indent=2),encoding="utf-8");os.replace(t,f)
def state(s,**kw):
 x=dict(state=s,time=datetime.datetime.now().astimezone().isoformat(),source=SOURCE,evidence=EVIDENCE,**kw)
 write_json(out/"receipt.json",x);print(json.dumps(x),flush=True)
def census():
 cmd="$p=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\\.exe$|^link\\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance')}); Write-Output $p.Count; $p | Select-Object ProcessId,ParentProcessId,Name,CommandLine | Format-List"
 raw=subprocess.check_output(["powershell","-NoProfile","-NonInteractive","-Command",cmd],text=True,timeout=25)
 n=int(raw.splitlines()[0].strip())
 if n:print(raw,flush=True)
 assert n==0,"UE/BUILD active"
def inventory(root):
 checkpath(root,p)
 return {f.relative_to(root).as_posix():[f.stat().st_size,sha(f)] for f in root.rglob("*") if f.is_file()}
def saves():return {n:inventory(p/n) for n in ("Saved/SaveGames","Saved/PWGv3Persistence")}
def replace_from(src,dst,h):
 checkpath(src,r);checkpath(dst,p);assert sha(src)==h
 dst.parent.mkdir(parents=True,exist_ok=True)
 tmp=dst.with_name(dst.name+".gp031-a2-install.tmp");assert not tmp.exists()
 try:
  shutil.copy2(src,tmp);assert sha(tmp)==h;os.replace(tmp,dst)
 finally:
  if tmp.exists():
   safe(tmp);tmp.unlink() # only own temporary copy
 assert sha(dst)==h
assert sys.argv[1:] in (["--check"],["--install"],["--rollback"])
mode=sys.argv[1];safe(r);safe(p);safe(out);census()
assert sha(r/"manifest.json")==MANIFEST and sha(r/"candidate-manifest.json")==CANDIDATE
m=js(r/"manifest.json");c=js(r/"candidate-manifest.json");rb=js(r/"rollback-manifest.json")
assert m["source"]==c["sourceIdentity"]==SOURCE and c["buildExit"]==0 and c["actualPluginLink"] and c["box2d"]=="3.2.0"
assert c["stageManifestSHA256"]==MANIFEST and len(m["files"])==57 and len(m["base"])==116
assert m["baseline"]=="c696954409e372f9bb3390371d5302112496ce48"
assert js(r/"transaction.json")["state"]=="RESTORED_SLOT_RELEASED"
proof={}
for side,want in [(128,"d1e59f6796ad5074e7a84abfb71fcd3377633196dace81d05227213254b892d7"),(256,"963d00e1319adcef2f525f35e79b1d8b84591c71d1f643e14b94b8563aad485d")]:
 f=r/("RecoveredMP"+str(side))/"runtime-result.json";assert sha(f)==want
 a=js(f);t=js(r/("RecoveredMP"+str(side)+"-transaction")/"transaction.json")
 assert a["status"]=="CP28_COLD_RECOVERED_MP_PASS_SCOPED" and a["build"]["dllSHA256"]==c["outputs"][DLL]["sha256"]
 assert a["slotReleased"] and a["protectedSavesUnchanged"] and a["inputsUnchanged"] and a["journalUnchangedAfterExit"]
 assert all(v["exit"]==0 and not v["faults"] for v in a["roles"].values())
 assert t["state"]=="RESTORED_SLOT_RELEASED" and t["processes"]==0
 proof[str(side)]=want
old={x["path"]:x["sha256"] for x in m["base"]}
entries=[]
for x in m["files"]:
 n=x["path"]
 assert n==PLUGIN+"/AST_PWGv3.uplugin" or n.startswith(PLUGIN+"/Source/AST_PWGv3/")
 f=r/"Stage"/n;checkpath(f,r);assert sha(f)==x["after"] and blob(f)==x["blob"]
 if x["before"] is not None:
  assert sha(r/"Preimage"/n)==x["before"]
 entries.append(dict(path=n,before=x["before"],after=x["after"],stage=f.relative_to(r).as_posix(),kind="source"))
pdb_old=js(r/"tree-preimages.json")["trees"][PLUGIN+"/Binaries"]["Win64/UnrealEditor-AST_PWGv3.pdb"][1]
assert pdb_old=="081dba616b2feefe7fca8c17569e87e64464c83a7d4ad33dc7af1e447e013bf0"
assert sha(r/"WorkingTrees"/DLL)==sha(r/"Candidate"/DLL)==c["outputs"][DLL]["sha256"]
assert sha(r/"WorkingTrees"/PDB)==PDB_NEW
entries += [dict(path=DLL,before=c["outputs"][DLL]["baselineSHA256"],after=c["outputs"][DLL]["sha256"],stage="Candidate/"+DLL,kind="dll"),dict(path=PDB,before=pdb_old,after=PDB_NEW,stage="WorkingTrees/"+PDB,kind="pdb")]
assert len(entries)==59 and len({x["path"] for x in entries})==59
changes={x["path"]:x for x in entries}
fixed={**rb["prior134"],**old,**rb["protected"],**{n:v["baselineSHA256"] for n,v in c["outputs"].items()}}
fixed={n:v for n,v in fixed.items() if n not in changes}
assert saves()==rb["savebefore"]
for n,h in fixed.items():pin(p/n,h)
def verify(final):
 for x in entries:pin(p/x["path"],x["after" if final else "before"])
 for n,h in fixed.items():pin(p/n,h)
 assert saves()==rb["savebefore"]
 census()
def rollback(applied):
 state("ROLLBACK_STARTED",applied=applied)
 for n in reversed(applied):
  x=changes[n];dst=p/n;actual=sha(dst) if dst.is_file() else None
  if actual==x["before"]:continue
  assert actual==x["after"],"unexpected change; preserve "+n
  if x["before"] is not None:replace_from(out/"Preimage"/n,dst,x["before"])
  else:
   dest=out/"ReturnedNewSources"/n;dest.parent.mkdir(parents=True,exist_ok=True);assert not dest.exists();dst.rename(dest)
 verify(False)
 state("ROLLED_BACK",processes=0,protected=len(fixed),saves=saves())
if mode=="--rollback":
 receipt=js(out/"receipt.json");assert receipt["state"]=="COMMON_OPT_IN_INSTALLED"
 backup=js(out/"deployment-manifest.json");assert backup["entries"]==entries
 verify(True);rollback([x["path"] for x in entries]);sys.exit(0)
assert not out.exists(),"integration already has a receipt"
verify(False)
free=shutil.disk_usage(p).free;assert free>=22*1024**3
print("PREFLIGHT_PASS",len(entries),len(fixed),"free",free,flush=True)
if mode=="--check":sys.exit(0)
out.mkdir()
write_json(out/"deployment-manifest.json",dict(source=SOURCE,evidence=EVIDENCE,candidateManifestSHA256=CANDIDATE,stageManifestSHA256=MANIFEST,entries=entries,protected=fixed,saves=rb["savebefore"],nativeProof=proof,baseline=m["baseline"]))
applied=[]
try:
 for x in entries:
  if x["before"] is not None:
   dst=out/"Preimage"/x["path"];dst.parent.mkdir(parents=True,exist_ok=True)
   shutil.copy2(p/x["path"],dst);assert sha(dst)==x["before"]
 state("BACKUP_SECURED",count=sum(x["before"] is not None for x in entries))
 verify(False)
 for x in entries:
  n=x["path"];pin(p/n,x["before"]);applied.append(n)
  state("INSTALLING",applied=applied)
  replace_from(r/x["stage"],p/n,x["after"])
 verify(True)
 state("COMMON_OPT_IN_INSTALLED",files=len(entries),sourceFiles=57,dll=c["outputs"][DLL]["sha256"],pdb=PDB_NEW,protected=len(fixed),saves=saves(),nativeProof=proof,processes=0,freeAfter=shutil.disk_usage(p).free,manifestSHA256=sha(out/"deployment-manifest.json"))
except BaseException as e:
 print("INSTALL_FAILURE",str(e),flush=True);traceback.print_exc()
 try:
  census();rollback(applied)
 except BaseException as rr:
  state("STOP_ROLLBACK_PENDING",applied=applied,error=str(e),rollbackError=str(rr));raise
 raise
