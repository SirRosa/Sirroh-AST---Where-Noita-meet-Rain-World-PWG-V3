#pragma once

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
}
