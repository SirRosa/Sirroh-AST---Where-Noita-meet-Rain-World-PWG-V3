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

 struct End{T::Vec2 p;int side;double top;bool stand;};
 const auto air=T::Interior::Air,solid=T::Interior::Solid;
 const auto interior=[&](double x,double z){return geometry->interior({x,z},view);};
 const auto clear=[&](T::Vec2 p){
  auto local=G::CandidateClearanceWindow::build(*geometry,{{p.x-31,p.z-87},{p.x+31,p.z+87}});
  return local&&T::sweepCapsulePath(view,body,{{p,0.}},*local).evidence.status==T::Availability::Valid;
 };
 std::vector<End> ends;
 for(const auto& edge:geometry->edges()){
  if(edge.a.z!=edge.b.z||edge.a.x<=edge.b.x)continue;
  for(int side:{-1,1}){
   const auto a=side==1?edge.a:edge.b;
   if(interior(a.x-side*5,a.z-5)!=solid||interior(a.x+side*5,a.z-5)!=air||
      interior(a.x-side*5,a.z+5)!=air||interior(a.x+side*5,a.z+5)!=air)continue;
   double span=0.;
   for(int d=5;d<=305;d+=10){
    if(interior(a.x-side*d,a.z-5)!=solid||interior(a.x-side*d,a.z+5)!=air)break;
    span=d+5.;
   }
   const bool Free=interior(a.x-side,a.z-86.)==air;
   const double inward=Free?43.768:60.732;
   const bool stop=span>=inward+30.&&clear({a.x-side*inward,a.z+86.02});
   ends.push_back({a,side,span,stop});
  }
 }
 for(const double startX:{910.,900.,890.}){
  auto source=ends.size();
  for(size_t j=0;j<ends.size();++j)if(ends[j].p.x==startX&&ends[j].side==1&&ends[j].p.z==startX*-1+340.){source=j;break;}
  if(source==ends.size())return 12;
  std::vector<bool> reached(ends.size());reached[source]=true;
  std::vector<size_t> open{source};unsigned exits=0;
  double high=ends[source].p.z;
  for(size_t i=0;i<open.size();++i){
   const auto a=ends[open[i]];
   high=std::max(high,a.p.z);
   if(a.stand){++exits;std::cout<<"G4_HELD_GRAPH_STAND from="<<startX<<" via=("<<a.p.x<<","<<a.p.z<<") top_cm="<<a.top<<"\n";}
   for(size_t j=0;j<ends.size();++j){
    if(reached[j])continue;
    const auto b=ends[j];const double dx=b.p.x-a.p.x,dz=b.p.z-a.p.z;
    bool ok=a.side==b.side&&std::abs(dx)<.01&&std::abs(dz)>=34.&&std::abs(dz)<=146.;
    if(a.side!=b.side){
     // Optimistically widen the standard center by 20 cm per axis to
     // account for unmeasured held offset variants in a later clip.
     const T::Vec2 center{a.p.x+a.side*52.32,a.p.z-77.52};
     if(a.side*(b.p.x-center.x)>-20.){
      for(int k=2;k<=15&&!ok;++k){
       const double t=double(k)/15., x=center.x+a.side*300.*t,z=center.z+300.*t-.5*980.*t*t;
       const double xerr=std::max(0.,std::abs(x-b.p.x)-20.);
       const double zerr=std::max(0.,std::abs(z-b.p.z)-50.);
       ok=std::hypot(xerr,zerr)<=50.;
      }
     }
    }
    if(ok){reached[j]=true;open.push_back(j);}
   }
  }
  std::cout<<"G4_HELD_GRAPH source_x="<<startX<<" held_anchors="<<open.size()
   <<" high_anchor_z="<<high<<" candidate_mantle_stands="<<exits
   <<" all_convex="<<ends.size()<<" scope=optimistic_vertical_back_only_no_live_act_or_drop_route\n";
 }
 return 0;
}
