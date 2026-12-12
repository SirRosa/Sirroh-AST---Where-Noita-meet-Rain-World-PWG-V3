from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'I1-passage-H-MP1712-gated-128.py').read_text(encoding='utf-8-sig')
def rep(a,b):
 global s
 assert s.count(a)==1,(a[:120],s.count(a));s=s.replace(a,b)
rep("+'-I1-PASSAGE-H';out=","+'-I1-PASSAGE-I';out=")
rep("'mp1712-release-gate.py'","'mp1714-release-gate.py'")
rep("'MP-1712-release.json'","'MP-1714-release.json'")
# Use actual authored slab bottom at z20, retain exact horizontal safety
# margin, native ownership, independent local/authority and landing proof.
rep("  cross=[v for v in local if v['active'] and -85<v['pos']['x']<45 and -260<v['pos']['z']<10 and v['vel']['z']<0]","  cross=[v for v in local if v['active'] and -85<v['pos']['x']<45 and -260<v['pos']['z']<20 and v['vel']['z']<0]")
rep("  authCross=[v for v in authority if v['active'] and -85<v['root']['x']<45 and -260<v['root']['z']<10 and v['root']['vz']<0]","  authCross=[v for v in authority if v['active'] and -85<v['root']['x']<45 and -260<v['root']['z']<20 and v['root']['vz']<0]")
rep(" def exact_cross(evidence):\n  lo,hi=verdict['aperture']['safeCenterCm']",""" def exact_cross(evidence):
  lo,hi=verdict['aperture']['safeCenterCm']
  slab=runpy.run_path(str(P(__file__).parent/'I1-slab-crossing-proof.py'))
  who=evidence['landing']['local']['role']
  proof=slab['read_trace'](out/(who+'-actual-descent.jsonl'),verdict['aperture'])
  assert proof['pass'],'actual above/below slab and interior margin witness absent'
  evidence['slabBottomCm']=slab['SLAB_BOTTOM']
  evidence['legacyZBelow10']=bool(any(v['pos']['z']<10 for v in proof['local']) and any(v['root']['z']<10 for v in proof['authority']))""")
# Host ordinary entry: release sooner during descent, rather than keep
# rightward motor command until z80. No extra input or synthetic pose.
rep("      if allow_drop and b['pos']['z']<80:return dict(outcome='descending',trace=trace,last=b)","      if allow_drop and (b['pos']['z']<80 or (not b['grounded'] and b['vel']['z']<-80 and b['pos']['x']>=-35)):return dict(outcome='descending',trace=trace,last=b)")
# There are two occurrences with different indent; first is while held.
out=O/'I1-passage-I-MP1714-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('I1I prepared',hashlib.sha256(out.read_bytes()).hexdigest())
