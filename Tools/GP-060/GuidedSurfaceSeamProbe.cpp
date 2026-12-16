#include "WorldField/Plan/G6GuidedWindow.h"
#include "WorldField/Visual/V2RasterDelta.h"
#include <iostream>
namespace G=pwg::gp060;namespace F=pwg::field;namespace V=F::visual::v2;
int main(){
 F::Config cfg{601,2,0x52363047454e31ULL,11,1,10,1,128};
 auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,180,90,540,0,true);
 auto active=F::a2::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,-1},{0,0}},512);
 auto shape=G::buildGuidedWindow128(cfg,*registry,*biome,1,1);if(!shape)return 1;
 int lift=0,reason=0;
 auto data=G::admitGuided128(cfg,registry,*shape,*active,1,1,lift,&reason);if(!data)return 2;
 auto field=F::FieldStore::create(cfg,registry,data->cells,active->fieldLimits());if(!field)return 3;
 auto staged=field->prepare(field->read(),1,1,{},active->owners());if(staged.error!=F::PublishError::None)return 4;
 auto root=staged.prepared.preview();
 using Image=std::vector<F::a2::Pixel>;
 using Key=F::Key;
 auto equal=[](auto a,auto b){return a.r==b.r&&a.g==b.g&&a.b==b.b&&a.a==b.a;};
 auto weight=[&](Key k,uint16_t x,uint16_t){return G::regionalFamilyWeightB(cfg,k.x,x).value_or(0);};
 const auto sample=[&](Key k,int x,int z){
   auto dx=F::split(x,128),dz=F::split(z,128);
   return root->chunks().at({k.x+dx.first,k.z+dz.first})->at(dx.second,dz.second);
 };
 auto render=[&](Key k)->std::optional<Image>{
    auto packet=F::a1::render(root,k,{{0,0},1,2},1,128*128,3);
    return packet.value?V::styledRasterV2(*packet.value,root,128*128,weight).value:std::nullopt;
 };
 std::map<Key,Image> forward;
 int seam=0,air=0,solid=0,mismatches=0;
 for(auto k:active->owners()){
   auto r=render(k);if(!r)return 5;
   forward.emplace(k,*r);
   for(int z=0;z<128;++z)for(int x=0;x<128;++x){
     const auto a=(*r)[size_t(127-z)*128+x];const auto id=sample(k,x,z);
     if((a.a==255)!=(id!=0))++mismatches;
     if(!((k.x<0?x>=124:x<4)||(k.z<0?z>=124:z<4)))continue;
     ++seam;id?++solid:++air;
     if(!id){if(!equal(a,F::a2::Pixel{0,0,0,0}))++mismatches;continue;}
     int dist=100;
     for(int dz=-6;dz<=6;++dz)for(int dx=-6;dx<=6;++dx)if(!sample(k,x+dx,z+dz))
       dist=std::min(dist,3*std::max(std::abs(dx),std::abs(dz))+std::min(std::abs(dx),std::abs(dz)));
     const auto xq=uint16_t(x*20+10),zq=uint16_t(z*20+10);
     const auto g=V::sample(k,xq,zq,cfg.seed^0x7e99d5a58125ULL);if(!g)return 6;
     auto b=V::shade(id,true,*g,std::max(0.,(double(dist)/3.-.5)*10.),!sample(k,x,z+1),!sample(k,x,z-1),weight(k,xq,zq));
     if(!equal(a,b))++mismatches;
   }
 }
 int ordered=0;const auto& keys=active->owners();
 for(auto it=keys.rbegin();it!=keys.rend();++it){auto r=render(*it);if(!r)return 7;auto& a=forward.at(*it);
   for(size_t i=0;i<a.size();++i){++ordered;if(!equal(a[i],(*r)[i]))++mismatches;}
 }
 std::cout<<"field="<<std::hex<<shape->fingerprint<<std::dec<<" seam_samples="<<seam<<" air="<<air<<" solid="<<solid<<" order_pixels="<<ordered<<" mismatches="<<mismatches<<"\n";
 return (mismatches||!solid||!air)?8:0;
}
