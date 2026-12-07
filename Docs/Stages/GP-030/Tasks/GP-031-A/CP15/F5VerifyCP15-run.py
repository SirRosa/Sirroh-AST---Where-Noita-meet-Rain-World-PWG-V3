from pathlib import Path
import subprocess as S,os,uuid,hashlib,json,shutil
root=Path(__file__).parent
out=root/('verify-cp15-'+uuid.uuid4().hex);out.mkdir()
env=dict(os.environ,TEMP=str(root/'temp'),TMP=str(root/'temp'))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def inv(p):return {x.name:sha(x) for x in p.iterdir() if x.is_file()}
results=[]
for side in (128,256):
 p=out/str(side);p.mkdir();journal=p/'journal';journal.mkdir()
 proc=S.run([str(root/'F5ProducerCP15.exe'),'fresh',str(journal),str(side)],env=env,stdout=S.PIPE,stderr=S.STDOUT,timeout=60)
 (p/'producer.log').write_bytes(proc.stdout);print(proc.stdout.decode(errors='replace'),flush=True);assert proc.returncode==0
 witness=p/'witness.txt';lines=[x for x in proc.stdout.splitlines() if x.startswith(b'WITNESS ')]
 assert len(lines)==2
 witness.write_bytes(b'\n'.join(lines)+b'\n')
 def check(label,folder,w,seed='0',first='17093',expected=0):
  before=inv(folder)
  proc=S.run([str(root/'F5VerifyCP15.exe'),str(folder),str(side),seed,'1','17',first,str(w)],env=env,stdout=S.PIPE,stderr=S.STDOUT,timeout=15)
  log=p/(label+'.log');log.write_bytes(proc.stdout)
  assert inv(folder)==before
  print(side,label,proc.returncode,proc.stdout.decode(errors='replace'),flush=True)
  results.append(dict(side=side,case=label,exit=proc.returncode,log=str(log),sha256=sha(log),journal_unchanged=True))
  assert proc.returncode==expected
 check('valid',journal,witness)
 check('wrong_seed',journal,witness,seed='1',expected=2)
 check('wrong_native',journal,witness,first='17094',expected=2)
 wrong=p/'wrong-witness.txt';bits=lines[0].split();bits[2]=b'0'*64;wrong.write_bytes(b' '.join(bits)+b'\n'+lines[1]+b'\n')
 check('wrong_ack',journal,wrong,expected=2)
 # Only new disposable evidence copies are modified.
 broken=p/'broken';shutil.copytree(journal,broken);q=broken/'2.record';b=bytearray(q.read_bytes());b[-1]^=1;q.write_bytes(b)
 check('corrupt_record',broken,witness,expected=2)
 missing=p/'missing';shutil.copytree(journal,missing);(missing/'2.manifest').unlink()
 check('missing_manifest',missing,witness,expected=2)
 extra=p/'extra';shutil.copytree(journal,extra);(extra/'3.record.pending').write_bytes(b'x')
 check('pending_tail',extra,witness,expected=2)
 print('NATIVE_SHAPED_JOURNAL',side,inv(journal),flush=True)
(out/'result.json').write_text(json.dumps({'status':'PASS','cases':results,'verifier_sha256':sha(root/'F5VerifyCP15.exe'),'producer_sha256':sha(root/'F5ProducerCP15.exe')},indent=2))
(root/'cp15-result-path.txt').write_text(str(out/'result.json'))
print('F5_VERIFY_CP15_PASS',len(results),out,flush=True)
