#pragma once
// K50-C: first successor in a fresh domain, within the same F5 chain.
// This is an explicit new envelope, not a reinterpretation of V1/V2.
// Pure codec only. The existing exclusive Journal worker will own I/O,
// commit markers, crash recovery, and append admission. No second store.
#include "CheckpointActivationEnvelope.h"
namespace pwg::gp050::fresh {
class DomainBoundaryRecord final {
    using Bound=catchup::J::BoundLease;
    using Receipt=catchup::F::Receipt;
    using Identity=catchup::W::Identity;
    using Bytes=catchup::F::Bytes;
    using Metadata=catchup::F::RequestMetadata;
public:
    static constexpr uint32_t Magic=0x35424450u;
    static constexpr uint16_t Version=1;
    static constexpr size_t ActivationLimit=4096;
    static constexpr size_t Limit=catchup::F::MaxRecord+ActivationLimit+64;
    struct Verified {
        Bound successor;
        Receipt receipt;
        Metadata metadata;
    };
private:
    static bool identities(const Identity& old,const Identity& next,const Domain& archived,const Domain& live){
        return old.valid()&&next.valid()&&old.generalizedMaterials&&next.generalizedMaterials&&
            old.fieldEpoch==next.fieldEpoch&&old.domainEpoch==archived.epoch&&next.domainEpoch==live.epoch&&
            old.origin==next.origin&&old.active.isLegacy()==next.active.isLegacy()&&
            old.active.side()==next.active.side()&&old.active.maxRuns()==next.active.maxRuns()&&
            old.active.owners()==next.active.owners()&&old.active.resident()==next.active.resident()&&
            catchup::W::identityHash(old.config,*old.registry)==catchup::W::identityHash(next.config,*next.registry);
    }
    static bool successorMatches(const CheckpointPin& pin,const Bound& b,const Metadata& m,
        const Identity& next,const Domain& live,uint64_t oldRequestHighwater){
        if(!b||!b->source||!b->finalRoot||b->source->base!=pin.archivedRoot)return false;
        const auto& a=b->id;const auto& c=a.content;
        auto native=pin.liveMap.native(live,a.completedDomainTick);
        return native&&a.nativeOutputFrame==*native&&m.key.scope.sessionEpoch==live.session&&
            m.key.scope.domainEpoch==live.epoch&&m.acceptedTick>=pin.liveMap.domainBase()&&
            c.baseTx==pin.archivedReceipt.tx&&c.baseTx<catchup::F::MaxTransactions&&
            c.nextTx==c.baseTx+1&&c.request.id>oldRequestHighwater&&
            pin.archivedActivation.content.geometryRevision<UINT64_MAX&&
            c.geometryRevision==pin.archivedActivation.content.geometryRevision+1&&
            c.job>pin.archivedActivation.content.job&&
            b->finalRoot->tick()==a.activationTick&&b->finalRoot->transaction()==c.nextTx&&
            catchup::W::validId(a,next,pin.archivedRoot->tick())&&catchup::F::validMetadata(m,a);
    }
public:
    static bool compatible(const Identity& old,const Identity& next,const Domain& archived,const Domain& live){
        return identities(old,next,archived,live);
    }
    static std::optional<Bytes> encode(const Bound& archivedBound,const Receipt& prior,
        const Identity& old,const Identity& next,const Domain& archived,const Domain& live,
        uint64_t domainBase,int64_t nativeBase,uint64_t oldRequestHighwater,
        const Bound& successor,const Metadata& metadata){
        try{
            if(!identities(old,next,archived,live))return {};
            auto pin=CheckpointPin::make(archivedBound,prior,old,archived,live,domainBase,nativeBase);
            if(!pin||!successorMatches(*pin,successor,metadata,next,live,oldRequestHighwater))return {};
            auto activation=ActivationEnvelope::encode(archivedBound,prior,old,archived,live,domainBase,nativeBase);
            auto record=catchup::F::encode(successor,next,metadata,prior.record);
            if(!activation||!record||activation->size()>ActivationLimit||record->size()>catchup::F::MaxRecord||
               !catchup::F::accumulate(prior.ledger,successor->source->sink,next))return {};
            catchup::W::Writer w;w.u(Magic,4);w.u(Version,2);w.u(0,2);
            w.u(activation->size(),4);w.bytes.insert(w.bytes.end(),activation->begin(),activation->end());
            w.u(record->size(),4);w.bytes.insert(w.bytes.end(),record->begin(),record->end());
            catchup::F::seal(w);if(w.bytes.size()>Limit)return {};
            return std::move(w.bytes);
        }catch(...){return {};}
    }
    static std::optional<Verified> decode(std::span<const uint8_t> bytes,
        const Bound& archivedBound,const Receipt& prior,const Identity& old,const Identity& next,
        const Domain& archived,const Domain& live,uint64_t domainBase,int64_t nativeBase,uint64_t oldRequestHighwater){
        try{
            if(bytes.size()>Limit||!catchup::F::sealed(bytes)||!identities(old,next,archived,live))return {};
            catchup::W::Reader r{bytes.first(bytes.size()-32)};
            if(r.u(4)!=Magic||r.u(2)!=Version||r.u(2)!=0)return {};
            auto n=r.u(4);
            if(!r.ok||!n||n>ActivationLimit||n>r.bytes.size()-r.pos)return {};
            auto pin=(ActivationEnvelope::verify)(r.bytes.subspan(r.pos,size_t(n)),archivedBound,prior,old,archived,live,domainBase,nativeBase);
            if(!pin)return {};
            r.pos+=size_t(n);n=r.u(4);
            if(!r.ok||!n||n>catchup::F::MaxRecord||n!=r.bytes.size()-r.pos)return {};
            auto record=catchup::F::decode(r.bytes.subspan(r.pos,size_t(n)),next,pin->archivedRoot,prior.record);
            if(!record||!record->metadata||!successorMatches(*pin,record->bound,*record->metadata,next,live,oldRequestHighwater))return {};
            auto ledger=catchup::F::accumulate(prior.ledger,record->bound->source->sink,next);
            if(!ledger)return {};
            auto canonical=encode(archivedBound,prior,old,next,archived,live,domainBase,nativeBase,oldRequestHighwater,record->bound,*record->metadata);
            if(!canonical||!catchup::F::equal(bytes,*canonical))return {};
            // Commit/manifest MUST pin the outer record hash, not the inner
            // V2 hash. Subsequent ordinary records chain to this exact hash.
            return Verified{record->bound,Receipt{record->bound->id.content.nextTx,catchup::W::hash(bytes),
                catchup::W::rootHash(*record->bound->finalRoot),*ledger},*record->metadata};
        }catch(...){return {};}
    }
};
// The exclusive F5 Journal receives this plan only from an independently
// verified server checkpoint admission. No packet/path inference. The
// native activation caller is intentionally not wired until R3 runtime.
class VerifiedDomainBoundary final : public catchup::F::DomainBoundaryPolicy {
    using Bound=catchup::J::BoundLease;
    using Receipt=catchup::F::Receipt;
    using Identity=catchup::W::Identity;
    using Bytes=catchup::F::Bytes;
    using Metadata=catchup::F::RequestMetadata;
    Identity Old,Next;
    Domain Archived,Live;
    Receipt Prior;
    uint64_t High,Tick;
    FrameMap Map;
    VerifiedDomainBoundary(Identity old,Identity next,Domain archived,Domain live,Receipt prior,
        uint64_t high,uint64_t tick,FrameMap map):Old(std::move(old)),Next(std::move(next)),Archived(std::move(archived)),
        Live(std::move(live)),Prior(std::move(prior)),High(high),Tick(tick),Map(std::move(map)){}
public:
    // The local trusted supervisor supplies the independent archive receipt,
    // old request high-water, clock anchors and new owner scope. This permits
    // opening the ONE original worker before decoding the archive, not a
    // second Journal reader/writer. Journal::recover verifies the actual
    // archived lease and metadata against every pin before admission.
    // Never construct these expectations from received packet bytes.
    static std::shared_ptr<const VerifiedDomainBoundary> createExpected(const Receipt& prior,
        const Identity& old,const Identity& next,const Domain& archived,const Domain& live,
        uint64_t archivedTick,uint64_t domainBase,int64_t nativeBase,uint64_t high){
        if(!DomainBoundaryRecord::compatible(old,next,archived,live)||!high||
           prior.tx<=1||prior.tx>=catchup::F::MaxTransactions||
           !catchup::F::encodeWitnessV2(prior,*old.registry))return {};
        auto map=FrameMap::create(archived,live,archivedTick,domainBase,nativeBase);
        if(!map)return {};
        return std::shared_ptr<const VerifiedDomainBoundary>(new VerifiedDomainBoundary(old,next,archived,live,
            prior,high,archivedTick,*map));
    }
    static std::shared_ptr<const VerifiedDomainBoundary> create(const Bound& archive,const Receipt& prior,
        const Identity& old,const Identity& next,const Domain& archived,const Domain& live,
        uint64_t domainBase,int64_t nativeBase,uint64_t high){
        if(!DomainBoundaryRecord::compatible(old,next,archived,live)||!high||
           prior.tx<=1||prior.tx>=catchup::F::MaxTransactions)return {};
        auto pin=CheckpointPin::make(archive,prior,old,archived,live,domainBase,nativeBase);
        if(!pin||pin->archivedActivation.content.request.id!=high)return {};
        return createExpected(prior,old,next,archived,live,pin->archivedRoot->tick(),domainBase,nativeBase,high);
    }
    const Identity& successorIdentity()const noexcept override{return Next;}
    const Receipt& priorReceipt()const noexcept override{return Prior;}
    uint64_t priorRequestHighwater()const noexcept override{return High;}
    bool matchesCheckpoint(const ExactIdentity& archived,uint64_t oldEpoch,const ExactIdentity& live,
                           uint64_t newEpoch,uint64_t base,int64_t native)const noexcept override{
        return Archived.session==archived&&Archived.epoch==oldEpoch&&Live.session==live&&Live.epoch==newEpoch&&
            Map.domainBase()==base&&Map.nativeBase()==native;
    }
    bool matchesArchive(const Identity& id)const noexcept override{
        return DomainBoundaryRecord::compatible(id,Next,Archived,Live)&&id.domainEpoch==Old.domainEpoch&&
            catchup::W::identityHash(id.config,*id.registry)==catchup::W::identityHash(Old.config,*Old.registry);
    }
    bool validateArchive(const Bound& b,const Receipt& r,const std::optional<Metadata>& m,uint64_t high)const override{
        return r==Prior&&high==High&&m&&m->key.scope.sessionEpoch==Archived.session&&
            m->key.scope.domainEpoch==Archived.epoch&&b&&b->finalRoot&&b->finalRoot->tick()==Tick&&
            catchup::receiptMatches(b,r,Old);
    }
    bool validateLive(const Bound& b,const Metadata& m)const noexcept override{
        if(!b||!b->source||!b->source->base||!b->finalRoot)return false;
        const auto& a=b->id;auto frame=Map.native(Live,a.completedDomainTick);
        return frame&&a.nativeOutputFrame==*frame&&m.key.scope.sessionEpoch==Live.session&&
            m.key.scope.domainEpoch==Live.epoch&&m.acceptedTick>=Map.domainBase()&&
            a.content.request.id>High&&a.content.baseTx>=Prior.tx&&a.content.nextTx<=catchup::F::MaxTransactions&&
            catchup::W::validId(a,Next,b->source->base->tick())&&catchup::F::validMetadata(m,a);
    }
    std::optional<Bytes> encodeBoundary(const Bound& archive,const Bound& successor,const Metadata& m)const override{
        return DomainBoundaryRecord::encode(archive,Prior,Old,Next,Archived,Live,Map.domainBase(),Map.nativeBase(),High,successor,m);
    }
    std::optional<catchup::F::Envelope> decodeBoundary(std::span<const uint8_t> bytes,const Bound& archive)const override{
        auto d=DomainBoundaryRecord::decode(bytes,archive,Prior,Old,Next,Archived,Live,Map.domainBase(),Map.nativeBase(),High);
        if(!d)return {};
        return catchup::F::Envelope{d->successor,d->receipt.record,d->metadata};
    }
};
}
