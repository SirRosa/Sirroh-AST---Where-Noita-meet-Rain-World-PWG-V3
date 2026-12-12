from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'audit-I1I.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("else 'I')","else 'K')")
rep("slab=runpy.run_path(str(O/'I1-slab-crossing-proof.py'))","section=runpy.run_path(str(O/'I1-capsule-section-proof.py'))")
rep(""" proof=slab['crossing'](local,auth,lo,hi)
 crossL={x['sequence']:(x['pos']['x'],x['pos']['z'],x['vel']['z']) for x in proof['local']}
 crossA={x['root']['mover_last_tick_frame']:(x['root']['x'],x['root']['z'],x['root']['vz']) for x in proof['authority']}
 legacy=any(v[1]<10 for v in crossL.values()) and any(v[1]<10 for v in crossA.values())""",""" proof=section['proof'](local,auth,ap)
 crossL={x['sample']['sequence']:{'position':x['sample']['pos'],'section':x['section']} for x in proof['local']}
 crossA={x['sample']['root']['mover_last_tick_frame']:{'x':x['sample']['root']['x'],'z':x['sample']['root']['z'],'vz':x['sample']['root']['vz'],'section':x['section']} for x in proof['authority']}
 legacy=any(lo<=x['pos']['x']<=hi and -260<x['pos']['z']<10 and x['vel']['z']<0 and x['active'] for x in local) and any(lo<=x['root']['x']<=hi and -260<x['root']['z']<10 and x['root']['vz']<0 and x['active'] for x in auth)""")
rep("  if 'legacyZBelow10' in v[k]:assert legacy==v[k]['legacyZBelow10']","""  if 'legacyZBelow10' in v[k]:assert legacy==v[k]['legacyZBelow10']
  if 'sectionWitness' in v[k]:assert proof==v[k]['sectionWitness']""")
rep(" assert v['third_mutation']['alignment']['tx']==4",""" assert int(v['third_mutation']['alignment']['tx'])==4
 assert actual['pawnGeneration']==bindings['client']['epoch']
 # Every actual independent durable owner receipt and chain checked.
 chain=runpy.run_path(str(O/'audit-I1-product-chain.py'))
 chain['audit'](run)""")
out=O/'audit-I1K.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('I1K audit SHA256',hashlib.sha256(out.read_bytes()).hexdigest())