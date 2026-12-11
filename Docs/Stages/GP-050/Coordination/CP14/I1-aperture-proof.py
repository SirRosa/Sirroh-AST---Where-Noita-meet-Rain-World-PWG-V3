"""Independent bounded geometry observer; not the authoritative raster or solver.
Uses the actual sealed WAL v2 canonical intent, existing Showcase upper-strip
formula, and independently observed owner receipt. Never edits terrain.
"""
from pathlib import Path
import struct,hashlib,itertools,json
def sha(b):return hashlib.sha256(b).hexdigest()
def need(v,why):
    if not v:raise RuntimeError(why)
def target_from_record(record,tx,record_hash,root_hash):
    raw=Path(record).read_bytes()
    need(sha(raw)==record_hash,'WAL/owner record mismatch')
    need(hashlib.sha256(raw[:-32]).digest()==raw[-32:],'WAL seal')
    need(struct.unpack_from('<IHH',raw)==(0x35465750,2,2),'product record version')
    need(struct.unpack_from('<QQ',raw,56)==(tx-1,tx),'WAL base/next')
    need(raw[112:144].hex()==root_hash,'WAL/owner root mismatch')
    n=struct.unpack_from('<I',raw,176)[0]
    off=180+n;length=struct.unpack_from('<H',raw,off)[0]
    meta=raw[off+2:-32]
    need(len(meta)==length and length>=110,'metadata envelope')
    principal,pawn,seq,domain=struct.unpack_from('<QQQQ',meta)
    at=32
    for _ in range(2):
        l=meta[at];at+=1
        need(0<l<=80 and at+l<=len(meta),'metadata identity bound')
        at+=l # do not expose connection or session identifiers
    req,tick,cost=struct.unpack_from('<QQQ',meta,at);at+=24
    need(len(meta)==at+52,'exact canonical payload size')
    cx,cz,x,z,ox,oz,tool,revision,reach,radius,cooldown,cap,tool_cost=struct.unpack_from('<qqHHHHIIIIIII',meta,at)
    need((tool,revision,reach,radius,cooldown,cap,tool_cost,cost)==(1,1,2000,250,15,512,0,0),'tool semantics changed')
    need(x<128 and z<128 and ox<100 and oz<100,'128/10 exact coordinate bounds')
    need(req==tx-1 and tick and principal and pawn and seq and domain,'request metadata')
    return {'principal':principal,'pawnGeneration':pawn,'sequence':seq,'request':req,'tick':tick,
        'xmm':(cx*128+x)*100+ox,'zmm':(cz*128+z)*100+oz,'radiusmm':radius}
def strip_cells(xmm,zmm):
    # Both cuts must be on the existing ten-centimeter upper slab and
    # inside pre-existing air shaft x(-140,140). No other geometry assumed.
    need(-900<=xmm<=500 and 200<=zmm<=350,'cut outside supported I1 geometry')
    # Actual D2 inclusive centre distance. Other selected cells inside
    # this shaft are air (ShowcaseField.authored), hence no removal there.
    return {i for i in range(-14,14) if (100*i+50-xmm)**2+(250-zmm)**2<=250**2}
def interval(cells):
    need(cells,'no cells')
    lo,hi=min(cells),max(cells)
    need(cells==set(range(lo,hi+1)),'disconnected aperture')
    return (lo*10,(hi+1)*10)
def check_geometry(first,second,c1,c2):
    a=strip_cells(first['xmm'],first['zmm'])
    b=strip_cells(second['xmm'],second['zmm'])-a
    need(len(a)==c1 and len(b)==c2 and c2>0,'actual raster count disagrees with strip geometry')
    initial=interval(a);final=interval(a|b)
    need(initial[1]-initial[0]<60,'first aperture already capsule width')
    need(final[1]-final[0]>=70,'second aperture lacks capsule clearance')
    # 30cm real radius plus 1cm margin on either side.
    allowed=[final[0]+31,final[1]-31]
    need(allowed[0]<=-19<=allowed[1],'nominal passage center unsafe')
    return {'first':first,'second':second,'removedPerTx':[c1,c2],'initialCm':initial,'apertureCm':final,'safeCenterCm':allowed}
def verify_actual(wal,first,second,fields):
    decoded=[]
    for tx,r in ((2,first),(3,second)):
        response=fields(r['ownerOutcome']);prepare=fields(r['prepare'])
        need(response['record']==r['walSHA'] and response['tx']==str(tx),'exact receipt')
        decoded.append((target_from_record(Path(wal)/(str(tx)+'.record'),tx,r['walSHA'],response['root']),int(prepare['cells'])))
    a,c1=decoded[0];b,c2=decoded[1]
    need(a['principal']!=b['principal'] and a['sequence']==b['sequence']==1,'different real owners')
    return check_geometry(a,b,c1,c2)
if __name__=='__main__':
    # Nominal x1=-42 +/-1cm and actual aim x2=3 +/-5cm;
    # foot-target z28 +/-1cm. Exhaust integer millimeter perturbations at
    # 1cm increments, using exactly the source's disk centre test.
    checks=0;minwidth=1000;maxwidth=0;safe_lo=-1000;safe_hi=1000
    for x1,x2,z1,z2 in itertools.product(range(-430,-409,10),range(-20,81,10),range(270,291,10),range(270,291,10)):
        a=strip_cells(x1,z1);b=strip_cells(x2,z2)-a
        p=check_geometry({'xmm':x1,'zmm':z1},{'xmm':x2,'zmm':z2},len(a),len(b))
        lo,hi=p['apertureCm'];minwidth=min(minwidth,hi-lo);maxwidth=max(maxwidth,hi-lo)
        safe_lo=max(safe_lo,p['safeCenterCm'][0]);safe_hi=min(safe_hi,p['safeCenterCm'][1]);checks+=1
    # Verify WAL decoder against two actual accepted CP11 mutations.
    run='20261211-GP050-D1-128-b10e76920b24-M3-DUPLICATE'
    j=json.loads((Path(__file__).parent.parent/'CP10'/run/'runtime-result.json').read_text(encoding='utf-8-sig'))
    import re
    fields=lambda l:dict(re.findall(r'(\w+)=([^\s]+)',l))
    for tx,k in ((2,'first_mutation'),(3,'second_mutation')):
        v=j['verdict'][k];r=fields(v['ownerOutcome'])
        decoded=target_from_record(Path('D:/PWGT')/run/'F5-Isolated/TerrainJournal'/f'{tx}.record',tx,v['walSHA'],r['root'])
        need(decoded['request']==tx-1 and decoded['sequence']==1,'actual CP11 metadata')
        print('CP11 actual decoded',tx,{k:decoded[k] for k in ('request','xmm','zmm','radiusmm')})
    print(json.dumps({'status':'GEOMETRY_OBSERVER_PASS_SCOPED','checks':checks,'widthCm':[minwidth,maxwidth],'commonSafeCenterCm':[safe_lo,safe_hi],'runtimeNotRun':True}))
