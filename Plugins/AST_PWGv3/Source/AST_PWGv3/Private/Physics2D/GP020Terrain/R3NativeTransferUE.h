#pragma once
// Scoped R3 native transport. Reuses J3 part serializer, bounded existing
// FieldWindow, exact NetConnection credit policy, worker dispatcher and
// existing FReplica. Byte ACKs and dormant display do not authorize NP.
#include "R3CheckpointTransfer32.h"
#include "WorldField/GP050/R3StartupSpec.h"
#include "J3NativeRegistryUE.h"
#include "WorldField/PWGv3J1RenderUE.h"
#include "PWGv3SandboxGameMode.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/BitWriter.h"
#include <atomic>
namespace PWGv3J3UE {
namespace R3C=d32::terrain::j3;
namespace R3X=R3C::r3transfer;
namespace R3F=pwg::gp050::fresh;
inline std::optional<R3X::Pin> R3Pin(const FPWGv3J3R3Offer& O,const APWGv3SandboxGameState& GS){
    FGuid Session;
    if(!O.Valid()||!GS.bFixtureReady||GS.bPersistenceEnabled||GS.ReadyEpoch!=O.FixtureEpoch||
       GS.EffectiveSeed!=O.Admission.Seed||!FGuid::Parse(GS.SessionId,Session)||Session!=O.Session)return {};
    const auto& A=O.Admission;const auto& M=A.Recipient==A.First.Player?A.First:A.Second;
    const pwg::gp050::ExactIdentity Actual(TCHAR_TO_UTF8(*GS.SessionId));
    R3X::Pin P{{uint64_t(A.World),uint64_t(O.FieldEpoch),uint64_t(A.Epoch),uint64_t(A.Recipient),
               uint64_t(M.Generation),uint64_t(O.Serial),uint64_t(O.Transaction)},
              {Actual,uint64_t(A.Epoch),uint64_t(O.FieldEpoch),uint64_t(M.Generation),uint64_t(O.Serial)}};
    return P.valid()?std::optional<R3X::Pin>(P):std::nullopt;
}
class FR3AuthorityTransfer final{
    using Time=std::chrono::steady_clock;
    const FPWGv3J3R3Offer Offer;
    const R3X::Pin Pin;
    TWeakObjectPtr<APWGv3SandboxController> Owner;
    TWeakObjectPtr<UNetConnection> Connection;
    const FNativeObjects Native;
    const Time::time_point Deadline;
    struct Mailbox {std::atomic<bool> done{false};std::optional<R3X::Sender> sender;};
    std::shared_ptr<Mailbox> Work;
    std::optional<R3X::Sender> Sender;
    TArray<uint8> Wire;
    int32 Offset=0;
    uint64 LastFrame=MAX_uint64;
    bool bReady=false,bPresented=false;
    FR3AuthorityTransfer(APWGv3SandboxController& PC,const FPWGv3J3R3Offer& O,const R3X::Pin& P,
                         const FNativeObjects& Objects,Time::time_point Limit):
        Offer(O),Pin(P),Owner(&PC),Connection(PC.GetNetConnection()),Native(Objects),Deadline(Limit){}
    FPWGv3J3Part part(const R3C::PartHeader& H)const{
        FPWGv3J3Part P;P.FieldProtocol=2;P.bR3Checkpoint=true;
        P.World=int32(H.id.world);P.Epoch=int32(H.id.domainEpoch);P.Recipient=int32(H.id.player);
        P.Generation=int32(H.id.pawnGeneration);P.Serial=int64(H.id.serial);P.Transaction=int64(H.id.transaction);
        P.Total=int32(H.total);P.Index=H.index;P.Count=H.count;P.Digest.Append(H.digest.data(),32);return P;
    }
public:
    static std::unique_ptr<FR3AuthorityTransfer> Begin(APWGv3SandboxController& PC,const FPWGv3J3R3Offer& O,
            const APWGv3SandboxGameState& GS,const pwg::j1::BoundLease& B,const R3X::W::Identity& Archive,
            const R3F::R3StartupSpec& Spec,const R3F::FrameMap& Map){
        const auto P=R3Pin(O,GS);const auto Actual=ObserveNativePossession(PC);
        auto* Conn=PC.GetNetConnection();auto* Net=PC.GetWorld()?PC.GetWorld()->GetNetDriver():nullptr;
        if(!IsInGameThread()||!PC.HasAuthority()||PC.IsLocalController()||!P||!Actual||!Conn||!Net||
           Conn->GetDriver()!=Net||Conn->IsClosingOrClosed()||Conn->GetConnectionState()!=USOCK_Open||
           !B||P->scope.session!=Map.domain().session||P->scope.domain!=Map.domain().epoch||
           O.NativeBase!=Map.nativeBase()||uint64_t(O.ArchiveTick)!=Spec.archivedTick||
           uint64_t(O.Transaction)!=Spec.head.tx||uint64_t(O.FieldEpoch)!=Spec.fieldEpoch||
           uint64_t(O.ArchiveEpoch)!=Spec.archivedEpoch||!pwg::gp050::catchup::receiptMatches(B,Spec.head,Archive))return {};
        const auto Now=Time::now(),Limit=Now+std::chrono::seconds(30);
        auto Out=std::unique_ptr<FR3AuthorityTransfer>(new FR3AuthorityTransfer(PC,O,*P,*Actual,Limit));
        auto Mail=std::make_shared<Mailbox>();auto Dispatch=PWGv3J1UE::CreateDispatcher();
        if(!Dispatch||!Dispatch([Mail,B,Archive,Spec,Map,P=*P,Limit]()mutable{
            try{
                auto Snap=pwg::gp050::catchup::Codec::encode(B,R3X::W::Kind::Snapshot,Archive.active,true);
                auto Env=R3F::ActivationEnvelope::encode(B,Spec.head,Archive,Spec.archived(),Map.domain(),Map.domainBase(),Map.nativeBase());
                if(Snap&&Env){auto Built=R3X::Sender::start(P,*Snap,*Env,Limit);if(Built)Mail->sender.emplace(std::move(*Built));}
            }catch(...){}
            Mail->done.store(true,std::memory_order_release);
        }))return {};
        Out->Work=std::move(Mail);
        PC.ClientJ3R3Offer(O);
        UE_LOG(LogTemp,Display,TEXT("GP050_R3_OFFER player=%d generation=%d tx=%lld native_base=%d"),O.Admission.Recipient,int32(P->scope.generation),O.Transaction,O.NativeBase);
        return Out;
    }
    bool Matches(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS)const{
        auto* Conn=Connection.Get();auto* Net=PC.GetWorld()?PC.GetWorld()->GetNetDriver():nullptr;
        const auto A=ObserveNativePossession(PC);const auto P=R3Pin(Offer,GS);
        return IsInGameThread()&&PC.HasAuthority()&&!PC.IsLocalController()&&Owner.Get()==&PC&&
            Conn&&Net&&PC.GetNetConnection()==Conn&&Conn->GetDriver()==Net&&!Conn->IsClosingOrClosed()&&
            Conn->GetConnectionState()==USOCK_Open&&A&&*A==Native&&P&&*P==Pin;
    }
    bool Ready(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS,const FPWGv3J3R3Offer& O){
        if(!Matches(PC,GS)||!(O==Offer)||Time::now()>=Deadline||bPresented)return false;
        bReady=true;return true;
    }
    bool Ack(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS,int64 Serial,uint16 Index){
        if(!Matches(PC,GS)||!bReady||!Sender||bPresented||Serial!=Offer.Serial)return false;
        const auto A=Sender->ack(uint64_t(Serial),Index);
        return A!=R3C::AckProgress::Invalid;
    }
    bool Presented(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS,const FPWGv3J3R3Offer& O){
        if(!Matches(PC,GS)||!(O==Offer)||!bReady||!Sender||!Sender->complete()||Time::now()>=Deadline)return false;
        if(!bPresented)UE_LOG(LogTemp,Display,TEXT("GP050_R3_AP_DORMANT_REPORTED tx=%lld serial=%lld native_base=%d"),Offer.Transaction,Offer.Serial,Offer.NativeBase);
        bPresented=true;return true; // presentation report, NOT activation grant
    }
    bool IsPresented()const noexcept{return bPresented;}
    const FPWGv3J3R3Offer& GetOffer()const noexcept{return Offer;}
    std::optional<R3X::Completed> Completed()const{
        return bPresented&&Sender?Sender->completed():std::nullopt;
    }
    bool Pump(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS){
        if(!Matches(PC,GS))return false;
        if(bPresented)return true;
        if(Time::now()>=Deadline)return false;
        if(Work){
            if(!Work->done.load(std::memory_order_acquire))return true;
            if(Work->sender)Sender.emplace(std::move(*Work->sender));Work.reset();if(!Sender)return false;
        }
        if(!bReady||!Sender||LastFrame==GFrameCounter)return true;
        if(Sender->expired())return false;
        auto V=Sender->peek();if(!V)return true;
        if(Wire.IsEmpty()){
            auto P=part(V->header);P.Payload.Append(V->bytes.data(),int32(V->bytes.size()));
            FMemoryWriter Writer(Wire);bool Ok=false;
            if(!P.NetSerialize(Writer,nullptr,Ok)||!Ok||Writer.IsError()||
               Wire.Num()!=pwg::j3pace::LogicalHeader+P.Payload.Num())return false;
            Offset=0;
        }
        using namespace pwg::j3pace;
        auto F=part(V->header);F.FragmentTotal=Wire.Num();F.FragmentOffset=Offset;
        const auto* Conn=Connection.Get();
        const int64 Queued=Conn->QueuedBits,Buffered=Conn->SendBuffer.GetNumBits();
        const int32 Probe=FMath::Min(MinSlice,F.FragmentTotal-Offset);
        if(!F.FragmentValid(Probe))return false;
        F.Payload.Append(Wire.GetData()+Offset,Probe);
        FBitWriter Header(0,true);bool Ok=false;
        if(!F.NetSerialize(Header,nullptr,Ok)||!Ok||Header.IsError())return false;
        const int64 Bits=Header.GetNumBits()-int64(Probe)*8;
        const int32 N=chooseSlice(F.FragmentTotal,Offset,Conn->IsNetReady(),Queued,Buffered,
            Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead,Bits,R3X::Profile);
        if(!N)return true;
        F.Payload.Reset();F.Payload.Append(Wire.GetData()+Offset,N);
        FBitWriter Measure(0,true);Ok=false;
        if(!F.NetSerialize(Measure,nullptr,Ok)||!Ok||Measure.IsError()||Measure.GetNumBits()!=Bits+int64(N)*8)return false;
        if(!budget(Conn->IsNetReady(),Queued,Buffered,Measure.GetNumBits(),Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead))return true;
        const bool Last=Offset+N==F.FragmentTotal;
        if(Last&&!Sender->sent(V->header))return false;
        LastFrame=GFrameCounter;Offset+=N;
        PC.ClientJ3Part(F);
        if(Last){UE_LOG(LogTemp,Display,TEXT("GP050_R3_PART_SENT tx=%lld part=%d wire=%d"),Offer.Transaction,int32(F.Index),Wire.Num());Wire.Reset();Offset=0;}
        return true;
    }
};
}
