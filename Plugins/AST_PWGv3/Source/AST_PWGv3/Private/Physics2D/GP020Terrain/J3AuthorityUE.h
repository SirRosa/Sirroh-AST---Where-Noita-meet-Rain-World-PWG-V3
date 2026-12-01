// Server-side owner-channel transfer, fixed single remote player J3 pilot.
// The canonical field and the common NP clock stay in JointRuntime.
#pragma once
#include "J3FieldFraming32.h"
#include "WorldField/J3FieldWireA.h"
#include "PWGv3SandboxGameMode.h"
namespace PWGv3J3UE {
class FAuthorityPeer final {
    using Codec=pwg::field::a2::J3FieldCodec;
    using Kind=pwg::field::a2::j3wire::Kind;
    using Clock=std::chrono::steady_clock;
    const FPWGv3J3Admission Admission;
    TWeakObjectPtr<APWGv3SandboxController> Owner;
    std::vector<uint8_t> Payload;
    pwg::j1::Digest Digest{};
    int64 Serial=0,SentTx=0,AckedTx=0;
    uint16 Next=0,Count=0;
    bool bReady=false,bAdmissionSent=false,bWaitingPart=false,bSnapshot=true;
    uint8 Retries=0;
    Clock::time_point Deadline{};
    const FPWGv3J3Member& Member()const{return Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;}
    bool Owns(const APWGv3SandboxController& PC)const{
        const auto* PS=PC.GetPlayerState<APWGv3SandboxPlayerState>();
        return Owner.Get()==&PC&&PC.HasAuthority()&&!PC.IsLocalController()&&PC.GetNetMode()==NM_ListenServer&&
            PS&&PS->GetPlayerId()==Admission.Recipient&&PS->PawnEpoch==Member().Generation&&!PS->ConnectionId.IsEmpty()&&
            PC.GetPawn()&&PC.GetPawn()==PS->GetPawn()&&PC.GetPawn()->GetController()==&PC;
    }
    void ClearTransfer(){Payload.clear();SentTx=0;Next=Count=0;bWaitingPart=false;}
public:
    FAuthorityPeer(APWGv3SandboxController& PC,FPWGv3J3Admission A):Admission(std::move(A)),Owner(&PC){
        if(!Admission.Valid()||!Owns(PC))throw std::invalid_argument("J3 owner admission");
    }
    bool Matches(const APWGv3SandboxController& PC,const FPWGv3J3Admission& A)const{return Owns(PC)&&A==Admission;}
    bool Installed(uint64_t Tx)const noexcept{return bReady&&AckedTx>0&&uint64_t(AckedTx)==Tx&&!SentTx;}
    bool Ready(APWGv3SandboxController& PC,int32 Epoch){
        if(!Owns(PC)||!bAdmissionSent||Epoch!=Admission.Epoch)return false;
        bReady=true;return true;
    }
    bool AckPart(APWGv3SandboxController& PC,int64 S,uint16 I){
        if(!Owns(PC)||S!=Serial||!SentTx||!bWaitingPart||I!=Next||Next>=Count)return false;
        bWaitingPart=false;++Next;
        if(Next==Count){Payload.clear();Deadline=Clock::now()+std::chrono::seconds(30);}
        return true;
    }
    bool AckInstalled(APWGv3SandboxController& PC,int64 S,int64 Tx){
        if(!Owns(PC)||S!=Serial||Tx<=0)return false;
        if(!SentTx)return Tx==AckedTx;
        if(Tx!=SentTx||Next!=Count||bWaitingPart)return false;
        AckedTx=Tx;ClearTransfer();Retries=0;bSnapshot=false;
        UE_LOG(LogTemp,Display,TEXT("J3_SERVER_CLIENT_INSTALLED player=%d tx=%lld serial=%lld"),Admission.Recipient,Tx,S);
        return true;
    }
    bool Resync(APWGv3SandboxController& PC,int64 S){
        if(!Owns(PC)||!bReady||!SentTx||S!=Serial||Retries>=2)return false;
        ++Retries;ClearTransfer();bSnapshot=true;
        return true;
    }
    // Tick on game thread. One reliable part outstanding, then await exact
    // local installation acknowledgment. No entire-message reliable burst.
    bool Pump(const pwg::j1::BoundLease& B){
        auto* PC=Owner.Get();
        if(!PC||!Owns(*PC)||!B||!B->source)return false;
        const auto& id=B->id.content;
        if(id.request.world!=uint64_t(Admission.World)||id.request.fieldEpoch!=uint64_t(Admission.Epoch)||
           id.request.domainEpoch!=uint64_t(Admission.Epoch)||id.nextTx>uint64_t(MAX_int64))return false;
        const auto now=Clock::now();
        if(!bAdmissionSent){
            PC->ClientJ3Admission(Admission);bAdmissionSent=true;
            Deadline=now+std::chrono::seconds(30);return true;
        }
        if(!bReady)return now<Deadline;
        if(Installed(id.nextTx))return true;
        if(SentTx){
            if(uint64_t(SentTx)!=id.nextTx||now>=Deadline)return false;
            if(bWaitingPart||Next==Count)return true;
        }else{
            if(Serial==MAX_int64||id.nextTx<=uint64_t(AckedTx))return false;
            const auto kind=!bSnapshot&&AckedTx>0&&uint64_t(AckedTx)==id.baseTx?Kind::Delta:Kind::Snapshot;
            // Pure bounded encode once per field commit; no UObject access.
            // Measured game-thread encode cost remains a runtime pilot item.
            auto bytes=Codec::encode(B,kind);
            if(!bytes||bytes->empty()||bytes->size()>d32::terrain::j3::FieldMax)return false;
            FString ContentDigest;for(auto Byte:id.digest)ContentDigest+=FString::Printf(TEXT("%02x"),uint32(Byte));
            UE_LOG(LogTemp,Display,TEXT("J3_SERVER_CONTENT tx=%llu digest=%s"),(unsigned long long)id.nextTx,*ContentDigest);
            Payload=std::move(*bytes);Digest=d32::terrain::j3::payloadHash(Payload);
            SentTx=int64(id.nextTx);++Serial;Next=0;
            Count=uint16((Payload.size()+FPWGv3J3Part::MaxPart-1)/FPWGv3J3Part::MaxPart);
            Deadline=now+std::chrono::seconds(10);
            UE_LOG(LogTemp,Display,TEXT("J3_SERVER_TRANSFER player=%d tx=%lld serial=%lld parts=%d bytes=%d snapshot=%d"),
                Admission.Recipient,SentTx,Serial,int32(Count),int32(Payload.size()),int32(kind==Kind::Snapshot));
        }
        FPWGv3J3Part P;
        P.World=Admission.World;P.Epoch=Admission.Epoch;P.Recipient=Admission.Recipient;P.Generation=Member().Generation;
        P.Serial=Serial;P.Transaction=SentTx;P.Total=int32(Payload.size());P.Index=Next;P.Count=Count;
        P.Digest.Append(Digest.data(),int32(Digest.size()));
        const size_t offset=size_t(Next)*FPWGv3J3Part::MaxPart;
        const size_t length=std::min(size_t(FPWGv3J3Part::MaxPart),Payload.size()-offset);
        P.Payload.Append(Payload.data()+offset,int32(length));
        if(!P.HeaderValid(P.Payload.Num()))return false;
        bWaitingPart=true;PC->ClientJ3Part(P);return true;
    }
};
}
