# CP85 / CP82 R02: exact native compile fixes reported by B018.
# Only disposable source generation. Do not mix CP84 or other experiments.
from pathlib import Path
import subprocess,sys
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
def rep(s,a,b):
    if s.count(a)!=1:raise SystemExit(f"anchor mismatch: {a[:160]}")
    return s.replace(a,b)
p=tools/"J3AttachedNativePilot/prepare.py"
if subprocess.check_output(["git","hash-object",str(p)],text=True).strip()!="4abf91828e80232522d0c52ff3bed9db6646c2ee":raise SystemExit("CP82 source pin")
subprocess.check_call([sys.executable,str(p),*sys.argv[1:]])
# C4456: do not shadow InstalledSerial alias S in the client Pump method.
p=base/"GP020D32/Runtime32.inl";s=p.read_text(encoding="utf-8")
old="""            const auto& S=Packet->seed;const auto& A=Replica->ProfileContract().attached();
            if(!A||!HPresentation->Publish(S,{S.epoch,S.frame,S.revision,S.geometryRevision,S.originId,A->group.id,A->binding.generation,A->semanticFeature,S.ownPlayer,S.nativeOrigin},d32::topology::Assembly::HybridPendulum))return false;
            if(!HLastPresented||S.frame>=HLastPresented+15){
                HLastPresented=S.frame;
                UE_LOG(LogGP020C,Display,TEXT("J3H_CLIENT_PRESENT frame=%llu group=%llu"),(unsigned long long)S.frame,(unsigned long long)A->group.id);
            }"""
new="""            const auto& ReceiptSeed=Packet->seed;const auto& A=Replica->ProfileContract().attached();
            if(!A||!HPresentation->Publish(ReceiptSeed,{ReceiptSeed.epoch,ReceiptSeed.frame,ReceiptSeed.revision,ReceiptSeed.geometryRevision,ReceiptSeed.originId,A->group.id,A->binding.generation,A->semanticFeature,ReceiptSeed.ownPlayer,ReceiptSeed.nativeOrigin},d32::topology::Assembly::HybridPendulum))return false;
            if(!HLastPresented||ReceiptSeed.frame>=HLastPresented+15){
                HLastPresented=ReceiptSeed.frame;
                UE_LOG(LogGP020C,Display,TEXT("J3H_CLIENT_PRESENT frame=%llu group=%llu"),(unsigned long long)ReceiptSeed.frame,(unsigned long long)A->group.id);
            }"""
s=rep(s,old,new);p.write_bytes(s.encode("utf-8"))
# UBT IWYU requires matching .h first. Header already includes CoreMinimal
# and has its own compile guard; no new component or runtime behavior.
p=base/"GP020HybridPendulum/GP020HybridPendulumPresentation.cpp";s=p.read_text(encoding="utf-8")
old='#include "CoreMinimal.h"\n#if PWGV3_WITH_BOX2D32\n#include "GP020HybridPendulumPresentation.h"'
new='#include "GP020HybridPendulumPresentation.h"\n#if PWGV3_WITH_BOX2D32'
if not s.startswith(old):raise SystemExit("H include preimage mismatch")
s=rep(s,old,new);p.write_bytes(s.encode("utf-8"))
print("CP85_EXACT_TWO_NATIVE_REPAIRS_READY")
