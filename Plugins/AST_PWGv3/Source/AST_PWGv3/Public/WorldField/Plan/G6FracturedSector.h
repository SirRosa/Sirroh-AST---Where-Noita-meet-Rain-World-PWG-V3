#pragma once
#include "WorldField/Plan/G6ValleySilhouette.h"

namespace pwg::gp060::fracture {
// Geometry contrast to the low, broad valley cavities. This is a working
// geological profile, not a decision about world names, colours or placement.
inline int32_t skyline(int32_t x,int crestQ) {
    static constexpr std::array<valley::Knot,20> ridge{{
        {-2560,631},{-2230,696},{-2010,866},{-1710,907},{-1570,775},
        {-1340,719},{-1190,454},{-980,405},{-793,535},{-480,565},
        {-349,705},{-122,911},{119,972},{391,813},{620,788},
        {838,651},{1212,723},{1515,850},{1980,891},{2560,692}}};
    const int32_t q=std::min(5120,std::abs(x));
    return valley::profile(ridge,x)+crestQ*(5120-q)/5120;
}
inline bool passage(int32_t x,int32_t z,uint64_t seed) {
    if(z<140)return false; // one connected mineral foundation
    const auto bias=int32_t(seed%97)-48;
    const auto ell=[&](int cx,int cz,int hw,int hh,int skew){
        const int64_t dz=z-2*cz,dx=x-2*cx+skew*dz/5+bias;
        const int64_t a=2*hw,b=2*hh;
        if(std::abs(dx)>a||std::abs(dz)>b)return false;
        return dx*dx*b*b+dz*dz*a*a<=a*a*b*b;
    };
    const int32_t fissureCenter=-3460+(z-720)/3+bias;
    const int32_t fissureWidth=168+valley::triangle(z+int32_t(seed%311),430)/3;
    const auto fissure=z>=320&&z<1280&&std::abs(x-fissureCenter)<fissureWidth;
    // Unbalanced chambers with conspicuous height changes; distinguish the
    // narrower oblique joints from the long traversable route in the valley.
    return fissure||ell(-1930,477,263,121,-2)||ell(-1300,271,462,161,1)||ell(-906,376,327,125,-2)||
        ell(-706,205,311,121,2)||ell(285,250,302,132,-3)||
        ell(644,399,263,211,1)||ell(953,616,278,117,-2);
}
}
