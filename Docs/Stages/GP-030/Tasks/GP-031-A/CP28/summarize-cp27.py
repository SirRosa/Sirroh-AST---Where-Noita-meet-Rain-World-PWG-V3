from pathlib import Path
import json,hashlib,re
p=Path('D:/PWGT/A2CP27')
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
for side in (128,256):
 r=p/('RecoveredMP'+str(side))
 raw=r/'runtime-result.json';a=json.loads(raw.read_text());v=a['verdict']['recoveredMP']
 b={k:z for k,z in a.items() if k!='verdict'}
 b['verdict']={k:z for k,z in a['verdict'].items() if k not in ('F9','recoveredMP')}
 b['verdict']['recoveredMP']={k:z for k,z in v.items() if not k.endswith('Movement')}
 b['movement']={k:{'minX':min(x['pos']['x'] for x in z['samples']),'maxX':max(x['pos']['x'] for x in z['samples']),'samples':len(z['samples']),'background':z['background']} for k,z in v.items() if k.endswith('Movement')}
 b['artifactHashes']={f.name:{'bytes':f.stat().st_size,'sha256':sha(f)} for f in r.iterdir() if f.is_file() and f.name!='evidence-summary.json'}
 b['clientDenial']=[l for l in (r/'client-UE.log').read_text(encoding='utf-8-sig',errors='replace').splitlines() if 'GP031_F5_CLIENT_DENIED writer=0 role=client' in l and 'Command Line:' not in l]
 assert len(b['clientDenial'])==1 and a['journalUnchangedAfterExit'] and a['protectedSavesUnchanged'] and a['inputsUnchanged'] and a['slotReleased']
 b['systemFaults']={}
 for role in ('host','client'):
  lines=(r/(role+'-UE.log')).read_text(encoding='utf-8-sig',errors='replace').splitlines()
  f=[l for l in lines if 'SystemFault:' in l]
  b['systemFaults'][role]={'count':len(f),'examples':f[:5]}
  if role=='host':
   common=[tuple(map(int,m.groups())) for l in lines if (m:=re.search(r'GP020D32_COMMON frame=(\d+) native_frame=(\d+) players=2',l))]
   assert common and all(t[0]==common[0][0]+i and t[1]==common[0][1]+i for i,t in enumerate(common))
   b['continuousCommon']={'count':len(common),'first':common[0],'last':common[-1]}
 b['transaction']=json.loads((p/('RecoveredMP'+str(side)+'-transaction/transaction.json')).read_text())
 assert b['transaction']['state']=='RESTORED_SLOT_RELEASED' and b['transaction']['processes']==0
 (r/'evidence-summary.json').write_text(json.dumps(b,indent=2))
 print(side,a['status'],sha(raw),b['continuousCommon'],{k:v['count'] for k,v in b['systemFaults'].items()},b['clientDenial'][0],flush=True)
 if side==256:
  for role in ('host','client'):
   lines=(r/(role+'-UE.log')).read_text(encoding='utf-8-sig',errors='replace').splitlines()
   selected=[l for l in lines if re.search(r'06.15.0[3-8]:',l) and ('GP031_F5_' in l or 'GP031_STYLE_UPLOAD_CPU' in l or 'SystemFault:' in l or 'Ensure condition failed' in l or 'SendNewReport' in l)]
   (r/(role+'-fault-window.txt')).write_text('\n'.join(selected)+'\n')
