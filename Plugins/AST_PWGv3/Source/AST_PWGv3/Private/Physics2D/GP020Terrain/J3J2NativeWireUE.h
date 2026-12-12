#pragma once
// J2 owner-channel transport adapter. Borrow existing owner B Sender and
// D native registry; no new membership, grant, F5 store or NP authority.
#include "J3J2PartBridge32.h"
#include "J2APControlCredit32.h"
#include "J3NativeRegistryUE.h"
#include "PWGv3J3Transport.h"
#include "Serialization/BitWriter.h"
namespace PWGv3J3UE {
namespace J2=d32::terrain::j3::gp050join;
namespace J2P=J2::paced;
namespace J2C=J2::control;
inline bool J2NativeChannel(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS,
        const FNativeRegistry& Registry,const J2::Pin& Pin,const d32::terrain::j3::PeerPossession& Proof){
    auto* Conn=PC.GetNetConnection();auto* Net=PC.GetWorld()?PC.GetWorld()->GetNetDriver():nullptr;
    const auto Actual=ObserveNativePossession(PC);
    return IsInGameThread()&&PC.HasAuthority()&&!PC.IsLocalController()&&
        Conn&&Net&&Conn->GetDriver()==Net&&!Conn->IsClosingOrClosed()&&Conn->GetConnectionState()==USOCK_Open&&
        GS.GetWorld()==PC.GetWorld()&&GS.bFixtureReady&&!GS.bPersistenceEnabled&&
        pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS.SessionId))==Pin.scope.session&&
        Proof.connection==Pin.connection&&Actual&&Registry.observe(Pin.connection,*Actual)==Proof;
}
// Fixed J2 offer and control payloads use the same measured credit gate
// as existing scaled parts. The exact reflected NetSerialize size is used.
template<class T> inline bool J2Credit(UNetConnection& Conn,T Msg){
    FBitWriter Measure(0,true);bool Ok=false;
    if(!Msg.NetSerialize(Measure,nullptr,Ok)||!Ok||Measure.IsError())return false;
    return pwg::j3pace::budget(Conn.IsNetReady(),Conn.QueuedBits,Conn.SendBuffer.GetNumBits(),
        Measure.GetNumBits(),Conn.GetMaxSingleBunchSizeBits(),Conn.MaxPacket,Conn.PacketOverhead);
}
// AP controls can share an existing NP packet only when the complete
// measured packet and independent reserve fit current credit. Do not
// mutate QueuedBits or flush the engine's SendBuffer.
template<class T> inline bool J2APCredit(UNetConnection& Conn,T Msg){
    FBitWriter Measure(0,true);bool Ok=false;
    if(!Msg.NetSerialize(Measure,nullptr,Ok)||!Ok||Measure.IsError())return false;
    return J2::apControlCredit(Conn.IsNetReady(),Conn.QueuedBits,Conn.SendBuffer.GetNumBits(),
        Measure.GetNumBits(),Conn.GetMaxSingleBunchSizeBits(),Conn.MaxPacket,Conn.PacketOverhead);
}
// Post-publication J2 shares the existing host NP packet only when its
// complete measured payload plus reserve fits the original pacing limits.
// No forced flush, debt, packet-size or ordinary J3 pacing changes.
inline bool J2PostPublicationBudget(bool ready,int64 queued,int64 buffered,int64 measured,
        int64 maxBunch,int64 maxPacket,int64 overhead)noexcept{
    if(buffered<0||buffered>8192||measured<=0||measured>8192-buffered)return false;
    return pwg::j3pace::budget(ready,queued,0,buffered+measured,maxBunch,maxPacket,overhead);
}
template<class T> inline bool J2PostPublicationCredit(UNetConnection& Conn,T Msg,int64& Measured){
    FBitWriter Measure(0,true);bool Ok=false;Measured=0;
    if(!Msg.NetSerialize(Measure,nullptr,Ok)||!Ok||Measure.IsError())return false;
    Measured=Measure.GetNumBits();
    return J2PostPublicationBudget(Conn.IsNetReady(),Conn.QueuedBits,Conn.SendBuffer.GetNumBits(),
        Measured,Conn.GetMaxSingleBunchSizeBits(),Conn.MaxPacket,Conn.PacketOverhead);
}
inline int32 J2PostPublicationSlice(int32 total,int32 offset,bool ready,int64 queued,int64 buffered,
        int64 maxBunch,int64 maxPacket,int64 overhead,int64 header)noexcept{
    using namespace pwg::j3pace;
    if(header<=0||header>MaxFragmentHeaderBits+128||total<LogicalHeader||
       total>transport::logical(J2::Profile)||offset<0||offset>=total||offset%Quantum)return 0;
    const int32 remaining=total-offset;
    for(int32 n=std::min(Slice,remaining);n>0;n=((n-1)/Quantum)*Quantum){
        if(shape(total,offset,n,J2::Profile)&&
           J2PostPublicationBudget(ready,queued,buffered,header+int64(n)*8,maxBunch,maxPacket,overhead))return n;
    }
    return 0;
}
inline std::optional<std::array<uint64_t,4>> J2BaseDigest(const J2::F::Receipt& Receipt,const J2::W::Identity& Identity){
    if(!Identity.valid()||!Receipt.tx||Receipt.tx>J2::F::MaxTransactions)return {};
    const auto Raw=J2::F::encodeWitnessV2(Receipt,*Identity.registry);
    if(!Raw)return {};
    const auto Digest=d32::terrain::j3::payloadHash(*Raw);
    std::array<uint64_t,4> Out{};
    for(size_t I=0;I<Digest.size();++I)Out[I/8]|=uint64_t(Digest[I])<<((I%8)*8);
    return Out;
}
inline bool J2BaseMatches(const FPWGv3J3J2Offer& Offer,const J2::F::Receipt& Receipt,const J2::W::Identity& Identity){
    const auto D=J2BaseDigest(Receipt,Identity);
    return D&&Offer.BaseTx==int64(Receipt.tx)&&*D==std::array<uint64_t,4>{Offer.D0,Offer.D1,Offer.D2,Offer.D3};
}
// Explicit independent pilot receipt, provisioned by trusted local launcher.
// Never fill this from the offer, fragments or a remote-supplied path.
inline std::optional<J2::F::Receipt> J2TrustedBase(const J2::W::Identity& Identity){
    FString Hex;
    if(!Identity.valid()||!FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP050J2Base="),Hex,false)||
       Hex.IsEmpty()||Hex.Len()%2||size_t(Hex.Len())>2*J2::F::ProductMarkerBytes)return {};
    auto Nibble=[](TCHAR C)->int32{
        if(C>=TEXT('0')&&C<=TEXT('9'))return C-TEXT('0');
        if(C>=TEXT('a')&&C<=TEXT('f'))return C-TEXT('a')+10;
        if(C>=TEXT('A')&&C<=TEXT('F'))return C-TEXT('A')+10;
        return -1;
    };
    J2::Bytes Bytes;Bytes.reserve(size_t(Hex.Len()/2));
    for(int32 I=0;I<Hex.Len();I+=2){
        const auto A=Nibble(Hex[I]),B=Nibble(Hex[I+1]);if(A<0||B<0)return {};
        Bytes.push_back(uint8_t((A<<4)|B));
    }
    auto R=J2::F::decodeWitnessV2(Bytes,*Identity.registry);
    return R&&R->tx&&R->tx<=J2::F::MaxTransactions?R:std::nullopt;
}
inline FPWGv3J3J2Fragment J2Fragment(const J2::Pin& Pin,const d32::terrain::j3::PartHeader& H){
    FPWGv3J3J2Fragment P;P.World=int32(H.id.world);P.DomainEpoch=int32(H.id.domainEpoch);P.FieldEpoch=int32(H.id.fieldEpoch);
    P.Recipient=int32(H.id.player);P.PawnGeneration=int32(H.id.pawnGeneration);
    P.TransferGeneration=Pin.scope.generation;P.TransferSerial=Pin.scope.serial;
    P.WireSerial=int64(H.id.serial);P.Transaction=int64(H.id.transaction);P.Total=int32(H.total);P.Index=H.index;
    P.Digest.Append(H.digest.data(),32);return P;
}
inline std::optional<d32::terrain::j3::PartHeader> J2FragmentHeader(const J2::Pin& Pin,const FPWGv3J3J2Fragment& P){
    using namespace d32::terrain::j3;
    if(!P.HeaderValid(P.Payload.Num())||P.Digest.Num()!=32||
       P.TransferGeneration!=Pin.scope.generation||P.TransferSerial!=Pin.scope.serial)return {};
    PartHeader H{{uint64(P.World),uint64(P.FieldEpoch),uint64(P.DomainEpoch),uint64(P.Recipient),
        uint64(P.PawnGeneration),uint64(P.WireSerial),uint64(P.Transaction)},uint32(P.Total),P.Index,
        uint16((P.Total+P.MaxPart-1)/P.MaxPart),{},J2::Profile};
    std::copy_n(P.Digest.GetData(),32,H.digest.begin());
    return J2P::valid(Pin,H)?std::optional<PartHeader>(H):std::nullopt;
}
inline std::optional<FPWGv3J3J2Control> J2Control(const std::optional<J2::Bytes>& B){
    if(!B||B->empty()||B->size()>J2C::MaxBytes)return {};
    static_assert(FPWGv3J3J2Control::MaxBytes==J2C::MaxBytes);
    FPWGv3J3J2Control P;P.Payload.Append(B->data(),int32(B->size()));return P;
}
// Called by existing server RPC owner only with its current independently
// retained pin, possession, Sender and independently read published F5 head.
// No grant or membership publication from this path.
inline bool J2HostControl(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS,
    const FNativeRegistry& Registry,const J2::Pin& Pin,const d32::terrain::j3::PeerPossession& Proof,
    J2::Sender& Sender,const J2::W::Identity& Identity,const J2::F::Receipt& Published,
    const FPWGv3J3J2Control& Msg){
    if(!J2NativeChannel(PC,GS,Registry,Pin,Proof)||!Msg.Valid()||!Pin.matches(Identity))return false;
    const std::span<const uint8_t> B(Msg.Payload.GetData(),size_t(Msg.Payload.Num()));
    const auto Now=J2::Clock::now();
    if(auto Ready=J2C::decodeReady(B,Pin,Proof.connection,Identity)){
        const auto R=Sender.acceptReady(*Ready,Published,Now);
        return R==J2::Result::Accepted||R==J2::Result::Duplicate;
    }
    if(auto Ack=J2C::decodePartAck(B,Pin,Proof.connection))
        return Sender.ack(Pin,Ack->serial,Ack->index,Now)!=d32::terrain::j3::AckProgress::Invalid;
    return false; // no client-origin barrier/control for other lane
}
// Passive per-owner byte cursor. Owner retains it for exactly the B Sender
// lifetime. No send if credit unavailable; only full logical part consumes
// a B window slot. The callback is the existing authenticated controller RPC.
class FJ2PacedCursor final{
    std::optional<d32::terrain::j3::PartHeader> Current;
    J2::Bytes Wire;
    int32 Offset=0;
    uint64 LastFrame=MAX_uint64;
public:
    template<class Send> bool Pump(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS,
            const FNativeRegistry& Registry,const J2::Pin& Pin,const d32::terrain::j3::PeerPossession& Proof,
            J2::Sender& Sender,Send&& SendFragment,bool bPostPublication=false){
        if(!J2NativeChannel(PC,GS,Registry,Pin,Proof)||Sender.expired(J2::Clock::now()))return false;
        if(LastFrame==GFrameCounter)return true;
        const auto V=Sender.peek(Pin);
        if(!V)return !Current; // stale cursor must not carry into successor
        if(!Current){
            auto B=J2P::logical(Pin,V->header,V->bytes);if(!B)return false;
            Wire=std::move(*B);Current=V->header;Offset=0;
        }
        if(*Current!=V->header||Offset<0||size_t(Offset)>=Wire.size())return false;
        auto F=J2Fragment(Pin,V->header);F.Offset=Offset;
        const auto* Conn=PC.GetNetConnection();if(!Conn)return false;
        using namespace pwg::j3pace;
        const int32 Total=int32(Wire.size());
        const int32 Probe=FMath::Min(MinSlice,Total-Offset);
        F.Payload.Append(Wire.data()+Offset,Probe);
        FBitWriter Header(0,true);bool Ok=false;
        if(!F.NetSerialize(Header,nullptr,Ok)||!Ok||Header.IsError())return false;
        const int64 Bits=Header.GetNumBits()-int64(Probe)*8;
        const int64 Queued=Conn->QueuedBits,Buffered=Conn->SendBuffer.GetNumBits();
        const int32 N=bPostPublication?
            J2PostPublicationSlice(Total,Offset,Conn->IsNetReady(),Queued,Buffered,Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead,Bits):
            chooseSlice(Total,Offset,Conn->IsNetReady(),Queued,Buffered,Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead,Bits,J2::Profile);
        if(!N)return true;
        F.Payload.Reset();F.Payload.Append(Wire.data()+Offset,N);
        FBitWriter Measure(0,true);Ok=false;
        if(!F.NetSerialize(Measure,nullptr,Ok)||!Ok||Measure.IsError()||Measure.GetNumBits()!=Bits+int64(N)*8)return false;
        const bool Fits=bPostPublication?
            J2PostPublicationBudget(Conn->IsNetReady(),Queued,Buffered,Measure.GetNumBits(),Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead):
            budget(Conn->IsNetReady(),Queued,Buffered,Measure.GetNumBits(),Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead);
        if(!Fits)return true;
        if(!J2NativeChannel(PC,GS,Registry,Pin,Proof))return false;
        const bool Last=Offset+N==Total;
        if(Last&&!Sender.sent(Pin,V->header))return false;
        LastFrame=GFrameCounter;Offset+=N;
        SendFragment(F);
        if(Last){Current.reset();J2::Bytes{}.swap(Wire);Offset=0;}
        return true;
    }
};
}
