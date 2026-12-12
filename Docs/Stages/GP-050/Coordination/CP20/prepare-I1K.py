from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'I1-passage-J-MP1714-gated-128.py').read_text(encoding='utf-8-sig')
assert s.count("+'-I1-PASSAGE-J';out=")==1
s=s.replace("+'-I1-PASSAGE-J';out=","+'-I1-PASSAGE-K';out=")
a=s.index(" def exact_cross(evidence):");b=s.index(" # Both roles are physically",a)
s=s[:a]+''' def exact_cross(evidence):
  who=evidence['landing']['local']['role']
  section=runpy.run_path(str(P(__file__).parent/'I1-capsule-section-proof.py'))
  proof=section['read_trace'](out/(who+'-actual-descent.jsonl'),verdict['aperture'])
  assert proof['passage'],'actual capsule/slab section witness absent'
  evidence['sectionWitness']=proof
  lo,hi=verdict['aperture']['safeCenterCm']
  evidence['legacyZBelow10']=bool(any(lo<=v['pos']['x']<=hi and v['pos']['z']<10 for v in evidence['cross']) and any(lo<=v['root']['x']<=hi and v['root']['z']<10 for v in evidence['authorityCross']))
  evidence['exactLocalCross']=[v['sample'] for v in proof['local']]
  evidence['exactAuthorityCross']=[v['sample'] for v in proof['authority']]
  return evidence
'''+s[b:]
out=O/'I1-passage-K-MP1714-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('I1K NOT_RUN',hashlib.sha256(out.read_bytes()).hexdigest())