// Server-side owner-channel transfer, fixed single remote player J3 pilot.
// The canonical field and the common NP clock stay in JointRuntime.
#pragma once
#include "J3TransferWindow32.h"
#include "J3GP050Subscription32.h"
#include "R3CheckpointTransfer32.h"
#include "J3GP050JoinTransport32.h"
#include "J3CutoverReceipt32.h"
#include "J3FixedProfile32.h"
#include "J3GP050NegotiationUE.h"
#include "F6MetricsUE.h"
#include "J3AttachedAgreement32.h"
#include "J3RepairPacking32.h"
#include "J3CutoverCompressionUE.h"
#include "J3ProjectedCutover32.h"
#include "WorldField/J3FieldWireA.h"
#include "PWGv3SandboxGameMode.h"
#include "J3NativeRegistryUE.h"
#include "J3JoinTransfer32.h"
#include "J3PreparedClientUE.h"
#include "J3TraversalDependency32.h"
#include "Traversal/NativeAstReachAck.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/BitWriter.h"
#include "CoreGlobals.h"
#include <functional>
namespace PWGv3J3UE {
inline FPWGv3J3TraversalDependencyAck TraversalAck(const d32::terrain::j3::TerrainActionDependency& D,
                                                  std::span<const uint8_t> Bytes){
    FPWGv3J3TraversalDependencyAck A;
    A.Epoch=D.scope.domainEpoch;A.Player=D.scope.pawn;A.Generation=D.scope.pawnEpoch;A.Sequence=D.sequence;
    for(const auto& T:D.targets)if(T){A.Transaction=T->activation.content.nextTx;break;}
    if(D.nativeFront)A.Transaction=D.nativeFront->activation.content.nextTx;
    const auto Hash=d32::terrain::j3::payloadHash(Bytes);
    uint64* Words[]={&A.D0,&A.D1,&A.D2,&A.D3};
    for(size_t i=0;i<32;++i)*Words[i/8]|=uint64(Hash[i])<<((i%8)*8);
    return A;
}
inline FPWGv3J3AttachedOffer MakeAttachedOffer(const FPWGv3J3Admission& A,const d32::terrain::j3::AttachedAgreement& G){
    FPWGv3J3AttachedOffer O;O.Admission=A;O.Protocol=G.protocol;
    uint64* Words[]={&O.D0,&O.D1,&O.D2,&O.D3};
    for(size_t i=0;i<32;++i)*Words[i/8]|=uint64(G.contract[i])<<((i%8)*8);
    return O;
}
// Owner-thread preparation only; does not open a native connection or send
// an admission. Keep actual authenticated registry possession pins with the
// transfer, not an echo of player/generation from an RPC.
struct FPreparedAttachedDormant {
    d32::terrain::j3::PeerPossession Host,Remote;
    FNativeObjects HostObjects,RemoteObjects;
    d32::terrain::j3::JoinTransfer Transfer;
    bool MatchesOwners(const FNativeRegistry& Registry,APWGv3SandboxController& HostPC,
                       APWGv3SandboxController& RemotePC)const{
        auto H=ObserveNativePossession(HostPC),R=ObserveNativePossession(RemotePC);
        if(!H||!R||*H!=HostObjects||*R!=RemoteObjects)return false;
        auto HP=Registry.observe(Host.connection,*H),RP=Registry.observe(Remote.connection,*R);
        return HP&&RP&&*HP==Host&&*RP==Remote;
    }
};
class FAuthorityPeer final {
    using Codec=pwg::field::a2::J3FieldCodec;
    using Kind=pwg::field::a2::j3wire::Kind;
    using Clock=std::chrono::steady_clock;
    const FPWGv3J3Admission Admission;
    const std::optional<d32::terrain::j3::gp050profile::Offer> ProductOffer;
    const d32::wire::Profile Profile;
    const d32::wire::TraversalReceipt Traversal=d32::wire::TraversalReceipt::Disabled;
    const pwg::field::a2::ActiveSet Active=pwg::field::a2::ActiveSet::legacy();
    pwg::j3transport::Profile TransportProfile()const{return Active.isLegacy()?pwg::j3transport::Profile::Legacy:pwg::j3transport::Profile::Scaled;}
    // The existing owner channel pins the receipt mode for its lifetime.
    uint8 ExpectedTraversalProtocol()const noexcept{
        return d32::wire::hasActions(Traversal)?d32::terrain::j3::npProtocol(Profile,TransportProfile(),Traversal):0;
    }
    const std::shared_ptr<const d32::terrain::j3::ObjectAdmission> ObjectContract;
    const std::optional<FPWGv3J3AttachedOffer> AttachedOffer;
    TWeakObjectPtr<APWGv3SandboxController> Owner;
    const std::optional<FNativeObjects> NativeOwner;
    // The genuine CP23 offered contract, not an initial AttachedOffer
    // forged for a different roster. Only AdoptPrepared constructs it.
    const std::optional<FPreparedClientContract> PreparedOffer;
    const std::shared_ptr<const FNativeRegistry> PreparedRegistry;
    const std::optional<d32::terrain::j3::PeerPossession> PreparedRemote;
    const std::optional<FPWGv3J3PreparedAlignedReceipt> PreparedReceipt;
    bool bPreparedActivationSent=false;
    std::optional<d32::terrain::j3::r3transfer::Pin> R3Adopted;
    pwg::j1::BoundLease R3ArchivedHead;
    std::vector<uint8_t> Payload,Cutover;
    d32::terrain::j3::gripcutover::PinnedCutover GripPin;
    pwg::j1::Digest Digest{},CutoverDigest{};
    bool bResetSnapshotSent=false;
    int64 Serial=0,SentTx=0,AckedTx=0;
    uint16 Count=0;
    d32::terrain::j3::TransferWindow Window;
    d32::terrain::j3::gp050::SubscriptionFence Subscription;
    bool bSentSnapshot=false;
    bool bPacedInitial=false;
    TArray<uint8> InitialWire;
    int32 InitialOffset=0;
    uint64 LastInitialSendFrame=MAX_uint64;
    bool bReady=false,bAdmissionSent=false,bSnapshot=true,bClosed=false;
    uint8 Retries=0;
    // At most one outstanding immutable dependency per admitted pawn. A
    // gameplay producer must observe exact ACK before issuing start tick.
    struct FTraversalTransfer {
        FPWGv3J3TraversalDependencyOffer Offer;
        FPWGv3J3TraversalDependencyAck Tag;
        pwg::j1::ActivationId Activation;
        uint64_t Start=0,Expires=0;
        bool Sent=false,Acked=false;
    };
    std::array<std::optional<FTraversalTransfer>,2> TraversalTransfers;
    // Keep only the exact ACK of the physically retained source when a
    // successor replaces its transfer slot. Never rewind the offer watermark.
    std::array<std::optional<FTraversalTransfer>,2> RetainedReachSources;
    static std::optional<FPWGv3J3TraversalDependencyAck> ReachSourceTag(
            const d32::terrain::j3::TerrainActionDependency& D,
            const d32::terrain::j3::TerrainActionDependency& Held,
            const pwg::j1::BoundLease& B,uint64_t Tick){
        if(!B||Held.scope!=D.scope||Held.sequence>=D.sequence||
           Held.start>Tick||Tick>=Held.expires||!Held.targets[0]||
           Held.targets[0]->activation!=B->id)return {};
        const auto Bytes=d32::terrain::j3::traversalwire::encode(Held,d32::wire::TraversalReceipt::Version1);
        if(!Bytes)return {};
        const auto Tag=TraversalAck(Held,*Bytes);
        return Tag.Valid()?std::optional<FPWGv3J3TraversalDependencyAck>(Tag):std::nullopt;
    }
    Clock::time_point Deadline{},TransferStart{},ScaledTransactionStart{};
    uint64_t ScaledTransaction=0;
    const FPWGv3J3Member& Member()const{return Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;}
    bool Owns(APWGv3SandboxController& PC)const{
        const auto* PS=PC.GetPlayerState<APWGv3SandboxPlayerState>();
        auto Actual=ObserveNativePossession(PC);
        if(PreparedOffer&&(!PreparedRegistry||!PreparedRemote||!Actual||
           PreparedRegistry->observe(PreparedRemote->connection,*Actual)!=PreparedRemote))return false;
        return !bClosed&&NativeOwner&&Actual&&*NativeOwner==*Actual&&Owner.Get()==&PC&&PC.HasAuthority()&&!PC.IsLocalController()&&PC.GetNetMode()==NM_ListenServer&&
            PS&&PS->GetPlayerId()==Admission.Recipient&&PS->PawnEpoch==Member().Generation&&!PS->ConnectionId.IsEmpty()&&
            PC.GetPawn()&&PC.GetPawn()==PS->GetPawn()&&PC.GetPawn()->GetController()==&PC;
    }
    void ClearTransfer(){Payload.clear();Cutover.clear();SentTx=0;Count=0;Window.retire();bPacedInitial=false;InitialWire.Reset();InitialOffset=0;}
    // Detached transport owner only. These installed facts are derived
    // from the real CP29 accepted report and existing field installation.
    // It is not published to J3Peer until the native membership commits.
    FAuthorityPeer(APWGv3SandboxController& PC,const FPreparedClientContract& Offer,
            std::shared_ptr<const FNativeRegistry> Registry,const d32::terrain::j3::PeerPossession& Remote,
            const FPWGv3J3PreparedAlignedReceipt& Receipt):
        Admission(Offer.Actors),Profile(d32::wire::Profile::Attached),Owner(&PC),
        NativeOwner(ObserveNativePossession(PC)),PreparedOffer(Offer),PreparedRegistry(std::move(Registry)),
        PreparedRemote(Remote),PreparedReceipt(Receipt){
        if(!Owns(PC))throw std::invalid_argument("J3 prepared owner adoption");
        bAdmissionSent=true;bReady=true;bSnapshot=false;
        Serial=1;AckedTx=Receipt.Transaction; // client's actual CP25/29 installed serial
    }
public:
    // Called only by the actual runtime after PreparedAlignedForAdoption.
    // Independently validate the immutable originally offered descriptor,
    // both authenticated native possessions, and the fresh LIVE receipt.
    static std::unique_ptr<FAuthorityPeer> AdoptPrepared(APWGv3SandboxController& HostPC,
            APWGv3SandboxController& RemotePC,std::shared_ptr<const FNativeRegistry> Registry,
            const d32::terrain::j3::PeerPossession& Host,const d32::terrain::j3::PeerPossession& Remote,
            const FNativeObjects& HostObjects,const FNativeObjects& RemoteObjects,
            const FPreparedClientContract& Offer,const FPWGv3J3PreparedAlignedReceipt& Ack,
            const FPWGv3J3PreparedPairTag& Tag,const pwg::j1::BoundLease& Bound,
            const d32::wire::Packet& Current,const d32::terrain::j3::Roster& Roster,
            uint64_t Frame,int64_t Origin,Clock::time_point Limit){
        using namespace d32::terrain::j3;
        if(!IsInGameThread()||!Registry||!Host.valid()||!Remote.valid()||
           !HostPC.IsLocalController()||RemotePC.IsLocalController()||&HostPC==&RemotePC||
           HostPC.GetWorld()!=RemotePC.GetWorld()||Host.connection.principal==Remote.connection.principal||
           Host.connection.incarnation==Remote.connection.incarnation||!Offer.Valid()||!Ack.Valid()||
           !(Ack.Offer==Tag)||Clock::now()>=Limit||!Bound||!Bound->source)return {};
        try{
            const auto H=ObserveNativePossession(HostPC),R=ObserveNativePossession(RemotePC);
            const auto& F=Offer.Field;const auto& I=F.id;const auto& A=Offer.Actors;
            if(!H||!R||*H!=HostObjects||*R!=RemoteObjects||
               Registry->observe(Host.connection,*H)!=std::optional<PeerPossession>(Host)||
               Registry->observe(Remote.connection,*R)!=std::optional<PeerPossession>(Remote)||
               Host.connection.epoch!=I.domainEpoch||Remote.connection.epoch!=I.domainEpoch||
               F.activation!=Bound->id||I.serial!=uint64_t(Tag.Serial)||I.player!=uint64_t(A.Recipient)||
               I.pawnGeneration!=uint64_t(Ack.Generation)||I.domainEpoch!=uint64_t(Ack.Epoch)||
               F.capsule!=uint64_t(Ack.Capsule)||F.revision+1!=uint64_t(Ack.Revision)||
               I.transaction!=uint64_t(Ack.Transaction)||Ack.NativeOrigin!=Origin||
               Current.seed.epoch!=I.domainEpoch||Current.seed.frame!=Frame||Frame>uint64_t(MAX_int32)||
               Frame<uint64_t(Ack.Authority.Frame)||Current.seed.nativeOrigin!=Origin||
               Current.seed.revision!=uint64_t(Ack.Revision)||Current.seed.high!=F.capsule||
               Current.geometry.transaction!=I.transaction||Current.seed.ownPlayer!=I.player)return {};
            auto Member=[](const FPWGv3J3Member& M,const Participant& P,uint64_t Epoch){
                return uint64_t(M.Player)==P.player&&uint64_t(M.Generation)==P.generation&&
                    d32::Key{Epoch,uint64_t(M.Capsule)}==P.capsule&&M.Radius==P.radius&&M.Half==P.half&&M.Mass==P.mass;};
            const auto* HS=HostPC.GetPlayerState<APWGv3SandboxPlayerState>();
            const auto* RS=RemotePC.GetPlayerState<APWGv3SandboxPlayerState>();
            if(!HS||!RS||HS->GetPlayerId()!=A.First.Player||RS->GetPlayerId()!=A.Second.Player||
               HS->PawnEpoch!=A.First.Generation||RS->PawnEpoch!=A.Second.Generation||
               !Member(A.First,Roster[0],I.domainEpoch)||!Member(A.Second,Roster[1],I.domainEpoch))return {};
            auto Closure=GeometryClosure::deriveVerified(Bound);
            if(!Closure||!Closure->matches(Current)||!Offer.Original.geometry(Current,*Closure)||
               !Offer.Original.descriptor(Current,Roster,I.player)||
               !npSeedFits(Current.seed)||!npSyntax(Current,{Ack.Epoch,int32(Frame),Ack.Revision,
                    int32(Current.seed.geometryRevision),Ack.NativeOrigin,int32(Ack.Capsule),true},d32::wire::Profile::Attached)||
               !d32::wire::encode(Current,d32::wire::Profile::Attached)||Clock::now()>=Limit)return {};
            return std::unique_ptr<FAuthorityPeer>(new FAuthorityPeer(RemotePC,Offer,std::move(Registry),Remote,Ack));
        }catch(...){return {};}
    }
    // Future trusted native owner calls this after its authenticated
    // reservation, actual possession binding and CP11 dormant boundary.
    // No RPC input may supply Registry, connection IDs or topology.
    static std::optional<FPreparedAttachedDormant> PrepareAttachedDormant(
            const FNativeRegistry& Registry,const d32::terrain::j3::PeerConnection& HostConnection,
            const d32::terrain::j3::PeerConnection& RemoteConnection,APWGv3SandboxController& HostPC,
            APWGv3SandboxController& RemotePC,d32::terrain::j3::Membership& Members,
            const d32::terrain::JointRuntime& Runtime,const d32::Coordinator& Common,
            d32::topology::Registry NativeTopology,Clock::time_point Now=Clock::now()){
        using namespace d32::terrain::j3;
        if(!IsInGameThread()||&HostPC==&RemotePC||!HostPC.IsLocalController()||RemotePC.IsLocalController()||
           HostPC.GetWorld()!=RemotePC.GetWorld()||!HostConnection.valid()||!RemoteConnection.valid()||
           HostConnection.epoch!=RemoteConnection.epoch||HostConnection.principal==RemoteConnection.principal||
           HostConnection.incarnation==RemoteConnection.incarnation)return {};
        const auto H=ObserveNativePossession(HostPC),R=ObserveNativePossession(RemotePC);
        if(!H||!R||*H==*R)return {};
        const auto HP=Registry.observe(HostConnection,*H),RP=Registry.observe(RemoteConnection,*R);
        if(!HP||!RP||!HP->valid()||!RP->valid()||HP->connection!=HostConnection||RP->connection!=RemoteConnection)return {};
        const auto Projection=JoinTransfer::pendingAttachedProjection(Members,Now);
        const auto* HS=HostPC.GetPlayerState<APWGv3SandboxPlayerState>();
        const auto* RS=RemotePC.GetPlayerState<APWGv3SandboxPlayerState>();
        if(!Projection||!HS||!RS||HS==RS||HostConnection.epoch!=uint64_t(Projection->domainEpoch)||
           HS->GetPlayerId()!=Projection->host.player||HS->PawnEpoch!=Projection->host.generation||
           RS->GetPlayerId()!=Projection->remote.player||RS->PawnEpoch!=Projection->remote.generation||
           RS->ConnectionId.IsEmpty())return {};
        auto Transfer=JoinTransfer::prepareAttached(Members,Runtime,Common,std::move(NativeTopology),1,Now);
        if(!Transfer||!Transfer->attachedSnapshot()||
           !Transfer->attachedSnapshot()->matchesOffer(Transfer->id(),*Projection))return {};
        return FPreparedAttachedDormant{*HP,*RP,*H,*R,std::move(*Transfer)};
    }
    FAuthorityPeer(APWGv3SandboxController& PC,FPWGv3J3Admission A,d32::wire::Profile Selected=d32::wire::Profile::Legacy,std::optional<FPWGv3J3AttachedOffer> Offer={},pwg::field::a2::ActiveSet ActiveSet=pwg::field::a2::ActiveSet::legacy(),d32::wire::TraversalReceipt SelectedTraversal=d32::wire::TraversalReceipt::Disabled,
        std::shared_ptr<const d32::terrain::j3::ObjectAdmission> Objects={},std::optional<d32::terrain::j3::gp050profile::Offer> Product={}):
        Admission(std::move(A)),ProductOffer(std::move(Product)),Profile(Selected),Traversal(SelectedTraversal),Active(std::move(ActiveSet)),ObjectContract(Objects?std::make_shared<const d32::terrain::j3::ObjectAdmission>(*Objects):nullptr),AttachedOffer(std::move(Offer)),Owner(&PC),NativeOwner(ObserveNativePossession(PC)),Window(TransportProfile()){
        if(!Admission.Valid()||!Owns(PC)||!d32::wire::validTraversalReceipt(Traversal)||
           (ProductOffer&&(!ExpectedTraversalProtocol()||
               !Subscription.BeginSubscription(1,1,Active,Active.owners(),Active.resident())))||
           (d32::wire::hasActions(Traversal)&&(Active.isLegacy()||Selected!=d32::wire::Profile::Legacy||!ExpectedTraversalProtocol()))||
           bool(ObjectContract)!=(Traversal==d32::wire::TraversalReceipt::Version2Owners)||
           (ObjectContract&&(!ObjectContract->valid()||ObjectContract->world!=uint64_t(Admission.World)||
               ObjectContract->fieldEpoch!=uint64_t(Admission.Epoch)||ObjectContract->domainEpoch!=uint64_t(Admission.Epoch)))||
           (Profile==d32::wire::Profile::Attached?(!AttachedOffer||!AttachedOffer->Valid()||!(AttachedOffer->Admission==Admission)):Profile!=d32::wire::Profile::Legacy||bool(AttachedOffer)))throw std::invalid_argument("J3 owner admission");
    }
    // Existing owner adopts the exact completed R3 transfer only after
    // the live-pair admission caller has validated the real NP report.
    // No second admission or TX1 snapshot; next serial remains monotonic.
    bool AdoptR3Checkpoint(APWGv3SandboxController& PC,const d32::terrain::j3::r3transfer::Completed& Completed,
            const d32::terrain::j3::r3transfer::Pin& Actual,const pwg::j1::BoundLease& B){
        if(!IsInGameThread()||!Owns(PC)||!ProductOffer||Profile!=d32::wire::Profile::Legacy||
           Traversal!=d32::wire::TraversalReceipt::Version1||Active.isLegacy()||R3Adopted||
           bAdmissionSent||bReady||Serial||AckedTx||SentTx||!B||!B->source||
           Actual.id.world!=uint64_t(Admission.World)||Actual.id.domainEpoch!=uint64_t(Admission.Epoch)||
           Actual.id.player!=uint64_t(Admission.Recipient)||Actual.id.pawnGeneration!=uint64_t(Member().Generation)||
           Actual.id.fieldEpoch!=B->id.content.request.fieldEpoch||Actual.id.world!=B->id.content.request.world||
           Actual.id.transaction!=B->id.content.nextTx||B->id.content.request.domainEpoch+1!=Actual.id.domainEpoch||
           !Completed.adoptHost(Actual,Subscription))return false;
        R3Adopted=Actual;R3ArchivedHead=B;Serial=1;AckedTx=int64(Actual.id.transaction);
        bAdmissionSent=true;bReady=true;bSnapshot=false;return true;
    }
    // Same-domain J2 handoff into the ordinary peer, after the existing
    // owner has verified the actual AP NP alignment and finished B.
    // No new admission, no second snapshot, no reset of serials.
    bool AdoptJ2Completed(APWGv3SandboxController& PC,const FNativeRegistry& Registry,
            const d32::terrain::j3::PeerPossession& Proof,
            const d32::terrain::j3::gp050join::Completed& Done,
            const d32::terrain::j3::gp050join::Pin& Actual,
            const d32::terrain::j3::gp050join::Barrier& Confirmed,
            const pwg::field::a2::j3wire::Identity& Identity,const pwg::j1::BoundLease& B){
        namespace C=d32::terrain::j3;
        const auto Objects=ObserveNativePossession(PC);
        if(!IsInGameThread()||!Owns(PC)||!Objects||!NativeOwner||*Objects!=*NativeOwner||
           Proof.connection!=Actual.connection||Registry.observe(Actual.connection,*Objects)!=Proof||
           !ProductOffer||Profile!=d32::wire::Profile::Legacy||Traversal!=d32::wire::TraversalReceipt::Version1||
           Active.isLegacy()||R3Adopted||bAdmissionSent||bReady||Serial||AckedTx||SentTx||
           !B||!B->source||B->id!=Confirmed.ready.content||
           !C::gp050join::C::receiptMatches(B,Confirmed.ready.head,Identity)||
           !Actual.matches(Identity)||Actual.world!=uint64_t(Admission.World)||
           Actual.scope.domain!=uint64_t(Admission.Epoch)||Actual.scope.field!=Actual.scope.domain||
           Actual.player!=uint64_t(Admission.Recipient)||Actual.pawnGeneration!=uint64_t(Member().Generation)||
           !Done.adoptHost(Actual,Confirmed,Identity,Subscription))return false;
        Serial=int64(Done.terminal().id.serial);AckedTx=int64(Confirmed.ready.head.tx);
        bAdmissionSent=true;bReady=true;bSnapshot=false;
        return true;
    }
    // Logout occurs after native unpossession. Match the immutable admitted
    // channel/controller/state/pawn identities, not a fresh possession query.
    bool MatchesDeparture(APWGv3SandboxController& PC,const FNativeObjects& Objects,
                          uint64_t Epoch,uint64_t Player,uint64_t Generation,d32::Key Capsule,uint64_t Tx)const{
        return IsInGameThread()&&AttachedReady()&&Installed(Tx)&&NativeOwner&&*NativeOwner==Objects&&
            Objects.controller==FWeakNativeObject(&PC)&&Owner.HasSameIndexAndSerialNumber(TWeakObjectPtr<APWGv3SandboxController>(&PC))&&
            uint64_t(Admission.Epoch)==Epoch&&uint64_t(Admission.Recipient)==Player&&
            uint64_t(Member().Generation)==Generation&&Capsule.epoch==Epoch&&uint64_t(Member().Capsule)==Capsule.id;
    }
    d32::wire::TraversalReceipt ReceiptMode()const noexcept{return Traversal;}
    void Close()noexcept{bClosed=true;bReady=false;Subscription.close();ClearTransfer();GripPin.clear();for(auto& T:TraversalTransfers)T.reset();for(auto& T:RetainedReachSources)T.reset();Owner.Reset();}
    bool Matches(APWGv3SandboxController& PC,const FPWGv3J3Admission& A)const{return Owns(PC)&&A==Admission;}
    std::optional<FPWGv3J3AttachedOffer> ResetOffer(APWGv3SandboxController& PC)const{
        if(!Owns(PC)||!AttachedReady()||!AttachedOffer)return {};
        return AttachedOffer;
    }
    bool Installed(uint64_t Tx)const noexcept{return bReady&&AckedTx>0&&uint64_t(AckedTx)==Tx&&!SentTx&&
        (!ProductOffer||(Subscription.live()&&!Subscription.needsSnapshot()));}
    bool AllowsMigratedGrip(const pwg::j1::BoundLease& B)const{
        auto* PC=Owner.Get();
        return IsInGameThread()&&PC&&Owns(*PC)&&B&&Profile==d32::wire::Profile::Legacy&&
            d32::wire::hasActions(Traversal)&&
            (Installed(B->id.content.nextTx)||!GripPin.view(B,uint64_t(Admission.Recipient)).empty());
    }
    bool PinGripCutover(const pwg::j1::BoundLease& B,const d32::wire::Packet& Packet,
                       const std::vector<d32::terrain::j3::gripcutover::Witness>& Grips,const d32::terrain::j3::Roster& Roster){
        auto* PC=Owner.Get();
        return IsInGameThread()&&PC&&Owns(*PC)&&B&&Profile==d32::wire::Profile::Legacy&&
            Traversal==d32::wire::TraversalReceipt::Version1&&Installed(B->id.content.baseTx)&&
            GripPin.pin(B,Packet,Grips,Roster,uint64_t(Admission.Recipient),TransportProfile());
    }
    bool PinNativeGripCutover(const pwg::j1::BoundLease& B,const d32::wire::Packet& Completed,const d32::wire::Packet& Packet,
                       const d32::terrain::j3::Roster& Roster){
        auto* PC=Owner.Get();
        return IsInGameThread()&&PC&&Owns(*PC)&&B&&Profile==d32::wire::Profile::Legacy&&ObjectContract&&
            Traversal==d32::wire::TraversalReceipt::Version2Owners&&Installed(B->id.content.baseTx)&&
            GripPin.pinNative(B,Completed,Packet,*ObjectContract,Roster,uint64_t(Admission.Recipient),TransportProfile());
    }
    // Called on GT only by the existing authority action owner after exact
    // profile/geometry/range validation. Queueing never starts the motor.
    // Far Hop presentation is not an ACK-able or scheduled action. Reuse
    // the authenticated bounded dependency channel, never the action queue.
    bool SendReachPreview(const d32::terrain::j3::TerrainActionDependency& D,
            const d32::terrain::j3::TerrainActionDependency& Held,const pwg::j1::BoundLease& B,uint64_t CurrentTick){
        namespace W=d32::terrain::j3::traversalwire;
        auto* PC=Owner.Get();
        if(!IsInGameThread()||Traversal!=d32::wire::TraversalReceipt::Version1||!PC||!Owns(*PC)||!B||
           !Installed(B->id.content.nextTx)||D.scope.world!=uint64_t(Admission.World)||D.scope.domainEpoch!=uint64_t(Admission.Epoch)||
           D.start!=CurrentTick)return false;
        const size_t I=D.scope.pawn==uint64_t(Admission.First.Player)?0:1;
        const auto& M=I?Admission.Second:Admission.First;
        if(D.scope.pawn!=uint64_t(M.Player)||D.scope.pawnEpoch!=uint64_t(M.Generation))return false;
        for(const auto& T:D.targets)if(T&&T->activation!=B->id)return false;
        const auto& Latest=TraversalTransfers[I];
        if(Latest&&D.sequence<=uint64_t(Latest->Tag.Sequence))return false;
        const auto Source=ReachSourceTag(D,Held,B,CurrentTick);
        if(!Source||Held.sequence!=D.predecessor||
           !(pwg::traversal::NativeAstReachAckMatches(Latest,*Source,B->id,CurrentTick)||
             pwg::traversal::NativeAstReachAckMatches(RetainedReachSources[I],*Source,B->id,CurrentTick)))return false;
        const auto Bytes=W::encodeReachPreview(D);if(!Bytes)return false;
        FPWGv3J3TraversalDependencyOffer Offer;Offer.Payload.Append(Bytes->data(),int32(Bytes->size()));
        if(!Offer.Valid())return false;
        PC->ClientJ3TraversalDependency(Offer);return true;
    }
    bool CancelReachPreview(const d32::terrain::j3::TerrainActionDependency& D){
        namespace W=d32::terrain::j3::traversalwire;
        auto* PC=Owner.Get();
        if(!IsInGameThread()||Traversal!=d32::wire::TraversalReceipt::Version1||!PC||!Owns(*PC)||
           D.scope.world!=uint64_t(Admission.World)||D.scope.domainEpoch!=uint64_t(Admission.Epoch))return false;
        const size_t I=D.scope.pawn==uint64_t(Admission.First.Player)?0:1;
        const auto& M=I?Admission.Second:Admission.First;
        if(D.scope.pawn!=uint64_t(M.Player)||D.scope.pawnEpoch!=uint64_t(M.Generation))return false;
        const auto Bytes=W::encodeReachCancel({D.scope,D.sequence});if(!Bytes)return false;
        FPWGv3J3TraversalDependencyOffer Offer;Offer.Payload.Append(Bytes->data(),int32(Bytes->size()));
        if(!Offer.Valid())return false;
        PC->ClientJ3TraversalDependency(Offer);return true;
    }
    bool QueueTraversal(const d32::terrain::j3::TerrainActionDependency& D,const pwg::j1::BoundLease& B,uint64_t CurrentTick,
        const d32::terrain::j3::traversalwire::NativeFrontWitness* Witness=nullptr,const d32::terrain::j3::traversalwire::StaticVaultWitness* VaultWitness=nullptr,
        const d32::terrain::j3::TerrainActionDependency* HeldSource=nullptr){
        namespace W=d32::terrain::j3::traversalwire;
        auto* PC=Owner.Get();
        if(!IsInGameThread()||!d32::wire::hasActions(Traversal)||!PC||!Owns(*PC)||!B||
           !Installed(B->id.content.nextTx)||D.scope.world!=uint64_t(Admission.World)||D.scope.domainEpoch!=uint64_t(Admission.Epoch)||
           D.start<=CurrentTick)return false;
        const size_t I=D.scope.pawn==uint64_t(Admission.First.Player)?0:1;
        const auto& M=I?Admission.Second:Admission.First;
        if(D.scope.pawn!=uint64_t(M.Player)||D.scope.pawnEpoch!=uint64_t(M.Generation))return false;
        for(const auto& T:D.targets)if(T&&T->activation!=B->id)return false;
        const auto Bytes=W::encode(D,Traversal);if(!Bytes)return false;
        if(Traversal==d32::wire::TraversalReceipt::Version2Owners){
            if(!ObjectContract)return false;
            if(D.nativeFront){if(VaultWitness||!Witness||!Witness->authorizes(*Bytes,B,CurrentTick))return false;}
            else if(Witness||!d32::terrain::j3::vaultRunAsset(D.asset)||!VaultWitness||!VaultWitness->authorizes(*Bytes,B,CurrentTick))return false;
        }else if(Witness||VaultWitness||D.nativeFront)return false;
        const auto Tag=TraversalAck(D,*Bytes);if(!Tag.Valid())return false;
        auto& Old=TraversalTransfers[I];
        if(Old&&Old->Tag==Tag)return true;
        if(Old&&(D.sequence<=Old->Tag.Sequence||(!Old->Acked&&CurrentTick<Old->Start)))return false;
        FTraversalTransfer Next;Next.Tag=Tag;Next.Activation=B->id;Next.Start=D.start;Next.Expires=D.expires;
        Next.Offer.Payload.Append(Bytes->data(),int32(Bytes->size()));
        if(!Next.Offer.Valid())return false;
        auto& Retained=RetainedReachSources[I];
        const auto Source=Traversal==d32::wire::TraversalReceipt::Version1&&HeldSource?
            ReachSourceTag(D,*HeldSource,B,CurrentTick):std::nullopt;
        if(Source)pwg::traversal::NativeAstRetainReachAck(Retained,Old,*Source,B->id,CurrentTick);
        else Retained.reset();
        Old=std::move(Next);return true;
    }
    bool TraversalReady(const d32::terrain::j3::TerrainActionDependency& D,const pwg::j1::BoundLease& B,uint64_t Tick)const{
        auto* PC=Owner.Get();if(!PC||!Owns(*PC)||!B||!Installed(B->id.content.nextTx)||Tick>D.start)return false;
        auto Bytes=d32::terrain::j3::traversalwire::encode(D,Traversal);if(!Bytes)return false;
        const auto Tag=TraversalAck(D,*Bytes);
        const bool bAccepted=std::any_of(TraversalTransfers.begin(),TraversalTransfers.end(),[&](const auto& T){
            return T&&T->Sent&&T->Acked&&T->Tag==Tag&&T->Activation==B->id&&T->Start==D.start;
        });
        if(!bAccepted&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040WorldMetrics"))){
            int32 Match=0,Sent=0,Acked=0;
            for(const auto& T:TraversalTransfers)if(T&&T->Tag==Tag&&T->Activation==B->id&&T->Start==D.start){
                ++Match;Sent+=int32(T->Sent);Acked+=int32(T->Acked);
            }
            UE_LOG(LogTemp,Display,TEXT("GP040_TRAVERSAL_READY_MISS sequence=%llu tick=%llu start=%llu match=%d sent=%d acked=%d"),
                (unsigned long long)D.sequence,(unsigned long long)Tick,(unsigned long long)D.start,Match,Sent,Acked);
        }
        return bAccepted;
    }
    bool AckTraversal(APWGv3SandboxController& PC,const FPWGv3J3TraversalDependencyAck& Ack){
        if(!IsInGameThread()||!d32::wire::hasActions(Traversal)||!Owns(PC)||!Ack.Valid()||
           !Installed(Ack.Transaction))return false;
        for(auto& T:TraversalTransfers)if(T&&T->Sent&&T->Tag==Ack){T->Acked=true;return true;}
        return false;
    }
    bool Ready(APWGv3SandboxController& PC,int32 Epoch,uint8 Protocol=0,const FPWGv3J3ProductOffer* Product=nullptr){
        if(bool(ProductOffer)!=bool(Product)||(Product&&PWGv3J3UE::DecodeGP050Offer(*Product)!=*ProductOffer))return false;
        const uint8 Expected=ExpectedTraversalProtocol();
        if(Profile!=d32::wire::Profile::Legacy||!Owns(PC)||!bAdmissionSent||Epoch!=Admission.Epoch||Protocol!=Expected)return false;
        if(Expected)UE_LOG(LogTemp,Display,TEXT("GP040_NP_AGREED epoch=%d protocol=%u"),Epoch,uint32(Protocol));
        bReady=true;return true;
    }
    bool ReadyAttached(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Echo){
        if(Profile!=d32::wire::Profile::Attached||!AttachedOffer||!Owns(PC)||!bAdmissionSent||!(Echo==*AttachedOffer))return false;
        bReady=true;UE_LOG(LogTemp,Display,TEXT("J3H_READY player=%d epoch=%d protocol=5"),Admission.Recipient,Admission.Epoch);return true;
    }
    bool AttachedReady()const noexcept{return Profile==d32::wire::Profile::Attached&&bReady&&!bClosed;}
    bool AckPart(APWGv3SandboxController& PC,int64 S,uint16 I){
        if(!Owns(PC)||S<=0)return false;
        if(ProductOffer&&Subscription.classifyWire(uint64_t(S))==d32::terrain::j3::gp050::SubscriptionAdmission::Stale)return true;
        using Ack=d32::terrain::j3::AckProgress;
        const auto result=Window.ack(uint64_t(S),I);
        if(result==Ack::Invalid)return false;
        if(!Active.isLegacy()&&result==Ack::Progress)Deadline=Clock::now()+std::chrono::seconds(10);
        if(result==Ack::Complete){
            const auto now=Clock::now();
            UE_LOG(LogTemp,Display,TEXT("J3_FIELD_ACK_ALL serial=%lld tx=%lld transfer_ms=%.3f"),Serial,SentTx,std::chrono::duration<double,std::milli>(now-TransferStart).count());
            Payload.clear();Cutover.clear();Deadline=now+std::chrono::seconds(30);
        }
        return true;
    }
    bool AckInstalled(APWGv3SandboxController& PC,int64 S,int64 Tx){
        if(!Owns(PC)||S<=0||Tx<=0)return false;
        if(ProductOffer&&Subscription.classifyWire(uint64_t(S))==d32::terrain::j3::gp050::SubscriptionAdmission::Stale)return true;
        if(S!=Serial)return false;
        if(!SentTx)return Tx==AckedTx;
        if(Tx!=SentTx||!Window.complete())return false;
        UE_LOG(LogTemp,Display,TEXT("J3_FIELD_INSTALL_MS serial=%lld tx=%lld elapsed_ms=%.3f"),Serial,SentTx,std::chrono::duration<double,std::milli>(Clock::now()-TransferStart).count());
        auto NextSubscription=Subscription;
        if(ProductOffer&&!NextSubscription.installedWire(uint64_t(S),bSentSnapshot))return false;
        if(!GripPin.installed(uint64_t(Tx)))return false;
        Subscription=NextSubscription;
        AckedTx=Tx;ClearTransfer();Retries=0;bSnapshot=false;
        UE_LOG(LogTemp,Display,TEXT("J3_SERVER_CLIENT_INSTALLED player=%d tx=%lld serial=%lld"),Admission.Recipient,Tx,S);
        return true;
    }
    bool AckResetSnapshot(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Offer,int64 S,int64 Tx,
                          const TArray<uint8>& Field,const TArray<uint8>& Receipt){
        // Unlike ordinary idempotent install ACK, this permit is one-shot.
        if(!bResetSnapshotSent||!AttachedOffer||!(*AttachedOffer==Offer)||!Owns(PC)||!bSnapshot||S!=1||S!=Serial||Tx!=1||SentTx!=Tx||
           !Window.complete()||Field.Num()!=32||Receipt.Num()!=32||
           !std::equal(Digest.begin(),Digest.end(),Field.GetData())||!std::equal(CutoverDigest.begin(),CutoverDigest.end(),Receipt.GetData()))return false;
        return AckInstalled(PC,S,Tx);
    }
    bool Resync(APWGv3SandboxController& PC,int64 S){
        if(!Owns(PC)||!bReady||!SentTx||S!=Serial||Retries>=2)return false;
        if(ProductOffer&&!Subscription.resubscribeWire(uint64_t(S),Active))return false;
        if(ProductOffer)UE_LOG(LogTemp,Display,TEXT("GP050_SUBSCRIPTION_BEGIN role=host generation=%llu first_serial=%llu"),
            (unsigned long long)Subscription.generation(),(unsigned long long)Subscription.firstSerial());
        ++Retries;UE_LOG(LogTemp,Display,TEXT("J3_SERVER_RESYNC serial=%lld tx=%lld attempt=%d"),Serial,SentTx,int32(Retries));ClearTransfer();bSnapshot=true;
        return true;
    }
    // Tick on game thread. A bounded four-part credit window, then await
    // exact local installation ACK. Never enqueue the whole snapshot.
    using CanonicalObserver=std::function<void(const pwg::j1::BoundLease&,Kind,const std::vector<uint8_t>&)>;
    template<class Capture> bool Pump(const pwg::j1::BoundLease& B,Capture&& CaptureCurrent,bool CanPublish=true,bool bResetProof=false,
                                      const CanonicalObserver& ObserveCanonical={}){
        auto* PC=Owner.Get();
        if(!PC||!Owns(*PC)||!B||!B->source)return false;
        const auto& id=B->id.content;
        const auto FieldEpoch=R3Adopted?R3Adopted->id.fieldEpoch:uint64_t(Admission.Epoch);
        const bool Archive=R3Adopted&&B==R3ArchivedHead&&id.nextTx==R3Adopted->id.transaction;
        if(id.request.world!=uint64_t(Admission.World)||id.request.fieldEpoch!=FieldEpoch||
           (!Archive&&id.request.domainEpoch!=uint64_t(Admission.Epoch))||
           (R3Adopted&&!Archive&&id.nextTx<=R3Adopted->id.transaction)||id.nextTx>uint64_t(MAX_int64))return false;
        const auto now=Clock::now();
        if(PreparedOffer&&bResetProof)return false; // no initial reset offer fabricated for adopted peer
        if(PreparedOffer&&!bPreparedActivationSent){
            // Pair was committed on the common tick by the owner. Never
            // send activation from the ACK handler or native callback.
            // No activation on an incomplete current receipt. Let the
            // existing client deadline and ordinary exact Pair logout
            // handle a missing grant, not an unconditional host stop.
            if(!CanPublish||!PreparedReceipt||!Installed(id.nextTx)||B->id!=PreparedOffer->Field.activation)return true;
            try{
                auto Current=CaptureCurrent(uint64_t(Admission.Recipient));
                if(!Current||Current->seed.frame<uint64_t(PreparedReceipt->Output.Frame)||
                   Current->seed.epoch!=uint64_t(PreparedReceipt->Epoch)||
                   Current->seed.revision!=uint64_t(PreparedReceipt->Revision)||
                   Current->geometry.transaction!=id.nextTx||Current->geometry.digest!=id.digest||
                   Current->seed.ownPlayer!=uint64_t(Admission.Recipient))return true;
            }catch(...){return true;}
            bPreparedActivationSent=true;
            PC->ClientJ3PreparedActivated(*PreparedReceipt);
        }
        if(!bAdmissionSent){
            if(ProductOffer)PC->ClientJ3ProductAdmission(Admission,ExpectedTraversalProtocol(),PWGv3J3UE::EncodeGP050Offer(*ProductOffer));
            else if(AttachedOffer)PC->ClientJ3AttachedAdmission(*AttachedOffer);
            else if(const uint8 Protocol=ExpectedTraversalProtocol())PC->ClientJ3TraversalAdmission(Admission,Protocol);
            else PC->ClientJ3Admission(Admission);
            bAdmissionSent=true;
            Deadline=now+std::chrono::seconds(30);return true;
        }
        if(!bReady)return now<Deadline;
        if(!CanPublish)return now<Deadline;
        if(Installed(id.nextTx)){
            // Actor pump only, at most one small reliable RPC each call.
            for(auto& T:TraversalTransfers)if(T&&!T->Sent&&T->Activation==B->id){
                PC->ClientJ3TraversalDependency(T->Offer);T->Sent=true;break;
            }
            return true;
        }
        if(!Active.isLegacy()){
            if(!ScaledTransaction||id.nextTx>ScaledTransaction){
                ScaledTransaction=id.nextTx;ScaledTransactionStart=now;
            }
            if(id.nextTx!=ScaledTransaction||now-ScaledTransactionStart>=std::chrono::seconds(pwg::j3pace::ProgressWindow::HardSeconds))return false;
        }
        if(SentTx){
            if(uint64_t(SentTx)!=id.nextTx)return false;
            if(now>=Deadline){
                // Product only: bounded grace for the exact existing
                // resync RPC after receiver idle loss. No more payload sends.
                return bool(ProductOffer)&&now<Deadline+std::chrono::seconds(pwg::j3transport::IdleSeconds);
            }
            if(Window.complete())return true;
        }else{
            if(Serial==MAX_int64||id.nextTx<=uint64_t(AckedTx))return false;
            const auto kind=!bSnapshot&&(!ProductOffer||!Subscription.needsSnapshot())&&AckedTx>0&&uint64_t(AckedTx)==id.baseTx?Kind::Delta:Kind::Snapshot;
            // Pure bounded encode once per field commit; no UObject access.
            // Measured game-thread encode cost remains a runtime pilot item.
            const auto EncodeStart=Clock::now();auto bytes=Codec::encode(B,kind,Active,bool(ProductOffer));
            uint64_t ReceiptFrame=0;
            static_assert(FPWGv3J3Part::MaxCutover==d32::terrain::j3::CutoverReceiptMax);
            if(GripPin.pending()){
                const auto pinned=GripPin.view(B,uint64_t(Admission.Recipient));
                if(pinned.empty()||bResetProof)return false;
                Cutover.assign(pinned.begin(),pinned.end());ReceiptFrame=GripPin.frame();
            }else{
                auto receipt=CaptureCurrent(uint64_t(Admission.Recipient));
                if(!receipt||receipt->geometry.transaction!=id.nextTx||receipt->geometry.digest!=id.digest||
                   receipt->geometry.world!=id.request.world||receipt->seed.epoch!=id.request.domainEpoch||
                   receipt->seed.ownPlayer!=uint64_t(Admission.Recipient))return false;
                if(ObjectContract){
                    const d32::terrain::j3::Roster Expected{{
                        {uint64_t(Admission.First.Player),uint64_t(Admission.First.Generation),{uint64_t(Admission.Epoch),uint64_t(Admission.First.Capsule)},Admission.First.Radius,Admission.First.Half,Admission.First.Mass},
                        {uint64_t(Admission.Second.Player),uint64_t(Admission.Second.Generation),{uint64_t(Admission.Epoch),uint64_t(Admission.Second.Capsule)},Admission.Second.Radius,Admission.Second.Half,Admission.Second.Mass}}};
                    if(!ObjectContract->descriptor(*receipt,Expected,uint64_t(Admission.Recipient)))return false;
                }
                auto topology=d32::wire::encode(*receipt,Profile,TransportProfile(),Traversal);
                if(!topology||topology->size()>pwg::j3transport::cutover(TransportProfile()))return false;
                Cutover=std::move(*topology);ReceiptFrame=receipt->seed.frame;
            }
            if(bResetProof){
                if(Profile!=d32::wire::Profile::Attached||kind!=Kind::Snapshot||id.nextTx!=1||Serial!=0)return false;
                CutoverDigest=d32::terrain::j3::payloadHash(Cutover);bResetSnapshotSent=true;
            }
            if(!bytes||bytes->empty()||bytes->size()>pwg::j3transport::field(TransportProfile()))return false;
            FString ContentDigest;for(auto Byte:id.digest)ContentDigest+=FString::Printf(TEXT("%02x"),uint32(Byte));
            UE_LOG(LogTemp,Display,TEXT("J3_SERVER_CONTENT tx=%llu digest=%s"),(unsigned long long)id.nextTx,*ContentDigest);
            const auto rawSize=bytes->size();
            // The explicit host J1 pilot reuses the already canonical
            // immutable bytes. Never authorize a peer or alter this transfer.
            if(ObserveCanonical)ObserveCanonical(B,kind,*bytes);
            const bool repair=kind==Kind::Snapshot&&id.nextTx>1;
            const bool attached=Profile==d32::wire::Profile::Attached;
            const bool ordinaryLegacyInitial=Profile==d32::wire::Profile::Legacy&&
                pwg::j3pace::scope(true,bool(PreparedOffer),bResetProof,Serial+1,int64(id.nextTx));
            const bool initialPacked=kind==Kind::Snapshot&&id.nextTx==1&&(attached||ordinaryLegacyInitial);
            auto packed=d32::terrain::j3::packRepairField(*bytes,
                d32::terrain::j3::fieldPackingAllowed(kind==Kind::Snapshot,id.nextTx,attached,ordinaryLegacyInitial,TransportProfile()),TransportProfile());
            if(!packed)return false;
            namespace Compact=d32::terrain::j3::npcompact;
            if(Compact::transferScope(Profile,TransportProfile(),Traversal,id.nextTx)&&kind==Kind::Delta){
                auto local=Compact::packTransfer(*bytes,Compact::FieldMagic,8,Compact::LocalCap);
                if(local&&local->size()<packed->size())packed=std::move(local);
                auto projection=pwg::field::a2::J3FieldCodec::projectDelta(*bytes,Active);
                auto derived=projection?Compact::packTransfer(*projection,Compact::ProjectedFieldMagic,8,Compact::LocalCap):std::nullopt;
                if(derived&&derived->size()<packed->size()){
                    UE_LOG(LogTemp,Display,TEXT("GP040_PROJECTED_DELTA tx=%llu canonical=%d projection=%d wire=%d"),
                        (unsigned long long)id.nextTx,int32(bytes->size()),int32(projection->size()),int32(derived->size()));
                    packed=std::move(derived);
                }
                auto receipt=Compact::packTransfer(Cutover,Compact::CutoverMagic,d32::wire::HeaderBytes,pwg::j3transport::cutover(TransportProfile()));
                const bool owners=Compact::ownerTransferScope(Profile,TransportProfile(),Traversal,id.nextTx);
                auto zlib=owners?cutcompact::Pack(Cutover,pwg::j3transport::cutover(TransportProfile())):std::nullopt;
                if(zlib&&(!receipt||zlib->size()<receipt->size())){
                    UE_LOG(LogTemp,Display,TEXT("GP040_CUTOVER_ZLIB tx=%llu raw=%d packed=%d"),
                        (unsigned long long)id.nextTx,int32(Cutover.size()),int32(zlib->size()));
                    receipt=std::move(zlib);
                }
                // Single-part successor only: defer receipt shape expansion
                // until the same authenticated delta has been fully verified.
                if(owners&&packed->size()<=FPWGv3J3Part::MaxPart){
                    auto projected=d32::terrain::j3::projectedcutover::project(Cutover,B,Active);
                    auto z=projected?cutcompact::Pack(*projected,pwg::j3transport::cutover(TransportProfile()),cutcompact::ProjectedMagic):std::nullopt;
                    if(z&&(!receipt||z->size()<receipt->size())){
                        UE_LOG(LogTemp,Display,TEXT("GP040_PROJECTED_CUTOVER tx=%llu canonical=%d projection=%d wire=%d"),
                            (unsigned long long)id.nextTx,int32(Cutover.size()),int32(projected->size()),int32(z->size()));
                        receipt=std::move(z);
                    }
                }
                if(receipt){
                    UE_LOG(LogTemp,Display,TEXT("GP040_CUTOVER_COMPACT tx=%llu raw=%d packed=%d"),
                        (unsigned long long)id.nextTx,int32(Cutover.size()),int32(receipt->size()));
                    Cutover=std::move(*receipt);
                }
            }
            Payload=std::move(*packed);Digest=d32::terrain::j3::payloadHash(Payload);
            if(repair)UE_LOG(LogTemp,Display,TEXT("J3_REPAIR_PACK tx=%lld raw=%d wire=%d"),int64(id.nextTx),int32(rawSize),int32(Payload.size()));
            if(!Active.isLegacy())UE_LOG(LogTemp,Display,TEXT("GP031_SCALED_FIELD_PACK tx=%lld kind=%d raw=%d wire=%d version=%d"),
                int64(id.nextTx),int32(kind),int32(rawSize),int32(Payload.size()),(d32::terrain::j3::packedRepairField(Payload)||Compact::hasMagic(Payload,Compact::FieldMagic)||Compact::hasMagic(Payload,Compact::ProjectedFieldMagic))?int32(Payload[3]):0);
            if(initialPacked)UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_FIELD_PACK tx=%lld raw=%d packed=%d envelope=%d"),int64(id.nextTx),int32(rawSize),int32(Payload.size()),int32(d32::terrain::j3::packedRepairField(Payload)));
            SentTx=int64(id.nextTx);++Serial;
            bPacedInitial=!Active.isLegacy()||(initialPacked&&pwg::j3pace::scope(attached||ordinaryLegacyInitial,bool(PreparedOffer),bResetProof,Serial,SentTx));
            Count=uint16((Payload.size()+FPWGv3J3Part::MaxPart-1)/FPWGv3J3Part::MaxPart);
            if(ProductOffer&&!Subscription.observeWire(uint64_t(Serial),
                {id.nextTx,uint32_t(Payload.size()),Count,Digest}))return false;
            bSentSnapshot=kind==Kind::Snapshot;
            if(!Window.begin(uint64_t(Serial),Count))return false;
            TransferStart=Clock::now();Deadline=TransferStart+std::chrono::seconds(Active.isLegacy()?(bPacedInitial?30:10):10);
            if(PWGv3F6UE::Enabled())UE_LOG(LogTemp,Display,TEXT("GP031_F6_WIRE role=host tx=%lld serial=%lld phase=encode raw=%llu payload_capacity=%llu cutover_capacity=%llu"),
                SentTx,Serial,(unsigned long long)rawSize,(unsigned long long)Payload.capacity(),(unsigned long long)Cutover.capacity());
            UE_LOG(LogTemp,Display,TEXT("J3_FIELD_ENCODE serial=%lld elapsed_ms=%.3f window=%d"),Serial,std::chrono::duration<double,std::milli>(TransferStart-EncodeStart).count(),int32(d32::terrain::j3::FieldWindow));
            UE_LOG(LogTemp,Display,TEXT("J3_CUTOVER_SENT serial=%lld tx=%lld frame=%llu bytes=%d"),Serial,SentTx,(unsigned long long)ReceiptFrame,int32(Cutover.size()));
            UE_LOG(LogTemp,Display,TEXT("J3_SERVER_TRANSFER player=%d tx=%lld serial=%lld parts=%d bytes=%d snapshot=%d"),
                Admission.Recipient,SentTx,Serial,int32(Count),int32(Payload.size()),int32(kind==Kind::Snapshot));
        }
        auto MakePart=[&](uint16 Index){
            FPWGv3J3Part P;P.FieldProtocol=uint8(TransportProfile());
            P.World=Admission.World;P.Epoch=Admission.Epoch;P.Recipient=Admission.Recipient;P.Generation=Member().Generation;
            P.Serial=Serial;P.Transaction=SentTx;P.Total=int32(Payload.size());P.Index=Index;P.Count=Count;
            P.Digest.Append(Digest.data(),int32(Digest.size()));
            const size_t offset=size_t(Index)*FPWGv3J3Part::MaxPart;
            const size_t length=std::min(size_t(FPWGv3J3Part::MaxPart),Payload.size()-offset);
            P.Payload.Append(Payload.data()+offset,int32(length));
            if(Index==0)P.Cutover.Append(Cutover.data(),int32(Cutover.size()));
            return P;
        };
        if(bPacedInitial){
            using namespace pwg::j3pace;
            if(!IsInGameThread())return false;
            if(LastInitialSendFrame==GFrameCounter)return true;
            const auto Index=Window.peek();if(!Index)return true;
            if(InitialWire.IsEmpty()){
                auto P=MakePart(*Index);bool Ok=false;
                FMemoryWriter Writer(InitialWire);
                if(!P.NetSerialize(Writer,nullptr,Ok)||!Ok||Writer.IsError()||
                   InitialWire.Num()!=LogicalHeader+P.Payload.Num()+P.Cutover.Num())return false;
                InitialOffset=0;
                if(PWGv3F6UE::Enabled()&&*Index==0)UE_LOG(LogTemp,Display,TEXT("GP031_F6_WIRE role=host tx=%lld serial=%lld phase=fragment fragment_capacity=%llu"),
                    SentTx,Serial,(unsigned long long)InitialWire.GetAllocatedSize());
            }
            FPWGv3J3Part F;F.FieldProtocol=uint8(TransportProfile());
            F.World=Admission.World;F.Epoch=Admission.Epoch;F.Recipient=Admission.Recipient;F.Generation=Member().Generation;
            F.Serial=Serial;F.Transaction=SentTx;F.Total=int32(Payload.size());F.Index=*Index;F.Count=Count;
            F.Digest.Append(Digest.data(),int32(Digest.size()));
            F.FragmentTotal=InitialWire.Num();F.FragmentOffset=InitialOffset;
            const auto* Conn=PC->GetNetConnection();
            if(!Conn||Conn->IsClosingOrClosed()||Conn->GetConnectionState()!=USOCK_Open)return false;
            const int64 Queued=Conn->QueuedBits,Buffered=Conn->SendBuffer.GetNumBits();
            // The compact header varies with actual identity/offset. Measure
            // a minimum valid fragment; fixed-width N makes header invariant
            // for any selected payload at this offset.
            const int32 ProbeN=FMath::Min(MinSlice,F.FragmentTotal-InitialOffset);
            if(!F.FragmentValid(ProbeN))return false;
            F.Payload.Append(InitialWire.GetData()+InitialOffset,ProbeN);
            FBitWriter HeaderMeasure(0,true);bool HeaderOk=false;
            if(!F.NetSerialize(HeaderMeasure,nullptr,HeaderOk)||!HeaderOk||HeaderMeasure.IsError())return false;
            const int64 HeaderBits=HeaderMeasure.GetNumBits()-int64(ProbeN)*8;
            const int32 N=chooseSlice(F.FragmentTotal,InitialOffset,Conn->IsNetReady(),Queued,Buffered,
                Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead,HeaderBits,TransportProfile());
            if(!N){
                if(GFrameCounter%60==0)UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_PACE_DEFER serial=%lld part=%d offset=%d queued=%lld buffered=%lld bits=0 ready=%d"),
                    Serial,int32(*Index),InitialOffset,(long long)Queued,(long long)Buffered,int32(Conn->IsNetReady()));
                return true;
            }
            if(!F.FragmentValid(N))return false;
            F.Payload.Reset();F.Payload.Append(InitialWire.GetData()+InitialOffset,N);
            FBitWriter Measure(0,true);bool Ok=false;
            if(!F.NetSerialize(Measure,nullptr,Ok)||!Ok||Measure.IsError())return false;
            const int64 Bits=Measure.GetNumBits();
            if(Bits!=HeaderBits+int64(N)*8)return false;
            if(!budget(Conn->IsNetReady(),Queued,Buffered,Bits,Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead)){
                if(GFrameCounter%60==0)UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_PACE_DEFER serial=%lld part=%d offset=%d queued=%lld buffered=%lld bits=%lld ready=%d"),
                    Serial,int32(*Index),InitialOffset,(long long)Queued,(long long)Buffered,(long long)Bits,int32(Conn->IsNetReady()));
                return true; // no window credit/offset/ready change on defer
            }
            const bool Last=InitialOffset+N==F.FragmentTotal;
            if(Last&&Window.next()!=Index)return false; // original logical ACK only after entire part
            LastInitialSendFrame=GFrameCounter;
            InitialOffset+=N;
            UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_PACE_SEND serial=%lld part=%d offset=%d bytes=%d total=%d frame=%llu serialized_bits=%lld queued=%lld buffered=%lld packet_bound_bits=%lld reserve_bits=%lld"),
                Serial,int32(*Index),F.FragmentOffset,N,F.FragmentTotal,(unsigned long long)GFrameCounter,
                (long long)Bits,(long long)Queued,(long long)Buffered,
                (long long)(((Bits+RpcMarginBits+Buffered+7)/8+Conn->PacketOverhead)*8),(long long)MoverReserveBits);
            PC->ClientJ3Part(F);
            if(!Active.isLegacy())Deadline=Clock::now()+std::chrono::seconds(10);
            if(Last){InitialWire.Reset();InitialOffset=0;}
            return true;
        }
        while(auto Index=Window.next()){
            auto P=MakePart(*Index);
            if(!P.HeaderValid(P.Payload.Num())||!P.CutoverValid(P.Cutover.Num()))return false;
            PC->ClientJ3Part(P);
        }
        return true;
    }
};
}
