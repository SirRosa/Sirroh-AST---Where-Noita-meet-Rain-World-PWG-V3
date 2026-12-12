from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'audit-I1G.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("else 'G')","else 'I')")
rep("lo,hi=ap['safeCenterCm'];summary={}","lo,hi=ap['safeCenterCm'];summary={}\nslab=runpy.run_path(str(O/'I1-slab-crossing-proof.py'))")
rep(" crossL={x['sequence']:(x['pos']['x'],x['pos']['z'],x['vel']['z']) for x in local if x['active'] and lo<=x['pos']['x']<=hi and -260<x['pos']['z']<10 and x['vel']['z']<0}\n crossA={x['root']['mover_last_tick_frame']:(x['root']['x'],x['root']['z'],x['root']['vz']) for x in auth if x['active'] and lo<=x['root']['x']<=hi and -260<x['root']['z']<10 and x['root']['vz']<0}",""" proof=slab['crossing'](local,auth,lo,hi)
 crossL={x['sequence']:(x['pos']['x'],x['pos']['z'],x['vel']['z']) for x in proof['local']}
 crossA={x['root']['mover_last_tick_frame']:(x['root']['x'],x['root']['z'],x['root']['vz']) for x in proof['authority']}
 legacy=any(v[1]<10 for v in crossL.values()) and any(v[1]<10 for v in crossA.values())""")
rep("summary[r]=dict(localRows=len(local),authorityRows=len(auth),","summary[r]=dict(slabBottomCm=20,legacyZBelow10=legacy,localRows=len(local),authorityRows=len(auth),")
rep("  assert crossL and crossA and landing and sha(data)==v[k]['traceSHA256']","""  assert crossL and crossA and landing and sha(data)==v[k]['traceSHA256']
  if 'legacyZBelow10' in v[k]:assert legacy==v[k]['legacyZBelow10']""")
rep(" print('I1_FULL_RUNTIME_AUDIT_PASS')",""" clear=v['lowerReady'];local=clear['local'];ar=clear['authority']
 assert 90<=local['pos']['x']<=400 and local['pos']['x']-hi>90 and local['pos']['z']<-450 and local['grounded']
 assert ar['player_id']==bindings['client']['native'] and abs(ar['x']-local['pos']['x'])<2 and abs(ar['z']-local['pos']['z'])<2
 print('I1_FULL_RUNTIME_AUDIT_PASS')""")
out=O/'audit-I1I.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('audit',hashlib.sha256(out.read_bytes()).hexdigest())
