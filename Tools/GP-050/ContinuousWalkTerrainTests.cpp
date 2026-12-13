// CP102 terrain matrix: experimental World32, no game or network launch.
#include "Physics2D/GP020D32/World32.h"
#include <iostream>
#include <cstdlib>
#include <string>
using namespace d32;
static constexpr Key pawn{1,1};
static void check(bool b,const char* why){if(!b){std::cerr<<"FAIL setup "<<why<<std::endl;std::exit(2);}}
static void chain(World& w,std::vector<XZ> v){
    for(size_t i=0;i+1<v.size();++i){
        auto a=v[i],b=v[i+1];
        check(w.chainSegment({1,i+2},i?v[i-1]:XZ{a.x+100,a.z},a,b,i+2<v.size()?v[i+2]:XZ{b.x-100,b.z},0),"chain");
    }
}
static bool run(const char* label,std::vector<XZ> contour,XZ start,float goal,float speed,int dir,int frames=1000){
    World w(1,4,16*1024*1024,121,true);
    check(w.capsule(pawn,start,30,86,80)&&w.setPawn(pawn),"pawn");
    chain(w,contour);
    for(int i=0;i<120;++i){check(w.step(w.tick()+1,{{Command::Drive,pawn,0,{}, {},false}}),"settle");w.confirm(w.tick());}
    float maxDz=0,maxLoss=0,maxVxDelta=0;int air=0,lift=0,plans=0;
    for(int i=0;i<frames&&w.pose(pawn).p.x*dir<goal;++i){
        const auto before=w.pose(pawn);
        const auto oldPlan=w.continuousStep(pawn);
        const auto prev=oldPlan.phase;
        std::vector<DriveSample> s;
        check(w.step(w.tick()+1,{{Command::Drive,pawn,speed*dir,{}, {},true}},&s),"walk");
        for(auto& a:s){
            check(a.stepCorrection.x==0&&a.stepCorrection.z==0,"no teleport");
            if(a.stepLiftImpulse>0)++lift;
        }
        auto after=w.pose(pawn);
        if(std::abs(after.v.x-before.v.x)>40.f)
            std::cout<<" COLLISION "<<label<<" dir="<<dir<<" speed="<<speed<<" tick="<<w.tick()<<" from="<<before.p.x<<","<<before.p.z<<" to="<<after.p.x<<","<<after.p.z<<" vx="<<before.v.x<<"->"<<after.v.x<<" plan="<<int(prev)<<"->"<<int(w.continuousStep(pawn).phase)<<" support="<<w.ground(pawn).support.id<<" kind="<<int(oldPlan.kind)<<" start="<<oldPlan.start<<" edge="<<oldPlan.edge<<" base="<<oldPlan.base<<" rise="<<oldPlan.rise<<" stance="<<int(oldPlan.stance)<<std::endl;
        if(!prev&&w.continuousStep(pawn).phase)++plans;
        if(!w.ground(pawn).support.id)++air;
        maxDz=std::max(maxDz,std::abs(after.p.z-before.p.z));maxVxDelta=std::max(maxVxDelta,std::abs(after.v.x-before.v.x));
        if(i>30)maxLoss=std::max(maxLoss,speed-std::abs(after.v.x));
        w.confirm(w.tick());
    }
    const auto p=w.pose(pawn);
    // Endpoint alone is not acceptance: reject the CP100/CP102 velocity
    // discontinuity even when the pawn eventually crosses the obstacle.
    const std::string kind(label);
    const bool continuous=maxVxDelta<=16.f&&maxDz<4.5f;
    const bool momentum=kind=="recorded floor"?(speed<=120?maxLoss<1.f:speed-maxLoss>=150.f):
        kind=="staircase"?(speed<=120?maxLoss<=25.f:speed-maxLoss>=200.f):
        kind=="cell"?(speed<=120?maxLoss<=20.f:speed-maxLoss>=175.f):true;
    const bool ok=p.p.x*dir>=goal&&w.ground(pawn).support.id&&continuous&&momentum;
    std::cout<<(ok?"PASS_SCOPED ":"FAIL ")<<label<<" dir="<<dir<<" speed="<<speed<<" x="<<p.p.x<<" z="<<p.p.z<<" plans="<<plans<<" lift="<<lift<<" air="<<air<<" maxDz="<<maxDz<<" maxVxDelta="<<maxVxDelta<<" maxLoss="<<maxLoss<<std::endl;
    return ok;
}
int main(){
    int n=0,pass=0;
    auto test=[&](const char* l,std::vector<XZ> v,XZ p,float goal,float speed,int dir,int frames=1000){++n;pass+=run(l,v,p,goal,speed,dir,frames);};
    for(int dir:{-1,1})for(float speed:{120.f,300.f}){
        test("notch",{{600,0},{25,0},{25,-20},{15,-20},{15,-40},{-15,-40},{-15,-20},{-25,-20},{-25,0},{-600,0}},{0,150},100,speed,dir);
        for(float width:{5.f,10.f}){
            std::vector<XZ> v{{600,0},{width,0},{width,width},{0,width},{0,0},{-600,0}};
            if(dir<0){for(auto& x:v)x.x=-x.x;std::reverse(v.begin(),v.end());}
            test("cell",v,{-120.f*dir,86},width+100,speed,dir);
        }
        for(float h:{10.f,20.f,30.f,40.f}){
            std::vector<XZ> v{{600,0},{0,0},{0,h},{-600,h}};
            if(dir<0){for(auto& x:v)x.x=-x.x;std::reverse(v.begin(),v.end());}
            test("descent",v,{-240.f*dir,86+h},100,speed,dir);
        }
        test("staircase",{{600,0},{180,0},{180,10},{160,10},{160,20},{140,20},{140,30},{120,30},{120,40},{100,40},{100,30},{80,30},{80,20},{60,20},{60,10},{40,10},{40,0},{-600,0}},{dir>0?-120.f:300.f,86},dir>0?260.f:80.f,speed,dir);
        test("recorded floor",{{650,-570},{480,-570},{480,-610},{320,-610},{320,-590},{220,-590},{220,-600},{210,-600},{210,-610},{200,-610},{200,-620},{180,-620},{180,-610},{170,-610},{170,-590},{160,-590},{160,-570},{-160,-570},{-160,-590},{-320,-590},{-320,-610},{-480,-610},{-480,-570},{-650,-570}},{-530.f*dir,-484},530,speed,dir);
    }
    std::cout<<"TERRAIN MATRIX "<<pass<<"/"<<n<<std::endl;return pass==n?0:1;
}
