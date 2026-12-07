from pathlib import Path
import shutil,json,hashlib,ast,sys,subprocess
r=Path(__file__).parent;old=Path('D:/PWGT/A2CP27');p=Path('D:/PWG')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def blob(f):
 b=f.read_bytes();return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
assert not (r/'Stage').exists() and not (r/'transaction.json').exists()
assert 'CP28_WAL_UNCHANGED 256' in (r/'test.stdout.log').read_text()
m=json.loads((old/'manifest.json').read_text());m['source']='e030fdfb73c25cc90f2f2b8a06ae17f3d0ee1db4'
assert json.loads((old/'transaction.json').read_text())['state']=='RESTORED_SLOT_RELEASED'
assert json.loads((old/'RecoveredMP256-transaction/transaction.json').read_text())['state']=='RESTORED_SLOT_RELEASED'
assert all(sha(p/x['path'])==x['sha256'] for x in m['base'])
assert all(sha(old/'Stage'/x['path'])==x['after'] and blob(old/'Stage'/x['path'])==x['blob'] for x in m['files'])
shutil.copytree(old/'Stage',r/'Stage')
files={x['path']:x for x in m['files']}
base={x['path']:x for x in m['base']}
expected={
 'Public/WorldField/Persistence/F5AsyncCommitGate.h':'b478feea91c0976c0fa5d97b19a4a8a66171d1cb',
 'Private/WorldField/Persistence/F5NativeAdapterUE.h':'190926b637eb2d6a71e0948501c6845f9a98d491',
 'Private/Physics2D/GP020D32/Runtime32.inl':'4410725d8c2f2ed634261f58b50f1dd5b52b93ad',
 'Public/WorldField/J1FieldOwner.h':'8dfa21dd12355f9f8e3d955356f6494a6c2f015c'}
for n,b in expected.items():
 path='Plugins/AST_PWGv3/Source/AST_PWGv3/'+n
 src=r/'Delta'/path;assert blob(src)==b and path in files
 dst=r/'Stage'/path;shutil.copy2(src,dst)
 files[path].update(after=sha(dst),blob=b)
 if path in base:base[path]['post_blob']=b
assert len(m['files'])==57 and len([x for x in m['files'] if x['before']])==31
(r/'manifest.json').write_text(json.dumps(m,indent=2))
s=(old/'transaction.py').read_text().replace('A2CP27','A2CP28').replace('d023b721a1e3f6016f35fba3fad8a1d6d59ad4d9',m['source']).replace(sha(old/'manifest.json'),sha(r/'manifest.json')).replace('--cp27-compile-once','--cp28-compile-once')
ast.parse(s);(r/'transaction.py').write_text(s)
print('CP28_BUILD_READY',sha(r/'manifest.json'),sha(r/'transaction.py'),flush=True)
subprocess.run([sys.executable,'-B','-u',str(r/'transaction.py'),'--cp28-compile-once'],check=True)
