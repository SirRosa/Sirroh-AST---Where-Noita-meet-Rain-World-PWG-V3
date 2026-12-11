#pragma once
#include <cstdint>

namespace pwg::traversal {
// Match the existing producer: a new ledge edge is exclusive of another
// ledge edge, held BackHop, automatic air check, ground check and drop.
inline bool NativeAstHopCommandValid(unsigned Up,unsigned Down,unsigned Back,
                                     bool AirPresent,unsigned Air,unsigned Drop,unsigned Ground) {
    if(!AirPresent||Up>1||Down>1||Back>2||Air||Drop||Ground)return false;
    if(Back==2)return false;
    return Up+Down+Back==1;
}
// ProduceInput prioritizes GroundCheck over every new/held Hop edge and
// AirCheck. A far-hop confirmation is a separate CheckParkour branch.
// Held reach direction alone is allowed (it is not a second edge).
inline bool NativeAstGroundCommandValid(unsigned Ground,bool AirPresent,
                                       unsigned Air,unsigned Drop,unsigned Up,
                                       unsigned Down,unsigned Back,bool ReachConfirm) {
    return Ground==1&&AirPresent&&!Air&&!Drop&&!Up&&!Down&&!Back&&!ReachConfirm;
}
// Confirm is the exclusive original CheckParkour branch. Held Reach
// direction without confirmation remains a separate neutral/preview input.
inline bool NativeAstReachConfirmValid(unsigned direction,std::uint64_t confirm,bool AirPresent,
                                       unsigned Air,unsigned Drop,unsigned Ground,
                                       unsigned Up,unsigned Down,unsigned Back){
    return (direction==1||direction==2)&&confirm&&AirPresent&&
        !Air&&!Drop&&!Ground&&!Up&&!Down&&!Back;
}
// A grounded LowerDrop starts a new traversal, unlike terminal release.
// Its original X producer suppresses all other edge/held reach commands.
inline bool NativeAstLowerDropCommandValid(bool AirPresent,unsigned Air,unsigned Drop,
                                           unsigned Ground,unsigned Up,unsigned Down,unsigned Back,
                                           unsigned ReachDirection,std::uint64_t ReachConfirm) {
    return AirPresent&&Drop==1&&!Air&&!Ground&&!Up&&!Down&&!Back&&!ReachDirection&&!ReachConfirm;
}
// Keep the existing attached direction threshold and BackHop suppression.
inline bool NativeAstOutwardRelease(bool hasDirection,double x,int outwardSide,bool backHeld){
    return !backHeld&&hasDirection&&x*outwardSide>.25;
}
// Release is a terminal transition, not a simultaneous successor.
inline bool NativeAstSuccessorAllowed(bool due,bool sourceKnown,bool drop,bool away){
    return due&&sourceKnown&&!drop&&!away;
}
}
