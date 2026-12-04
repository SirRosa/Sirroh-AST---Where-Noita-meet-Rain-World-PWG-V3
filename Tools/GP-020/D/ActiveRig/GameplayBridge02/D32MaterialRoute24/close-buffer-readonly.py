from pathlib import Path
import hashlib,json,shutil,stat,subprocess,os
r=Path(r'D:\PWGT\RIG-CP36-D32-MATERIAL-ROUTE-24')
w=r/'WorkingTrees'
def sha(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
pins={'transaction.json':'d81ea0ec97bb96f38d877b838b210abed286225f0a1ee81ad015965faadef7f8','Candidate/UnrealEditor-AST_PWGv3.dll':'79ae316a3f31fefd89b98c1bf7e2801a9900ebf2b8458ba1c25e63974581e3c6','Candidate/UnrealEditor.modules':'6fb0ebfe9e93f1872544c462bc0c91665d9dd617ac5618421756818f637b1685','build.stdout.log':'1e2c0fda121019cc21d3d6b5b38c023d3637fdda4ff48e4542aad87aca6ff5bf','UBT.log':'794d6fdd74e35d90fdae7926f5f164f600b309bcc55f982698a2adf713860f0d','tree-preimages.json':'855eda271004ef60f24dc213ae7a958b7315c2f4981db73738f3b454f18d4999','CP36-native-joint-source-limits.patch':'e9a3b2512a775d371a30181736b066a6c807daa07aa259a9fbca49260c82ae82','joint-source-limits-proof.json':'30d07f85b133a2ad6c9c786655d2dcf10e36483a5035e74be4ce46a5ae3c6a15'}
assert all(sha(r/k)==v for k,v in pins.items())
tx=json.loads((r/'transaction.json').read_text(encoding='utf-8'))
assert tx['state']=='RESTORED_SLOT_RELEASED' and tx['exit']==0 and tx['processes']==0 and tx['source']==98 and tx['trees']==12 and tx['protected']==20 and tx['saves']==2
assert Path(tx['disposableTreesRetained'])==w and tx['runtime']['status']=='NOT_RUN_PLAN_ONLY'
assert w.is_dir() and w.resolve()==w and w.parent.resolve()==r
assert sha(Path(r'D:\PWG\Plugins\AST_PWGv3\Binaries\Win64\UnrealEditor-AST_PWGv3.dll'))==tx['dllSHA256']
manifest=json.loads((r/'rollback-manifest.json').read_text(encoding='utf-8'))
allowed=[Path(x) for x in manifest['trees']+manifest['absent']]
count=0;size=0
for p in (w,*w.rglob('*')):
 assert not p.is_symlink() and not p.stat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT,str(p)
 assert p.resolve().is_relative_to(w)
 if p.is_file():
  rel=p.relative_to(w);assert any(rel.is_relative_to(a) for a in allowed),str(rel)
  count+=1;size+=p.stat().st_size
assert 0<size<6*1024**3
# Never delete a previous run, the rollback tree, source, or candidate.
# Only this freshly created, fully restored run's disposable compiler trees.
cmd="$p=@(Get-CimInstance Win32_Process | Where-Object {$_.Name -match 'Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\.exe$|^link\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance')}); Write-Output $p.Count"
assert int(subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',cmd],text=True,timeout=25).strip())==0
before=shutil.disk_usage(r).free
first=w/'Plugins/ASTCharacterFireBounce/Binaries/Win64'
assert first.is_dir() and not any(first.iterdir()) and first.stat().st_file_attributes & stat.FILE_ATTRIBUTE_READONLY
cleared=[]
def owned_readonly_retry(func,path,err):
 p=Path(path);e=err[1]
 if not isinstance(e,PermissionError) or not p.exists() or not p.resolve().is_relative_to(w):
  raise e
 attr=p.stat().st_file_attributes
 if p.is_symlink() or attr & stat.FILE_ATTRIBUTE_REPARSE_POINT or not attr & stat.FILE_ATTRIBUTE_READONLY:
  raise e
 os.chmod(p,stat.S_IWRITE)
 cleared.append(str(p.relative_to(w)))
 func(path)
shutil.rmtree(w,onerror=owned_readonly_retry)
assert not w.exists()
assert all(sha(r/k)==v for k,v in pins.items())
after=shutil.disk_usage(r).free
proof={'state':'OWN_REPRODUCIBLE_WORKING_TREES_REMOVED','path':str(w),'files':count,'logicalBytes':size,'freeBefore':before,'freeAfter':after,'receiptSHA256':pins['transaction.json'],'retainedPins':pins,'oldRunsTouched':False,'priorPartialCleanup':True,'readonlyAttributesCleared':cleared}
(r/'buffer-close.json').open('x',encoding='utf-8').write(json.dumps(proof,indent=2))
print(json.dumps(proof),flush=True)