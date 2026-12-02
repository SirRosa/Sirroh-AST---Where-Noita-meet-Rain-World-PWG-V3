#include "DragTransfer.h"
#include <box2d/box2d.h>
#include <array>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <limits>
#include <algorithm>
using namespace gp020::drag_transfer;
int passed=0,failed=0;
void check(bool ok,const char* name){std::cout<<(ok?"PASS ":"FAIL ")<<name<<'\n';ok?++passed:++failed;}
struct Actual{double vx,vy,w;};
Actual runBox(float linear,float angular,float dt,int substeps,int ticks) {
    auto wd=b2DefaultWorldDef();wd.gravity={0,0};wd.workerCount=1;
    auto world=b2CreateWorld(&wd);
    auto bd=b2DefaultBodyDef();bd.type=b2_dynamicBody;bd.enableSleep=false;
    bd.gravityScale=0;bd.linearDamping=linear;bd.angularDamping=angular;
    auto body=b2CreateBody(world,&bd);
    auto sd=b2DefaultShapeDef();sd.density=1;
    auto shape=b2MakeBox(.25f,.5f);b2CreatePolygonShape(body,&sd,&shape);
    b2Body_SetLinearVelocity(body,{1.f,-.5f});
    b2Body_SetAngularVelocity(body,.3f);
    for(int i=0;i<ticks;++i)b2World_Step(world,dt,substeps);
    auto v=b2Body_GetLinearVelocity(body);
    const Actual result{v.x,v.y,b2Body_GetAngularVelocity(body)};
    b2DestroyWorld(world);
    return result;
}
bool near(double actual,double expected,double tol=3e-6) {
    return std::isfinite(actual)&&std::abs(actual-expected)<=tol;
}
int main(){
    std::cout<<std::setprecision(12);
    constexpr double T=1.0/60.0;
    constexpr unsigned substeps=4;
    const std::array<double,1> single{T};
    const std::array<double,4> four{T/4,T/4,T/4,T/4};
    const auto linear=finiteMatch(.01,single,T,substeps);
    const auto rodAngular=finiteMatch(.15,single,T,substeps);
    const auto payloadAngular=finiteMatch(500,single,T,substeps);
    check(linear.status==Status::FiniteMatch&&rodAngular.status==Status::FiniteMatch,"rod original linear/angular source factors have finite mapping");
    check(payloadAngular.status==Status::ChaosClampedToZero&&payloadAngular.multiplier==0,"payload angular500 source clamps at 1/60; no finite real coefficient");
    check(finiteMatch(500,four,T,substeps).status==Status::ChaosClampedToZero,"payload still clamps at four Chaos substeps of 1/240");
    const auto exactBoundary=finiteMatch(500,std::array<double,1>{.002},.002,4);
    check(exactBoundary.status==Status::ChaosClampedToZero,"exact clamp boundary");
    const auto shortStep=finiteMatch(500,std::array<double,1>{.001},.001,4);
    check(shortStep.status==Status::FiniteMatch&&near(shortStep.multiplier,.5,1e-14),"shorter native step is not universally clamped");
    const auto raw=runBox(.01f,500.f,float(T),int(substeps),1);
    check(raw.w>0&&raw.w<.3,"actual pinned Box2D raw500 does not stop in one 1/60 tick");
    const auto rod=runBox(float(linear.boxCoefficient),float(rodAngular.boxCoefficient),float(T),int(substeps),1);
    check(near(rod.vx,linear.multiplier)&&near(rod.vy,-.5*linear.multiplier)&&near(rod.w,.3*rodAngular.multiplier),"actual pinned Box2D mapped rod one tick");
    const auto longRun=runBox(float(linear.boxCoefficient),float(rodAngular.boxCoefficient),float(T),int(substeps),60);
    check(near(longRun.vx,std::pow(linear.multiplier,60),3e-5)&&near(longRun.vy,-.5*std::pow(linear.multiplier,60),3e-5)&&near(longRun.w,.3*std::pow(rodAngular.multiplier,60),3e-5),"actual pinned Box2D mapped rod one second");
    const auto fast=runBox(0,float(shortStep.boxCoefficient),.001f,4,1);
    check(near(fast.w,.15),"actual pinned Box2D mapped short nonclamped payload step");
    const auto twoNative=finiteMatch(.15,std::array<double,2>{T/3,T*2/3},T,4);
    const auto split=runBox(0,float(twoNative.boxCoefficient),float(T),4,1);
    check(twoNative.status==Status::FiniteMatch&&near(split.w,.3*twoNative.multiplier),"actual pinned Box2D variable native substeps equal horizon");
    check(std::abs(twoNative.boxCoefficient-rodAngular.boxCoefficient)>1e-6,"different native partitions do not have one exact coefficient");
    const auto zero=finiteMatch(0,single,T,4);
    const auto undamped=runBox(0,0,float(T),4,1);
    check(zero.status==Status::FiniteMatch&&zero.boxCoefficient==0&&near(undamped.vx,1)&&near(undamped.w,.3),"zero drag positive control");
    check(finiteMatch(.15,single,T,4,0).status==Status::Invalid,"override active blocks original property transfer");
    check(finiteMatch(.15,single,2*T,4).status==Status::Invalid,"different elapsed horizon denied");
    check(finiteMatch(-1,single,T,4).status==Status::Invalid&&finiteMatch(std::numeric_limits<double>::infinity(),single,T,4).status==Status::Invalid,"invalid property denied");
    check(finiteMatch(.15,std::array<double,1>{0},T,4).status==Status::Invalid&&finiteMatch(.15,single,T,0).status==Status::Invalid,"missing executed duration denied");
    std::cout<<"CONDITIONED_ONLY rodLinear="<<linear.boxCoefficient<<" rodAngular="<<rodAngular.boxCoefficient
             <<" raw500AngularAfter="<<raw.w<<" short500Mapped="<<shortStep.boxCoefficient
             <<" actualRodVx="<<rod.vx<<" actualRodW="<<rod.w
             <<" sourceRodFactorL="<<linear.multiplier<<" sourceRodFactorA="<<rodAngular.multiplier<<"\n";
    std::cout<<"DRAG_TRANSFER_RESULT "<<passed<<"/"<<passed+failed<<" PASS\n";
    return failed?1:0;
}
