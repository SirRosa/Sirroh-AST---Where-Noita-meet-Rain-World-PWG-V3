# CP88 / R03: exact R02 native closure plus NP5-only lossless packing.
# Hypothesis-driven targeted transport repair; never run in live project.
from pathlib import Path
import json,subprocess,sys
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
docs=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
def git(*args):
    return subprocess.check_output(["git",*map(str,args)],text=True).strip()
def require(p,expected):
    got=git("hash-object",p)
    if got!=expected:raise SystemExit(f"pin mismatch {p} {got} {expected}")
def rep(s,a,b):
    if s.count(a)!=1:raise SystemExit(f"anchor mismatch {a[:160]} ({s.count(a)})")
    return s.replace(a,b)
prior=docs/"J3-D8-CP85-AttachedNativeRepairManifest.json"
require(prior,"38ccb4ff60301d338bfa0e8578fc80417adfa4ed")
m=json.loads(prior.read_text(encoding="utf-8"))
require(tools/"J3AttachedNativeRepair/manifest.py","5c74d8da8cbb8ee9df3d4c1ac59df759fb9a6b7c")
subprocess.check_call([sys.executable,str(tools/"J3AttachedNativeRepair/manifest.py"),*sys.argv[1:]])
# All 82 R02 generated outputs must be byte-exact before changing anything.
for row in m["files"]:require(Path(row["path"]),row["blob"])
header=tools/"J3AttachedNPCompactReview/NPCompact32.h"
require(header,"f0a72542534cc727e2bba8adc1618ec00ffe1e11")
new=base/"GP020Terrain/J3NPCompact32.h"
if new.exists():raise SystemExit("new NP compact header already exists")
new.write_bytes(header.read_bytes())
p=base/"GP020Terrain/J3AttachedAgreement32.h"
require(p,"2a01f4c4cec9552febed0c431dba9fbc649deb5d")
t=p.read_text(encoding="utf-8")
# Exact agreement now binds archive codec revision. Mixed R02/R03 peers
# must disagree BEFORE ready; no fallback to raw NP5 or legacy v3.
t=rep(t,'std::string("PWG-J3-ATTACHED-ADMISSION-V1")','std::string("PWG-J3-ATTACHED-ADMISSION-V1-NPCOMPACT-1")')
p.write_bytes(t.encode("utf-8"))
p=base/"PWGv3PlanarMode.cpp"
require(p,"2af49593081fd79a99c55e0aecd13cb7332109db")
t=p.read_text(encoding="utf-8")
t=rep(t,'#include "Physics2D/GP020Terrain/J3FixedProfile32.h"','#include "Physics2D/GP020Terrain/J3FixedProfile32.h"\n#include "Physics2D/GP020Terrain/J3NPCompact32.h"')
old="""    if(ProtocolVersion==3||ProtocolVersion==5){
#if PWGV3_WITH_BOX2D32
        const auto Profile=d32::terrain::j3::npProfile(ProtocolVersion);"""
