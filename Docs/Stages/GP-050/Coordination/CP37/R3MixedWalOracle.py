"""R3 128/10 I1K archive / first fresh successor independent read-only oracle.

No game input, process control, UE/NP admission, repair or WAL writes.
An externally pinned Tx1-4 prefix and independently supplied live scope,
native anchor and Tx5 owner ACK are mandatory. Replay canonical occupancy
and material totals, verify outer boundary, inner record and marker chain.
This is evidence validation, not an alternative production decoder.
"""
from pathlib import Path
from collections import Counter
import hashlib, struct, re, json

SIDE=128
OWNERS=((-1,-1),(-1,0),(0,-1),(0,0))
RESIDENT=tuple(sorted({(x+dx,z+dz) for x,z in OWNERS for dx in (-1,0,1) for dz in (-1,0,1)}))
SOLID={7,42}
PREFIX={
"1.record":"e6e631d2acc47a81a1322d4a197a7a1ebe49b5d23064b44b8d3826db510b5e4d",
"1.commit":"0a71831a974d0247175000bf329b8c9ebb1f2f69296f82bb58ed4cdeef582282",
"1.manifest":"6e3d548da295a3339af7c0687f65f99f427d1979ff6d36d74d9aa40ed24cc1ed",
"2.record":"86cf7b5e37944f82626940cf8d5012f19e74c1e93261e17473be6f985706cd26",
"2.commit":"ba1884829b3920839e284958341b27151b4f3dfc5325bda3863a2472aa53daf6",
"2.manifest":"cb34ee6f5b455ded3aad77d5b8e4ee6071501bb5f93a2dd28f2aaa8e25ee98a2",
"3.record":"324fe38fab06eed76ce83b9cc86cd866af52b7547f7b6e661aa24d9dc69f134b",
"3.commit":"57beb6a223a2a1767895efc5b4364dc2ff7077f1e61d6d2cf6f95bf1bf616a6e",
"3.manifest":"f2d5163a42700c35e96c2b336f727b2c2471d921c0e1339c1f2e43718fbd6734",
"4.record":"0a1c7cd4fdc0bd52f5b32d24b59239d34d6a561b4a5df32c6150eb2eac013294",
"4.commit":"76607beed88a7d8a3111942767451356edee0fede72d79e99bb0a6b2981a116b",
"4.manifest":"4c3582961b833a071545b0f314575bb31a047d2f5c1d262fcb67ff8038c59337"}
ARCHIVE_ROOT="1e5790be477d378a325e30988119538cf211626278cd5c42428526d4217d0523"

class InvalidEvidence(ValueError): pass
def need(test,why):
    if not test: raise InvalidEvidence(why)
def digest(b): return hashlib.sha256(b).digest()
def sealed(raw,why):
    need(32<len(raw)<=5*1024*1024 and digest(raw[:-32])==raw[-32:],why+" seal")
    return raw[:-32]

class Reader:
    def __init__(self,raw): self.raw=raw;self.at=0
    def take(self,n):
        need(type(n) is int and 0<=n<=len(self.raw)-self.at,"truncated or invalid length")
        v=self.raw[self.at:self.at+n];self.at+=n;return v
    def get(self,fmt):
        return struct.unpack("<"+fmt,self.take(struct.calcsize("<"+fmt)))
    def u(self,fmt): return self.get(fmt)[0]
    def identity(self):
        n=self.u("B");v=self.take(n)
        need(0<n<=80 and re.fullmatch(rb"[A-Za-z0-9_-]+",v) is not None,"identity bytes")
        return v.decode("ascii")
    def end(self): need(self.at==len(self.raw),"trailing bytes")

def activation(r):
    start=r.at
    world,field,domain,req,base,tx,job,rev=r.get("8Q")
    x,z,origin,radius=r.get("qqQi")
    content=r.take(32)
    complete,tick,native=r.get("QQq")
    need(world==17 and field==1 and domain>0 and tx==base+1 and job>0 and rev>0,"activation identity")
    need((x,z,origin,radius)==(0,0,1,2) and tick==complete+1 and native>=0,"activation frame/origin")
    need(bool(req)==bool(base),"initial/request identity")
    return dict(world=world,field=field,domain=domain,request=req,base=base,tx=tx,job=job,revision=rev,
                content=content,complete=complete,tick=tick,native=native,raw=r.raw[start:r.at])

