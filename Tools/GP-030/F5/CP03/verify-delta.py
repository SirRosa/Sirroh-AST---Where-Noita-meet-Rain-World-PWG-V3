from pathlib import Path
import json, hashlib, subprocess, shutil
root=Path(__file__).parent
manifest=json.loads((root/'GP031B-CP07-preimages.json').read_text())
out=root/'apply-check'
out.mkdir(exist_ok=True)
prefix='Plugins/AST_PWGv3/Source/AST_PWGv3/'
for f in manifest['files']:
 rel=f['path'].removeprefix(prefix)
 if f['before_sha256'] is None:continue
 b=(root/'cp07'/rel).read_bytes()
 assert hashlib.sha256(b).hexdigest()==f['before_sha256']
 dest=out/f['path'];dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(b)
patch=root/'GP031B-CP07-async.patch'
subprocess.run(['git','apply','--check','--ignore-space-change',str(patch)],cwd=out,check=True)
subprocess.run(['git','apply','--ignore-space-change',str(patch)],cwd=out,check=True)
for f in manifest['files']:
 rel=f['path'].removeprefix(prefix)
 actual=(out/f['path']).read_bytes()
 expected=(root/'cp07-delta'/rel).read_bytes()
 assert actual.replace(b'\r\n',b'\n')==expected.replace(b'\r\n',b'\n'),rel
 # Preserve exact CP07 newline convention at import.
 if actual!=expected:
  (out/f['path']).write_bytes(expected)
 assert hashlib.sha256((out/f['path']).read_bytes()).hexdigest()==f['after_sha256']
print('PASS exact CP07 preimages, git apply, normalized comparison, final hashes',len(manifest['files']))
