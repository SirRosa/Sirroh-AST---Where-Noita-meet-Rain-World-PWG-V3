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
    assert(SelectFloorPlant(3,5,-1)==0);
    assert(SelectFloorPlant(7,3,0)==0);
    assert(SelectFloorPlant(10,3,0)==1);
    assert(SelectFloorPlant(20,21,0)==-1);
    assert(SelectFloorPlant(13,14,-1)==-1);
    auto R=VerticalReach(120,39,0,70);
    assert(R.Valid&&R.Min==-24&&R.Max==-11);
    assert(PelvisShift(R,{ -24,24,true})==-11);
    assert(PelvisShift(R,{0,20,true})==-11);
    assert(!VerticalReach(120,39,80,70).Valid);
    assert(!VerticalReach(180,39,0,70).Valid);
    assert(PelvisShift({-20,20,true},{-18,-7,true})==-7);
    assert(CanAcquirePlant(0.,0.));
    assert(CanAcquirePlant(6.,18.));
    assert(!CanAcquirePlant(30.,4.));
    assert(!CanAcquirePlant(-4.,2.));
    assert(!CanAcquirePlant(2.,19.));
    assert(FootFloorLift(-2.,-12.)==12.);
    assert(FootFloorLift(3.,4.)==0.);
    assert(FootFloorLift(-60.,2.)==40.);
    assert(AnticipatoryLift(0,30,20)==10);
    assert(AnticipatoryLift(0,30,5)==25);
    assert(AnticipatoryLift(8,30,10)==12);
    assert(AnticipatoryLift(40,30,10)==0);
    assert(AnticipatoryLift(0,-30,10)==0);
    assert(AnticipatoryLift(0,50,5)==0);
    assert(AnticipatoryLift(0,30,25)==0);
    std::puts("GP050_FLOOR_TARGET PASS 34/34");
}
