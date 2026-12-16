#pragma once
#include "WorldField/Plan/G2RegionPlan.h"

namespace pwg::gp060 {
enum class RouteEvidence : uint8_t { Pass, Blocked, Unavailable };
enum class RouteResolution : uint8_t { Accepted, Repaired, Rejected, Unresolved };
struct RouteRepairResult { RouteResolution status; uint8_t repairs; };

// G5 policy only: repair/reverify immutable candidate before publication.
// Existing endpoint profile and portal identities are invariant for this call.
// Caller supplies canonical G4 evidence and atomically stages its own changes.
template<class Verify,class TryRepair,class Restore>
RouteRepairResult repairRouteBounded(uint32_t routeId,Verify verify,TryRepair repair,Restore restore) {
    auto evidence=verify(routeId);
    if(evidence==RouteEvidence::Pass) return {RouteResolution::Accepted,0};
    if(evidence==RouteEvidence::Unavailable) return {RouteResolution::Unresolved,0};
    uint8_t used=0;
    for(uint8_t attempt=0;attempt<3;++attempt) {
        if(!repair(routeId,attempt)) continue; // false leaves original candidate unchanged
        ++used;
        evidence=verify(routeId);
        if(evidence==RouteEvidence::Pass) return {RouteResolution::Repaired,used};
        restore(routeId); // every failed revision is discarded
        if(evidence==RouteEvidence::Unavailable) return {RouteResolution::Unresolved,used};
    }
    return {RouteResolution::Rejected,used};
}
}
