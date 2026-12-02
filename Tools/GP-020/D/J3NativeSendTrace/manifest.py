# CP96 R04 diagnostic-only candidate. Never run generator in live project.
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
prior=docs/"J3-D8-CP88-NPCompactNativeManifest.json"
require(prior,"69ee200af889e3c6ce5760c60b182474747c1e30")
m=json.loads(prior.read_text(encoding="utf-8"))
g=tools/"J3AttachedNPCompactNative/manifest.py"
require(g,"20287e2ae00c6e4402ccb7855f975276f409296a")
subprocess.check_call([sys.executable,str(g),*sys.argv[1:]])
for row in m["files"]:require(Path(row["path"]),row["blob"])
def rep(a,b):
    global s
    if s.count(a)!=1:raise SystemExit(f"trace anchor mismatch {a[:100]} count={s.count(a)}")
    s=s.replace(a,b)
p=base/"PWGv3PlanarMode.cpp";require(p,"90a83e540df467ac6fa40dad92598b687a1d7d75")
s=p.read_text(encoding="utf-8")
rep('#include "HAL/PlatformTime.h"','#include "HAL/PlatformTime.h"\n#include <atomic>')
a="bool FPWGv3D32SyncState::NetSerialize(FArchive& Ar,UPackageMap* Map,bool& bOutSuccess){\n"
rep(a,a+"    // R04 observation only: before base/header/validity branches, bounded\n    // independently by archive direction. No packet data or network mutation.\n    struct FArchiveTrace {\n        FArchive& Archive;const FPWGv3D32SyncState& State;const bool& Success;\n        uint32 Serial=0;bool Enabled=false;\n        FArchiveTrace(FArchive& A,const FPWGv3D32SyncState& S,const bool& B):Archive(A),State(S),Success(B){\n            if(!APWGv3DynamicPlayground::J3AttachedRequested()||\n               !FParse::Param(FCommandLine::Get(),TEXT(\"PWGv3J3PhaseTrace\")))return;\n            static std::atomic<uint32> Save{0},Load{0},Other{0};\n            auto& Counter=A.IsSaving()?Save:(A.IsLoading()?Load:Other);\n            Serial=Counter.fetch_add(1,std::memory_order_relaxed)+1;\n            Enabled=Serial<=64||(Serial<=8192&&Serial%128==0);\n            Mark(TEXT(\"enter\"),false);\n        }\n        void Mark(const TCHAR* Phase,bool ReadSuccess) const{\n            if(!Enabled)return;\n            UE_LOG(LogPWGv3Physics2D,Display,TEXT(\"J3H_NP_TRACE phase=%s seq=%u loading=%d saving=%d protocol=%u authority=%d epoch=%d frame=%d geometry=%d own=%d bytes=%d error=%d success_known=%d success=%d pos=%lld monotonic=%.6f\"),\n                Phase,Serial,int32(Archive.IsLoading()),int32(Archive.IsSaving()),uint32(State.ProtocolVersion),\n                int32(State.bAuthorityBundle),State.Epoch,State.Frame,State.GeometryRevision,State.OwnId,\n                State.J3Topology.Num(),int32(Archive.IsError()),int32(ReadSuccess),ReadSuccess?int32(Success):0,\n                (long long)Archive.Tell(),FPlatformTime::Seconds());\n        }\n        ~FArchiveTrace(){Mark(TEXT(\"exit\"),true);}\n    } Trace(Ar,*this,bOutSuccess);\n")
rep("    Ar<<ProtocolVersion;\n","    Ar<<ProtocolVersion;\n    Trace.Mark(TEXT(\"protocol\"),false);\n")
rep("    Ar<<bAuthorityBundle<<GeometryRevision<<Epoch<<Frame<<NativeOrigin<<Revision<<OwnId<<PendingTarget<<PendingJump<<bPendingActive;\n",
    "    Ar<<bAuthorityBundle<<GeometryRevision<<Epoch<<Frame<<NativeOrigin<<Revision<<OwnId<<PendingTarget<<PendingJump<<bPendingActive;\n    Trace.Mark(TEXT(\"header\"),false);\n")
