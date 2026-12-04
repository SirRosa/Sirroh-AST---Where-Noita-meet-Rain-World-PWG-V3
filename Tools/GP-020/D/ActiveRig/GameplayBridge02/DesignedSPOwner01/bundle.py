from pathlib import Path as P
import hashlib,json,zipfile,base64,textwrap
r=P(r'D:\PWGT\RIG-CP57-OWNERSHIP-01');p=r/'portable'
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
proof=json.loads((r/'proof.json').read_text(encoding='utf-8'));assert sha(r/'proof.json')=='8b1c3e02fa9d6a96ecbf7a88db44533e3f61b593b0a9cef87cef583f01177df6'
for n,v in proof['portable'].items():assert sha(p/n)==v['sha256']
assert {x.relative_to(p).as_posix() for x in p.rglob('*') if x.is_file()}==set(proof['portable'])|{'test.cpp'}
z=r/'portable.zip'
with zipfile.ZipFile(z,'x',zipfile.ZIP_DEFLATED,compresslevel=9) as f:
 for n in sorted(set(proof['portable'])|{'test.cpp'}):f.write(p/n,n)
b64='\n'.join(textwrap.wrap(base64.b64encode(z.read_bytes()).decode(),76))+'\n';(r/'portable.zip.b64').write_bytes(b64.encode())
manifest={n:sha(p/n) for n in sorted(set(proof['portable'])|{'test.cpp'})};(r/'portable-manifest.json').write_bytes((json.dumps(dict(files=manifest,zipSHA256=sha(z),sourceProof=sha(r/'proof.json'),testGeometry='control shapes, measured CP53 roster and local anchors; explicit synthetic lease'),indent=2)+'\n').encode())
print('ZIP',sha(z),z.stat().st_size,'BASE64',sha(r/'portable.zip.b64'),'MANIFEST',sha(r/'portable-manifest.json'),'TEST',sha(p/'test.cpp'))
