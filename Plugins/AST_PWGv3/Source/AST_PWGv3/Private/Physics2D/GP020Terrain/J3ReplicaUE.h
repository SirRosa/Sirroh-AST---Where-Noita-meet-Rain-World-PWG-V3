// UE game-thread client adapter. D-owned. No worker touches UObject or
// solver. The owning controller must supply authenticated recipient/generation,
// current roster and NP authority receipt; no activation until wired.
#pragma once
#include "J3ReplicaDomain32.h"
#include "R3CheckpointTransfer32.h"
#include "J3J2PartBridge32.h"
#include "WorldField/GP050/DomainBoundaryRecord.h"
#include "J3TransferWindow32.h"
#include "J3GP050Subscription32.h"
#include "WorldField/J3InitialPacing32.h"
#include "J3PreparedField32.h"
#include "J3CutoverReceipt32.h"
#include "J3FixedProfile32.h"
#include "J3RecoveredInitial32.h"
#include "F6MetricsUE.h"
#include "J3RepairPacking32.h"
#include "J3CutoverCompressionUE.h"
#include "J3ProjectedCutover32.h"
#include "J2ViewportUE.h"
#include "Components/SceneComponent.h"
#include "WorldField/PWGv3J1RenderUE.h"
#include <atomic>
namespace PWGv3J3UE {
namespace C=d32::terrain::j3;namespace F=pwg::field::a2;namespace J=pwg::j1;
class FReplica final {
    using Codec=F::J3FieldCodec;
    using Clock=std::chrono::steady_clock;
    const C::TransferId Channel;
    const F::j3wire::Identity Identity;
    const C::FixedProfile Contract;
    const std::optional<C::RecoveredInitialPin> Recovered;
    C::FieldAssembler Assembly;
    std::unique_ptr<C::PreparedFieldReceiver> PreparedField;
    std::unique_ptr<C::r3transfer::Receiver> R3Field;
    // Borrow the existing replica's identity/renderer; B owns only detached
    // content until the actual owner performs the native alignment.
    std::optional<C::gp050join::Pin> J2Pin;
    std::unique_ptr<C::gp050join::Receiver> J2Field;
    std::unique_ptr<C::gp050join::paced::Ingress> J2Ingress;
    std::optional<C::gp050join::Barrier> J2Barrier;
    bool bJ2Staged=false,bJ2LocallyAligned=false;
    uint64_t J2AlignedFrame=0;
    struct R3Mailbox {
        std::atomic<bool> done{false};
        std::optional<C::r3transfer::Receiver::Result> result;
    };
    std::shared_ptr<R3Mailbox> R3Work;
    C::R3ClientCheckpoint::Lease R3Verified;
    Clock::time_point R3PresentedDeadline{};
    bool bR3NeutralWindow=false;
    uint64_t PreparedPairFrame=0;
    bool bPreparedPairCommit=false;
    C::CutoverReceipt Cutover;
    std::optional<C::PartHeader> ProjectedCutoverHeader;
    d32::wire::Bytes ProjectedCutover;
    uint64_t PresentedSerial=0;
    Clock::time_point DecodeFinished{},StageStarted{};
    std::unique_ptr<C::ClientReplica> Domain;
    std::unique_ptr<TPWGv3TerrainViewportProbe<C::ClientReplica>> Viewport;
    struct Mailbox {std::atomic<bool> done{false};Codec::Decoded result;double elapsedMs=0;};
    std::shared_ptr<Mailbox> Work;
    Codec::Lease Verified;
    C::TransferId Transfer;
    d32::wire::Bytes Latest;
    uint64_t LatestFrame=0,LatestTx=0;
    uint64_t HeldFloorRender=MAX_uint64,HeldFloorConfirmed=0,HeldFloorTicks=0;
    int32 HeldFloorOrigin=INDEX_NONE;
    std::weak_ptr<J::BoundLease::element_type> HeldFloorBound;
    std::optional<C::ClientDomain::HeldFloorVisual> HeldFloorRead;
    d32::wire::Bytes HeldFloorBytes;
    C::TransferRecovery Recovery;
    C::gp050::SubscriptionFence Subscription;
    bool bInstallingSnapshot=false;
    pwg::j3pace::ProgressWindow ScaledProgress;
    Clock::time_point Deadline{};
    bool bClosed=false,bSnapshot=true;
    bool bFaultInitial=false,bFaultDelta=false,bInitialInjected=false,bDeltaInjected=false;
    void Close()noexcept{
        bClosed=true;const bool bPrepared=bool(PreparedField);PreparedField.reset();PreparedPairFrame=0;bPreparedPairCommit=false;
        if(R3Field){R3Field->close();R3Field.reset();R3Work.reset();R3Verified.reset();if(Domain)Domain->closeMembership();}
        if(J2Pin){J2Ingress.reset();if(J2Field)J2Field->abort(*J2Pin);J2Field.reset();J2Barrier.reset();J2Pin.reset();
            bJ2Staged=false;bJ2LocallyAligned=false;J2AlignedFrame=0;if(Domain)Domain->closeMembership();}
        Recovery.close();Subscription.close();Assembly.discard();Cutover.discard();ProjectedCutoverHeader.reset();ProjectedCutover.clear();
        if(Domain){if(bPrepared)Domain->closeMembership();else Domain->suspend();}
        Verified={};Latest.clear();
    }
public:
    pwg::j3transport::Profile TransportProfile()const{return Identity.active.isLegacy()?pwg::j3transport::Profile::Legacy:pwg::j3transport::Profile::Scaled;}
    FReplica(AActor& Owner,C::TransferId ChannelId,F::j3wire::Identity Id,
             uint16_t Bottom,uint16_t Thickness,uint16_t Half,bool FaultInitial=false,bool FaultDelta=false,
             std::shared_ptr<const C::AttachedAdmission> Attached={},d32::wire::Profile Selected=d32::wire::Profile::Legacy,
             d32::wire::Profile Peer=d32::wire::Profile::Legacy,
             std::optional<C::RecoveredInitialPin> RecoveredPin={},
             d32::wire::TraversalReceipt Traversal=d32::wire::TraversalReceipt::Disabled,
             d32::wire::ActionResolver Resolve={},
             std::shared_ptr<C::gripcutover::IndexOwner> GripIndex={},C::gripcutover::ProfileLookup GripProfile={},
              std::shared_ptr<const C::ObjectAdmission> Objects={},
              std::optional<d32::wire::TraversalReceipt> PeerTraversal={}):
        Channel(ChannelId),Identity(std::move(Id)),Contract(ChannelId,std::move(Attached),Selected,Peer,Identity.active.isLegacy()?pwg::j3transport::Profile::Legacy:pwg::j3transport::Profile::Scaled,Traversal,PeerTraversal.value_or((Traversal==d32::wire::TraversalReceipt::Version2Owners||d32::wire::hasSteps(Traversal))?d32::wire::TraversalReceipt::Disabled:Traversal),Resolve,Objects),Recovered(std::move(RecoveredPin)),Assembly(ChannelId,Identity.active.isLegacy()?pwg::j3transport::Profile::Legacy:pwg::j3transport::Profile::Scaled),
        Cutover(ChannelId,Contract.attached(),Selected,Peer,Identity.active.isLegacy()?pwg::j3transport::Profile::Legacy:pwg::j3transport::Profile::Scaled,Traversal,Objects),
        Recovery(Identity.active.isLegacy()?pwg::j3transport::Profile::Legacy:pwg::j3transport::Profile::Scaled),
        ScaledProgress(Recovered?pwg::j3pace::ProgressWindow::Start::RecoveredTX2:pwg::j3pace::ProgressWindow::Start::Fresh),bFaultInitial(FaultInitial),bFaultDelta(FaultDelta){
        if(!IsInGameThread()||Owner.GetNetMode()!=NM_Client||!Identity.valid()||
           !Channel.world||!Channel.fieldEpoch||!Channel.domainEpoch||!Channel.player||!Channel.pawnGeneration||
           Channel.world!=Identity.config.world||Channel.fieldEpoch!=Identity.fieldEpoch||Channel.domainEpoch!=Identity.domainEpoch)
            throw std::invalid_argument("J3 replica channel");
        if(Recovered&&(!Recovered->valid()||Identity.active.isLegacy()||Contract.attached()||Selected!=d32::wire::Profile::Legacy))
            throw std::invalid_argument("J3 recovered initial scope");
        if(Identity.generalizedMaterials&&
           !Subscription.BeginSubscription(1,1,Identity.active,Identity.active.owners(),Identity.active.resident()))
            throw std::invalid_argument("GP050 subscription closure");
        if(!Owner.GetRootComponent()){
            auto* Root=NewObject<USceneComponent>(&Owner,NAME_None,RF_Transient);
            if(!Root)throw std::runtime_error("J3 replica scene root");
            Owner.SetRootComponent(Root);Owner.AddInstanceComponent(Root);Root->RegisterComponent();
        }
        using Probe=TPWGv3TerrainViewportProbe<C::ClientReplica>;
        if(!Probe::PrepareScene(Owner))throw std::runtime_error("J3 replica scene admission");
        auto Renderer=PWGv3J1UE::CreateReplicaRenderer(Owner,Identity.active);
        if(!Renderer)throw std::runtime_error("J3 replica renderer");
        Domain=std::make_unique<C::ClientReplica>(Channel.player,std::move(Renderer),false,true,Contract.attached(),Contract.profile(),Contract.profile(),Identity.active,Traversal,PeerTraversal.value_or((Traversal==d32::wire::TraversalReceipt::Version2Owners||d32::wire::hasSteps(Traversal))?d32::wire::TraversalReceipt::Disabled:Traversal),std::move(Resolve),std::move(GripIndex),std::move(GripProfile),std::move(Objects),Identity.generalizedMaterials);
        Viewport=std::make_unique<Probe>(Owner,Bottom,Thickness,Half);
    }
    // The existing owning client callback must independently establish
    // actual local connection/possession, accepted profile, server session
    // and initial durable head before arming. Never arm from a fragment.
    bool ArmJ2Product(const C::gp050join::Pin& Pin,const F::f5::Receipt& TrustedBase){
        if(!IsInGameThread()||!Healthy()||J2Pin||R3Field||PreparedField||Recovered||Contract.attached()||
           Contract.profile()!=d32::wire::Profile::Legacy||!Identity.generalizedMaterials||Identity.active.isLegacy()||
           !Pin.clientEndpoint()||!Pin.matches(Identity)||!C::sameChannel(Channel,Pin.id(0,TrustedBase.tx))||
           Domain->committedRoot()||Domain->busy()||Work||Verified||Recovery.current()||LatestFrame)return false;
        try{
            auto Field=std::make_unique<C::gp050join::Receiver>(Pin,Identity,TrustedBase);
            auto Ingress=std::make_unique<C::gp050join::paced::Ingress>(Pin,*Field);
            J2Pin=Pin;J2Field=std::move(Field);J2Ingress=std::move(Ingress);return true;
        }catch(...){return false;}
    }
    std::optional<C::gp050join::Ready> J2Ready(const C::gp050join::Pin& Actual)const{
        return IsInGameThread()&&Healthy()&&J2Pin&&Actual==*J2Pin&&J2Ingress&&J2Field&&!J2Field->expired(Clock::now())?
            J2Ingress->ready():std::nullopt;
    }
    bool ExpectJ2Barrier(const C::gp050join::Pin& Actual,const C::gp050join::Barrier& Barrier){
        if(!IsInGameThread()||!Healthy()||!J2Pin||Actual!=*J2Pin||!J2Ingress||J2Barrier||
           !J2Ingress->expectBarrier(Barrier))return false;
        J2Barrier=Barrier;return true;
    }
    C::gp050join::paced::Ingress::Outcome ReceiveJ2Fragment(
            const C::gp050join::Pin& Actual,const C::PartHeader& Header,int32 Offset,
            std::span<const uint8_t> Bytes,const C::Roster& Roster){
        namespace X=C::gp050join;
        if(!IsInGameThread()||!Healthy()||!J2Pin||Actual!=*J2Pin||!J2Ingress||bJ2Staged)return {};
        if(!Actual.clientEndpoint())return {};
        auto Result=J2Ingress->push(Actual.client,Actual.scope,Header,Offset,Bytes,
            [&](const X::Barrier& B,const J::Root& Root,std::span<const uint8_t> Native){
                auto Packet=Contract.decode(Native,Roster);
                return J2Barrier&&B==*J2Barrier&&Root&&F::j3wire::rootHash(*Root)==B.ready.head.root&&
                   Packet&&Packet->seed.frame==B.domainTick&&Packet->seed.revision==B.rosterRevision&&
                   Packet->geometry.transaction==B.ready.head.tx&&Packet->seed.epoch==Actual.scope.domain;
            });
        if(Result.result==X::Result::Abort)Close();
        return Result;
    }
    bool J2Presented(const C::gp050join::Pin& Actual)const noexcept{
        return IsInGameThread()&&Healthy()&&J2Pin&&Actual==*J2Pin&&J2Barrier&&bJ2Staged&&
            Domain->presentationReady()&&Bound()&&Bound()->id==J2Barrier->ready.content;
    }
    // Called only at the actual authoritative NP correction callsite after
    // checking native frame, Mover start pose/velocity and actual local
    // possession. Reliable barrier data never invokes this method.
    bool AlignJ2NativeAuthority(const C::gp050join::Pin& Actual,std::span<const uint8_t> Bytes,const C::Roster& Roster){
        if(!J2Presented(Actual)||bJ2LocallyAligned||!J2Field||J2Field->expired(Clock::now()))return false;
        auto P=Contract.decode(Bytes,Roster);
        if(!P||P->seed.frame<J2Barrier->domainTick||(J2AlignedFrame&&P->seed.frame<=J2AlignedFrame)||P->seed.revision!=J2Barrier->rosterRevision||
           P->geometry.transaction!=J2Barrier->ready.head.tx)return false;
        try{
            d32::wire::Bytes Copy(Bytes.begin(),Bytes.end());
            if(!Domain->alignAuthority(Bytes,Roster))return false;
            Latest=std::move(Copy);LatestFrame=P->seed.frame;LatestTx=P->geometry.transaction;J2AlignedFrame=LatestFrame;
            return true;
        }catch(...){Close();return false;}
    }
    const std::optional<C::gp050join::Barrier>& J2BarrierWitness()const noexcept{return J2Barrier;}
    bool J2LocalFinished()const noexcept{return bJ2LocallyAligned;}
    // Only the existing AP prediction callback supplies this actual NP
    // input. Before local readback, advance one neutral frame from a real
    // authority correction; after readback allow neutral continuation
    // without enabling ordinary input, tools or traversal.
    std::optional<C::ClientReplica::ProductNeutralOutput> J2NeutralStep(
            const C::gp050join::Pin& Actual,std::span<const uint8_t> Bytes,
            const C::Roster& Roster,bool bAuthority){
        if(!J2Presented(Actual)||!J2Field||J2Field->expired(Clock::now()))return {};
        const auto P=Contract.decode(Bytes,Roster);
        if(!P||P->seed.frame<J2Barrier->domainTick||P->seed.revision!=J2Barrier->rosterRevision||
           P->geometry.transaction!=J2Barrier->ready.head.tx||P->seed.frame>=INT32_MAX)return {};
        if(!bJ2LocallyAligned){
            if(!bAuthority||!AlignJ2NativeAuthority(Actual,Bytes,Roster))return {};
            return Domain->productNeutralAdvance(*J2Barrier,P->seed.frame,Roster);
        }
        // Domain is aligned, but FReplica::Interactive remains false.
        if(bAuthority){
            if(!Domain->alignAuthority(Bytes,Roster))return {};
        }else if(!Domain->alignExact(Bytes,Roster))return {};
        const auto I=std::find_if(Roster.begin(),Roster.end(),[&](const auto& M){
            return M.player==Actual.player&&M.generation==Actual.pawnGeneration;
        });
        if(I==Roster.end()||!Domain->advance(d32::Input{I->capsule,0,0,false},Roster))return {};
        const auto* Next=Domain->gameplay(Roster);
        if(!Next||Next->frame!=P->seed.frame+1||Next->revision!=J2Barrier->rosterRevision)return {};
        return C::ClientReplica::ProductNeutralOutput{*Next,Domain->ground(I->capsule,Roster)};
    }
    // After the existing local Mover finalizer has observed the exact NP
    // output; VerifyOutput must be the real native owner's witness, not a
    // control message, client flag or synthetic assertion. No live caller yet.
    template<class VerifyOutput> bool FinishJ2LocalAlignment(const C::gp050join::Pin& Actual,VerifyOutput&& Verify){
        if(!J2Presented(Actual)||!J2Field||bJ2LocallyAligned||!J2AlignedFrame||
           !Verify(*J2Barrier,J2AlignedFrame,Latest)||J2Field->expired(Clock::now()))return false;
        if(!Domain->finishProductJoin(*J2Field,Actual,*J2Barrier)){Close();return false;}
        const auto& Done=J2Field->completed();
        if(!Done||!Done->adoptClient(Actual,*J2Barrier,Identity,Subscription,Recovery,ScaledProgress)){Close();return false;}
        Transfer=Done->terminal().id;PresentedSerial=Transfer.serial;
        bSnapshot=false;bInstallingSnapshot=false;bJ2LocallyAligned=true;
        J2Ingress.reset(); // keep immutable completed cursor until server release
        return true; // Interactive remains false
    }
    // Separate actual authority observation AFTER server's native member
    // and input release. The caller must verify the live native writer,
    // not use a reliable ACK as substitute for NP evidence.
    template<class VerifyRelease> bool ReleaseJ2Product(const C::gp050join::Pin& Actual,
            std::span<const uint8_t> Bytes,const C::Roster& Roster,VerifyRelease&& Verify){
        if(!J2Presented(Actual)||!bJ2LocallyAligned||!J2Field||J2Field->expired(Clock::now())||
           !Verify(*J2Barrier,J2AlignedFrame,Bytes))return false;
        auto P=Contract.decode(Bytes,Roster);
        if(!P||P->seed.frame<=J2AlignedFrame||P->seed.revision!=J2Barrier->rosterRevision||
           P->geometry.transaction!=LatestTx)return false;
        try{
            d32::wire::Bytes Copy(Bytes.begin(),Bytes.end());
            if(!Domain->alignAuthority(Bytes,Roster))return false;
            Latest=std::move(Copy);LatestFrame=P->seed.frame;
            J2Field.reset();J2Barrier.reset();J2Pin.reset();bJ2Staged=false;bJ2LocallyAligned=false;J2AlignedFrame=0;
            if(!Interactive()){Close();return false;}return true;
        }catch(...){Close();return false;}
    }
    // Existing native replica, same renderer/field owner; only a verified
    // fresh lifecycle offer from the owning controller can arm this mode.
    // The local archive identity is distinct from the ordinary live channel.
    bool ArmR3Checkpoint(const C::r3transfer::Pin& Pin,const F::j3wire::Identity& Archive,
        const F::f5::Receipt& Receipt,const pwg::gp050::fresh::Domain& Old,
        const pwg::gp050::fresh::FrameMap& Map,Clock::time_point Limit){
        if(!IsInGameThread()||!Healthy()||J2Pin||R3Field||PreparedField||Recovered||Contract.attached()||
           !Identity.generalizedMaterials||Identity.active.isLegacy()||!C::sameChannel(Channel,Pin.id)||
           !Pin.valid()||Domain->committedRoot()||Domain->busy()||Work||Verified||Recovery.current()||LatestFrame||
           !pwg::gp050::fresh::DomainBoundaryRecord::compatible(Archive,Identity,Old,Map.domain()))return false;
        try{R3Field=std::make_unique<C::r3transfer::Receiver>(Pin,Archive,Receipt,Old,Map,Limit);return true;}
        catch(...){return false;}
    }
    C::PartStatus ReceiveR3Checkpoint(const C::r3transfer::Pin& Actual,const C::PartHeader& H,
                                      std::span<const uint8_t> Bytes){
        if(!IsInGameThread()||!Healthy()||!R3Field||R3Work||R3Verified)return C::PartStatus::Rejected;
        const auto S=R3Field->accept(Actual,H,Bytes);
        if(S!=C::PartStatus::Complete)return S;
        auto Job=R3Field->take(Actual);
        if(!Job){Close();return C::PartStatus::Conflict;}
        try{
            R3Work=std::make_shared<R3Mailbox>();auto Mail=R3Work;
            // Pure immutable worker job; no UObject, field store or solver.
            auto CheckpointJob=std::make_shared<C::r3transfer::Receiver::Job>(std::move(*Job));
            auto Dispatch=PWGv3J1UE::CreateDispatcher();
            if(!Dispatch||!Dispatch([Mail,CheckpointJob]()mutable{
                Mail->result.emplace(std::move(*CheckpointJob).run());Mail->done.store(true,std::memory_order_release);
            })){Close();return C::PartStatus::Conflict;}
            return S;
        }catch(...){Close();return C::PartStatus::Conflict;}
    }
    bool R3CheckpointPresented(const C::r3transfer::Pin& Actual)const{
        return IsInGameThread()&&Healthy()&&R3Field&&R3Verified&&R3Field->pin()==Actual&&
            Domain->checkpointPresented(R3Verified,Actual.scope)&&!Domain->npAuthorized();
    }
    // The exact authenticated neutral permit starts the native alignment
    // phase, not the earlier presentation wait. A duplicate cannot renew it.
    bool BeginR3NeutralWindow(const C::r3transfer::Pin& Actual){
        if(!R3CheckpointPresented(Actual)||!R3PresentedDeadline.time_since_epoch().count()||
           Clock::now()>=R3PresentedDeadline)return false;
        if(!bR3NeutralWindow){
            const auto Limit=Domain->beginCheckpointWait(R3Verified,Actual.scope,true);
            if(!Limit)return false;
            bR3NeutralWindow=true;R3PresentedDeadline=*Limit;
        }
        return true;
    }
    // A real native authority correction, not the reliable permit alone,
    // supplies these bytes. Adopt the existing field and completed cursor
    // without re-CAS/re-rendering the archive. External input stays fenced
    // by the native FPWGv3J3Client until final authority activation.
    bool CommitR3Checkpoint(const C::r3transfer::Pin& Actual,std::span<const uint8_t> Bytes,const C::Roster& Roster){
        if(!bR3NeutralWindow||!R3CheckpointPresented(Actual)||!R3PresentedDeadline.time_since_epoch().count()||
           Clock::now()>=R3PresentedDeadline)return false;
        const auto P=Contract.decode(Bytes,Roster);
        const auto Done=R3Field->completed();
        if(!P||!Done||P->geometry.transaction!=Actual.id.transaction||!P->seed.frame)return false;
        try{
            d32::wire::Bytes Copy(Bytes.begin(),Bytes.end());
            if(!Domain->stageCheckpointPair(R3Verified,Actual.scope,Bytes,Roster))return false;
            if(!Domain->commitCheckpointPair(R3Verified,Actual.scope,Bytes,Roster)||
               !Done->adoptClient(Actual,Subscription,Recovery,ScaledProgress)){Close();return false;}
            Transfer=Actual.id;PresentedSerial=Transfer.serial;
            Latest=std::move(Copy);LatestFrame=P->seed.frame;LatestTx=P->geometry.transaction;
            bSnapshot=false;bInstallingSnapshot=false;R3Field.reset();R3Verified.reset();R3Work.reset();
            return Interactive();
        }catch(...){Close();return false;}
    }
    // Trusted receiver owner supplies exact independent reservation pins;
    // never arm from a part header or the received field bytes.
    bool ArmPreparedField(const C::PreparedFieldPin& Pin,Clock::time_point Limit){
        if(!IsInGameThread()||!Healthy()||J2Pin||PreparedField||R3Field||Contract.profile()!=d32::wire::Profile::Attached||
           !C::sameChannel(Channel,Pin.id)||Domain->committedRoot()||Domain->busy()||Work||Verified||
           Recovery.current()||LatestFrame)return false;
        const auto& A=Contract.attached();const auto& Cid=Pin.activation.content;
        if(!A||!A->fixedContent||*A->fixedContent!=Cid.digest||A->origin!=Cid.origin.revision||
           A->world!=Pin.id.world||A->fieldEpoch!=Pin.id.fieldEpoch||A->domainEpoch!=Pin.id.domainEpoch)return false;
        try{PreparedField=std::make_unique<C::PreparedFieldReceiver>(Pin,Identity,Limit);return true;}
        catch(...){return false;}
    }
    C::PartStatus ReceivePreparedField(const C::PartHeader& H,uint64_t Capsule,uint64_t Revision,
                                       std::span<const uint8_t> Bytes){
        if(!IsInGameThread()||!Healthy()||!PreparedField)return C::PartStatus::Rejected;
        auto S=PreparedField->accept(H,Capsule,Revision,Bytes);
        if(S!=C::PartStatus::Complete)return S;
        auto Lease=PreparedField->verified();
        // Same replica owner and unchanged absolute preparation deadline.
        // Final byte ACK only after actual canonical verification and staging
        // acceptance, NOT renderer-ready, CAS, display or NP authorization.
        if(!Lease||Domain->prepareAttachedField(Lease,PreparedField->pin().activation,
                PreparedField->deadline())!=J::Code::Pending){Close();return C::PartStatus::Conflict;}
        return S;
    }
    bool PreparedResourcesReady(const C::PreparedFieldPin& Expected){
        return IsInGameThread()&&Healthy()&&PreparedField&&PreparedField->pin()==Expected&&PreparedField->verified()&&
            !Domain->committedRoot()&&!Domain->npAuthorized()&&
            Domain->preparedFieldReady(Expected.activation);
    }
    bool PreparedFieldPresented(const C::PreparedFieldPin& Expected){
        return IsInGameThread()&&Healthy()&&PreparedField&&PreparedField->pin()==Expected&&PreparedField->verified()&&
            Domain->preparedFieldPresented(Expected.activation)&&!Domain->npAuthorized();
    }
    bool StagePreparedPair(const C::PreparedFieldPin& Expected,uint64_t Frame,
                           std::span<const uint8_t> Bytes,const C::Roster& Roster){
        if(PreparedPairFrame||!Frame||!PreparedFieldPresented(Expected)||
           Expected.revision>=uint64_t(MAX_int32)||Frame>uint64_t(MAX_int32))return false;
        auto P=Contract.decode(Bytes,Roster);
        if(!P||P->seed.frame!=Frame||P->seed.revision!=Expected.revision+1||
           P->seed.high!=Expected.capsule||P->geometry.transaction!=Expected.id.transaction||
           Frame<Expected.activation.activationTick||
           !C::npSyntax(*P,{int32(P->seed.epoch),int32(Frame),int32(P->seed.revision),
               int32(P->seed.geometryRevision),int32(P->seed.nativeOrigin),int32(Expected.capsule),true},Contract.profile())||
           !Domain->stagePreparedPair(PreparedField->verified(),Bytes,Roster))return false;
        PreparedPairFrame=Frame;return true;
    }
    // The existing owning server RPC must authorize the EXACT previously
    // staged offer after its matching ACK and native commit. No part ACK.
    bool PermitPreparedPairCommit(const C::PreparedFieldPin& Expected,uint64_t Frame){
        if(bPreparedPairCommit||!PreparedPairFrame||Frame!=PreparedPairFrame||
           !PreparedFieldPresented(Expected))return false;
        bPreparedPairCommit=true;return true;
    }
    // Only the native Mover call site may invoke after actual NP envelope,
    // pose, native frame and owner checks. Never called by transfer RPC.
    bool CommitPreparedPair(const C::PreparedFieldPin& Expected,std::span<const uint8_t> Bytes,const C::Roster& Roster){
        if(!bPreparedPairCommit||!PreparedPairFrame||!PreparedFieldPresented(Expected))return false;
        auto P=Contract.decode(Bytes,Roster);
        if(!P||P->seed.frame<PreparedPairFrame||P->seed.revision!=Expected.revision+1||
           P->seed.high!=Expected.capsule)return false;
        auto NextRecovery=Recovery;
        // Transfer serial is per new full-pair channel, NOT reservation
        // serial. CP14's actual fresh pair starts at serial 1.
        if(!NextRecovery.start(1))return false;
        try{
            d32::wire::Bytes AuthorityBytes(Bytes.begin(),Bytes.end());
            if(!Domain->commitPreparedPair(Bytes,Roster))return false;
            Recovery=NextRecovery;Transfer=Channel;Transfer.serial=1;Transfer.transaction=Expected.id.transaction;
            PresentedSerial=Transfer.serial;Latest=std::move(AuthorityBytes);LatestFrame=P->seed.frame;LatestTx=P->geometry.transaction;
            PreparedField.reset();PreparedPairFrame=0;bPreparedPairCommit=false;bSnapshot=false;
            return true; // Domain is still NP-unauthorized until normal Align
        }catch(...){Close();return false;}
    }
    const F::j3wire::Identity& J2Identity()const noexcept{return Identity;}
    const C::FixedProfile& ProfileContract()const noexcept{return Contract;}
    void CloseMembership()noexcept{Close();}
    bool Healthy()const noexcept{return !bClosed&&Domain&&Domain->healthy();}
    bool PresentationReady()const noexcept{return !J2Pin&&Healthy()&&!Recovery.waiting()&&!Work&&!Verified&&Domain->presentationReady()&&Bound()&&PresentedSerial==Transfer.serial&&PresentedSerial!=0;}
    bool Interactive()const noexcept{return PresentationReady()&&Domain->interactive()&&LatestTx==Bound()->id.content.nextTx&&
        (!Identity.generalizedMaterials||(Subscription.live()&&!Subscription.needsSnapshot()));}
    std::optional<uint64_t> GP050ToolDomainEpoch()const noexcept{
        const auto e=Interactive()?Domain->toolDomainEpoch():std::nullopt;
        return e&&*e==Channel.domainEpoch?e:std::nullopt;
    }
    bool AwaitGripDependency(std::span<const uint8_t> Bytes,uint8_t Protocol,const C::NPStamp& Stamp,const C::Roster& Roster){
        if(!IsInGameThread()||!Healthy()||J2Pin||PreparedField||R3Field||
           !Contract.awaitsGripDependency(Bytes,Protocol,Stamp,Roster,Bound(),ConfirmedFrame()))return false;
        Domain->suspend();return true;
    }
    // Called only for authenticated authority NP history (never local output).
    bool Authority(std::span<const uint8_t> Bytes,const C::Roster& Roster){
        if(!IsInGameThread()||!Healthy()||J2Pin||PreparedField||R3Field)return false;
        auto p=Contract.decode(Bytes,Roster);
        if(!p||(Recovered&&(!Recovered->authority(*p)||(!Domain->committedBound()&&p->geometry.transaction!=2))))return false;
        if(Contract.attached()&&Bound()&&!Domain->matchesCommittedAuthority(*p,Roster))return false;
        // A retired revision cannot update the actual AP watermark, even
        // while the fresh field is already displayed and NP has not aligned.
        if(Bound()&&p->geometry.transaction<Bound()->id.content.nextTx)return false;
        // Historical NP corrections are not the newest transfer receipt.
        if(p->seed.frame<LatestFrame)return p->geometry.transaction<=LatestTx;
        if(p->geometry.transaction<LatestTx)return false;
        if(p->seed.frame==LatestFrame&&LatestFrame&&
           (Latest.size()!=Bytes.size()||!std::equal(Bytes.begin(),Bytes.end(),Latest.begin())))return false;
        const bool NewRevision=LatestTx!=p->geometry.transaction;
        Latest.assign(Bytes.begin(),Bytes.end());LatestFrame=p->seed.frame;LatestTx=p->geometry.transaction;
        if(NewRevision)UE_LOG(LogTemp,Display,TEXT("J3_NP_RECEIPT_TX tx=%llu frame=%llu"),(unsigned long long)LatestTx,(unsigned long long)LatestFrame);
        // Older NP history can still arrive after transfer-local preparation
        // has published a successor. It may never suspend that newer field or
        // erase its resume barrier. Only a genuinely newer transaction closes.
        if(!Domain->committedBound()||Domain->committedBound()->id.content.nextTx<LatestTx){
            Domain->suspend();
        }
        return true;
    }
    // Complete bounded message only; one immutable decode job. On error
    // require explicit snapshot on a new transfer serial. Do not start a
    // replacement worker until the earlier one actually finished.
    C::PartStatus Part(const C::PartHeader& Header,std::span<const uint8_t> Bytes,std::span<const uint8_t> Receipt,const C::Roster& Roster){
        using S=C::PartStatus;
        if(!IsInGameThread()||!Healthy()||J2Pin||PreparedField||R3Field||!C::sameChannel(Channel,Header.id)||!C::partValid(Header,Bytes.size(),TransportProfile()))return S::Rejected;
        if(Recovered&&!Domain->committedBound()&&Header.id.transaction!=2)return S::Rejected;
        using Admit=C::TransferRecovery::Admit;
        if(Identity.generalizedMaterials){
            using Sub=C::gp050::SubscriptionAdmission;
            const auto a=Subscription.inspectWire(Header.id.serial,
                {Header.id.transaction,Header.total,Header.count,Header.digest});
            if(a==Sub::Stale)return S::Stale;
            if(a==Sub::Conflict)return S::Conflict;
            if(a==Sub::Rejected)return S::Rejected;
        }
        const auto admission=Recovery.classify(Header.id.serial);
        if(admission==Admit::Stale)return S::Stale;
        if(admission==Admit::Rejected)return S::Rejected;
        if(Work||Verified||Domain->busy())return admission==Admit::Current?S::Stale:S::Busy;
        if(admission==Admit::New){
            if(Contract.attached()&&!Contract.acceptsFirst(Header,Receipt,Roster))return S::Conflict;
            if(Header.index!=0||!Recovery.start(Header.id.serial))return S::Rejected;
            if(Identity.generalizedMaterials){
                if(!Subscription.observeWire(Header.id.serial,{Header.id.transaction,Header.total,Header.count,Header.digest}))return S::Conflict;
                bSnapshot|=Subscription.needsSnapshot();
            }
            const auto prior=Domain->committedBound();
            const uint64_t tx=prior?prior->id.content.nextTx:0;
            // A forward gap can only consume a full canonical snapshot.
            // Product profile is negotiated, not chosen from packet bytes.
            if(Identity.generalizedMaterials&&!Contract.attached()&&tx&&
               Header.id.transaction>tx&&Header.id.transaction-tx>1)bSnapshot=true;
            Cutover.discard();ProjectedCutoverHeader.reset();ProjectedCutover.clear();Domain->suspend();
        }
        d32::wire::Bytes expandedCutover;
        if(C::npcompact::hasMagic(Receipt,cutcompact::Magic)){
            if(bSnapshot||Header.index!=0||!C::npcompact::ownerTransferScope(Contract.profile(),TransportProfile(),
                C::npTraversal(Contract.protocol()),Header.id.transaction))return S::Conflict;
            auto decoded=cutcompact::Unpack(Receipt,pwg::j3transport::cutover(TransportProfile()));
            if(!decoded)return S::Conflict;
            expandedCutover=std::move(*decoded);Receipt=expandedCutover;
        }
        if(C::npcompact::hasMagic(Receipt,cutcompact::ProjectedMagic)){
            if(bSnapshot||Header.index||Header.count!=1||admission!=Admit::New||
               !C::npcompact::ownerTransferScope(Contract.profile(),TransportProfile(),C::npTraversal(Contract.protocol()),Header.id.transaction))return S::Conflict;
            auto decoded=cutcompact::Unpack(Receipt,pwg::j3transport::cutover(TransportProfile()),cutcompact::ProjectedMagic);
            if(!decoded)return S::Conflict;
            // Not admitted as a receipt. Store only bounded untrusted
            // transport bytes until exact verified field lease exists.
            ProjectedCutoverHeader=Header;ProjectedCutover=std::move(*decoded);
        }else{
            if(bSnapshot&&C::npcompact::hasMagic(Receipt,C::npcompact::CutoverMagic))return S::Conflict;
            if(!Cutover.part(Header,Receipt,Roster))return S::Conflict;
        }
        if(admission==Admit::New)UE_LOG(LogTemp,Display,TEXT("J3_CUTOVER_RECEIVED serial=%llu tx=%llu bytes=%d"),
            (unsigned long long)Header.id.serial,(unsigned long long)Header.id.transaction,int32(Receipt.size()));
        // Opt-in controlled *client refusal*, not claimed packet loss. Keep
        // actual reliable RPC traffic in flight; request a fresh snapshot and
        // prove retired fragments cannot affect it.
        const bool injectInitial=bFaultInitial&&!bInitialInjected&&Header.id.transaction==1&&Header.index==1;
        const bool injectDelta=bFaultDelta&&!bDeltaInjected&&Header.id.transaction>1&&Header.index==0;
        if(injectInitial||injectDelta){
            bInitialInjected|=injectInitial;bDeltaInjected|=injectDelta;
            bSnapshot=true;Domain->suspend();
            UE_LOG(LogTemp,Display,TEXT("J3_TEST_PART_REFUSED serial=%llu tx=%llu index=%d"),
                (unsigned long long)Header.id.serial,(unsigned long long)Header.id.transaction,int32(Header.index));
            return S::Conflict;
        }
        auto status=Assembly.accept(Header,Bytes);
        if(status==S::Expired||status==S::Conflict){bSnapshot=true;Domain->suspend();return status;}
        if(status==S::Pending||status==S::Complete){
            if(!Domain->committedBound()||Header.id.transaction>Domain->committedBound()->id.content.nextTx)Domain->suspend();
        }
        if(PWGv3F6UE::Enabled()&&(status==S::Complete||(admission==Admit::New&&status==S::Pending)))
            UE_LOG(LogTemp,Display,TEXT("GP031_F6_WIRE role=client tx=%llu serial=%llu phase=assembly assembly_capacity=%llu cutover_capacity=%llu"),
                (unsigned long long)Header.id.transaction,(unsigned long long)Header.id.serial,
                (unsigned long long)Assembly.bufferCapacity(),(unsigned long long)Cutover.bufferCapacity());
        if(status!=S::Complete)return status;
        auto payload=Assembly.take();if(!payload)return S::Rejected;
        const auto wireSize=payload->size();
        const bool projected=C::npcompact::hasMagic(*payload,C::npcompact::ProjectedFieldMagic);
        const bool compact=projected||C::npcompact::hasMagic(*payload,C::npcompact::FieldMagic);
        const bool packed=C::packedRepairField(*payload)||compact;
        const uint8_t packingVersion=packed?(*payload)[3]:0;
        const bool ordinaryLegacyInitial=Contract.profile()==d32::wire::Profile::Legacy&&Header.id.serial==1&&Header.id.transaction==1;
        if(compact){
            if(bSnapshot||!C::npcompact::transferScope(Contract.profile(),TransportProfile(),C::npTraversal(Contract.protocol()),Header.id.transaction))return S::Rejected;
            payload=C::npcompact::unpackTransfer(*payload,projected?C::npcompact::ProjectedFieldMagic:C::npcompact::FieldMagic,8,C::npcompact::LocalCap);
            if(!payload||!C::hasFieldMagic(*payload,C::CanonicalMagic))return S::Rejected;
        }else payload=C::unpackRepairField(std::move(*payload),C::fieldPackingAllowed(bSnapshot,Header.id.transaction,Contract.profile()==d32::wire::Profile::Attached,ordinaryLegacyInitial,TransportProfile()),TransportProfile());
        if(!payload)return S::Rejected;
        if(PWGv3F6UE::Enabled())UE_LOG(LogTemp,Display,TEXT("GP031_F6_WIRE role=client tx=%llu serial=%llu phase=decode_input raw=%llu payload_capacity=%llu"),
            (unsigned long long)Header.id.transaction,(unsigned long long)Header.id.serial,
            (unsigned long long)payload->size(),(unsigned long long)payload->capacity());
        // Product snapshot permission is also an exact requirement. A raw
        // delta must never consume the first install of a new subscription.
        if(Identity.generalizedMaterials&&(payload->size()<8||
           (*payload)[6]!=uint8_t(bSnapshot?F::j3wire::Kind::Snapshot:F::j3wire::Kind::Delta)))return S::Conflict;
        // Scope and expected canonical kind are independent of outer packing.
        // Legacy v1 remains snapshot-only, and scaled deltas require v2.
        if(packed&&(payload->size()<8||
           (*payload)[6]!=uint8_t(bSnapshot?F::j3wire::Kind::Snapshot:F::j3wire::Kind::Delta)||
           (!bSnapshot&&((packingVersion!=2&&!((packingVersion==3||packingVersion==4)&&compact))||TransportProfile()!=pwg::j3transport::Profile::Scaled))))return S::Rejected;
        if(TransportProfile()==pwg::j3transport::Profile::Scaled)
            UE_LOG(LogTemp,Display,TEXT("GP031_SCALED_FIELD_UNPACK tx=%lld snapshot=%d raw=%d wire=%d version=%d"),
                int64(Header.id.transaction),int32(bSnapshot),int32(payload->size()),int32(wireSize),int32(packingVersion));
        if(packed&&Header.id.transaction==1){
            UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_FIELD_UNPACK tx=%lld packed=%d raw=%d"),int64(Header.id.transaction),int32(wireSize),int32(payload->size()));
        }else if(packed){
            UE_LOG(LogTemp,Display,TEXT("J3_REPAIR_UNPACK tx=%lld wire=%d raw=%d"),int64(Header.id.transaction),int32(wireSize),int32(payload->size()));
        }
        auto inspect=Domain->inspectField(*payload);
        if(inspect==J::Code::DuplicateCommitted){
            // A new serial for already committed content is outside this pilot's
            // explicit recovery contract; never reopen using a duplicate field.
            return S::Rejected; // fail closed; the active transfer must be a successor
        }
        if(inspect!=J::Code::Ok)return S::Rejected;
        Domain->suspend();Transfer=Header.id;
        const auto local=Domain->committedRoot();const bool full=bSnapshot;
        auto mailbox=std::make_shared<Mailbox>();
        auto dispatch=PWGv3J1UE::CreateDispatcher();
        const auto pin=local?std::optional<C::RecoveredInitialPin>{}:Recovered;
        auto invoke=[mailbox,data=std::move(*payload),id=Identity,local,full,pin,projected]()mutable{
            const auto start=Clock::now();
            try{
                mailbox->result=Codec::decode(data,id,local,full,projected);
                if(pin&&(!mailbox->result.value||!pin->matches(mailbox->result.value->bound(),full)))
                    mailbox->result={F::j3wire::Status::Invalid,{}};
            }
            catch(...){mailbox->result={F::j3wire::Status::Invalid,{}};}
            mailbox->elapsedMs=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            mailbox->done.store(true,std::memory_order_release);
        };
        if(!dispatch||!dispatch(std::move(invoke))){bSnapshot=true;return S::Rejected;}
        Work=std::move(mailbox);Deadline=Clock::now()+std::chrono::seconds(10);
        return S::Complete;
    }
    // No bytes/authority accepted here. The owner calls only after actual
    // contiguous fragment assembly accepted the new range on its pinned roster.
    // Preflight BEFORE the outer assembler replaces/allocates its stage.
    C::TransferRecovery::Admit ScaledFragmentAdmission(const pwg::j3pace::Key& K)const noexcept{
        using Admit=C::TransferRecovery::Admit;
        if(!IsInGameThread()||!Healthy()||J2Pin||PreparedField||R3Field||TransportProfile()!=pwg::j3transport::Profile::Scaled||
           !K.valid()||K.profile!=TransportProfile()||uint64_t(K.world)!=Channel.world||uint64_t(K.epoch)!=Channel.domainEpoch||
           uint64_t(K.recipient)!=Channel.player||uint64_t(K.generation)!=Channel.pawnGeneration)return Admit::Rejected;
        if(Identity.generalizedMaterials){
            using Sub=C::gp050::SubscriptionAdmission;
            const auto a=Subscription.inspectWire(uint64_t(K.serial),
                {uint64_t(K.tx),uint32_t(K.total),K.count,K.digest});
            if(a==Sub::Stale)return Admit::Stale;
            if(a==Sub::Rejected||a==Sub::Conflict)return Admit::Rejected;
        }
        const auto A=Recovery.classify(uint64_t(K.serial));
        if(A==Admit::Stale||A==Admit::Rejected)return A;
        const auto Prior=Domain->committedBound();
        const uint64_t PriorTx=Prior?Prior->id.content.nextTx:0;
        const auto Tx=uint64_t(K.tx);
        const bool Gap=Identity.generalizedMaterials&&!Contract.attached()&&PriorTx&&Tx>PriorTx&&Tx-PriorTx>1;
        if(PriorTx==UINT64_MAX||(!Gap&&Tx!=(PriorTx?PriorTx+1:(Recovered?2:1))))return Admit::Rejected;
        return A;
    }
    bool NoteScaledFragment(const pwg::j3pace::Key& K,int32 Total,int32 Offset,int32 N){
        using Admit=C::TransferRecovery::Admit;
        const auto A=ScaledFragmentAdmission(K);
        if(A==Admit::Stale||A==Admit::Rejected)return false;
        const auto Prior=Domain->committedBound();
        const uint64_t PriorTx=Prior?Prior->id.content.nextTx:0;
        const auto Tx=uint64_t(K.tx);
        const bool Gap=Identity.generalizedMaterials&&!Contract.attached()&&PriorTx&&Tx>PriorTx&&Tx-PriorTx>1;
        const auto Now=Clock::now();
        if(!ScaledProgress.observe(K,Total,Offset,N,A==Admit::New,PriorTx==ScaledProgress.transaction(),Now,Gap,Recovery.waiting()))return false;
        if(Recovery.waiting()&&!Recovery.replacementProgress(uint64_t(K.serial),Now))return false;
        if(Identity.generalizedMaterials&&!Subscription.observeWire(uint64_t(K.serial),
            {uint64_t(K.tx),uint32_t(K.total),K.count,K.digest}))return false;
        if(Assembly.assembling()){
            C::PartHeader H{{Channel.world,Channel.fieldEpoch,Channel.domainEpoch,Channel.player,Channel.pawnGeneration,
                uint64_t(K.serial),uint64_t(K.tx)},uint32_t(K.total),K.index,K.count,K.digest,K.profile};
            if(!Assembly.fragmentProgress(H,Now))return false;
        }
        return true;
    }
    bool AllowsScaledWait()const noexcept{
        return !J2Pin&&Healthy()&&TransportProfile()==pwg::j3transport::Profile::Scaled&&
            LatestTx&&ScaledProgress.allows(LatestTx);
    }
    void FinishScaledWait(uint64_t Tx)noexcept{
        if(TransportProfile()==pwg::j3transport::Profile::Scaled)ScaledProgress.finish(Tx);
    }
    bool NeedsSnapshot()const noexcept{return !J2Pin&&!R3Field&&bSnapshot;}
    uint64_t RecoverySerial()const noexcept{
        return Identity.generalizedMaterials&&ScaledProgress.pending()?
            std::max(Recovery.current(),ScaledProgress.serial()):Recovery.current();
    }
    bool PermitSnapshot()noexcept{
        if(!Healthy()||J2Pin||PreparedField||R3Field||Work||Verified||Domain->busy())return false;
        const auto serial=RecoverySerial();
        auto NextSubscription=Subscription;
        if(Identity.generalizedMaterials&&!NextSubscription.resubscribeWire(serial,Identity.active))return false;
        if(!Recovery.requestAccepted(serial))return false;
        Subscription=NextSubscription;
        if(Identity.generalizedMaterials)UE_LOG(LogTemp,Display,TEXT("GP050_SUBSCRIPTION_BEGIN role=client generation=%llu first_serial=%llu"),
            (unsigned long long)Subscription.generation(),(unsigned long long)Subscription.firstSerial());
        bSnapshot=true;Assembly.discard();Cutover.discard();ProjectedCutoverHeader.reset();ProjectedCutover.clear();Domain->suspend();return true;
    }
    bool MarkInstalled()noexcept{
        if(J2Pin||R3Field)return false;
        if(Identity.generalizedMaterials&&
           !Subscription.installedWire(Transfer.serial,bInstallingSnapshot))return false;
        Recovery.installed();return true;
    }
    uint64_t Serial()const noexcept{return Recovery.current();}
    uint64_t InstalledSerial()const noexcept{return PresentationReady()&&Bound()->id.content.nextTx==Transfer.transaction?Transfer.serial:0;}
    uint64_t AuthorityFrame()const noexcept{return LatestFrame;}
    J::Code Pump(const C::Roster& Roster){
        if(!IsInGameThread()||!Healthy())return J::Code::Poisoned;
        if(J2Pin){
            if(!J2Field||J2Field->expired(Clock::now())||
               (!bJ2LocallyAligned&&!J2Field->poll(*J2Pin))){Close();return J::Code::Cancelled;}
            if(bJ2LocallyAligned)return J::Code::Pending; // await real authority release
            if(!bJ2Staged){
                if(!J2Barrier||!J2Field->prepared(*J2Pin))return J::Code::Pending;
                const auto Stage=Domain->stageProductJoin(*J2Field,*J2Pin,*J2Barrier,Roster,J2Field->expiresAt());
                if(Stage!=J::Code::Pending){Close();return Stage;}
                bJ2Staged=true;
            }
            auto Result=Domain->pump(Roster);Viewport->Pump(*Domain);
            if(Result!=J::Code::Ok&&Result!=J::Code::Pending&&Result!=J::Code::NotReady){Close();return Result;}
            return J::Code::Pending;
        }
        if(R3Field){
            if((R3PresentedDeadline.time_since_epoch().count()?Clock::now()>=R3PresentedDeadline:R3Field->expired())){
                UE_LOG(LogTemp,Error,TEXT("GP050_R3_AP_TIMEOUT phase=%s"),bR3NeutralWindow?TEXT("native_alignment"):TEXT("presentation_or_permit"));
                Close();return J::Code::Cancelled;
            }
            if(R3Work){
                if(!R3Work->done.load(std::memory_order_acquire))return J::Code::Pending;
                if(!R3Work->result){Close();return J::Code::Invalid;}
                R3Verified=R3Field->finish(R3Field->pin(),std::move(*R3Work->result));R3Work.reset();
                if(!R3Verified||Domain->prepareCheckpoint(R3Verified,R3Field->pin().scope,R3Field->deadline())!=J::Code::Pending){
                    Close();return J::Code::Invalid;
                }
            }
            if(!R3Verified)return J::Code::Pending;
            auto Result=Domain->pump(Roster);Viewport->Pump(*Domain);
            if(Result!=J::Code::Ok&&Result!=J::Code::Pending&&Result!=J::Code::NotReady){Close();return Result;}
            // Bounded post-presentation grace ONLY in explicit live trial.
            if(!R3PresentedDeadline.time_since_epoch().count()&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R3PairLive"))&&
               Domain->checkpointPresented(R3Verified,R3Field->pin().scope)){
                const auto Limit=Domain->beginCheckpointWait(R3Verified,R3Field->pin().scope,false);
                if(!Limit){Close();return J::Code::Cancelled;}
                R3PresentedDeadline=*Limit;
            }
            return J::Code::Pending; // no ordinary Installed, NP or input
        }
        if(PreparedField){
            if(Clock::now()>=PreparedField->deadline()){Close();return J::Code::Cancelled;}
            // Run the same field owner, seal/CAS and real viewport witness;
            // static-only proof never yields pair Installed or NP authority.
            if(!PreparedField->verified())return J::Code::Pending;
            auto result=Domain->pump(Roster);Viewport->Pump(*Domain);
            if(result!=J::Code::Ok&&result!=J::Code::Pending&&result!=J::Code::NotReady){Close();return result;}
            return J::Code::Pending;
        }
        if(Recovery.expired()||ScaledProgress.hardExpired()){Close();return J::Code::Poisoned;}
        if(Recovery.waiting())return J::Code::Pending;
        if(ScaledProgress.expired()){
            UE_LOG(LogTemp,Error,TEXT("GP031_SCALED_TRANSFER_TIMEOUT tx=%llu"),(unsigned long long)ScaledProgress.transaction());
            if(Identity.generalizedMaterials&&!Contract.attached()&&!Work&&!Verified&&!Domain->busy()){
                bSnapshot=true;Domain->suspend();return J::Code::Cancelled;
            }
            Close();return J::Code::Poisoned;
        }
        if(Assembly.expire()){bSnapshot=true;Domain->suspend();return J::Code::Cancelled;}
        if(Work){
            if(!Work->done.load(std::memory_order_acquire)){
                if(Clock::now()>=Deadline){Close();return J::Code::Poisoned;}
                return J::Code::Pending;
            }
            UE_LOG(LogTemp,Display,TEXT("J3_FIELD_DECODE serial=%llu elapsed_ms=%.3f"),(unsigned long long)Transfer.serial,Work->elapsedMs);
            auto decoded=std::move(Work->result);Work.reset();
            if(Clock::now()>=Deadline||decoded.status!=F::j3wire::Status::Ok||!decoded.value||
               decoded.value->bound()->id.content.nextTx!=Transfer.transaction){
                UE_LOG(LogTemp,Warning,TEXT("GP050_J3_REJECT phase=decode serial=%llu tx=%llu code=%d lease=%d expired=%d"),
                    (unsigned long long)Transfer.serial,(unsigned long long)Transfer.transaction,int(decoded.status),int(bool(decoded.value)),int(Clock::now()>=Deadline));
                bSnapshot=true;return J::Code::Stale;
            }
            Verified=std::move(decoded.value);DecodeFinished=Clock::now();
        }
        if(Verified){
            if(Clock::now()>=Deadline||LatestTx>Transfer.transaction){
                UE_LOG(LogTemp,Warning,TEXT("GP050_J3_REJECT phase=verified_clock serial=%llu tx=%llu latest=%llu expired=%d"),
                    (unsigned long long)Transfer.serial,(unsigned long long)Transfer.transaction,(unsigned long long)LatestTx,int(Clock::now()>=Deadline));
                Verified={};bSnapshot=true;return J::Code::Stale;
            }
            // A transfer-local committed topology receipt proves exactly the
            // same native geometry closure independently of the NP correction
            // schedule. It cannot update LatestFrame/LatestTx or open motion.
            if(ProjectedCutoverHeader){
                // The verified lease still owns the exact previously installed
                // root. All existing receipt syntax, roster, topology and
                // native dependency checks run on the reconstructed bytes.
                auto raw=C::projectedcutover::expand(ProjectedCutover,Verified->bound(),Identity.active);
                if(ProjectedCutoverHeader->id!=Transfer||!raw||!Cutover.part(*ProjectedCutoverHeader,*raw,Roster)){
                    UE_LOG(LogTemp,Warning,TEXT("GP050_J3_REJECT phase=projected_receipt serial=%llu tx=%llu expanded=%d"),
                        (unsigned long long)Transfer.serial,(unsigned long long)Transfer.transaction,int(bool(raw)));
                    ProjectedCutoverHeader.reset();ProjectedCutover.clear();Verified={};bSnapshot=true;return J::Code::Stale;
                }
                ProjectedCutoverHeader.reset();ProjectedCutover.clear();
            }
            const auto preparation=Cutover.forTransfer(Transfer);
            const auto before=Clock::now();
            const bool snapshot=Verified->kind()==F::j3wire::Kind::Snapshot;
            const char* rejection="none";
            auto stage=Domain->stage(Verified,preparation,Roster,&rejection);
            if(stage!=J::Code::Pending&&stage!=J::Code::Busy){
                const auto& id=Verified->bound()->id;
                UE_LOG(LogTemp,Warning,TEXT("GP050_J3_REJECT phase=stage serial=%llu tx=%llu code=%d why=%s epoch=%llu completed=%llu activation=%llu native=%lld receipt_bytes=%d"),
                    (unsigned long long)Transfer.serial,(unsigned long long)Transfer.transaction,int(stage),ANSI_TO_TCHAR(rejection),
                    (unsigned long long)id.content.request.domainEpoch,(unsigned long long)id.completedDomainTick,
                    (unsigned long long)id.activationTick,(long long)id.nativeOutputFrame,int32(preparation.size()));
            }
            if(stage==J::Code::Busy)return J::Code::Pending;
            Verified={};
            bInstallingSnapshot=snapshot;
            if(stage!=J::Code::Pending){bSnapshot=true;return stage;}
            StageStarted=Clock::now();
            UE_LOG(LogTemp,Display,TEXT("J3_CUTOVER_STAGED serial=%llu tx=%llu np_tx=%llu decode_to_stage_ms=%.3f stage_ms=%.3f"),
                (unsigned long long)Transfer.serial,(unsigned long long)Transfer.transaction,(unsigned long long)LatestTx,
                std::chrono::duration<double,std::milli>(before-DecodeFinished).count(),
                std::chrono::duration<double,std::milli>(StageStarted-before).count());
            bSnapshot=false;
        }
        auto result=Domain->pump(Roster);Viewport->Pump(*Domain);
        if(result==J::Code::Poisoned){Close();return result;}
        if(result!=J::Code::Ok&&result!=J::Code::Pending&&result!=J::Code::NotReady){bSnapshot=true;return result;}
        if(Domain->presentationReady()&&Bound()&&Bound()->id.content.nextTx==Transfer.transaction&&PresentedSerial!=Transfer.serial){
            PresentedSerial=Transfer.serial;
            UE_LOG(LogTemp,Display,TEXT("J3_CUTOVER_PRESENTED serial=%llu tx=%llu prepared_frame=%llu np_tx=%llu stage_to_display_ms=%.3f"),
                (unsigned long long)Transfer.serial,(unsigned long long)Transfer.transaction,(unsigned long long)Domain->confirmedFrame(),
                (unsigned long long)LatestTx,std::chrono::duration<double,std::milli>(Clock::now()-StageStarted).count());
            Cutover.discard();
        }
        return result;
    }
    bool Align(std::span<const uint8_t> Bytes,const C::Roster& Roster,bool bAuthority){
        if(bAuthority&&!Authority(Bytes,Roster))return false;
        if(!PresentationReady())return false;
        auto p=Contract.decode(Bytes,Roster);
        if(!p||!Bound()||p->geometry.transaction!=Bound()->id.content.nextTx||p->geometry.transaction!=LatestTx)return false;
        if(!bAuthority)return Interactive()&&Domain->alignExact(Bytes,Roster);
        const bool first=!Domain->interactive();
        if(!Domain->alignAuthority(Bytes,Roster))return false;
        if(first)UE_LOG(LogTemp,Display,TEXT("J3_CUTOVER_NP_ALIGNED tx=%llu frame=%llu"),
            (unsigned long long)p->geometry.transaction,(unsigned long long)p->seed.frame);
        return true;
    }
    // Exact NP compare observation, not a second authority channel. No rollback
    // or new geometry admission; the portable owner checks retained history.
    bool ConfirmExact(std::span<const uint8_t> Bytes,const C::Roster& Roster){
        if(!Interactive())return false;
        auto p=Contract.decode(Bytes,Roster);
        if(!p||!Bound()||p->geometry.transaction!=Bound()->id.content.nextTx||
           p->geometry.transaction!=LatestTx)return false;
        return Authority(Bytes,Roster)&&Domain->confirmExact(Bytes,Roster);
    }
    std::optional<d32::wire::Packet> VisualAuthority(const C::Roster& Roster)const{
        if(!Interactive()||Latest.empty())return {};
        auto p=Contract.decode(Latest,Roster);
        return p&&Domain->matchesCommittedAuthority(*p,Roster)?p:std::nullopt;
    }
    uint64_t ConfirmedFrame()const noexcept{return Domain->confirmedFrame();}
    std::optional<J::FieldAccounting> Accounting()const noexcept{return Domain->accounting();}
    size_t HistoryBytes()const noexcept{return Domain->historyBytes();}
    size_t ExactWireBytes()const noexcept{return Latest.size();}
    const d32::topology::Seed* Gameplay(const C::Roster& Roster){return Interactive()?Domain->gameplay(Roster):nullptr;}
    std::optional<C::ClientDomain::RemoteGroundFrame> RemoteGroundFrame(uint64_t Player,uint64_t Generation,uint64_t Start,const C::Roster& Roster){
        return IsInGameThread()&&Interactive()?Domain->remoteGroundFrame(Player,Generation,Start,Roster):std::nullopt;
    }
    std::optional<d32::topology::ContinuousDomainState> CurrentSteps(const d32::topology::Seed& Seed,const C::Roster& Roster){
        return IsInGameThread()&&Interactive()?Domain->currentSteps(Seed,Roster):std::nullopt;
    }
    std::optional<d32::ContinuousFootPlan> CurrentFootPlan(const d32::topology::Seed& Seed,d32::Key Key,const C::Roster& Roster){
        return IsInGameThread()&&Interactive()?Domain->currentFootPlan(Seed,Key,Roster):std::nullopt;
    }
    bool CurrentStaticFloor(const d32::topology::Seed& Seed,d32::Key Key,float X,float& Z,d32::Key& Surface,const C::Roster& Roster){
        return IsInGameThread()&&Interactive()&&Domain->currentStaticFloor(Seed,Key,X,Z,Surface,Roster);
    }
    std::optional<C::ClientDomain::RemoteStepVisual> RemoteStepVisual(std::span<const uint8_t> Bytes,const C::NPStamp& Stamp,
            uint64_t Player,uint64_t Generation,d32::XZ Center,const C::Roster& Roster,bool bFloorOnly=false){
        if(!IsInGameThread()||!Interactive()||Contract.protocol()!=11||!Stamp.authority)return {};
        const auto Mode=C::npTraversal(11);
        const auto P=d32::wire::decode(Bytes,d32::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled,Mode);
        if(!P||!C::npSyntax(*P,Stamp,d32::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled,Mode))return {};
        return Domain->remoteStepVisual(*P,Player,Generation,Center,Roster,bFloorOnly);
    }
    bool RemoteStepFloor(const C::ClientDomain::RemoteStepVisual& View,float X,float& Z,d32::Key& Surface,const C::Roster& Roster){
        return IsInGameThread()&&Interactive()&&Domain->remoteStepFloor(View,X,Z,Surface,Roster);
    }
    std::optional<C::ClientDomain::HeldFloorVisual> HeldFloorVisual(std::span<const uint8_t> Bytes,const C::NPStamp& Stamp,
            uint64_t Player,uint64_t Generation,d32::XZ Center,uint64_t Ticks,const C::Roster& Roster){
        if(!IsInGameThread()||!Interactive()||Contract.protocol()!=11||Stamp.authority||
           Ticks==0||Ticks>C::ClientDomain::maxLead())return {};
        // Exact same-render cache avoids re-encoding local history for each
        // toe ray; still validate the current native receipt on every ray.
        const auto B=Bound();const auto Confirmed=ConfirmedFrame();
        if(HeldFloorRender==GFrameCounter&&HeldFloorBound.lock()==B&&HeldFloorConfirmed==Confirmed&&
           HeldFloorRead&&HeldFloorRead->player==Player&&HeldFloorRead->generation==Generation&&
           HeldFloorRead->frame==uint64_t(Stamp.frame)&&HeldFloorRead->revision==uint64_t(Stamp.revision)&&
           HeldFloorRead->geometry==uint64_t(Stamp.geometry)&&HeldFloorRead->pawn==d32::Key{uint64_t(Stamp.epoch),uint64_t(Stamp.own)}&&
           HeldFloorRead->center.x==Center.x&&HeldFloorRead->center.z==Center.z&&HeldFloorTicks==Ticks&&HeldFloorOrigin==Stamp.nativeOrigin&&
           HeldFloorBytes.size()==Bytes.size()&&std::equal(Bytes.begin(),Bytes.end(),HeldFloorBytes.begin())){
            float Height=0;d32::Key Surface{};
            if(Domain->heldStepFloor(*HeldFloorRead,Ticks,Center.x,Height,Surface,Roster))return HeldFloorRead;
            return {};
        }
        const auto Mode=C::npTraversal(11);
        const auto P=d32::wire::decode(Bytes,d32::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled,Mode);
        if(!P||!C::npSyntax(*P,Stamp,d32::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled,Mode))return {};
        auto V=Domain->heldFloorVisual(Bytes,Player,Generation,{uint64_t(Stamp.epoch),uint64_t(Stamp.own)},Center,Ticks,Roster);
        if(V){HeldFloorRender=GFrameCounter;HeldFloorBound=B;HeldFloorConfirmed=Confirmed;HeldFloorRead=V;
            HeldFloorTicks=Ticks;HeldFloorOrigin=Stamp.nativeOrigin;HeldFloorBytes.assign(Bytes.begin(),Bytes.end());
            UE_LOG(LogTemp,Display,TEXT("GP050_STEP_HELD_FLOOR player=%llu generation=%llu frame=%llu render=%llu held_ticks=%llu"),
                (unsigned long long)Player,(unsigned long long)Generation,(unsigned long long)V->frame,(unsigned long long)GFrameCounter,(unsigned long long)Ticks);}
        return V;
    }
    bool HeldStepFloor(const C::ClientDomain::HeldFloorVisual& V,uint64_t Ticks,float X,float& Z,d32::Key& Surface,const C::Roster& Roster){
        return IsInGameThread()&&Interactive()&&Domain->heldStepFloor(V,Ticks,X,Z,Surface,Roster);
    }
    bool Advance(const d32::Input& Input,const C::Roster& Roster){return Interactive()&&Domain->advance(Input,Roster);}
    bool Restore(uint64_t Frame,const d32::wire::GeometryStamp& Stamp,const C::Roster& Roster){
        return Interactive()&&Domain->restore(Frame,Stamp,Roster);
    }
    d32::ContactView Ground(d32::Key Key,const C::Roster& Roster){return Interactive()?Domain->ground(Key,Roster):d32::ContactView{};}
    bool BeamEntryRay(d32::Key Pawn,d32::Key Beam,d32::XZ Start,d32::XZ Delta,const C::Roster& Roster){
        return IsInGameThread()&&Interactive()&&Domain->beamEntryRay(Pawn,Beam,Start,Delta,Roster);
    }
    std::optional<std::vector<d32::Key>> TerrainPairBindings(const d32::topology::Seed& Seed,const d32::wire::GeometryStamp& Stamp,const C::Roster& Roster){
        return IsInGameThread()&&Interactive()?Domain->terrainPairBindings(Seed,Stamp,Roster):std::nullopt;
    }
    std::optional<std::vector<d32::Key>> NativeObjectBindings(const d32::topology::Seed& Seed,const d32::wire::GeometryStamp& Stamp,const C::Roster& Roster){
        return IsInGameThread()&&Interactive()?Domain->nativeObjectBindings(Seed,Stamp,Roster):std::nullopt;
    }
    bool SupportBinding(d32::Key Key,const C::Roster& Roster){return Interactive()&&Domain->supportBinding(Key,Roster);}
    std::optional<d32::XZ> TerrainLocalAnchor(d32::Key Key,d32::XZ Point,uint64_t Frame,const d32::wire::GeometryStamp& Stamp,const C::Roster& Roster){
        return Interactive()?Domain->terrainLocalAnchor(Key,Point,Frame,Stamp,Roster):std::nullopt;
    }
    J::BoundLease Bound()const noexcept{return Domain->committedBound();}
    std::shared_ptr<const C::GeometryClosure> TraversalClosure()const noexcept{
        return Interactive()?Domain->traversalClosure():nullptr;
    }
};
} // namespace PWGv3J3UE
