// CP105: actual native gait samples consumed by UE authored-clip test.
// Not an in-game presentation or MP test; no fabricated contact.
#include "Physics2D/GP020D32/World32.h"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <cstdlib>
using namespace d32;
static constexpr Key pawn{1,1};
static void require(bool b,const char* why){if(!b){std::cerr<<"FAIL "<<why<<std::endl;std::exit(1);}}
static int trace(std::ostream& out,int id,int dir,float speed,float rise,int kind){
    World w(1,4,16*1024*1024,121,true);
    const float startZ=kind==2?86+rise:86;
    require(w.capsule(pawn,{-480.f*dir,startZ},30,86,80)&&w.setPawn(pawn),"pawn");
    std::vector<XZ> v;
    if(kind==0)v={{600,rise},{0,rise},{0,0},{-600,0}};
    else if(kind==2)v={{600,0},{0,0},{0,rise},{-600,rise}};
    else if(kind==3)v={{600,0},{25,0},{25,-20},{-25,-20},{-25,0},{-600,0}};
    else v={{600,0},{5,0},{5,5},{0,5},{0,0},{-600,0}};
    if(dir<0){for(auto& x:v)x.x=-x.x;std::reverse(v.begin(),v.end());}
    for(size_t i=0;i+1<v.size();++i){
        auto a=v[i],b=v[i+1];
        require(w.chainSegment({1,i+2},i?v[i-1]:XZ{a.x+100,a.z},a,b,i+2<v.size()?v[i+2]:XZ{b.x-100,b.z},0),"chain");
    }
    for(int i=0;i<30;++i){require(w.step(w.tick()+1,{{Command::Drive,pawn,0,{}, {},false}}),"settle");w.confirm(w.tick());}
    int samples=0;bool sourceSeen=false,targetSeen=false;
    for(int i=0;i<1000&&w.pose(pawn).p.x*dir<180;++i){
        std::vector<DriveSample> s;
        require(w.step(w.tick()+1,{{Command::Drive,pawn,speed*dir,{}, {},true}},&s),"walk");
        for(const auto& x:s)require(x.stepCorrection.x==0&&x.stepCorrection.z==0,"no teleport");
        auto p=w.pose(pawn);
        if(auto f=w.continuousFootPlan(pawn)){
            const auto source=f->onTarget?f->otherPoint:f->stancePoint;
            const auto target=f->onTarget?f->stancePoint:f->otherPoint;
            const auto plan=w.continuousStep(pawn);
            require(w.valid(f->stance)&&w.valid(f->other)&&plan.lower.id&&plan.upper.id,"anchor identity");
            out<<id<<','<<dir<<','<<speed<<','<<kind<<','<<rise<<','<<w.tick()<<','<<p.p.x<<','<<p.p.z<<','<<p.v.x<<','<<p.v.z<<','<<source.x<<','<<source.z<<','<<target.x<<','<<target.z<<','<<f->progress<<','<<f->onTarget<<','<<(w.ground(pawn).support.id!=0)<<','<<int(f->kind)<<'\n';
            ++samples;sourceSeen|=!f->onTarget;targetSeen|=f->onTarget;
        }
        w.confirm(w.tick());
    }
    require(w.pose(pawn).p.x*dir>=180&&w.ground(pawn).support.id,"landed");
    require(samples>0&&sourceSeen&&targetSeen,"both native stances");
    std::cout<<"TRACE "<<id<<" kind="<<kind<<" dir="<<dir<<" speed="<<speed<<" rise="<<rise<<" samples="<<samples<<std::endl;
    return samples;
}
int main(int argc,char** argv){
    require(argc==2,"output path");
    std::ifstream exists(argv[1]);require(!exists.good(),"output must be new");
    std::ofstream out(argv[1]);require(bool(out),"open output");
    out<<std::setprecision(9)<<"case,dir,speed,fixture,rise,tick,x,z,vx,vz,sourceX,sourceZ,targetX,targetZ,progress,targetStance,grounded,kind\n";
    int cases=0,samples=0;
    for(int dir:{-1,1})for(float speed:{120.f,300.f})for(float h:{10.f,20.f,30.f,40.f}){
        samples+=trace(out,++cases,dir,speed,h,0);
        samples+=trace(out,++cases,dir,speed,h,2);
    }
    for(int dir:{-1,1})for(float speed:{120.f,300.f}){
        samples+=trace(out,++cases,dir,speed,20.f,3);
        samples+=trace(out,++cases,dir,speed,5.f,4);
    }
    out.close();require(bool(out),"write trace");
    std::cout<<"NATIVE_POSE_TRACE "<<cases<<" cases "<<samples<<" samples"<<std::endl;
}
