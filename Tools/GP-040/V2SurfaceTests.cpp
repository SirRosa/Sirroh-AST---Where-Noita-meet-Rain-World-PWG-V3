#include "WorldField/Visual/V2Surface.h"
#include <iostream>
using namespace pwg::field;
using namespace pwg::field::visual;
bool eq(a2::Pixel a,a2::Pixel b){return a.b==b.b&&a.g==b.g&&a.r==b.r&&a.a==b.a;}
int main(){
 int count=0,fail=0; auto ck=[&](bool v){++count;if(!v)++fail;};
 v2::Cache cache;
 for(int n:{128,256})for(int k=-3;k<=3;++k)for(int z=0;z<n;++z){
  uint16_t q=uint16_t(z*(2560/n)+1280/n);
  for(uint16_t x:{uint16_t(0),uint16_t(2559)}){
   auto a=v2::sample({k,0},x,q,42),b=cache.get({k,0},x,q,42);
   ck(a&&b&&a->mass==b->mass&&a->layer==b->layer&&a->pore==b->pore&&a->grain==b->grain);
   if(!a||!b)continue;
   for(MaterialId id:{MaterialId(7),MaterialId(42)}){
    auto p=v2::shade(id,true,*a,40,false,false,32768);
    ck(p.a==255&&v2::shade(id,false,*a,0,true,false,0).a==0);
    ck(eq(p,v2::shade(id,true,*b,40,false,false,32768)));
    auto edge=v2::shade(id,true,*a,0,true,false,32768);ck(edge.a==255&&!eq(p,edge));
   }
  }
  auto l=v2::sample({k,0},2559,q,42),r=v2::sample({k+1,0},0,q,42);
  ck(l&&r&&std::abs(l->mass-r->mass)<.01&&std::abs(l->pore-r->pore)<.05);
 }
 for(int n:{128,256})for(int k=-4;k<=4;++k)for(int i=0;i<n;++i){
  uint16_t q=uint16_t(i*(2560/n)+1280/n);
  auto a=v2::sample({0,k},q,2559,42),b=v2::sample({0,k+1},q,0,42);
  ck(a&&b&&std::abs(a->mass-b->mass)<.01&&std::abs(a->pore-b->pore)<.05);
  auto g=v2::sample({k,-k},q,q,42);
  if(!g){ck(false);continue;}
  auto p=v2::shade(7,true,*g,40,false,false,32767);
  auto r=v2::shade(7,true,*g,40,false,false,32768);
  ck(std::abs(int(p.r)-r.r)<=1&&std::abs(int(p.g)-r.g)<=1&&std::abs(int(p.b)-r.b)<=1);
  auto before=cache.get({k,-k},q,q,42);
  for(int j=0;j<300;++j)cache.get({j,-j},q,q,43);
  auto after=cache.get({k,-k},q,q,42);
  ck(before&&after&&eq(v2::shade(42,true,*before,0,true,false,0),v2::shade(42,true,*after,0,true,false,0)));
 }
 ck(cache.bytes()<32768);ck(!cache.get({0,0},2560,0,42));
 std::cout<<"checks="<<count<<" failed="<<fail<<" cache_bytes="<<cache.bytes()<<"\n";return fail?1:0;
}