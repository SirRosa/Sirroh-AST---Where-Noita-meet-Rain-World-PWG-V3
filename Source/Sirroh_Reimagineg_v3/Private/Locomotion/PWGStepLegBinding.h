#pragma once
#include <cmath>

namespace PWGStepPose
{
// Pick from the actual previous visible feet, not the uncorrected animation.
// A short chained stride on the same contact may keep its planted leg.
// Prefer continuity only if the previous foot is still reasonably close to
// the newly admitted source; never force a distant/invalid prior foot.
inline int SelectSourceLeg(double LeftDistance,double RightDistance,int PreviousLeg,bool SameContact)
{
    const bool L=std::isfinite(LeftDistance)&&LeftDistance>=0.;
    const bool R=std::isfinite(RightDistance)&&RightDistance>=0.;
    if(!L&&!R)return -1;
    if(!L)return 1;
    if(!R)return 0;
    if(SameContact&&(PreviousLeg==0||PreviousLeg==1)){
        const double Prev=PreviousLeg==0?LeftDistance:RightDistance;
        const double Other=PreviousLeg==0?RightDistance:LeftDistance;
        if(Prev<=20.&&Prev<=Other+6.)return PreviousLeg;
    }
    return LeftDistance<=RightDistance?0:1;
}
}
