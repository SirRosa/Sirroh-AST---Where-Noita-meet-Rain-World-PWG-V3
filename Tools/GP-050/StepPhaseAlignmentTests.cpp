#include "PWGStepPhaseAlignment.h"
#include <cassert>
#include <limits>
#include <cstdio>
using namespace PWGStepPhase;
int main()
{
    Input a{.3,.5,1.,1.,1.,100.,110.,100.,100.,.05,.04};
    double x=-1;
    assert(Resolve(a,x)&&std::abs(x-.312)<1e-8);
    auto b=a;b.LocalTime=.6;assert(Resolve(b,x)&&std::abs(x-.588)<1e-8);
    auto reject=[&](Input i){x=-1;assert(!Resolve(i,x)&&x==-1);};
    b=a;b.SampleVX=-100;reject(b);
    b=a;b.Age=1;reject(b);
    b=a;b.LocalX=0;reject(b);
    b=a;b.LocalVX=150;reject(b);
    b=a;b.SampleTime=.95;b.LocalX=125;reject(b);
    b=a;b.SampleTime=.4;reject(b);
    b=a;b.Dt=0;reject(b);
    b=a;b.LocalTime=.01;b.SampleTime=.95;reject(b);
    b=a;b.LocalVX=std::numeric_limits<double>::quiet_NaN();reject(b);
    b=a;b.Age=.4;reject(b);
    std::puts("GP050_PHASE_ALIGNMENT 12/12");
}
