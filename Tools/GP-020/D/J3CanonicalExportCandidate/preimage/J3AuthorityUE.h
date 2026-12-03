// Server-side owner-channel transfer, fixed single remote player J3 pilot.
// The canonical field and the common NP clock stay in JointRuntime.
#pragma once
#include "J3TransferWindow32.h"
#include "J3CutoverReceipt32.h"
#include "J3FixedProfile32.h"
#include "J3AttachedAgreement32.h"
#include "J3RepairPacking32.h"
#include "WorldField/J3FieldWireA.h"
#include "PWGv3SandboxGameMode.h"
#include "J3NativeRegistryUE.h"
namespace PWGv3J3UE {
inline FPWGv3J3AttachedOffer MakeAttachedOffer(const FPWGv3J3Admission& A,const d32::terrain::j3::AttachedAgreement& G){
    FPWGv3J3AttachedOffer O;O.Admission=A;O.Protocol=G.protocol;
    uint64* Words[]={&O.D0,&O.D1,&O.D2,&O.D3};
    for(size_t i=0;i<32;++i)*Words[i/8]|=uint64(G.contract[i])<<((i%8)*8);
    return O;
}
class FAuthorityPeer final {
    using Codec=pwg::field::a2::J3FieldCodec;
    using Kind=pwg::field::a2::j3wire::Kind;
    using Clock=std::chrono::steady_clock;
    const FPWGv3J3Admission Admission;
    const d32::wire::Profile Profile;
    const std::optional<FPWGv3J3AttachedOffer> AttachedOffer;
    TWeakObjectPtr<APWGv3SandboxController> Owner;
    const std::optional<FNativeObjects> NativeOwner;
    std::vector<uint8_t> Payload,Cutover;
    pwg::j1::Digest Digest{};
    int64 Serial=0,SentTx=0,AckedTx=0;
    uint16 Count=0;
    d32::terrain::j3::TransferWindow Window;
    bool bReady=false,bAdmissionSent=false,bSnapshot=true,bClosed=false;
    uint8 Retries=0;
    Clock::time_point Deadline{},TransferStart{};
    const FPWGv3J3Member& Member()const{return Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;}
    bool Owns(APWGv3SandboxController& PC)const{
        const auto* PS=PC.GetPlayerState<APWGv3SandboxPlayerState>();
        auto Actual=ObserveNativePossession(PC);
        return !bClosed&&NativeOwner&&Actual&&*NativeOwner==*Actual&&Owner.Get()==&PC&&PC.HasAuthority()&&!PC.IsLocalController()&&PC.GetNetMode()==NM_ListenServer&&
            PS&&PS->GetPlayerId()==Admission.Recipient&&PS->PawnEpoch==Member().Generation&&!PS->ConnectionId.IsEmpty()&&
            PC.GetPawn()&&PC.GetPawn()==PS->GetPawn()&&PC.GetPawn()->GetController()==&PC;
    }
    void ClearTransfer(){Payload.clear();Cutover.clear();SentTx=0;Count=0;Window.retire();}
public:
    FAuthorityPeer(APWGv3SandboxController& PC,FPWGv3J3Admission A,d32::wire::Profile Selected=d32::wire::Profile::Legacy,std::optional<FPWGv3J3AttachedOffer> Offer={}):
        Admission(std::move(A)),Profile(Selected),AttachedOffer(std::move(Offer)),Owner(&PC),NativeOwner(ObserveNativePossession(PC)){
        if(!Admission.Valid()||!Owns(PC)||
           (Profile==d32::wire::Profile::Attached?(!AttachedOffer||!AttachedOffer->Valid()||!(AttachedOffer->Admission==Admission)):Profile!=d32::wire::Profile::Legacy||bool(AttachedOffer)))throw std::invalid_argument("J3 owner admission");
    }
    void Close()noexcept{bClosed=true;bReady=false;ClearTransfer();Owner.Reset();}
    bool Matches(APWGv3SandboxController& PC,const FPWGv3J3Admission& A)const{return Owns(PC)&&A==Admission;}
    bool Installed(uint64_t Tx)const noexcept{return bReady&&AckedTx>0&&uint64_t(AckedTx)==Tx&&!SentTx;}
    bool Ready(APWGv3SandboxController& PC,int32 Epoch){
        if(Profile!=d32::wire::Profile::Legacy||!Owns(PC)||!bAdmissionSent||Epoch!=Admission.Epoch)return false;
        bReady=true;return true;
    }
    bool ReadyAttached(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Echo){
        if(Profile!=d32::wire::Profile::Attached||!AttachedOffer||!Owns(PC)||!bAdmissionSent||!(Echo==*AttachedOffer))return false;
        bReady=true;UE_LOG(LogTemp,Display,TEXT("J3H_READY player=%d epoch=%d protocol=5"),Admission.Recipient,Admission.Epoch);return true;
    }
    bool AttachedReady()const noexcept{return Profile==d32::wire::Profile::Attached&&bReady&&!bClosed;}
    bool AckPart(APWGv3SandboxController& PC,int64 S,uint16 I){
        if(!Owns(PC)||S<=0)return false;
        using Ack=d32::terrain::j3::AckProgress;
        const auto result=Window.ack(uint64_t(S),I);
        if(result==Ack::Invalid)return false;
        if(result==Ack::Complete){
            const auto now=Clock::now();
            UE_LOG(LogTemp,Display,TEXT("J3_FIELD_ACK_ALL serial=%lld tx=%lld transfer_ms=%.3f"),Serial,SentTx,std::chrono::duration<double,std::milli>(now-TransferStart).count());
            Payload.clear();Cutover.clear();Deadline=now+std::chrono::seconds(30);
        }
        return true;
    }
    bool AckInstalled(APWGv3SandboxController& PC,int64 S,int64 Tx){
        if(!Owns(PC)||S!=Serial||Tx<=0)return false;
        if(!SentTx)return Tx==AckedTx;
        if(Tx!=SentTx||!Window.complete())return false;
        UE_LOG(LogTemp,Display,TEXT("J3_FIELD_INSTALL_MS serial=%lld tx=%lld elapsed_ms=%.3f"),Serial,SentTx,std::chrono::duration<double,std::milli>(Clock::now()-TransferStart).count());
        AckedTx=Tx;ClearTransfer();Retries=0;bSnapshot=false;
        UE_LOG(LogTemp,Display,TEXT("J3_SERVER_CLIENT_INSTALLED player=%d tx=%lld serial=%lld"),Admission.Recipient,Tx,S);
        return true;
    }
    bool Resync(APWGv3SandboxController& PC,int64 S){
        if(!Owns(PC)||!bReady||!SentTx||S!=Serial||Retries>=2)return false;
        ++Retries;UE_LOG(LogTemp,Display,TEXT("J3_SERVER_RESYNC serial=%lld tx=%lld attempt=%d"),Serial,SentTx,int32(Retries));ClearTransfer();bSnapshot=true;
        return true;
    }
    // Tick on game thread. A bounded four-part credit window, then await
    // exact local installation ACK. Never enqueue the whole snapshot.
    template<class Capture> bool Pump(const pwg::j1::BoundLease& B,Capture&& CaptureCurrent,bool CanPublish=true){
        auto* PC=Owner.Get();
        if(!PC||!Owns(*PC)||!B||!B->source)return false;
        const auto& id=B->id.content;
        if(id.request.world!=uint64_t(Admission.World)||id.request.fieldEpoch!=uint64_t(Admission.Epoch)||
           id.request.domainEpoch!=uint64_t(Admission.Epoch)||id.nextTx>uint64_t(MAX_int64))return false;
        const auto now=Clock::now();
        if(!bAdmissionSent){
            if(AttachedOffer)PC->ClientJ3AttachedAdmission(*AttachedOffer);else PC->ClientJ3Admission(Admission);
            bAdmissionSent=true;
            Deadline=now+std::chrono::seconds(30);return true;
        }
        if(!bReady)return now<Deadline;
        if(!CanPublish)return now<Deadline;
        if(Installed(id.nextTx))return true;
        if(SentTx){
            if(uint64_t(SentTx)!=id.nextTx||now>=Deadline)return false;
            if(Window.complete())return true;
        }else{
            if(Serial==MAX_int64||id.nextTx<=uint64_t(AckedTx))return false;
            const auto kind=!bSnapshot&&AckedTx>0&&uint64_t(AckedTx)==id.baseTx?Kind::Delta:Kind::Snapshot;
            // Pure bounded encode once per field commit; no UObject access.
            // Measured game-thread encode cost remains a runtime pilot item.
            const auto EncodeStart=Clock::now();auto bytes=Codec::encode(B,kind);
            auto receipt=CaptureCurrent(uint64_t(Admission.Recipient));
            if(!receipt||receipt->geometry.transaction!=id.nextTx||receipt->geometry.digest!=id.digest||
               receipt->geometry.world!=id.request.world||receipt->seed.epoch!=id.request.domainEpoch||
               receipt->seed.ownPlayer!=uint64_t(Admission.Recipient))return false;
            auto topology=d32::wire::encode(*receipt,Profile);
            static_assert(FPWGv3J3Part::MaxCutover==d32::terrain::j3::CutoverReceiptMax);
            if(!topology||topology->size()>d32::terrain::j3::CutoverReceiptMax)return false;
            Cutover=std::move(*topology);
            if(!bytes||bytes->empty()||bytes->size()>d32::terrain::j3::FieldMax)return false;
            FString ContentDigest;for(auto Byte:id.digest)ContentDigest+=FString::Printf(TEXT("%02x"),uint32(Byte));
            UE_LOG(LogTemp,Display,TEXT("J3_SERVER_CONTENT tx=%llu digest=%s"),(unsigned long long)id.nextTx,*ContentDigest);
            const auto rawSize=bytes->size();
            const bool repair=kind==Kind::Snapshot&&id.nextTx>1;
            const bool attached=Profile==d32::wire::Profile::Attached;
            const bool initialPacked=kind==Kind::Snapshot&&id.nextTx==1&&attached;
            auto packed=d32::terrain::j3::packRepairField(*bytes,
                d32::terrain::j3::fieldPackingAllowed(kind==Kind::Snapshot,id.nextTx,attached));
            if(!packed)return false;
            Payload=std::move(*packed);Digest=d32::terrain::j3::payloadHash(Payload);
            if(repair)UE_LOG(LogTemp,Display,TEXT("J3_REPAIR_PACK tx=%lld raw=%d wire=%d"),int64(id.nextTx),int32(rawSize),int32(Payload.size()));
            if(initialPacked)UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_FIELD_PACK tx=%lld raw=%d packed=%d envelope=%d"),int64(id.nextTx),int32(rawSize),int32(Payload.size()),int32(d32::terrain::j3::hasFieldMagic(Payload,d32::terrain::j3::RepairMagic)));
            SentTx=int64(id.nextTx);++Serial;
            Count=uint16((Payload.size()+FPWGv3J3Part::MaxPart-1)/FPWGv3J3Part::MaxPart);
            if(!Window.begin(uint64_t(Serial),Count))return false;
            TransferStart=Clock::now();Deadline=TransferStart+std::chrono::seconds(10);
            UE_LOG(LogTemp,Display,TEXT("J3_FIELD_ENCODE serial=%lld elapsed_ms=%.3f window=%d"),Serial,std::chrono::duration<double,std::milli>(TransferStart-EncodeStart).count(),int32(d32::terrain::j3::FieldWindow));
            UE_LOG(LogTemp,Display,TEXT("J3_CUTOVER_SENT serial=%lld tx=%lld frame=%llu bytes=%d"),Serial,SentTx,(unsigned long long)receipt->seed.frame,int32(Cutover.size()));
            UE_LOG(LogTemp,Display,TEXT("J3_SERVER_TRANSFER player=%d tx=%lld serial=%lld parts=%d bytes=%d snapshot=%d"),
                Admission.Recipient,SentTx,Serial,int32(Count),int32(Payload.size()),int32(kind==Kind::Snapshot));
        }
        while(auto Index=Window.next()){
            FPWGv3J3Part P;
            P.World=Admission.World;P.Epoch=Admission.Epoch;P.Recipient=Admission.Recipient;P.Generation=Member().Generation;
            P.Serial=Serial;P.Transaction=SentTx;P.Total=int32(Payload.size());P.Index=*Index;P.Count=Count;
            P.Digest.Append(Digest.data(),int32(Digest.size()));
            const size_t offset=size_t(*Index)*FPWGv3J3Part::MaxPart;
            const size_t length=std::min(size_t(FPWGv3J3Part::MaxPart),Payload.size()-offset);
            P.Payload.Append(Payload.data()+offset,int32(length));
            if(*Index==0)P.Cutover.Append(Cutover.data(),int32(Cutover.size()));
            if(!P.HeaderValid(P.Payload.Num())||!P.CutoverValid(P.Cutover.Num()))return false;
            PC->ClientJ3Part(P);
        }
        return true;
    }
};
}
