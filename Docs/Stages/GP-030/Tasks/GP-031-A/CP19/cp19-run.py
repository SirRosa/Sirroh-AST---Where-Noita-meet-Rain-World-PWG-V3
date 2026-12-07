from pathlib import Path
import subprocess as S,sys,uuid,hashlib,json
p=Path(__file__).parent
out=p/('combined-cp19-'+uuid.uuid4().hex);out.mkdir()
q=S.run(['cmd','/d','/c',str(p/'F5StyledReplicaCP19.cmd')],cwd=p,stdout=S.PIPE,stderr=S.STDOUT)
(out/'build.log').write_bytes(q.stdout);print('BUILD',q.returncode,q.stdout.decode(errors='replace'),flush=True);assert q.returncode==0
q=S.run([str(p/'F5StyledReplicaCP19.exe'),(p/'cp17-ppm-path.txt').read_text(),str(out)],cwd=p,stdout=S.PIPE,stderr=S.STDOUT,timeout=60)
(out/'combined.log').write_bytes(q.stdout);print(q.stdout.decode(errors='replace'),flush=True);assert q.returncode==0
rows=[]
lines=[x for x in q.stdout.splitlines() if x.startswith(b'WITNESS ')]
assert len(lines)==4
for i,side in enumerate((256,128)):
 folder=out/str(side);w=out/(str(side)+'.witness.txt');w.write_bytes(b'\n'.join(lines[2*i:2*i+2])+b'\n')
 inv=lambda:{x.name:hashlib.sha256(x.read_bytes()).hexdigest() for x in folder.iterdir()}
 old=inv()
 q=S.run([str(p/'F5VerifyCP18.exe'),str(folder),str(side),'847','1','17','17093',str(w),'showcase','2'],cwd=p,stdout=S.PIPE,stderr=S.STDOUT)
 (out/(str(side)+'-verify.log')).write_bytes(q.stdout)
 print('VERIFY',side,q.returncode,q.stdout.decode(errors='replace'),flush=True)
 assert q.returncode==0 and old==inv()
 rows.append(dict(side=side,files=old))
(out/'result.json').write_text(json.dumps({'status':'PASS','rows':rows},indent=2))
(p/'cp19-result-path.txt').write_text(str(out/'result.json'))
print('CP19_COMBINED_PASS',out,flush=True)
