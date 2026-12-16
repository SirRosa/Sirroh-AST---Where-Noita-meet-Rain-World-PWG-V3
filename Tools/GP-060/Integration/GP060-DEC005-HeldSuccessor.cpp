#include "WorldField/Plan/G6TerrainSource.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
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
 auto owner=F::a2::J1FieldOwner::create(cfg,registry,std::move(b->terrain.cells),1,[](auto go){std::thread(std::move(go)).join();return true;},true,{},10000,b->active);
 if(!owner)return 5;
 auto begin=owner->beginInitial(1,{{0,0},1,3},F::a2::scaledfixture::FixtureLimits(b->active));
 if(begin.code!=J::Code::Pending)return 6;
 auto ready=owner->poll({601,1,1,0});
 if(ready.code!=J::Code::Ok||!ready.lease||ready.lease->totalRuns!=2512)return 7;
 // Geometry-only offline view: no permit, render receipt, player, live owner or action authority.
 // The published root is reproduced from the exact cells and compared to all source contours and halo.
 for(const auto& row:ready.lease->owners){
  const auto a=ready.lease->unboundPreview->derived(row.key),d=snapshot->derived(row.key);
  if(!a||!d||a->owner!=d->owner||a->dependencies!=d->dependencies||a->runs.size()!=d->runs.size())return 8;
  for(size_t i=0;i<a->runs.size();++i)if(!T::equalRun(a->runs[i],d->runs[i]))return 9;
 }
 auto c=std::make_shared<J::ContentView>(*ready.lease);c->unboundPreview=snapshot;
 const J::BoundLease lease=std::make_shared<J::BoundView>(J::BoundView{{c->id,0,1,0},c,snapshot});
 const T::View view{{cfg.world,1,256,2},1,1,c->id.job,true};
 const T::CapsuleProfile body{1,30.,86.,.01};
 const auto materials=[](const F::Material& m){return m.solid?uint64_t(m.traversal):0;};
 std::vector<T::FieldOwnerBinding> bindings;
 for(auto k:b->active.owners()){auto d=snapshot->derived(k);if(!d)return 10;bindings.push_back({k,bindings.size()+1,d->owner.revision,c->id.job,UINT64_MAX});}
 const T::FeatureCoverage advertised{{1.,-1279.},{1279.,1279.}};
 auto geometry=T::FieldTraversalView::build(snapshot,view,c->id.origin,1,std::move(bindings),advertised,
  [&](const auto& r,const auto& o,const auto& v){return r==snapshot&&o==c->id.origin&&v.receipt==view.receipt?T::Availability::Valid:T::Availability::Invalid;},
  materials,b->active.owners().size(),2512,1048576);
 if(!geometry)return 11;

 // Raw endpoint precondition is independent of the selected authored clip.
 // Check each current feature owner; no query result can use an absent edge.
 const T::Vec2 hanging{962.771,-643.351}, held{910.,-570.};
 const auto interior=[&](double x,double z){return geometry->interior({x,z},view);};
 unsigned up=0,back=0,covered=0,unknown=0;
 for(const auto& edge:geometry->edges()){
  if(edge.a.z!=edge.b.z||edge.a.x<=edge.b.x)continue;
  for(int side:{-1,1}){
   const auto a=side==1?edge.a:edge.b;
   const bool upEnvelope=side==1&&std::abs(a.x-held.x)<.01&&a.z-held.z>=34.&&a.z-held.z<=146.;
   bool backEnvelope=false;
   if(side==-1&&a.x>hanging.x){
    for(int i=2;i<=15;++i){
     const double t=double(i)/15.;
     const double x=hanging.x+300.*t,z=hanging.z+300.*t-.5*980.*t*t;
     const double dz=std::max(0.,std::abs(a.z-z)-30.);
     if(std::hypot(a.x-x,dz)<=50.){backEnvelope=true;break;}
    }
   }
   if(!upEnvelope&&!backEnvelope)continue;
   ++covered;
   const auto air=T::Interior::Air,solid=T::Interior::Solid;
   const std::array v{interior(a.x-side*5,a.z-5),interior(a.x+side*5,a.z-5),
       interior(a.x-side*5,a.z+5),interior(a.x+side*5,a.z+5)};
   if(std::any_of(v.begin(),v.end(),[](auto w){return w==T::Interior::Unknown;})){++unknown;continue;}
   if(v[0]!=solid||v[1]!=air||v[2]!=air||v[3]!=air)continue;
   if(upEnvelope)++up;if(backEnvelope)++back;
   std::cout<<"G4_HELD_SUCCESSOR_ENDPOINT x="<<a.x<<" z="<<a.z<<" facing="<<side<<" vertical="<<upEnvelope<<" back="<<backEnvelope<<"\n";
  }
 }
 std::cout<<"G4_HELD_SUCCESSOR root=bad74e9eb43756ef anchor=(910,-570) current_capsule=(962.771,-643.351)"
      <<" tested_endpoints="<<covered<<" known="<<covered-unknown<<" unknown="<<unknown
      <<" vertical_endpoint_preconditions="<<up<<" back_endpoint_preconditions="<<back
      <<" scope=authored_geometric_preconditions_only\n";
 return unknown?12:0;
}
