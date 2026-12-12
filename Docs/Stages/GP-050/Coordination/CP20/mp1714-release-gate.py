"""Verify this explicitly reserved MP1714 ended and restored exactly.
Never grants authority over a later reservation.
"""
from pathlib import Path
import runpy,re,json,hashlib
old=runpy.run_path(str(Path(__file__).parent/'mp1712-release-gate.py'))
def require_release(owned=()):
    previous=old['require_release'](owned)
    root=Path('D:/K8C/Analysis-251/Port-27314101/MP-1714')
    names=('summary.txt','receipt.json','preimage.json','postimage.json')
    paths={n:root/n for n in names}
    raw={n:p.read_bytes() for n,p in paths.items()}
    text=raw['summary.txt'].decode('utf-8-sig')
    rows=[l.strip() for l in text.splitlines() if l.strip()]
    if len(rows)<2:raise RuntimeError('MP1714 has no terminal receipt')
    end=re.fullmatch(r'(\d\d:\d\d:\d\d) RESULT (\S+) (\S+)',rows[-1])
    rb=re.fullmatch(r'(\d\d:\d\d:\d\d) ROLLBACK_PASS exact BepInEx, save hashes, save mtime, cloud cache',rows[-2])
    if not end or not rb:raise RuntimeError('MP1714 not finally rolled back')
    if raw['preimage.json']!=raw['postimage.json']:raise RuntimeError('MP1714 fingerprint mismatch')
    launched=re.findall(r'LAUNCH (\w+) PID=(\d+)',text)
    closed=re.findall(r'CLOSED (\w+) PID=(\d+) exit=(-?\d+)',text)
    if not launched or set(launched)!=set((r,p) for r,p,c in closed):raise RuntimeError('MP1714 closure mismatch')
    if json.loads(raw['receipt.json']).get('result')!=end[2]:raise RuntimeError('MP1714 receipt mismatch')
    if not all(paths[n].read_bytes()==v for n,v in raw.items()):raise RuntimeError('MP1714 proof changed')
    hashes={n:hashlib.sha256(v).hexdigest() for n,v in raw.items()}
    return {'previous':previous,'MP1714':{'result':end[2],'scenario':end[3],'resultTime':end[1],'rollbackTime':rb[1],'closed':closed,'evidenceSHA256':hashes},'evidenceSHA256':hashes,'census':old['old']['old']['old']['old']['census'](owned)}
if __name__=='__main__':
    import sys
    try:print(json.dumps(require_release(tuple(map(int,sys.argv[1:]))),indent=2))
    except Exception as e:print('HOLD',e);sys.exit(10)
