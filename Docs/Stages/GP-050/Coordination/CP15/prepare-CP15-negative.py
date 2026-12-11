from pathlib import Path
import hashlib
O=Path(__file__).parent
s=(O/'A2-negative-gated-128.py').read_text(encoding='utf-8-sig')
assert s.count("'mp1708-release-gate.py'")==1
s=s.replace("'mp1708-release-gate.py'","'mp99-release-gate.py'")
assert s.count("'MP-1708-release.json'")==1
s=s.replace("'MP-1708-release.json'","'MP-99-release.json'")
# Preserve the actual remote denial evidence, including client network
# failure callback; no fabricated local reject and no reauthorization.
out=O/'A2-negative-MP99-gated-128.py'
compile(s,str(out),'exec')
out.write_text(s,encoding='utf-8')
print('negative runner',hashlib.sha256(out.read_bytes()).hexdigest())
print('MP99 gate',hashlib.sha256((O/'mp99-release-gate.py').read_bytes()).hexdigest())
