#include "PWGStepFloorTarget.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace PWGStepPose;
int main(){
    FFloorTarget T;
    assert(FloorTarget(39,30,30,9,T)&&T.Clearance==0&&T.Z==39);
    assert(FloorTarget(39,30,70,9,T)&&T.Clearance==0&&T.Z==79);
    assert(FloorTarget(59,30,70,9,T)&&T.Clearance==20&&T.Z==99);
    assert(FloorTarget(79,70,30,9,T)&&T.Clearance==0&&T.Z==39);
    assert(FloorTarget(37,30,30,9,T)&&T.Clearance==0&&T.Z==39);
    assert(!FloorTarget(39,30,80,9,T)&&T.Z==0);
    assert(!FloorTarget(39,30,30,0,T));
    assert(!FloorTarget(std::numeric_limits<double>::quiet_NaN(),30,30,9,T));
    std::puts("GP050_FLOOR_TARGET PASS 8/8");
}
