#pragma once
#include <cmath>
#include <cstdint>

namespace PWGProxyAnimationFloor
{
// Pure geometry policy shared with native offline tests. On failure neither
// output is modified; the caller retains the authored animation input.
inline bool Resolve(double L,double C,double R,uint64_t LK,uint64_t CK,uint64_t RK,
                    double Bottom,double& NX,double& NZ)
{
    if(!CK||LK!=CK||RK!=CK||!std::isfinite(L)||!std::isfinite(C)||!std::isfinite(R)||
       !std::isfinite(Bottom)||std::abs(C-(L*.5+R*.5))>.1||std::abs(Bottom-C)>6.)return false;
    const double X=L-R;
    const double Length=std::hypot(X,2.);
    if(!std::isfinite(Length)||Length<=0.)return false;
    const double NextX=X/Length,NextZ=2./Length;
    if(!std::isfinite(NextX)||!std::isfinite(NextZ)||NextZ<=0.)return false;
    NX=NextX;NZ=NextZ;return true;
}
}
