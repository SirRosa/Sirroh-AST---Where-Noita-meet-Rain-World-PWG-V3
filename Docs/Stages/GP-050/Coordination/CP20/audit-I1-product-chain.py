"""Read-only envelope/marker continuity audit of an actually published
product WAL. Not a substitute for native F5 codec recovery or owner J1.
Require independent runtime receipt pins, never infer acknowledgement
from the same archive. No write or repair.
"""
from pathlib import Path
import struct,hashlib,json,re,runpy,sys
O=Path(__file__).parent
sha=lambda b:hashlib.sha256(b).digest()
def sealed(raw):
    assert len(raw)>32 and sha(raw[:-32])==raw[-32:],'seal'
def marker(raw,magic,tx,record,root):
    sealed(raw)
    assert struct.unpack_from('<IHQ',raw)==(magic,2,tx)
    assert raw[14:46]==record and raw[46:78]==root
    count=struct.unpack_from('<H',raw,78)[0]
    assert len(raw)==112+count*10
    ledger=dict(struct.unpack_from('<HQ',raw,80+10*i) for i in range(count))
    assert len(ledger)==count and all(k>0 and v>0 for k,v in ledger.items()) and list(ledger)==sorted(ledger)
    return ledger
def audit(run):
    p=O/run
    j=json.loads((p/'runtime-result.json').read_bytes())
    assert j['slotReleased'] and j['protectedSavesUnchanged'] and j['inputsUnchanged']
    v=j['verdict']
    fields=lambda line:dict(re.findall(r'(\w+)=([^\s]+)',line))
    receipts=[fields(v['initial_receipt'])]
    for k in ('first_mutation','second_mutation','third_mutation'):
        if k not in v:break
        row=v[k];r=fields(row['ownerOutcome']);assert r['record']==row['walSHA'];assert r['root']==fields(row['published'])['root'];receipts.append(r)
    wal=Path('D:/PWGT')/run/'F5-Isolated'/'TerrainJournal'
    assert set(x.name for x in wal.iterdir())=={'.writer.lock'}|{f'{i}.{s}' for i in range(1,len(receipts)+1) for s in ('commit','manifest','record')},'unexpected tail/files'
    previous=b'\0'*32;oldroot=None;clock=0;identity=None;ledger={};rows=[];seen=set()
    decoder=runpy.run_path(str(O/'I1B-aperture-proof.py'))
    for i,r in enumerate(receipts,1):
        raw=(wal/f'{i}.record').read_bytes();sealed(raw);digest=sha(raw)
        assert struct.unpack_from('<IHH',raw)==(0x35465750,2,2)
        assert struct.unpack_from('<QQ',raw,56)==(i-1,i)
        assert raw[144:176]==previous and (oldroot is None or raw[80:112]==oldroot),'record/root continuity'
        newidentity=raw[8:56];assert identity is None or identity==newidentity;identity=newidentity
        tick=struct.unpack_from('<Q',raw,72)[0];assert tick>clock
        root=raw[112:144];assert r['record']==digest.hex() and r['root']==root.hex() and r['tx']==str(i)
        c=marker((wal/f'{i}.commit').read_bytes(),0x35434d50,i,digest,root)
        m=marker((wal/f'{i}.manifest').read_bytes(),0x35464d50,i,digest,root)
        assert c==m and all(m.get(k,0)>=n for k,n in ledger.items())
        meta=None
        if i>1:
            meta=decoder['target_from_record'](wal/f'{i}.record',i,digest.hex(),root.hex())
            k=(meta['principal'],meta['pawnGeneration'],meta['sequence']);assert k not in seen;seen.add(k)
            prepared=fields(v[('first_mutation','second_mutation','third_mutation')[i-2]]['prepare'])
            assert sum(m.values())-sum(ledger.values())==int(prepared['cells'])
        rows.append(dict(tx=i,tick=tick,record=digest.hex(),root=root.hex(),ledger=m,metadata=meta))
        previous=digest;oldroot=root;clock=tick;ledger=m
    print(json.dumps(dict(run=run,fieldEpoch=struct.unpack_from('<Q',identity,32)[0],archivedDomainEpoch=struct.unpack_from('<Q',identity,40)[0],records=rows,status='ACTUAL_ENVELOPE_CHAIN_PASS_SCOPED',nativeRecoveryNotRun=True,liveCaptureNotRun=True),indent=2))
if __name__=='__main__':
    audit('20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-'+(sys.argv[1] if len(sys.argv)>1 else 'H'))