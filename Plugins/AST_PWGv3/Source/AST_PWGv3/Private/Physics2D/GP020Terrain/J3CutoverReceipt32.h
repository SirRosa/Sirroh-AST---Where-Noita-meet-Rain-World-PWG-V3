// One authenticated transfer-local copy of the EXISTING authority receipt.
// This is preparation evidence, never a new NP input/clock or pose correction.
#pragma once
#include "J3ClientDomain32.h"
#include "J3FieldFraming32.h"
#include "J3GripCutover32.h"
#include "J3NPCompact32.h"
namespace d32::terrain::j3 {
inline constexpr size_t CutoverReceiptMax=8192;
static_assert(wire::HeaderBytes+128*wire::SegmentBytes+2*wire::BodyBytes+2*wire::MemberBytes<=CutoverReceiptMax);
static_assert(wire::FixedAttachedMax<=CutoverReceiptMax);
class CutoverReceipt final {
    const TransferId channel_;
    const transport::Profile transport_;
    const wire::Profile profile_;
    const wire::TraversalReceipt traversal_;
    const std::shared_ptr<const AttachedAdmission> attached_;
    const std::shared_ptr<const ObjectAdmission> objects_;
    std::optional<TransferId> id_;
    wire::Bytes bytes_;
public:
    explicit CutoverReceipt(TransferId channel,std::shared_ptr<const AttachedAdmission> attached={},
                            wire::Profile selected=wire::Profile::Legacy,wire::Profile peer=wire::Profile::Legacy,transport::Profile transportProfile=transport::Profile::Legacy,wire::TraversalReceipt traversal=wire::TraversalReceipt::Disabled,
                            std::shared_ptr<const ObjectAdmission> objects={}):
        channel_(channel),transport_(transportProfile),profile_(selected),traversal_(traversal),attached_(attached?std::make_shared<const AttachedAdmission>(*attached):nullptr),objects_(objects?std::make_shared<const ObjectAdmission>(*objects):nullptr){
        if(!wire::compatibleProfile(selected,peer)||!wire::validTraversalReceipt(traversal_)||bool(attached_)!=(selected==wire::Profile::Attached)||
           bool(objects_)!=(traversal_==wire::TraversalReceipt::Version2Owners)||
           (objects_&&(attached_||transport_!=transport::Profile::Scaled||objects_->world!=channel_.world||
             objects_->fieldEpoch!=channel_.fieldEpoch||objects_->domainEpoch!=channel_.domainEpoch||objects_->objects.empty())))
            throw std::invalid_argument("cutover receipt profile");
    }
    bool part(const PartHeader& h,std::span<const uint8_t> receipt,const Roster& roster){
        if(h.profile!=transport_||!h.id.valid()||!sameChannel(channel_,h.id)||h.index>=h.count)return false;
        if(h.index)return receipt.empty()&&id_&&*id_==h.id;
        if(receipt.size()<wire::HeaderBytes||receipt.size()>transport::cutover(transport_))return false;
        try{
            wire::Bytes expanded;
            if(npcompact::hasMagic(receipt,npcompact::CutoverMagic)){
                if(!npcompact::transferScope(profile_,transport_,traversal_,h.id.transaction))return false;
                auto decoded=npcompact::unpackTransfer(receipt,npcompact::CutoverMagic,wire::HeaderBytes,transport::cutover(transport_));
                if(!decoded)return false;
                expanded=std::move(*decoded);receipt=expanded;
            }
            std::optional<wire::Packet> p;
            if(gripcutover::isEnvelope(receipt)){
                // Syntactic admission only; stage() must independently bind
                // dependencies to verified old/new closure before hydration.
                if(attached_||objects_)return false; // owner-aware migrated grip must be independently staged first
                const auto e=gripcutover::decode(receipt,profile_,transport_,traversal_);
                if(!e)return false;
                auto parsed=wire::detail::parseEnvelope(e->topology,profile_,transport_,traversal_);
                if(!parsed)return false;
                p=std::move(parsed->topology);
            }else if(gripcutover::isNativeEnvelope(receipt)){
                if(attached_||!objects_||traversal_!=wire::TraversalReceipt::Version2Owners)return false;
                const auto e=gripcutover::decodeNative(receipt,profile_,transport_,traversal_);if(!e)return false;
                const auto old=wire::detail::parseEnvelope(e->completed,profile_,transport_,traversal_);
                auto next=wire::detail::parseEnvelope(e->topology,profile_,transport_,traversal_);
                if(!old||!next||!objects_->descriptor(old->topology,roster,h.id.player))return false;
                p=std::move(next->topology);
            }else p=wire::decode(receipt,profile_,transport_,traversal_);
            if(!p||p->geometry.world!=h.id.world||p->geometry.fieldEpoch!=h.id.fieldEpoch||
               p->geometry.transaction!=h.id.transaction||p->seed.epoch!=h.id.domainEpoch||
               !(attached_?attached_->descriptor(*p,roster,h.id.player):objects_?objects_->descriptor(*p,roster,h.id.player):matchesRoster(p->seed,roster,h.id.player))||
               std::none_of(p->seed.members.begin(),p->seed.members.end(),[&](const auto& m){
                    return m.player==h.id.player&&m.generation==h.id.pawnGeneration;}))return false;
            if(id_)return *id_==h.id&&bytes_.size()==receipt.size()&&std::equal(bytes_.begin(),bytes_.end(),receipt.begin());
            bytes_.assign(receipt.begin(),receipt.end());id_=h.id;return true;
        }catch(...){return false;}
    }
    std::span<const uint8_t> forTransfer(const TransferId& id)const noexcept{
        return id_&&*id_==id?std::span<const uint8_t>(bytes_):std::span<const uint8_t>{};
    }
    size_t bufferCapacity()const noexcept{return bytes_.capacity();}
    void discard()noexcept{id_.reset();bytes_.clear();}
};
// The local field CAS and exact displayed witness are necessary but NOT
// sufficient for motion. Only the actual NP call site can attest that a
// server-received frame has passed the existing pose/clock and native align.
class NPResumeBarrier final {
    uint64_t tx_=0,minimum_=0;
    bool aligned_=false;
public:
    void suspend()noexcept{tx_=minimum_=0;aligned_=false;}
    bool installed(uint64_t tx,uint64_t minimum)noexcept{
        if(!tx||!minimum||tx_)return false;
        tx_=tx;minimum_=minimum;aligned_=false;return true;
    }
    bool alignedAuthority(uint64_t tx,uint64_t frame)noexcept{
        if(!tx_||tx!=tx_||frame<minimum_)return false;
        aligned_=true;return true;
    }
    bool allows(uint64_t tx)const noexcept{return aligned_&&tx_&&tx_==tx;}
};
}
