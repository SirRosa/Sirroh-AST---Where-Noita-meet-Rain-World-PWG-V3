from pathlib import Path
import shutil,json,hashlib,ast,sys,subprocess
r=Path(__file__).parent;old=Path('D:/PWGT/A2CP26');p=Path('D:/PWG')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def blob(f):
 b=f.read_bytes();return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
assert not (r/'Stage').exists() and not (r/'transaction.json').exists()
assert 'CP27_WAL_UNCHANGED 256' in (r/'test.stdout.log').read_text()
m=json.loads((old/'manifest.json').read_text());m['source']='d023b721a1e3f6016f35fba3fad8a1d6d59ad4d9'
assert json.loads((old/'transaction.json').read_text())['state']=='RESTORED_SLOT_RELEASED'
assert all(sha(p/x['path'])==x['sha256'] for x in m['base'])
assert all(sha(old/'Stage'/x['path'])==x['after'] and blob(old/'Stage'/x['path'])==x['blob'] for x in m['files'])
shutil.copytree(old/'Stage',r/'Stage')
files={x['path']:x for x in m['files']}
base={x['path']:x for x in m['base']}
expected={
 'Private/Physics2D/GP020D32/Runtime32.inl':'fe1bd26e4699e3528c2e14e3c4bce818103d3831',
 'Private/Physics2D/PWGv3DynamicPlayground.cpp':'e72cdca1e05650e5639f9b1eaa644a8be5a4e4c0',
 'Private/Physics2D/GP020Terrain/F5RecoveredStart32.h':'7739cc10173435eb2f9afeb3019bda18ae162202'}
for n,b in expected.items():
 path='Plugins/AST_PWGv3/Source/AST_PWGv3/'+n
 src=r/'Delta'/path;assert blob(src)==b
 dst=r/'Stage'/path;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dst)
 if path not in files:
  before=base[path]['sha256'] if path in base else None
  assert sha(p/path)==before if before else not (p/path).exists()
  x=dict(path=path,before=before,after=sha(dst),blob=b);m['files'].append(x);files[path]=x
 else:files[path].update(after=sha(dst),blob=b)
 if path in base:base[path]['post_blob']=b
n=len(m['files']);existing=len([x for x in m['files'] if x['before']]);assert n in (57,58) and existing in (31,32)
(r/'manifest.json').write_text(json.dumps(m,indent=2))
s=(old/'transaction.py').read_text().replace('A2CP26','A2CP27').replace('8905c8fbbbeb6c2f2f7e92d0911c09ea323f0320',m['source']).replace(sha(old/'manifest.json'),sha(r/'manifest.json')).replace('--cp26-compile-once','--cp27-compile-once').replace('len(files)==56','len(files)=='+str(n)).replace('stage=56','stage='+str(n)).replace('==31','=='+str(existing)).replace('newAbsent=25','newAbsent='+str(n-existing))
ast.parse(s);(r/'transaction.py').write_text(s)
print('CP27_BUILD_READY',sha(r/'manifest.json'),sha(r/'transaction.py'),n,existing,flush=True)
subprocess.run([sys.executable,'-B','-u',str(r/'transaction.py'),'--cp27-compile-once'],check=True)
