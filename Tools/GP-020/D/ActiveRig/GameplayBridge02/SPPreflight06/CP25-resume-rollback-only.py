# Restore only the interrupted CP24 transaction; no build, no UE, no runtime retry.
import pathlib,hashlib,json,shutil,os,stat,subprocess,datetime,sys,ast,traceback
p=pathlib.Path(r'D:\PWG');r=pathlib.Path(r'D:\PWGT\RIG-SP-WRITER-11')
def digest(f):return hashlib.sha256(f.read_bytes()).hexdigest()
raw=(r/'transaction-rig.py').read_bytes()
assert hashlib.sha256(raw).hexdigest()=='746501d14e17c5985f618e2d6a8f0354f83cd5ee012b5bd72882adacd115ed1e'
names={'sha','safe','stamp','inventory','census','saves','rollback'}
defs=[n for n in ast.parse(raw.decode()).body if isinstance(n,ast.FunctionDef) and n.name in names]
assert {n.name for n in defs}==names
exec(compile(ast.Module(body=defs,type_ignores=[]),'<pinned CP24 rollback functions only>','exec'),globals())
assert census()==0,'ROLLBACK_BLOCKED_ACTIVE_PROCESS'
safe(p);safe(r)
assert digest(r/'transaction.json')=='ddf881661b7ab1e020f49e5331c56a87edfc670668f361a902f073f0a4c8d104'
assert digest(r/'runtime-result.json')=='952b079011385cfb830c91530f06d4da6fdba672d7304a169016e55d85156581'
assert digest(r/'rollback-manifest.json')=='25c6e07d94d9ec65d0b32e7dc902e60c7aeafd8209e726ab536b600c82c76caf'
assert digest(r/'tree-preimages.json')=='855eda271004ef60f24dc213ae7a958b7315c2f4981db73738f3b454f18d4999'
stop=json.loads((r/'transaction.json').read_text(encoding='utf-8'));rt=json.loads((r/'runtime-result.json').read_text(encoding='utf-8'))
assert stop['state']=='STOP_ROLLBACK_PENDING' and stop['failure']=='FOREIGN_UE_BUILD_PROCESS_OBSERVED'
assert rt['pid']==23160 and rt['exit']==1 and rt['F9']==0 and rt['run']=='20261204-RIG-SP11-ca94ae53'
prior=json.loads((r/'rollback-manifest.json').read_text(encoding='utf-8'))
files=prior['files'];dirs=set(prior['dirs']);protected=prior['protected'];absent=prior['absent'];moved=stop['moved'];overlaid=files
orig=json.loads((r/'tree-preimages.json').read_text(encoding='utf-8'))['trees']
assert len(files)==97 and [x['path'] for x in files]==stop['overlaid']
assert len(moved)==12 and moved==prior['trees'] and set(moved)==set(orig)
backup=r/'RollbackTrees';discard=r/'WorkingTrees';assert backup.is_dir() and not discard.exists()
runpath=p/'Saved/ChatGPT/PWGv3/GP-010'/rt['run'];runparents=[]
assert runpath.is_dir() and not (r/'disposable-run').exists()
for q in (runpath,*runpath.parents):safe(q)
log=runpath/'GP-010-B/roles/standalone/1/UE.log'
assert sha(log)==rt['logSHA256']
mapfile=p/'Plugins/AST_PWGv3/Content/Maps/L_PWGv3_Sandbox.umap';maphash=prior['mapSHA256'];savebefore=prior['saves']
assert sha(mapfile)==maphash and saves()==savebefore
preflight=pathlib.Path(r'D:\PWGT\RIG-SP-PREFLIGHT-06')
assert sha(preflight/'standalone-launch-manifest.json')=='7bb2eb7a10b90c7d7cbc11b6bfda8486a13f9e4fc0b6f0e01c083eb0cf050cfa'
launch_manifest=json.loads((preflight/'standalone-launch-manifest.json').read_text(encoding='utf-8'))
dllrel='Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll'
newsha='9bfea6038d9118f7ea153ac44d91323d9daf436631392e1579248e8b26bdcb79'
baseline='967cab2bcc03f19e6dae6610a9c744b8f9de867272020406e92cb61bf3f24758'
for x in files:
 f=p/x['path'];safe(f);assert f.resolve().is_relative_to(p) and f.is_file() and sha(f)==x['afterSHA256'],x['path']
 for q in f.parents:
  if q==p:break
  safe(q)
 if x['before']!='ABSENT':assert sha(r/'Preimage'/x['path'])==x['beforeSHA256'],x['path']
for n in moved:
 for f in (backup/n,p/n):safe(f);assert f.is_dir()
 assert inventory(backup/n)==orig[n],n
for n in absent:assert not (p/n).exists(),n
for x in protected:assert sha(p/x['path'])==(newsha if x['path']==dllrel else x['sha256']),x['path']
assert sha(backup/dllrel)==baseline
for row in launch_manifest['files']:assert sha(pathlib.Path(row['path']))==row['sha256'],row['path']
assert census()==0,'ROLLBACK_BLOCKED_ACTIVE_PROCESS'
# Preserve exact original STOP receipt before resuming the original rollback.
with (r/'transaction-initial-stop.json').open('xb') as f:f.write((r/'transaction.json').read_bytes())
print('RECOVERY_PREFLIGHT_PASS',stamp(),len(files),len(moved),flush=True)
try:
 result=rollback()
 evidence=dict(state='RESTORED_SLOT_RELEASED',time=stamp(),recovery='ROLLBACK_ONLY_AFTER_FRESH_ZERO_CENSUS',initialStopSHA256=digest(r/'transaction-initial-stop.json'),build='NOT_RUN_REUSED_CP21',runtime=rt,ownedRunRemoved=not runpath.exists(),**result)
 with (r/'recovery-receipt.json').open('x',encoding='utf-8') as f:json.dump(evidence,f,indent=2)
 print(json.dumps(evidence),flush=True)
except Exception:
 print(traceback.format_exc(),flush=True)
 raise
