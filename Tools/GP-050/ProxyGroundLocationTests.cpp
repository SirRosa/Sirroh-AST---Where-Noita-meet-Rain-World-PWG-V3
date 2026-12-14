#include "Physics2D/PWGv3ProxyAnimationFloorMath.h"
#include <cassert>
#include <limits>
#include <cstdio>
using namespace PWGProxyAnimationFloor;
int main()
{
    Point p{100,0,90},out{-1,-2,-3};
    auto no=[&](Point a,Point c,double h,double f,uint64_t key){
        out={-1,-2,-3};assert(!ResolveLocation(a,c,h,f,key,out));
        assert(out.X==-1&&out.Y==-2&&out.Z==-3);
    };
    assert(ResolveLocation({0,0,0},p,88,2,7,out)&&out.X==100&&out.Y==0&&out.Z==2);
    assert(ResolveLocation({100,0,42},p,88,2,7,out)&&out.Z==2);
    assert(ResolveLocation({500,0,2},p,88,2,7,out)&&out.X==100);
    no({100,0,2},p,88,2,7);
    no({105,0,3},p,88,2,7);
    no({100,0,42},p,88,2,0);
    no({100,0,42},p,88,20,7);
    no({100,0,42},p,-88,2,7);
    no({100,0,42},p,88,std::numeric_limits<double>::quiet_NaN(),7);
    no({100,0,std::numeric_limits<double>::infinity()},p,88,2,7);
    std::puts("GP050_FLOOR_LOCATION 10/10");
}
