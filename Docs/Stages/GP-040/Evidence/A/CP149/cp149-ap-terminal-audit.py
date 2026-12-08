"""Read-only CP149 diagnostic: inspect actual native AP terminal and NP receipt window."""
import json,re,sys
from pathlib import Path
p=Path(sys.argv[1])
j=json.loads((p/'runtime-result.json').read_text())
v=j['verdict']
def parse(line):
    return dict(re.findall(r'(\w+)=([^\s]+)',line))
terminal=parse(v['terminal']); seq=terminal['sequence']; tick=int(terminal['tick'])
ap=[]; receipt=[]; mismatch=[]
for line in (p/'client-UE.log').read_text(errors='replace').splitlines():
    f=parse(line)
    if 'GP040_AST_AP_STEP ' in line and f.get('sequence')==seq:
        ap.append(f)
    if 'J3_NP_DESERIALIZED ' in line and f.get('own')=='2':
        receipt.append(int(f['frame']))
    if 'J3_NP_RECONCILE_MISMATCH ' in line and f.get('own')=='2':
        mismatch.append(f)
out=dict(run=j['run'],runtime_status=j['status'],authority_terminal=tick,
    ap_terminal=[x for x in ap if x['active']=='0'],
    ap_last_logged_active=max((int(x['frame']) for x in ap if x['active']=='1'),default=None),
    receipt_window=sorted(set(x for x in receipt if abs(x-tick)<=30)),
    crossing_corrections=[x for x in mismatch if int(x['predicted'])<tick<int(x['received'])])
print(json.dumps(out,indent=2))
# Not an acceptance gate. A crossing correction is evidence of a possible skipped
# terminal, not evidence that local terminal prediction succeeded.
