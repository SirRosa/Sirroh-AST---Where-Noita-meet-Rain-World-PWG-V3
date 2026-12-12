"""Verify actual J1 owner-side checkpoint/tail/staging and independent
durable/NP receipts. No claim of actual dormant network installation."""
from pathlib import Path
import json,re,hashlib,runpy,sys
O=Path(__file__).parent
run=sys.argv[1] if len(sys.argv)>1 else '20261211-GP050-D1-128-45ccf700227d-J1-OWNER-A'
p=O/run
raw=(p/'runtime-result.json').read_bytes();j=json.loads(raw);v=j['verdict']
assert j['status']=='J1_OWNER_TAIL_RUNTIME_SCOPED' and j['slotReleased'] and j['protectedSavesUnchanged'] and j['inputsUnchanged']
for role,r in j['roles'].items():
 assert r['exit']==0 and not r['faults']
 assert hashlib.sha256((p/(role+'-UE.log')).read_bytes()).hexdigest()==r['logSHA256']
h=(p/'host-UE.log').read_text(encoding='utf-8-sig',errors='replace')
c=(p/'client-UE.log').read_text(encoding='utf-8-sig',errors='replace')
def rows(s,marker):
 return [l[l.index(marker):] for l in s.splitlines() if marker in l and 'Command Line:' not in l and 'commandline' not in l]
f=lambda s:dict(re.findall(r'(\w+)=([^\s]+)',s))
assert rows(h,'GP050_J1_CAPTURE ')==[v['capture']]
assert rows(h,'GP050_J1_BASE_BYTES ')==[v['baseBytes']]
assert rows(h,'GP050_J1_TAIL ')==v['tail']
assert rows(h,'GP050_J1_STAGE_PASS ')==[v['stage']]
assert not rows(h,'GP050_J1_PILOT_FAIL ')
assert not rows(c,'GP050_J1_CAPTURE ') and not rows(c,'GP050_J1_STAGE_PASS ')
assert f(v['capture'])['base']=='1' and f(v['baseBytes'])['tx']=='1'
assert [int(f(r)['tx']) for r in v['tail']]==[2,3,4]
assert [int(f(r)['count']) for r in v['tail']]==[1,2,3]
assert all(0<int(f(r)['charged'])<=32*1024*1024 for r in v['tail'])
assert f(v['stage'])['head']=='4' and f(v['stage'])['tail']=='3' and f(v['stage'])['released']=='1'
assert int(f(v['stage'])['charged'])==int(f(v['tail'][-1])['charged'])
assert h.index(v['capture'])<h.index(v['baseBytes'])<h.index(v['tail'][0])<h.index(v['tail'][1])<h.index(v['tail'][2])<h.index(v['stage'])
for n,k in enumerate(('first_mutation','second_mutation','third_mutation'),2):
 r=v[k];assert r['alignment']['tx']==n
 assert r['ownerOutcome'] in (h if n!=3 else c)
 assert r['published'] in h and r['success'] in h
 assert r['alignment']['installed'] in h and r['alignment']['aligned'] in c
 assert h.index(v['tail'][n-2])<h.index(r['success'])
chain=runpy.run_path(str(O/'audit-I1-product-chain.py'));chain['audit'](run)
print('J1_OWNER_TAIL_INDEPENDENT_AUDIT_PASS',hashlib.sha256(raw).hexdigest(),v['stage'])
