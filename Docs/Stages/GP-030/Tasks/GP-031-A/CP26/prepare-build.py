from pathlib import Path
import shutil,json,hashlib,ast,sys,subprocess
r=Path(__file__).parent;old=Path('D:/PWGT/A23R01');p=Path('D:/PWG')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def blob(f):
 b=f.read_bytes();return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
def rep(s,a,b):
 assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
assert not (r/'Stage').exists() and not (r/'transaction.json').exists()
assert 'CP26_WAL_UNCHANGED 256' in (r/'test.stdout.log').read_text()
m=json.loads((old/'manifest.json').read_text());m['source']='8905c8fbbbeb6c2f2f7e92d0911c09ea323f0320'
assert all(sha(p/x['path'])==x['sha256'] for x in m['base'])
assert all(sha(old/'Stage'/x['path'])==x['after'] and blob(old/'Stage'/x['path'])==x['blob'] for x in m['files'])
shutil.copytree(old/'Stage',r/'Stage')
files={x['path']:x for x in m['files']}
base={x['path']:x for x in m['base']}
expected={
 'Private/Physics2D/GP020D32/Runtime32.inl':'d895a95988d9dd2b008108837b83cded02925cfb',
 'Private/Physics2D/GP020Terrain/J3RecoveredInitial32.h':'1f9d56cecad24b63843ec491a132b5dedd0059ee',
 'Private/Physics2D/GP020Terrain/J3ReplicaUE.h':'d3593ca1f2c327c776e95ad36785ede905f7c5c6',
 'Public/WorldField/J3InitialPacing32.h':'c5386cca1bdd7f345642ab23425d522112b8bb63'}
for n,b in expected.items():
 path='Plugins/AST_PWGv3/Source/AST_PWGv3/'+n
 src=r/'Delta'/path;assert blob(src)==b
 dst=r/'Stage'/path;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst)
 if path not in files:
  assert not (p/path).exists();x=dict(path=path,before=None,after=sha(dst),blob=b);m['files'].append(x);files[path]=x
 else:
  files[path].update(after=sha(dst),blob=b)
 if path in base:base[path]['post_blob']=b
assert len(m['files'])==56 and len([x for x in m['files'] if x['before']])==31
(r/'manifest.json').write_text(json.dumps(m,indent=2))
s=(old/'transaction.py').read_text().replace('A23R01','A2CP26').replace('cad498a65877134503364beecae7659ff830dce3',m['source']).replace('36e4fcff12f216eaa023e6b750852953d1f8cb21d661e721b6f7cbb5b95a8833',sha(r/'manifest.json')).replace('--cp23-compile-once','--cp26-compile-once').replace('len(files)==55','len(files)==56').replace('stage=55','stage=56').replace('newAbsent=24','newAbsent=25').replace('GP-031-A"','GP-031-A2"')
ast.parse(s);(r/'transaction.py').write_text(s)
print('CP26_BUILD_READY',sha(r/'manifest.json'),sha(r/'transaction.py'),flush=True)
subprocess.run([sys.executable,'-B','-u',str(r/'transaction.py'),'--cp26-compile-once'],check=True)
