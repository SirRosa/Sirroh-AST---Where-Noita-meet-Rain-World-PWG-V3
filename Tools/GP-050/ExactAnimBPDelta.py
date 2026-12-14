"""Exact, preimage-bound sandbox AnimBP delivery. Never overwrite an asset.
Build a copy/literal delta from the user's saved original; verify a candidate
byte-for-byte in memory or write a new, explicitly chosen output file.
No third-party packages, editor launch, live asset mutation or archive install.
"""
import argparse,base64,hashlib,json,zlib
from pathlib import Path
BASE="de39b9f01ed69a92954fab1b23ae660c9d27c04aeb976cf9d8d374b4fb7656aa"
TARGET="587ddae6f9b8de7634f12c4090f4b023f1d82283968aa503552083c742813e92"
LIMIT=16*1024*1024
def sha(x):return hashlib.sha256(x).hexdigest()
def require(ok,msg):
    if not ok:raise ValueError(msg)
def create(old,new):
    require(sha(old)==BASE and sha(new)==TARGET,"unexpected asset pin")
    n=64;index={}
    for i in range(0,len(old)-n+1,n):
        key=old[i:i+n]
        q=index.setdefault(key,[])
        if len(q)<4:q.append(i)
    ops=[];pos=0;literal=0
    while pos+n<=len(new):
        candidates=index.get(new[pos:pos+n],())
        best=0;where=0
        for start in candidates:
            length=n;limit=min(len(old)-start,len(new)-pos)
            while length+1024<=limit and old[start+length:start+length+1024]==new[pos+length:pos+length+1024]:length+=1024
            while length<limit and old[start+length]==new[pos+length]:length+=1
            if length>best:best,where=length,start
        if best<128:pos+=1;continue
        if literal<pos:ops.append(["data",base64.b64encode(new[literal:pos]).decode("ascii")])
        ops.append(["copy",where,best]);pos+=best;literal=pos
    if literal<len(new):ops.append(["data",base64.b64encode(new[literal:]).decode("ascii")])
    raw=json.dumps(ops,separators=(",",":")).encode()
    return dict(format="PWG-AnimBP-copy-v1",baseSHA256=BASE,targetSHA256=TARGET,baseBytes=len(old),targetBytes=len(new),
        data=base64.b64encode(zlib.compress(raw,9)).decode("ascii"))
def restore(old,patch):
    require(patch.get("format")=="PWG-AnimBP-copy-v1","format")
    require(patch.get("baseSHA256")==BASE and sha(old)==BASE and len(old)==patch.get("baseBytes"),"base mismatch")
    require(patch.get("targetSHA256")==TARGET and 0<patch["targetBytes"]<=LIMIT,"target mismatch")
    dec=zlib.decompressobj();raw=dec.decompress(base64.b64decode(patch["data"],validate=True),LIMIT+1)
    require(len(raw)<=LIMIT and dec.eof and not dec.unused_data and not dec.unconsumed_tail,"invalid compressed delta")
    ops=json.loads(raw);require(isinstance(ops,list) and len(ops)<=1000000,"invalid ops")
    out=bytearray()
    for op in ops:
        require(isinstance(op,list) and len(op)>=2,"invalid op")
        if op[0]=="copy":
            require(len(op)==3 and type(op[1]) is int and type(op[2]) is int and 0<=op[1]<len(old) and 0<op[2]<=len(old)-op[1],"copy bounds")
            out.extend(old[op[1]:op[1]+op[2]])
        elif op[0]=="data":
            require(len(op)==2,"data length");out.extend(base64.b64decode(op[1],validate=True))
        else:raise ValueError("unknown op")
        require(len(out)<=patch["targetBytes"],"output length overflow")
    require(len(out)==patch["targetBytes"] and sha(out)==TARGET,"restored target mismatch")
    return bytes(out)
def main():
    p=argparse.ArgumentParser();sub=p.add_subparsers(dest="cmd",required=True)
    b=sub.add_parser("create");b.add_argument("base");b.add_argument("target");b.add_argument("delta")
    v=sub.add_parser("verify");v.add_argument("base");v.add_argument("delta");v.add_argument("--output")
    a=p.parse_args();old=Path(a.base).read_bytes()
    if a.cmd=="create":
        new=Path(a.target).read_bytes();q=create(old,new);require(restore(old,q)==new,"roundtrip failed")
        with Path(a.delta).open("x",encoding="utf-8") as f:json.dump(q,f,indent=2);f.write("\n")
        print("EXACT_ROUNDTRIP",len(old),len(new),Path(a.delta).stat().st_size,sha(new))
    else:
        q=json.loads(Path(a.delta).read_bytes());new=restore(old,q)
        if a.output:
            with Path(a.output).open("xb") as f:f.write(new)
        print("EXACT_VERIFIED",len(new),sha(new))
if __name__=="__main__":main()
