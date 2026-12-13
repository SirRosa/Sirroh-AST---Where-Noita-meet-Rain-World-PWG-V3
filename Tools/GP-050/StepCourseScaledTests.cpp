// CP128: exact geometry of both scaled course profiles. No network claim.
#include "WorldField/GP050/StepCourse.h"
#include "WorldField/ScaledFixtureA.h"
#include <cassert>
#include <cstdio>
namespace F=pwg::field;namespace A=F::a2;namespace S=pwg::gp050::stepcourse;
int main(){
 auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});assert(reg);
 for(uint16_t side:{uint16_t(128),uint16_t(256)}){
  F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=0x4a314632;cfg.seed=847;
  auto active=A::scaledfixture::SelectFixture(cfg,side);assert(active);
  const int cell=cfg.cellCmNumerator,scale=10/cell;
  auto chunks=A::j1prep::fixture(cfg,*reg,1,2*scale,scale,7,42,*active);assert(chunks.size()==active->resident().size());
  const auto original=chunks;
  assert(S::Prepare(cfg,*reg,chunks));
  size_t changed=0;
  for(const auto& [key,chunk]:chunks){
   const auto& old=*original.at(key);
   for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x)if(old.at(x,z)!=chunk->at(x,z)){
    assert(key.z==0&&(key.x==-1||key.x==0));
    assert(old.at(x,z)==0&&chunk->at(x,z)==(key.x<0?7:42));
    assert(S::AddedSolid(int(key.x)*1280+int(x)*cell,int(z)*cell));++changed;
   }
   assert(old.stamp()==chunk->stamp());
  }
  assert(changed==size_t(256*scale*scale));
  const auto prepared=chunks;assert(!S::Prepare(cfg,*reg,chunks)&&chunks==prepared);
  auto store=F::FieldStore::create(cfg,reg,std::move(chunks));assert(store);
  auto g=A::j1prep::prepareInitial(*store,store->read(),1,{{0,0},1,2},1,256*1024*1024,*active);
  assert(g.error==A::j1prep::Error::None&&g.content&&g.content->runs==44);
  assert(g.content->geometry.size()==active->owners().size());
  printf("GP050_SCALED_COURSE PASS side=%u cell=%d changed=%zu runs=%zu owners=%zu\n",unsigned(side),cell,changed,g.content->runs,g.content->geometry.size());
 }
}
