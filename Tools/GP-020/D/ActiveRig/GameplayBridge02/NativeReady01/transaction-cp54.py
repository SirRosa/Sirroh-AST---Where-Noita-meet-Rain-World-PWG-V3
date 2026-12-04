import pathlib,hashlib,json,shutil,os,stat,subprocess,datetime,sys,traceback,time
P=pathlib.Path
p=P(r'D:\PWG');handoffRoot=P(r'D:\PWGT\RIG-NATIVE-READY-01');r=handoffRoot/'NativeRun';cp52=P(r'D:\PWGT\RIG-CP51-RIG-UE-01');cp46=P(r'D:\PWGT\RIG-CP45-SP-ADMISSION-NATIVE-31');cp43=P(r'D:\PWGT\RIG-CP42-CHAOS-LINK-NATIVE-30');cp42=P(r'D:\PWGT\RIG-CP41-RESIM-PUBLIC-NATIVE-29');cp41=P(r'D:\PWGT\RIG-CP40-COMMON-NATIVE-28');h34=P(r'D:\PWGT\H4-LATEJOIN-POLLREADY-NATIVE-34');c=P(r'D:\PWGT\D13-COMPOSE-STARTUP-06');old=P(r'D:\PWGT\D13-COMMON-BUILD-03')
def sha(f):
 with f.open('rb') as s:return hashlib.file_digest(s,'sha256').hexdigest()
def pin(b):return dict(gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),sha256=hashlib.sha256(b).hexdigest(),bytes=len(b))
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
# This runner is deliberately NOT admitted by preparing the source handoff.
# The executing owner must supply a fresh grant after Tester04 physically releases.
assert len(sys.argv)==3 and sys.argv[1]=='--authorized-once'
assert not r.exists()
grantPath=P(sys.argv[2]);safe(grantPath)
grant=json.loads(grantPath.read_text(encoding='utf-8'))
assert set(grant)=={'owner','source','handoffSHA256','queueHead','queueCheckedUTC','testerReleasePath','testerReleaseSHA256','slotGrantedBy','slotGrantUTC'}
assert grant['owner'] in ('GP-020-RIG-4','Tester04') and grant['source']=='945bc43fbb98fb6935e0aebcd360cf12b5aef067'
assert grant['slotGrantedBy']=='GP-026'
assert grant['handoffSHA256']=='0442b43b4b2c52f176cc827c2fbf6cd5dd7347ba6bb068549a95e1588a557cd2'
import re
assert re.fullmatch('[0-9a-f]{40}',grant['queueHead']) and re.fullmatch('[0-9a-f]{64}',grant['testerReleaseSHA256'])
def freshGrant(x):
 t=datetime.datetime.fromisoformat(x.replace('Z','+00:00'))
 return t.tzinfo is not None and 0<=(datetime.datetime.now(datetime.timezone.utc)-t).total_seconds()<=300
assert freshGrant(grant['queueCheckedUTC']) and freshGrant(grant['slotGrantUTC'])
releasePath=P(grant['testerReleasePath']);safe(releasePath)
assert releasePath.resolve().is_relative_to(P(r'D:\PWGT').resolve()) and releasePath.name=='transaction.json'
assert sha(releasePath)==grant['testerReleaseSHA256']
released=json.loads(releasePath.read_text(encoding='utf-8'))
assert released['state']=='RESTORED_SLOT_RELEASED' and released['processes']==0 and released['protected']==20 and released['saves']==2
assert sha(handoffRoot/'handoff.json')==grant['handoffSHA256']
handoff=json.loads((handoffRoot/'handoff.json').read_text(encoding='utf-8'))
assert released['baselineBinaries']==handoff['rollbackTemplate']['baselineBinaries']
safe(p);safe(handoffRoot)
assert census()==0,'occupied slot'
r.mkdir()
(r/'admission.json').write_text(json.dumps(grant,indent=2),encoding='utf-8')

# User-confirmed RIG release 12:03:23; fresh census and queue checked.
# No other source branch is written by this run.
proof=c/'integration-proof.json';patch=c/'CP116-native-common-H03-LOGOUT-RESET-CP16-P3.patch'
assert sha(proof)=='c9b1a784055e0d812aa4ef1068c119b5fce694773558d95b992a899a74667cc4' and sha(patch)=='cb015729963a25b8dcd38889dc5aa6aeb146518cb88c22076c39ab7c67f78732'
actual=json.loads(proof.read_text());assert len(actual['files'])==107 and actual['counts']['gameInputs']==9 and actual['sourceHead']=='f8a04e5c8895a4df4bae6d6d4de36f9d838b66cb'
assert pin(patch.read_bytes())=={k:actual['cumulativePatch'][k] for k in ('gitBlob','sha256','bytes')}
assert sha(old/'rollback-manifest.json')=='5d9bc2b2430b67c5737d753fbc80f9dc75296c385f53de66a451c9eda04e70bf'
assert sha(old/'tree-preimages.json')=='855eda271004ef60f24dc213ae7a958b7315c2f4981db73738f3b454f18d4999'
prior=json.loads((old/'rollback-manifest.json').read_text());history=json.loads((old/'tree-preimages.json').read_text())
h4=P(r'D:\PWGT\H4-LATEJOIN-COMPOSE-HANDOFF-31')
hp=h4/'CP30-latejoin-on-D13-cb015729.patch';hm=h4/'CP31-compose-manifest.json'
assert sha(hp)=='43cd3fb22adbe051b55caa440718f3077a02140ae5c7845fbec329219d751b97'
assert sha(hm)=='32b4ac577318d2525a65fe3e063a02d6355ff6c763c4ef8ad5e26443cb5cfb61'
late=json.loads(hm.read_text());assert late['counts']['base']==107 and late['counts']['post']==109
assert pin(hp.read_bytes())=={k:late['patch'][k] for k in ('gitBlob','sha256','bytes')}
latefiles={x['path']:x for x in late['files']}
assert len(latefiles)==27
for rel,row in latefiles.items():
 if row['preimage'] is not None:assert row['preimage']==actual['files'][rel]['postimage'],rel
 else:assert rel not in actual['files'],rel
stage=h4/'Recheck'
assert len([f for f in stage.rglob('*') if f.is_file()])==109
for rel in set(actual['files'])|set(latefiles):
 assert pin((stage/rel).read_bytes())==(latefiles[rel]['postimage'] if rel in latefiles else actual['files'][rel]['postimage']),rel
# CP31 overlay is verified independently against D13 proof; no writes to either.
fix=P(r'D:\PWGT\H4-LATEJOIN-NATIVE-COMPILE-FIX-33')/'CP31-native-compile-fix.patch';fm=fix.parent/'CP33-fix-manifest.json'
assert sha(fix)=='a95d336bb08a10b99ed903c025700deff951f7041ec894ba9d26b4c86171c62f'
assert sha(fm)=='8a64e73eeb790229c83d22fae0df4369427073d73c71e48cb15e4b05480d8317'
fd=json.loads(fm.read_text());assert fd['counts']['modified']==4 and fd['counts']['distinctErrors']==43
fixfiles={x['path']:x for x in fd['files']}
assert set(fixfiles)<=set(latefiles)
for rel,row in fixfiles.items():assert row['preimage']==latefiles[rel]['postimage'],rel
stage=fix.parent/'Recheck'
for rel in set(actual['files'])|set(latefiles):
 assert pin((stage/rel).read_bytes())==(fixfiles[rel]['postimage'] if rel in fixfiles else latefiles[rel]['postimage'] if rel in latefiles else actual['files'][rel]['postimage']),rel
fix34=h34/'CP33-pollready-code.patch';fm34=h34/'CP34-fix-manifest.json'
assert sha(fix34)=='f1b11e6bcc46982e399fa2ad4ed50268f30ee6fd8bae73a8757af235f0ecf60c'
assert sha(fm34)=='ee0ecfd2630c8bfd9fc16ff636bbb91f48735057a220224bf527a92878216ece'
fd34=json.loads(fm34.read_text());assert len(fd34['files'])==1
for row in fd34['files']:
 rel=row['path'];assert row['preimage']==latefiles[rel]['postimage'] and rel not in fixfiles
 fixfiles[rel]=row
stage=h34/'Recheck'
for rel in set(actual['files'])|set(latefiles):
 assert pin((stage/rel).read_bytes())==(fixfiles[rel]['postimage'] if rel in fixfiles else latefiles[rel]['postimage'] if rel in latefiles else actual['files'][rel]['postimage']),rel
