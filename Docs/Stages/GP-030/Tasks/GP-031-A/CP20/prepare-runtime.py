from pathlib import Path
import hashlib,json,ast
old=Path('D:/PWGT/T05A16R01');r=Path(__file__).parent
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
q=json.loads((r/'candidate-manifest.json').read_text());t=json.loads((r/'transaction.json').read_text())
assert q['sourceIdentity']=='369d84359bb105de2ef81f3d27dce56dfd6df2fc' and q['buildExit']==0 and t['state']=='RESTORED_SLOT_RELEASED' and not t['failure']
assert sha(old/'scaled-mp.py')=='27b281dfc56c1a615c59adbf8310952f9951cc3f4a15c7bb1c1a014f29fd13a7'
assert sha(old/'runtime-transaction.py')=='0fffd46b523e9bfbc412209b442a516718b9c6e94ea06c5afdebdf4010ed2edc'
common=[('T05A16R01','A17R01'),('CP16','CP17'),('20261206-T05','20261207-A'),('Tester05','GP-031-A'),('f28a2e90bc2724e73bcae29c11cfe7b7e6dc5cee',q['sourceIdentity']),('7a7c8848d7aec15546bf69007dae56a73c04e9f12af7da2f4089c7c90867dc26',sha(r/'candidate-manifest.json'))]
def transform(s,pairs):
 for a,b in pairs:
  assert a in s,a;s=s.replace(a,b)
 ast.parse(s);return s
s=transform((old/'scaled-mp.py').read_text(),common)
(r/'scaled-mp.py').write_text(s)
s=transform((old/'runtime-transaction.py').read_text(),[p for p in common if p[0]!='Tester05']+[
('663f8247770a4ec28fddb3d2546882c52006add4237c21e5233ad72be761fee5',sha(r/'transaction.json')),
('27b281dfc56c1a615c59adbf8310952f9951cc3f4a15c7bb1c1a014f29fd13a7',sha(r/'scaled-mp.py')),
('c2915e42ae287ac4f0b841984d74f6c38e17a08be865e21f2ae3061626b0d997',sha(r/'manifest.json'))])
(r/'runtime-transaction.py').write_text(s)
print('RUNTIME_READY',sha(r/'runtime-transaction.py'),sha(r/'scaled-mp.py'),flush=True)
