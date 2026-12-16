#include "WorldField/Plan/G6TerrainSource.h"
#include "WorldField/Plan/G6UnevenFootprint.h"
#include <iostream>
#include <set>
namespace G=pwg::gp060;namespace F=pwg::field;namespace T=pwg::traversal;
int main(){
 const auto r=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 for(int seed:{3367,1415}){
  const F::Config cfg{601,2,G::GuidedWorldHash,uint64_t(seed),1,10,1,128};
  const auto a=F::a2::ActiveSet::create(cfg,{{-1,0},{0,-1},{0,0}},512);if(!a)return 1;
  auto source=G::prepareGuidedTerrainSource(cfg,r,*a,1,1,nullptr,false,true,true);
  if(!source)return 2;
  const uint64_t expected=seed==3367?0x345976f846c66809ULL:0x597cbd1291713b47ULL;
  if(source->window.fingerprint!=expected)return 3;
  const auto field=F::FieldStore::create(source->config,r,source->terrain.cells,source->active.fieldLimits());if(!field)return 4;
  const auto staged=field->prepare(field->read(),1,1,{},source->active.owners());if(staged.error!=F::PublishError::None)return 5;
  const auto snap=staged.prepared.preview();
  const T::View view{{cfg.world,1,256,2},1,1,1,true};
  const F::a1::Origin origin{{0,0},1,3};
  std::vector<T::FieldOwnerBinding> bindings;for(auto key:source->active.owners()){
   const auto d=snap->derived(key);if(!d)return 6;bindings.push_back({key,bindings.size()+1,d->owner.revision,1,0});
  }
  const auto geo=T::FieldTraversalView::build(snap,view,origin,1,std::move(bindings),{{-2559.,-2559.},{2559.,1279.}},
   [&](const auto& s,const auto& o,const auto& w){return s==snap&&o==origin&&w.receipt==view.receipt?T::Availability::Valid:T::Availability::Invalid;},
   [](const F::Material&){return uint64_t(0);},source->active.owners().size(),2559,1048576);
  if(!geo)return 7;
  const T::CapsuleProfile body{1,30.,86.,.01};
  int measured=0,accepted=0,uneven=0;bool known=false;
  std::set<std::tuple<double,double,int>> seen;
  for(const auto& wall:geo->edges()){
   if(wall.a.x!=wall.b.x||std::abs(wall.a.z-wall.b.z)<30.)continue;
   const T::Vec2 lip{wall.a.x,std::max(wall.a.z,wall.b.z)};
   if(lip.x< -2300.||lip.x>2300.||lip.z< -1600.||lip.z>300.)continue;
   const int in=wall.a.z<wall.b.z?-1:1;
   if(!seen.insert({lip.x,lip.z,in}).second)continue;
   ++measured;const auto test=G::findUnevenFootprint(view,body,*geo,lip,in,60.732,10.);
   if(!test)continue;
   ++accepted;
   if(test->relief>0.){
    ++uneven;
    if(uneven<=10)std::cout<<"lip "<<seed<<" x="<<lip.x<<" z="<<lip.z<<" in="<<in<<" depth="<<test->depth<<" delta="<<test->relief<<" stand="<<test->stand.capsuleCenter.x<<","<<test->stand.capsuleCenter.z-86.<<'\n';
   }
   if(seed==1415&&lip.x==-220.&&lip.z==250.&&in==1&&test->depth>=110.&&test->relief==30.)known=true;
  }
  if(uneven==0)return 9;
  // An authored edge can be split into several vertical contour owners.
  // Check the known real in-game lip independently of the scan heuristic.
  if(seed==1415){
   const auto pinned=G::findUnevenFootprint(view,body,*geo,{-220.,250.},1,60.732,10.);
   known=pinned&&pinned->depth>=110.&&pinned->relief==30.;
   if(!known)return 8;
  }
  std::cout<<"FINGERPRINT="<<std::hex<<expected<<std::dec<<" seed="<<seed<<" measured="<<measured<<" safe="<<accepted<<" uneven="<<uneven<<" known="<<known<<" scope=standing_geometry_only\n";
 }
}