from pathlib import Path
import hashlib,json
root=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/');out=Path(r'D:/0 Sirro/Reports/GP-040-A/CP22-prepared');out.mkdir(exist_ok=True)
def sha(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
files=['Private/Physics2D/GP020D32/Runtime32.inl','Private/Physics2D/PWGv3DynamicPlayground.cpp']
old={p:(root/p).read_bytes() for p in files}
assert sha(old[files[0]])=='136458382a88d88a6cffc3a0879d0d68ea7360e2'
s={p:b.decode().replace('\r\n','\n') for p,b in old.items()}
R,D=files
def rep(p,a,b):
 assert s[p].count(a)==1,(p,a[:80],s[p].count(a))
 s[p]=s[p].replace(a,b)
rep(R,'struct FPawn32{',r'''// Presentation-only owner, tied to the exact admitted pawn, not an
// additional simulation state/clock. Paused native montage instance only.
struct FCatchMontageConsumer {
    pwg::traversal::FNativeMontagePresentation Montage;
    uint64 Serial=0,LastFrame=0,LastSequence=0;
    bool bVisible=false;
    void Clear(){
        if(bVisible&&Montage.Release()){bVisible=false;LastFrame=0;LastSequence=0;}
    }
    void Present(APawn& Pawn,const std::optional<pwg::traversal::ActionState>& State,
        const TArray<pwg::traversal::FNativeAstCatchDefinition>& Catalogue){
        namespace T=pwg::traversal;
        if(!State||!State->ticket.active||State->suspended||!T::visible(State->clip.phase)){Clear();return;}
        const auto& A=*State;const auto& C=A.clip;
        if(bVisible&&LastFrame==C.simTick&&LastSequence==C.action)return;
        const auto* Def=Catalogue.FindByPredicate([&](const auto& X){
            const auto& Y=X.Definition;return Y.id==A.definition.id&&Y.revision==A.definition.revision&&
                Y.asset==C.asset&&Y.assetRevision==C.assetRevision&&Y.profile==A.definition.profile;
        });
        auto* M=Pawn.FindComponentByClass<UMoverComponent>();
        auto* Mesh=M?M->GetPrimaryVisualComponent<USkeletalMeshComponent>():nullptr;
        auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
        auto* Asset=Def?Def->Candidate.Montage.Get():nullptr;
        if(!Anim||!Asset){Clear();return;}
        const auto Kind=!bVisible||LastSequence!=C.action||C.simTick<=LastFrame?
            T::SampleKind::Correction:T::SampleKind::Forward;
        T::ClipUpdate Range;
        const auto Result=Montage.Publish(Anim,Asset,++Serial,C,Kind,1.f,Range);
        if(Result==T::EClipPublish::Busy)return;
        if(Result!=T::EClipPublish::Published){
            if(bVisible||LastFrame!=C.simTick)UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_VISUAL_REFUSED pawn=%s tick=%llu result=%u"),
                *GetNameSafe(&Pawn),(unsigned long long)C.simTick,unsigned(Result));
            Clear();LastFrame=C.simTick;return;
        }
        const bool New=!bVisible||LastSequence!=C.action;
        bVisible=true;LastFrame=C.simTick;LastSequence=C.action;
        if(New||C.simTick%30==0)UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_VISUAL pawn=%s role=%d tick=%llu sequence=%llu instance=%d clip=%.6f phase=%u"),
            *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),(unsigned long long)C.simTick,(unsigned long long)C.action,
            Montage.InstanceId(),C.position,unsigned(A.ticket.phase));
    }
};
struct FPawn32{''')
rep(R,'    bool CatchCaptureAttempted=false;', '''    bool CatchCaptureAttempted=false;
    TSharedPtr<FCatchMontageConsumer> CatchVisual;''')
rep(R,'    bool PumpJ3(const APWGv3SandboxGameState& GS,bool bResetProof=false){',r'''    void PresentCatchMontages(){
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchPresentation")))return;
        const bool Ready=Solver&&Clock&&JointInteractive()&&Joint&&!Joint->busy();
        for(auto& V:Pawns){
            auto* Pawn=V.Pawn.Get();
            if(!Ready||!Pawn||!J3NativeMatches(V)){if(V.CatchVisual)V.CatchVisual->Clear();continue;}
            const auto State=Solver->traversalAction(V.Key);
            if(!State&&!V.CatchVisual)continue;
            if(!V.CatchVisual)V.CatchVisual=MakeShared<FCatchMontageConsumer>();
            V.CatchVisual->Present(*Pawn,State,V.CatchCatalogue);
        }
    }
    bool PumpJ3(const APWGv3SandboxGameState& GS,bool bResetProof=false){''')
rep(R,'        bool Attempted=false;\n    };\n    std::array<FCatchCatalogueMember,2>', '''        bool Attempted=false;
        TSharedPtr<FCatchMontageConsumer> CatchVisual;
    };
    std::array<FCatchCatalogueMember,2>''')
rep(R,'    std::optional<PWGv3J3UE::FPreparedClientContract> PreparedContract;',r'''    void PresentCatchMontages(){
        if(TraversalProtocol!=9||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchPresentation")))return;
        const auto R=CurrentRoster();
        auto* PC=Owner.Get();const auto* GS=PC?PC->GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
        const auto Closure=R&&GS&&Replica&&Interactive()?Replica->TraversalClosure():nullptr;
        for(auto& Entry:TraversalCatalogue){
            APawn* Pawn=nullptr;
            if(Closure&&Entry.Attempted)for(const auto& PS:GS->PlayerArray)
                if(PS&&uint64(PS->GetPlayerId())==Entry.Player){Pawn=PS->GetPawn();break;}
            if(!Pawn){if(Entry.CatchVisual)Entry.CatchVisual->Clear();continue;}
            auto* M=Pawn->FindComponentByClass<UMoverComponent>();
            const auto* NP=M?M->GetSyncState().SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
            std::optional<pwg::traversal::ActionState> Action;
            // Presentation consumes the actual local NP presentation frame
            // (including the delayed simulated proxy), not an unrelated
            // latest authority clock or fabricated extrapolated animation.
            if(NP&&NP->ProtocolVersion==9&&NP->Epoch==Admission.Epoch&&NP->Valid()){
                auto Packet=d32::wire::decode(std::span<const uint8_t>(NP->J3Topology.GetData(),size_t(NP->J3Topology.Num())),
                    d32::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled,d32::wire::TraversalReceipt::Version1,
                    [this](const d32::wire::GeometryStamp& G,const d32::topology::Member& Member,uint64_t Tick,const d32::wire::ActionStamp& A){
                        return TraversalDependencies.resolve(G,Member,Tick,A);
                    });
                if(Packet&&Closure->matches(*Packet)&&d32::terrain::j3::matchesRoster(Packet->seed,*R,Entry.Player)&&
                   d32::terrain::j3::npSyntax(*Packet,{NP->Epoch,NP->Frame,NP->Revision,NP->GeometryRevision,NP->NativeOrigin,NP->OwnId,NP->bAuthorityBundle},
                    d32::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled)&&Packet->seed.ownPlayer==Entry.Player){
                    const auto Member=std::find_if(Packet->seed.members.begin(),Packet->seed.members.end(),[&](const auto& X){
                        return X.player==Entry.Player&&X.generation==Entry.Generation;});
                    if(Member!=Packet->seed.members.end())Action=Member->action;
                }
            }
            if(!Action&&!Entry.CatchVisual)continue;
            if(!Entry.CatchVisual)Entry.CatchVisual=MakeShared<FCatchMontageConsumer>();
            Entry.CatchVisual->Present(*Pawn,Action,Entry.Entries);
        }
    }
    std::optional<PWGv3J3UE::FPreparedClientContract> PreparedContract;''')
rep(D,'        if(!J3Client->Pump()){UE_LOG(LogGP020C,Error,TEXT("J3_CLIENT_CLOSED replica_or_membership"));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J3"));return;}','''        if(!J3Client->Pump()){UE_LOG(LogGP020C,Error,TEXT("J3_CLIENT_CLOSED replica_or_membership"));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J3"));return;}
        J3Client->PresentCatchMontages();''')
rep(D,'Physics->Publish(Sequence,BodyCount,ContactCount,Samples);\n                if(!Physics->PresentDesigned70','Physics->Publish(Sequence,BodyCount,ContactCount,Samples);\n                Physics->PresentCatchMontages();\n                if(!Physics->PresentDesigned70')
manifest={}
for p,b in old.items():
 n=s[p].replace('\n','\r\n' if b'\r\n' in b else '\n').encode()
 q=out/p;q.parent.mkdir(parents=True,exist_ok=True);q.write_bytes(n)
 manifest[p]={'before':sha(b),'after':sha(n)}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2));print(manifest)
