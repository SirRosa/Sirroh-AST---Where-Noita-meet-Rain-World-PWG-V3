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
    assert(w.capsule(Pawn,{-400,126},30,86,80)&&w.setPawn(Pawn));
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
    int passed=0;bool previousCrossed=true;
    for(int phase=0;phase<4;++phase){
        const int dir=phase%2?1:-1;
        const float speed=phase<2?145.f:300.f,target=dir*1100.f;
        const float start=w.pose(Pawn).p.x;
        float maxDz=0,maxVxDelta=0,maxAbsVz=0,peak=0;int plans=0,air=0,ticks=0;
        bool noCorrections=true,center[4]{};
        constexpr int cx[]={-960,-680,-220,100};
        constexpr int cz[]={40,50,60,70};
        while(w.pose(Pawn).p.x*dir<1100.f&&ticks<2100){
            const auto prior=w.pose(Pawn);
            const auto priorPlan=w.continuousStep(Pawn);
            std::vector<DriveSample> s;drive(speed*dir,&s);++ticks;
            auto p=w.pose(Pawn);
            const auto plan=w.continuousStep(Pawn);
            if(((phase==1&&p.p.x>=-980.f&&p.p.x<=-745.f)||(p.p.x>=550.f&&p.p.x<=1060.f))&&(priorPlan.phase!=plan.phase||priorPlan.kind!=plan.kind||priorPlan.stance!=plan.stance||ticks%30==0)){
                const auto g=w.ground(Pawn);
                std::printf("GP050_APPROACH tick=%d x=%.3f z=%.3f vx=%.3f vz=%.3f old=%d/%d new=%d/%d stance=%d start=%.3f edge=%.3f rise=%.3f lower=%.3f upper=%.3f support=%llu normal=(%.3f,%.3f)\\n",ticks,p.p.x,p.p.z,p.v.x,p.v.z,int(priorPlan.kind),int(priorPlan.phase),int(plan.kind),int(plan.phase),int(plan.stance),100*plan.start,100*plan.edge,100*plan.rise,100*plan.lowerX,100*plan.upperX,(unsigned long long)g.support.id,g.nx,g.nz);
            }
            for(const auto& a:s)noCorrections&=a.stepCorrection.x==0&&a.stepCorrection.z==0;
            maxDz=std::max(maxDz,std::abs(p.p.z-prior.p.z));
            const float dv=std::abs(p.v.x-prior.v.x);
            if(dv>16.f&&dv>maxVxDelta)std::printf("GP050_JOLT phase=%d tick=%d x=%.3f z=%.3f vx=%.3f->%.3f old=%d/%d new=%d/%d support=%llu\n",phase+1,ticks,p.p.x,p.p.z,prior.v.x,p.v.x,int(priorPlan.kind),int(priorPlan.phase),int(plan.kind),int(plan.phase),(unsigned long long)w.ground(Pawn).support.id);
            maxVxDelta=std::max(maxVxDelta,dv);
            maxAbsVz=std::max(maxAbsVz,std::abs(p.v.z));
            peak=std::max(peak,std::abs(p.v.x));
            plans+=bool(w.continuousFootPlan(Pawn));air+=!w.ground(Pawn).support.id;
            for(int i=0;i<4;++i)if(std::abs(p.p.x-cx[i])<=10&&std::abs(p.p.z-86-cz[i])<=3)center[i]=true;
        }
        auto end=w.pose(Pawn);
        bool crossed=end.p.x*dir>=1100.f;
        bool reachedAll=true;int centers=0,requiredCenters=0;
        for(int i=0;i<4;++i)if((cx[i]-start)*dir>0&&(target-cx[i])*dir>0){++requiredCenters;reachedAll&=center[i];centers+=center[i];}
        bool stopped=idle();
        // Direct comparison to the CP102 native criteria, not final visual acceptance.
        bool ok=previousCrossed&&crossed&&reachedAll&&stopped&&noCorrections&&maxDz<4.5f&&maxVxDelta<=16.f&&plans>0;
        previousCrossed=crossed&&stopped;
        passed+=ok;
        std::printf("GP050_CANONICAL_ROUTE %s phase=%d start=%.2f end=%.2f speed=%.0f peak=%.2f ticks=%d centers=%d/%d plans=%d air=%d dz=%.3f dvx=%.3f maxVz=%.2f noCorrection=%d stopped=%d\n",
            ok?"PASS_SCOPED":"FAIL",phase+1,start,end.p.x,speed,peak,ticks,centers,requiredCenters,plans,air,maxDz,maxVxDelta,maxAbsVz,int(noCorrections),int(stopped));
    }
    std::printf("GP050_CANONICAL_COURSE_ROUTE %d/4\n",passed);
    return passed==4?0:1;
}
