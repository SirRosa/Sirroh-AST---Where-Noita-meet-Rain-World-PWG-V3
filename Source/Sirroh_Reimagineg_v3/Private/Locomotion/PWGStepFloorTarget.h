#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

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
// Render-only identity continuity. A real network receipt can advance
// several native ticks between adjacent render evaluations. Never infer
// a missing native plan, carry a plant across a geometry change, rewind,
// or preserve a visual anchor across a missing render frame. The caller
// independently revalidates the same static floor key, height and reach.
inline bool FloorPlantHistoryCompatible(bool MP,uint64_t PreviousNative,uint64_t Native,
        uint64_t PreviousRender,uint64_t Render)
{
    if(!PreviousNative||Native<PreviousNative)return false;
    const auto Gap=Native-PreviousNative;
    if(!MP)return Gap<=4;
    return Gap<=30&&PreviousRender!=UINT64_MAX&&Render>=PreviousRender&&Render-PreviousRender<=1;
}
// Hysteresis preserves the authored support phase, without locking a
// leg during an authored flight phase. A previous lock is retained only
// until it is no longer the lower leg or has left the support band.
inline int SelectFloorPlant(double Left,double Right,int Previous)
{
    if(!std::isfinite(Left)||!std::isfinite(Right))return -1;
    const double C[2]={Left,Right};
    const int Lower=Left<=Right?0:1;
    if(Previous>=0&&Previous<2&&C[Previous]<=18.&&C[Previous]<=C[1-Previous]+6.)return Previous;
    return C[Lower]<=12.?Lower:-1;
}
// The authored lower leg is only a candidate, not an observed plant.
inline bool CanAcquirePlant(double Gap,double HorizontalError)
{
    return std::isfinite(Gap)&&std::isfinite(HorizontalError)&&
           Gap>=-3.&&Gap<=6.&&HorizontalError>=0.&&HorizontalError<=18.;
}
// Ankle and ball are independent terrain samples. Correct the larger
// penetration, not the height at the capsule center. The allowance is
// bounded; a wall/large cliff is not a continuous step.
inline double FootFloorLift(double AnkleGap,double BallGap)
{
    if(!std::isfinite(AnkleGap)||!std::isfinite(BallGap))return 0.;
    return std::clamp(std::max(-AnkleGap,-BallGap),0.,40.);
}
// Smooth approach to a higher tread. Reserve a centimetre of rise
// per centimetre still to travel, so a swing can begin lifting before
// crossing a discontinuous edge. No anticipatory lift on a descent.
inline double AnticipatoryLift(double Gap,double Rise,double Distance)
{
    if(!std::isfinite(Gap)||!std::isfinite(Rise)||!std::isfinite(Distance)||
       Rise<=0.||Rise>40.5||Distance<=0.||Distance>24.)return 0.;
    return std::clamp(Rise-Gap-Distance,0.,40.);
}
struct FReachRange {double Min=0.,Max=0.;bool Valid=false;};
inline FReachRange VerticalReach(double HipZ,double GoalZ,double Horizontal,double Length)
{
    if(!std::isfinite(HipZ)||!std::isfinite(GoalZ)||!std::isfinite(Horizontal)||
       !std::isfinite(Length)||Length<=0.||Horizontal<0.||Horizontal>=Length)return {};
    const double V=std::sqrt(Length*Length-Horizontal*Horizontal);
    const double Lo=std::max(-24.,GoalZ-HipZ-V),Hi=std::min(24.,GoalZ-HipZ+V);
    return {Lo,Hi,Lo<=Hi};
}
inline double PelvisShift(FReachRange Support,FReachRange Free)
{
    if(!Support.Valid)return 0.;
    const double Lo=std::max(Support.Min,Free.Min),Hi=std::min(Support.Max,Free.Max);
    if(Free.Valid&&Lo<=Hi)return std::clamp(0.,Lo,Hi);
    return std::clamp(0.,Support.Min,Support.Max);
}
}
