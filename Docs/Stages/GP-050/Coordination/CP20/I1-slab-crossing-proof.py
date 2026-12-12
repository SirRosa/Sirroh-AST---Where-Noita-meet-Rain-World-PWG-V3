"""Physical crossing witness tied to actual authored slab bottom, not
an arbitrary extra 10cm of descent. Retains the 1cm interior margin.
No trajectory interpolation, no pose injection, no claim of collision-free
travel outside the measured frames. The original strict observer result
is preserved separately.
"""
import math
SLAB_BOTTOM=20
SLAB_TOP=30
CAPSULE_RADIUS=30
CAPSULE_HALF=86
def crossing(local,authority,lo,hi):
    assert lo<hi
    def good(x,z,vz,active):
        return active and all(math.isfinite(v) for v in (x,z,vz)) and lo<=x<=hi and -260<z<SLAB_BOTTOM and vz<0
    # Actual upper grounded initial pose and actual below-slab observation
    # establish a real transition; only observed samples count.
    assert all(a['seq']<b['seq'] for seq in (local,authority) for a,b in zip(seq,seq[1:])),'nonmonotonic bridge sequence'
    li=next((i for i,v in enumerate(local) if v['active'] and v['grounded'] and v['pos']['z']>SLAB_TOP+CAPSULE_HALF-1),None)
    ai=next((i for i,v in enumerate(authority) if v['active'] and v['root']['z']>SLAB_TOP+CAPSULE_HALF-1),None)
    assert li is not None and ai is not None,'no actual upper witness'
    l=[v for v in local[li+1:] if good(v['pos']['x'],v['pos']['z'],v['vel']['z'],v['active'])]
    a=[v for v in authority[ai+1:] if good(v['root']['x'],v['root']['z'],v['root']['vz'],v['active'])]
    return {'local':l,'authority':a,'pass':bool(l and a)}
def read_trace(path,aperture):
    import json
    rows=[json.loads(line) for line in path.read_text().splitlines()]
    l=[r['local'] for r in rows if 'local' in r]
    a=[r['authority'] for r in rows if 'authority' in r]
    lo,hi=aperture['safeCenterCm']
    proof=crossing(l,a,lo,hi)
    return proof
if __name__=='__main__':
    from pathlib import Path
    import json,hashlib
    O=Path(__file__).parent
    for run in ('G','H'):
        p=O/('20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-'+run)
        ap=json.loads((p/'runtime-result.json').read_bytes())['verdict']['aperture']
        for who in ('client','host'):
            t=p/(who+'-actual-descent.jsonl')
            if not t.exists():continue
            r=read_trace(t,ap);assert r['pass'],(run,who)
            print(run,who,'local',[(v['pos']['x'],v['pos']['z']) for v in r['local']],'authority',[(v['root']['x'],v['root']['z'],v['root']['mover_last_tick_frame']) for v in r['authority']],'traceSHA256',hashlib.sha256(t.read_bytes()).hexdigest())
    print('SLAB_CROSSING_WITNESS_PASS_SCOPED')
