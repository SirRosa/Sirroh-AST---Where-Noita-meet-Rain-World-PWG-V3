from pathlib import Path
import os, subprocess, hashlib, json, uuid, time
root=Path(__file__).resolve().parent
exe=root/'AsyncNativeFrameCP13.exe'
out=root/('run-'+uuid.uuid4().hex);out.mkdir()
results=[]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def capture(p,b):
 with p.open('xb') as f:f.write(b);f.flush();os.fsync(f.fileno())
def witness(stdout):
 return [x for x in stdout.splitlines() if x.startswith(b'WITNESS ')]
for side in (128,256):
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
 heads=[]
 for mode,code in [('crash',77),('crash-after',78),('late',0)]:
  target=folder/mode;target.mkdir()
  stdout=run(mode,mode,target,expected=code)
  w=folder/(mode+'-ack1.txt');actual=witness(stdout)
  assert len(actual)==1 and actual[0].split()[1]==b'1'
  capture(w,actual[0]+b'\n')
  before={x.name:sha(x) for x in target.iterdir() if x.name!='.writer.lock'}
  if mode=='late':assert b'LATE_FAIL_CLOSED' in stdout
  recovered=run(mode+'-recovery','recover',target,w)
  after={x.name:sha(x) for x in target.iterdir() if x.name!='.writer.lock'}
  assert all(after.get(n)==h for n,h in before.items()) and len(after)==9
  ws=witness(recovered)
  assert len(ws)==2 and [int(x.split()[1]) for x in ws]==[2,3]
  heads.append(ws)
 assert heads[0]==heads[1],side # late uses another activation time, own receipts differ
 print('EXACT_REPLAY_PASS',side,flush=True)
report={'status':'PASS','exe_sha256':sha(exe),'results':results,'scope':'standalone real Box2D/CP12+exact CP03 donor JointRuntime, async durable exact bound, simulated 180ms I/O delay, paced host fixed-step; mock renderer; no UE/MP'}
capture(out/'result.json',json.dumps(report,indent=2).encode())
(root/'cp13-native-result-path.txt').write_text(str(out/'result.json'))
print('PASS_ASYNC_BATCH',out,flush=True)
