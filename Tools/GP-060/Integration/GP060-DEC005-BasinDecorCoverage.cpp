#include "WorldField/Plan/G6TerrainSource.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
#include "WorldField/Visual/D1DecorationSupport.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "Traversal/VerticalWallProbe.h"
#include "Traversal/GroundObstacleMeasure.h"
#include <iostream>
#include <map>
#include <set>
#include <thread>

int main(){
 namespace F=pwg::field; namespace G=pwg::gp060; namespace J=pwg::j1; namespace T=pwg::traversal;
 const F::Config cfg{601,2,G::GuidedWorldHash,3367,1,10,1,128};
 const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 const auto normal=F::a2::ActiveSet::create(cfg,{{-1,0},{0,-1},{0,0}},512);
 auto b=G::prepareGuidedTerrainSource(cfg,registry,*normal,1,1,nullptr,false,true);
 if(!b||b->window.fingerprint!=0xbad74e9eb43756efULL||b->terrain.contourRuns!=2512)return 1;
 auto field=F::FieldStore::create(cfg,registry,b->terrain.cells,b->active.fieldLimits());
 if(!field)return 2;
 auto staged=field->prepare(field->read(),1,1,{},b->active.owners());
 if(staged.error!=F::PublishError::None)return 3;
 auto snapshot=staged.prepared.preview();
 if(!snapshot||snapshot->tick()!=1||snapshot->transaction()!=1)return 4;
 if(field->commit(staged.prepared,1)!=F::PublishError::None||field->read()!=snapshot)return 5;
 namespace D=F::visual::d1;
 namespace S=F::visual::showcase;
 const auto base=D::BaselineDecorations::capture(*snapshot,true);
 const auto before=base?base->project(*snapshot):std::nullopt;
 const auto oldBase=D::BaselineDecorations::capture(*snapshot);
 const auto old=oldBase?oldBase->project(*snapshot):std::nullopt;
 if(!before||before->size()<=36||!old||old->size()!=36)return 6;
 unsigned deep=0,outer=0,grass=0,root=0,stone=0,fungi=0;
 for(const auto& a:*before){
  deep+=a.z<=-675.;outer+=std::abs(a.x)>1045.;
  grass+=a.kind==S::Kind::Grass;root+=a.kind==S::Kind::Root;
  stone+=a.kind==S::Kind::Stone;fungi+=a.kind==S::Kind::Fungi;
 }
 std::cout<<"G4_D1_BASIN_COVERAGE baseline="<<old->size()<<" extended="<<before->size()
  <<" deep="<<deep<<" outer="<<outer<<" grass="<<grass<<" roots="<<root<<" stones="<<stone<<" fungi="<<fungi<<"\n";
 if(!deep||!outer||!root||!fungi)return 14;
 const F::Key removedOwner{-1,0};
 const auto chunk=snapshot->chunks().find(removedOwner);
 if(chunk==snapshot->chunks().end()||!chunk->second)return 7;
 F::Edit edit;edit.expected=chunk->second->stamp();
 std::set<std::pair<int,int>> cells;
 const F::a1::Origin origin{{0,0},1,3};
 for(int z=1;z>=0;--z)for(int x=-4;x<=4;++x){
  const auto addr=F::a2::addressFromLocalCm(cfg,origin,-95.+10*x,40.-(z+.5)*10.);
  if(!addr||addr->chunk!=removedOwner)return 8;
  const auto* mat=registry->find(chunk->second->at(addr->x,addr->z));
  if(!mat||!mat->solid||!cells.emplace(addr->x,addr->z).second)return 9;
  edit.cells.push_back({addr->x,addr->z,0});
 }
 auto next=field->prepare(snapshot,2,2,{edit});
 if(next.error!=F::PublishError::None||field->commit(next.prepared,2)!=F::PublishError::None)return 10;
 const auto result=field->read();const auto after=base->project(*result);
 if(!after||after->size()>=before->size()||D::BaselineDecorations::capture(*result))return 11;
 auto key=[](const S::Anchor& a){return std::tuple(a.kind,a.x,a.z,a.salt);};
 std::set<decltype(key(before->front()))> remain;
 for(const auto& a:*after)remain.insert(key(a));
 int grassLost=0,otherLost=0;
 for(const auto& a:*before){
  const bool cut=a.cell.chunk==removedOwner&&cells.count({a.cell.x,a.cell.z});
  const bool visible=remain.erase(key(a))!=0;
  if(visible==cut)return 12;
  if(!visible){if(a.kind==S::Kind::Grass)++grassLost;else ++otherLost;}
 }
 if(!remain.empty()||grassLost==0||otherLost!=0)return 13;
 std::cout<<"G4_D1_OVERVIEW root=bad74e9eb43756ef tx_before=1 tx_after=2 edited="<<cells.size()
   <<" before="<<before->size()<<" after="<<after->size()<<" grass_removed="<<grassLost
   <<" other_removed="<<otherLost<<" all_other_anchors_retained=1 no_reseed=1 scope=portable_field_and_native_projection_not_UE\n";
 return 0;
}
