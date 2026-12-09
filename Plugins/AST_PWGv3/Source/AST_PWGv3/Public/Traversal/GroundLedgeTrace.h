#pragma once
#include <algorithm>
#include <cmath>
#include <optional>

namespace pwg::traversal {
// Exact point membership in the original grounded AST forward capsule
// trace: radius 35, half-height 120, center Z +50. A conservative
// enclosing-circle query is only broad phase; it is not a trace hit.
// Invalid input stays distinct from a complete geometric miss.
inline std::optional<bool> originalGroundLedgeTrace(double cx,double cz,
        double tx,double tz,int outwardSide,double reach){
    if(!std::isfinite(cx)||!std::isfinite(cz)||!std::isfinite(tx)||!std::isfinite(tz)||
       !std::isfinite(reach)||reach<75.||reach>300.||
       (outwardSide!=-1&&outwardSide!=1))return {};
    const double forward=(tx-cx)*(-outwardSide);
    if(forward<0.)return false;
    const double end=cx-outwardSide*reach;
    const double dx=tx-std::clamp(tx,std::min(cx,end),std::max(cx,end));
    const double dz=tz-std::clamp(tz,cz+50.-85.,cz+50.+85.);
    return std::hypot(dx,dz)<=35.;
}
}