# Small source-only composition scratch, no project or H4 tree mutation.
net=P(r'D:\PWGT\H4-LATEJOIN-NETCORE-LINK-PREP-35');np=net/'CP34-netcore-private-dependency.patch';nm=net/'CP35-netcore-manifest.json'
assert sha(np)=='34740cf263f62ace773fbbc73abb390746cb6a52f7491e1bb6c7247d8393eb89'
assert sha(nm)=='97bb375259271c3f99f2a19d13c1b0afcc62f46fc2d110c769489a42f4246899'
nd=json.loads(nm.read_text());assert len(nd['files'])==1 and pin(np.read_bytes())=={k:nd['patch'][k] for k in ('gitBlob','sha256','bytes')}
nrow=nd['files'][0];nrel=nrow['path'];assert pin((stage/nrel).read_bytes())==nrow['preimage']
assert pin((net/'Recheck'/nrel).read_bytes())==nrow['postimage']
lib=nd['symbolEvidence']['libraries'][0];libpath=P(lib['path']);assert pin(libpath.read_bytes())=={k:lib[k] for k in ('gitBlob','sha256','bytes')}
rp=P(r'D:\PWGT\RIG-PLANAR-PROFILE-26\D13Receiver');wp=P(r'D:\PWGT\RIG-NATIVE-WITNESS-PREP-27')
rpfile=rp/'CP38-owner-receiver-on-cb015729.patch';wpfile=wp/'CP39-native-witness-27.patch'
assert sha(rpfile)=='9197de3249c4603d31773c805fed6d3e45dbd103d7c7476e7da54d7f7950b021'
assert sha(wpfile)=='f567cb758877326b9d338ed7c946bcacd4f083d40726866b9802556338b6b8d3'
assert sha(wp/'proof.json')=='69cb38f6a7eea412d6811b6597148b8b236834d76a97dbd91aad26d7bbb6a0cb'
assert sha(wp/'h4-readonly-comparison.json')=='82463f39ab5a057aa3b72ef444e14b58cc8c30cae818b9b19a0fbb6b289eadad'
wproof=json.loads((wp/'proof.json').read_text());rproof=json.loads((wp/'h4-readonly-comparison.json').read_text())
assert pin(wpfile.read_bytes())==wproof['patch'] and pin(rpfile.read_bytes())==wproof['parentPatch']
prefix='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/'
wr=prefix+'GP020D32/World32.h';rt=prefix+'GP020D32/Runtime32.inl';pr=prefix+'GP020P3/RigPrepareUE.h';po=prefix+'GP020P3/RigPolicy32.h'
h4stage=stage;stage=r/'Stage';assert not stage.exists()
shutil.copytree(h4stage,stage);assert len(list(f for f in stage.rglob('*') if f.is_file()))==109
git=shutil.which('git');assert git
def apply(layer,reverse=False,check=False):
 args=['git','-c','core.autocrlf=false','apply']
 if reverse:args.append('--reverse')
 if check:args.append('--check')
 args.append(str(layer));subprocess.run(args,cwd=stage,check=True,timeout=20,capture_output=True)
beforeStage={f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}
for layer in (np,rpfile,wpfile):
 apply(layer,check=True);apply(layer);apply(layer,reverse=True,check=True)
 if layer==np:assert pin((stage/nrel).read_bytes())==nrow['postimage']
 if layer==rpfile:
  for rel,v in rproof['scratchCombinedPins'].items():assert pin((stage/rel).read_bytes())==v,rel
 if layer==wpfile:assert pin((stage/pr).read_bytes())==wproof['files'][pr]['postimage']
combined={f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}
assert len(combined)==111 and {k for k in combined if combined[k]!=beforeStage.get(k)}=={wr,rt,pr,po,nrel}
text=(stage/rt).read_text(encoding='utf-8');orig_rt=(h4stage/rt).read_text(encoding='utf-8')
canonical=(rp/'Postimage'/rt).read_text(encoding='utf-8')
a='        // Separate opt-in RIG preparation only.';z='        // Bounded fixture telemetry: ordered pair list, no per-pawn solver step.'
gate=canonical[canonical.index(a):canonical.index(z)]
assert text.replace(gate,'',1).replace('\n    bool bRigPrepare02Attempted=false;','',1).replace('\n#include "Physics2D/GP020P3/RigPrepareUE.h"','',1)==orig_rt
assert orig_rt.count('Conn->Close();')==2 and text.count('Conn->Close();')==2
for layer in (wpfile,rpfile,np):apply(layer,reverse=True)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==beforeStage
for layer in (np,rpfile,wpfile):apply(layer)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==combined
(r/'compose-proof.json').write_text(json.dumps(dict(status='EXACT_APPLY_REVERSE_REAPPLY_PASS',base=109,post=111,baseInputs=beforeStage,inputs=combined,layerPins=[dict(path=str(x),**pin(x.read_bytes())) for x in (patch,hp,fix,fix34,np,rpfile,wpfile)],closeCalls=2,h4RuntimeByteExactAfterRemovingRig=True,netCoreLibrary=lib),indent=2))
print('COMPOSE 111/111; 2 Close; exact reverse/reapply; NetCore library pinned',flush=True)
# Exactly one change over actual CP41 composition; verify entire previous
# 111-file input map then apply the public virtual call in scratch.
assert sha(cp41/'transaction.json')=='05333a34a46a0c88b8bf58f621944bf7f96e0be50a9c671d97b2a3eba3656f98'
prior41=json.loads((cp41/'transaction.json').read_text());assert prior41['state']=='RESTORED_SLOT_RELEASED' and prior41['exit']==6 and prior41['processes']==0
assert sha(cp41/'compose-proof.json')=='fadf3d43571ee9a3fd8ce46bb0848cbf3ed7300d44a0325038b7ce6bef6197aa'
old41=json.loads((cp41/'compose-proof.json').read_text());assert combined==old41['inputs'],'CP41 source drift'
resim=cp41/'CP40-public-resim-virtual.patch'
assert sha(resim)=='5f0d2095ce1c48c28e7bf11c5f77660d2188e4721aaf02c0581354a0b1e0abed'
rf=json.loads((cp41/'resim-fix-proof.json').read_text());assert pin(resim.read_bytes())==rf['patch'] and pin((stage/pr).read_bytes())==rf['files'][pr]['preimage']
eb=P(r'D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Source\Runtime\Experimental\Chaos\Public')
assert sha(eb/'Chaos/Framework/PhysicsSolverBase.h')==rf['engine']['baseSHA256'] and sha(eb/'PBDRigidsSolver.h')==rf['engine']['derivedSHA256']
apply(resim,check=True);apply(resim);apply(resim,reverse=True,check=True)
newcombined={f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}
assert len(newcombined)==111 and {k for k in combined if combined[k]!=newcombined[k]}=={pr}
assert newcombined[pr]==rf['files'][pr]['postimage']
apply(resim,reverse=True)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==combined
apply(resim)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==newcombined
combined=newcombined
(r/'compose-proof.json').write_text(json.dumps(dict(status='CP41_EXACT_PLUS_ONE_LINE_APPLY_REVERSE_PASS',base=109,post=111,baseInputs=beforeStage,inputs=combined,
 parentCP41ProofSHA256=sha(cp41/'compose-proof.json'),parentCP41TransactionSHA256=sha(cp41/'transaction.json'),changedFromCP41=[pr],
 layerPins=[dict(path=str(x),**pin(x.read_bytes())) for x in (patch,hp,fix,fix34,np,rpfile,wpfile,resim)],
 closeCalls=2,h4RuntimeByteExactAfterRemovingRig=True,netCoreLibrary=lib),indent=2))
print('CP41 exact 111/111 + public virtual one-line, all other files identical',flush=True)
# Exactly one Build.cs change atop the actual CP42 map.
assert sha(cp42/'transaction.json')=='d354e50bfc1f19e7cf3433472f86df1ac05cf17a751b5c12a2e55094c78d43ad'
prior42=json.loads((cp42/'transaction.json').read_text());assert prior42['state']=='RESTORED_SLOT_RELEASED' and prior42['exit']==6 and prior42['processes']==0
assert sha(cp42/'compose-proof.json')=='4d0d9a2721e5c7c477042ab1f4d14a69f152440c927aa39c0288fe6cd9e0924f'
old42=json.loads((cp42/'compose-proof.json').read_text());assert combined==old42['inputs'],'CP42 source drift'
dep=cp42/'CP41-restore-rig-chaos-dependencies.patch';lp=cp42/'chaos-link-proof.json'
assert sha(dep)=='f534339b84dd9fc5e6297cfedd257f44252ab1df63d09fe754e5fe81f8297401'
assert sha(lp)=='c98e133f1fc9f5a2cbb0fb53a48a0162fc1172115355afd2c1d7970199960975'
lf=json.loads(lp.read_text());assert pin(dep.read_bytes())==lf['patch'] and not lf['unmatched'] and len(lf['coverage'])==35
drel='Plugins/AST_PWGv3/Source/AST_PWGv3/AST_PWGv3.Build.cs'
assert pin((stage/drel).read_bytes())==lf['files'][drel]['preimage']
libs={'NetCore':lib}
for name in ('PhysicsCore','Chaos'):
 v=lf['libraryEvidence'][name];assert pin(P(v['path']).read_bytes())=={k:v[k] for k in ('sha256','gitBlob','bytes')}
 libs[name]=v
assert len(libs['PhysicsCore']['matched'])==17 and len(libs['Chaos']['matched'])==18
apply(dep,check=True);apply(dep);apply(dep,reverse=True,check=True)
newcombined={f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}
assert len(newcombined)==111 and {k for k in combined if combined[k]!=newcombined[k]}=={drel}
assert newcombined[drel]==lf['files'][drel]['postimage']
apply(dep,reverse=True)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==combined
apply(dep)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==newcombined
combined=newcombined
(r/'compose-proof.json').write_text(json.dumps(dict(status='CP42_EXACT_PLUS_DEPENDENCIES_APPLY_REVERSE_PASS',base=109,post=111,baseInputs=beforeStage,inputs=combined,
 parentCP42ProofSHA256=sha(cp42/'compose-proof.json'),parentCP42TransactionSHA256=sha(cp42/'transaction.json'),changedFromCP42=[drel],
 layerPins=[dict(path=str(x),**pin(x.read_bytes())) for x in (patch,hp,fix,fix34,np,rpfile,wpfile,resim,dep)],
 closeCalls=2,h4RuntimeByteExactAfterRemovingRig=True,linkLibraries={k:{'path':v['path'],'sha256':v['sha256'],'bytes':v['bytes']} for k,v in libs.items()}),indent=2))
