#pragma once
#include <cmath>
#include <cstdint>

namespace PWGProxyAnimationFloor
{
struct Point { double X,Y,Z; };
// Exact floor at the present capsule axis. No offset to bones/capsule.
// Reject discontinuities and non-ground contact; don't invent a location.
inline bool ResolveLocation(Point Original,Point Center,double HalfHeight,
                            double Floor,uint64_t Key,Point& Out)
{
    if(!Key||!std::isfinite(Floor)||!std::isfinite(HalfHeight)||HalfHeight<=0||
       !std::isfinite(Center.X)||!std::isfinite(Center.Y)||!std::isfinite(Center.Z)||
       !std::isfinite(Original.X)||!std::isfinite(Original.Y)||!std::isfinite(Original.Z)||
       std::abs(Center.Z-HalfHeight-Floor)>6.)return false;
    // Do not change a valid neighboring contact point: only replace
    // missing or inconsistent floor height (or a remote/stale location).
    if(std::abs(Original.Z-Floor)<=2.&&std::abs(Original.X-Center.X)<=HalfHeight&&
       std::abs(Original.Y-Center.Y)<=HalfHeight)return false;
    Out={Center.X,Center.Y,Floor};return true;
}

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
