// CP113: actual native contour readback plus visible-leg binding; portable tests.
#include "WorldField/GP050/StepCourse.h"
#include "Physics2D/GP020D32/World32.h"
#include "PWGStepLegBinding.h"
#include <cassert>
#include <cstdio>
#include <limits>
namespace F=pwg::field;
namespace S=pwg::gp050::stepcourse;
using namespace d32;
int main(){
    using PWGStepPose::SelectSourceLeg;
    const double nan=std::numeric_limits<double>::quiet_NaN();
    assert(SelectSourceLeg(8,3,0,false)==1);
    assert(SelectSourceLeg(8,3,0,true)==0);
    assert(SelectSourceLeg(30,3,0,true)==1);
    assert(SelectSourceLeg(18,3,0,true)==1);
    assert(SelectSourceLeg(3,8,1,true)==1);
    assert(SelectSourceLeg(nan,3,0,true)==1);
    assert(SelectSourceLeg(3,nan,1,true)==0);
    assert(SelectSourceLeg(nan,nan,0,true)==-1);
    std::puts("GP050_LEG_BINDING 8/8");
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=0x4a314632;cfg.seed=847;
    cfg.side=128;cfg.cellCmNumerator=10;cfg.cellCmDenominator=1;
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    assert(reg);
    auto chunks=F::a2::j1prep::fixture(cfg,*reg,1,2,1,7,42);
    assert(S::Prepare(cfg,*reg,chunks));
    auto store=F::FieldStore::create(cfg,reg,std::move(chunks));assert(store);
    auto content=F::a2::j1prep::prepareInitial(*store,store->read(),1,{{0,0},1,2},1,64*1024*1024);
    assert(content.error==F::a2::j1prep::Error::None&&content.content&&content.content->runs==44);
    const Key pawn{1,1};
    World w(1,4,16*1024*1024,121,true);
    assert(w.capsule(pawn,{-960,126},30,86,80)&&w.setPawn(pawn));
    uint64_t id=1;
    auto cv=[](const auto& p){return XZ{float(p.x*100.),float(p.z*100.)};};
    for(const auto& owner:content.content->geometry)for(const auto& r:owner.runs)
        assert(w.chainSegment({1,++id},cv(r.ghostBefore),cv(r.a),cv(r.b),cv(r.ghostAfter),.7f));
    assert(id==45);
    for(int i=0;i<30;++i){assert(w.step(w.tick()+1,{{Command::Drive,pawn,0,{}, {},false}}));w.confirm(w.tick());}
    const auto before=w.pose(pawn);const auto tick=w.tick();
    float z=0;Key a{},b{},c{};
    assert(w.continuousStaticFloor(pawn,-960,z,a)&&std::abs(z-40)<.01f&&a.epoch==1&&a.id>1);
    assert(w.continuousStaticFloor(pawn,-910,z,b)&&std::abs(z-40)<.01f&&a==b);
    assert(w.continuousStaticFloor(pawn,-850,z,c)&&std::abs(z-30)<.01f&&c!=a);
    assert(!w.continuousStaticFloor(pawn,-600,z,c)&&z==0&&c.id==0);
    assert(!w.continuousStaticFloor({1,99},-960,z,c)&&z==0&&c.id==0);
    assert(!w.continuousStaticFloor(pawn,std::numeric_limits<float>::quiet_NaN(),z,c));
    const auto after=w.pose(pawn);
    assert(w.tick()==tick&&before.p.x==after.p.x&&before.p.z==after.p.z&&before.v.x==after.v.x&&before.v.z==after.v.z&&w.healthy());
    std::printf("GP050_NATIVE_FLOOR 7/7 surface=%llu floor=40/30 no_mutation=1\n",(unsigned long long)a.id);
}
