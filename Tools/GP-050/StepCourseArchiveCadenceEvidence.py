"""Digest-bound serialization cadence per native archive owner, not network RTT.
This measures source production and received complete archive records without
equating a native owner ID with a pawn unless separately established.
"""
import argparse, collections, datetime, hashlib, json, statistics, re
from pathlib import Path
ROW=re.compile(r"\b([a-z_]+)=([^\s]+)")
STAMP=re.compile(r"^\[([^]]+)\]")
TAG="J3H_NP_ARCHIVE "
def measure(q):
    gaps=[(b[1]-a[1]).total_seconds()*1000 for a,b in zip(q,q[1:]) if b[0]>a[0]]
    leaps=[b[0]-a[0] for a,b in zip(q,q[1:]) if b[0]>a[0]]
    def stat(xs):
        if not xs:return {"n":0}
        s=sorted(xs);return dict(n=len(s),median=round(statistics.median(s),3),p95=round(s[min(len(s)-1,int(len(s)*.95))],3),max=round(s[-1],3))
    return dict(records=len(q),advancingGapMs=stat(gaps),nativeFrameAdvance=stat(leaps),
        over100Ms=sum(x>100 for x in gaps),packedBytes=stat([x[2] for x in q]),
        regressed=sum(b[0]<a[0] for a,b in zip(q,q[1:])),repeat=sum(b[0]==a[0] for a,b in zip(q,q[1:])))
def observe(root):
    root=Path(root);receipt=json.loads((root/"result.json").read_bytes())
    if set(receipt["role"])!={"host","client"}:raise ValueError("incomplete pair")
    maps={};identities=[]
    for role in ("host","client"):
        folder=root/role/"1";attempt=json.loads((folder/"attempt.json").read_bytes());raw=(folder/"UE.log").read_bytes()
        if hashlib.sha256(raw).hexdigest()!=receipt["role"][role]["logSHA256"]:raise ValueError("digest mismatch "+role)
        if attempt["run"]!=root.parent.parent.name:raise ValueError("run mismatch")
        identities.append((attempt["run"],attempt["commit"],attempt["side"]))
        by=collections.defaultdict(list);exact=collections.Counter()
        for line in raw.decode("utf-8-sig",errors="replace").splitlines():
            if "Command Line:" in line or TAG not in line:continue
            t=STAMP.match(line)
            if not t:continue
            r=dict(ROW.findall(line.split(TAG,1)[1]))
            if r.get("loading")!=("0" if role=="host" else "1"):continue
            epoch,own,geometry,frame,rawbytes,packed,codec=(int(r[x]) for x in ("epoch","own","geometry","frame","raw","packed","codec"))
            when=datetime.datetime.strptime(t[1],"%Y.%m.%d-%H.%M.%S:%f")
            by[(epoch,own,geometry)].append((frame,when,packed))
            exact[(epoch,own,geometry,frame,rawbytes,packed,codec)]+=1
        maps[role]=(by,exact)
    if identities[0]!=identities[1]:raise ValueError("pair identity mismatch")
    host,client=maps["host"],maps["client"]
    return dict(status="OBSERVATION_ONLY",run=identities[0][0],source=identities[0][1],side=identities[0][2],
        cadence={role:{"/".join(map(str,k)):measure(q) for k,q in by.items()} for role,(by,_) in maps.items()},
        uniqueReceivedMatched=sum(k in host[1] for k in client[1]),uniqueReceived=len(client[1]),
        limitations=["Complete archive serialize/decode timestamps, not wire packet boundaries or network RTT.",
        "Native owner ID not inferred to be an actor role; matching tuples are not byte-identity attestation.",
        "Startup, idle, camera capture and CPU scheduling affect cadence. No causal inference or new acceptance."])
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("roles");print(json.dumps(observe(p.parse_args().roles),indent=2,allow_nan=False))
