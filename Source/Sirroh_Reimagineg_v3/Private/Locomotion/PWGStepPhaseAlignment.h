#pragma once
#include <cmath>
#include <algorithm>

namespace PWGStepPhase
{
// Position-aligned, bounded nonloop phase correction. No clip substitution,
// wrap, restart, motion state, root/capsule correction or authority input.
struct Input
{
    double LocalTime, SampleTime, Length, Rate, LocalRate;
    double LocalX, SampleX, LocalVX, SampleVX, Age, Dt;
};
inline bool Resolve(const Input& I,double& NewTime)
{
    const double values[]={I.LocalTime,I.SampleTime,I.Length,I.Rate,I.LocalRate,I.LocalX,I.SampleX,I.LocalVX,I.SampleVX,I.Age,I.Dt};
    for(double v:values)if(!std::isfinite(v))return false;
    if(I.Length<.15||I.LocalTime<0||I.LocalTime>I.Length||I.SampleTime<0||I.SampleTime>I.Length||
       I.Rate<.25||I.Rate>3.||I.LocalRate<.25||I.LocalRate>3.||I.Dt<=0||I.Dt>.1||
       I.Age<-.05||I.Age>.45||std::abs(I.SampleVX)<45||I.LocalVX*I.SampleVX<=0||
       std::abs(I.LocalVX-I.SampleVX)>std::max(20.,std::abs(I.SampleVX)*.15))return false;
    const double Travel=(I.LocalX-I.SampleX)/I.SampleVX;
    if(std::abs(Travel)>.25||I.Age-Travel<-.06||I.Age-Travel>.4)return false;
    const double Target=I.SampleTime+Travel*I.Rate;
    if(Target<.04||Target>I.Length-.04)return false;
    const double Error=Target-I.LocalTime;
    if(std::abs(Error)<.018||std::abs(Error)>.4)return false;
    const double Limit=std::min(.018,I.Dt*I.LocalRate*.3);
    const double Next=I.LocalTime+std::clamp(Error,-Limit,Limit);
    if(Next<.04||Next>I.Length-.04)return false;
    NewTime=Next;return true;
}
}
