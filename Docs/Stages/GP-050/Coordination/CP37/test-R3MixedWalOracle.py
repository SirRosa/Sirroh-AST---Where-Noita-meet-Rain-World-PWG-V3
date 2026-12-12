"""Offline oracle regression; actual I1K prefix, CP36 detached successor.
Not a repeated I1K runtime or CP36 production-code test. No live process.
All negative cases mutate memory copies only.
"""
import json,struct,hashlib,copy
from pathlib import Path
import R3MixedWalOracle as R
O=Path(__file__).parent
A=Path("D:/PWGT/20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-K/F5-Isolated/TerrainJournal")
B=O/"CP36-Tx5-copy-20719-26703"
original=R.load(A,4);data=R.load(B,5)
pins={
"5.record":"053b2011da345777b1454ed66ed5d62177707affa2beb97a6c7bc369b5ba620d",
"5.commit":"9af1448683570d308fd9b30bfaa4150f26e367b1813e7281767f840ec1bde13c",
"5.manifest":"b110ae794a391a0ad6bbc017e6ecb81fc80210b8b670bdc3b27ee0176fbe6f03"}
assert all(R.digest(data[k]).hex()==v for k,v in pins.items())
# These constants come from CP36 portable test source/result, NOT the
# successor record's self-declared scope. Root pin is from its pinned marker.
expected=dict(session="R3-TX5-portable-live",nativeBase=5283,localAccepted=120,
              principal=41,pawn=3,sequence=1,activation=5709,nativeOutput=5493,
              record=pins["5.record"],root=data["5.manifest"][46:78].hex(),cells=13)
archive=R.verify(original);result=R.verify(data,expected)
assert archive["aperture"]==result["aperture"]==dict(apertureCm=[-60,20],safeCenterCm=[-29,-11],airCells=list(range(-6,2)))
assert archive["records"]==result["records"][:4]
assert result["records"][-1]["removed"]==13 and result["nativeGameplayNotProven"]
print("CP37_ARCHIVE_REPLAY_PASS",json.dumps(archive["aperture"]))
print("CP37_TX5_REPLAY_PASS",json.dumps(result["records"][-1]))
negative=[]
def reject(label,d,e=expected,reason=None):
    try:R.verify(d,e)
    except R.InvalidEvidence as err:
        if reason is not None:assert reason in str(err),(label,str(err),reason)
        negative.append(dict(case=label,reason=str(err)))
    else:raise AssertionError("accepted "+label)
def alter(name,off,val=1):
    d=dict(data);raw=bytearray(d[name]);raw[off]^=val;d[name]=bytes(raw);return d
def reseal(raw):return raw[:-32]+R.digest(raw[:-32])
def with_exp(k,v):
    return dict(expected,**{k:v})
def outer_update(raw,d=None):
    d=dict(data if d is None else d)
    d["5.record"]=raw
    return d,dict(expected,record=R.digest(raw).hex())
def replace_inner(raw,mutate):
    b=bytearray(raw);size=struct.unpack_from("<I",b,8)[0];offset=12+size+4
    inner=bytearray(b[offset:-32]);mutate(inner)
    b[offset:-32]=reseal(bytes(inner));return reseal(bytes(b))
reject("missing record",{k:v for k,v in data.items() if k!="5.commit"},reason="exact evidence set")
reject("extra successor",dict(data,**{"6.record":b"x"}),reason="exact evidence set")
reject("prefix corruption",alter("3.record",80),reason="immutable prefix")
reject("outer corruption",alter("5.record",15),reason="outer boundary seal")
reject("marker corruption",alter("5.commit",14),reason="marker seal")
for key,value,reason in (
    ("session","other-live","independently observed map"),
    ("nativeBase",5284,"independently observed map"),
    ("localAccepted",121,"actual acceptance mapping"),
    ("principal",42,"actual owner scope"),("pawn",4,"actual owner scope"),("sequence",2,"actual owner scope"),
    ("activation",5710,"actual activation witness"),("nativeOutput",5494,"actual activation witness"),
    ("root","00"*32,"outer owner ACK"),("record","00"*32,"outer owner ACK"),
    ("cells",12,"actual raster count")):
    reject("wrong independent "+key,data,with_exp(key,value),reason)
# Valid inner seal but invalid outer archive witness.
outer=bytearray(data["5.record"]);outer[12+8]^=1
d,e=outer_update(reseal(bytes(outer)));reject("resealed outer only",d,e,"activation envelope seal")
outer=bytearray(data["5.record"]);size=struct.unpack_from("<I",outer,8)[0]
env=bytearray(outer[12:12+size]);env[8]^=1
outer[12:12+size]=reseal(bytes(env))
d,e=outer_update(reseal(bytes(outer)));reject("resealed forged archive identity",d,e,"archived identity")
# Internal consistency still required when both envelope seals are valid.
for label,off,why in (("domain mismatch",48,"record/payload identity"),
                       ("inner chain",144,"previous record chain"),
                       ("prior root mismatch",80,"payload prior"),
                       ("untrusted final root",112,"outer owner ACK")):
    raw=replace_inner(data["5.record"],lambda b,o=off:b.__setitem__(o,b[o]^1))
    d,e=outer_update(raw);reject(label,d,e,why)
# Modify raster entry after resealing inner/outer; independently reconstructed
# preimage/canonical disk must detect it even with forged owner record hash.
def bad_raster(inner):
    # First delta removal at payload offset 232 (header/activation/identity/prior/count).
    off=180+232+3
    inner[off]^=1
raw=replace_inner(data["5.record"],bad_raster)
d,e=outer_update(raw);reject("resealed wrong removal",d,e)
# Counterexample to merely trusting a pair of matching markers: both ledger
# markers resealed with same wrong total, while all actual cells unchanged.
d=dict(data)
for name in ("5.commit","5.manifest"):
    b=bytearray(d[name]);b[82]^=1;d[name]=reseal(bytes(b))
reject("matching forged material totals",d,reason="exact ledger accounting")
assert R.load(A,4)==original and R.load(B,5)==data
print("CP37_NEGATIVE_PASS",len(negative),json.dumps(negative))
print("CP37_NO_NATIVE_RUNTIME_TESTED")
(O/"CP37-oracle-result.json").write_text(json.dumps(dict(archive=archive,successor=result,negative=negative,scope="actual I1K archive + CP36 detached successor; offline only"),indent=2))
