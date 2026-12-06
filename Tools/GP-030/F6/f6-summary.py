#!/usr/bin/env python3
"""Read-only, offline extraction of actual bounded GP030 F6 runtime log markers.
Does not certify MP or interpret missing data as zero. Never launches UE."""
from pathlib import Path
import argparse, hashlib, json, re, statistics, math
from collections import defaultdict
MARKERS={
'J3_SERVER_TRANSFER','J3_FIELD_ENCODE','J3_CUTOVER_SENT','J3_FIELD_INSTALL_MS',
'J3_FIELD_ACK_ALL','J3_INITIAL_PACE_SEND','J3_INITIAL_PACE_DEFER',
'J3_FIELD_DECODE','J3_CUTOVER_STAGED','J3_CUTOVER_PRESENTED','J3_CUTOVER_NP_ALIGNED',
'J2_VIEWPORT_OBSERVED','GP031_VIEWPORT_STYLE','GP031_SUPPORT_HOST','GP031_SUPPORT_CLIENT',
'GP031_F6_ACCOUNT','GP031_F6_TIME','GP031_F6_UPLOAD','GP031_F6_UPLOAD_READY','GP031_F6_WIRE'
}
MARKER=re.compile(r'\b('+'|'.join(sorted(MARKERS,key=len,reverse=True))+r')\s+')
KV=re.compile(r'\b([a-zA-Z_][a-zA-Z_0-9]*)=([^\s]+)')
def value(s):
    try:return int(s)
    except ValueError:
        try:
            f=float(s)
            return f if math.isfinite(f) else s
        except ValueError:return s
def dist(v):
    if not v:return None
    v=sorted(v)
    return dict(n=len(v),median=statistics.median(v),p95=v[math.ceil(.95*len(v))-1],max=v[-1])
def read(path,role):
    raw=Path(path).read_bytes()
    if raw.startswith((b'\xff\xfe',b'\xfe\xff')):data=raw.decode('utf-16')
    else:data=raw.decode('utf-8-sig',errors='replace')
    groups=defaultdict(list)
    for line in data.splitlines():
        m=MARKER.search(line)
        if not m:continue
        row={k:value(v) for k,v in KV.findall(line[m.end():])}
        if 'role' in row and row['role']!=role:continue
        groups[m.group(1)].append(row)
    tx=defaultdict(dict);pace=defaultdict(list)
    for marker in ('J3_SERVER_TRANSFER','J3_FIELD_ENCODE','J3_CUTOVER_SENT','J3_FIELD_INSTALL_MS',
                   'J3_FIELD_ACK_ALL','J3_FIELD_DECODE','J3_CUTOVER_STAGED','J3_CUTOVER_PRESENTED'):
        for row in groups[marker]:
            if isinstance(row.get('serial'),int):tx[row['serial']].setdefault(marker,[]).append(row)
    for row in groups['J3_INITIAL_PACE_SEND']:
        if all(isinstance(row.get(k),int) for k in ('serial','part','offset','bytes','total')):
            pace[(row['serial'],row['part'])].append(row)
    fragments=[]
    for (serial,part),rows in sorted(pace.items()):
        offset=0;ok=True;total=rows[0]['total']
        for row in rows:
            ok=ok and row['offset']==offset and row['total']==total and row['bytes']>0
            offset+=row['bytes']
        fragments.append(dict(serial=serial,part=part,fragments=len(rows),logical_bytes=offset,complete=ok and offset==total,
          packet_bound_bits=dist([r['packet_bound_bits'] for r in rows if isinstance(r.get('packet_bound_bits'),int)]),
          max_queued_bits=max([r['queued'] for r in rows if isinstance(r.get('queued'),int)],default=None)))
    times=defaultdict(list)
    for row in groups['GP031_F6_TIME']:
        if isinstance(row.get('ms'),(int,float)) and row.get('commit') in (0,1):
            times[(row.get('phase','unknown'),row['commit'])].append(row['ms'])
    accounting=defaultdict(list)
    for row in groups['GP031_F6_ACCOUNT']:
        if isinstance(row.get('tx'),int):accounting[row['tx']].append(row)
    acct={}
    for t,rows in accounting.items():
        fields=('raw_cells','raw_channels','bgra_batch','content_charge','tracked_roots','root_charge','tracked_contents','all_content_charge',
                'pending','solver_history','exact_wire','runs','owners','resident')
        # same worker job sampled repeatedly => one observed worker measurement
        workers={r['worker_job']:r['worker_us'] for r in rows if r.get('worker_job',0)>0 and isinstance(r.get('worker_us'),int)}
        acct[t]=dict(samples=len(rows),first=rows[0],last=rows[-1],
            high_water={k:max([r[k] for r in rows if isinstance(r.get(k),(int,float))],default=None) for k in fields},
            worker_us_by_job=workers)
    return dict(role=role,sha256=hashlib.sha256(raw).hexdigest(),log_bytes=len(raw),transfer_serials=dict(tx),
        pace_fragments=fragments,pace_defer_samples=len(groups['J3_INITIAL_PACE_DEFER']),
        alignment=groups['J3_CUTOVER_NP_ALIGNED'],viewports=groups['J2_VIEWPORT_OBSERVED'],
        style=groups['GP031_VIEWPORT_STYLE'],support=groups['GP031_SUPPORT_'+role.upper()],
        sampled_timing_ms={str(k[0])+'_commit_'+str(k[1]):dist(v) for k,v in times.items()},
        accounting_by_tx=acct,wire_buffers=groups['GP031_F6_WIRE'],upload=groups['GP031_F6_UPLOAD'],upload_ready=groups['GP031_F6_UPLOAD_READY'],
        missing_metrics=[k for k in ('GP031_F6_ACCOUNT','GP031_F6_TIME','GP031_F6_UPLOAD','GP031_F6_UPLOAD_READY','GP031_F6_WIRE') if not groups[k]])
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--host',required=True);p.add_argument('--client',required=True)
    p.add_argument('--profile',required=True,choices=('legacy','scaled128','scaled256'))
    p.add_argument('--candidate',required=True);p.add_argument('--out',required=True)
    a=p.parse_args()
    if Path(a.out).exists():raise SystemExit('Refuse overwrite')
    report=dict(profile=a.profile,candidate_label=a.candidate,host=read(a.host,'host'),client=read(a.client,'client'),
        caveats=['Supplied candidate label is not independently authenticated by parser; pair with actual loaded DLL manifest.',
        'Sparse step/pump samples, not all-frame percentiles. Worker time is full preparation, not separately contour/raster.',
        'Raw sizes are theoretical uncompressed sizes; charges are existing conservative logical accounting, not RSS.',
        'Fragment sums are logged serialized payload bounds, not packet capture or transport acceptance.',
        'Missing metrics remain missing; neither parser nor viewport logs independently certify actual MP.'])
    Path(a.out).write_text(json.dumps(report,indent=2,sort_keys=True)+'\n',encoding='utf-8')
    for role in ('host','client'):
        r=report[role]
        print(role,'serials',list(r['transfer_serials']),'viewports',len(r['viewports']),'fragments',len(r['pace_fragments']),'missing',r['missing_metrics'])
if __name__=='__main__':main()
