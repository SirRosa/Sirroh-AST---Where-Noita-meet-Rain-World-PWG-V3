#pragma once
#include "WorldField/GP050/FreshCheckpointMap.h"
namespace pwg::gp050::fresh {
// Read-only projection for the existing tool admission path. The current
// bound must already be admitted by its native owner. An archived root
// remains historical; only the request is scoped to the live domain.
inline std::optional<uint64_t> toolDomainEpoch(const catchup::J::BoundLease& b,
        const CheckpointPin* pin=nullptr)noexcept{
    if(!b||!b->finalRoot||!b->id.content.request.domainEpoch||
       b->finalRoot->tick()!=b->id.activationTick||
       b->finalRoot->transaction()!=b->id.content.nextTx)return {};
    if(!pin)return b->id.content.request.domainEpoch;
    if(!pin->localActivation(b->id))return {};
    if(b->id==pin->archivedActivation&&b->finalRoot!=pin->archivedRoot)return {};
    return pin->liveMap.domain().epoch;
}
// The RPC still carries local NP ordinals. Map only the server-observed
// completed tick into durable time, never a remote clock or archived stamp.
// A positive signed range also keeps the existing tool outcome ABI exact.
inline std::optional<uint64_t> toolCompletedTick(uint64_t local,int64_t nextNative,
        const Domain& actual,const FrameMap* map=nullptr)noexcept{
    if(!local||!actual.valid())return {};
    const auto tick=map?map->localCompleted(actual,local,nextNative):std::optional<uint64_t>(local);
    return tick&&*tick<=uint64_t(INT64_MAX)?tick:std::nullopt;
}
inline bool recentToolIntent(uint64_t clientLocal,uint64_t observedLocal,uint64_t maxAge=30)noexcept{
    return clientLocal&&clientLocal<=observedLocal&&observedLocal-clientLocal<=maxAge;
}
}
