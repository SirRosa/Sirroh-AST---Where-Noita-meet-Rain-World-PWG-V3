#pragma once
// J2 AP reliable control only, never host bulk transfer or ordinary J3.
// Actual buffered NP traffic is charged in full, with independent Mover reserve.
// Preserve the old initial TX1 budget unchanged.
#include "WorldField/J3InitialPacing32.h"
namespace d32::terrain::j3::gp050join {
inline constexpr int64_t MaxAPControlBits=4096,MaxAPBufferedBits=4096;
inline bool apControlCredit(bool ready,int64_t queued,int64_t buffered,int64_t measured,
                            int64_t maxBunch,int64_t maxPacketBytes,int64_t packetOverhead)noexcept{
    using namespace pwg::j3pace;
    if(!ready||queued>=0||queued<INT32_MIN||buffered<0||buffered>MaxAPBufferedBits||
       measured<=0||measured>MaxAPControlBits||maxBunch<=0||maxBunch>65536||
       maxPacketBytes<=0||maxPacketBytes>8192||packetOverhead<0||packetOverhead>1024)return false;
    const int64_t payload=buffered+measured+RpcMarginBits;
    if(payload>maxBunch||payload>maxPacketBytes*8)return false;
    const int64_t charge=((payload+7)/8+packetOverhead)*8;
    return charge<=(maxPacketBytes+packetOverhead)*8&&-queued>=charge+MoverReserveBits;
}
}