def stamp(r):
    x,z,e,rev=r.get("qqQQ")
    need(e==1 and rev>0,"chunk stamp")
    return (x,z),rev

def metadata(raw,a):
    r=Reader(raw);principal,pawn,seq,domain=r.get("4Q")
    conn=r.identity();session=r.identity();req,tick,cost=r.get("3Q")
    target=r.get("qqHHHHIIIIIII");r.end()
    cx,cz,x,z,ox,oz,tool,revision,reach,radius,cooldown,cap,tool_cost=target
    need(principal>0 and pawn>0 and seq>0 and domain==a["domain"] and req==a["request"],"metadata scope")
    need(0<tick<=a["complete"] and (tool,revision,reach,radius,cooldown,cap,tool_cost,cost)==(1,1,2000,250,15,512,0,0),"metadata clock/tool")
    need(x<SIDE and z<SIDE and ox<100 and oz<100,"metadata target")
    return dict(principal=principal,pawn=pawn,sequence=seq,domain=domain,connection=conn,session=session,
                request=req,accepted=tick,targetXmm=(cx*SIDE+x)*100+ox,targetZmm=(cz*SIDE+z)*100+oz)

def record(raw):
    r=Reader(sealed(raw,"record"))
    need(r.get("IHH")== (0x35465750,2,2),"record format")
    identity=r.take(32);field,domain,base,tx,tick=r.get("5Q")
    oldroot,newroot,previous=r.take(32),r.take(32),r.take(32)
    n=r.u("I");need(228<n<=4*1024*1024,"field payload length")
    payload=r.take(n);n=r.u("H");need(n<=270,"metadata length");meta=r.take(n);r.end()
    pr=Reader(payload)
    need(pr.get("IHBB")== (0x33465750,2,1 if base==0 else 2,0),"payload header")
    a=activation(pr)
    need((field,domain,base,tx,tick)==(a["field"],a["domain"],a["base"],a["tx"],a["tick"]),"record/payload identity")
    need(pr.take(32)==identity,"field identity")
    oldtick=pr.u("Q");need(pr.take(32)==oldroot and oldtick<tick,"payload prior")
    need(bool(meta)==bool(base),"metadata presence")
    return dict(identity=identity,a=a,prior=oldroot,root=newroot,previous=previous,
                priorTick=oldtick,payloadReader=pr,meta=metadata(meta,a) if meta else None)

def read_marker(raw,magic,tx,record_hash,root):
    r=Reader(sealed(raw,"marker"))
    need(r.get("IHQ")== (magic,2,tx),"marker header")
    need(r.take(32)==record_hash and r.take(32)==root,"marker receipt")
    n=r.u("H");need(n<=len(SOLID),"ledger count")
    pairs=[r.get("HQ") for _ in range(n)];r.end()
    need(pairs==sorted(pairs) and len({k for k,v in pairs})==n and all(k in SOLID and v>0 for k,v in pairs),"ledger entries")
    return Counter(dict(pairs))

