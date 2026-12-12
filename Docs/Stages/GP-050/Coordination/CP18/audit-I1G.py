"""Independent read-only result and trace audit for actual I1G.
No live game launch, input, record repair, or synthesized poses.
"""
from pathlib import Path
import json,hashlib,runpy,re,sys
O=Path(__file__).parent
run='20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-'+(sys.argv[1] if len(sys.argv)>1 else 'G')
p=O/run
sha=lambda b:hashlib.sha256(b).hexdigest()
raw=(p/'runtime-result.json').read_bytes();j=json.loads(raw);v=j['verdict']
assert j['slotReleased'] and j['protectedSavesUnchanged'] and j['inputsUnchanged']
assert set(j['roles'])=={'host','client'} and all(q['exit']==0 and not q['faults'] for q in j['roles'].values())
for r,q in j['roles'].items():assert sha((p/(r+'-UE.log')).read_bytes())==q['logSHA256']
fields=lambda line:dict(re.findall(r'(\w+)=([^\s]+)',line))
decoder=runpy.run_path(str(O/'I1B-aperture-proof.py'))
wal=Path('D:/PWGT')/run/'F5-Isolated'/'TerrainJournal'
ap=decoder['verify_actual'](wal,v['first_mutation'],v['second_mutation'],fields)
assert json.loads(json.dumps(ap))==v['aperture']
ids=runpy.run_path(str(O/'I1-native-identity.py'))
w=[json.loads((p/(r+'-ready.json')).read_bytes())['state'] for r in ('host','client')]
bindings=ids['bind'](v['possession'],*w)
assert ap['first']['principal']==bindings['host']['native'] and ap['second']['principal']==bindings['client']['native']
lo,hi=ap['safeCenterCm'];summary={}
for r in ('client','host'):
 f=p/(r+'-actual-descent.jsonl')
 if not f.exists():continue
 data=f.read_bytes();rows=[json.loads(l) for l in data.splitlines()]
 local=[x['local'] for x in rows if 'local' in x];auth=[x['authority'] for x in rows if 'authority' in x]
 b=bindings[r]
 assert all(x['epoch']==b['epoch'] and x['ready']==b['ready'] for x in local)
 assert all(x['root']['player_id']==b['native'] and x['root']['role']==3 and x['epoch']==bindings['host']['epoch'] and x['ready']==bindings['host']['ready'] for x in auth)
 crossL={x['sequence']:(x['pos']['x'],x['pos']['z'],x['vel']['z']) for x in local if x['active'] and lo<=x['pos']['x']<=hi and -260<x['pos']['z']<10 and x['vel']['z']<0}
 crossA={x['root']['mover_last_tick_frame']:(x['root']['x'],x['root']['z'],x['root']['vz']) for x in auth if x['active'] and lo<=x['root']['x']<=hi and -260<x['root']['z']<10 and x['root']['vz']<0}
 landing=bool(local and auth and local[-1]['grounded'] and local[-1]['pos']['z']<-250 and abs(local[-1]['pos']['z']-auth[-1]['root']['z'])<2 and abs(local[-1]['pos']['x']-auth[-1]['root']['x'])<2 and abs(auth[-1]['root']['vz'])<1)
 summary[r]=dict(localRows=len(local),authorityRows=len(auth),localCrossFrames=crossL,authorityCrossFrames=crossA,matchedLanding=landing,traceSHA256=sha(data))
 k='ap_passage' if r=='client' else 'host_passage'
 if k in v:
  assert crossL and crossA and landing and sha(data)==v[k]['traceSHA256']
print(json.dumps(dict(status=j['status'],aperture=ap,bindings=bindings,descent=summary,resultSHA256=sha(raw)),indent=2))
if j['status']=='I1_RUNTIME_PASSAGE_SCOPED':
 assert set(summary)=={'host','client'} and all(x['localCrossFrames'] and x['authorityCrossFrames'] and x['matchedLanding'] for x in summary.values())
 t=v['third_mutation'];f=fields(t['ownerOutcome'])
 actual=decoder['target_from_record'](wal/'4.record',4,t['walSHA'],f['root'])
 assert actual==v['thirdOwner'] and actual['principal']==bindings['client']['native'] and actual['sequence']==2
 assert v['third_mutation']['alignment']['tx']==4
 print('I1_FULL_RUNTIME_AUDIT_PASS')
else:print('I1_SCOPED_EVIDENCE_ONLY')