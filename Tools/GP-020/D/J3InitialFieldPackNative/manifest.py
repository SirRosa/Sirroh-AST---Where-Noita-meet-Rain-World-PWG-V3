# CP102 candidate: existing field packing only, attached tx1 negotiated.
# Run in disposable checkout. No live staging or native activation.
from pathlib import Path
import subprocess,sys,json
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain")
docs=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def require(p,expected):
    got=git("hash-object",p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
g=tools/"J3ConnectionReadyReview/manifest.py"
require(g,"a3e0a67ffef2b1f9bb3f899bece215be2f5440b2")
m=docs/"J3-D9-CP99-ConnectionReadyManifest.json"
require(m,"206eb7d2e31755d572d409ad9b156ba435e1c634")
subprocess.check_call([sys.executable,str(g),*sys.argv[1:]])
rows=json.loads(m.read_text(encoding="utf-8"))["files"]
if len(rows)!=83:raise SystemExit("manifest row count")
for row in rows:require(Path(row["path"]),row["blob"])
def rep(a,b):
    global s
    if s.count(a)!=1:raise SystemExit(f"CP102 anchor mismatch {a[:100]} count={s.count(a)}")
    s=s.replace(a,b)
p=base/"J3RepairPacking32.h";require(p,"b5c6e4f3abb5712d7f938302d45c18ac7015f068")
s=p.read_text(encoding="utf-8")
rep("// D-owned lossless outer transport for repair snapshots only.","// D-owned lossless outer transport for repair snapshots and negotiated attached tx1.")
a="inline constexpr std::array<uint8_t,4> RepairMagic"
rep(a,'''// Only fixed admitted attached initial snapshot additionally uses the
// existing packed envelope. Legacy tx1 and all deltas stay byte-identical.
inline constexpr bool fieldPackingAllowed(bool snapshot,uint64_t tx,bool attached)noexcept{
    return snapshot&&(tx>1||(tx==1&&attached));
}
'''+a)
p.write_bytes(s.encode("utf-8"))
p=base/"J3AttachedAgreement32.h";require(p,"3e35438bc345dcf7d6a9d54b99411b506408e83e")
s=p.read_text(encoding="utf-8")
# Exact old digest function extracted only for portable mixed-version test.
start=s.index("inline std::optional<AttachedAgreement> attachedAgreement(")
end=s.index("// Used BEFORE constructing FReplica",start)
old=s[start:end]
if old.count("attachedAgreement(")!=1:raise SystemExit("old agreement function anchor")
out=Path(sys.argv[1])/"generated"/"CP102PriorAgreement.h"
out.parent.mkdir(parents=True,exist_ok=True)
out.write_bytes(('#pragma once\n#include "J3AttachedAgreement32.h"\nnamespace d32::terrain::j3 {\n'+old.replace("attachedAgreement(","priorAttachedAgreement(")+"\n}\n").encode("utf-8"))
rep("PWG-J3-ATTACHED-ADMISSION-V1-NPCOMPACT-1","PWG-J3-ATTACHED-ADMISSION-V1-NPCOMPACT-1-INITIALFIELD-1")
p.write_bytes(s.encode("utf-8"))
p=base/"J3AuthorityUE.h";require(p,"0c435a69014a2957559b2b6b36a68438b7d4e0ef")
s=p.read_text(encoding="utf-8")
rep("            auto packed=d32::terrain::j3::packRepairField(*bytes,repair);",'''            const bool attached=Profile==d32::wire::Profile::Attached;
            const bool initialPacked=kind==Kind::Snapshot&&id.nextTx==1&&attached;
            auto packed=d32::terrain::j3::packRepairField(*bytes,
                d32::terrain::j3::fieldPackingAllowed(kind==Kind::Snapshot,id.nextTx,attached));''')
a='            if(repair)UE_LOG(LogTemp,Display,TEXT("J3_REPAIR_PACK tx=%lld raw=%d wire=%d"),int64(id.nextTx),int32(rawSize),int32(Payload.size()));'
rep(a,a+'''
            if(initialPacked)UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_FIELD_PACK tx=%lld raw=%d packed=%d envelope=%d"),int64(id.nextTx),int32(rawSize),int32(Payload.size()),int32(d32::terrain::j3::hasFieldMagic(Payload,d32::terrain::j3::RepairMagic)));''')
p.write_bytes(s.encode("utf-8"))
p=base/"J3ReplicaUE.h";require(p,"e781afa28a6d99229e2289657eeb358964fd523d")
s=p.read_text(encoding="utf-8")
rep("        payload=C::unpackRepairField(std::move(*payload),bSnapshot&&Header.id.transaction>1);",
    "        payload=C::unpackRepairField(std::move(*payload),C::fieldPackingAllowed(bSnapshot,Header.id.transaction,Contract.profile()==d32::wire::Profile::Attached));")
rep("        // Only a repair snapshot may use the packed envelope, not a delta.",
    "        // Only negotiated initial attached or repair snapshots may be packed, never a delta.")
a='        if(packed)UE_LOG(LogTemp,Display,TEXT("J3_REPAIR_UNPACK tx=%lld wire=%d raw=%d"),int64(Header.id.transaction),int32(wireSize),int32(payload->size()));'
rep(a,'''        if(packed&&Header.id.transaction==1)UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_FIELD_UNPACK tx=%lld packed=%d raw=%d"),int64(Header.id.transaction),int32(wireSize),int32(payload->size()));
        else if(packed)UE_LOG(LogTemp,Display,TEXT("J3_REPAIR_UNPACK tx=%lld wire=%d raw=%d"),int64(Header.id.transaction),int32(wireSize),int32(payload->size()));''')
p.write_bytes(s.encode("utf-8"))
final=[]
for row in rows:
    x=dict(row);x["blob"]=git("hash-object",Path(x["path"]));final.append(x)
before={x["path"]:x for x in rows}
delta={x["path"] for x in final if x!=before.get(x["path"])}
allow={(base/n).as_posix() for n in ["J3RepairPacking32.h","J3AttachedAgreement32.h","J3AuthorityUE.h","J3ReplicaUE.h"]}
if delta!=allow:raise SystemExit(f"CP102 delta {delta^allow}")
expected={x["path"] for x in final if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
added={x["path"] for x in final if x["cp69Preimage"]=="ABSENT"}
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!=added:raise SystemExit(f"unexpected plugin changes {tracked^expected} {untracked^added}")
for row in final:print("CP102_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP102_MANIFEST_READY files=83 delta=4 unchanged_vs_R05=79")