class Occupancy:
    def __init__(self): self.chunks={};self.revisions={};self.identity=None;self.tx=0;self.tick=0
    def root(self):
        h=hashlib.sha256(b"PWG-J3-PRIOR-ROOT-V1"+self.identity+struct.pack("<3Q",self.tx,self.tick,len(self.chunks)))
        for (x,z) in sorted(self.chunks):
            h.update(struct.pack("<qqQQH",x,z,1,self.revisions[x,z],SIDE))
            h.update(self.chunks[x,z])
        return h.digest()
    def material(self,x,z):
        cx,ix=divmod(x,SIDE);cz,iz=divmod(z,SIDE)
        need((cx,cz) in self.chunks,"cell outside resident bounds")
        return struct.unpack_from("<H",self.chunks[cx,cz],2*(iz*SIDE+ix))[0]
    def apply(self,rec):
        a=rec["a"];r=rec["payloadReader"];meta=rec["meta"]
        if self.tx==0:
            need(a["base"]==0 and a["tick"]==1 and self.identity is None,"initial activation")
            self.identity=rec["identity"];n=r.u("B");need(n==len(RESIDENT),"resident count")
            for key in RESIDENT:
                k,rev=stamp(r);need(k==key and rev==1 and r.u("H")==SIDE,"snapshot chunk order")
                cells=r.take(2*SIDE*SIDE)
                need(all(m in SOLID or m==0 for (m,) in struct.iter_unpack("<H",cells)),"unknown initial material")
                self.chunks[key]=bytearray(cells);self.revisions[key]=rev
        need(self.identity==rec["identity"] and a["base"]==self.tx and rec["priorTick"]==self.tick and self.root()==rec["prior"],"canonical prior root")
        count=r.u("I");need(count<=32768 and bool(count)==bool(self.tx),"removal count")
        removals=[];counts=Counter();prev=(-1,-1);touched=set()
        # Independently derive exact D2 disk from pre-mutation occupancy.
        if meta:
            x,z=meta["targetXmm"],meta["targetZmm"]
            expected=set()
            for iz in range((z-250-50)//100,(z+250-50)//100+2):
                for ix in range((x-250-50)//100,(x+250-50)//100+2):
                    if (ix*100+50-x)**2+(iz*100+50-z)**2>250**2:continue
                    cx,lx=divmod(ix,SIDE);cz,lz=divmod(iz,SIDE);k=(cx,cz)
                    need(k in OWNERS,"tool disk outside active ownership")
                    m=self.material(ix,iz)
                    if m in SOLID:expected.add((k,lz*SIDE+lx,m))
        else:expected=set()
        for _ in range(count):
            oi,i,material=r.get("BHH")
            need(oi<len(OWNERS) and i<SIDE*SIDE and (oi,i)>prev and material in SOLID,"canonical removal order")
            prev=(oi,i);k=OWNERS[oi];cells=self.chunks[k]
            need(struct.unpack_from("<H",cells,i*2)[0]==material,"removal preimage")
            removals.append((k,i,material));counts[material]+=1;touched.add(k)
            struct.pack_into("<H",cells,i*2,0)
        need(set(removals)==expected,"canonical D2 disk mismatch")
        for k in touched:self.revisions[k]+=1
        n=r.u("B");need(n==len(OWNERS),"owner manifest count")
        for key in OWNERS:
            k,rev=stamp(r);need(k==key and rev==self.revisions[k],"owner revision")
            for dz in (-1,0,1):
                for dx in (-1,0,1):
                    neighbor=(k[0]+dx,k[1]+dz);k2,rev2=stamp(r)
                    need(k2==neighbor and rev2==self.revisions[neighbor],"halo dependency")
        total,runs,n=r.get("IHH")
        need(total==len(RESIDENT)*SIDE*SIDE and 0<runs<=512 and n<=len(SOLID),"field metadata bounds")
        pairs=[r.get("HQ") for _ in range(n)]
        need(pairs==sorted(pairs) and len({k for k,v in pairs})==n and dict(pairs)==dict(counts),"material sink")
        invalid=r.u("H");need(invalid<=512,"invalidated feature count")
        for _ in range(invalid):
            need(r.u("Q")==1,"feature field epoch")
            k=r.get("qq");need(k in OWNERS,"feature owner")
            for _ in range(9):stamp(r)
            _,_,direction,revision=r.get("iiBQ")
            need(direction<=3 and revision==1,"feature metadata")
        r.end();self.tx=a["tx"];self.tick=a["tick"]
        need(self.root()==rec["root"],"independent final root hash")
        return removals,counts
    def aperture(self):
        air=[x for x in range(-14,14) if self.material(x,2)==0]
        need(air and air==list(range(min(air),max(air)+1)),"disconnected upper aperture")
        lo,hi=min(air)*10,(max(air)+1)*10
        need(hi-lo>=62 and lo+31<=-19<=hi-31,"capsule clearance")
        return dict(apertureCm=[lo,hi],safeCenterCm=[lo+31,hi-31],airCells=air)

def boundary(raw,archive,prior_manifest,expect):
    r=Reader(sealed(raw,"outer boundary"))
    need(r.get("IHH")== (0x35424450,1,0),"outer header")
    n=r.u("I");need(0<n<=4096,"activation envelope size")
    e=Reader(sealed(r.take(n),"activation envelope"))
    need(e.get("IHH")== (0x35414350,1,0),"activation envelope header")
    need(e.take(32)==archive["identity"] and e.u("Q")==1,"archived identity")
    a=activation(e);need(a==archive["a"] and e.get("QQ")== (4,5497),"immutable archive activation")
    n=e.u("H");need(e.take(n)==prior_manifest,"archived durable witness")
    old=e.identity();old_epoch=e.u("Q");live=e.identity();live_epoch=e.u("Q")
    domain_base,native_base=e.get("QI");e.end()
    need(old==archive["meta"]["session"] and old_epoch==1 and live_epoch==2 and live!=old,"fresh domain")
    need(live==expect["session"] and domain_base==5498 and native_base==expect["nativeBase"],"independently observed map")
    n=r.u("I");need(0<n<=4*1024*1024+640,"inner record bound")
    inner=r.take(n);r.end();rec=record(inner);a=rec["a"];m=rec["meta"];old_a=archive["a"]
    need(rec["identity"]==archive["identity"] and a["domain"]==2 and (a["base"],a["tx"])==(4,5),"successor identity")
    need(a["request"]==4 and a["revision"]==old_a["revision"]+1 and a["job"]>old_a["job"],"successor request high-water")
    need(m["session"]==live and m["domain"]==2 and m["accepted"]>=domain_base,"fresh accepted time")
    need(a["native"]==native_base+a["complete"]-domain_base and a["native"]<2**31-1,"native FrameMap")
    need(m["accepted"]==domain_base+expect["localAccepted"] and expect["localAccepted"]>0,"actual acceptance mapping")
    need((m["principal"],m["pawn"],m["sequence"])==(expect["principal"],expect["pawn"],expect["sequence"]),"actual owner scope")
    need(a["tick"]==expect["activation"] and a["native"]==expect["nativeOutput"],"actual activation witness")
    return rec,digest(inner)

def load(wal,tx=5):
    root=Path(wal)
    names={f"{i}.{s}" for i in range(1,tx+1) for s in ("record","commit","manifest")}
    need({f.name for f in root.iterdir()} in (names,names|{".writer.lock"}),"unexpected WAL tail/files")
    result={}
    for name in sorted(names):
        f=root/name;need(f.is_file() and not f.is_symlink() and f.stat().st_size<=5*1024*1024,"unsafe evidence file")
        result[name]=f.read_bytes()
    return result

def verify(data,expect=None):
    n=5 if expect is not None else 4
    need(set(data)=={f"{i}.{s}" for i in range(1,n+1) for s in ("record","commit","manifest")},"exact evidence set")
    for name,h in PREFIX.items():need(digest(data[name]).hex()==h,"immutable prefix "+name)
    occupancy=Occupancy();previous=bytes(32);ledger=Counter();archive=None;aperture=None;summary=[]
    for i in range(1,n+1):
        raw=data[f"{i}.record"];record_hash=digest(raw);inner_hash=None
        if i==5:
            rec,inner_hash=boundary(raw,archive,data["4.manifest"],expect)
            need(record_hash.hex()==expect["record"] and rec["root"].hex()==expect["root"] and record_hash!=inner_hash,"outer owner ACK")
        else:rec=record(raw)
        a=rec["a"]
        need(a["tx"]==i and rec["previous"]==previous,"previous record chain")
        removed,sink=occupancy.apply(rec);ledger.update(sink)
        commit=read_marker(data[f"{i}.commit"],0x35434d50,i,record_hash,rec["root"])
        manifest=read_marker(data[f"{i}.manifest"],0x35464d50,i,record_hash,rec["root"])
        need(commit==manifest==ledger,"exact ledger accounting")
        previous=record_hash
        if i==4:
            need(rec["root"].hex()==ARCHIVE_ROOT and a["tick"]==5497 and a["request"]==3 and a["domain"]==1,"archive head")
            archive=rec;aperture=occupancy.aperture()
        if i==5:
            need(len(removed)==expect["cells"] and len(removed)>0,"actual raster count")
            need(occupancy.aperture()==aperture,"existing aperture changed by successor")
        summary.append(dict(tx=i,tick=a["tick"],request=a["request"],domain=a["domain"],field=a["field"],
                    native=a["native"],record=record_hash.hex(),root=rec["root"].hex(),removed=len(removed),
                    ledger=dict(ledger),content=a["content"].hex()))
    return dict(status="WAL_GEOMETRY_PASS_SCOPED",records=summary,aperture=aperture,archiveUnchanged=True,
                innerHash=inner_hash.hex() if inner_hash else None,nativeGameplayNotProven=True)

if __name__=="__main__":
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("wal",type=Path)
    parser.add_argument("--expected",type=Path,help="independently observed scope/map/owner receipt JSON; mandatory for Tx5")
    args=parser.parse_args();expect=json.loads(args.expected.read_text()) if args.expected else None
    print(json.dumps(verify(load(args.wal,5 if expect else 4),expect),indent=2))