rep("    // Bounded telemetry, generated from actual contact and committed sync state.","#if PWGV3_WITH_BOX2D32\n    if(bJ3&&APWGv3DynamicPlayground::J3AttachedRequested()&&!Params.TimeStep.bIsResimulating&&\n       FParse::Param(FCommandLine::Get(),TEXT(\"PWGv3J3PhaseTrace\"))&&\n       ((D32Seed.Frame>0&&D32Seed.Frame<=64)||(!D32Prior&&D32Seed.Frame>0)||Params.TimeStep.ServerFrame%60==0)){\n        const auto* Actual=Out.SyncState.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();\n        FString Types;for(const auto& Item:Out.SyncState.SyncStateCollection.GetDataArray()){\n            if(!Types.IsEmpty())Types+=TEXT(\",\");\n            Types+=Item&&Item->GetScriptStruct()?Item->GetScriptStruct()->GetName():FString(TEXT(\"null\"));\n        }\n        const auto* Pawn=Cast<APawn>(M->GetOwner());const auto* PS=Pawn?Pawn->GetPlayerState():nullptr;\n        UE_LOG(LogPWGv3Physics2D,Display,TEXT(\"J3H_NP_OUTPUT player=%d role=%d native=%d prior=%d count=%d types=%s seed=%d protocol=%d epoch=%d frame=%d own=%d raw=%d authority=%d\"),\n            PS?PS->GetPlayerId():INDEX_NONE,int32(M->GetOwner()->GetLocalRole()),Params.TimeStep.ServerFrame,int32(D32Prior!=nullptr),\n            Out.SyncState.SyncStateCollection.GetDataArray().Num(),*Types,int32(Actual!=nullptr),Actual?int32(Actual->ProtocolVersion):INDEX_NONE,\n            Actual?Actual->Epoch:INDEX_NONE,Actual?Actual->Frame:INDEX_NONE,Actual?Actual->OwnId:INDEX_NONE,\n            Actual?Actual->J3Topology.Num():INDEX_NONE,Actual?int32(Actual->bAuthorityBundle):INDEX_NONE);\n    }\n#endif\n"+"    // Bounded telemetry, generated from actual contact and committed sync state.")
p.write_bytes(s.encode("utf-8"))
p=base/"PWGv3DynamicPlayground.h";require(p,"0a9f591a4a96e466514a0633d82ba0d3b747937f")
s=p.read_text(encoding="utf-8")
rep("    int32 D32ClosedReadyEpoch=INDEX_NONE;","    int32 D32ClosedReadyEpoch=INDEX_NONE;\n    int32 J3SendTraceSamples=0; double J3SendTraceNext=0.;")
p.write_bytes(s.encode("utf-8"))
p=base/"PWGv3DynamicPlayground.cpp";require(p,"adfbd7ebb083d74ee08e92e72091fd84a78e8d76")
s=p.read_text(encoding="utf-8")
a="void APWGv3DynamicPlayground::Tick(float Dt){\n    Super::Tick(Dt);\n#if PWGV3_WITH_BOX2D32\n"
rep(a,a+"    // Read-only independent GT observation, not an actual replication send\n    // receipt. Only explicit attached trace; bounded 160 samples/world.\n    if(bActive&&J3AttachedRequested()&&IsInGameThread()&&FParse::Param(FCommandLine::Get(),TEXT(\"PWGv3J3PhaseTrace\"))&&\n       J3SendTraceSamples<160&&FPlatformTime::Seconds()>=J3SendTraceNext){\n        const double Now=FPlatformTime::Seconds();J3SendTraceNext=Now+.25;++J3SendTraceSamples;\n        const auto* NP=GetWorld()->GetSubsystem<UNetworkPredictionWorldManager>();\n        const auto* Net=GetWorld()->GetNetDriver();\n        const auto* T=NP?&NP->GetFixedTickState():nullptr;\n        UE_LOG(LogGP020C,Display,TEXT(\"J3H_NP_TICK sample=%d authority=%d active=%d sequence=%d pending=%d offset=%d confirmed=%d latest_ap=%d latest_sp=%d in_total=%lld out_total=%lld monotonic=%.6f\"),\n            J3SendTraceSamples,int32(HasAuthority()),int32(bActive),Sequence,T?T->PendingFrame:INDEX_NONE,T?T->Offset:INDEX_NONE,\n            T?T->ConfirmedFrame:INDEX_NONE,T?T->Interpolation.LatestRecvFrameAP:INDEX_NONE,T?T->Interpolation.LatestRecvFrameSP:INDEX_NONE,\n            Net?(long long)Net->InTotalBytes:-1LL,Net?(long long)Net->OutTotalBytes:-1LL,Now);\n        if(const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>())for(const auto& PS:GS->PlayerArray){\n            const auto* Pawn=PS?PS->GetPawn():nullptr;if(!Pawn)continue;\n            const auto* M=Pawn->FindComponentByClass<UMoverComponent>();\n            auto* L=Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();\n            auto Observe=[&](const TCHAR* Kind,const FMoverSyncState& Sync){\n                const auto* Seed=Sync.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();\n                FString Types;for(const auto& Item:Sync.SyncStateCollection.GetDataArray()){\n                    if(!Types.IsEmpty())Types+=TEXT(\",\");\n                    Types+=Item&&Item->GetScriptStruct()?Item->GetScriptStruct()->GetName():FString(TEXT(\"null\"));\n                }\n                UE_LOG(LogGP020C,Display,TEXT(\"J3H_NP_VIEW sample=%d role=%d remote=%d player=%d kind=%s view=%d last=%d count=%d types=%s seed=%d protocol=%d epoch=%d frame=%d own=%d raw=%d\"),\n                    J3SendTraceSamples,int32(Pawn->GetLocalRole()),int32(Pawn->GetRemoteRole()),PS->GetPlayerId(),Kind,\n                    L?L->GetCurrentSimFrame():INDEX_NONE,M?M->GetLastTimeStep().ServerFrame:INDEX_NONE,\n                    Sync.SyncStateCollection.GetDataArray().Num(),*Types,int32(Seed!=nullptr),\n                    Seed?int32(Seed->ProtocolVersion):INDEX_NONE,Seed?Seed->Epoch:INDEX_NONE,Seed?Seed->Frame:INDEX_NONE,\n                    Seed?Seed->OwnId:INDEX_NONE,Seed?Seed->J3Topology.Num():INDEX_NONE);\n            };\n            if(M)Observe(TEXT(\"cached\"),M->GetSyncState());\n            FMoverSyncState Pending,Presentation;\n            if(L){\n                if(L->ReadPendingSyncState(Pending))Observe(TEXT(\"pending\"),Pending);\n                if(L->ReadPresentationSyncState(Presentation))Observe(TEXT(\"presentation\"),Presentation);\n                if(J3SendTraceSamples<=2){\n                    for(TFieldIterator<FProperty> It(L->GetClass());It;++It)if(It->HasAnyPropertyFlags(CPF_Net))\n                        UE_LOG(LogGP020C,Display,TEXT(\"J3H_NP_REP_PROPERTY player=%d role=%d property=%s type=%s\"),\n                            PS->GetPlayerId(),int32(Pawn->GetLocalRole()),*It->GetName(),*It->GetCPPType());\n                }\n            }\n        }\n    }\n")
p.write_bytes(s.encode("utf-8"))
rows=[]
for row in m["files"]:
    x=dict(row);x["blob"]=git("hash-object",Path(x["path"]));rows.append(x)
before={x["path"]:x for x in m["files"]}
delta={x["path"] for x in rows if x!=before.get(x["path"])}
allow={(base/n).as_posix() for n in ["PWGv3PlanarMode.cpp","PWGv3DynamicPlayground.cpp","PWGv3DynamicPlayground.h"]}
if len(rows)!=83 or delta!=allow:raise SystemExit(f"CP96 delta {delta^allow}")
expected={x["path"] for x in rows if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
added={x["path"] for x in rows if x["cp69Preimage"]=="ABSENT"}
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!=added:raise SystemExit(f"unexpected plugin changes {tracked^expected} {untracked^added}")
for row in rows:print("CP96_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP96_MANIFEST_READY files=83 delta=3 unchanged_vs_R03=80 trace_only=1")
