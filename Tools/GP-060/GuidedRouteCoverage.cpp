#include "WorldField/Plan/G6GuidedWindow.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
#include "Traversal/FieldTraversalView.h"
#include <iostream>
#include <cstdlib>
#include <string_view>
namespace G=pwg::gp060; namespace F=pwg::field; namespace T=pwg::traversal;
int main(int argc,char** argv){
 if(argc<2||argc>3)return 1;
 const bool keepEast=argc==3&&std::string_view(argv[2])=="east";
 if(argc==3&&!keepEast)return 1;
 const auto seed=std::strtoull(argv[1],nullptr,10);
 if(!seed)return 1;
 F::Config cfg{601,2,0x52363047454e31ULL,seed,1,10,1,128};
 auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,180,90,540,0,true);
 auto active=F::a2::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,-1},{0,0}},512);
 auto shape=G::buildGuidedWindow128(cfg,*registry,*biome,1,1);
 if(!shape){std::cout<<"seed="<<seed<<" NO_CAVE\n";return 2;}
 int lift=0,reason=0;
 auto data=G::admitGuided128(cfg,registry,*shape,*active,1,1,lift,&reason);
 if(!data&&reason==100+int(F::PublishError::Budget)){
  auto reduced=keepEast?F::a2::ActiveSet::create(cfg,{{-1,0},{0,-1},{0,0}},512)
                       :F::a2::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,0}},512);
  if(reduced){data=G::admitGuided128(cfg,registry,*shape,*reduced,1,1,lift,&reason);if(data)active=std::move(reduced);}
 }
 if(!data){std::cout<<"seed="<<seed<<" NOT_ADMITTED "<<reason<<"\n";return 3;}
 auto field=F::FieldStore::create(cfg,registry,data->cells,active->fieldLimits());
 if(!field)return 4;
 auto staged=field->prepare(field->read(),1,1,{},active->owners());
 if(staged.error!=F::PublishError::None)return 5;
 auto root=staged.prepared.preview();
 T::View view{{cfg.world,1,256,2},1,1,1,true};
 const T::CapsuleProfile body{1,30.,86.,0.};
 F::a1::Origin origin{{0,0},1,2};
 std::vector<T::FieldOwnerBinding> bindings;
 for(auto k:active->owners()){auto c=root->derived(k);if(!c)return 6;bindings.push_back({k,bindings.size()+1,c->owner.revision,1,0});}
 // A reduced owner set omits one southern chunk. Advertise only
 // the fully owned side; each capsule sweep separately checks
 // its exact swept AABB against the retained owners and rejects holes.
 const T::FeatureCoverage advertised=active->owners().size()==4
  ?T::FeatureCoverage{{-1279.,-1279.},{1279.,1279.}}:keepEast?T::FeatureCoverage{{1.,-1279.},{1279.,1279.}}
           :T::FeatureCoverage{{-1279.,-1279.},{-1.,1279.}};
 auto geom=T::FieldTraversalView::build(root,view,origin,1,std::move(bindings),advertised,
  [&](const auto& r,const auto& o,const auto& v){return r==root&&o.chunk==origin.chunk&&o.revision==origin.revision&&v.receipt==view.receipt?T::Availability::Valid:T::Availability::Invalid;},
  [](const F::Material&){return uint64_t(0);},4,512,1048576);
 if(!geom){std::cout<<"seed="<<seed<<" FIELD_QUERY_MISSING\n";return 7;}
 auto recipe=cfg;recipe.generatorHash=0x52363047454e31ULL;
 G::RegionConfig reg{{1,1,200,232,42},11,12,13,650,G::CaveSurfaceBoundary{0,shape->entranceRegionX},true};
 reg.carveApproach=true;reg.entryChoice=shape->entryChoice;
 auto plan=G::planBiomeRegion(recipe,*biome,reg,{shape->entranceRegionX,-1});if(!plan)return 8;
 for(size_t i=0;i<plan->portals.size();++i){
  auto p=plan->portals[i];if(!plan->portalEnabled[i]||p.edge.axis!=1||p.edge.hi.z!=0)continue;
  const auto surface=G::baseSurface(recipe,*biome,shape->entranceRegionX,p.centerQ);if(!surface)return 9;
  const T::Vec2 mouth{shape->entranceRegionX*1280.+p.centerQ*.5,(surface->chunkZ*2560+surface->zQ)*.5+lift*10.+100.};
  const T::Bounds2 scan{{mouth.x-p.clearanceQ*.5,mouth.z-850.-body.halfHeightCm},
                        {mouth.x+p.clearanceQ*.5,mouth.z+body.halfHeightCm}};
  const bool covered=geom->coverage(scan,view)==T::Availability::Valid;
  auto arrival=G::findDescentArrival(view,body,*geom,mouth,p.clearanceQ*.5,80.,850.);
  std::cout<<"seed="<<seed<<" owners="<<active->owners().size()<<" field="<<std::hex<<shape->fingerprint<<std::dec<<" runs="<<data->contourRuns<<" mouth_x="<<mouth.x<<" mouth_z="<<mouth.z
    <<" clearance=geometry_only profile=AST_30_86 descent="<<(arrival?"CANDIDATE":covered?"NO_STRAIGHT_DROP":"WINDOW_NOT_FULLY_PUBLISHED")<<" return_climb=NOT_TESTED";
  // Entrance-only reachability, not an engine input or climbing trial.
  // Start on the original surface bank and take small swept steps or
  // gravity-only walk-off arcs into roofed terrain. All clearance checks
  // use the installed owners; the generated mask is only used to label
  // surface and roofed destinations, never to substitute for collision.
  struct RouteStand {T::Vec2 q;bool surface,inside;};
  std::vector<RouteStand> stands;
  using W=G::GuidedWindow128;
  const auto sweep=[&](const std::vector<T::PathPoint>& path){
      return T::sweepCapsulePath(view,body,path,*geom).evidence.status==T::Availability::Valid;
  };
  for (const auto& e:geom->edges()){
      if(e.a.z!=e.b.z||e.a.x<=e.b.x)continue;
      double lo=std::max(e.b.x+body.radiusCm,mouth.x-700.),hi=std::min(e.a.x-body.radiusCm,mouth.x+1000.);
      if(lo>hi||e.a.z<mouth.z-1200.||e.a.z>mouth.z+380.)continue;
      const int n=std::max(1,int(std::ceil((hi-lo)/10.)));
      for(int k=0;k<=n;++k){
          const T::Vec2 at{lo+(hi-lo)*k/n,e.a.z+body.halfHeightCm+.05};
          if(!sweep({{at,0.}}))continue;
          const auto wc=int64_t(std::floor(at.x/10.));
          const auto index=wc-W::left*W::side;
          if(index<0||index>=W::w)continue;
          const auto pos=F::split(wc,128);
          const auto orig=G::baseSurface(recipe,*biome,pos.first,uint16_t(pos.second*20+10));
          if(!orig)continue;
          const double nativeTop=(orig->chunkZ*2560+orig->zQ)*.5+lift*10.;
          int roof=0;
          for(int row=0;row<W::h;++row){
              const double z=(W::bottom*W::side+row+lift)*10.;
              if(z<at.z+body.halfHeightCm+12.||!shape->voxels[size_t(row)*W::w+size_t(index)])continue;
              ++roof;
          }
          stands.push_back({at,roof==0&&e.a.z>=nativeTop-40.&&std::abs(at.x-mouth.x)>=body.radiusCm,
                           roof>=4&&e.a.z<=nativeTop-180.});
      }
  }
  std::vector<int> parent(stands.size(),-2),queue;
  for(size_t k=0;k<stands.size();++k)if(stands[k].surface){parent[k]=-1;queue.push_back(int(k));}
  const size_t starts=queue.size();
  int goal=-1; size_t stepCount=0,fallCount=0;
  for(size_t k=0;k<queue.size();++k){
      const int u=queue[k];const auto a=stands[u].q;
      if(stands[u].inside){goal=u;break;}
      for(size_t j=0;j<stands.size();++j){
          if(parent[j]!=-2)continue;
          const auto b=stands[j].q;const double dx=b.x-a.x,down=a.z-b.z;
          bool clear=false;
          if(std::abs(dx)<=22.&&std::abs(down)<=30.01){
              const double height=std::max(a.z,b.z);
              clear=sweep({{a,0.},{{a.x,height},0.},{{b.x,height},0.},{b,0.}});
              stepCount+=clear;
          }
          if(!clear&&down>24.&&down<=850.){
              constexpr double g=981.,vx=300.;
              const double t=std::sqrt(2.*down/g);
              if(std::abs(dx)>vx*t)continue;
              const int n=std::max(2,int(std::ceil(t*60.)));
              const double err=g*(t/n)*(t/n)/8.;
              std::vector<T::PathPoint> path;path.reserve(size_t(n)+1);
              for(int i=0;i<n;++i){const double f=double(i)/n;path.push_back({{a.x+dx*f,a.z-down*f*f},err});}
              path.push_back({b,0.});
              clear=sweep(path);fallCount+=clear;
          }
          if(clear){parent[j]=u;queue.push_back(int(j));}
      }
  }
  std::cout<<" slope_descent="<<(goal>=0?"GEOMETRIC_CANDIDATE":!covered?"COVERAGE_INCOMPLETE":starts==0?"NO_SURFACE_START":"NO_WALK_OFF_WITNESS")
           <<" stand_samples="<<stands.size()<<" surface_starts="<<starts<<" descent_seen="<<queue.size()
           <<" step_edges="<<stepCount<<" walk_off_edges="<<fallCount
           <<" roofed_stands="<<std::count_if(stands.begin(),stands.end(),[](auto p){return p.inside;});
  if(goal>=0){
      std::vector<int> path;for(int u=goal;u>=0;u=parent[u])path.push_back(u);
      std::cout<<" witness=";
      for(auto it=path.rbegin();it!=path.rend();++it){const auto q=stands[*it].q;std::cout<<q.x<<','<<q.z<<';';}
  }

  // A second search deliberately ignores locomotion. If even the capsule
  // cannot fit through the entrance in this bounded grid, tuning the walk
  // or jump cannot turn this particular sampled passage into a witness.
  // A positive here is only connected air, not a playable route.
  if(goal<0&&covered&&starts>0){
    { const auto& probeBody=body;
      const auto probeSweep=[&](const std::vector<T::PathPoint>& path){return T::sweepCapsulePath(view,probeBody,path,*geom).evidence.status==T::Availability::Valid;};
      const auto underRoof=[&](T::Vec2 q){
          const int col=int(std::floor(q.x/10.))-W::left*W::side;
          if(col<0||col>=W::w)return false;
          const auto wc=int64_t(std::floor(q.x/10.));const auto at=F::split(wc,128);
          const auto orig=G::baseSurface(recipe,*biome,at.first,uint16_t(at.second*20+10));
          if(!orig)return false;
          const double nativeTop=(orig->chunkZ*2560+orig->zQ)*.5+lift*10.;
          if(q.z-probeBody.halfHeightCm>nativeTop-150.)return false;
          int above=0;for(int z=0;z<W::h;++z)if((W::bottom*W::side+z+lift)*10.>=q.z+probeBody.halfHeightCm+12.&&shape->voxels[size_t(z)*W::w+col])++above;
          return above>=4;
      };
      constexpr int nx=86,nz=81;constexpr double grid=20.;
      const double x0=mouth.x-700.,z0=mouth.z-1200.;
      const auto point=[&](int i){return T::Vec2{x0+(i%nx)*grid,z0+(i/nx)*grid};};
      std::vector<int8_t> states(nx*nz,0); // 0 unknown, -1 blocked, 1 open, 2 reached
      std::vector<int> air,from(nx*nz,-2);
      const auto canStandNear=[&](T::Vec2 p,int u){
          const auto q=point(u);
          return std::abs(p.x-q.x)<=grid&&std::abs(p.z-q.z)<=grid&&probeSweep({{p,0.},{q,0.}});
      };
      for(int u=0;u<nx*nz;++u){
          const auto q=point(u);
          if(q.z<mouth.z-140.||q.z>mouth.z+400.)continue;
          for(size_t j=0;j<stands.size();++j)if(stands[j].surface&&canStandNear(stands[j].q,u)){
              from[u]=-1;states[u]=2;air.push_back(u);break;
          }
      }
      const size_t airStart=air.size();int reached=-1,standWitness=-1;double lowZ=mouth.z;
      for(size_t k=0;k<air.size()&&reached<0;++k){
          const int u=air[k]; const auto p=point(u);lowZ=std::min(lowZ,p.z);
          if(underRoof(p))for(size_t m=0;m<stands.size();++m)if(stands[m].inside&&canStandNear(stands[m].q,u)){reached=u;standWitness=int(m);break;}
          if(reached>=0)break;
          for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx){
              if(!dx&&!dz)continue;
              const int x=u%nx+dx,z=u/nx+dz;
              if(x<0||x>=nx||z<0||z>=nz)continue;
              const int v=z*nx+x; if(states[v]<0||states[v]==2)continue;
              const auto q=point(v);
              if(states[v]==0)states[v]=probeSweep({{q,0.}})?1:-1;
              if(states[v]>0&&probeSweep({{p,0.},{q,0.}})){states[v]=2;from[v]=u;air.push_back(v);}
          }
      }
      std::cout<<" clearance_body="<<probeBody.radiusCm<<"/"<<probeBody.halfHeightCm<<" airborne_clearance="<<(reached>=0?"GEOMETRIC_AIR_PATH":"NO_SAMPLED_CONNECTION")
               <<" air_starts="<<airStart<<" air_reached="<<air.size()<<" air_lowest_z="<<lowZ;
      if(reached>=0){
          const auto q=point(reached);const auto landing=stands[standWitness].q;
          std::cout<<" air_target="<<q.x<<","<<q.z<<" stand_target="<<landing.x<<","<<landing.z;
          std::vector<int> proof;for(int u=reached;u>=0;u=from[u])proof.push_back(u);
          std::cout<<" air_witness_points="<<proof.size()<<" air_witness=";
          for(auto it=proof.rbegin();it!=proof.rend();++it){const auto p=point(*it);std::cout<<p.x<<","<<p.z<<";";}
      }
    }
  }
  if(arrival){
    std::cout<<" landing_x="<<arrival->capsuleCenter.x<<" landing_z="<<arrival->capsuleCenter.z;
    // Conservative geometric walk/step witness, not a Mover or climbing test.
    // 30 cm max step from the accepted AST capability capture. Sample small
    // supported positions and sweep each leg against the same material root.
    struct Point { T::Vec2 q; bool surface; };
    const auto onSurface=[&](T::Vec2 q){
      using W=G::GuidedWindow128;
      const int x=int(std::floor(q.x/10.))-W::left*W::side;
      if(x<0||x>=W::w)return false;
      for(int z=W::h-1;z>=0;--z)if(shape->voxels[size_t(z)*W::w+x]){
        const double top=(W::bottom*W::side+z+1+lift)*10.;
        const double worldCell=std::floor(q.x/10.);
        const auto at=F::split(int64_t(worldCell),128);
        const auto base=G::baseSurface(recipe,*biome,at.first,uint16_t(at.second*20+10));
        if(!base)return false;
        const double uncarved=(base->chunkZ*2560+base->zQ)*.5+lift*10.;
        // The bottom of an open shaft is visible from above, but is not
        // a return to the original surface band.
        return top>=uncarved-40.&&std::abs(q.z-body.halfHeightCm-top)<=.15;
      }
      return false;
    };
    const auto sweeps=[&](const std::vector<T::PathPoint>& path){
      return T::sweepCapsulePath(view,body,path,*geom).evidence.status==T::Availability::Valid;
    };
    std::vector<Point> nodes{{arrival->capsuleCenter,onSurface(arrival->capsuleCenter)}};
    for(const auto& edge:geom->edges()){
      if(edge.a.z!=edge.b.z||edge.a.x<=edge.b.x)continue;
      double x0=std::max(-1245.,edge.b.x+1.),x1=std::min(1245.,edge.a.x-1.);
      if(x0>x1)continue;
      const int intervals=std::max(1,int(std::ceil((x1-x0)/12.)));
      for(int i=0;i<=intervals;++i){
        T::Vec2 q{x0+(x1-x0)*i/intervals,edge.a.z+body.halfHeightCm+.05};
        if(sweeps({{q,0.}}))nodes.push_back({q,onSurface(q)});
      }
    }
    std::vector<uint8_t> seen(nodes.size());seen[0]=1;
    std::vector<size_t> open{0};
    bool returns=false;
    double highest=nodes[0].q.z;
    for(size_t k=0;k<open.size()&&!returns;++k){
      const auto a=nodes[open[k]].q;
      highest=std::max(highest,a.z);
      if(nodes[open[k]].surface){returns=true;break;}
      for(size_t j=1;j<nodes.size();++j){
        const auto b=nodes[j].q;
        if(seen[j]||std::abs(a.x-b.x)>24.||std::abs(a.z-b.z)>30.01)continue;
        const double at=std::max(a.z,b.z);
        if(sweeps({{a,0.},{{a.x,at},0.},{{b.x,at},0.},{b,0.}})){seen[j]=1;open.push_back(j);}
      }
    }
    std::cout<<" return_walk_geometry="<<(returns?"CANDIDATE":"NO_SAMPLED_STEP_ROUTE")
             <<" sampled="<<nodes.size()<<" reached="<<open.size()<<" highest_cm="<<highest;
    // Optimistic, fixed-velocity horizontal arc on static supports. The
    // PWG Box2D world is 981 cm/s^2; the accepted AST row reports 500 cm/s
    // vertical and 300 cm/s horizontal. It is an offline geometry
    // candidate check (no verification of run-up, drive or climbing).
    constexpr double gravity=981.,up=500.,horiz=300.;
    std::vector<uint8_t> jumpSeen(nodes.size());jumpSeen[0]=1;
    std::vector<size_t> jobs{0};size_t arcs=0,clear=0;bool jumpReturn=false;
    double jumpPeak=nodes[0].q.z;
    for(size_t k=0;k<jobs.size()&&!jumpReturn;++k){
      const auto a=nodes[jobs[k]].q;jumpPeak=std::max(jumpPeak,a.z);
      if(nodes[jobs[k]].surface){jumpReturn=true;break;}
      for(size_t j=1;j<nodes.size();++j){
        if(jumpSeen[j])continue;
        const auto b=nodes[j].q;const double dx=b.x-a.x,dz=b.z-a.z;
        if(std::abs(dx)<=24.&&std::abs(dz)<=30.01){
          const double at=std::max(a.z,b.z);
          if(sweeps({{a,0.},{{a.x,at},0.},{{b.x,at},0.},{b,0.}})){
            jumpSeen[j]=1;jobs.push_back(j);continue;
          }
        }
        // Keep the search close to the entrance. Much lower chambers
        // aren't a return witness and don't need to be traversed here.
        if(dz< -150.||std::abs(dx)>360.||dz>up*up/(2.*gravity))continue;
        const double t=(up+std::sqrt(up*up-2.*gravity*dz))/gravity;
        if(std::abs(dx)>horiz*t)continue;
        const int steps=std::max(2,int(std::ceil(t*60.)));
        const double dt=t/steps,err=gravity*dt*dt/8.;
        std::vector<T::PathPoint> arc;arc.reserve(size_t(steps)+1);
        for(int i=0;i<steps;++i){const double u=i*dt;arc.push_back({{a.x+dx*u/t,a.z+up*u-gravity*u*u/2.},err});}
        arc.push_back({b,0.});
        ++arcs;if(sweeps(arc)){++clear;jumpSeen[j]=1;jobs.push_back(j);}
      }
    }
    std::cout<<" return_jump_geometry="<<(jumpReturn?"CANDIDATE":"NO_SAMPLED_ARC_ROUTE")
             <<" arcs="<<arcs<<" clear_arcs="<<clear<<" reached_with_jump="<<jobs.size()<<" highest_with_jump_cm="<<jumpPeak;
  }
  std::cout<<"\n";return 0;
 }
 std::cout<<"seed="<<seed<<" NO_SURFACE_PORTAL\n";return 10;
}
