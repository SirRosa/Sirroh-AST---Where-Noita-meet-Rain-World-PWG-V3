"""Digest-bound diagnostic cost for the two actual mutation-only trials."""
import argparse,collections,datetime,hashlib,json,re,statistics
from pathlib import Path
ROW=re.compile(r"\b([a-z_]+)=([^\s]+)")
TS=re.compile(r"^\[([^]]+)\]")
def rows(text,tag,**where):
    out=[]
    for l in text.splitlines():
        if tag+" " not in l or "Command Line:" in l:continue
        stamp=TS.match(l)
        if not stamp:continue
        r=dict(ROW.findall(l.split(tag+" ",1)[1]))
        if all(r.get(k)==str(v) for k,v in where.items()):
            r["_time"]=datetime.datetime.strptime(stamp[1],"%Y.%m.%d-%H.%M.%S:%f")
            out.append(r)
    return out
def one(s,tag,**where):
    r=rows(s,tag,**where)
    if len(r)!=1:raise ValueError((tag,where,len(r)))
    return r[0]
def observe(root):
    root=Path(root); receipt=json.loads((root/"result.json").read_bytes()); logs={}
    for role,v in receipt["role"].items():
        raw=(root/role/"1/UE.log").read_bytes()
        if hashlib.sha256(raw).hexdigest()!=v["logSHA256"]:raise ValueError(role+" log mismatch")
        logs[role]=raw.decode("utf-8-sig",errors="replace")
    h,c=logs["host"],logs["client"]
    accept=one(h,"J3_SERVER_REMOVAL",tx=1)
    installed=one(c,"J3_CLIENT_INSTALLED",tx=2)
    digest=one(h,"J3_SERVER_CONTENT",tx=2)["digest"]
    assert digest==one(c,"J3_CLIENT_CONTENT",tx=2)["digest"]
    initial=one(h,"GP031_SCALED_FIELD_PACK",tx=1)
    delta=one(h,"GP031_SCALED_FIELD_PACK",tx=2)
    sent=one(h,"J3_SERVER_TRANSFER",tx=2)
    cutover=one(h,"J3_CUTOVER_SENT",tx=2)
    pixels=one(h,"J2_VIEWPORT_OBSERVED",tx=2,result=1)
    serial=sent["serial"]
    fragments=rows(h,"J3_INITIAL_PACE_SEND",serial=serial)
    assert fragments
    sizes=[int(x["bytes"]) for x in fragments]
    bypart=collections.defaultdict(list)
    for r in fragments:bypart[int(r["part"])].append(r)
    for i,rs in bypart.items():
        end=0
        for r in rs:
            assert int(r["offset"])==end
            end+=int(r["bytes"])
        assert end==int(rs[-1]["total"])
    assert len(bypart)==int(sent["parts"])
    assert sum(sizes)==int(sent["bytes"])+int(cutover["bytes"])+81*len(bypart)
    def ms(a,b):return round((b["_time"]-a["_time"]).total_seconds()*1000,3)
    return dict(run=root.parent.parent.name,contentDigest=digest,acceptTick=int(accept["tick"]),activationTick=int(installed["activation"]),
        acceptToActivationTicks=int(installed["activation"])-int(accept["tick"]),acceptToHostPixelMs=ms(accept,pixels),
        acceptToClientInstallMs=ms(accept,installed),snapshotRaw=int(initial["raw"]),snapshotWire=int(initial["wire"]),
        deltaRaw=int(delta["raw"]),deltaWire=int(delta["wire"]),cutoverBytes=int(cutover["bytes"]),
        deltaEncodeMs=float(one(h,"J3_FIELD_ENCODE",serial=serial)["elapsed_ms"]),logicalBytes=sum(sizes),fragmentCount=len(sizes),
        fragmentPayloadMin=min(sizes),fragmentPayloadMedian=statistics.median(sizes),fragmentPayloadMax=max(sizes),
        fragmentSendSpanMs=ms(fragments[0],fragments[-1]),sampledDefers=len(rows(h,"J3_INITIAL_PACE_DEFER",serial=serial)),
        maxPacketBoundBits=max(int(r["packet_bound_bits"]) for r in fragments),reserveBits=sorted({int(r["reserve_bits"]) for r in fragments}),
        maxBufferedBits=max(int(r["buffered"]) for r in fragments),note="Wall times same physical machine; scoped diagnostic, not a product latency target. Defers are sampled, reserve not modified.")
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles",nargs="+");print(json.dumps([observe(r) for r in p.parse_args().roles],indent=2))
