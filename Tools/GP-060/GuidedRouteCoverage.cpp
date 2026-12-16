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
