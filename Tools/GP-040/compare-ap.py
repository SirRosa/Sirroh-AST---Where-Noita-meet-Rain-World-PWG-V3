from pathlib import Path
import re,json,math,statistics,collections,hashlib
root=Path(r'D:/0 Sirro/Reports/GP-040-A')
for name in ['CP447-NP10-AP-MANTLE-256-R01','CP450-NP10-AP-MANTLE-256-R01']:
 p=root/name;f=p/'runtime-result.json'
 if not f.exists():print(name,'IN_PROGRESS');continue
 r=json.loads(f.read_text());v=r['verdict']
 host=(p/'host-UE.log').read_text(errors='replace');client=(p/'client-UE.log').read_text(errors='replace')
 offer=re.search(r'GP040_NATIVE_MANTLE_OFFER player=257 sequence=(\d+) body=5 start=(\d+)',host)
 print(name,r['status'],r['reason'],'resultSHA256',hashlib.sha256(f.read_bytes()).hexdigest(),r['slotReleased'],r['protectedSavesUnchanged'],r['inputsUnchanged'])
 print('host start',offer.groups() if offer else None,'AP',v.get('correction',{}).get('apLive'),v.get('correction',{}).get('apReplay'))
 if not offer:continue
 start=int(offer[2]);stop=start+300
 terminal=re.search(r'GP040_CATCH_ABORT player=257 sequence='+offer[1]+r' tick=(\d+) reason=([^\r\n]+)',host)
 if terminal:stop=int(terminal[1])
 print('terminal',terminal.groups() if terminal else None)
 for mode in ('0','1'):
  times=[];prep=[]
  for l in client.splitlines():
   if 'GP020D32_COMMIT player_id=257 role=2 ' in l and 'resim='+mode+' ' in l:
    m=re.search(r'seed_frame=(\d+) .*resolve_us=([\d.]+)',l)
    if m and start<=int(m[1])<=stop:times.append(float(m[2])/1000)
   if 'GP040_NATIVE_AP_PREPARE player=257 ' in l and 'replay='+mode in l:
    m=re.search(r'tick=(\d+) .*total_ms=([\d.]+)',l)
    if m and start<=int(m[1])<=stop:prep.append(float(m[2]))
  def stats(a):return dict(n=len(a),median=statistics.median(a),p95=sorted(a)[math.ceil(len(a)*.95)-1],max=max(a)) if a else {}
  print('replay',mode,'resolve',stats(times),'prep',stats(prep))
 for role,s in [('host',host),('client',client)]:
  print(role,'starvation',s.count('Gap in input stream detected'), 'ensure',s.count('Ensure condition failed:'), 'AP steps',s.count('GP040_AST_AP_STEP '),'explicitRelease',re.findall(r'GP040_AST_AP_RELEASE_INTENT player=257[^\r\n]*',s)[-5:])
  print('last motor',re.findall(r'GP040_NATIVE_CATCH_MOTOR role=authority player=257[^\r\n]*',s)[-3:])
  print('release/visual',re.findall(r'GP040_CATCH_(?:ABORT|TERMINAL|VISUAL_CLEAR)[^\r\n]*',s)[-8:])
 if (p/'gameplay-observation.jsonl').exists():
  a=[json.loads(l) for l in (p/'gameplay-observation.jsonl').read_text().splitlines() if l.strip()]
  if a:
   q=a[-1];print('samples',len(a),'last AP',q['client']['pos'] if q['client'] else None,'last root',[(x['x'],x['z']) for x in q['host']['roots'] if x['player_id']==257] if q['host'] else None)
   print('crate final',[(role,q['objects'][role]['objects']['5']['x'],q['objects'][role]['objects']['5']['z']) for role in ('host','client')] if q['objects'] else None)
