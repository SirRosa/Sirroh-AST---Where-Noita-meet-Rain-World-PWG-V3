from pathlib import Path
import ast,hashlib
p=Path(__file__).parent
src=Path('D:/PWGT/A17R01/scaled-mp.py')
s=src.read_text()
def rep(a,b):
 global s
 assert s.count(a)==1,(a,s.count(a));s=s.replace(a,b)
rep("D:/PWGT/A17R01","D:/PWGT/A2CP28")
rep("5b0acf7281266526d8df5b3e3952e6079059d454be98c6f95e38c5276fe24f62","892bfd85b4ef723ee5c8c5fd696446891b82483fdffc5187fb8b01c7e356159f")
rep("369d84359bb105de2ef81f3d27dce56dfd6df2fc","e030fdfb73c25cc90f2f2b8a06ae17f3d0ee1db4")
rep("qualified CP17 binary-only; baseline source unchanged","qualified CP28 installed source and DLL")
rep("assert len(sys.argv)==2 and sys.argv[1] in ('128','256')","assert sys.argv[1:]==['128']")
rep("currentPins.update(source_manifest['assets'])","currentPins.update(source_manifest['assets'])\ncurrentPins.update(qualified['inputs'])\nassert readjson(package/'FinalIntegration/receipt.json')['state']=='COMMON_OPT_IN_INSTALLED'")
rep("run='20261207-A-CP17-SCALED-'+str(side)+'-R01';out=package/('MP'+str(side));out.mkdir(exist_ok=False)","run='20261207-A2-FINAL-MP128-R01';out=package/'FinalMP128';out.mkdir(exist_ok=False)")
rep("owner='GP-031-A',scope='one matched ordinary scaled MP, qualified binary-only'","owner='GP-031-A2',scope='one short installed CP28 ordinary MP acceptance'")
a=s.index(" verdict['showcaseTX1']={")
b=s.index("\nexcept Exception as e:",a)
s=s[:a]+''' faults()
 # Short acceptance only: actual movement away from seam, jump and landing
 # on both roles; confirm server sees the autonomous client's final pose.
 for q,sign in ((h,-1),(c,1)):
  before=wait(lambda:stopped(q),10,q['role']+' initial ground')
  move=key(q,0x41 if sign<0 else 0x44,.7)
  after=wait(lambda:stopped(q),8,q['role']+' movement settle')
  assert move['background'] and (after['pos']['x']-before['pos']['x'])*sign>15
  assert abs(after['pos']['z']-116)<3 and after['active']
  jump=key(q,0x20,.15)
  land=wait(lambda:stopped(q),8,q['role']+' jump landing')
  assert jump['background'] and max(v['pos']['z'] for v in jump['samples'])>after['pos']['z']+15,('jump height',q['role'])
  assert abs(land['pos']['z']-116)<3 and land['active'] and land['grounded']
  verdict.setdefault('gameplay',{})[q['role']]=dict(before=before,move=move,after=after,jump=jump,land=land)
  log('GP020_SMOKE',role=q['role'],moved=after['pos']['x']-before['pos']['x'],jumpHeight=max(v['pos']['z'] for v in jump['samples'])-after['pos']['z'],land=land['pos'])
  faults()
 local=verdict['gameplay']['client']['land']
 auth=wait(lambda:next((z for z in sample(h)['roots'] if z['player_id']==client_id and abs(z['x']-local['pos']['x'])<10 and abs(z['z']-local['pos']['z'])<3),None) if sample(h) else None,10,'authority client pose')
 verdict['clientAuthority']=auth
 faults()
 status='CP28_INSTALLED_MP_ACCEPTANCE_PASS_SCOPED'
'''+s[b:]
rep(" result['visual']='native J2 viewport witnesses and actual per-role showcase PNGs; visual judgment separately'"," result['visual']='actual bilateral TX1 viewport receipts; no aesthetic assessment'")
rep(" if not result['slotReleased']:print('SLOT NOT RELEASED: nie uruchamiaj kolejnego testu.',flush=True)"," if not result['slotReleased']:print('SLOT NOT RELEASED: nie uruchamiaj kolejnego testu.',flush=True)\n if not (status=='CP28_INSTALLED_MP_ACCEPTANCE_PASS_SCOPED' and result['slotReleased'] and result['protectedSavesUnchanged'] and result['inputsUnchanged'] and all(v['exit']==0 and not v['faults'] for v in result['roles'].values())):sys.exit(2)")
ast.parse(s)
f=p/'final-mp.py';assert not f.exists();f.write_text(s)
print('READY',hashlib.sha256(f.read_bytes()).hexdigest(),flush=True)
