from pathlib import Path
import subprocess as S,json,hashlib,sys,re
r=Path(__file__).parent;side=int(sys.argv[1]);assert side in (128,256)
p=r/('F5MP'+str(side));j=r/('VJournal'+str(side))/'F5-Isolated/TerrainJournal'
q=json.loads((p/'runtime-result.json').read_text());v=q['verdict']
assert q['status']=='CP17_SCALED_MP_GAMEPLAY_PASS_SCOPED' and q['slotReleased'] and q['inputsUnchanged'] and q['protectedSavesUnchanged']
t=json.loads((r/(p.name+'-transaction')/'transaction.json').read_text())
assert t['state']=='RESTORED_SLOT_RELEASED' and t['processes']==0
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
original={f.name:sha(f) for f in j.iterdir()}
assert original=={k:x['sha256'] for k,x in q['journalAfter'].items()}
host=(p/'host-UE.log').read_text(encoding='utf-8-sig')
assert sha(p/'host-UE.log')==q['roles']['host']['logSHA256']
witnesses=[]
for tx in (1,2):
 matches=re.findall(r'GP031_F5_ACK tx='+str(tx)+r' record=([0-9a-f]{64}) root=([0-9a-f]{64}) ledger7=(\d+) ledger42=(\d+)',host)
 assert len(matches)==1
 m=matches[0];assert m[0]==original[str(tx)+'.record']==v['f5TX'+str(tx)]['record']
 witnesses.append('WITNESS '+str(tx)+' '+' '.join(m))
w=p/'independent-witness.txt';assert not w.exists();w.write_text('\n'.join(witnesses)+'\n')
first=v['f5Common']['first'][1];assert v['f5Common']['first'][0]==1
exe=Path('D:/0 Sirro/Reports/GP-031-A-20261206/portable/tests/F5VerifyCP18.exe')
print('VERIFY_NATIVE',side,'activation',[v['f5TX1']['activation'],v['f5TX2']['activation']],'first',first,'verifier',sha(exe),flush=True)
q=S.run([str(exe),str(j),str(side),'847','1','17',str(first),str(w),'showcase','2'],stdout=S.PIPE,stderr=S.STDOUT,timeout=30)
print(q.stdout.decode(errors='replace'),flush=True)
assert {f.name:sha(f) for f in j.iterdir()}==original and q.returncode==0
print('VERIFIED_EXACT_NATIVE_WAL_UNCHANGED',json.dumps(original),flush=True)
