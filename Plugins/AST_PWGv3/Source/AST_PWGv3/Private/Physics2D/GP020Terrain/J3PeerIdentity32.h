// Portable identity values only; not authentication or a wire credential.
#pragma once
#include <cstdint>
namespace d32::terrain::j3 {
struct PeerPrincipal{
    uint64_t issuer=0,subject=0;
    bool valid()const noexcept{return issuer&&subject;}
    bool operator==(const PeerPrincipal&)const=default;
};
struct PeerConnection{
    uint64_t epoch=0;
    PeerPrincipal principal;
    uint64_t incarnation=0;
    bool valid()const noexcept{return epoch&&principal.valid()&&incarnation;}
    bool operator==(const PeerConnection&)const=default;
};
struct PeerPossession{
    PeerConnection connection;
    // Monotonic, server-issued object incarnation IDs, not client strings,
    // pointer addresses or raw UE PlayerId/PawnEpoch values.
    uint64_t controller=0,playerState=0,pawn=0;
    bool valid()const noexcept{return connection.valid()&&controller&&playerState&&pawn;}
    bool operator==(const PeerPossession&)const=default;
};
}
