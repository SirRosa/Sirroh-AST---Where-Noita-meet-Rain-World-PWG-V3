from pathlib import Path
import hashlib
O=Path(__file__).parent
for src,dst in [('A2-negative-MP101-gated-128.py','A2-negative-MP102-gated-128.py'),('I1-passage-E-gated-128.py','I1-passage-E-MP102-gated-128.py')]:
 s=(O/src).read_text(encoding='utf-8-sig')
 for a,b in [("'mp101-release-gate.py'","'mp102-release-gate.py'"),("'MP-101-release.json'","'MP-102-release.json'")]:
  assert s.count(a)==1,(src,a)
  s=s.replace(a,b)
 out=O/dst;compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
 print(dst,hashlib.sha256(out.read_bytes()).hexdigest())
print('MP102 gate',hashlib.sha256((O/'mp102-release-gate.py').read_bytes()).hexdigest())