print('CP42 exact 111/111 + one Build.cs line; all other source bytes identical',flush=True)
# Exactly CP43 plus CP45 standalone admission patch.
assert sha(cp43/'transaction.json')=='17d306c9191c0f19b40d32a7e8bd00211364326e75ef07d19b57f6b27a290c10'
prior43=json.loads((cp43/'transaction.json').read_text());assert prior43['state']=='RESTORED_SLOT_RELEASED' and prior43['exit']==0 and prior43['processes']==0
assert sha(cp43/'compose-proof.json')=='0dc48008621a5c3a37086965c89e94dd9c04265665b7597da0a4103987a7331f'
old43=json.loads((cp43/'compose-proof.json').read_text());assert combined==old43['inputs'],'CP43 source drift'
assert {f.relative_to(cp43/'Stage').as_posix():pin(f.read_bytes()) for f in (cp43/'Stage').rglob('*') if f.is_file()}==combined
assert sha(cp43/'candidate-manifest.json')=='fd8a0132179920d3688b898a26a273d87a443e59ffe216f79bf317fd83b412f6'
cm43=json.loads((cp43/'candidate-manifest.json').read_text());assert cm43['buildExit']==0
for n,v in cm43['outputs'].items():assert sha(cp43/'Candidate'/n)==v['sha256']
ad=P(r'D:\PWGT\RIG-CP44-SP-ADMISSION-DELTA-01')
adpatch=ad/'CP43-restore-CP38-rig-sp-admission.patch';adproof=ad/'proof.json'
assert sha(adpatch)=='31095742c5f43b304e463ea9535d07a52b559c58c733449b31048c151c689d33'
assert sha(adproof)=='80d19b12cbfc1099acb91cae419285f1c2b6f21a1246740eedf02635b3232541'
af=json.loads(adproof.read_text());assert pin(adpatch.read_bytes())==af['patch'] and all(af['checks'].values())
ar='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3DynamicPlayground.cpp'
assert pin((stage/ar).read_bytes())==af['files'][ar]['preimage']
apply(adpatch,check=True);apply(adpatch);apply(adpatch,reverse=True,check=True)
newcombined={f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}
assert len(newcombined)==111 and {k for k in combined if combined[k]!=newcombined[k]}=={ar}
assert newcombined[ar]==af['files'][ar]['postimage']
apply(adpatch,reverse=True)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==combined
apply(adpatch)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==newcombined
combined=newcombined
(r/'compose-proof.json').write_text(json.dumps(dict(status='CP43_EXACT_PLUS_CP45_ADMISSION_APPLY_REVERSE_PASS',base=109,post=111,baseInputs=beforeStage,inputs=combined,
 parentCP43ProofSHA256=sha(cp43/'compose-proof.json'),parentCP43CandidateSHA256=sha(cp43/'candidate-manifest.json'),parentCP43TransactionSHA256=sha(cp43/'transaction.json'),changedFromCP43=[ar],
 layerPins=[dict(path=str(x),**pin(x.read_bytes())) for x in (patch,hp,fix,fix34,np,rpfile,wpfile,resim,dep,adpatch)],
 closeCalls=2,h4RuntimeByteExactAfterRemovingRig=True,linkLibraries={k:{'path':v['path'],'sha256':v['sha256'],'bytes':v['bytes']} for k,v in libs.items()}),indent=2))
print('CP43 exact 111/111 + CP45 one admission hunk; 110 unchanged',flush=True)
# Exactly CP46 plus CP50/CP51 hand_l authored variant and source binding.
assert sha(cp46/'transaction.json')=='93a513d6a3d17ead2e306a96fffc788553461f992128b104f934cd090f557c77'
prior46=json.loads((cp46/'transaction.json').read_text());assert prior46['state']=='RESTORED_SLOT_RELEASED' and prior46['exit']==0 and prior46['processes']==0
assert sha(cp46/'compose-proof.json')=='423a352b4dfd01203d5035a9b986083c9099bc07b7998c841ecfb7f969c08657'
old46=json.loads((cp46/'compose-proof.json').read_text());assert combined==old46['inputs'],'CP46 source drift'
assert {f.relative_to(cp46/'Stage').as_posix():pin(f.read_bytes()) for f in (cp46/'Stage').rglob('*') if f.is_file()}==combined
assert sha(cp46/'candidate-manifest.json')=='e7108dfe99b765863e0572beebd7500bc094302389c823ce5f4ecea5dc555654'
cm46=json.loads((cp46/'candidate-manifest.json').read_text());assert cm46['buildExit']==0
for n,v in cm46['outputs'].items():assert sha(cp46/'Candidate'/n)==v['sha256']
t04=P(r'D:\PWGT\T04-CP46-COMMON-MP-SMOKE-04\Runtime')
assert sha(t04/'transaction.json')=='205e22494c831e12ff66666e7cdc3fd019c60defaa05f428972a7af6fd771fc9'
t04done=json.loads((t04/'transaction.json').read_text());assert t04done['state']=='RESTORED_SLOT_RELEASED' and t04done['processes']==0 and t04done['protected']==20 and t04done['saves']==2 and t04done['sourceOverlay']==0 and t04done['overlay']==3 and t04done['ownedRunRemoved']
assert t04done['baselineBinaries']==prior46['baselineBinaries']
assert sha(t04/'rollback-manifest.json')=='c5fa772cba68b9b214d71417760f1f86c922e0f6ab4051823694ee6c7cbbec34'
q50=P(r'D:\PWGT\RIG-CP49-HAND-L-QUAD-01')
q51=P(r'D:\PWGT\RIG-CP50-QUAD-BIND-02')
q50p=q50/'CP46-hand-l-quad49.patch';q51p=q51/'CP50-hand-l-quad-bind02.patch'
assert sha(q50p)=='d5e7156c801382b7677ac3a9a0e3226eb02bfb922d0c686b9a54d4a7afc18fc7'
assert sha(q51p)=='3e42774622e2a56ba9971c7e34ccd9670a9a274d153732504890d84f6fc8ae89'
assert sha(q50/'proof.json')=='a8fffe9adf225bf4ab4ca398019468435965e66c0d8d253b3fa17897b5b4d76d'
assert sha(q51/'proof.json')=='1886aaf4035d93896ac934934a89a197aaca14c4f6603b195fecd04927feb25d'
assert sha(q50/'result.txt')=='60c27396ebea3975affdd82c018f10cb8e41ba0b254ff4f99e7b0364b63b123a'
assert sha(q51/'result.txt')=='a39de4c336971c40521de396536024158b937f5c160f827bf96f5f107ae1158d'
p50=json.loads((q50/'proof.json').read_text());p51=json.loads((q51/'proof.json').read_text())
assert p50['file']==pr==p51['file'] and p50['preimage']==combined[pr] and p50['postimage']==p51['preimage']
for layer,prf in ((q50p,p50),(q51p,p51)):
 assert pin(layer.read_bytes())==prf['patch'] and pin((stage/pr).read_bytes())==prf['preimage']
 apply(layer,check=True);apply(layer);apply(layer,reverse=True,check=True)
 assert pin((stage/pr).read_bytes())==prf['postimage']
newcombined={f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}
assert len(newcombined)==111 and {k for k in combined if combined[k]!=newcombined[k]}=={pr}
for layer in (q51p,q50p):apply(layer,reverse=True)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==combined
for layer in (q50p,q51p):apply(layer)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==newcombined
combined=newcombined
(r/'compose-proof.json').write_text(json.dumps(dict(status='CP46_EXACT_PLUS_CP50_CP51_APPLY_REVERSE_PASS',base=111,post=111,baseInputs=old46['inputs'],inputs=combined,
 parentCP46ProofSHA256=sha(cp46/'compose-proof.json'),parentCP46CandidateSHA256=sha(cp46/'candidate-manifest.json'),parentCP46TransactionSHA256=sha(cp46/'transaction.json'),testerReleaseSHA256=sha(t04/'transaction.json'),queueHead='aee261f4c84d053a677672fbd9066d18d6833a3e',changedFromCP46=[pr],
 layerPins=[dict(path=str(x),**pin(x.read_bytes())) for x in (patch,hp,fix,fix34,np,rpfile,wpfile,resim,dep,adpatch,q50p,q51p)],
 closeCalls=2,h4RuntimeByteExactAfterRemovingRig=True,linkLibraries={k:{'path':v['path'],'sha256':v['sha256'],'bytes':v['bytes']} for k,v in libs.items()}),indent=2))
