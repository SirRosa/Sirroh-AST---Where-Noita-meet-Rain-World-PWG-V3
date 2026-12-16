#include "WorldField/Visual/V2RasterDelta.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "WorldField/ContentAdmissionA.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/J1FieldOwner.h"
#include <iostream>
#include <cstdlib>
namespace F=pwg::field; namespace A=F::a2; namespace J=pwg::j1; namespace S=F::visual::showcase; namespace V=F::visual::v2;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<std::endl;return 1;}}while(false)
int main(){
 for(uint16_t n:{uint16_t(128),uint16_t(256)}){
  F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
  auto active=A::scaledfixture::SelectFixture(cfg,n);CHECK(active);
  auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(reg);
  int scale=10/int(cfg.cellCmNumerator);
  auto cells=S::chunks(cfg,*reg,1,*active,uint16_t(2*scale),uint16_t(scale),uint16_t(12*scale));CHECK(cells.size()==16);
  std::thread task;
  auto owner=A::J1FieldOwner::create(cfg,reg,std::move(cells),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);CHECK(owner);
  J::Origin origin{{0,0},1,2};J::RequestKey key{17,1,9,0};
  CHECK(owner->beginInitial(9,origin,A::scaledfixture::FixtureLimits(*active)).code==J::Code::Pending);
  task.join();auto result=owner->poll(key);CHECK(result.code==J::Code::Ok&&result.lease);
  CHECK(A::admitContent(result.lease,*active));
  auto root=result.lease->unboundPreview;
  size_t solid=0,air=0;
  auto weight=[](F::Key k,uint16_t x,uint16_t){return uint16_t(std::clamp((double(k.x)*2560+x+640)/1280.,0.,1.)*65535);};
  for(auto k:active->owners()){
   auto p=F::a1::render(root,k,{{0,0},1,2},9,size_t(n)*n,3);
   auto q=F::a1::render(root,k,{{-1,-1},2,2},10,size_t(n)*n,3);CHECK(p.value&&q.value);
   auto a=V::styledRasterV2(*p.value,root,size_t(n)*n,weight),b=V::styledRasterV2(*q.value,root,size_t(n)*n,weight);CHECK(a.value&&b.value);
   for(uint16_t z=0;z<n;++z)for(uint16_t x=0;x<n;++x){
    auto i=size_t(n-1-z)*n+x;auto u=(*a.value)[i],v=(*b.value)[i];
    bool occupied=reg->find(root->chunks().at(k)->at(x,z))->solid;
    CHECK(u.a==(occupied?255:0));CHECK(u.a==v.a&&u.r==v.r&&u.g==v.g&&u.b==v.b);
    if(occupied)++solid;else ++air;
   }
   CHECK(!V::styledRasterV2(*p.value,root,size_t(n)*n-1,weight).value);
  }
  std::cout<<"SNAPSHOT side="<<n<<" solid="<<solid<<" air="<<air<<" occupancy/rebase PASS\n";
 }
}