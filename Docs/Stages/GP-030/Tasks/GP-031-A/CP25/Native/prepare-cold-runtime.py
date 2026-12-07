from pathlib import Path
import hashlib,json,ast
r=Path(__file__).parent;old=Path('D:/PWGT/A22R01')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
q=json.loads((r/'candidate-manifest.json').read_text());t=json.loads((r/'transaction.json').read_text())
assert q['sourceIdentity']=='cad498a65877134503364beecae7659ff830dce3' and q['buildExit']==0 and t['state']=='RESTORED_SLOT_RELEASED' and not t['failure']
s=(old/'cold-mp.py').read_text()
for a,b in [('A22R01','A23R01'),('CP22','CP23'),('79f7810886d30fcc473ee4a291e270e2f1db255c',q['sourceIdentity']),(sha(old/'candidate-manifest.json'),sha(r/'candidate-manifest.json'))]:
 assert a in s,a;s=s.replace(a,b)
assert "if role=='host':args+=['-PWGv3GP031F5Replay='+coldSpec]" in s
assert "source=P('D:/PWGT/A17R01')" in s
ast.parse(s);(r/'cold-mp.py').write_text(s)
w=(old/'cold-runtime-transaction.py').read_text()
for a,b in [('A22R01','A23R01'),('CP22','CP23'),('79f7810886d30fcc473ee4a291e270e2f1db255c',q['sourceIdentity']),(sha(old/'candidate-manifest.json'),sha(r/'candidate-manifest.json')),(sha(old/'transaction.json'),sha(r/'transaction.json')),(sha(old/'cold-mp.py'),sha(r/'cold-mp.py')),(sha(old/'manifest.json'),sha(r/'manifest.json'))]:
 assert a in w,a;w=w.replace(a,b)
ast.parse(w);(r/'cold-runtime-transaction.py').write_text(w)
print('CP23_COLD_RUNTIME_READY',sha(r/'cold-mp.py'),sha(r/'cold-runtime-transaction.py'),flush=True)
