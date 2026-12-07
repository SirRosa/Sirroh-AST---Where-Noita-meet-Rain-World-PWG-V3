from pathlib import Path
import shutil,json,hashlib,subprocess,sys
p=Path('D:/PWG');old=Path('D:/PWGT/A23R01');r=Path(__file__).parent
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
m=json.loads((old/'manifest.json').read_text());base=Path('Plugins/AST_PWGv3/Source/AST_PWGv3')
assert not (r/'src').exists()
assert all(sha(p/x['path'])==x['sha256'] for x in m['base'])
shutil.copytree(p/base,r/'src')
for x in m['files']:
 f=Path(x['path'])
 if f.is_relative_to(base):
  a=old/'Stage'/f;assert sha(a)==x['after'];b=r/'src'/f.relative_to(base);b.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(a,b)
for a in (r/'Delta'/base).rglob('*'):
 if a.is_file():
  b=r/'src'/a.relative_to(r/'Delta'/base);b.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(a,b)
assert all(sha(r/'src'/a.relative_to(r/'Delta'/base))==sha(a) for a in (r/'Delta'/base).rglob('*') if a.is_file())
cmd=r/'tests/F5ColdReplicaCP26.cmd'
q=subprocess.run(['cmd','/d','/c',str(cmd)],cwd=cmd.parent);assert q.returncode==0
for side in (128,256):
 src=Path('D:/PWGT/A17R01')/('VJournal'+str(side))/'F5-Isolated/TerrainJournal'
 dest=r/('journal'+str(side));shutil.copytree(src,dest)
 before={f.name:sha(f) for f in src.iterdir()};assert before=={f.name:sha(f) for f in dest.iterdir()}
 oldres=json.loads((Path('D:/PWGT/A17R01')/('F5MP'+str(side))/'runtime-result.json').read_text())['verdict']
 head=oldres['f5TX2'];first=oldres['f5Common']['first'][1];budget=oldres['f5Common']['last'][0]
 # CP23 witness parser requires TX1 and TX2. Use original native receipt markers.
 logs=(Path('D:/PWGT/A17R01')/('F5MP'+str(side))/'host-UE.log').read_text(encoding='utf-8-sig',errors='replace')
 import re
 rows=[]
 for tx in (1,2):
  hits=re.findall(r'GP031_F5_ACK tx='+str(tx)+r' record=([0-9a-f]{64}) root=([0-9a-f]{64}) ledger7=(\d+) ledger42=(\d+)',logs)
  assert len(hits)==1,(side,tx,hits)
  rows.append('WITNESS '+str(tx)+' '+' '.join(hits[0]))
 witness=r/('witness'+str(side)+'.txt');witness.write_text('\n'.join(rows)+'\n')
 result=subprocess.run([str(r/'tests/F5ColdReplicaCP26.exe'),str(dest),str(side),str(first),str(budget),str(witness)],cwd=r/'tests')
 assert result.returncode==0
 assert before=={f.name:sha(f) for f in src.iterdir()}=={f.name:sha(f) for f in dest.iterdir()}
 print('CP26_WAL_UNCHANGED',side,flush=True)
