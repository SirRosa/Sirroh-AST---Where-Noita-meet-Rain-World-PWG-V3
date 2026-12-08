"""Read-only CP157 analysis of scoped AP detail and render cadence."""
import json,re,statistics,collections,sys
from pathlib import Path
p=Path(sys.argv[1])
lines=(p/'client-UE.log').read_text(encoding='utf-8-sig',errors='replace').splitlines()
def row(l,m):
    return dict(re.findall(r'(\w+)=([^\s]+)',l.split(m,1)[1]))
def stats(rows,k):
    x=sorted(float(r[k]) for r in rows if k in r)
    return dict(n=len(x),median=statistics.median(x),p95=x[(95*len(x)+99)//100-1],max=x[-1]) if x else {}
detail=[row(l,'GP040_VAULT11_AP_DETAIL ') for l in lines if 'GP040_VAULT11_AP_DETAIL ' in l]
audit=[row(l,'GP040_VAULT11_AP_AUDIT ') for l in lines if 'GP040_VAULT11_AP_AUDIT ' in l]
captures=[row(l,'GP040_VAULT11_TIMELINE ') for l in lines if 'GP040_VAULT11_TIMELINE ' in l]
vis=[row(l,'GP040_CATCH_VISUAL ') for l in lines if 'GP040_CATCH_VISUAL ' in l]
keys=('field_ms','ground_ms','step_ms','anchor_ms','binding_ms','binding_count','runs','batch_ms','batch_keys')
groups={}
for name,rows in (('start',[x for x in detail if x['start']=='1']),('forward_continuation',[x for x in detail if x['start']=='0' and x['resim']=='0' and x['ok']=='1']),('replay_continuation',[x for x in detail if x['start']=='0' and x['resim']=='1' and x['ok']=='1'])):
    groups[name]={k:stats(rows,k) for k in keys}
    shares=[100*float(r['binding_ms'])/sum(float(r[k]) for k in ('field_ms','ground_ms','step_ms','anchor_ms')) for r in rows if sum(float(r[k]) for k in ('field_ms','ground_ms','step_ms','anchor_ms'))>0]
    groups[name]['binding_share_percent']=statistics.median(shares) if shares else None
    combined=[float(r['binding_ms'])+float(r.get('batch_ms',0)) for r in rows]
    groups[name]['batch_plus_binding_median_ms']=statistics.median(combined) if combined else None
fail=[]
last_auth=None
for l in lines:
    if 'GP040_AST_AP_STEP ' in l:
        x=row(l,'GP040_AST_AP_STEP ')
        if x.get('authority_seed')=='1':last_auth=int(x['frame'])-1
    if 'GP040_VAULT11_AP_AUDIT ' in l:
        x=row(l,'GP040_VAULT11_AP_AUDIT ')
        if x.get('ok')=='0':
            x['last_logged_ap_authority_prior']=last_auth
            x['distance_from_last_logged_ap_authority']=int(x['prior'])-last_auth if last_auth is not None else None
            x['distance_from_confirmed']=int(x['prior'])-int(x['confirmed']) if 'confirmed' in x else None
            fail.append(x)
# Authority receipt watermark is NOT equivalent to last logged AP correction.
result={'detail_available':bool(detail),'detail_samples':len(detail),'by_phase':groups,
    'detail_refusals':[x for x in detail if x['ok']=='0'],'ap_refusals':fail,
    'ap_prepare_ms':stats([x for x in audit if x['ok']=='1'],'prepare_ms'),
    'ap_total_ms':stats([x for x in audit if x['ok']=='1'],'total_ms'),
    'capture_attempts':len(captures),'captured_ticks':[int(x['tick']) for x in captures if x['result']=='1'],
    'archive_ms':stats([x for x in captures if x['result']=='1'],'archive_ms'),
    'visual_samples':len(vis)}
print(json.dumps(result,indent=2))
