from pathlib import Path
import hashlib,json,shutil,subprocess
r=Path('D:/0 Sirro/Reports/GP-040-A')
p=Path('D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/Runtime32.inl')
b=p.read_bytes()
def sha(b):return hashlib.sha1(f'blob {len(b)}\0'.encode()+b).hexdigest()
assert sha(b)=='5d0be7d09e260e173fcd06273979348b547de155'
ps=subprocess.check_output(['powershell','-NoProfile','-Command','Get-Process UnrealEditor,UnrealBuildTool -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Id; exit 0'],text=True).strip()
assert not ps,ps
backup=r/'CP23-preimages';backup.mkdir(exist_ok=False)
shutil.copy2(p,backup/p.name)
s=b.decode('utf-8'); nl='\r\n' if '\r\n' in s else '\n';s=s.replace('\r\n','\n')
old='''            auto* M=Pawn->FindComponentByClass<UMoverComponent>();
            const auto* NP=M?M->GetSyncState().SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
            std::optional<pwg::traversal::ActionState> Action;'''
new='''            auto* L=Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
            FMoverSyncState Presentation;
            const bool HasPresentation=L&&L->ReadPresentationSyncState(Presentation);
            const auto* NP=HasPresentation?Presentation.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
            std::optional<pwg::traversal::ActionState> Action;'''
assert s.count(old)==1;s=s.replace(old,new)
old='''            if(!Action&&!Entry.CatchVisual)continue;'''
new='''            if(NP&&NP->Frame%30==0){
                UE_LOG(LogTemp,Verbose,TEXT("GP040_CATCH_CLIENT_SOURCE player=%llu frame=%d protocol=%d valid=%d action=%d"),
                    (unsigned long long)Entry.Player,int32(NP->Frame),int32(NP->ProtocolVersion),int32(NP->Valid()),int32(Action.has_value()));
            }
            if(!Action&&!Entry.CatchVisual)continue;'''
assert s.count(old)==1;s=s.replace(old,new)
out=s.replace('\n',nl).encode();p.write_bytes(out)
print('CP23',sha(out),len(out),flush=True)
(r/'CP23-runtime-sha.txt').write_text(sha(out))
