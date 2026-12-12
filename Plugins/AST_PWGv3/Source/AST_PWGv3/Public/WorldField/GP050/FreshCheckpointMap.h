#pragma once
// R3 checked values only. No historical root/tick rewrite, native reset,
// authority admission or second persistent store. A future existing owner
// supplies a fresh actual session and the observed native anchor.
#include "CatchupCheckpoint.h"
#include <limits>
namespace pwg::gp050::fresh {
struct Domain {
    ExactIdentity session;
    uint64_t epoch=0;
    bool valid()const noexcept{return session.valid()&&epoch!=0;}
    bool operator==(const Domain&)const=default;
};
class FrameMap final {
    Domain domain_;
    uint64_t domainBase_=0;
    int32_t nativeBase_=0;
    FrameMap(Domain d,uint64_t base,int32_t native):domain_(std::move(d)),domainBase_(base),nativeBase_(native){}
public:
    static std::optional<FrameMap> create(const Domain& archived,const Domain& live,uint64_t archivedTick,
                                          uint64_t domainBase,int64_t nativeBase)noexcept{
        if(!archived.valid()||!live.valid()||live.session==archived.session||live.epoch<=archived.epoch||
           !archivedTick||domainBase<=archivedTick||domainBase==UINT64_MAX||
           nativeBase<0||nativeBase>=INT32_MAX)return {};
        return FrameMap(live,domainBase,int32_t(nativeBase));
    }
    const Domain& domain()const noexcept{return domain_;}
    uint64_t domainBase()const noexcept{return domainBase_;}
    int32_t nativeBase()const noexcept{return nativeBase_;}
    std::optional<int32_t> native(const Domain& d,uint64_t tick)const noexcept{
        if(d!=domain_||tick<domainBase_)return {};
        const auto offset=tick-domainBase_;
        if(offset>uint64_t(INT32_MAX-nativeBase_))return {};
        return int32_t(uint64_t(nativeBase_)+offset);
    }
    // Local solver/NP ordinals start at zero even when durable history
    // starts above the archive. Check the actual next native output, never
    // synthesize a negative origin or a local tick from an archived receipt.
    std::optional<uint64_t> localCompleted(const Domain& d,uint64_t localTick,int64_t nextNative)const noexcept{
        if(d!=domain_||localTick>UINT64_MAX-domainBase_)return {};
        const auto tick=domainBase_+localTick;
        auto frame=native(d,tick);
        return frame&&int64_t(*frame)==nextNative?std::optional<uint64_t>(tick):std::nullopt;
    }
    std::optional<catchup::J::ActivationId> reserve(const Domain& d,const catchup::J::ContentId& content,
              uint64_t localTick,int64_t nextNative,uint64_t lead)const noexcept{
        const auto completed=localCompleted(d,localTick,nextNative);
        if(!completed||content.request.domainEpoch!=d.epoch||lead>=UINT64_MAX-*completed)return {};
        const auto at=*completed+lead;auto frame=native(d,at);
        if(!frame||*frame>=INT32_MAX)return {};
        return catchup::J::ActivationId{content,at,at+1,*frame};
    }
    // Inverse of reserve: durable activation tick is NOT the local
    // physics/NP frame. Check the original immutable native output stamp.
    std::optional<uint64_t> localActivation(const catchup::J::ActivationId& a)const noexcept{
        if(a.content.request.domainEpoch!=domain_.epoch||a.completedDomainTick<domainBase_||
           a.completedDomainTick==UINT64_MAX||a.activationTick!=a.completedDomainTick+1)return {};
        const auto frame=native(domain_,a.completedDomainTick);
        if(!frame||*frame>=INT32_MAX||a.nativeOutputFrame!=*frame)return {};
        return a.activationTick-domainBase_;
    }
    std::optional<uint64_t> logical(const Domain& d,int64_t frame)const noexcept{
        if(d!=domain_||frame<nativeBase_||frame>INT32_MAX)return {};
        const auto offset=uint64_t(frame-nativeBase_);
        if(offset>UINT64_MAX-domainBase_)return {};
        return domainBase_+offset;
    }
};
// Read-only content pin. The exact trusted F5 receipt and archived field
// activation remain unchanged. Live map is a distinct value and cannot be
// passed to ordinary mutation code as a rewritten historical ActivationId.
struct CheckpointPin {
    catchup::J::Root archivedRoot;
    catchup::J::ActivationId archivedActivation;
    catchup::F::Receipt archivedReceipt;
    FrameMap liveMap;
    // A distinct topology projection: the verified archived root first
    // appears in local frame 1. Its archived ActivationId stays unchanged.
    // Successors must belong to this exact fresh domain and durable mapping.
    std::optional<uint64_t> localActivation(const catchup::J::ActivationId& a)const noexcept{
        if(!archivedRoot||archivedRoot->tick()!=archivedActivation.activationTick||
           archivedRoot->transaction()!=archivedActivation.content.nextTx||
           archivedReceipt.tx!=archivedRoot->transaction())return {};
        if(a==archivedActivation)return uint64_t(1);
        const auto& c=a.content;const auto& old=archivedActivation.content;
        if(c.request.world!=old.request.world||c.request.fieldEpoch!=old.request.fieldEpoch||
           c.origin!=old.origin||c.request.id<=old.request.id||c.nextTx<=old.nextTx||
           c.baseTx<old.nextTx||c.baseTx==UINT64_MAX||c.nextTx!=c.baseTx+1||
           c.job<=old.job||c.geometryRevision<=old.geometryRevision)return {};
        return liveMap.localActivation(a);
    }
    static std::optional<CheckpointPin> make(const catchup::J::BoundLease& bound,
        const catchup::F::Receipt& receipt,const catchup::W::Identity& id,
        const Domain& archived,const Domain& live,uint64_t domainBase,int64_t nativeBase){
        if(!catchup::receiptMatches(bound,receipt,id)||!id.generalizedMaterials||
           archived.epoch!=id.domainEpoch||!catchup::F::encodeWitnessV2(receipt,*id.registry))return {};
        auto map=FrameMap::create(archived,live,bound->finalRoot->tick(),domainBase,nativeBase);
        if(!map)return {};
        return CheckpointPin{bound->finalRoot,bound->id,receipt,*map};
    }
};
}
