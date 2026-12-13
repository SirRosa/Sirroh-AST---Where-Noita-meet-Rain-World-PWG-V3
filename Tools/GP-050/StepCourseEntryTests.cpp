// CP117 independent witness: low proposed velocity and plan preview lead.
// Uses actual canonical contour; no Unreal, Mover edits, or changed physics.
#include "WorldField/GP050/StepCourse.h"
#include "Physics2D/GP020D32/World32.h"
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <limits>
namespace F=pwg::field;
namespace S=pwg::gp050::stepcourse;
using namespace d32;
static constexpr Key Pawn{1,1};
static void Build(World& w,XZ start){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=0x4a314632;cfg.seed=847;
    cfg.side=128;cfg.cellCmNumerator=10;cfg.cellCmDenominator=1;
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    assert(reg);
    auto chunks=F::a2::j1prep::fixture(cfg,*reg,1,2,1,7,42);
    assert(S::Prepare(cfg,*reg,chunks));
    auto store=F::FieldStore::create(cfg,reg,std::move(chunks));assert(store);
    auto c=F::a2::j1prep::prepareInitial(*store,store->read(),1,{{0,0},1,2},1,64*1024*1024);
    assert(c.error==F::a2::j1prep::Error::None&&c.content&&c.content->runs==44);
    assert(w.capsule(Pawn,start,30,86,80)&&w.setPawn(Pawn));
    uint64_t id=1;auto cv=[](const auto& p){return XZ{float(p.x*100.),float(p.z*100.)};};
    for(const auto& owner:c.content->geometry)for(const auto& r:owner.runs)
        assert(w.chainSegment({1,++id},cv(r.ghostBefore),cv(r.a),cv(r.b),cv(r.ghostAfter),.7f));
    assert(id==45);
}
static void Drive(World& w,float speed,bool active=true){
    assert(w.step(w.tick()+1,{{Command::Drive,Pawn,speed,{},{},active}}));
    assert(w.healthy());w.confirm(w.tick());
}
static bool LowIntent(){
    World w(1,4,16*1024*1024,121,true);Build(w,{-922.094360f,125.993179f});
    for(int i=0;i<60;++i)Drive(w,0,false);
    const auto a=w.pose(Pawn);
    const auto ground=w.ground(Pawn);
    for(int i=0;i<120;++i)Drive(w,-.893f);
    const auto b=w.pose(Pawn);
    float peak=0;
    for(int i=0;i<180;++i){Drive(w,-145.f);peak=std::max(peak,std::abs(w.pose(Pawn).v.x));}
    const auto c=w.pose(Pawn);
    const bool ok=ground.support.id&&std::abs(b.p.x-a.p.x)<3.f&&b.p.x-c.p.x>100.f&&peak>30.f;
    printf("GP050_LOW_INTENT %s support=%llu low_dx=%.5f low_vx=%.5f recovered_dx=%.3f peak=%.3f\n",ok?"PASS_SCOPED":"FAIL",(unsigned long long)ground.support.id,b.p.x-a.p.x,b.v.x,b.p.x-c.p.x,peak);
    return ok;
}
static bool Lead(){
    World w(1,4,16*1024*1024,121,true);Build(w,{-400,126});
    for(int i=0;i<60;++i)Drive(w,0,false);
    int admitted=0,published=0,early=0,late=0;uint64_t acquired=0;
    ContinuousStepState prev{};bool had=false;float acquireDistance=0;
    for(int i=0;i<720&&w.pose(Pawn).p.x>-1100;++i){
        Drive(w,-145.f);auto p=w.continuousStep(Pawn);auto plan=w.continuousFootPlan(Pawn);auto pose=w.pose(Pawn);
        bool changed=p.phase&&(!prev.phase||p.lower!=prev.lower||p.upper!=prev.upper||p.start!=prev.start||p.edge!=prev.edge);
        if(changed){++admitted;acquired=w.tick();had=false;
            acquireDistance=(p.start*100.f-pose.p.x)*p.dir;}
        if(p.phase&&plan&&!had){
            ++published;had=true;int64_t lead=int64_t(w.tick()-acquired);early+=lead>0;late+=lead==0;
            printf("GP050_PLAN_LEAD kind=%d acquired=%llu published=%llu lead_ticks=%lld source_ahead_at_admission_cm=%.3f progress=%.4f\n",
               int(p.kind),(unsigned long long)acquired,(unsigned long long)w.tick(),(long long)lead,acquireDistance,plan->progress);
        }
        if(!p.phase)had=false;
        prev=p;
    }
    printf("GP050_PLAN_LEAD_SUMMARY admitted=%d published=%d earlier=%d immediate=%d\n",admitted,published,early,late);
    return admitted>0&&published>0&&early>0;
}
int main(){const bool a=LowIntent(),b=Lead();return a&&b?0:1;}
