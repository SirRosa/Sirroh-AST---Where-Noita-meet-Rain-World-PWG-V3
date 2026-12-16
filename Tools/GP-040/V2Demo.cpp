#include "WorldField/Visual/V2Surface.h"
#include "WorldField/Visual/ShowcaseField.h"
#include <fstream>
#include <string>
#include <iostream>
using namespace pwg::field;
using namespace pwg::field::visual;
int main(){
 for(int cm:{10,5}){
  int n=2560/cm;std::ofstream f("V2_PROPOSAL_"+std::to_string(cm)+".ppm",std::ios::binary);
  f<<"P6\n"<<n<<" "<<n<<"\n255\n";
  auto material=[&](int x,int z){return showcase::authored(int(std::floor(double(x)/10))*10+5,int(std::floor(double(z)/10))*10+5);};
  for(int z=n-1;z>=0;--z)for(int x=0;x<n;++x){
   int xx=-1280+x*cm+cm/2,zz=-1280+z*cm+cm/2;
   auto id=material(xx,zz);auto a=address(x-n/2,z-n/2,uint16_t(1280/cm));
   if(!a)return 1;
   auto g=v2::sample(a->chunk,uint16_t(a->x*cm*2+cm),uint16_t(a->z*cm*2+cm),42);
   if(!g)return 2;
   double dist=40;for(int dz=-40;dz<=40;dz+=cm)for(int dx=-40;dx<=40;dx+=cm)if(!material(xx+dx,zz+dz))dist=std::min(dist,std::hypot(double(dx),double(dz)));
   auto p=v2::shade(id,id!=0,*g,dist,!material(xx,zz+cm),!material(xx,zz-cm),uint16_t(std::clamp((xx+320)/640.,0.,1.)*65535));
   char rgb[3]={char(p.a?p.r:20),char(p.a?p.g:24),char(p.a?p.b:30)};f.write(rgb,3);
  }
  if(!f)return 3;
  std::cout<<"PROPOSAL "<<cm<<"cm "<<n<<"x"<<n<<"\n";
 }
}