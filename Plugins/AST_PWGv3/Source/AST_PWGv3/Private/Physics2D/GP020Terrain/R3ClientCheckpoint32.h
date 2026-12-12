#pragma once
// Detached worker result for the existing authenticated AP owner. The
// independently observed scope, local archive receipt/identity and live
// FrameMap are caller expectations, not learned from snapshot/envelope.
#include "WorldField/GP050/CheckpointActivationEnvelope.h"
namespace d32::terrain::j3 {
class R3ClientCheckpoint final {
    using Codec=pwg::gp050::catchup::Codec;
    using Pin=pwg::gp050::fresh::CheckpointPin;
    using Scope=pwg::gp050::catchup::TransferScope;
    Codec::Lease lease_;
    Pin pin_;
    Scope scope_;
    uint64_t recipient_;
    R3ClientCheckpoint(Codec::Lease lease,Pin pin,Scope scope,uint64_t recipient):
        lease_(std::move(lease)),pin_(std::move(pin)),scope_(std::move(scope)),recipient_(recipient){}
public:
    using Lease=std::shared_ptr<const R3ClientCheckpoint>;
    static Lease decode(std::span<const uint8_t> snapshot,std::span<const uint8_t> activation,
        const pwg::gp050::catchup::W::Identity& archivedIdentity,
        const pwg::gp050::catchup::F::Receipt& expectedReceipt,
        const pwg::gp050::fresh::Domain& archived,const pwg::gp050::fresh::FrameMap& live,
        const Scope& expectedScope,uint64_t recipient){
        namespace W=pwg::gp050::catchup::W;
        namespace F=pwg::gp050::fresh;
        if(!recipient||!expectedScope.valid()||expectedScope.session!=live.domain().session||
           expectedScope.domain!=live.domain().epoch||expectedScope.field!=archivedIdentity.fieldEpoch||
           !archivedIdentity.valid()||!archivedIdentity.generalizedMaterials||
           archivedIdentity.domainEpoch!=archived.epoch||expectedReceipt.tx<=2)return {};
        try{
            auto d=Codec::decode(snapshot,archivedIdentity,{},true);
            if(d.status!=W::Status::Ok||!d.value||d.value->kind()!=W::Kind::Snapshot||
               !d.value->bound()||d.value->expectedLocal())return {};
            auto p=(F::ActivationEnvelope::verify)(activation,d.value->bound(),expectedReceipt,
                archivedIdentity,archived,live.domain(),live.domainBase(),live.nativeBase());
            if(!p||p->liveMap.domain()!=live.domain()||p->archivedReceipt!=expectedReceipt)return {};
            return Lease(new R3ClientCheckpoint(std::move(d.value),std::move(*p),expectedScope,recipient));
        }catch(...){return {};}
    }
    const Codec::Lease& field()const noexcept{return lease_;}
    const Pin& pin()const noexcept{return pin_;}
    const Scope& scope()const noexcept{return scope_;}
    uint64_t recipient()const noexcept{return recipient_;}
};
}
