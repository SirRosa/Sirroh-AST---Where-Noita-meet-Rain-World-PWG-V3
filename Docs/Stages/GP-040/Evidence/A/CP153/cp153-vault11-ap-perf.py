"""Read-only GP-040 AP trace audit. Reports evidence; never converts FAIL to PASS."""
import collections,json,re,statistics,sys
from pathlib import Path
p=Path(sys.argv[1])
raw=(p/'client-UE.log').read_text(encoding='utf-8-sig',errors='replace').splitlines()
def fields(line,marker):
    return dict(re.findall(r'(\w+)=([^\s]+)',line.split(marker,1)[1]))
audit=[fields(l,'GP040_VAULT11_AP_AUDIT ') for l in raw if 'GP040_VAULT11_AP_AUDIT ' in l]
steps=[fields(l,'GP040_AST_AP_STEP ') for l in raw if 'GP040_AST_AP_STEP ' in l]
trace=[fields(l,'GP040_VAULT11_TIMELINE ') for l in raw if 'GP040_VAULT11_TIMELINE ' in l]
j=json.loads((p/'runtime-result.json').read_text())
terminal=fields(j['verdict']['terminal'],'GP040_VAULT11_MOTOR ') if 'terminal' in j['verdict'] else {}
seq=terminal.get('sequence')
if seq:
    audit=[x for x in audit if x.get('sequence')==seq]
    steps=[x for x in steps if x.get('sequence')==seq]
    trace=[x for x in trace if x.get('sequence')==seq]
def stats(key,rows):
    xs=sorted(float(x[key]) for x in rows)
    return dict(n=len(xs),median=statistics.median(xs),p95=xs[min(len(xs)-1,(95*len(xs)+99)//100-1)],maximum=xs[-1]) if xs else {}
ok=[x for x in audit if x['ok']=='1']
fail=[x for x in audit if x['ok']=='0']
count=collections.Counter((x['stage'],x['resim']) for x in audit)
out=dict(run=j['run'],runtime_status=j['status'],authority_terminal=terminal,
    audit_available=bool(audit),counts=[dict(stage=s,resim=r,n=n) for (s,r),n in sorted(count.items())],
    prepare_ms=stats('prepare_ms',ok),advance_ms=stats('advance_ms',ok),total_ms=stats('total_ms',ok),
    failures=fail[-25:],last_active_audit=audit[-15:],native_ap_terminal=[x for x in steps if x.get('active')=='0'],
    client_capture_ticks=[int(x['tick']) for x in trace if x.get('result')=='1'],
    client_archive_ms=stats('archive_ms',[x for x in trace if x.get('result')=='1']))
print(json.dumps(out,indent=2))
