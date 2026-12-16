// CP77 exact offline seam. Pure admission/receipt helpers, no new owner,
// network channel, clock, RPC, or actual native profile selection.
#pragma once
#include "J3CutoverReceipt32.h"
#include "J3AdmissionProjection32.h"
namespace d32::terrain::j3 {
// Provisional outer NP envelope numbers for review. v3 bytes unchanged;
// v4 session capability remains unrelated, closed and never inferred here.
// Recognizing an envelope is syntactic only, never peer negotiation.
inline constexpr uint8_t LegacyNP=3,AttachedNP=5,ScaledNP=6;
inline constexpr uint8_t TraversalLegacyNP=7,TraversalAttachedNP=8,TraversalScaledNP=9;
// Distinct wire number; never inferred from the incoming body inventory.
inline constexpr uint8_t TraversalOwnersScaledNP=10,TraversalStepsScaledNP=11;
inline wire::TraversalReceipt npTraversal(uint8_t protocol)noexcept{
    if(protocol==TraversalStepsScaledNP)return wire::TraversalReceipt::Version3Steps;
    if(protocol==TraversalOwnersScaledNP)return wire::TraversalReceipt::Version2Owners;
    return protocol==TraversalLegacyNP||protocol==TraversalAttachedNP||protocol==TraversalScaledNP?
        wire::TraversalReceipt::Version1:wire::TraversalReceipt::Disabled;
}
inline std::optional<transport::Profile> npTransport(uint8_t protocol)noexcept{
    if(protocol==LegacyNP||protocol==AttachedNP||protocol==TraversalLegacyNP||protocol==TraversalAttachedNP)return transport::Profile::Legacy;
    if(protocol==ScaledNP||protocol==TraversalScaledNP||protocol==TraversalOwnersScaledNP||protocol==TraversalStepsScaledNP)return transport::Profile::Scaled;
    return {};
}
inline std::optional<wire::Profile> npProfile(uint8_t protocol)noexcept{
    if(protocol==LegacyNP||protocol==ScaledNP||protocol==TraversalLegacyNP||protocol==TraversalScaledNP||protocol==TraversalOwnersScaledNP||protocol==TraversalStepsScaledNP)return wire::Profile::Legacy;
    if(protocol==AttachedNP||protocol==TraversalAttachedNP)return wire::Profile::Attached;
    return {};
}
inline uint8_t npProtocol(wire::Profile p,transport::Profile tp=transport::Profile::Legacy,
                           wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled)noexcept{
    // NP11 is a distinct scaled plain-pawn contract. Live selection requires
    // independent peer agreement and native archive/prediction integration.
    if(!wire::validTraversalReceipt(traversal))return 0;
    if(wire::hasSteps(traversal))return p==wire::Profile::Legacy&&tp==transport::Profile::Scaled?TraversalStepsScaledNP:0;
    if(traversal==wire::TraversalReceipt::Version2Owners)return p==wire::Profile::Legacy&&tp==transport::Profile::Scaled?TraversalOwnersScaledNP:0;
    const bool action=traversal==wire::TraversalReceipt::Version1;
    if(tp==transport::Profile::Scaled)return p==wire::Profile::Legacy?(action?TraversalScaledNP:ScaledNP):0;
    if(tp!=transport::Profile::Legacy)return 0;
    return p==wire::Profile::Legacy?(action?TraversalLegacyNP:LegacyNP):
        p==wire::Profile::Attached?(action?TraversalAttachedNP:AttachedNP):0;
}
struct NPStamp {
    int32_t epoch=0,frame=0,revision=0,geometry=0,nativeOrigin=-1,own=0;
    bool authority=false;
};
inline bool npSyntax(const wire::Packet& p,const NPStamp& n,wire::Profile selected,transport::Profile tp=transport::Profile::Legacy,wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled){
    const auto& s=p.seed;
    if(!npProtocol(selected,tp,traversal)||s.transportProfile!=tp||n.epoch<=0||n.frame<=0||n.revision<=0||n.geometry<=0||n.own<=0||
       !npFrameFits(n.nativeOrigin,uint64_t(n.frame))||
       !wire::stampValid(p,selected)||!topology::valid(s)||
       bool(p.steps)!=wire::hasSteps(traversal)||(p.steps&&!wire::validStepSidecar(p))||
       s.epoch!=uint64_t(n.epoch)||s.frame!=uint64_t(n.frame)||
       s.revision!=uint64_t(n.revision)||s.geometryRevision!=uint64_t(n.geometry)||s.nativeOrigin!=n.nativeOrigin)return false;
    if(selected==wire::Profile::Legacy){
        // Exact original FPWGv3D32SyncState::Valid primitive roster policy.
        if((s.members.size()!=2&&!(n.authority&&s.members.size()==1))||!s.joints.empty()||!s.groups.empty())return false;
        if(traversal==wire::TraversalReceipt::Version2Owners){
            if(s.bodies.size()!=s.members.size()+s.objectOwners.size()||s.objectOwners.empty())return false;
        }else if(!s.objectOwners.empty()||s.bodies.size()!=s.members.size()||
           !std::all_of(s.bodies.begin(),s.bodies.end(),[](const auto& b){return b.shape==topology::Shape::Capsule;}))return false;
    }else if(selected==wire::Profile::Attached){
        if(!npSeedFits(s)||s.members.size()!=2||s.groups.size()!=1||
           std::any_of(s.members.begin(),s.members.end(),[](const auto& m){return m.rig!=0;}))return false;
    }else return false;
    return std::any_of(s.members.begin(),s.members.end(),[&](const auto& m){
        return m.player==s.ownPlayer&&m.capsule.id==uint64_t(n.own)&&!m.rig;});
}
inline bool npSyntax(std::span<const uint8_t> bytes,uint8_t protocol,const NPStamp& n){
    auto p=npProfile(protocol);auto tp=npTransport(protocol);
    const auto traversal=npTraversal(protocol);
    if(!p||!tp||bytes.size()>wire::profileCap(*p,*tp,traversal))return false;
    auto envelope=wire::detail::parseEnvelope(bytes,*p,*tp,traversal);
    // FArchive can check only syntax, never a gameplay ActionState. Owner
    // admission still MUST hydrate all referenced dependencies below.
    return envelope&&npSyntax(envelope->topology,n,*p,*tp,traversal);
}
// Immutable independently admitted context used by the existing native
// adapter; this is a value validator, not a second peer/registry/clock.
class FixedProfile final {
    const TransferId channel_;
    const wire::Profile profile_;
    const transport::Profile transport_;
    const wire::TraversalReceipt traversal_;
    const wire::ActionResolver resolve_;
    const std::shared_ptr<const AttachedAdmission> attached_;
    const std::shared_ptr<const ObjectAdmission> objects_;
public:
    explicit FixedProfile(TransferId channel,std::shared_ptr<const AttachedAdmission> attached={},
                          wire::Profile selected=wire::Profile::Legacy,wire::Profile peer=wire::Profile::Legacy,transport::Profile tp=transport::Profile::Legacy,
                          wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled,
                          wire::TraversalReceipt peerTraversal=wire::TraversalReceipt::Disabled,wire::ActionResolver resolve={},
                          std::shared_ptr<const ObjectAdmission> objects={}):
        channel_(channel),profile_(selected),transport_(tp),traversal_(traversal),resolve_(std::move(resolve)),attached_(attached?std::make_shared<const AttachedAdmission>(*attached):nullptr),objects_(objects?std::make_shared<const ObjectAdmission>(*objects):nullptr){
        if(!channel_.world||!channel_.fieldEpoch||!channel_.domainEpoch||!channel_.player||!channel_.pawnGeneration||
           !npProtocol(selected,tp,traversal)||traversal!=peerTraversal||(wire::hasActions(traversal)&&!resolve_)||!wire::compatibleProfile(selected,peer)||bool(attached_)!=(selected==wire::Profile::Attached)||
           bool(objects_)!=(traversal==wire::TraversalReceipt::Version2Owners))
            throw std::invalid_argument("fixed profile channel");
        if(objects_&&(!objects_->valid()||objects_->world!=channel_.world||objects_->fieldEpoch!=channel_.fieldEpoch||objects_->domainEpoch!=channel_.domainEpoch||objects_->objects.empty()))
            throw std::invalid_argument("fixed native object admission");
        if(attached_&&(attached_->world!=channel_.world||attached_->fieldEpoch!=channel_.fieldEpoch||
           attached_->domainEpoch!=channel_.domainEpoch||!attached_->semanticFeature||!attached_->binding.generation||
           !attached_->binding.anchorFeature.id||attached_->binding.anchorFeature.epoch!=channel_.domainEpoch||
           attached_->group.kind!=topology::Assembly::HybridPendulum))
            throw std::invalid_argument("fixed profile independent admission");
    }
    wire::Profile profile()const noexcept{return profile_;}
    uint8_t protocol()const noexcept{return npProtocol(profile_,transport_,traversal_);}
    transport::Profile transportProfile()const noexcept{return transport_;}
    const std::shared_ptr<const AttachedAdmission>& attached()const noexcept{return attached_;}
    const std::shared_ptr<const ObjectAdmission>& objects()const noexcept{return objects_;}
    bool admits(const wire::Packet& p,const Roster& roster)const{
        if(p.seed.transportProfile!=transport_||!wire::stampValid(p,profile_)||!topology::valid(p.seed)||
           bool(p.steps)!=wire::hasSteps(traversal_)||(p.steps&&!wire::validStepSidecar(p))||
           (wire::hasSteps(traversal_)&&!p.seed.objectOwners.empty())||
           p.geometry.world!=channel_.world||p.geometry.fieldEpoch!=channel_.fieldEpoch||
           p.seed.epoch!=channel_.domainEpoch||p.seed.ownPlayer!=channel_.player||
           std::none_of(p.seed.members.begin(),p.seed.members.end(),[&](const auto& m){
               return m.player==channel_.player&&m.generation==channel_.pawnGeneration&&!m.rig;}))return false;
        // Also validate dependencies when called with a locally built Packet,
        // not just bytes. Do not let a caller pass an arbitrary local Ref.
        for(const auto& m:p.seed.members)if(m.action){
            if(!wire::hasActions(traversal_))return false;
            auto checked=wire::hydrateAction(p.geometry,m,p.seed.frame,wire::actionStamp(*m.action),resolve_);
            if(!checked||!sameAction(*checked,*m.action))return false;
        }
        return attached_?attached_->descriptor(p,roster,channel_.player):objects_?objects_->descriptor(p,roster,channel_.player):matchesRoster(p.seed,roster,channel_.player);
    }
    std::optional<wire::Packet> decode(std::span<const uint8_t> bytes,const Roster& roster)const{
        auto p=wire::decode(bytes,profile_,transport_,traversal_,resolve_);
        return p&&admits(*p,roster)?p:std::nullopt;
    }
    std::optional<wire::Packet> decodeNP(std::span<const uint8_t> bytes,uint8_t protocol,const NPStamp& n,
                                        const Roster& roster)const{
        // Only the independently admitted immutable contract selects the
        // envelope; no upgrade or downgrade from incoming bytes.
        if(protocol!=this->protocol())return {};
        auto p=decode(bytes,roster);return p&&npSyntax(*p,n,profile_,transport_,traversal_)?p:std::nullopt;
    }
    // Authentic successor NP can precede its field/dependency transfer.
    // Syntax-only wait is not admission, hydration, prediction or watermark.
    bool awaitsGripDependency(std::span<const uint8_t> bytes,uint8_t protocol,const NPStamp& n,
                              const Roster& roster,const j::BoundLease& old,uint64_t confirmed)const{
        if(!old||!n.authority||protocol!=this->protocol()||profile_!=wire::Profile::Legacy||
           !wire::hasActions(traversal_))return false;
        auto envelope=wire::detail::parseEnvelope(bytes,profile_,transport_,traversal_);
        if(!envelope)return false;
        const auto& p=envelope->topology;const auto& g=p.geometry;const auto& s=p.seed;const auto& id=old->id.content;
        if(!npSyntax(p,n,profile_,transport_,traversal_)||
           !(objects_?objects_->descriptor(p,roster,channel_.player):matchesRoster(s,roster,channel_.player))||
           g.world!=channel_.world||g.fieldEpoch!=channel_.fieldEpoch||s.epoch!=channel_.domainEpoch||
           id.nextTx==UINT64_MAX||id.geometryRevision==UINT64_MAX||
           g.transaction!=id.nextTx+1||s.geometryRevision!=id.geometryRevision+1||
           g.job<=id.job||g.activationTick<=confirmed||s.originId!=id.origin.revision||
           g.originChunkX!=id.origin.chunk.x||g.originChunkZ!=id.origin.chunk.z||
           s.nativeOrigin!=old->id.nativeOutputFrame-int64_t(old->id.completedDomainTick)||
           std::none_of(s.members.begin(),s.members.end(),[&](const auto& m){
               return m.player==channel_.player&&m.generation==channel_.pawnGeneration;}))return false;
        return std::any_of(envelope->actions.begin(),envelope->actions.end(),[&](const auto& a){
            return a&&a->start<g.activationTick;});
    }
    // Validate before the real receiver consumes a serial, discards staged
    // work or suspends the currently installed field. No receipt-derived
    // expected contract and no claim that geometry is installed yet.
    bool acceptsFirst(const PartHeader& h,std::span<const uint8_t> bytes,const Roster& roster)const{
        if(h.profile!=transport_||h.index||!h.count||!h.id.valid()||!sameChannel(channel_,h.id)||bytes.size()>transport::cutover(transport_))return false;
        auto p=decode(bytes,roster);
        return p&&p->geometry.transaction==h.id.transaction;
    }
    // Preserve the actual admitted assembly trailer across existing NP
    // prediction; never choose profile from incoming topology bytes.
    std::optional<wire::Bytes> prediction(const wire::Packet& prior,const topology::Seed& next,const Roster& roster,
                                          const topology::ContinuousDomainState* steps=nullptr)const{
        if(!admits(prior,roster)||next.frame!=prior.seed.frame+1||next.epoch!=prior.seed.epoch||
           next.revision!=prior.seed.revision||next.geometryRevision!=prior.seed.geometryRevision||
           next.originId!=prior.seed.originId||next.nativeOrigin!=prior.seed.nativeOrigin||
           next.ownPlayer!=prior.seed.ownPlayer||next.high!=prior.seed.high)return {};
        // Never reuse the authority plan: only the caller's exact next native history.
        if(bool(steps)!=wire::hasSteps(traversal_))return {};
        wire::Packet p{prior.geometry,next,prior.assembly};
        if(steps)p.steps=*steps;
        if(!admits(p,roster))return {};
        return wire::encode(p,profile_,transport_,traversal_);
    }
};
}
