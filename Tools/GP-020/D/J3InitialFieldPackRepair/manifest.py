# CP105 R07: fix only actual B040 C2181 logging macro scope.
# Exact R06 payload/solver/admission contract unchanged.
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
g=tools/"J3InitialFieldPackNative/manifest.py"
require(g,"94f19a34699b0f49819e65879fc148e65f950378")
m=docs/"J3-D9-CP102-InitialFieldPackManifest.json"
require(m,"7fc01e01ea575e78343f165498e95664a9d13094")
subprocess.check_call([sys.executable,str(g),*sys.argv[1:]])
rows=json.loads(m.read_text(encoding="utf-8"))["files"]
if len(rows)!=83:raise SystemExit("manifest row count")
for row in rows:require(Path(row["path"]),row["blob"])
p=base/"J3ReplicaUE.h";require(p,"f6118ce3610c6e7c23b037efd518e2d9d1c4df59")
s=p.read_text(encoding="utf-8")
old='''        if(packed&&Header.id.transaction==1)UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_FIELD_UNPACK tx=%lld packed=%d raw=%d"),int64(Header.id.transaction),int32(wireSize),int32(payload->size()));
        else if(packed)UE_LOG(LogTemp,Display,TEXT("J3_REPAIR_UNPACK tx=%lld wire=%d raw=%d"),int64(Header.id.transaction),int32(wireSize),int32(payload->size()));'''
new='''        if(packed&&Header.id.transaction==1){
            UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_FIELD_UNPACK tx=%lld packed=%d raw=%d"),int64(Header.id.transaction),int32(wireSize),int32(payload->size()));
        }else if(packed){
            UE_LOG(LogTemp,Display,TEXT("J3_REPAIR_UNPACK tx=%lld wire=%d raw=%d"),int64(Header.id.transaction),int32(wireSize),int32(payload->size()));
        }'''
if s.count(old)!=1:raise SystemExit("B040 exact macro scope anchor")
# Extract exact corrected statement for portable compound-macro regression.
out=Path(sys.argv[1])/"generated"/"CP105LogArms.inl"
out.write_bytes(new.encode("utf-8"))
s=s.replace(old,new)
if s.replace(new,old).count(old)!=1:raise SystemExit("unexpected delta")
p.write_bytes(s.encode("utf-8"))
final=[]
for row in rows:
    x=dict(row);x["blob"]=git("hash-object",Path(x["path"]));final.append(x)
before={x["path"]:x for x in rows}
delta={x["path"] for x in final if x!=before.get(x["path"])}
if delta!={p.as_posix()}:raise SystemExit(f"CP105 delta {delta}")
expected={x["path"] for x in final if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
added={x["path"] for x in final if x["cp69Preimage"]=="ABSENT"}
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!=added:raise SystemExit(f"unexpected plugin changes {tracked^expected} {untracked^added}")
for row in final:print("CP105_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP105_MANIFEST_READY files=83 delta=1 unchanged_vs_R06=82")
