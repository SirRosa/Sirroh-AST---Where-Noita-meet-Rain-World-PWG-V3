from pathlib import Path
import hashlib
O=Path(__file__).parent;s=(O/'I1-passage-G-prepared-128.py').read_text(encoding='utf-8-sig')
for a,b in [("'mp102-release-gate.py'","'mp1712-release-gate.py'"),("'MP-102-release.json'","'MP-1712-release.json'")]:
 assert s.count(a)==1,a;s=s.replace(a,b)
p=O/'I1-passage-G-MP1712-gated-128.py';compile(s,str(p),'exec');p.write_text(s,encoding='utf-8')
print('I1G gated',hashlib.sha256(p.read_bytes()).hexdigest())