// CP102: real World32 opt-in path, not production MP or animation acceptance.
#include "Physics2D/GP020D32/World32.h"
#include <iostream>
#include <cstdlib>
#include <memory>
#include <iomanip>
using namespace d32;
static constexpr Key pawn{1,1};
static void check(bool b,const char* why){if(!b){std::cerr<<"FAIL "<<why<<std::endl;std::exit(1);}}
static std::unique_ptr<World> fixture(float rise,int dir,Pose start,bool ceiling=false){
    auto w=std::make_unique<World>(1,4,16*1024*1024,121,true);
    check(w->capsule(pawn,start.p,30,86,80)&&w->setPawn(pawn),"pawn");
    check(w->initialMotion(pawn,start.v,0,0),"initial motion");
    std::vector<XZ> v{{600,rise},{0,rise},{0,0},{-600,0}};
    if(dir<0){for(auto& x:v)x.x=-x.x;std::reverse(v.begin(),v.end());}
    for(size_t i=0;i+1<v.size();++i){
        auto a=v[i],b=v[i+1];
        check(w->chainSegment({1,i+2},i?v[i-1]:XZ{a.x+100,a.z},a,b,i+2<v.size()?v[i+2]:XZ{b.x-100,b.z},0),"chain");
    }
    if(ceiling)check(w->box({1,5},{-10.f*dir,188},{45,8},0),"ceiling");
    return w;
}
static std::vector<DriveSample> tick(World& w,float speed,std::vector<Command> more={}){
    std::vector<DriveSample> samples;
    more.insert(more.begin(),{Command::Drive,pawn,speed,{}, {},speed!=0});
    check(w.step(w.tick()+1,more,&samples),"world step");
    for(const auto& s:samples){
        check(s.stepCorrection.x==0&&s.stepCorrection.z==0,"no position correction");
        if(s.stepLiftImpulse>0)check(s.stepStance.id&&w.valid(s.stepStance)&&finite(s.stepStancePoint),"actual modeled stance for every upward impulse");
    }
    return samples;
}
static void settle(World& w){for(int i=0;i<30;++i){tick(w,0);w.confirm(w.tick());}}
static bool moved(const std::vector<DriveSample>& s){return std::any_of(s.begin(),s.end(),[](auto& a){return a.stepLiftImpulse>0;});}
static void ascend(float rise,float speed,int dir,bool ceiling=false){
    auto w=fixture(rise,dir,{{-480.f*dir,86},{}} ,ceiling);
    settle(*w);float maxDz=0,maxLoss=0,maxVxDelta=0;int air=0,lift=0,plans=0,sourceStance=0,targetStance=0;
    for(int i=0;i<1000&&w->pose(pawn).p.x*dir<100;++i){
        auto before=w->pose(pawn);bool prev=w->continuousStep(pawn).phase!=0;
        auto s=tick(*w,speed*dir);auto after=w->pose(pawn);
        if(!prev&&w->continuousStep(pawn).phase)++plans;
        if(!w->ground(pawn).support.id)++air;
        if(moved(s))++lift;
        if(auto foot=w->continuousFootPlan(pawn)){
            check(w->valid(foot->stance)&&w->valid(foot->other)&&foot->stance!=foot->other,"verified stable anchor keys");
            if(foot->onTarget)++targetStance;else ++sourceStance;
        }
        maxDz=std::max(maxDz,std::abs(after.p.z-before.p.z));
        maxVxDelta=std::max(maxVxDelta,std::abs(after.v.x-before.v.x));
        if(before.p.x*dir>-50&&before.p.x*dir<30)maxLoss=std::max(maxLoss,speed-std::abs(after.v.x));
        w->confirm(w->tick());
    }
    auto p=w->pose(pawn);
    std::cout<<"ASCEND h="<<rise<<" speed="<<speed<<" dir="<<dir<<" ceiling="<<ceiling<<" x="<<p.p.x<<" z="<<p.p.z<<" plans="<<plans<<" lift="<<lift<<" air="<<air<<" maxDz="<<maxDz<<" maxVxDelta="<<maxVxDelta<<" maxLoss="<<maxLoss<<" sourceStance="<<sourceStance<<" targetStance="<<targetStance<<std::endl;
    if(ceiling||rise>40){check(!lift&&p.p.x*dir<-25&&std::abs(p.p.z-86)<1,"invalid step rejected");return;}
    check(p.p.x*dir>=100&&std::abs(p.p.z-86-rise)<1&&w->ground(pawn).support.id,"actual landing");
    check(plans&&lift&&sourceStance&&targetStance&&maxDz<3.2f&&maxVxDelta<16.f,"continuous quality and stance transfer");
    check(speed<=120?maxLoss<2.f:speed-maxLoss>=140.f,"momentum");
}
static void startPlan(World& w){
    settle(w);
    for(int i=0;i<700;++i){auto s=tick(w,120);w.confirm(w.tick());if(moved(s)&&!w.ground(pawn).support.id)return;}
    check(false,"real active lift");
}
static void replayAndSeed(){
    auto w=fixture(30,1,{{-240,86},{}});
    startPlan(*w);auto at=w->tick();auto state=w->continuousStep(pawn);auto pose=w->pose(pawn);
    check(state.phase==1&&w->capture(),"capture active plan");
    for(int i=0;i<20;++i)tick(*w,120);
    const auto hash=w->stateHash(),planHash=w->continuousPlanHash();const auto after=w->pose(pawn);const auto next=w->continuousStep(pawn);
    check(w->restore(at)&&w->continuousStep(pawn)==state,"restore plan exactly");
    for(int i=0;i<20;++i)tick(*w,120);
    check(w->stateHash()==hash&&w->continuousPlanHash()==planHash&&w->continuousStep(pawn)==next,"exact native replay");
    // A cold predictor must carry the active plan explicitly, not infer
    // floor contact from the previous authority's root.
    auto cold=fixture(30,1,pose);
    auto bad=state;bad.upper={1,999};
    check(!cold->seedContinuousStep(pawn,bad),"missing anchor rejected");
    bad=state;bad.rise=.8f;check(!cold->seedContinuousStep(pawn,bad),"invalid height rejected");
    check(cold->seedContinuousStep(pawn,state),"valid active seed");
    for(int i=0;i<20;++i)tick(*cold,120);
    auto c=cold->pose(pawn);
    std::cout<<"REPLAY exact hash="<<hash<<" cold delta="<<std::hypot(c.p.x-after.p.x,c.p.z-after.p.z)<<" cm"<<std::endl;
    check(std::hypot(c.p.x-after.p.x,c.p.z-after.p.z)<1,"cold continuation scoped");
}
static void abortCase(int type){
    auto w=fixture(30,1,{{-240,86},{}});
    startPlan(*w);auto plan=w->continuousStep(pawn);check(plan.phase==1,"active before abort");
    std::vector<DriveSample> s;
    if(type==0)s=tick(*w,120,{{Command::Remove,plan.upper}});
    else if(type==1)s=tick(*w,0);
    else if(type==2)s=tick(*w,-120);
    else if(type==3)s=tick(*w,120,{{Command::Jump,pawn,450}});
    else {Command c{Command::StaticBox,{1,5}};c.p={500,500};c.half={10,10};s=tick(*w,120,{c});}
    check(!w->continuousStep(pawn).phase&&!w->continuousFootPlan(pawn)&&!moved(s),"plan canceled no continued upward impulse");
    std::cout<<"ABORT "<<type<<" PASS"<<std::endl;
}
static void genuineFallAndJump(){
    // A deep drop is not a stair. It must remain a genuine ballistic fall.
    auto w=fixture(80,-1,{{-240,166},{}});
    settle(*w);int air=0;float minVz=0;
    for(int i=0;i<240;++i){
        auto s=tick(*w,120);
        check(!moved(s)&&!w->continuousStep(pawn).phase,"no deep-drop plan");
        if(!w->ground(pawn).support.id)++air;
        minVz=std::min(minVz,w->pose(pawn).v.z);w->confirm(w->tick());
    }
    check(air>5&&minVz<-100,"actual free fall");
    auto j=fixture(30,1,{{-120,86},{}});settle(*j);
    auto s=tick(*j,120,{{Command::Jump,pawn,450}});
    bool held=false,applied=false;check(j->jumpObservation(pawn,held,applied)&&held&&applied,"native jump applied");
    check(j->pose(pawn).v.z>100&&!moved(s)&&!j->continuousFootPlan(pawn),"no step during jump");
    std::cout<<"NATIVE_DEEP_DROP_AND_JUMP_PASS"<<std::endl;
}
int main(){
    for(int dir:{1,-1})for(float speed:{60.f,120.f,300.f,400.f})for(float rise:{10.f,20.f,30.f,40.f})ascend(rise,speed,dir);
    ascend(80,120,1);ascend(30,120,1,true);
    replayAndSeed();for(int i=0;i<5;++i)abortCase(i);genuineFallAndJump();
    std::cout<<"CONTINUOUS_WORLD_OWNER_PASS (experimental only)"<<std::endl;
}
