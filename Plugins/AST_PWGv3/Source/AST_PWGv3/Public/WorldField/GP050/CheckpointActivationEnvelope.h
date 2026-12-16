#pragma once
// K50-C: distinct versioned content/clock activation envelope. Does not
// authorize a native spawn, install physics/render, or change F5 identity.
// The receiver must independently hold the verified archive and live owner
// scope/anchors; packet bytes may never create that expectation.
#include "FreshCheckpointMap.h"
namespace pwg::gp050::fresh {
class ActivationEnvelope final {
    using JRoot=catchup::J::Root;
    using Bound=catchup::J::BoundLease;
    using Receipt=catchup::F::Receipt;
    using Identity=catchup::W::Identity;
    using Bytes=catchup::F::Bytes;
    static constexpr uint32_t Magic=0x35414350u; // PCA5, separate from mutation codec
    static constexpr uint16_t Version=1;
    static constexpr size_t Limit=4096;
    static void exact(catchup::W::Writer& w,const ExactIdentity& i){
        w.u(i.bytes,1);for(size_t n=0;n<i.bytes;++n)w.u(uint8_t(i.value[n]),1);
    }
public:
    // Build solely from the independently pinned archived lease and exact
    // fresh owner scope. Archived transaction/tick/nativeOutputFrame are
    // serialized unchanged. The new activation mapping is a distinct stamp.
    static std::optional<Bytes> encode(const Bound& archivedBound,const Receipt& receipt,
        const Identity& archivedIdentity,const Domain& archived,const Domain& live,
        uint64_t domainBase,int64_t nativeBase){
        try{
            auto pin=CheckpointPin::make(archivedBound,receipt,archivedIdentity,archived,live,domainBase,nativeBase);
            if(!pin)return {};
            auto durable=catchup::F::encodeWitnessV2(receipt,*archivedIdentity.registry);
            if(!durable||durable->size()>catchup::F::ProductMarkerBytes)return {};
            catchup::W::Writer w;w.u(Magic,4);w.u(Version,2);w.u(0,2);
            w.digest(catchup::W::identityHash(archivedIdentity.config,*archivedIdentity.registry));
            w.u(archivedIdentity.fieldEpoch,8);
            catchup::W::activation(w,pin->archivedActivation);
            w.u(pin->archivedRoot->transaction(),8);w.u(pin->archivedRoot->tick(),8);
            w.u(durable->size(),2);w.bytes.insert(w.bytes.end(),durable->begin(),durable->end());
            exact(w,archived.session);w.u(archived.epoch,8);
            exact(w,live.session);w.u(live.epoch,8);
            w.u(pin->liveMap.domainBase(),8);w.u(uint32_t(pin->liveMap.nativeBase()),4);
            catchup::F::seal(w);
            if(w.bytes.size()>Limit)return {};
            return std::move(w.bytes);
        }catch(...){return {};}
    }
    // A byte stream is not a trusted clock, session, receipt, or root.
    // Exact canonical comparison with independent local pins refuses
    // unknown versions, trailing bytes, resealed forged data, and stale scope.
    // Parenthesized name avoids Unreal Engine function-like verify macro.
    static std::optional<CheckpointPin> (verify)(std::span<const uint8_t> bytes,
        const Bound& archivedBound,const Receipt& receipt,const Identity& archivedIdentity,
        const Domain& archived,const Domain& live,uint64_t domainBase,int64_t nativeBase){
        if(bytes.size()>Limit||!catchup::F::sealed(bytes))return {};
        auto expected=encode(archivedBound,receipt,archivedIdentity,archived,live,domainBase,nativeBase);
        if(!expected||!catchup::F::equal(bytes,*expected))return {};
        return CheckpointPin::make(archivedBound,receipt,archivedIdentity,archived,live,domainBase,nativeBase);
    }
};
}
