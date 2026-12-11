from pathlib import Path
import re, json, statistics, math, sys, hashlib
base=Path(r'D:/0 Sirro/Reports/GP-040-A')
def fields(l):return dict(re.findall(r'(\w+)=([^\s]+)',l))
def quant(a):
 a=sorted(a);return dict(n=len(a),p50=statistics.median(a),p95=a[math.ceil(.95*len(a))-1],max=a[-1]) if a else None
for name in sys.argv[1:]:
 p=base/name;print(name)
 result=p/'runtime-result.json'
 if not result.exists():print('NOT FINISHED');continue
 r=json.loads(result.read_text());print('result',r['status'],r['roles'],r['slotReleased'],r['protectedSavesUnchanged'],r['inputsUnchanged'],hashlib.sha256(result.read_bytes()).hexdigest())
 for role in ('host','client'):
  s=(p/(role+'-UE.log')).read_text(errors='replace');a=s.splitlines()
  print(role)
  cap=[fields(l) for l in a if 'GP040_CAPABILITY pawn=' in l and 'Command Line:' not in l]
  cat=[fields(l) for l in a if 'GP040_CAPABILITY_ROW player=' in l and 'Command Line:' not in l]
  census=[fields(l) for l in a if 'GP040_WORLD_CENSUS player=' in l and 'Command Line:' not in l]
  graph=[fields(l) for l in a if 'GP040_NATIVE_GRAPH_COST player=' in l and 'Command Line:' not in l]
  print('cap',cap,'census',census)
  print('catalogue rows',len(cat),'assets',sorted(set(int(x['asset']) for x in cat)),'profile revisions',len(set(x['profile'] for x in cat)))
  print('catalogue identities',sorted(set((x['id'],x['profile'],x['revision'],x['asset_rev'],x['radius_cm'],x['half_cm']) for x in cat)))
  print('graph',graph,'query_ms',quant([float(x['query_ms']) for x in graph]))
  print('AP prep',quant([float(x) for x in re.findall(r'GP040_NATIVE_AP_PREPARE[^\r\n]*total_ms=([\d.]+)',s)]))
  print('unavailable',sum('GP040_CAPABILITY_UNAVAILABLE' in l for l in a))
 f=p/'process-metrics.jsonl'
 if f.exists():
  a=[json.loads(l) for l in f.read_text().splitlines() if l.strip()]
  print('metrics samples',len(a),hashlib.sha256(f.read_bytes()).hexdigest())
  for role in ('host','client'):
   rows=[v['processes'][role] for v in a if role in v['processes'] and v['phase'] in ('NP10_FIELD_ALIGNED','NP10_NATIVE_BODIES_OBSERVED','INPUT_READY','KEY','GAMEPLAY_MARKER','NP10_EVIDENCE_CLASS')]
   print(role,'post-alignment private MiB',quant([x['private_bytes']/1024**2 for x in rows]),'working MiB',quant([x['working_set_bytes']/1024**2 for x in rows]))
