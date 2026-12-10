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
}
