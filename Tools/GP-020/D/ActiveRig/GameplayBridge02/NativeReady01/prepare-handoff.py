from pathlib import Path as P
import hashlib,json,shutil,subprocess,re,stat
r=P(r'D:\PWGT\RIG-NATIVE-READY-01')
cp=P(r'D:\PWGT\RIG-CP51-RIG-UE-01')
dec=P(r'D:\PWGT\RIG-DEC001-LOCAL-01')
sp=P(r'D:\PWGT\RIG-CP52-SP-02')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h'
base=cp/'Stage';stage=r/'Stage'
def sha(f):
 with f.open('rb') as s:return hashlib.file_digest(s,'sha256').hexdigest()
def pin(b):return dict(gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),sha256=hashlib.sha256(b).hexdigest(),bytes=len(b))
def read(f,h):
 assert sha(f)==h,(f,sha(f));return json.loads(f.read_text(encoding='utf-8'))
def inventory(root):
 out={}
 for f in root.rglob('*'):
  assert not f.is_symlink() and not (f.stat().st_file_attributes&stat.FILE_ATTRIBUTE_REPARSE_POINT),str(f)
  if f.is_file():out[f.relative_to(root).as_posix()]=pin(f.read_bytes())
 return out
assert not stage.exists() and not (r/'handoff.json').exists()
assert not r.is_symlink() and r.parent==P(r'D:\PWGT')
baseProof=read(cp/'compose-proof.json','94af3d959d407287f93028598715f711691ec72fc183ef50ba02660efd9ede9e')
p54=read(dec/'proof.json','439d0f3a7365ed3694173b51528d3f819606cc0289064746d9818936b4ab2005')
rb=read(cp/'rollback-manifest.json','899fc215d146fcda8b5aa9f90a920d70c8a9ead37edc437fdca5c48938aba7a7')
tx52=read(cp/'transaction.json','fd3b200d13b27e667be90a60fc968e7274c31198d8971eb6161a9c38250e799d')
tx53=read(sp/'transaction.json','ded5505a4c310d9b80d64d82ddb3664abb4a7ebe845bb94f576b42630fe6ac70')
candidate=read(cp/'candidate-manifest.json','e652c9d2f97bafb5b38040da9128a5f156cf30d4b5a267ea3f77299a80332c76')
phase=read(cp/'launch-phase-pins.json','02f91332678c1b3ac3a65cccfcc08d1951e4b65b5d46544c4021c0aa754a603a')
assert tx52['state']==tx53['state']=='RESTORED_SLOT_RELEASED' and tx52['processes']==tx53['processes']==0
assert tx52['baselineBinaries']==tx53['baselineBinaries']==rb['baselineBinaries']
assert tx52['source']==112 and tx52['trees']==12 and tx52['protected']==20 and tx52['saves']==2
assert tx53['sourceOverlay']==0 and tx53['overlay']==3
assert candidate['buildExit']==0 and candidate['composeProofSHA256']==sha(cp/'compose-proof.json')
for n,v in candidate['outputs'].items():
 f=cp/'Candidate'/n;assert f.stat().st_size==v['bytes'] and sha(f)==v['sha256']
old=baseProof['inputs'];assert len(old)==111 and inventory(base)==old
assert p54['preimage']==old[rel] and p54['file']==rel
patch=dec/'CP51-hand-l-local-DEC001.patch'
assert pin(patch.read_bytes())==p54['patch'] and sha(patch)=='22967df8f60bff9c70c8aaae124b5cc5adeb3eddd56fb7abd95379595587650b'
assert sum(v['bytes'] for v in old.values())<64*1024**2
shutil.copytree(base,stage)
assert inventory(stage)==old
def apply(*args):
 z=subprocess.run(['git','-c','core.autocrlf=false','apply',*args,str(patch)],cwd=stage,capture_output=True,timeout=10)
 assert z.returncode==0,(args,z.stderr.decode(errors='replace'))
apply('--check');apply()
new=inventory(stage);assert len(new)==111 and {k for k in old if old[k]!=new[k]}=={rel} and new[rel]==p54['postimage']
apply('--reverse','--check');apply('--reverse');assert inventory(stage)==old
apply();assert inventory(stage)==new and inventory(base)==old
# Prepare future rollback pins, NOT a new snapshot of D:/PWG. No access to shared working copy.
rows=[]
for x in rb['files']:
 n=x['path'];v=dict(x)
 if n in new:
  assert x['afterSHA256']==old[n]['sha256'];v.update(source=str(stage/n),afterSHA256=new[n]['sha256'])
  if x['before']!='ABSENT':
   f=cp/'Preimage'/n;assert pin(f.read_bytes())['gitBlob']==x['before'] and sha(f)==x['beforeSHA256']
 else:
  assert n.endswith('.uasset') and sha(P(x['source']))==x['afterSHA256']=='54264da8540a44990bda5f71bba89bf06ccd7d3bae4dde25a75e91f622db77b5'
 rows.append(v)
assert len(rows)==112 and sum(x['before']!='ABSENT' for x in rows)==18 and set(new)=={x['path'] for x in rows if not x['path'].endswith('.uasset')}
assert len(rb['trees'])==12 and len(rb['protected'])==20 and len(rb['saves'])==2
assert len(phase)==7
for x in phase:
 if x['path'] in new:assert x['candidate']=={k:new[x['path']][k] for k in ('sha256','bytes')}
 else:assert x['candidate']==x['baseline']
