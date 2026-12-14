#include "Physics2D/PWGv3ProxyAnimationFloorMath.h"
#include <cassert>
#include <cstdio>
#include <limits>
using PWGProxyAnimationFloor::Resolve;
int main()
{
    double x=9.,z=9.;
    assert(Resolve(10,10,10,2,2,2,10,x,z)&&x==0&&z==1);
    assert(Resolve(9,10,11,2,2,2,10,x,z)&&std::abs(x+std::sqrt(.5))<1e-12&&std::abs(z-std::sqrt(.5))<1e-12);
    assert(Resolve(11,10,9,2,2,2,10,x,z)&&x>0&&z>0);
    const auto fail=[&](double l,double c,double r,uint64_t lk,uint64_t ck,uint64_t rk,double b){
        x=9.;z=9.;assert(!Resolve(l,c,r,lk,ck,rk,b,x,z)&&x==9&&z==9);
    };
    fail(10,10,10,1,2,2,10);
    fail(10,10,10,0,0,0,10);
    fail(10,10,20,2,2,2,10);
    fail(10,10,10,2,2,2,17);
    fail(10,10,10,2,2,2,3);
    fail(std::numeric_limits<double>::quiet_NaN(),10,10,2,2,2,10);
    fail(10,10,10,2,2,2,std::numeric_limits<double>::infinity());
    std::puts("GP050_PROXY_ANIMATION_FLOOR 10/10");
}