print('CP46 exact 111/111 + CP50/CP51 one header; 110 unchanged; Tester release pinned',flush=True)
# CP54 exact local-corner delta, no other source changes.
assert sha(cp52/'compose-proof.json')==handoff['parentComposeSHA256']=='94af3d959d407287f93028598715f711691ec72fc183ef50ba02660efd9ede9e'
old52=json.loads((cp52/'compose-proof.json').read_text());assert combined==old52['inputs']==handoff['baseInputs']
assert {f.relative_to(cp52/'Stage').as_posix():pin(f.read_bytes()) for f in (cp52/'Stage').rglob('*') if f.is_file()}==combined
assert sha(cp52/'candidate-manifest.json')==handoff['parentCandidateSHA256']=='e652c9d2f97bafb5b38040da9128a5f156cf30d4b5a267ea3f77299a80332c76'
cm52=json.loads((cp52/'candidate-manifest.json').read_text());assert cm52['buildExit']==0
for n,v in cm52['outputs'].items():assert sha(cp52/'Candidate'/n)==v['sha256']
q54p=P(r'D:\PWGT\RIG-DEC001-LOCAL-01\CP51-hand-l-local-DEC001.patch')
assert pin(q54p.read_bytes())==handoff['patch'] and sha(q54p)=='22967df8f60bff9c70c8aaae124b5cc5adeb3eddd56fb7abd95379595587650b'
assert {f.relative_to(handoffRoot/'Stage').as_posix():pin(f.read_bytes()) for f in (handoffRoot/'Stage').rglob('*') if f.is_file()}==handoff['inputs']
apply(q54p,check=True);apply(q54p);apply(q54p,reverse=True,check=True)
newcombined={f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}
assert newcombined==handoff['inputs'] and {k for k in combined if combined[k]!=newcombined[k]}=={pr}
apply(q54p,reverse=True)
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==combined
apply(q54p);combined=newcombined
assert {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}==combined
(r/'compose-proof.json').write_text(json.dumps(dict(status='CP52_EXACT_PLUS_CP54_APPLY_REVERSE_PASS',base=111,post=111,baseInputs=old52['inputs'],inputs=combined,
 parentCP52ProofSHA256=sha(cp52/'compose-proof.json'),parentCP52CandidateSHA256=sha(cp52/'candidate-manifest.json'),handoffSHA256=sha(handoffRoot/'handoff.json'),
 testerReleaseSHA256=sha(releasePath),queueHead=grant['queueHead'],changedFromCP52=[pr],
 layerPins=[dict(path=str(x),**pin(x.read_bytes())) for x in (patch,hp,fix,fix34,np,rpfile,wpfile,resim,dep,adpatch,q50p,q51p,q54p)],
 closeCalls=2,h4RuntimeByteExactAfterRemovingRig=True,linkLibraries={k:{'path':v['path'],'sha256':v['sha256'],'bytes':v['bytes']} for k,v in libs.items()}),indent=2))
print('CP52 exact 111/111 + CP54 one header; 110 unchanged; fresh release pinned',flush=True)
# Prior retained working trees are untouched.
free=shutil.disk_usage(p).free;tree_bytes=sum(v[0] for t in history['trees'].values() for v in t.values())
# Conservative three-trial peak, using the previously measured tree
# baseline and prior observed post-run increase (4.43GB); twice the
# protected tree size plus 3GiB per trial covers retained outputs/cache.
prior_consumption=63506227200-prior46['freeAfter']
assert 0<=prior_consumption<=tree_bytes*2+3*1024**3
peak=3*(tree_bytes*2+3*1024**3)
assert free>=40*1024**3 and free-peak>=20*1024**3,(free,peak)
(r/'budget.json').write_text(json.dumps(dict(owner='RIG-NATIVE-READY-01',freeBefore=free,treeBytes=tree_bytes,priorObservedConsumption=prior_consumption,threeTrialAdditionalPeak=peak,remaining=free-peak,minimumFree=20*1024**3),indent=2))
print('BUDGET',free,tree_bytes,peak,free-peak,flush=True)
oldfiles={x['path']:x for x in prior['files']};assert len(oldfiles)==98
files=[];dirs=set();commonstage=c/'Stage'
def checkpath(f):
 assert f.resolve().is_relative_to(p)
 safe(f)
 for a in f.parents:
  if a==p:break
  safe(a)
  if not a.exists():dirs.add(a.relative_to(p).as_posix())
def backup_input(rel,source,before,beforeSHA,after):
 f=p/rel;checkpath(f);assert source.is_file() and sha(source)==after,rel
 if before=='ABSENT':assert not f.exists(),rel
 else:
  assert f.is_file() and sha(f)==beforeSHA and pin(f.read_bytes())['gitBlob']==before,rel
  dest=r/'Preimage'/rel;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(f,dest);assert sha(dest)==beforeSHA
 files.append(dict(path=rel,source=str(source),before=before,beforeSHA256=beforeSHA,afterSHA256=after))
for rel,v in actual['files'].items():
 assert rel.startswith(('Plugins/AST_PWGv3/Source/','Source/Sirroh_Reimagineg_v3/')) and '..' not in pathlib.PurePosixPath(rel).parts
 pre=(c/'pre'/rel) if v['layer']=='P3' else P(r'D:\PWGT\D13-RESET-COMPOSE-02\Recheck')/rel
 assert pin(pre.read_bytes())==v['preimage'],('source pre',rel)
 assert pin((commonstage/rel).read_bytes())==v['postimage'],('source post',rel)
 if v['layer']=='CP04':
  x=oldfiles[rel];before=x['before'];bh=x['beforeSHA256']
 else:
  before=v['preimage']['gitBlob'];bh=v['preimage']['sha256']
 backup_input(rel,stage/rel,before,bh,combined[rel]['sha256'])
for rel,row in latefiles.items():
 if row['preimage'] is None:backup_input(rel,stage/rel,'ABSENT',None,combined[rel]['sha256'])
for rel in (pr,po):backup_input(rel,stage/rel,'ABSENT',None,combined[rel]['sha256'])
assert len(files)==111 and sum(x['before']!='ABSENT' for x in files)==18
asset=actual['runtimeAsset'][0];assetrel=asset['destination'];assetfile=P(r'D:\PWGT\D13-CP04-H03-LOGOUT-05\M_TerrainA3.uasset')
assert asset['sha256']=='54264da8540a44990bda5f71bba89bf06ccd7d3bae4dde25a75e91f622db77b5' and assetfile.stat().st_size==5843 and sha(assetfile)==asset['sha256']
assert not (p/assetrel).parent.exists()
backup_input(assetrel,assetfile,'ABSENT',None,asset['sha256'])
assert len(files)==112
print('111/111 EXACT composed pre+post; 18 existing and 94 absent including asset',flush=True)
protected=prior['protected'];assert len(protected)==20
for x in protected:assert sha(p/x['path'])==x['sha256'],x['path']
mapfile=p/'Plugins/AST_PWGv3/Content/Maps/L_PWGv3_Sandbox.umap';maphash=sha(mapfile);assert maphash==prior['mapSHA256']
savebefore=saves();assert len(savebefore)==2
build=P(r'D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Build\BatchFiles\Build.bat');assert build.is_file() and (p/'Source/AST_V1_18Editor.Target.cs').is_file()
backup=r/'RollbackTrees';discard=r/'WorkingTrees';assert not backup.exists() and not discard.exists()
trees=prior['trees'];assert len(trees)==12 and 'Binaries' in trees and 'Intermediate' in trees
allroots=[p]+[q for q in (p/'Plugins').iterdir() if q.is_dir()]
actualtrees=[(q/n).relative_to(p).as_posix() for q in allroots for n in ('Binaries','Intermediate') if (q/n).exists()]
absent=[(q/n).relative_to(p).as_posix() for q in allroots for n in ('Binaries','Intermediate') if not (q/n).exists()]
assert set(actualtrees)==set(trees) and set(absent)==set(prior['absent'])
bins=['Binaries/Win64/UnrealEditor-AST_V1_18.dll','Binaries/Win64/UnrealEditor-Sirroh_Reimagineg_v3.dll','Binaries/Win64/UnrealEditor.modules','Binaries/Win64/AST_V1_18Editor.target','Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll','Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor.modules']
basebins={n:sha(p/n) for n in bins};assert basebins==released['baselineBinaries'];print('BASE_BINARIES',json.dumps(basebins),flush=True)
orig={};moved=[];overlaid=[];rc=None;candidate=None;failure=None;runpath=None;runparents=[]
runtime_result={'status':'NOT_RUN','F9':0,'exit':None}
preflight=P(r'D:\PWGT\RIG-SP-PREFLIGHT-06')
dllrel='Plugins/AST_PWGv3/Binaries/Win64/UnrealEditor-AST_PWGv3.dll';dll=p/dllrel;modules=dll.parent/'UnrealEditor.modules'
baseline=basebins[dllrel];newsha=None
launch_manifest=json.loads((preflight/'standalone-launch-manifest.json').read_text(encoding='utf-8'))
assert sha(preflight/'standalone-launch-manifest.json')=='7bb2eb7a10b90c7d7cbc11b6bfda8486a13f9e4fc0b6f0e01c083eb0cf050cfa'
repin=cp43/'sp-preflight-repin.json'
assert sha(repin)=='2d384d8a9d7d1e5bbac3ecfa419837bba0bbca92b2423648d30746be45d8d1e7'
phase=json.loads(repin.read_text());assert phase['candidateManifestSHA256']==sha(cp43/'candidate-manifest.json')
assert phase['parentLaunchManifestSHA256']==sha(preflight/'standalone-launch-manifest.json')
assert len(phase['rows'])==len(launch_manifest['files'])==7
for row in launch_manifest['files']:
 f=P(row['path']);safe(f);assert f.stat().st_size==row['bytes'] and sha(f)==row['sha256'],row['path']
 rel=f.relative_to(p).as_posix();q=next(x for x in phase['rows'] if x['path']==rel)
 assert q['baseline']=={'sha256':row['sha256'],'bytes':row['bytes']}
 if rel in combined:
  assert q['candidate']=={k:combined[rel][k] for k in ('sha256','bytes')}
 else:assert q['candidate']==q['baseline']
