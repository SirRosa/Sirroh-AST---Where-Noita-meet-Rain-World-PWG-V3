#include "WorldField/GP050/StepCourse.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace pwg::gp050::stepcourse;
int main(){
    int heights[5]={},cells=0,transitions=0;
    for(int x=-1280;x<1280;x+=Cell){
        const int h=Height(x);
        assert(h>=0&&h<=40&&h%Cell==0);
        ++heights[h/Cell];
        assert(!AddedSolid(x,FloorTop-Cell));
        assert(!AddedSolid(x,FloorTop+h));
        for(int z=FloorTop;z<FloorTop+40;z+=Cell){
            assert(AddedSolid(x,z)==(z<FloorTop+h));
            cells+=AddedSolid(x,z);
        }
        if(x>-1280&&h!=Height(x-Cell))++transitions;
        // Flat approach at both normal fixture starting regions.
        if((x>=-540&&x<-340)||(x>=340&&x<540))assert(h==0);
        if(x>=600&&x<=1040)assert(std::abs(h-Height(x-Cell))<=10);
    }
    assert(Height(-1040)==10&&Height(-760)==20&&Height(-300)==30&&Height(20)==40);
    assert(Height(-880)==0&&Height(-600)==0&&Height(-140)==0&&Height(180)==0);
    assert(Height(-1281)==0&&Height(1280)==0);
    for(int i=1;i<=4;++i)assert(heights[i]>=16);
    assert(transitions==20);
    assert(cells==256);
    std::printf("GP050_STEP_COURSE_LAYOUT PASS cells=%d transitions=%d widths=%d,%d,%d,%d\n",cells,transitions,heights[1],heights[2],heights[3],heights[4]);
    namespace F=pwg::field;
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=0x4a314632;cfg.seed=847;
    cfg.side=128;cfg.cellCmNumerator=10;cfg.cellCmDenominator=1;
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    assert(reg);
    auto chunks=F::a2::j1prep::fixture(cfg,*reg,1,2,1,7,42);
    assert(chunks.size()==12);
    const auto original=chunks;
    assert(Prepare(cfg,*reg,chunks));
    int delta=0;
    for(const auto& [key,chunk]:chunks){
        const auto& old=original.at(key);
        for(int z=0;z<128;++z)for(int x=0;x<128;++x){
            const auto before=old->at(x,z),after=chunk->at(x,z);
            if(before!=after){
                assert(key.z==0&&(key.x==-1||key.x==0));
                assert(before==0&&after==(key.x<0?7:42));
                assert(AddedSolid(int(key.x)*1280+x*Cell,z*Cell));
                ++delta;
            }
        }
        assert(chunk->stamp()==old->stamp());
    }
    assert(delta==256);
    const auto occupied=chunks;
    assert(!Prepare(cfg,*reg,chunks)&&chunks==occupied);
    auto invalid=original;invalid.erase(F::Key{0,0});
    const auto missing=invalid;
    assert(!Prepare(cfg,*reg,invalid)&&invalid==missing);
    auto store=F::FieldStore::create(cfg,reg,std::move(chunks));
    assert(store);
    auto result=F::a2::j1prep::prepareInitial(*store,store->read(),1,{{0,0},1,2},1,64*1024*1024);
    assert(result.error==F::a2::j1prep::Error::None&&result.content);
    assert(result.content->geometry.size()==2&&result.content->render.size()==2);
    assert(result.content->runs>40&&result.content->runs<=128);
    std::printf("GP050_STEP_COURSE_CANONICAL PASS delta=%d runs=%zu owners=%zu atomic_reject=2\n",
        delta,result.content->runs,result.content->geometry.size());
}
