#include "WorldField/Visual/ShowcaseField.h"
#include "WorldField/Visual/SceneMode.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/J1FieldOwner.h"
#include <iostream>
#include <cstdlib>
namespace F=pwg::field; namespace A=F::a2; namespace J=pwg::j1; namespace S=F::visual::showcase;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
int main(){
    for(uint16_t resolution:{uint16_t(128),uint16_t(256)}){
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
        const auto active=A::scaledfixture::SelectFixture(cfg,resolution);CHECK(active);
        const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(registry);
        const int cm=int(cfg.cellCmNumerator),scale=10/cm;
        const auto sparse=S::chunks(cfg,*registry,1,*active,uint16_t(2*scale),uint16_t(scale),uint16_t(12*scale));
        CHECK(sparse.size()==16);
        const auto dense=S::denseWorldFixture(cfg,*registry,1,*active,sparse);CHECK(dense&&dense->size()==sparse.size());
        CHECK(!S::denseWorldFixture(cfg,*registry,1,*active,*dense)); // occupied, cannot reapply
        CHECK(!S::denseWorldFixture(cfg,*registry,2,*active,sparse));
        size_t changed=0,chunksChanged=0;
        bool onlyIslands=true,sameMaterialElsewhere=true;
        for(const auto& [key,old]:sparse){
            const auto next=dense->at(key);CHECK(next&&next->stamp()==old->stamp());
            if(old!=next)++chunksChanged;
            for(int z=0;z<resolution;++z)for(int x=0;x<resolution;++x){
                const int wx=int(key.x)*1280+x*cm,wz=int(key.z)*1280+z*cm;
                const int base=key.x<0?-1010:430;
                const bool expected=(key.z==0&&(key.x==-1||key.x==0)&&wx>=base&&wx<base+6*90&&
                    (wx-base)%90<20&&wz>=440&&wz<620&&(wz-440)%60<20);
                const auto a=old->at(x,z),b=next->at(x,z);
                if(a!=b){++changed;onlyIslands&=expected&&a==0&&b==7;}
                else sameMaterialElsewhere&=!expected;
            }
        }
        CHECK(onlyIslands&&sameMaterialElsewhere&&chunksChanged==2&&changed==36u*size_t(20/cm)*size_t(20/cm));
        // New field layout, actual GP030 owner preparation and content
        // admission. No renderer/MP launch or reuse of old timing fixture.
        auto prepare=[&](F::Chunks cells)->J::ContentLease{
            std::thread task;
            auto owner=A::J1FieldOwner::create(cfg,registry,std::move(cells),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
            CHECK(owner);const J::Origin origin{{0,0},1,2};
            const J::RequestKey key{17,1,9,0};
            CHECK(owner->beginInitial(9,origin,A::scaledfixture::FixtureLimits(*active)).code==J::Code::Pending);
            task.join();auto result=owner->poll(key);CHECK(result.code==J::Code::Ok&&result.lease);
            CHECK(A::admitContent(result.lease,*active));
            return result.lease;
        };
        auto a=prepare(sparse),b=prepare(*dense);CHECK(a&&b&&b->totalRuns==a->totalRuns+144&&b->totalRuns<=512);
        CHECK(a->id!=b->id&&active->accepts(a->unboundPreview->config())&&active->accepts(b->unboundPreview->config()));
        const auto da=S::decorations(*a->unboundPreview),db=S::decorations(*b->unboundPreview);
        CHECK(da&&db&&da->size()==db->size());
        bool sameDecor=true;
        for(size_t i=0;i<da->size();++i){
            const auto& x=(*da)[i];const auto& y=(*db)[i];
            sameDecor&=x.kind==y.kind&&x.cell.chunk==y.cell.chunk&&x.cell.x==y.cell.x&&x.cell.z==y.cell.z&&x.x==y.x&&x.z==y.z&&x.width==y.width&&x.height==y.height&&x.salt==y.salt;
        }
        CHECK(sameDecor);
        std::cout<<"WORLD_DENSITY_FIXTURE side="<<resolution<<" sparse_runs="<<a->totalRuns<<" dense_runs="<<b->totalRuns<<" decor="<<da->size()<<" changed_cells="<<changed<<" PASS"<<std::endl;
    }
    std::cout<<"PASS "<<checks<<" density fixture and admission checks"<<std::endl;
}
