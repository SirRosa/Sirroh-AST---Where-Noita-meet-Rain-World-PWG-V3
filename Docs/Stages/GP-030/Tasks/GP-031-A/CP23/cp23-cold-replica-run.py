from pathlib import Path
import subprocess as S,json,hashlib,shutil,uuid,sys
p=Path(__file__).parent;r=Path('D:/PWGT/A17R01')
def inv(d):return {f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in d.iterdir()}
result=[]
for side in (128,256):
 q=r/f'F5MP{side}';v=json.loads((q/'runtime-result.json').read_text())['verdict']
 orig=r/f'VJournal{side}'/'F5-Isolated/TerrainJournal'
 out=p/f'cp23-cold-replica-{side}-{uuid.uuid4().hex}';out.mkdir();copy=out/'journal';shutil.copytree(orig,copy)
 before=inv(orig);assert before==inv(copy)
 a=S.run([str(p/'F5ColdReplicaCP23.exe'),str(copy),str(side),str(v['f5Common']['first'][1]),str(v['f5Common']['count']),str(q/'independent-witness.txt')],stdout=S.PIPE,stderr=S.STDOUT,timeout=80)
 (out/'run.log').write_bytes(a.stdout);print(side,a.returncode,a.stdout.decode(errors='replace'),flush=True)
 assert inv(orig)==inv(copy)==before
 assert a.returncode==0
 result.append({'side':side,'exit':a.returncode,'sha256':hashlib.sha256(a.stdout).hexdigest(),'log':str(out/'run.log'),'journalUnchanged':True})
(p/'CP23-ColdReplica.json').write_text(json.dumps(result,indent=2))