(r/'launch-phase-pins.json').write_text(json.dumps(phase['rows'],indent=2))
reader=wp/'read_witness27.py';profile=rp.parent/'planar-profile.json';mathsrc=rp.parent/'planar_profile.py'
assert sha(reader)=='a28ba998fbb61a61988efaff26c473070308a128b70d16cca3ebb818aaa94783'
assert sha(profile)=='4ea149f72baa2c692de367a1a8f70e03c069749624a04fab53074e19d8418b2f'
assert sha(mathsrc)=='c487493a516f03b8039dbf7cc222d65278a4798287cd6e0a92790e7cb554fcbd'
# Deadline derived from admission time 12:42:58; reserve at least 3m for rollback/report.
hard=datetime.datetime.now().astimezone()+datetime.timedelta(seconds=1800)
def remaining():return (hard-datetime.datetime.now().astimezone()).total_seconds()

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
  else:
   shutil.copy2(r/'Preimage'/x['path'],dst);assert sha(dst)==x['beforeSHA256']
 for name in sorted(dirs,key=lambda x:len(pathlib.PurePosixPath(x).parts),reverse=True):
  q=p/name
  if q.is_dir() and not any(q.iterdir()):q.rmdir()
 for name in reversed(moved):
  dest=p/name;source=backup/name;assert source.is_dir()
  if dest.exists():
   target=discard/name;target.parent.mkdir(parents=True,exist_ok=True);assert not target.exists();dest.rename(target)
  source.rename(dest);assert inventory(dest)==orig[name],name
 if moved:
  for name in absent:
   dest=p/name
   if dest.exists():
    target=discard/name;target.parent.mkdir(parents=True,exist_ok=True);assert not target.exists();dest.rename(target)
 for x in protected:assert sha(p/x['path'])==x['sha256'],x['path']
 assert sha(mapfile)==maphash and saves()==savebefore
 for x in files:assert not (p/x['path']).exists() if x['before']=='ABSENT' else sha(p/x['path'])==x['beforeSHA256'],x['path']
 assert all(not (p/n).exists() for n in absent)
 assert {n:sha(p/n) for n in bins}==basebins
 assert not (p/assetrel).parent.exists()
 assert census()==0
 return dict(trees=len(moved),source=len(overlaid),protected=len(protected),saves=len(savebefore),baselineBinaries=basebins,processes=0,mapSHA256=maphash)
# CP24: pure writer/ownership decisions, independently testable without UE.
import re
def parse_utc(value):
 q=datetime.datetime.fromisoformat(value.replace('Z','+00:00'))
 if q.tzinfo is None:raise ValueError('UTC offset absent')
 return q.astimezone(datetime.timezone.utc)
def writer_line(raw,report,not_before):
 hits=[]
 for chunk in raw.splitlines(keepends=True):
  if not chunk.endswith(('\n','\r')):continue # partial final write: poll again
  line=chunk.rstrip('\r\n')
  if 'D2_WRITER_OBSERVATION' not in line:continue
  m=re.fullmatch(r'\[(\d{4}\.\d{2}\.\d{2}-\d{2}\.\d{2}\.\d{2}:\d{3})\]\[\s*\d+\]LogPWGv3Sandbox: Display: D2_WRITER_OBSERVATION accepted=(\d+) legacy_active=(\d+) paths=(\d+) pawn_epoch=(\d+) ready_epoch=(\d+)\s*',line)
  if not m:raise RuntimeError('WRITER_LOG_MALFORMED')
  stamp,accepted,legacy,paths,pe,re_=m.groups()
  if accepted!='1' or legacy!='0':raise RuntimeError('WRITER_DENIED_NATIVE: '+line)
  if int(paths)!=len(report['writer_paths']):raise RuntimeError('WRITER_LOG_PATH_COUNT_MISMATCH')
  if (int(pe),int(re_))!=(report['pawn_epoch'],report['ready_epoch']):raise RuntimeError('WRITER_LOG_EPOCH_MISMATCH')
  utc=datetime.datetime.strptime(stamp,'%Y.%m.%d-%H.%M.%S:%f').replace(tzinfo=datetime.timezone.utc)
  if utc<parse_utc(not_before):raise RuntimeError('WRITER_LOG_STALE')
  hits.append((line,utc))
 if len(hits)>1:raise RuntimeError('WRITER_LOG_DUPLICATE')
 return hits[0] if hits else None
def writer_binding(state,receipt,report,not_before):
 # State freshness and existing full readiness are checked by caller.
 keys=('version','pid','run_id','role','nonce','commit','build_id','pawn_epoch','ready_epoch')
 if any(state.get(k)!=report.get(k) for k in keys) or state.get('player_id')!=report['connection_id']:
  raise RuntimeError('WRITER_STATE_IDENTITY_OR_EPOCH_CHANGED')
 if state.get('pawn_id')!=report['connection_id']+':'+str(report['pawn_epoch']):
  raise RuntimeError('WRITER_STATE_PAWN_MISMATCH')
 if receipt is None:return False
 if any(receipt.get(k)!=state.get(k) for k in (*keys,'map','player_id','pawn_id')):
  raise RuntimeError('WRITER_RECEIPT_IDENTITY_OR_EPOCH_MISMATCH')
 try:
  rt=parse_utc(receipt['utc']);st=parse_utc(state['utc'])
  if rt<parse_utc(not_before):raise RuntimeError('WRITER_RECEIPT_STALE')
  if rt>st:return False # receipt can be published after the sampled state
 except (KeyError,ValueError,TypeError) as e:raise RuntimeError('WRITER_RECEIPT_INVALID_UTC') from e
 return True
