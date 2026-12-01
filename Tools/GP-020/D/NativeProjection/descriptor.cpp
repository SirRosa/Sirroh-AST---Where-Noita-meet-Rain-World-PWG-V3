#include "CrateProjection32.h"
#include <iostream>
using namespace d32::native;
static int fails=0,total=0;
static void check(const char* label,bool pass){++total;fails+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static std::vector<XYZ> rect(double x,double ymin,double ymax,double z){
    std::vector<XYZ> p;for(double a:{-x,x})for(double b:{ymin,ymax})for(double c:{-z,z})p.push_back({a,b,c});return p;
}
int main(){
    auto box=rect(100,-100,100,100);
    auto convex=rect(100.099998,-100.112503,100.125,100.125);
    auto r=crate(box,convex,60);
    check("observed geometry envelope rectangle",r&&std::abs(r->half.x-100.099998)<1e-6&&std::abs(r->half.z-100.125)<1e-6&&std::abs(r->center.y-.0062485)<1e-6);
    check("authored mass and explicit planar inertia",r&&r->authoredMass==60&&r->planarInertia>40&&r->planarInertia<41);
    if(r)std::cout<<"half_x="<<r->half.x<<" half_y="<<r->half.y<<" half_z="<<r->half.z<<" planar_kg_m2="<<r->planarInertia<<"\n";
    auto altered=convex;for(auto& p:altered)if(p.x>0&&p.z>0)p.z-=5;
    check("nonrectangular convex rejected",!crate(box,altered,60));
    altered=box;for(auto& p:altered)p.x+=1;
    check("protruding second shape rejected",!crate(altered,convex,60));
    altered=convex;for(auto& p:altered)p.x+=.1;
    check("off-center geometry rejected",!crate(box,altered,60));
    altered=convex;altered.pop_back();
    check("incomplete hull rejected",!crate(box,altered,60));
    altered=convex;altered[0].x=std::numeric_limits<double>::quiet_NaN();
    check("nonfinite geometry rejected",!crate(box,altered,60));
    check("unknown mass rejected",!crate(box,convex,0));
    check("nonfinite mass rejected",!crate(box,convex,std::numeric_limits<double>::infinity()));
    auto tiny=rect(100,0,0,100);
    check("degenerate depth rejected",!crate(box,tiny,60));
    std::cout<<"DESCRIPTOR_RESULT "<<total-fails<<"/"<<total<<" PASS\n";return fails?1:0;
}
