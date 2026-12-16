#pragma once
#include "WorldField/Plan/G6ValleySilhouette.h"

namespace pwg::gp060::wide {
struct LinkBand {int32_t floorQ,ceilingQ;};
inline int32_t sharedLinkFloor(int64_t edge,int32_t skyQ) {
    // At the valley's eastern end join the verified upper rock floor.
    // Other edges reserve an equally walkable aperture below their crest.
    return edge==1?780:edge==0?520:std::max(320,std::min(640,skyQ-500));
}
inline std::optional<LinkBand> linkBand(int64_t sector,int32_t xQ,
    int32_t westSkyQ,int32_t eastSkyQ,int32_t upperFootAtForkQ,bool fractured) {
    constexpr int half=2*BiomeSpanQ,westSpan=1600,eastSpan=720,flatQ=80,heightQ=448;
    if(xQ< -half||xQ>=half)return {};
    const int left=xQ+half,right=half-xQ;
    if(left>westSpan&&right>eastSpan)return {};
    const bool west=left<=westSpan;
    const auto edge=sector+int64_t(!west);
    const int shared=sharedLinkFloor(edge,west?westSkyQ:eastSkyQ);
    const int reach=std::max(0,(west?left:right)-flatQ);
    const int span=(west?westSpan:eastSpan)-flatQ;
    const int inner=west?(sector==0?224:fractured?685:385):
        (sector==0?upperFootAtForkQ:fractured?425:495);
    const int floor=shared+(inner-shared)*reach/span;
    return LinkBand{floor,floor+heightQ};
}
}
