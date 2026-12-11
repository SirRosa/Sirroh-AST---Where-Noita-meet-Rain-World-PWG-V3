#pragma once
// Explicit GP040 harness geometry only. Based on the existing CP230
// canonical BackHop target fixture; no product input or chooser override.
namespace pwg::field::backhopfixture {
struct Layout {
    int center=0;
    constexpr int sourceLeft()const{return center-100;}
    constexpr int sourceRight()const{return center+100;}
    constexpr bool solid(int x,int z)const{
        const int rel=x-center;
        return z>=30&&z<240&&((rel>=-100&&rel<100)||
            (rel>=300&&rel<360)||(rel>=-360&&rel<-300));
    }
    // Preserve the canonical two-owner floor material contract used by
    // the real J2 viewport witness. Column geometry/material is unchanged.
    constexpr int material(int x,int z)const{return z>=20&&z<30?(x<0?7:42):solid(x,z)?7:0;}
};
constexpr Layout select(bool autonomous){return {autonomous?400:-200};}
}