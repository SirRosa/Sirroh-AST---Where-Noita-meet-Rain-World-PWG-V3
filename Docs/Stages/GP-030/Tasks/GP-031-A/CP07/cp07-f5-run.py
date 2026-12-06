from pathlib import Path
import os,subprocess,hashlib,json,uuid,time
root=Path(__file__).parent/'portable/tests';exe=root/'F5RuntimeCP07.exe'
out=root/('F5CP07-'+uuid.uuid4().hex[:8]);out.mkdir()
results=[]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def capture(p,b):
 with p.open('xb') as f:f.write(b);f.flush();os.fsync(f.fileno())
def witness(stdout):
 lines=[x for x in stdout.splitlines() if x.startswith(b'WITNESS ')]
 assert lines
 return lines
for side in (0,128,256):
 folder=out/str(side);folder.mkdir()
 def run(tag,mode,dir,*args,expected=0):
  env=dict(os.environ,TEMP=str(root/'temp'),TMP=str(root/'temp'))
  start=time.perf_counter()
  proc=subprocess.run([str(exe),mode,str(dir),str(side),*map(str,args)],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=60)
  log=folder/(tag+'.log');capture(log,proc.stdout)
  results.append(dict(side=side,tag=tag,exit=proc.returncode,elapsed_s=time.perf_counter()-start,sha256=sha(log),log=str(log)))
  print(side,tag,proc.returncode,proc.stdout.decode(errors='replace'),flush=True)
  assert proc.returncode==expected
  return proc.stdout
 base=folder/'base';base.mkdir()
 expected_witness=witness(run('init','init',base))[0]
 rejectdir=folder/'reject';rejectdir.mkdir()
 rejected=run('reject','reject',rejectdir)
 assert b'PASS rejected native preparation, no WAL advancement' in rejected
 assert witness(rejected)==[expected_witness]
 assert len([n for n in rejectdir.iterdir() if n.name!='.writer.lock'])==3
 heads=[]
 for mode,code in [('crash',77),('crash-after',78)]:
  target=folder/mode;target.mkdir()
  stdout=run(mode,mode,target,expected=code)
  w=folder/(mode+'-ack1.txt');actual=witness(stdout)
  assert len(actual)==1 and actual[0]==expected_witness
  capture(w,actual[0]+b'\n')
  before={x.name:sha(x) for x in target.iterdir() if x.name!='.writer.lock'}
  recovered=run(mode+'-recovery','recover',target,w)
  after={x.name:sha(x) for x in target.iterdir() if x.name!='.writer.lock'}
  assert all(after.get(n)==h for n,h in before.items()) and len(after)==9
  ws=witness(recovered)
  assert len(ws)==3 and ws[0]==expected_witness
  assert [int(x.split()[1]) for x in ws]==[1,2,3]
  heads.append(ws)
 assert heads[0]==heads[1],side
 print('EXACT_REPLAY_PASS',side,flush=True)
report={'status':'PASS','exe_sha256':sha(exe),'results':results,'scope':'standalone native Box2D and actual canonical field CAS; mock renderer; no UE/MP'}
capture(out/'result.json',json.dumps(report,indent=2).encode())
(root/'f5-cp07-result-path.txt').write_text(str(out/'result.json'))
print('PASS 18 subprocess cases all profiles',out,flush=True)
