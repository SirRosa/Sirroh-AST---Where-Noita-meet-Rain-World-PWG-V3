// Exact CP107/110 canonical terrain contours -> native Box2D cold reconstruction.
// Portable only; no substitute for the live Unreal controller/animation test.
#include "WorldField/GP050/StepCourse.h"
#include "Physics2D/GP020D32/World32.h"
#include <cassert>
#include <cstdio>
#include <algorithm>
namespace F=pwg::field;
namespace S=pwg::gp050::stepcourse;
using namespace d32;
static constexpr Key Pawn{1,1};
int main(){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=0x4a314632;cfg.seed=847;
    cfg.side=128;cfg.cellCmNumerator=10;cfg.cellCmDenominator=1;
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    assert(reg);
    auto chunks=F::a2::j1prep::fixture(cfg,*reg,1,2,1,7,42);
    assert(S::Prepare(cfg,*reg,chunks));
    auto store=F::FieldStore::create(cfg,reg,std::move(chunks));assert(store);
    auto content=F::a2::j1prep::prepareInitial(*store,store->read(),1,{{0,0},1,2},1,64*1024*1024);
    assert(content.error==F::a2::j1prep::Error::None&&content.content&&content.content->runs==44);
    World w(1,4,16*1024*1024,121,true);
    assert(w.capsule(Pawn,{-1129.959f,126},30,86,80)&&w.setPawn(Pawn));
    uint64_t id=1;
    auto cv=[](const auto& p){return XZ{float(p.x*100.),float(p.z*100.)};};
    for(const auto& owner:content.content->geometry)for(const auto& r:owner.runs)
        assert(w.chainSegment({1,++id},cv(r.ghostBefore),cv(r.a),cv(r.b),cv(r.ghostAfter),.7f));
    assert(id==45);
    auto drive=[&](float speed,std::vector<DriveSample>* samples=nullptr){
        assert(w.step(w.tick()+1,{{Command::Drive,Pawn,speed,{}, {},speed!=0}},samples));
        assert(w.healthy());w.confirm(w.tick());
    };
    auto idle=[&](){
        for(int i=0;i<90;++i)drive(0);
        const auto p=w.pose(Pawn);
        return std::abs(p.v.x)<1.f&&std::abs(p.v.z)<1.f&&w.ground(Pawn).support.id;
    };
    assert(idle());
    drive(1.605461f);
    auto plan=w.continuousStep(Pawn);
    printf("ACQUIRE phase=%d cap=%.6f\n",int(plan.phase),plan.speedLimit);
    float peak=0; const float x=w.pose(Pawn).p.x;
    for(int i=0;i<180;++i){drive(56.891876f);peak=std::max(peak,w.pose(Pawn).v.x);}
    printf("RAMP dx=%.4f peak=%.4f\n",w.pose(Pawn).p.x-x,peak);
    return plan.phase&&peak>30&&w.pose(Pawn).p.x-x>90?0:1;
}