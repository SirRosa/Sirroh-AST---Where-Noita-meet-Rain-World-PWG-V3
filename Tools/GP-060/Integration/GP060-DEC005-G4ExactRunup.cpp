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
 std::vector<T::Vec2> stand{{1076.428,-694.0066}};
 for(const auto& e:geometry->edges()){
  if(e.a.z!=e.b.z||e.a.x<=e.b.x||e.a.z< -2000||e.a.z> 240)continue;
  const auto lo=std::max(-2520.,e.b.x+1.),hi=std::min(2520.,e.a.x-1.);
  for(double x=lo;x<=hi;x+=15.){
   T::Vec2 p{x,e.a.z+86.02};
   auto field=G::CandidateClearanceWindow::build(*geometry,{{p.x-31,p.z-87},{p.x+31,p.z+87}});
   if(field&&T::sweepCapsulePath(view,body,{{p,0.}},*field).evidence.status==T::Availability::Valid)stand.push_back(p);
  }
 }
 // Grounded, exact capsule clearance sampled from the actual landed pose.
 // As in the existing G4 witness, this does not assert native run-up or jump timing.
 const auto clearance=[&](const std::vector<T::PathPoint>& path){
   auto lo=path.front().center,hi=lo; double error=0.;
   for(const auto& p:path){
     lo.x=std::min(lo.x,p.center.x);lo.z=std::min(lo.z,p.center.z);
     hi.x=std::max(hi.x,p.center.x);hi.z=std::max(hi.z,p.center.z);
     error=std::max(error,p.errorToNextCm);
   }
   const auto clipped=G::CandidateClearanceWindow::build(*geometry,
     {{lo.x-31-error,lo.z-87-error},{hi.x+31+error,hi.z+87+error}});
   return clipped&&T::sweepCapsulePath(view,body,path,*clipped).evidence.status==T::Availability::Valid;
 };
 std::vector<bool> reached(stand.size());reached[0]=true;
 std::vector<size_t> open{0};
 for(size_t i=0;i<open.size();++i){
  const auto a=stand[open[i]];
  for(size_t j=1;j<stand.size();++j){
   if(reached[j])continue;
   const auto q=stand[j];const double dx=q.x-a.x,dz=q.z-a.z;
   if(dz< -150.||std::abs(dx)>360.||dz>500.*500./(2.*981.))continue;
   const double at=std::max(a.z,q.z);
   bool hit=std::abs(dx)<=24.&&std::abs(dz)<=30.01&&clearance({{a,0},{{a.x,at},0},{{q.x,at},0},{q,0}});
   if(!hit){
    const double t=(500.+std::sqrt(500.*500.-2.*981.*dz))/981.;
    if(std::abs(dx)>300.*t)continue;
    const T::Vec2 aLift{a.x,a.z+.5},qLift{q.x,q.z+.5};
    if(!clearance({{a,0.},{aLift,0.}})||!clearance({{qLift,0.},{q,0.}}))continue;
    std::vector<T::PathPoint> arc;
    const int steps=std::max(2,int(std::ceil(t*60.)));
    const double dt=t/steps,err=981.*dt*dt/8.;
    for(int k=0;k<steps;++k){const double u=k*dt;arc.push_back({{aLift.x+dx*u/t,aLift.z+500.*u-981.*u*u/2.},err});}
    arc.push_back({qLift,0});
    hit=clearance(arc);
   }
   if(hit){reached[j]=true;open.push_back(j);}
  }
 }
 double maxReached=-1e9;
 unsigned reachedSurface=0,reachedIngress=0;
 for(size_t id:open){
  auto p=stand[id];maxReached=std::max(maxReached,p.z);
  if(p.z>=75.)++reachedSurface;
  if(std::abs(p.x+400.)<100.&&std::abs(p.z-95.993)<40.)++reachedIngress;
 }
 std::cout<<"G4_BASIN_RETURN native_landed=(1076.428,-694.0066) max_reached_z="<<maxReached<<" surface_elevation_nodes="<<reachedSurface<<" initial_surface_neighborhood="<<reachedIngress<<"\n";
 // New branch: short legal jump sweeps from the genuinely reachable
 // stands. For each arc pose, use the same local G4 ledge clearance
 // and actual row geometry/offsets measured on the accepted Free catch.
 unsigned airSamples=0,airOwnerRejected=0,airTargetFrames=0;
 std::set<std::tuple<int,int,int>> airTargets;
 const T::LedgeProfile ledge{{1,1,50,0,.99,{0,1}},body,52.32,77.52,1};
 for(size_t id=0;id<1;++id){
  const T::Vec2 from{1056.101318,-694.006592}; // exact grounded trace just before the second trial stepped off
  for(double vx:{-213.400742}){
   // Check an initial 0.5 cm vertical takeoff without applying arc error into the known floor.
   const T::Vec2 lifted{from.x,from.z+.5};
   if(!clearance({{from,0.},{lifted,0.}}))continue;
   std::vector<T::PathPoint> path{{lifted,981.*.05*.05/8.}};
   for(int i=1;i<=20;++i){
    const double t=.05*i;const T::Vec2 pose{from.x+vx*t,lifted.z+500.*t-981.*t*t/2.};
    path.push_back({pose,0.});
    if(!clearance(path))break;
    ++airSamples;
    for(int side:{-1,1}){
     auto p=ledge;p.outwardSide=side;
     const T::Vec2 hand{pose.x-70*side,pose.z+20};
     const T::FeatureCoverage box{{std::min(pose.x,hand.x)-100.,std::min(pose.z,hand.z)-100.},
        {std::max(pose.x,hand.x)+100.,std::max(pose.z,hand.z)+100.}};
     const auto local=T::BoundFieldTraversal::buildGuidedBasinLocal(view,lease,lease,1,box,materials);
     if(!local){++airOwnerRejected;continue;}
     const auto sample=local->ledges(p,hand,pose);
     if(!sample.targets.empty())++airTargetFrames;
     for(const auto& target:sample.targets){
      auto anchor=std::tuple{int(target.anchor.x),int(target.anchor.z),side};
      if(airTargets.insert(anchor).second)
       std::cout<<"G4_AIR_RETURN_CANDIDATE start=("<<from.x<<","<<from.z<<") pose=("<<pose.x<<","<<pose.z<<") hand_anchor=("
          <<target.anchor.x<<","<<target.anchor.z<<") side="<<side<<" assumed_vx="<<vx<<" elapsed="<<t<<"\n";
     }
    }
    path.back().errorToNextCm=981.*.05*.05/8.;
   }
  }
 }
 std::cout<<"G4_AIR_RETURN_COVERAGE legal_arc_samples="<<airSamples<<" owner_or_budget_reject="<<airOwnerRejected<<" target_frames="<<airTargetFrames<<" unique_targets="<<airTargets.size()<<" scope=geometry_only_not_input_or_montage\n";
 std::map<std::string,size_t> denied;
 unsigned wallCount=0, floorCount=0, reachableWallCount=0;
 for(size_t index=0;index<stand.size();++index){
  const auto center=stand[index];
  for(int side:{-1,1})for(double actualSpeed:{0.,150.,300.}){
   const auto extent=75.+225.*std::clamp(actualSpeed/375.,0.,1.);
   const auto end=center.x-side*extent;
   const T::FeatureCoverage range{{std::min(center.x,end)-105.,center.z-112.},{std::max(center.x,end)+105.,center.z+185.}};
   const auto f=T::BoundFieldTraversal::buildGuidedBasinLocal(view,lease,lease,1,range,materials);
   if(!f){++denied["owner_coverage_or_local_budget"];continue;}
   auto w=T::probeVerticalWall(*f,body,center,side,extent,1);
   if(w.status!=T::LedgeStatus::Ready||!w.wall){++denied[w.reason];continue;}
   ++wallCount;
   const T::Vec2 gs{w.facePoint.x+side*60.,w.facePoint.z},ge{gs.x,center.z-body.halfHeightCm-20.};
   if(gs.z<=ge.z){++denied["ground_interval"];continue;}
   const auto floor=T::sweepGroundSphere(*f,gs,ge,25.);
   if(floor.status!=T::Availability::Valid||!floor.hit||
      f->geometry().interior({floor.impact.x,floor.impact.z+.1},f->view())!=T::Interior::Air||
      f->geometry().interior({floor.impact.x,floor.impact.z-.1},f->view())!=T::Interior::Solid){++denied["ground_witness"];continue;}
   ++floorCount;if(reached[index])++reachableWallCount;
   std::cout<<"G4_VERTICAL_GEOMETRIC_START candidate="<<index<<" from_landed_walk_or_jump="<<reached[index]<<" stand=("<<center.x<<","<<center.z<<") side="<<side
      <<" assumed_speed="<<actualSpeed<<" wall=("<<w.facePoint.x<<","<<w.facePoint.z<<") travel_cm="<<w.travelCm
      <<" exact_floor=("<<floor.impact.x<<","<<floor.impact.z<<")\n";
  }
 }
 std::cout<<"exact_field=bad74e9eb43756ef contours=2512 standing_samples="<<stand.size()<<" wall_witnesses="<<wallCount
      <<" start_with_floor="<<floorCount<<" reachable_start_with_floor="<<reachableWallCount<<" reachable_stands="<<open.size()
      <<" scope=offline_existing_vertical_wall_policy_no_root_motion_or_runtime_claim\n";
 for(const auto& [reason,n]:denied)std::cout<<"reject_"<<reason<<"="<<n<<"\n";
 return 0;
}
