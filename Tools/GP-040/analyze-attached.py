from pathlib import Path
import re,statistics as st,sys,json,hashlib
base=Path(r'D:/0 Sirro/Reports/GP-040-A')
for name in sys.argv[1:]:
 p=base/name; print(name)
 for role in ('host','client'):
  s=(p/(role+'-UE.log')).read_text(errors='replace')
  rows=[]
  for l in s.splitlines():
   if 'GP020D32_COMMIT player_id=257 ' not in l:continue
   def field(key):
    m=re.search(r'\b'+key+r'=(-?[0-9.]+)',l);return float(m[1]) if m else None
   row={k:field(k) for k in ('seed_frame','resim','x','z','vx','vz','resolve_us')}
   if None not in row.values():rows.append(row)
  start=re.search(r'GP040_NATIVE_(?:MANTLE|CATCH)_OFFER player=257 sequence=1 body=\d+ start=(\d+)',(p/'host-UE.log').read_text(errors='replace'))
  end=re.search(r'GP040_CATCH_ABORT player=257 sequence=1 tick=(\d+)',(p/'host-UE.log').read_text(errors='replace'))
  a,b=int(start[1]),int(end[1])
  active=[r for r in rows if a<=r['seed_frame']<b]
  print(role,'start/end',a,b,'rows',len(active))
  for mode in (0,1):
   q=[r for r in active if r['resim']==mode]
   if not q:continue
   times=sorted(r['resolve_us'] for r in q)
   print('replay',mode,'n',len(q),'z_min_max',min(r['z'] for r in q),max(r['z'] for r in q),'first_last',q[0],q[-1],'p95_us',times[int(.95*(len(times)-1))])
  print('clear', [l.split('GP040_CATCH_VISUAL_CLEAR')[-1] for l in s.splitlines() if 'GP040_CATCH_VISUAL_CLEAR sequence=1 ' in l][-3:])
