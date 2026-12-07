from pathlib import Path
import subprocess as S,sys,json,shutil,hashlib,uuid
p=Path(__file__).parent;r=Path('D:/PWGT/A17R01')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
side=int(sys.argv[1]);mode=sys.argv[2];budget=int(sys.argv[3]);want=int(sys.argv[4])
orig=r/('VJournal'+str(side))/'F5-Isolated/TerrainJournal'
q=r/('F5MP'+str(side));v=json.loads((q/'runtime-result.json').read_text())['verdict']
w=q/'independent-witness.txt';assert w.exists()
first=v['f5Common']['first'][1]
out=p/('actual-replay-cp21-'+str(side)+'-'+mode+'-'+uuid.uuid4().hex);out.mkdir()
copy=out/'journal';shutil.copytree(orig,copy)
inv=lambda d:{f.name:sha(f) for f in d.iterdir()}
before=inv(orig);assert before==inv(copy)
exe=p/('F5ActualReplayCP21'+('Before' if mode=='before' else '')+'.exe')
print('REPLAY',side,mode,budget,'exe',sha(exe),'original',before,flush=True)
q=S.run([str(exe),str(copy),str(side),str(first),str(budget),str(w)],stdout=S.PIPE,stderr=S.STDOUT,timeout=80)
(out/'replay.log').write_bytes(q.stdout)
print(q.stdout.decode(errors='replace'),flush=True)
assert inv(orig)==before and inv(copy)==before
assert q.returncode==want,(q.returncode,want)
result={'side':side,'mode':mode,'budget':budget,'exit':q.returncode,'first':first,'journalUnchanged':True,'original':before,'exe':sha(exe),'logSHA256':sha(out/'replay.log')}
(out/'result.json').write_text(json.dumps(result,indent=2))
(p/('cp21-'+str(side)+'-'+mode+'-result.txt')).write_text(str(out/'result.json'))
print('EXACT_REPLAY_VERIFIED',out,flush=True)
