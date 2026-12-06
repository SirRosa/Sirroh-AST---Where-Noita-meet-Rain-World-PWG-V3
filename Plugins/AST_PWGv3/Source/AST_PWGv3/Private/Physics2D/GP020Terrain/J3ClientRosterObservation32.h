// Client-side observation pin, not authentication or a second roster.
// Logical values come from the trusted UE observation adapter; actual object
// handles are local only and never serialized. A different actor incarnation
// requires a new admission/replica, not an in-place numeric ID substitution.
#pragma once
#include <array>
#include <cstdint>
namespace d32::terrain::j3 {
template<class Handle> struct ClientMemberObservation {
    uint64_t player=0,generation=0;
    Handle playerState,pawn;
    bool local=false;
    bool valid()const noexcept{
        return player&&generation&&playerState.valid()&&pawn.valid()&&playerState!=pawn;
    }
    bool operator==(const ClientMemberObservation&)const=default;
};
template<class Handle> struct ClientRosterObservation {
    std::array<ClientMemberObservation<Handle>,2> members{};
    bool valid(uint64_t recipient)const noexcept{
        const auto& a=members[0];const auto& b=members[1];
        return recipient&&a.valid()&&b.valid()&&a.player<b.player&&a.local!=b.local&&
            (a.local?a.player:b.player)==recipient&&
            a.playerState!=b.playerState&&a.playerState!=b.pawn&&a.pawn!=b.playerState&&a.pawn!=b.pawn;
    }
    bool matches(const ClientRosterObservation& actual,uint64_t recipient)const noexcept{
        return valid(recipient)&&actual.valid(recipient)&&members==actual.members;
    }
};
}
