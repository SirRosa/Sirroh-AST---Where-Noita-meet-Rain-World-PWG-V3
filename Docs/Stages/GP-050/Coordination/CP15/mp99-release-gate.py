"""Read-only proof of the explicit completed MP99 reservation.
This does not grant authority over any subsequent scheduler reservation.
"""
from pathlib import Path
import runpy,re,json,hashlib
old=runpy.run_path(str(Path(__file__).parent/'mp1708-release-gate.py'))
def require_release(owned=()):
    prev=old['require_release'](owned)
    root=old['ROOT']/'MP-99'
    names=('summary.txt','receipt.json','preimage.json','postimage.json')
    paths={n:root/n for n in names}
    raw={n:p.read_bytes() for n,p in paths.items()}
    text=raw['summary.txt'].decode('utf-8-sig')
    rows=[l.strip() for l in text.splitlines() if l.strip()]
    end=re.fullmatch(r'(\d\d:\d\d:\d\d) RESULT (\S+) A2_R2B_PAID_RESUME',rows[-1])
    rb=re.fullmatch(r'(\d\d:\d\d:\d\d) ROLLBACK_PASS exact BepInEx, save hashes, save mtime, cloud cache',rows[-2])
    if not end or not rb:raise RuntimeError('MP99 not finally rolled back')
    if raw['preimage.json']!=raw['postimage.json']:raise RuntimeError('MP99 fingerprint mismatch')
    launched=re.findall(r'LAUNCH (\w+) PID=(\d+)',text)
    closed=re.findall(r'CLOSED (\w+) PID=(\d+) exit=(-?\d+)',text)
    if not launched or set(launched)!=set((r,p) for r,p,c in closed):raise RuntimeError('MP99 peer closure mismatch')
    receipt=json.loads(raw['receipt.json'])
    if receipt.get('result')!=end[2]:raise RuntimeError('MP99 receipt mismatch')
    if not all(paths[n].read_bytes()==v for n,v in raw.items()):raise RuntimeError('MP99 proof changed')
    return {'MP1708':prev,'MP99':{'result':end[2],'resultTime':end[1],'rollbackTime':rb[1],'closed':closed,'evidenceSHA256':{n:hashlib.sha256(v).hexdigest() for n,v in raw.items()}},'evidenceSHA256':{n:hashlib.sha256(v).hexdigest() for n,v in raw.items()},'census':old['census'](owned)}
if __name__=='__main__':
    import sys
    try:print(json.dumps(require_release(tuple(map(int,sys.argv[1:]))),indent=2))
    except Exception as e:print('HOLD',e);sys.exit(10)
