from pathlib import Path
import json,statistics,math,hashlib,sys,re
base=Path(r'D:/0 Sirro/Reports/GP-040-A')
for name in sys.argv[1:]:
 p=base/name;f=p/'process-metrics.jsonl'
 if not f.exists():continue
 a=[json.loads(l) for l in f.read_text().splitlines() if l.strip()]
 print(name,'samples',len(a),'sha256',hashlib.sha256(f.read_bytes()).hexdigest())
 for role in ('host','client'):
  vals=[v['processes'][role] for v in a if role in v['processes']]
  if not vals:continue
  post=[v['processes'][role] for v in a if role in v['processes'] and v['phase'] in ('NP10_FIELD_ALIGNED','NP10_NATIVE_BODIES_OBSERVED','INPUT_READY','SETUP_STEP','SETTLED_LAUNCH','KEY','GAMEPLAY_MARKER','NP10_EVIDENCE_CLASS','DESCENT_TRIGGER')]
  def q(v,k):
   x=sorted(s[k]/1024**2 for s in v)
   return dict(median_mib=round(statistics.median(x),2),p95_mib=round(x[math.ceil(.95*len(x))-1],2),max_mib=round(x[-1],2))
  print(role,'total',len(vals),'after_alignment',len(post),'private',q(vals,'private_bytes'),'working',q(vals,'working_set_bytes'),'after_alignment_private',q(post,'private_bytes') if post else None)
  print('CPU seconds during sampling',round(vals[-1]['cpu_seconds']-vals[0]['cpu_seconds'],3))
 f=p/'runtime-result.json'
 if f.exists():
  r=json.loads(f.read_text());print('result',r['status'],r['slotReleased'],r['protectedSavesUnchanged'],r['inputsUnchanged'])
  if (p/'client-UE.log').exists():
   s=(p/'client-UE.log').read_text(errors='replace')
   x=[float(v) for v in re.findall(r'GP040_NATIVE_AP_PREPARE[^\r\n]*total_ms=([\d.]+)',s)]
   if x:print('AP preparation',len(x),'p50',statistics.median(x),'p95',sorted(x)[math.ceil(.95*len(x))-1])
