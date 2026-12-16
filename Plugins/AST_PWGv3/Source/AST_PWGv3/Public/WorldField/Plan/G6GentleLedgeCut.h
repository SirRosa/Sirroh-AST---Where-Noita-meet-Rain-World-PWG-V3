#pragma once
#include <algorithm>
#include <cstdlib>
#include <optional>
#include <vector>

namespace pwg::gp060 {
// At most one exposed cell high and three columns wide. Never adds terrain;
// no leading-lip or underside cuts. The caller still needs native capsule
// clearance and a connected candidate, and prefers the unmodified ledge.
struct GentleLedgeCut {int first=0,count=0,row=0;};
template<class Solid>
inline std::vector<GentleLedgeCut> gentleLedgeCuts(int sideWidth,int fieldHeight,
    int face,int lipFloor,int inward,Solid solid){
    std::vector<GentleLedgeCut> result;
    if((inward!=1&&inward!=-1)||lipFloor<6||lipFloor+8>=fieldHeight)return result;
    const auto column=[&](int n){return inward>0?face+n:face-1-n;};
    if(column(0)<0||column(0)>=sideWidth||column(13)<0||column(13)>=sideWidth)return result;
    auto top=[&](int n)->std::optional<int>{
        const int x=column(n);
        for(int z=lipFloor+7;z>=lipFloor-4;--z){
            if(!solid(x,z))continue;
            // Keep at least two cells of thickness under the removed cell.
            if(z==lipFloor+7||!solid(x,z-1)||!solid(x,z-2))return {};
            return z;
        }
        return {};
    };
    for(int count=1;count<=3;++count)for(int start=3;start+count<=12;++start){
        const auto z=top(start),near=top(start-1),far=top(start+count);
        if(!z||!near||!far||*z>lipFloor+5||*z<lipFloor-2)continue;
        bool same=true;for(int n=start+1;n<start+count;++n)same=same&&top(n)==z;
        if(!same)continue;
        const int before=std::max(std::abs(*z-*near),std::abs(*z-*far));
        const int after=std::max(std::abs(*z-1-*near),std::abs(*z-1-*far));
        if(before>=2&&after<before)result.push_back({start,count,*z});
    }
    return result;
}
} // namespace pwg::gp060