#pragma once
#include <cstdint>
#include <string>
namespace PWGAutoProtocol {
constexpr int64_t MaxTtlMs=5000, MaxHoldMs=2000, FutureSkewMs=250, MaxRequests=512;
struct Identity {
    std::string run, role, nonce, pawn;
    int64_t attempt=0, pid=0, pawnEpoch=0, readyEpoch=0;
};
struct Command {
    Identity id;
    std::string phase, op, key;
    int64_t version=0, seq=0, issued=0, ttl=0, lease=0;
};
inline bool Same(const Identity& a,const Identity& b) {
    return a.run==b.run && a.role==b.role && a.nonce==b.nonce && a.attempt==b.attempt && a.pid==b.pid;
}
inline bool Key(const std::string& k) {
    return k=="A"||k=="D"||k=="SpaceBar"||k=="LeftControl"||k=="LeftShift";
}
inline const char* Check(const Command& c,const Identity& live,int64_t last,int64_t utc,bool ready) {
    if(c.version!=1) return "version";
    if(!Same(c.id,live)) return "identity";
    if(c.seq<=last||c.seq<1||c.seq>MaxRequests) return "replay_or_sequence";
    if(c.id.pawn.empty()||c.id.pawn!=live.pawn||c.id.pawnEpoch!=live.pawnEpoch||c.id.readyEpoch!=live.readyEpoch) return "epoch";
    if(!ready||c.phase!="gameplay") return "not_gameplay_ready";
    if(c.ttl<1||c.ttl>MaxTtlMs||c.issued<1||c.issued>utc+FutureSkewMs||utc-c.issued>=c.ttl) return "expired_or_clock";
    if(c.op=="press"||c.op=="hold") {
        if(!Key(c.key)||c.lease<1||c.lease>MaxHoldMs) return "key_or_lease";
    } else if(c.op=="release") {
        if(!Key(c.key)||c.lease!=0) return "key_or_lease";
    } else if(c.op=="cancel"||c.op=="capture") {
        if(!c.key.empty()||c.lease!=0) return "key_or_lease";
    } else return "operation";
    return nullptr;
}
inline int64_t LeaseMs(const Command& c,int64_t utc) {
    const auto remaining=c.ttl-(utc-c.issued>0?utc-c.issued:0);
    return c.lease<remaining?c.lease:remaining;
}
}
