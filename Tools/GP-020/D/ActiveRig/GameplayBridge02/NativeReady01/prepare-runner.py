from pathlib import Path as P
import hashlib,json
r=P(r'D:\PWGT\RIG-NATIVE-READY-01')
cp=P(r'D:\PWGT\RIG-CP51-RIG-UE-01')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
old=cp/'transaction-common32.py'
assert sha(old)=='d99ec1185a0fb19c1bf1874d653cfdecd9a6101d9a82c1d193108258e5bff476'
assert sha(r/'handoff.json')=='0442b43b4b2c52f176cc827c2fbf6cd5dd7347ba6bb068549a95e1588a557cd2'
s=old.read_text(encoding='utf-8')
def rep(a,b):
 global s
 assert s.count(a)==1,a[:150]
 s=s.replace(a,b,1)
rep("r=P(r'D:\\PWGT\\RIG-CP51-RIG-UE-01');cp46=", "handoffRoot=P(r'D:\\PWGT\\RIG-NATIVE-READY-01');r=handoffRoot/'NativeRun';cp52=P(r'D:\\PWGT\\RIG-CP51-RIG-UE-01');cp46=")
rep("assert sys.argv==[sys.argv[0],'--authorized-once']\nassert not (r/'transaction.json').exists()\nsafe(p);safe(r)\nassert census()==0,'occupied slot'", """# This runner is deliberately NOT admitted by preparing the source handoff.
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
assert releasePath.resolve().is_relative_to(P(r'D:\\PWGT').resolve()) and releasePath.name=='transaction.json'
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
""")
rep("# Prior retained working trees are untouched.",r"""# CP54 exact local-corner delta, no other source changes.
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
# Prior retained working trees are untouched.""")
rep("owner='RIG-CP51-RIG-UE-01'","owner='RIG-NATIVE-READY-01'")
rep("basebins={n:sha(p/n) for n in bins};print","basebins={n:sha(p/n) for n in bins};assert basebins==released['baselineBinaries'];print")
rep("hard=datetime.datetime.fromisoformat('2026-12-04T15:24:15+01:00')","hard=datetime.datetime.now().astimezone()+datetime.timedelta(seconds=1800)")
rep("run='20261204-RIG-CP51-'","run='RIG-CP54-'+datetime.datetime.now().strftime('%Y%m%d')+'-'")
s=s.replace("db6f7e97047f1412efdfa0d21ccf26a8bf727266","945bc43fbb98fb6935e0aebcd360cf12b5aef067")
rep("global_deadline=started+220","global_deadline=started+590")
rep("s=wait(c_ready,150)","s=wait(c_ready,500)")
rep("assert remaining()>=510,'TIME_RESERVE_BEFORE_BUILD'","assert remaining()>=1000,'TIME_RESERVE_BEFORE_BUILD'")
rep(r"D:\PWGT\RIG-CP51-RIG-UE-01\UBT.log",r"D:\PWGT\RIG-NATIVE-READY-01\NativeRun\UBT.log")
rep("""  try:rc=proc.wait(timeout=min(300,max(1,remaining()-175)))
  except subprocess.TimeoutExpired:
   failure='OWNED_BUILD_TIMEOUT'
   subprocess.run(['taskkill','/PID',str(proc.pid),'/T','/F'],timeout=30,capture_output=True)
   rc=proc.wait(timeout=30)""","""  # A turn/checkpoint is not a build timeout. Preserve the active transaction.
  rc=proc.wait()""")
rep("parentCP46CandidateSHA256=sha(cp46/'candidate-manifest.json'),parentCP46ProofSHA256=sha(cp46/'compose-proof.json'),quadPatchSHA256=sha(q50p),bindPatchSHA256=sha(q51p),","parentCP46CandidateSHA256=sha(cp46/'candidate-manifest.json'),parentCP46ProofSHA256=sha(cp46/'compose-proof.json'),quadPatchSHA256=sha(q50p),bindPatchSHA256=sha(q51p),localPatchSHA256=sha(q54p),parentCP52ProofSHA256=sha(cp52/'compose-proof.json'),handoffSHA256=sha(handoffRoot/'handoff.json'),")
rep("assert newsha!=cm46['outputs'][dllrel]['sha256'],'CP51 plugin must differ from CP46'","assert newsha!=cm52['outputs'][dllrel]['sha256'],'CP54 plugin must differ from CP52'")
rep("if remaining()>=350:","if remaining()>=650:")
rep("  state('RESTORED_SLOT_RELEASED',exit=rc", """  assert {f.relative_to(cp52/'Stage').as_posix():pin(f.read_bytes()) for f in (cp52/'Stage').rglob('*') if f.is_file()}==old52['inputs']
  for n,v in cm52['outputs'].items():assert sha(cp52/'Candidate'/n)==v['sha256']
  assert {f.relative_to(handoffRoot/'Stage').as_posix():pin(f.read_bytes()) for f in (handoffRoot/'Stage').rglob('*') if f.is_file()}==handoff['inputs']
  state('RESTORED_SLOT_RELEASED',exit=rc""")
# Candidate input and output pins, rollback, native identity and writer gates are unchanged.
compile(s,'transaction-cp54','exec')
out=r/'transaction-cp54.py';assert not out.exists();out.write_bytes(s.encode())
print('RUNNER_SHA',sha(out),'BYTES',out.stat().st_size,'SYNTAX_PASS_NO_EXECUTION')
