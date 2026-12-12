"""Exact capsule cross-section at the actual authored slab, not a
full-radius horizontal projection at elevations where only the cap
intersects the slab. Retain 1cm margin at the sampled intersection.
Native authority intersection is mandatory; local AP stream may be
coarser and show an already-below-slab actual downward sample.
No interpolation or inferred frames.
"""
import math,json,runpy
from pathlib import Path
SLAB_BOTTOM=20.;SLAB_TOP=30.;R=30.;H=86.;MARGIN=1.
def section(x,z,left,right):
    if not all(math.isfinite(v) for v in (x,z,left,right)):return None
    if not (z<SLAB_BOTTOM and z+H>SLAB_BOTTOM):return None
    # Nearest plane of the slab to the capsule's vertical line segment.
    dz=max(0.,SLAB_BOTTOM-(z+H-R))
    if dz>=R:return None
    radius=math.sqrt(R*R-dz*dz)
    return dict(halfWidthCm=radius,clearanceCm=min(x-radius-left,right-x-radius))
def proof(local,authority,aperture):
    lo,hi=aperture['apertureCm'];safeLo,safeHi=aperture['safeCenterCm']
    assert safeLo==lo+R+MARGIN and safeHi==hi-R-MARGIN
    assert all(a['seq']<b['seq'] for seq in (local,authority) for a,b in zip(seq,seq[1:]))
    li=next((i for i,v in enumerate(local) if v['active'] and v['grounded'] and abs(v['half']-H)<.1 and v['pos']['z']>SLAB_TOP+H-1),None)
    ai=next((i for i,v in enumerate(authority) if v['active'] and v['root']['z']>SLAB_TOP+H-1),None)
    assert li is not None and ai is not None
    L=[];A=[]
    for v in local[li+1:]:
        x,z=v['pos']['x'],v['pos']['z']
        if not (v['active'] and abs(v['half']-H)<.1 and -260<z<SLAB_BOTTOM and v['vel']['z']<0):continue
        s=section(x,z,lo,hi)
        if s and s['clearanceCm']>=MARGIN:L.append(dict(sample=v,section=s))
        elif z+H<=SLAB_BOTTOM and safeLo<=x<=safeHi:L.append(dict(sample=v,section=None))
    for v in authority[ai+1:]:
        r=v['root']
        if not (v['active'] and r['vz']<0):continue
        s=section(r['x'],r['z'],lo,hi)
        if s and s['clearanceCm']>=MARGIN:A.append(dict(sample=v,section=s))
    return dict(local=L,authority=A,passage=bool(L and A))
def read_trace(path,aperture):
    rows=[json.loads(line) for line in path.read_text().splitlines()]
    return proof([v['local'] for v in rows if 'local' in v],[v['authority'] for v in rows if 'authority' in v],aperture)
if __name__=='__main__':
    O=Path(__file__).parent
    for run,roles in [('G',('client',)),('H',('client','host')),('I',('client',)),('J',('client','host'))]:
        p=O/('20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-'+run)
        ap=json.loads((p/'runtime-result.json').read_bytes())['verdict']['aperture']
        for who in roles:
            r=read_trace(p/(who+'-actual-descent.jsonl'),ap)
            print(run,who,'local',len(r['local']),'authority',len(r['authority']),'pass',r['passage'])
            assert r['passage'],(run,who)
            print('auth actual',[(x['sample']['root']['x'],x['sample']['root']['z'],x['section']['clearanceCm']) for x in r['authority']])
    assert section(-10.,-50.959702,-60,20)['clearanceCm']>1
    assert section(-10.,-16.7,-60,20)['clearanceCm']<1
    assert section(0.,-50.959702,-60,20)['clearanceCm']<1
    assert section(-19.,-120.,-60,20) is None
    print('EXACT_SECTION_WITNESS_PASS_SCOPED')
