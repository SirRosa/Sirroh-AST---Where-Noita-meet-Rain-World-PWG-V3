#pragma once
#include "WorldField/GP050/RequestIdentity.h"
#include "WorldField/Persistence/F5Journal.h"

namespace pwg::gp050 {
// Read-only projection of the existing F5 committed prefix. No new ledger,
// identity reservation, execution or cost dispatch. Caller supplies Recovery
// obtained from the sole trusted WAL owner, and an independently authenticated
// exact archived scope. This is not a network admission or reauthentication.
// Fresh session/reconnect does not inherit the previous scope's authority.
// Historical proof is deliberately distinct from future R3 checkpoint mapping.
template<class Gate>
RequestAdmission queryRecoveredOutcome(const F5::Recovery& state,
    const RequestKey& key,const RequestScope& trusted,std::span<const uint8_t> payload,
    const J::BoundLease& active,const Gate& gate)noexcept {
    RequestAdmission result;
    if(!trusted.principal||!trusted.connectionIncarnation.valid()||
       !trusted.pawnGeneration||!trusted.sessionEpoch.valid()||!trusted.domainEpoch||
       !key.sequence||payload.size()!=52)return result;
    if(key.scope!=trusted){
        if(key.scope.principal==trusted.principal)result.outcome.status=RequestStatus::Expired;
        return result;
    }
    if(state.status!=F5::Status::Ok||!state.root||!state.ledger.isV2())return result;
    const auto* record=state.find(key);
    if(!record){
        result.outcome.status=RequestStatus::Expired;
        return result; // archive miss is never fresh admission
    }
    if(!std::equal(payload.begin(),payload.end(),record->metadata.payload.begin())){
        result.outcome.status=RequestStatus::Conflict;return result;
    }
    auto& out=result.outcome;
    out.status=RequestStatus::Pending;out.j1=record->metadata.request;
    out.acceptedTick=record->metadata.acceptedTick;
    // A durable row is not a gameplay Success. Require the exact fully
    // published recovered head from the existing gate, after repair/replay.
    if(state.tail||state.needsManifest||!active||!active->finalRoot||
       !gate.recoveredHead(active))return result;
    const auto receipt=gate.publishedReceipt(active);
    const auto tx=state.root->transaction();
    if(!receipt||*receipt!=F5::Receipt{tx,state.lastRecord,
       F5::W::rootHash(*state.root),state.ledger}||
       active->finalRoot->transaction()!=tx||
       F5::W::rootHash(*active->finalRoot)!=receipt->root||
       state.requests.empty()||state.requests.back().activation!=active->id||
       record->receipt.tx>tx)return result;
    out.status=RequestStatus::Success;out.cost=record->metadata.cost;
    out.activation=record->activation;out.receipt=record->receipt;
    return result;
}
}
