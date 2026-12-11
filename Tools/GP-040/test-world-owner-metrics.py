"""C19 reducer contract, synthetic log records only, no game launch."""
import importlib.util
import tempfile
from pathlib import Path
p=Path(__file__).parent
spec=importlib.util.spec_from_file_location('metrics',p/'analyze-world-metrics.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)

def owner(**fields):
 d=dict(role="autonomous",player=257,tick=1,tx=1,sequence=8,profile=19,body=4,asset=94,side=128,resim=0,runs=215,ready=1,phase=1,held=1,batch_ms=.2,field_ms=.5,prepare_ms=1.5,field_prepare_ms=2.)
 d.update(fields)
 return "GP040_NATIVE_OWNER_COST "+" ".join(f"{k}={v}" for k,v in d.items())
with tempfile.TemporaryDirectory() as temp:
 d=Path(temp)
 base=[owner(tick=i,prepare_ms=i,field_prepare_ms=i+.5) for i in range(1,21)]
 variants=[owner(sequence=9),owner(tx=2),owner(body=5),owner(held=0),owner(phase=2),owner(runs=71),owner(resim=1),owner(player=256),owner(profile=20),owner(side=256),owner(ready=0)]
 (d/'client-UE.log').write_text('\n'.join(base+variants))
 (d/'host-UE.log').write_text(owner(role="authority",receipt_ms=3.).replace("batch_ms=0.2 ",""))
 a=m.summarize(d)
 groups=[g for g in a['groups'] if g['marker']=='GP040_NATIVE_OWNER_COST']
 assert len(groups)==len(variants)+2
 g=next(g for g in groups if g['records']==20)
 assert g['stats']['prepare_ms']['p95']==19
 assert g['stats']['field_prepare_ms']['p95']==19.5
 assert g['sequence']=='8' and g['body']=='4' and g['held']=='1' and g['contour_runs']=='215'
 assert 'receipt_ms' not in g['stats']
 h=next(g for g in groups if g['role']=='authority')
 assert h['stats']['receipt_ms']['p50']==3 and 'batch_ms' not in h['stats']
 assert all(g['stats']['prepare_ms']['p95'] is None for g in groups if g['records']==1)
 assert not a['paced_transfers']
print('NATIVE_OWNER_COST_REDUCER_CONTRACT PASS')
