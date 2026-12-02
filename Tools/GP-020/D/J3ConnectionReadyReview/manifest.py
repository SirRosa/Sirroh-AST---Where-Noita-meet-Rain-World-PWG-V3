# CP99 conditional R04 observation extension. Generation only, never live.
# Do NOT queue/stage until actual R04 outcome and owner review.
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
prior=docs/"J3-D9-CP96-SendTraceManifest.json"
require(prior,"a144e12510db5ee06612fcb4192e70e46f96c1f7")
m=json.loads(prior.read_text(encoding="utf-8"))
g=tools/"J3NativeSendTrace/manifest.py"
require(g,"97785105f12210cff06e7d1a1cb5d2c587574a7d")
subprocess.check_call([sys.executable,str(g),*sys.argv[1:]])
for row in m["files"]:require(Path(row["path"]),row["blob"])
p=base/"PWGv3DynamicPlayground.cpp";require(p,"bf28e12b9bce00b03d110cad1faf790b61fc8f3a")
s=p.read_text(encoding="utf-8")
def rep(a,b):
    global s
    if s.count(a)!=1:raise SystemExit(f"CP99 anchor mismatch {a[:100]} count={s.count(a)}")
    s=s.replace(a,b)
rep('#include "HAL/PlatformTime.h"','#include "HAL/PlatformTime.h"\n#include "Engine/NetConnection.h"\n#include "NetworkPredictionReplicationProxy.h"')
a='        if(const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>())for(const auto& PS:GS->PlayerArray){\n'
rep(a,'''        // CP99 read-only readiness observation, const overload only.
        // No debt mutation, force update or serializer invocation.
        const bool bTraceAuthority=HasAuthority();
        const int32 ConnCount=Net?(bTraceAuthority?Net->ClientConnections.Num():(Net->ServerConnection?1:0)):0;
        const UNetConnection* Conn=nullptr;
        if(Net&&ConnCount==1)Conn=bTraceAuthority?Net->ClientConnections[0].Get():Net->ServerConnection.Get();
        UE_LOG(LogGP020C,Display,TEXT("J3H_NP_CONN sample=%d authority=%d count=%d present=%d state=%d ready=%d queued_bits=%lld send_buffer_bits=%lld net_speed=%d"),
            J3SendTraceSamples,int32(bTraceAuthority),ConnCount,int32(Conn!=nullptr),
            Conn?int32(Conn->GetConnectionState()):INDEX_NONE,Conn?int32(Conn->IsNetReady()):INDEX_NONE,
            Conn?(long long)Conn->QueuedBits:-1LL,Conn?(long long)Conn->SendBuffer.GetNumBits():-1LL,
            Conn?Conn->CurrentNetSpeed:INDEX_NONE);
'''+a)
a='            if(L){\n                if(L->ReadPendingSyncState(Pending))Observe(TEXT("pending"),Pending);'
rep(a,'''            if(L){
                // Exact reflected UPROPERTY instance, not private offsets
                // or protected getter; cached frame is NOT actual NetSend.
                auto ObserveProxy=[&](const TCHAR* Kind,const TCHAR* Name){
                    const FStructProperty* Prop=FindFProperty<FStructProperty>(L->GetClass(),FName(Name));
                    const bool bTyped=Prop&&Prop->HasAnyPropertyFlags(CPF_Net)&&Prop->Struct==FReplicationProxy::StaticStruct();
                    const auto* Proxy=bTyped?Prop->ContainerPtrToValuePtr<FReplicationProxy>(L):nullptr;
                    UE_LOG(LogGP020C,Display,TEXT("J3H_NP_PROXY sample=%d player=%d role=%d remote=%d kind=%s typed=%d present=%d cached=%d callback=%d sim_proxy=%d"),
                        J3SendTraceSamples,PS->GetPlayerId(),int32(Pawn->GetLocalRole()),int32(Pawn->GetRemoteRole()),Kind,
                        int32(bTyped),int32(Proxy!=nullptr),Proxy?Proxy->GetCachedPendingFrame():INDEX_NONE,
                        Proxy?int32(bool(Proxy->NetSerializeFunc)):INDEX_NONE,Proxy?int32(Proxy->NetSimProxy!=nullptr):INDEX_NONE);
                };
                ObserveProxy(TEXT("ap"),TEXT("ReplicationProxy_Autonomous"));
                ObserveProxy(TEXT("sp"),TEXT("ReplicationProxy_Simulated"));
                if(L->ReadPendingSyncState(Pending))Observe(TEXT("pending"),Pending);''')
p.write_bytes(s.encode("utf-8"))
rows=[]
for row in m["files"]:
    x=dict(row);x["blob"]=git("hash-object",Path(x["path"]));rows.append(x)
before={x["path"]:x for x in m["files"]}
delta={x["path"] for x in rows if x!=before.get(x["path"])}
if len(rows)!=83 or delta!={p.as_posix()}:raise SystemExit(f"CP99 delta {delta}")
expected={x["path"] for x in rows if x["cp69Preimage"]!="ABSENT" and x["blob"]!=x["cp69Preimage"]}
added={x["path"] for x in rows if x["cp69Preimage"]=="ABSENT"}
tracked=set(git("diff","--name-only","--","Plugins").splitlines())
untracked=set(git("ls-files","--others","--exclude-standard","--","Plugins").splitlines())
if tracked!=expected or untracked!=added:raise SystemExit(f"unexpected plugin changes {tracked^expected} {untracked^added}")
for row in rows:print("CP99_ROW "+json.dumps(row,separators=(",",":"),sort_keys=True))
print("CP99_MANIFEST_READY files=83 delta=1 unchanged_vs_R04=82 trace_only=1")
