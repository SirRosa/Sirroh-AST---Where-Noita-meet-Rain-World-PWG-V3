from pathlib import Path
import subprocess as S,sys,re,hashlib,json,uuid,shutil
root=Path(__file__).parent
out=root/('verify-cp18-'+uuid.uuid4().hex);out.mkdir()
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def inv(p):return {x.name:sha(x) for x in p.iterdir() if x.is_file()}
for name in ('F5VerifyCP18','F5ShowcaseProducerCP18'):
 q=S.run(['cmd','/d','/c',str(root/(name+'.cmd'))],cwd=root,stdout=S.PIPE,stderr=S.STDOUT)
 (out/(name+'-build.log')).write_bytes(q.stdout);print(name,'COMPILER_EXIT',q.returncode,q.stdout.decode(errors='replace'),flush=True);assert q.returncode==0
rows=[]
def check(label,folder,w,side,seed,first,mode,count,expected=0):
 before=inv(folder)
 q=S.run([str(root/'F5VerifyCP18.exe'),str(folder),str(side),str(seed),'1','17',str(first),str(w),mode,str(count)],cwd=root,stdout=S.PIPE,stderr=S.STDOUT,timeout=15)
 log=out/(label+'.log');log.write_bytes(q.stdout)
 assert inv(folder)==before
 print(label,q.returncode,q.stdout.decode(errors='replace'),flush=True)
 assert q.returncode==expected
 rows.append(dict(case=label,exit=q.returncode,log=str(log),sha256=sha(log),journal_unchanged=True))
 return before
# Actual earlier native TX1, not a portable reconstruction of its bytes.
actual=Path('D:/PWGT/T05A14R01/Journal128/F5-Isolated/TerrainJournal')
host=Path('D:/PWGT/T05A14R01/MP128/host-UE.log')
assert sha(host)=='6f41874130d439c4dcf12a10f4ff9d0dc14ea93b1990dc43089af262df020a20'
s=host.read_text(encoding='utf-8-sig')
matches=re.findall(r'GP031_F5_ACK tx=(\d+) record=([0-9a-f]{64}) root=([0-9a-f]{64}) ledger7=(\d+) ledger42=(\d+)',s)
assert len(matches)==1 and matches[0][0]=='1'
w=out/'native-tx1.witness.txt';w.write_text('WITNESS '+' '.join(matches[0])+'\n')
actualHashes=check('actual_CP14_TX1',actual,w,128,847,5517,'catch',1)
assert actualHashes['1.record']==matches[0][1]
for side in (128,256):
 p=out/str(side);p.mkdir();journal=p/'journal';journal.mkdir()
 q=S.run([str(root/'F5ShowcaseProducerCP18.exe'),'fresh',str(journal),str(side)],cwd=root,stdout=S.PIPE,stderr=S.STDOUT,timeout=60)
 (p/'producer.log').write_bytes(q.stdout);print(q.stdout.decode(errors='replace'),flush=True);assert q.returncode==0
 w=p/'witness.txt';lines=[x for x in q.stdout.splitlines() if x.startswith(b'WITNESS ')]
 assert len(lines)==2;w.write_bytes(b'\n'.join(lines)+b'\n')
 check(f'V{side}_valid',journal,w,side,847,17093,'showcase',2)
 check(f'V{side}_wrong_scene',journal,w,side,847,17093,'catch',2,2)
 check(f'V{side}_wrong_seed',journal,w,side,848,17093,'showcase',2,2)
 check(f'V{side}_wrong_origin',journal,w,side,847,17094,'showcase',2,2)
 check(f'V{side}_truncated_scope',journal,w,side,847,17093,'showcase',1,2)
 bad=p/'bad.witness.txt';tokens=lines[1].split();tokens[3]=b'0'*64;bad.write_bytes(lines[0]+b'\n'+b' '.join(tokens)+b'\n')
 check(f'V{side}_wrong_ack',journal,bad,side,847,17093,'showcase',2,2)
 corrupt=p/'corrupt';shutil.copytree(journal,corrupt);q=corrupt/'2.record';b=bytearray(q.read_bytes());b[-1]^=1;q.write_bytes(b)
 check(f'V{side}_corrupt',corrupt,w,side,847,17093,'showcase',2,2)
 missing=p/'missing';shutil.copytree(journal,missing);(missing/'2.manifest').unlink()
 check(f'V{side}_missing',missing,w,side,847,17093,'showcase',2,2)
 print('V_JOURNAL',side,inv(journal),flush=True)
result={'status':'PASS','rows':rows,'actual_cp14_tx1_hashes':actualHashes,'verifier_sha256':sha(root/'F5VerifyCP18.exe'),'producer_sha256':sha(root/'F5ShowcaseProducerCP18.exe')}
(out/'result.json').write_text(json.dumps(result,indent=2))
(root/'cp18-result-path.txt').write_text(str(out/'result.json'))
print('CP18_PASS',len(rows),out,flush=True)
