from pathlib import Path
import re,json,hashlib,sys,statistics,math
base=Path(r'D:/0 Sirro/Reports/GP-040-A')
name=sys.argv[1]
p=base/name;f=p/'runtime-result.json'
if not f.exists():print(name,'IN_PROGRESS');raise SystemExit(0)
r=json.loads(f.read_text());v=r['verdict']
print({k:v for k,v in r.items() if k!='verdict'})
print('resultSHA256',hashlib.sha256(f.read_bytes()).hexdigest())
print('field',v.get('field'),'AP',v.get('correction',{}).get('apLive'),v.get('correction',{}).get('apReplay'))
print('trigger',v.get('trigger',{}).get('pos'),v.get('trigger',{}).get('vel'),'explicit',v.get('explicitReleaseSent'))
for role in ('host','client'):
 lines=(p/(role+'-UE.log')).read_text(errors='replace').splitlines()
 print(role)
 for l in lines:
  if any(k in l for k in ('GP040_NATIVE_FRONT_REFUSE','GP040_NATIVE_CATCH_OFFER','GP040_NATIVE_MANTLE_OFFER','GP040_NATIVE_AP_PREPARE','GP040_CATCH_ABORT','GP040_CATCH_TERMINAL','GP040_AST_AP_RELEASE_INTENT','GP040_CATCH_CAPTURE role','GP040_CATCH_VISUAL ')) and 'Command Line:' not in l:
   print(l[:1000])
 print('starvation',sum('Gap in input stream detected' in l for l in lines),'Ensure',sum('Ensure condition failed:' in l for l in lines))
 if role=='host':
  for l in lines:
   if 'GP040_NATIVE_CATCH_MOTOR role=authority' in l:print(l)
f=p/'gameplay-observation.jsonl'
if f.exists():
 a=[json.loads(l) for l in f.read_text().splitlines() if l.strip()]
 for role in ('host','client'):
  samples=[x[role] for x in a if x[role]]
  print(role,'samples',len(samples),'pose z range', (min(x['pos']['z'] for x in samples),max(x['pos']['z'] for x in samples)) if samples else None)
  for body in ('3','4','5'):
   rows=[x['objects'][role]['objects'][body] for x in a if x.get('objects') and x['objects'].get(role)]
   if rows:print('body',body,[(k,min(x[k] for x in rows),max(x[k] for x in rows),rows[-1][k]) for k in ('x','z','angle_rad','omega')])