def process_snapshot(timeout=5):
 # Include all process nodes for lineage, but classify the same scope as census().
 # No raw command lines are retained. The query itself is excluded.
 cmd=r"""[Console]::OutputEncoding=[Text.UTF8Encoding]::new($false);$rows=@(Get-CimInstance Win32_Process | ForEach-Object {$hit=($_.Name -match 'Unreal|UBT|UAT|AutomationTool|Uba|ShaderCompile|MSBuild|^cl\.exe$|^link\.exe$' -or ($_.Name -match 'dotnet|cmd|powershell|python' -and $_.CommandLine -match 'UnrealBuildTool|AutomationTool|RunUAT|BuildPlugin|UnrealEditor' -and $_.ProcessId -ne $PID -and $_.CommandLine -notmatch 'Get-CimInstance')); if($_.CreationDate){[PSCustomObject]@{pid=[int]$_.ProcessId;parent=[int]$_.ParentProcessId;born=[string]$_.CreationDate.ToUniversalTime().Ticks;name=[string]$_.Name;relevant=[bool]$hit}} elseif($hit){throw 'relevant process lacks CreationDate'}});ConvertTo-Json -Compress -InputObject $rows"""
 try:
  rows=json.loads(subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-Command',cmd],encoding='utf-8',timeout=timeout))
  if not isinstance(rows,list):raise ValueError('not array')
  if len({x['pid'] for x in rows})!=len(rows):raise ValueError('duplicate pid')
  return rows
 except Exception as e:raise RuntimeError('PROCESS_CENSUS_FAILED: '+str(e)) from e
def classify_processes(rows,root_pid,supervisor_pid,root_live,known):
 # Claim only exact creation identities and children of a currently observed
 # proven parent. Never infer ownership of an unknown orphan or reused PID.
 bypid={x['pid']:x for x in rows}
 def key(x):return (x['pid'],x['born'])
 result=set(known)
 root=bypid.get(root_pid)
 if root_live and root:
  if root['parent']!=supervisor_pid or root['name'].lower()!='unrealeditor.exe':
   raise RuntimeError('PROCESS_ROOT_IDENTITY_MISMATCH')
  prior=[v for v in known if v[0]==root_pid]
  if prior and key(root) not in prior:raise RuntimeError('PROCESS_ROOT_PID_REUSED')
  result.add(key(root))
 changed=True
 while changed:
  changed=False
  for x in rows:
   parent=bypid.get(x['parent'])
   if key(x) not in result and parent and key(parent) in result and int(parent['born'])<=int(x['born']):
    result.add(key(x));changed=True
 own=[x for x in rows if x['relevant'] and key(x) in result]
 foreign=[x for x in rows if x['relevant'] and key(x) not in result]
 return result,own,foreign
def await_joint(poll,deadline,clock,sleep):
 # One shared absolute deadline, no second submission or independent timeout.
 while clock()<deadline:
  value=poll()
  if value is not None and clock()<deadline:return value
  remaining=deadline-clock()
  if remaining>0:sleep(min(.15,remaining))
 raise RuntimeError('WRITER_JOINT_TIMEOUT')

import ctypes as C, ctypes.wintypes as W, msvcrt, re, uuid, math
def runtime_once(dllhash):
 # Called only by the owning build transaction after successful new DLL.
 global runpath, runparents, runtime_result
 assert dllhash not in ('420cc78f746f8059440cdf1ea46ee332ea94ce73875dd471239897887767d4b5','967cab2bcc03f19e6dae6610a9c744b8f9de867272020406e92cb61bf3f24758')
 assert census()==0
 manifest=json.loads((preflight/'standalone-launch-manifest.json').read_text(encoding='utf-8'))
 assert sha(preflight/'standalone-launch-manifest.json')=='7bb2eb7a10b90c7d7cbc11b6bfda8486a13f9e4fc0b6f0e01c083eb0cf050cfa'
 for row in phase['rows']:
  f=p/row['path'];safe(f);assert f.stat().st_size==row['candidate']['bytes'] and sha(f)==row['candidate']['sha256'],row['path']
 for rel,v in combined.items():
  f=p/rel;safe(f);assert pin(f.read_bytes())==v,rel
 assert sha(p/assetrel)==candidate['runtimeAssetSHA256']
 for n,v in candidate['outputs'].items():assert sha(p/n)==v['sha256']
 run='RIG-CP54-'+datetime.datetime.now().strftime('%Y%m%d')+'-'+uuid.uuid4().hex[:8];nonce=uuid.uuid4().hex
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
 commit='945bc43fbb98fb6935e0aebcd360cf12b5aef067'
 substitutions={'{ROLE_ROOT}':str(root),'{FRESH_RUN_ID}':run,'{FRESH_NONCE}':nonce,'{NEW_SOURCE_COMMIT}':commit,'{NEW_DLL_SHA256}':dllhash}
 args=[]
 for arg in manifest['launch']['argv']:
  for k,v in substitutions.items():arg=arg.replace(k,v)
  args.append(arg)
 # UE 5.8.1 CL56057345 TraceAuxiliary.cpp:2363-2370. Suppress automatic
 # UTS start, not tracing generally. No process allowlist or census change.
 assert not any(a.lower()=='-notraceserver' for a in args),'DUPLICATE_NOTRACESERVER'
 args.extend(('-notraceserver','-PWGv3RigDisabledOwnerProbe25','-PWGv3RigHandLQuad49'))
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
   expected=candidate['outputs'][x['path']]['sha256'] if x['path'] in candidate['outputs'] else x['sha256']
   actual=sha(p/x['path'])
   assert actual==expected,f"protected drift {x['path']} expected={expected} actual={actual}"
  assert sha(mapfile)==maphash,'map drift'
  assert sha(dll)==newsha,'candidate DLL drift'
  assert sha(modules)==candidate['outputs'][str(modules.relative_to(p)).replace('\\','/')]['sha256'],'modules drift'
  assert sha(backup/dllrel)==baseline,'baseline DLL backup drift'
 known=set();next_scan=0.0
 def scan_related(force=False,strict=True,deadline=None):
  nonlocal known,next_scan
  if not force and time.monotonic()<next_scan:return None
  bound=global_deadline if deadline is None else min(global_deadline,deadline)
  remaining=bound-time.monotonic()
  if remaining<=0:raise RuntimeError('PROCESS_CENSUS_DEADLINE')
  rows=process_snapshot(timeout=min(5,remaining))
  live=ue.poll() is None
  known,owned,foreign=classify_processes(rows,ue.pid,os.getpid(),live,known)
  if live and not any(q['pid']==ue.pid for q in owned):raise RuntimeError('PROCESS_ROOT_NOT_OBSERVED')
  next_scan=time.monotonic()+4
  if foreign:
   runtime_result['foreignSeen']=foreign[:20]
   if strict:raise RuntimeError('FOREIGN_UE_BUILD_PROCESS: '+str(foreign[:20]))
  return owned,foreign
 def drain_related():
  deadline=min(global_deadline,time.monotonic()+10)
  observed=[]
  while time.monotonic()<deadline:
   owned,foreign=scan_related(force=True,strict=False,deadline=deadline)
   if foreign:
    runtime_result['processDrain']={'status':'FOREIGN_BLOCKER','foreign':foreign[:20],'related':owned[:20]}
    raise RuntimeError('FOREIGN_UE_BUILD_PROCESS_AFTER_QUIT: '+str(foreign[:20]))
   if not owned:
    runtime_result['processDrain']={'status':'CLEAR','relatedSeen':observed}
    return
   for q in owned:
    if q not in observed and len(observed)<20:observed.append(q)
   time.sleep(max(0,min(.25,deadline-time.monotonic())))
  runtime_result['processDrain']={'status':'RELATED_DRAIN_TIMEOUT','relatedSeen':observed}
  raise RuntimeError('RELATED_DRAIN_TIMEOUT')
 def wait(predicate,seconds):
  end=min(time.monotonic()+seconds,global_deadline-40)
  while time.monotonic()<end:
   assert ue.poll() is None,'UE exited '+str(ue.returncode)
   scan_related()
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
 def full(s,v):
  if not ready(s):return False
  # input-ready is one-shot per epoch, current state must be fresh.
  return ident(v) and all(v.get(key)==s.get(key) for key in ('pawn_id','player_id','pawn_epoch','ready_epoch')) and v.get('kind')=='input_ready' and v.get('legacy_writers_active') is False and paths(v) and {pathlib.Path(x) for x in v['writer_paths']}=={save} or miss('full writer receipt identity/paths mismatch')
 runtime_result={'status':'STARTING','run':run,'F9':0,'exit':None}
 ue=None;hwnd=None
 try:
  guard();assert census()==0
  with (r/'UE.stdout.log').open('wb') as stdout:
   started=time.monotonic();global_deadline=started+590
   ue=subprocess.Popen(args,cwd=str(p),stdout=stdout,stderr=subprocess.STDOUT)
  runtime_result.update(pid=ue.pid);state('SP_STARTED',pid=ue.pid,run=run,dll=dllhash)
  s=wait(c_ready,500)
  guard();raw=native()
  assert "Game class is 'PWGv3SandboxGameMode'" in raw and 'PWGv3_GATE_OPEN' in raw and 'pawn=BP_SirrohCharacter_C' in raw,'actual GameMode/pawn gate'
  assert 'PWGv3_LEGACY_PROFILE_CALLBACK_SUPPRESSED opt_in=1' in raw,'DEC015 suppression absent'
  assert 'D2_INITIALIZED enabled=0' in raw and 'D2_INITIAL_FIXTURE status=0' in raw,'initial fixture receipt absent'
  probes=re.findall(r'PWGv3_PHYSICAL_PROBE ok=(\d+) bytes=(\d+) file=([^\r\n]+)',raw)
  assert probes and all(ok=='1' and int(n)>0 and pathlib.Path(path).parent==save and not pathlib.Path(path).exists() for ok,n,path in probes),'physical probe mismatch'
  assert save.is_dir() and not list(save.rglob('*.sav')) and not (root/'Saved/PWGv3Persistence').exists()
  assert not (bridge/'input-ready.json').exists(),'WRITER_PREEXISTING_RECEIPT'
  if 'D2_WRITER_OBSERVATION' in raw:raise RuntimeError('WRITER_PREEXISTING_LOG')
  writer_not_before=s['utc']
  report=dict(version=1,pid=ue.pid,nonce=nonce,run_id=run,role='standalone',commit=commit,build_id=dllhash,connection_id=s['player_id'],pawn_epoch=s['pawn_epoch'],ready_epoch=s['ready_epoch'],scope='D2_known_writers_observed',legacy_writers_active=False,writer_paths=[str(save)])
  (r/'writer-evidence.json').write_text(json.dumps({'report':report,'state':s,'physical_probes':probes,'protected':len(protected),'savesMatch':True},indent=2),encoding='utf-8')
  tmp=private/'writer-observation.pending';dest=private/'writer-observation.json'
  assert not dest.exists()
  with tmp.open('x',encoding='utf-8') as f:json.dump(report,f);f.flush();os.fsync(f.fileno())
  os.replace(tmp,dest)
  writer_deadline=min(time.monotonic()+20,global_deadline-40)
  def writer_poll():
   if ue.poll() is not None:raise RuntimeError('WRITER_UE_EXITED: '+str(ue.returncode))
   scan_related()
   raw=native()
   if any(x in raw for x in ('PWGv3_GATE_DENIED','GP020_DENY ','GP020D32_DENY ')):
    raise RuntimeError('WRITER_NATIVE_GATE_DENIED')
   hit=writer_line(raw,report,writer_not_before)
   if hit:event('writer_log_observed',line=hit[0])
   cur=getstate()
   if cur is None:return None
   writer_binding(cur,None,report,writer_not_before)
   if not ready(cur):return None
   try:v=readjson(bridge/'input-ready.json')
   except (OSError,ValueError):
    miss('WRITER_RECEIPT_ABSENT_OR_UNREADABLE');return None
   if not writer_binding(cur,v,report,writer_not_before):
    miss('WRITER_RECEIPT_AHEAD_OF_STATE');return None
   if not full(cur,v):raise RuntimeError('WRITER_FULL_RECEIPT_GATE_MISMATCH: '+last_gap)
   if 'writer_receipt_observed' not in events:
    (r/'writer-receipt-observed.json').write_text(json.dumps({'state':cur,'receipt':v},indent=2),encoding='utf-8')
    event('writer_receipt_observed',pawn_epoch=cur['pawn_epoch'],ready_epoch=cur['ready_epoch'])
   if hit is None:
    miss('WRITER_ACCEPT_LOG_NOT_VISIBLE');return None
   if hit[1]>parse_utc(cur['utc']):
    miss('WRITER_ACCEPT_LOG_AHEAD_OF_STATE');return None
   return cur,v,hit[0]
  def joint():
   try:return await_joint(writer_poll,writer_deadline,time.monotonic,time.sleep)
   except RuntimeError as e:
    if str(e)=='WRITER_JOINT_TIMEOUT':raise RuntimeError('WRITER_JOINT_TIMEOUT: '+last_gap) from e
    raise
  s,v,line=joint()
  event('full_observed',pawn_epoch=s['pawn_epoch'],ready_epoch=s['ready_epoch'])
  (r/'ready.json').write_text(json.dumps({'state':s,'receipt':v,'writerLog':line},indent=2),encoding='utf-8')
  guard();scan_related(force=True)
  w=windows();assert len(w)==1,'ambiguous owned window '+str(w)
  # Reconfirm current fresh state and the SAME report/receipt/log after guard.
  s,v,line=joint()
  (r/'ready.json').write_text(json.dumps({'state':s,'receipt':v,'writerLog':line},indent=2),encoding='utf-8')
  assert fresh(s) and time.monotonic()<writer_deadline,'WRITER_FINAL_FRESHNESS_LOST'
  hwnd=w[0][0];owner=W.DWORD();u.GetWindowThreadProcessId(hwnd,C.byref(owner))
  assert owner.value==ue.pid and ue.poll() is None,'F9_WINDOW_OWNER_CHANGED'
  assert runtime_result['F9']==0,'F9_ALREADY_SENT'
  scan=u.MapVirtualKeyW(0x78,0)
  assert u.PostMessageW(hwnd,0x100,0x78,1|(scan<<16)),'F9 press'
  runtime_result['F9']=1
  try:time.sleep(.12)
  finally:assert u.PostMessageW(hwnd,0x101,0x78,1|(scan<<16)|(1<<30)|(1<<31)),'F9 release'
  state('SP_F9_ONCE',pid=ue.pid,epoch=s['pawn_epoch'],ready=s['ready_epoch'],window=w[0][1])
  deadline=min(time.monotonic()+12,global_deadline-40)
  while time.monotonic()<deadline:
   scan_related()
   raw=native()
   ends=re.findall(r'GP020_RIG_WITNESS27_END stamp=[^\r\n]+',raw)
   if ends:
    assert len(ends)==1 and len(re.findall(r'GP020_RIG_D32_OWNER25 app_frame=[^\r\n]+',raw))==1,'duplicate witness'
    assert 'GP020D32_DOMAIN_ORIGIN' in raw and re.search(r'GP020D32_COMMON frame=1 native_frame=\d+ players=1\b',raw)
    assert 'admission=0 get_up=NOT_RUN' in ends[0]
    runtime_result.update(status='MARKER_OBSERVED',witnessEnd=ends[0])
    break
   if 'GP020C_ACTIVATION_REFUSED' in raw or 'GP020D32_DENY ' in raw or 'GP020_DENY ' in raw:raise RuntimeError('F9 activation/domain refused')
   if ue.poll() is not None:raise RuntimeError('UE exited before new witness '+str(ue.returncode))
   time.sleep(.1)
  else:raise RuntimeError('WITNESS27 timeout after one F9')

 except Exception as e:
  runtime_result.update(status='SP_STOP',reason=str(e) or type(e).__name__);print(traceback.format_exc(),flush=True)
 finally:
  cleanup_error=None
  if ue is not None:
   try:
    # First record observed ownership; a foreign process must not prevent
    # closing our own UE, nor be treated as an owned drain candidate.
    try:scan_related(force=True,strict=False)
    except Exception as e:runtime_result['preQuitCensusError']=str(e)
    if ue.poll() is None:
     for hwnd,title in windows():u.PostMessageW(hwnd,0x10,0,0)
     try:ue.wait(timeout=max(.1,min(30,global_deadline-time.monotonic()-10)))
     except subprocess.TimeoutExpired:
      runtime_result['forcedOwnedStop']=True
      # Popen owns the process handle; do not kill a PID tree or other processes.
      if ue.poll() is None:ue.kill()
      ue.wait(timeout=max(.1,min(5,global_deadline-time.monotonic()-5)))
    runtime_result['exit']=ue.returncode
    event('ue_terminal',exit=ue.returncode,forced=runtime_result.get('forcedOwnedStop',False))
    drain_related()
   except Exception as e:
    cleanup_error=str(e) or type(e).__name__
    runtime_result['cleanupError']=cleanup_error
    runtime_result['exit']=ue.poll()
    print(traceback.format_exc(),flush=True)
   runtime_result['elapsedSeconds']=round(time.monotonic()-started,3)
   runtime_result['timing']=events
   runtime_result['lastUnmet']=last_gap if runtime_result['status']=='SP_STOP' else None
   if log.exists():runtime_result['logSHA256']=sha(log)
   runtime_result['remainingReady']=[str(f.name) for f in (bridge/'input-ready.json',bridge/'c-input-ready.json') if f.exists()]
   runtime_result['roleSaves']=[str(f.relative_to(root)) for f in save.rglob('*.sav')]
   runtime_result['persistence']=(root/'Saved/PWGv3Persistence').exists()
  (r/'runtime-result.json').write_text(json.dumps(runtime_result,indent=2),encoding='utf-8')
  print('RUNTIME_RESULT',json.dumps(runtime_result),flush=True)
 if ue is None:raise RuntimeError('SP_NOT_STARTED: '+runtime_result.get('reason','unknown'))
 if runtime_result.get('foreignSeen'):raise RuntimeError('FOREIGN_UE_BUILD_PROCESS_OBSERVED')
 if cleanup_error:raise RuntimeError('SP_CLEANUP: '+cleanup_error)
 if runtime_result.get('exit')!=0 or runtime_result.get('forcedOwnedStop') or runtime_result.get('remainingReady') or runtime_result.get('roleSaves') or runtime_result.get('persistence'):raise RuntimeError('SP_CLEANUP_NOT_CLEAN')
 if runtime_result['status']!='MARKER_OBSERVED':raise RuntimeError(runtime_result.get('reason','SP stopped'))

try:
 (r/'rollback-manifest.json').write_text(json.dumps(dict(files=files,dirs=sorted(dirs),protected=protected,trees=trees,absent=absent,mapSHA256=maphash,saves=savebefore,baselineBinaries=basebins),indent=2))
 state('ADMITTED',free=free,stage=111,overlay=112,preimages=18,absent=94,processes=0,mapSHA256=maphash)
 for name in trees:orig[name]=inventory(p/name)
 assert orig==history['trees'] and set(absent)==set(history['absent']),'recent verified baseline drift'
 (r/'tree-preimages.json').write_text(json.dumps(dict(trees=orig,absent=absent),indent=2))
 assert census()==0
 for name in trees:
  f=p/name;dst=backup/name;dst.parent.mkdir(parents=True,exist_ok=True);assert not dst.exists()
  f.rename(dst);moved.append(name);state('TREE_MOVED',moved=moved)
  shutil.copytree(dst,f,copy_function=shutil.copy2);assert inventory(f)==orig[name] and inventory(dst)==orig[name],name
 state('TREES_SECURED',moved=moved,treeManifestSHA256=sha(r/'tree-preimages.json'))
 for x in files:
  f=p/x['path'];assert (not f.exists()) if x['before']=='ABSENT' else (f.is_file() and sha(f)==x['beforeSHA256']),x['path']
 for x in files:
  f=p/x['path'];f.parent.mkdir(parents=True,exist_ok=True);overlaid.append(x);shutil.copy2(P(x['source']),f);assert sha(f)==x['afterSHA256']
 assert sha(mapfile)==maphash and saves()==savebefore and census()==0
 # Explicitly invalidate ONLY the two stale object outputs in secured working tree.
 fresh={}
 stale={'CombatBodySolver.cpp':'cf743cf056dceeed8f7feeeaa3d451b95f54ee91e27aecc7cf521a4d6cb9b813','CombatReactionCatalog.cpp':'ce7443374e6081a1dc3853508befab39bb7bbe0264aabe5e1b4a9b093153ab52'}
 for name,h in stale.items():
  rel='Source/Sirroh_Reimagineg_v3/Private/Combat/'+name
  src=p/rel; obj=p/'Intermediate/Build/Win64/x64/UnrealEditor/Development/Sirroh_Reimagineg_v3'/(name+'.obj')
  safe(obj);assert sha(obj)==h and sha(src)==actual['files'][rel]['postimage']['sha256']
  assert sha(backup/obj.relative_to(p))==h
  t=time.time_ns();os.utime(src,ns=(t,t))
  assert src.stat().st_mtime_ns>obj.stat().st_mtime_ns and sha(src)==actual['files'][rel]['postimage']['sha256']
  dst=r/'Invalidated'/obj.name;dst.parent.mkdir(exist_ok=True);assert not dst.exists();obj.rename(dst);assert sha(dst)==h and not obj.exists()
  fresh[name]=dict(sourceSHA256=sha(src),sourceMtimeNs=src.stat().st_mtime_ns,oldObjectSHA256=h,objectPath=obj.relative_to(p).as_posix(),invalidated=True)
 (r/'fresh-objects.json').write_text(json.dumps(fresh,indent=2))
 state('OBJECTS_INVALIDATED',objects=fresh)
 assert census()==0
 assert remaining()>=1000,'TIME_RESERVE_BEFORE_BUILD'
 env=os.environ.copy();env['PWGV3_BOX2D_VERSION']='3.2.0'
 cmd='"'+str(build)+r'" AST_V1_18Editor Win64 Development -Project="D:\PWG\AST_V1_18.uproject" -WaitMutex -NoHotReloadFromIDE -Log="D:\PWGT\RIG-NATIVE-READY-01\NativeRun\UBT.log"'
 with (r/'build.stdout.log').open('wb') as log:
  proc=subprocess.Popen(cmd,shell=True,cwd=str(p),env=env,stdout=log,stderr=subprocess.STDOUT);state('BUILD_STARTED',pid=proc.pid,command=cmd,env='PWGV3_BOX2D_VERSION=3.2.0',moved=moved,source=len(overlaid))
  # A turn/checkpoint is not a build timeout. Preserve the active transaction.
  rc=proc.wait()
 state('BUILD_EXIT',exit=rc,failure=failure)
 if rc==0 and not failure:
  logtext=(r/'build.stdout.log').read_text(encoding='utf-8',errors='replace')
  for name,row in fresh.items():
   obj=p/row['objectPath']
   assert 'Compile [x64] '+name in logtext,('missing compile action',name)
   assert obj.is_file() and sha(obj)!=row['oldObjectSHA256'],('stale object',name)
   row.update(newObjectSHA256=sha(obj),newObjectMtimeNs=obj.stat().st_mtime_ns,compileObserved=True)
  (r/'fresh-objects.json').write_text(json.dumps(fresh,indent=2))
  target=r/'Candidate';target.mkdir();out={}
  for n in bins:
   f=p/n;assert f.is_file();h=sha(f)
   dst=target/n;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(f,dst);assert sha(dst)==h
   out[n]=dict(sha256=h,bytes=f.stat().st_size,baselineSHA256=basebins[n])
  assert out[bins[1]]['sha256']!=basebins[bins[1]] and out[bins[4]]['sha256']!=basebins[bins[4]],'Both changed modules must be rebuilt'
  candidate=dict(sourceProofSHA256=sha(proof),sourcePatchSHA256=sha(patch),lateJoinPatchSHA256=sha(hp),lateJoinManifestSHA256=sha(hm),compileFixSHA256=sha(fix),compileFixManifestSHA256=sha(fm),pollReadyFixSHA256=sha(fix34),pollReadyFixManifestSHA256=sha(fm34),inputs={x['path']:x['afterSHA256'] for x in files},outputs=out,freshObjects=fresh)
  (r/'candidate-manifest.json').write_text(json.dumps(candidate,indent=2))
  # Retain exact new plugin link command and imported symbols evidence.
  rsp=p/'Plugins/AST_PWGv3/Intermediate/Build/Win64/x64/UnrealEditor/Development/AST_PWGv3/UnrealEditor-AST_PWGv3.dll.rsp'
  assert rsp.is_file();rspt=rsp.read_text(encoding='utf-8-sig',errors='strict')
  netlines=[x.strip() for x in rspt.splitlines() if 'UnrealEditor-NetCore.lib' in x]
  linklines={}
  for name,v in libs.items():
   ls=[x.strip() for x in rspt.splitlines() if 'UnrealEditor-'+name+'.lib' in x]
   assert len(ls)==1,('LINK_RESPONSE_MISSING_OR_AMBIGUOUS',name)
   assert sha(P(v['path']))==v['sha256'],name
   linklines[name]=ls[0]
  assert len(netlines)==1
  shutil.copy2(rsp,r/'plugin-link.rsp');assert sha(r/'plugin-link.rsp')==sha(rsp)
  # Check actual executed link action, not merely the planned response.
  assert 'Link [x64] UnrealEditor-AST_PWGv3.dll' in logtext and 'Link [x64] UnrealEditor-Sirroh_Reimagineg_v3.dll' in logtext,'LINK_ACTION_NOT_OBSERVED'
  dump=P(lib['tool']);assert dump.is_file()
  imp=subprocess.run([str(dump),'/imports',str(dll)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=25)
  (r/'plugin-imports.txt').write_bytes(imp.stdout)
  assert imp.returncode==0
  it=imp.stdout.decode('utf-8',errors='replace')
  for name in libs:assert 'UnrealEditor-'+name+'.dll' in it,('IMPORT_NOT_OBSERVED',name)
  candidate.update(composeProofSHA256=sha(r/'compose-proof.json'),netCorePatchSHA256=sha(np),netCoreManifestSHA256=sha(nm),
    resimPatchSHA256=sha(resim),parentCP41ProofSHA256=sha(cp41/'compose-proof.json'),actualLinkActions=True,
    dependencyPatchSHA256=sha(dep),parentCP42ProofSHA256=sha(cp42/'compose-proof.json'),
    admissionPatchSHA256=sha(adpatch),parentCP43CandidateSHA256=sha(cp43/'candidate-manifest.json'),parentCP43ProofSHA256=sha(cp43/'compose-proof.json'),
    parentCP46CandidateSHA256=sha(cp46/'candidate-manifest.json'),parentCP46ProofSHA256=sha(cp46/'compose-proof.json'),quadPatchSHA256=sha(q50p),bindPatchSHA256=sha(q51p),localPatchSHA256=sha(q54p),parentCP52ProofSHA256=sha(cp52/'compose-proof.json'),handoffSHA256=sha(handoffRoot/'handoff.json'),
    actualLinkLibraries={name:dict(path=v['path'],sha256=v['sha256'],responseLine=linklines[name],dllImportObserved=True) for name,v in libs.items()},
    pluginImportsSHA256=sha(r/'plugin-imports.txt'),netCoreImportObserved=True,
    receiverPatchSHA256=sha(rpfile),witnessPatchSHA256=sha(wpfile),mapSHA256=maphash,buildExit=rc,
    buildLogSHA256=sha(r/'build.stdout.log'),UBTLogSHA256=sha(r/'UBT.log'),netCoreLibrarySHA256=sha(libpath),
    netCoreLinkResponseSHA256=sha(r/'plugin-link.rsp'),netCoreLinkLine=netlines[0],sourceIdentity='945bc43fbb98fb6935e0aebcd360cf12b5aef067',runtimeAssetSHA256=sha(assetfile))
  (r/'candidate-manifest.json').write_text(json.dumps(candidate,indent=2))
  print('CANDIDATE',json.dumps(out),flush=True)
  state('CANDIDATE_RETAINED',candidateManifestSHA256=sha(r/'candidate-manifest.json'),outputs=out,netCoreLinkLine=netlines[0])
  newsha=out[dllrel]['sha256']
  assert newsha!=cm52['outputs'][dllrel]['sha256'],'CP54 plugin must differ from CP52'
  if remaining()>=650:
   try:runtime_once(newsha)
   finally:
    if runpath is not None:
     log=runpath/'GP-010-B/roles/standalone/1/UE.log'
     if log.exists():
      with (r/'reader-output.json').open('wb') as o,(r/'reader.stderr.log').open('wb') as e:
       rr=subprocess.run([sys.executable,'-I','-B',str(reader),str(log),str(profile),str(mathsrc)],stdout=o,stderr=e,timeout=40)
      runtime_result['readerExit']=rr.returncode;runtime_result['readerSHA256']=sha(r/'reader-output.json')
      (r/'runtime-result.json').write_text(json.dumps(runtime_result,indent=2))
  else:
   runtime_result={'status':'NOT_RUN_TIME_RESERVE','F9':0,'remainingSeconds':remaining()}
   (r/'runtime-result.json').write_text(json.dumps(runtime_result,indent=2))

except Exception as e:
 failure=str(e);print(traceback.format_exc(),flush=True)
finally:
 try:
  result=rollback()
  assert {f.relative_to(cp43/'Stage').as_posix():pin(f.read_bytes()) for f in (cp43/'Stage').rglob('*') if f.is_file()}==old43['inputs']
  for n,v in cm43['outputs'].items():assert sha(cp43/'Candidate'/n)==v['sha256']
  assert {f.relative_to(cp46/'Stage').as_posix():pin(f.read_bytes()) for f in (cp46/'Stage').rglob('*') if f.is_file()}==old46['inputs']
  for n,v in cm46['outputs'].items():assert sha(cp46/'Candidate'/n)==v['sha256']
  assert {f.relative_to(cp52/'Stage').as_posix():pin(f.read_bytes()) for f in (cp52/'Stage').rglob('*') if f.is_file()}==old52['inputs']
  for n,v in cm52['outputs'].items():assert sha(cp52/'Candidate'/n)==v['sha256']
  assert {f.relative_to(handoffRoot/'Stage').as_posix():pin(f.read_bytes()) for f in (handoffRoot/'Stage').rglob('*') if f.is_file()}==handoff['inputs']
  state('RESTORED_SLOT_RELEASED',exit=rc,failure=failure,candidateManifestSHA256=sha(r/'candidate-manifest.json') if candidate else None,runtime=runtime_result,**result,stdoutSHA256=sha(r/'build.stdout.log') if (r/'build.stdout.log').exists() else None,ubtSHA256=sha(r/'UBT.log') if (r/'UBT.log').exists() else None,disposableTreesRetained=str(discard) if discard.exists() else None,freeAfter=shutil.disk_usage(p).free)
 except Exception as e:
  print(traceback.format_exc(),flush=True);state('STOP_ROLLBACK_PENDING',exit=rc,failure=failure,error=str(e),moved=moved,overlaid=[x['path'] for x in overlaid]);sys.exit(3)
sys.exit(0 if rc==0 and not failure else 2)
