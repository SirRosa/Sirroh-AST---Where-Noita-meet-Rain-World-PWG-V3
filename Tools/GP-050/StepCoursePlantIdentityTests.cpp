#include "Locomotion/PWGStepFloorTarget.h"
#include <iostream>
using namespace PWGStepPose;
int main(){
 unsigned checked=0;
 for(unsigned gap=0;gap<=60;++gap)for(unsigned renderGap=0;renderGap<=5;++renderGap){
  if(FloorPlantHistoryCompatible(false,100,100+gap,1000,1000+renderGap)!=(gap<=4))return 1;
  if(FloorPlantHistoryCompatible(true,100,100+gap,1000,1000+renderGap)!=(gap<=30&&renderGap<=1))return 2;
  checked+=2;
 }
 if(FloorPlantHistoryCompatible(true,100,99,1000,1001)||FloorPlantHistoryCompatible(true,100,101,1000,999)||
    FloorPlantHistoryCompatible(true,100,101,UINT64_MAX,UINT64_MAX)||FloorPlantHistoryCompatible(true,0,1,1000,1001))return 3;
 checked+=4;
 std::cout<<"CP145 floor history PASS "<<checked<<" checks; no runtime claim\n";
}