new_block="""    // R03: NP5 archive framing only. J3Topology always contains the same
    // canonical full packet; validation, cutover, authority and correction
    // continue to consume exact uncompressed bytes. Legacy NP3 below is
    // byte-identical and does not execute this branch.
    if(ProtocolVersion==5){
#if PWGV3_WITH_BOX2D32
        namespace Compact=d32::terrain::j3::npcompact;
        auto Refuse=[&](const TCHAR* Stage){
            bOutSuccess=false;
            UE_LOG(LogPWGv3Physics2D,Warning,TEXT("J3H_NP_SERIALIZE_REFUSED stage=%s loading=%d epoch=%d frame=%d own=%d ar_error=%d"),
                Stage,int32(Ar.IsLoading()),Epoch,Frame,OwnId,int32(Ar.IsError()));
            return false;
        };
        if(!APWGv3DynamicPlayground::J3AttachedRequested()||
           Ar.IsLoading()==Ar.IsSaving())return Refuse(TEXT("mode"));
        uint8 Codec=Compact::Version;uint16 RawBytes=0,PackedBytes=0;
        d32::wire::Bytes Encoded;
        if(Ar.IsSaving()){
            if(!Valid())return Refuse(TEXT("save_valid"));
            auto P=Compact::pack(std::span<const uint8_t>(J3Topology.GetData(),size_t(J3Topology.Num())));
            if(!P||P->size()>65535||J3Topology.Num()>65535)return Refuse(TEXT("pack"));
            RawBytes=uint16(J3Topology.Num());PackedBytes=uint16(P->size());Encoded=std::move(*P);
        }
        Ar<<Codec<<RawBytes<<PackedBytes;
        if(Ar.IsError()||Codec!=Compact::Version||RawBytes<d32::wire::HeaderBytes||
           RawBytes>Compact::rawCap()||!PackedBytes||PackedBytes>Compact::encodedCap()||
           size_t(PackedBytes)>size_t(RawBytes)+(size_t(RawBytes)+127)/128)return Refuse(TEXT("header"));
        if(Ar.IsLoading())Encoded.resize(PackedBytes);
        Ar.Serialize(Encoded.data(),PackedBytes);
        if(Ar.IsError())return Refuse(TEXT("archive_payload"));
        if(Ar.IsLoading()){
            auto Raw=Compact::unpack(Encoded,RawBytes);
            if(!Raw||!d32::terrain::j3::npSyntax(*Raw,ProtocolVersion,
               {Epoch,Frame,Revision,GeometryRevision,NativeOrigin,OwnId,bAuthorityBundle}))return Refuse(TEXT("unpack_or_stamp"));
            Bodies.Reset();J3Topology.Reset();J3Topology.Append(Raw->data(),int32(Raw->size()));
        }
        if(!Valid())return Refuse(TEXT("final_valid"));
        bOutSuccess=true;
        if(bAuthorityBundle&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3PhaseTrace"))){
            UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3H_NP_ARCHIVE loading=%d epoch=%d frame=%d geometry=%d own=%d raw=%d packed=%d codec=%d"),
                int32(Ar.IsLoading()),Epoch,Frame,GeometryRevision,OwnId,int32(RawBytes),int32(PackedBytes),int32(Codec));
            if(Ar.IsLoading())UE_LOG(LogPWGv3Physics2D,Display,TEXT("J3_NP_DESERIALIZED epoch=%d frame=%d geometry=%d own=%d bytes=%d"),
                Epoch,Frame,GeometryRevision,OwnId,int32(RawBytes));
        }
        return true;
#else
        bOutSuccess=false;return false;
#endif
    }
    if(ProtocolVersion==3){
#if PWGV3_WITH_BOX2D32
        const auto Profile=d32::terrain::j3::npProfile(ProtocolVersion);"""
t=rep(t,old,new_block)
p.write_bytes(t.encode("utf-8"))
rows=[]
for row in m["files"]:
    x=dict(row);x["blob"]=git("hash-object",Path(x["path"]));rows.append(x)
rows.append({"path":new.as_posix(),"baselineGitBlob":"ABSENT","cp69Preimage":"ABSENT","blob":git("hash-object",new)})
rows.sort(key=lambda r:r["path"])
before={x["path"]:x for x in m["files"]}
delta={x["path"] for x in rows if x!=before.get(x["path"])}
allowed={(base/"PWGv3PlanarMode.cpp").as_posix(),(base/"GP020Terrain/J3AttachedAgreement32.h").as_posix(),new.as_posix()}
if len(rows)!=83 or delta!=allowed:raise SystemExit(f"R03 delta {delta^allowed}")
expected={x["path"] for x in rows if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
added={x["path"] for x in rows if x["cp69Preimage"]=="ABSENT"}
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!=added:raise SystemExit(f"unexpected plugin changes {tracked^expected} {untracked^added}")
for row in rows:print("CP88_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP88_MANIFEST_READY files=83 delta=3 unchanged_vs_R02=80")
