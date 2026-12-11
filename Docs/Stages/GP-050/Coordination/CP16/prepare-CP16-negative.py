from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'A2-negative-MP99-gated-128.py').read_text(encoding='utf-8-sig')
assert s.count("'mp99-release-gate.py'")==1
s=s.replace("'mp99-release-gate.py'","'mp101-release-gate.py'")
assert s.count("'MP-99-release.json'")==1
s=s.replace("'MP-99-release.json'","'MP-101-release.json'")
out=O/'A2-negative-MP101-gated-128.py';compile(s,str(out),'exec');out.write_text(s,encoding='utf-8')
print('negative runner',hashlib.sha256(out.read_bytes()).hexdigest())
print('MP101 gate',hashlib.sha256((O/'mp101-release-gate.py').read_bytes()).hexdigest())