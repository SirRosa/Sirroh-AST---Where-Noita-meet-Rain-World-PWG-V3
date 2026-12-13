// Actual portable native owner/Box2D 3.2, not mocked character movement.
#include "Physics2D/GP020D32/World32.h"
#include <iostream>
#include <cstdlib>
#include <string>
using namespace d32;
static void check(bool a,const char* why){if(!a){std::cerr<<"FAIL "<<why<<std::endl;std::exit(1);}}
static void walk(World& w,Key p,float speed,int n){
    for(int i=0;i<n;++i){
        check(w.step(w.tick()+1,{{Command::Drive,p,speed,{}, {},speed!=0}}),"step");
        bool held=false,applied=false;
        check(w.jumpObservation(p,held,applied)&&!held&&!applied,"no jump command or impulse");
        w.confirm(w.tick());
    }
}
static void report(const char* label,World& w,Key p){
    auto a=w.pose(p);auto g=w.ground(p);
    std::cout<<label<<" pos="<<a.p.x<<","<<a.p.z<<" vel="<<a.v.x<<","<<a.v.z<<" ground="<<g.support.id<<std::endl;
}
static void chain(World& w,std::vector<XZ> v){
    for(size_t i=0;i+1<v.size();++i){
        auto a=v[i],b=v[i+1];auto before=i?v[i-1]:XZ{a.x+100,a.z};
        auto after=i+2<v.size()?v[i+2]:XZ{b.x-100,b.z};
        check(w.chainSegment({1,i+2},before,a,b,after,0),"chain segment");
    }
}
static void stair(float rise,bool fixed,int dir=1,float speed=120){
    World w(1);Key p{1,1};
    check(w.capsule(p,{-80.f*dir,86},30,86,80)&&w.setPawn(p),"pawn");
    std::vector<XZ> v{{600,rise},{0,rise},{0,0},{-600,0}};
    if(dir<0){for(auto& x:v)x.x=-x.x;std::reverse(v.begin(),v.end());}
    chain(w,v);
    walk(w,p,0,30);walk(w,p,speed*dir,speed<120?300:120);report("stair",w,p);
    if(fixed&&rise<=40)check(w.pose(p).p.x*dir>60,"walk over step");
    if(fixed&&rise>40)check(w.pose(p).p.x*dir<-25&&w.pose(p).p.z<90,"no tall wall climb");
}
static void notch(int dir,float speed){
    World w(1);Key p{1,1};
    check(w.capsule(p,{0,150},30,86,80)&&w.setPawn(p),"notch pawn");
    chain(w,{{600,0},{25,0},{25,-20},{15,-20},{15,-40},{-15,-40},{-15,-20},{-25,-20},{-25,0},{-600,0}});
    walk(w,p,0,120);check(w.ground(p).support.id!=0,"notch landed");
    const auto at=w.tick();check(w.capture(),"notch capture");
    auto run=[&](){for(int i=0;i<60;++i)check(w.step(w.tick()+1,{{Command::Drive,p,speed*dir,{}, {},true}}),"notch step");return w.stateHash();};
    auto h=run();report("notch walk",w,p);check(w.pose(p).p.x*dir>40,"notch walking escape");
    check(w.restore(at),"notch restore");check(run()==h,"notch replay exact");
}
static void bump(float height,float width,int dir,float speed){
    World w(1);Key p{1,1};check(w.capsule(p,{-80.f*dir,86},30,86,80)&&w.setPawn(p),"bump pawn");
    std::vector<XZ> v{{600,0},{width,0},{width,height},{0,height},{0,0},{-600,0}};
    if(dir<0){for(auto& x:v)x.x=-x.x;std::reverse(v.begin(),v.end());}
    chain(w,v);walk(w,p,0,30);walk(w,p,speed*dir,120);report("bump",w,p);
    check(w.pose(p).p.x*dir>width+60,"single cell bump");
}
static void staircase(){
    World w(1);Key p{1,1};check(w.capsule(p,{-80,86},30,86,80)&&w.setPawn(p),"staircase pawn");
    chain(w,{{600,0},{180,0},{180,10},{160,10},{160,20},{140,20},{140,30},{120,30},{120,40},{100,40},{100,30},{80,30},{80,20},{60,20},{60,10},{40,10},{40,0},{-600,0}});
    walk(w,p,0,30);walk(w,p,120,240);report("staircase",w,p);check(w.pose(p).p.x>220,"multiple cells both ascent/descent");
}
// Top contour extracted from the immutable Tx4 occupancy, trial E.
// The actual irregular floor includes 40/20/10 cm steps in both directions.
static void recordedFloor(int dir,float speed){
    World w(1);Key p{1,1};
    check(w.capsule(p,{-530.f*dir,-484},30,86,80)&&w.setPawn(p),"recorded floor pawn");
    chain(w,{{650,-570},{480,-570},{480,-610},{320,-610},{320,-590},{220,-590},
        {220,-600},{210,-600},{210,-610},{200,-610},{200,-620},{180,-620},
        {180,-610},{170,-610},{170,-590},{160,-590},{160,-570},{-160,-570},
        {-160,-590},{-320,-590},{-320,-610},{-480,-610},{-480,-570},{-650,-570}});
    walk(w,p,0,30);
    int airborne=0,longest=0,current=0;
    for(int i=0;i<720&&w.pose(p).p.x*dir<530;++i){
        walk(w,p,dir*speed,1);
        if(!w.ground(p).support.id){++airborne;++current;longest=std::max(longest,current);}else current=0;
    }
    walk(w,p,0,30);report("recorded floor",w,p);
    std::cout<<"recorded airborne frames="<<airborne<<" longest="<<longest<<std::endl;
    check(w.pose(p).p.x*dir>530&&w.ground(p).support.id,"actual irregular floor traversal");
}
static void lowCeiling(){
    World w(1);Key p{1,1};check(w.capsule(p,{-80,86},30,86,80)&&w.setPawn(p),"ceiling pawn");
    chain(w,{{600,20},{0,20},{0,0},{-600,0}});
    check(w.box({1,5},{0,190},{50,10},0),"ceiling");
    walk(w,p,0,30);walk(w,p,120,180);report("low ceiling",w,p);
    check(w.pose(p).p.x<-25&&w.pose(p).p.z<95,"no walking through low ceiling");
    check(w.freshPair(p,{1,5})>-.6f,"ceiling native collision preserved");
}
static void noInput(){
    World w(1);Key p{1,1};check(w.capsule(p,{-30,86},30,86,80)&&w.setPawn(p),"idle pawn");
    chain(w,{{600,30},{0,30},{0,0},{-600,0}});
    walk(w,p,0,120);report("idle",w,p);check(w.pose(p).p.z<90&&std::abs(w.pose(p).v.z)<1,"no unsolicited lift");
}
int main(int argc,char** argv){
    bool fixed=argc>1&&std::string(argv[1])=="fixed";
    stair(10,fixed);stair(20,fixed);stair(30,fixed);stair(40,fixed);stair(10,fixed,-1);
    if(!fixed){std::cout<<"BASELINE_OBSERVED"<<std::endl;return 0;}
    for(int dir:{-1,1}){
        stair(20,true,dir,300);stair(40,true,dir,300);stair(40,true,dir,60);
        stair(41,true,dir);stair(50,true,dir);stair(80,true,dir);stair(50,true,dir,300);
        notch(dir,120);notch(dir,300);bump(5,5,dir,120);bump(10,10,dir,120);bump(10,10,dir,300);
    }
    staircase();noInput();lowCeiling();
    for(int dir:{-1,1}){recordedFloor(dir,120);recordedFloor(dir,300);}
    std::cout<<"STEP_WALK_PASS"<<std::endl;
}
