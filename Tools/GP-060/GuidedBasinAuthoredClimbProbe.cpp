#include "WorldField/Plan/G6NaturalBasinRoute.h"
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
 const F::Config cfg{601,2,G::GuidedWorldHash,1415,1,10,1,128};
 const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 const auto normal=F::a2::ActiveSet::create(cfg,{{-1,0},{0,-1},{0,0}},512);
 auto b=G::prepareGuidedTerrainSource(cfg,registry,*normal,1,1,nullptr,false,true,true);
 if(!b||b->window.fingerprint!=0x597cbd1291713b47ULL||b->terrain.contourRuns!=2399)return 1;
 auto field=F::FieldStore::create(b->config,registry,b->terrain.cells,b->active.fieldLimits());
 if(!field)return 2;
 auto staged=field->prepare(field->read(),1,1,{},b->active.owners());
 if(staged.error!=F::PublishError::None)return 3;
 auto snapshot=staged.prepared.preview();
 if(!snapshot||snapshot->tick()!=1||snapshot->transaction()!=1)return 4;
 auto owner=F::a2::J1FieldOwner::create(b->config,registry,std::move(b->terrain.cells),1,[](auto go){std::thread(std::move(go)).join();return true;},true,{},10000,b->active);
 if(!owner)return 5;
 auto begin=owner->beginInitial(1,{{0,0},1,3},F::a2::scaledfixture::FixtureLimits(b->active));
 if(begin.code!=J::Code::Pending)return 6;
 auto ready=owner->poll({601,1,1,0});
 if(ready.code!=J::Code::Ok||!ready.lease||ready.lease->totalRuns!=2399){std::cout<<"staged_owner_reject="<<int(ready.code)<<" has_lease="<<bool(ready.lease)<<" runs="<<(ready.lease?ready.lease->totalRuns:0)<<"\n";return 7;}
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
 const T::FeatureCoverage box{{-490.,-35.},{-95.,435.}};
 const auto frame=T::BoundFieldTraversal::buildGuidedBasinLocal(view,lease,lease,1,box,materials);
 if(!frame)return 11;
 const std::vector<T::PathPoint> observed{
   {{-378.976471,95.993134},0.},
   {{-376.491058,103.894821},.035},
   {{-373.996948,111.52401},.035},
   {{-371.496979,118.880699},.035},
   {{-368.99704,125.96489},.035},
   {{-366.49707,132.776566},.035},
   {{-363.997101,139.315765},.035},
   {{-361.497131,145.582443},.035},
   {{-358.997192,151.576645},.035},
   {{-356.497223,157.29834},.035},
   {{-353.997253,162.747528},.035},
   {{-351.497284,167.92421},.035},
   {{-348.997345,172.8284},.035},
   {{-346.497375,177.460098},.035},
   {{-343.997406,181.81929},.035},
   {{-341.497437,185.905975},.035},
   {{-338.997498,189.720169},.035},
   {{-336.497528,193.261856},.035},
   {{-333.997559,196.531052},.035},
   {{-331.497589,199.527756},.035},
   {{-328.99765,202.251938},0.}
 };
 const auto take=frame->exactTopSupportAt({observed.front().center.x,10.});
 auto grip=frame->exactTopSupportAt({-219.,250.});
 if(!take||!grip){std::cout<<"takeoff/hand lookup "<<bool(take)<<'/'<<bool(grip)<<'\n';return 12;}
 grip->parameter=T::ParameterOne;
 const auto gripAnchor=frame->resolve(*grip);
 if(gripAnchor.status!=T::Availability::Valid||std::abs(gripAnchor.anchor.x+220.)>.05)return 13;
 const T::Vec2 hold{-272.321960,172.147430},authoredTerminal{-272.32,172.48},foot{-173.270,326.05};
 const T::Bounds2 approachBox{{-440.,82.},{-220.,300.}},climbBox{{-310.,70.},{-120.,420.}};
 auto deps=T::graphDependencies(*frame,approachBox);
 if(!deps||!T::addFeatureDependency(*frame,*grip,*deps))return 14;
 // Reconstruct only the endpoints and action IDs that the real 0b3097e6
 // log already accepted. This fixture exercises replay/composition, not the
 // authored montage itself or a new claim of a native pass.
 const auto q=observed.back().center;
 const T::LocalDirectedRoute a{view.scope,body,lease->id,1,94,1,0,
       {T::LocalNode{T::LocalNodeKind::Air,{},0,0,q,q,*deps},
        T::LocalNode{T::LocalNodeKind::Hang,*grip,grip->parameter,grip->parameter,authoredTerminal,authoredTerminal,*deps}},
       T::LocalDropEdge{0,1,q,authoredTerminal,approachBox,*deps}};
 const auto up=T::witnessLocalUnevenClimb(*frame,body,*grip,hold,foot,climbBox,25,2,1,[]{return true;});
 if(!up){std::cout<<"climb descriptor not reconstructed\n";return 15;}
 const T::StandSample stand{*take,observed.front().center};
 if(G::BasinAuthoredClimb::join(*frame,a,*up))return 16; // air cannot invent a starting support
 auto stale=*up;stale.sequence=3;stale.predecessor=2;
 if(G::BasinAuthoredClimb::join(*frame,a,stale,stand,observed))return 17;
 auto disconnected=observed;disconnected[8].center.x+=150.;
 if(G::BasinAuthoredClimb::join(*frame,a,*up,stand,disconnected))return 18;
 auto joined=G::BasinAuthoredClimb::join(*frame,a,*up,stand,observed);
 if(!joined){std::cout<<"recorded takeoff-to-air path rejected\n";return 19;}
 if(!joined->usable(*frame,body)||std::abs(joined->to().z-326.05)>.001||
    std::abs(joined->from().x-observed.front().center.x)>.001)return 20;
 auto wrongBody=body;wrongBody.radiusCm+=.1;
 if(joined->usable(*frame,wrongBody))return 21;
 const auto buildField=[&](const auto& snap){
  std::vector<T::FieldOwnerBinding> bindings;
  for(const auto k:b->active.owners()){const auto d=snap->derived(k);if(!d)return std::shared_ptr<const T::FieldTraversalView>{};
    bindings.push_back({k,bindings.size()+1,d->owner.revision,c->id.job,UINT64_MAX});}
  return T::FieldTraversalView::build(snap,view,c->id.origin,1,std::move(bindings),{{-1279.,-2559.},{1279.,1279.}},
      [&](const auto& src,const auto& o,const auto& v){return src==snap&&o==c->id.origin&&v.receipt==view.receipt?T::Availability::Valid:T::Availability::Invalid;},
      materials,b->active.owners().size(),2559,1048576);
 };
 auto full=buildField(snapshot);
 if(!full||!full->sameImmutableField(frame->geometry()))return 23;
 G::NaturalBasinRouteStats stats;
 const T::Bounds2 area{{-480.,-34.},{-100.,430.}};
 const auto route=G::findNaturalBasinRoute(*full,view,body,stand.center,area,300.,&stats,&*frame,{*joined},full.get());
 if(stats.authoredClimbs!=1){std::cout<<"composed edge not exported, count="<<stats.authoredClimbs<<'\n';return 22;}
 auto second=field->prepare(field->read(),1,1,{},b->active.owners());
 if(second.error!=F::PublishError::None)return 24;
 auto similar=buildField(second.prepared.preview());
 if(!similar||similar->sameImmutableField(*full))return 25;
 G::NaturalBasinRouteStats rejected;
 if(G::findNaturalBasinRoute(*similar,view,body,stand.center,area,300.,&rejected,&*frame,{*joined},similar.get())||
    rejected.authoredClimbs!=0||rejected.standing!=0)return 26;
 // The actual gameplay witness landed at x=-173.270 on z=240.
 // Remove its canonical supporting cell through the existing field transaction.
 if(field->commit(staged.prepared,1)!=F::PublishError::None)return 27;
 const auto under=F::a2::addressFromLocalCm(b->config,c->id.origin,foot.x,235.);
 if(!under)return 28;
 const auto old=snapshot->chunks().find(under->chunk);
 if(old==snapshot->chunks().end()||old->second->at(under->x,under->z)!=7)return 29;
 F::Edit edit;edit.expected=old->second->stamp();edit.cells.push_back({under->x,under->z,0});
 auto cut=field->prepare(snapshot,2,2,{edit});
 if(cut.error!=F::PublishError::None||field->commit(cut.prepared,2)!=F::PublishError::None)return 30;
 const auto interrupted=field->read();
 if(interrupted->transaction()!=2||interrupted->chunks().at(under->chunk)->at(under->x,under->z)!=0)return 31;
 const auto changed=buildField(interrupted);
 if(!changed||changed->sameImmutableField(*full))return 32;
 G::NaturalBasinRouteStats afterCut;
 if(G::findNaturalBasinRoute(*changed,view,body,stand.center,area,300.,&afterCut,&*frame,{*joined},changed.get())||
    afterCut.authoredClimbs!=0||afterCut.standing!=0)return 33;
 std::cout<<"native_trace_source=0b3097e6 older_1415_only frames="<<observed.size()
  <<" verified_directed_takeoff_to_foot=1 invented_floor_rejected=1 sequence_rejected=1 trace_gap_rejected=1 profile_rejected=1"
  <<" old_climb_rejected_after_cut=1 route_graph_authored_edges="<<stats.authoredClimbs<<" full_basin_route="<<bool(route)<<'\n';
 return 0;
}
