// Native Box2D 3.2 regression for GP-050: falling indefinitely on a narrow
// terrain notch. Same capsule dimensions, owner, contacts and motor as runtime.
#include "Physics2D/GP020D32/World32.h"
#include <iostream>
#include <cstdlib>
#include <string>
using namespace d32;
static void check(bool ok,const char* why){if(!ok){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
static void settle(World& w,Key p,int frames=180,float target=0){
    for(int i=0;i<frames;++i) {
        check(w.step(w.tick()+1,{{Command::Drive,p,target,{}, {},target!=0}}),"step");
        w.confirm(w.tick());
    }
}
static void report(const char* label,World& w,Key p){
    auto a=w.pose(p);auto g=w.ground(p);
    std::cout<<label<<" pos="<<a.p.x<<","<<a.p.z<<" vel="<<a.v.x<<","<<a.v.z
             <<" support="<<g.support.id<<" nz="<<g.nz<<" nx="<<g.nx<<" impulse="<<g.normalImpulse<<std::endl;
}
static void notch(bool fixed,float gap){
    World w(1);Key p{1,1},l{1,2},r{1,3};
    check(w.capsule(p,{0,150},30,86,80)&&w.setPawn(p),"capsule");
    check(w.box(l,{-100-gap*.5f,-50},{100,50},0)&&w.box(r,{100+gap*.5f,-50},{100,50},0),"notch geometry");
    settle(w,p);report("notch",w,p);
    auto a=w.pose(p);auto g=w.ground(p);
    check(std::abs(a.v.z)<1&&std::abs(a.p.x)<1,"stable physical rest in notch");
    check(w.pair(p,l).impulse>0&&w.pair(p,r).impulse>0,"two actual contact loads");
    if(!fixed){check(!g.support.id,"baseline reproduces unsupported rest");return;}
    check(g.support.id&&g.nz>=.7f&&g.normalImpulse>0,"notch supported");
    check(w.step(w.tick()+1,{{Command::Jump,p,450}}),"jump");
    report("notch jump",w,p);check(w.pose(p).v.z>100,"escape via native jump");
    settle(w,p);check(w.ground(p).support.id!=0,"reland notch");
}
// Terrain owner uses real one-sided chain segments. Match the 50 cm
// wide notch in the recovered 128/10 terrain at x=-215/+195, top z=-590.
static void chainNotch(float cx){
    World w(1);Key p{1,1};
    check(w.capsule(p,{cx,-440},30,86,80)&&w.setPawn(p),"chain capsule");
    const std::vector<XZ> v{{300,0},{25,0},{25,-20},{15,-20},{15,-40},{-15,-40},{-15,-20},{-25,-20},{-25,0},{-300,0}};
    for(size_t i=0;i+1<v.size();++i){
        auto at=[&](size_t k){return XZ{cx+v[k].x,-590+v[k].z};};
        const XZ a=at(i),b=at(i+1);
        XZ before=i?at(i-1):XZ{a.x+100,a.z};
        XZ after=i+2<v.size()?at(i+2):XZ{b.x-100,b.z};
        check(w.chainSegment({1,i+2},before,a,b,after,0),"chain segment");
    }
    settle(w,p);report("chain notch",w,p);
    check(std::abs(w.pose(p).p.z+517.422f)<.2f&&std::abs(w.pose(p).v.z)<1,"actual notch rest height");
    check(w.ground(p).support.id&&w.ground(p).nz>=.7f,"chain notch supported");
    const auto at=w.tick();check(w.capture(),"capture notch");
    auto step=[&](){check(w.step(w.tick()+1,{{Command::Jump,p,450}}),"chain jump");return w.stateHash();};
    const auto hash=step();const auto pose=w.pose(p);check(pose.v.z>100,"chain escape");
    check(w.restore(at),"restore notch");check(w.ground(p).support.id!=0,"restored native support");
    check(step()==hash&&std::abs(w.pose(p).v.z-pose.v.z)<.001f,"rollback deterministic jump");
}
int main(int argc,char** argv){
    const bool fixed=argc>1&&std::string(argv[1])=="fixed";
    notch(fixed,50);
    if(!fixed)return 0;
    notch(true,56);
    chainNotch(-215);chainNotch(195);
    {World w(1);Key p{1,1};check(w.capsule(p,{0,150},30,86,80)&&w.setPawn(p)&&w.box({1,2},{0,-20},{200,20},0),"flat");settle(w,p);report("flat",w,p);check(w.ground(p).support.id==2&&w.ground(p).nz>.99,"flat support");}
    {World w(1);Key p{1,1};check(w.capsule(p,{0,150},30,86,80)&&w.setPawn(p)&&w.segment({1,2},{-200,-80},{200,80},0),"ramp");settle(w,p,60);report("ramp",w,p);check(w.ground(p).support.id==2&&w.ground(p).nz>.7,"walkable ramp");}
    {World w(1);Key p{1,1};check(w.capsule(p,{0,150},30,86,80)&&w.setPawn(p)&&w.box({1,2},{-45,-100},{15,500},0)&&w.box({1,3},{45,-100},{15,500},0),"vertical walls");settle(w,p,15);report("walls",w,p);check(!w.ground(p).support.id&&w.pose(p).v.z<-100,"no false wall grounding");}
    {World w(1);Key p{1,1};check(w.capsule(p,{0,150},30,86,80)&&w.setPawn(p)&&w.segment({1,2},{-100,-200},{100,200},0),"steep slope");settle(w,p,30);report("steep",w,p);check(!w.ground(p).support.id,"no false steep slope grounding");}
    std::cout<<"IRREGULAR_NATIVE_LANDING_PASS\n";
}
