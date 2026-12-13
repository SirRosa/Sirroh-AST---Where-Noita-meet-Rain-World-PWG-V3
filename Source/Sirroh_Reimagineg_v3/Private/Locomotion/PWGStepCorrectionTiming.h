#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace PWGStepPose
{
// Presentation budget only, independent of native step/plan identity.
struct FCorrectionBudget
{
    static constexpr double MaxSeconds=1./30.;
    static constexpr double TranslationCmPerSecond=90.;
    static constexpr double RotationDegPerSecond=720.;
    double Seconds=0.;
    static double Fraction(double Distance,double Limit)
    {
        if(!std::isfinite(Distance)||!std::isfinite(Limit)||Distance<0.||Limit<0.)return 0.;
        return Distance>0.?std::min(1.,Limit/Distance):1.;
    }
    double TranslationFraction(double Distance)const{return Fraction(Distance,TranslationCmPerSecond*Seconds);}
    double RotationFraction(double AngleDeg)const{return Fraction(AngleDeg,RotationDegPerSecond*Seconds);}
};
struct FRenderCorrectionClock
{
    std::uint64_t Frame=0;
    bool HasFrame=false;
    FCorrectionBudget Advance(std::uint64_t Now,double DeltaTime)
    {
        if(HasFrame&&Now<=Frame)return {};
        HasFrame=true;Frame=Now;
        return {std::isfinite(DeltaTime)?std::clamp(DeltaTime,0.,FCorrectionBudget::MaxSeconds):0.};
    }
};
}
