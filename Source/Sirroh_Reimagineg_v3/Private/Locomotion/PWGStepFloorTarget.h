#pragma once
#include <algorithm>
#include <cmath>

namespace PWGStepPose
{
// Presentation only: preserve the authored swing clearance above the
// physical root base, move only vertically to the actual sampled floor.
// No imposed horizontal mathematical stance point.
struct FFloorTarget
{
    double Clearance=0.,Z=0.;
};
inline bool FloorTarget(double AuthoredZ,double RootBase,double Floor,double Ankle,FFloorTarget& Out)
{
    Out={};
    if(!std::isfinite(AuthoredZ)||!std::isfinite(RootBase)||!std::isfinite(Floor)||
       !std::isfinite(Ankle)||Ankle<1.||Ankle>25.||std::abs(Floor-RootBase)>40.5)return false;
    const double Clearance=std::max(0.,AuthoredZ-RootBase-Ankle);
    const double Z=Floor+Ankle+Clearance;
    if(std::abs(Z-AuthoredZ)>40.5)return false;
    Out={Clearance,Z};return true;
}
}
