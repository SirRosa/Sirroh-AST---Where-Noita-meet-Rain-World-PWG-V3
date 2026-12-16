#pragma once
#include <algorithm>
#include <array>
#include <optional>
#include "WorldField/Plan/G6GentleLedgeCut.h"

namespace pwg::gp060 {
// Return candidate edits to an EXISTING lip, never an added platform.
// Examine the entire 70 cm standing strip and one natural column beyond it.
// Native validation is authoritative; try original first, and never raise a cell.
template<class Solid, class Accept>
std::optional<std::vector<GentleLedgeCut>> chooseNaturalLandingCaps(
    int width,int height,int face,int lip,int inward,Solid solid,Accept accept){
    constexpr int strip=7, count=strip+1, maxRise=3, probeAbove=maxRise+2;
    if((inward!=1&&inward!=-1)||width<count||height<12||face<0||face>width||lip<5||lip>=height-probeAbove)return {};
    const auto column=[&](int i){return inward>0?face+i:face-1-i;};
    if(column(0)<0||column(0)>=width||column(count-1)<0||column(count-1)>=width)return {};
    std::array<int,count> p{};
    for(int i=0;i<count;++i){
        const int x=column(i);
        int z=lip+probeAbove;
        for(;z>=lip-maxRise-1&&!solid(x,z);--z){}
        if(z<lip-maxRise||z>lip+maxRise||!solid(x,z-1)||!solid(x,z-2))return {};
        // This is a continuous piece of rock, not an overlapping shelf or a bridge over air.
        if(i){
            const int below=std::min(p[i-1],z)-1;
            if(!solid(column(i-1),below)||!solid(x,below))return {};
        }
        p[i]=z;
    }
    if(p[0]!=lip)return {};
    const auto relief=[](const auto& a){
        const auto m=std::minmax_element(a.begin(),a.begin()+strip);
        return *m.second-*m.first;
    };
    if(relief(p)<=maxRise){
        bool gentle=true;
        for(int i=1;i<strip;++i)gentle=gentle&&std::abs(p[i]-p[i-1])<=1;
        if(gentle&&accept(std::vector<GentleLedgeCut>{}))return std::vector<GentleLedgeCut>{};
    }
    // Shave at most three one-cell caps in one pass. Keep the lip, existing
    // low points and outside column. A candidate may not steepen any seam,
    // form a new bump/pit, or reduce solid thickness below two cells.
    for(int budget=1;budget<=3;++budget){
        for(unsigned bits=1;bits<(1u<<(strip-1));++bits){
            auto q=p;
            std::vector<GentleLedgeCut> edits;
            bool thick=true, flatten=false;
            for(int i=1;i<strip;++i)if(bits&(1u<<(i-1))){
                const auto x=column(i);
                if(!solid(x,p[i]-3)||p[i]<std::min(p[i-1],p[i+1])){thick=false;break;}
                --q[i];edits.push_back({i,1,p[i]});
            }
            if(!thick||int(edits.size())!=budget||relief(q)>maxRise)continue;
            bool smooth=true;
            for(int i=1;i<count;++i){
                const int old=p[i]-p[i-1],now=q[i]-q[i-1];
                if(std::abs(now)>std::abs(old)||(old>0&&now<0)||(old<0&&now>0)||
                   (i<strip&&std::abs(now)>1)){smooth=false;break;}
                flatten=flatten||std::abs(now)<std::abs(old);
            }
            if(smooth&&flatten&&accept(edits))return edits;
        }
    }
    return {};
}
} // namespace pwg::gp060