template=cp/'transaction-common32.py';assert sha(template)=='d99ec1185a0fb19c1bf1874d653cfdecd9a6101d9a82c1d193108258e5bff476'
launch=P(r'D:\PWGT\RIG-SP-PREFLIGHT-06\standalone-launch-manifest.json')
assert sha(launch)=='7bb2eb7a10b90c7d7cbc11b6bfda8486a13f9e4fc0b6f0e01c083eb0cf050cfa'
lm=json.loads(launch.read_text())
assert sum('-PWGv3RigPrepare02'==a for a in lm['launch']['argv'])==1
log=sp/'disposable-run/GP-010-B/roles/standalone/1/UE.log'
assert sha(log)=='b87bce0f4549a85bea8a427fa0167426599cbe6ac36c286a6f8b0014983c507d'
lines=log.read_text(encoding='utf-8-sig').splitlines()
assert 'joint_revolute_geometry=0/22 admission=0 gap=XZ_JOINT_UserConstraint_0_INDEX_0:JOINT_REVOLUTE_COUPLED_SWING_TWIST' in lines[2450]
assert 'joint=UserConstraint_0 index=0 source=1 linear_modes=2,2,2 twist=1 swing1=1 swing2=1' in lines[2543]
def locate(path,needle):
 a=(stage/path).read_text().splitlines();hits=[i+1 for i,l in enumerate(a) if needle in l];assert len(hits)==1,(path,needle,hits);return dict(path=path,line=hits[0],text=a[hits[0]-1])
prefix=rel.rsplit('/',1)[0]+'/'
runtime=prefix.replace('GP020P3/','GP020D32/')+'Runtime32.inl'
evidence=dict(firstJoint=locate(rel,'return Fail(TEXT("JOINT_REVOLUTE_COUPLED_SWING_TWIST"));'),
 firstFixtureEntry=locate(prefix+'RigBoundary32.h','s->owner!=Owner::Capsule||session.players.size()<2'),
 fixtureRoster=locate(prefix+'RigPlan32.h','std::array<Key,3> links{};'),
 nativeCaller=locate(runtime,'const auto Receipt=PWGv3RigPrepare02::ProbeDisabledAtOwner(Prepared,*Solver);'),
 noActiveContract=locate(rel,'NO_MEASURED_PLANAR_SHAPE_PAIR_POLICY_AND_SP_OWNER_HANDOFF'),
 logSHA256=sha(log),rawPolicyLine=2451,rawPolicy=lines[2450],rawJointLine=2544,rawJoint=lines[2543])
out=dict(status='CP54_SOURCE_STAGE_READY_NOT_ADMITTED',parent='945bc43fbb98fb6935e0aebcd360cf12b5aef067',patchCommit='53cb4afff05f2662b7a18a4cebfe0cd697298300',
 stage=str(stage),sourceCount=len(new),sourceBytes=sum(x['bytes'] for x in new.values()),inputs=new,baseInputs=old,changed=[rel],patch=pin(patch.read_bytes()),parentComposeSHA256=sha(cp/'compose-proof.json'),parentRollbackSHA256=sha(cp/'rollback-manifest.json'),parentCandidateSHA256=sha(cp/'candidate-manifest.json'),priorSPReleaseSHA256=sha(sp/'transaction.json'),
 rollbackTemplate=dict(files=rows,trees=rb['trees'],absent=rb['absent'],protected=rb['protected'],saves=rb['saves'],baselineBinaries=rb['baselineBinaries'],mapSHA256=rb['mapSHA256'],notCurrentSnapshot=True),
 launchPhasePins=phase,launchManifestSHA256=sha(launch),templateRunnerSHA256=sha(template),evidence=evidence,
 next=dict(owner='GP-020-RIG-4 (or Tester04 after GP-026 assignment)',map='/AST_PWGv3/Maps/L_PWGv3_Sandbox',role='standalone',originalPawn='/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C',flags=['-PWGv3RigPrepare02','-PWGv3RigDisabledOwnerProbe25','-PWGv3RigHandLQuad49'],startupSeconds=500,globalRuntimeSeconds=590,inputs='one F9 only after complete identity/fixture/writer receipt',criterion='actual four-point marker then strict native hand_l readback; report first subsequent owner gap; no active handoff claim',startCondition='new owner grant after NP131 physical release, current queue/census and fresh baseline/rollback/section28 budget',rollback='restore all 112 overlays, 12 trees, 20 protected, 2 saves, six baseline outputs and zero processes'),
 buildReady=True,buildStarted=False,slotReserved=False,sharedProjectTouched=False)
(r/'handoff.json').write_bytes((json.dumps(out,indent=2)+'\n').encode())
print('HANDOFF_SHA',sha(r/'handoff.json'),'SOURCE_FILES',len(new),'SOURCE_BYTES',out['sourceBytes'],'CHANGED',new[rel]['sha256'])
print('FIRST_JOINT',json.dumps(evidence['firstJoint']))
print('FIXTURE_SP',json.dumps(evidence['firstFixtureEntry']))
print('CALLER',json.dumps(evidence['nativeCaller']))
print('STAGE_APPLY_REVERSE_PASS NO_SHARED_WRITE')
