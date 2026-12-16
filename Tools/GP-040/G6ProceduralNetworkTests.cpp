#include "WorldField/Plan/G3BoundedCandidate.h"
#include "Traversal/FieldTraversalView.h"
#include "WorldField/Plan/G6EntranceSelection.h"
#include <cstdio>
#include <set>
#include <string_view>

namespace F=pwg::field;namespace G=pwg::gp060;
namespace {
uint64_t signature(const G::RegionPlan& p){
    uint64_t out=14695981039346656037ULL;
    for(const auto& n:p.nodes){F::hashWord(out,uint64_t(n.point.x));F::hashWord(out,uint64_t(n.point.z));}
    for(const auto& r:p.routes){F::hashWord(out,r.from);F::hashWord(out,r.to);F::hashWord(out,uint64_t(r.role));}
    for(const auto& c:p.chambers){F::hashWord(out,c.horizontalQ);F::hashWord(out,c.verticalQ);}
    return out;
}
bool connected(const G::RegionPlan& p){
    if(p.nodes.empty()||p.chambers.size()<3||p.routes.empty())return false;
    std::vector<uint8_t> seen(p.nodes.size());
    std::vector<uint32_t> todo{p.chambers.front().node};seen[todo.front()]=1;
    for(size_t i=0;i<todo.size();++i)for(const auto& r:p.routes){
        if(r.from>=seen.size()||r.to>=seen.size())return false;
        if(r.from==todo[i]&&!seen[r.to]){seen[r.to]=1;todo.push_back(r.to);}
    }
    return todo.size()==p.nodes.size();
}
}
int main(int argc,char** argv){
    const bool extended=argc==2&&std::string_view(argv[1])=="--extended";
    if(argc>1&&!extended)return 17;
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    if(!registry)return 1;
    namespace T=pwg::traversal;
    std::set<uint64_t> graphs,fields;
    size_t arrivals=0,rejectedArrivals=0,common=0,corrected=0;
    std::set<size_t> roomCounts,edgeCounts;
    std::vector<uint64_t> seeds{847,252,1415,9342,11,722,3367,8030};
    uint64_t state=0x41554449543630ULL;
    for(int i=0;i<(extended?32:0);++i){
        state+=0x9e3779b97f4a7c15ULL;
        auto v=state;v^=v>>30;v*=0xbf58476d1ce4e5b9ULL;v^=v>>27;v*=0x94d049bb133111ebULL;v^=v>>31;
        seeds.push_back(1+v%2147483646ULL);
    }
    for(uint64_t seed:seeds){
        uint64_t profileSignature=0;
        for(uint16_t side:std::array<uint16_t,2>{128,256}){
            const F::Config cfg{601,2,0x52363047454e31ULL,seed,1,uint32_t(1280/side),1,side};
            const auto nominal=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,180,90,120);
            const auto start=nominal?G::baseSurface(cfg,*nominal,-1,1760):std::nullopt;
            if(!start)return 1;
            const auto offset=int16_t(20-(start->chunkZ*int64_t(G::BiomeSpanQ)+start->zQ));
            const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,180,90,120,offset);
            if(!biome)return 1;
            const auto entrance=int64_t(seed%2)-1;
            const G::RegionConfig network{{1,1,200,300,42},11,12,13,650,G::CaveSurfaceBoundary{0,entrance},true};
            const G::GeometryFixtureInput input{network,7,42,1,1,180,615,false,false};
            const auto active=F::a2::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,-1},{0,0}},512);
            if(!active)return 2;
            if(side==128){
                const T::CapsuleProfile body{1,30.,86.,0.};
                const auto pick=G::chooseGeneratedEntrance(cfg,registry,*biome,input,body,active->owners(),512);
                if(pick){
                    ++common;if(pick->variant)++corrected;
                    std::printf("arrival seed=%llu coarse=(%.2f,%.2f) fine=(%.2f,%.2f)\n",
                        (unsigned long long)seed,pick->coarse.capsuleCenter.x,pick->coarse.capsuleCenter.z,
                        pick->fine.capsuleCenter.x,pick->fine.capsuleCenter.z);
                    const auto again=G::chooseGeneratedEntrance(cfg,registry,*biome,input,body,active->owners(),512);
                    if(!again||again->variant!=pick->variant||
                        again->coarse.capsuleCenter.x!=pick->coarse.capsuleCenter.x||
                        again->fine.capsuleCenter.z!=pick->fine.capsuleCenter.z)return 22;
                    auto alt=input.regions;
                    alt.entryChoice=pick->variant;
                    const auto k=G::RegionKey{entrance,-1};
                    const auto original=G::planBiomeRegion(cfg,*biome,input.regions,k);
                    const auto revised=G::planBiomeRegion(cfg,*biome,alt,k);
                    if(!original||!revised)return 23;
                    for(size_t i=0;i<original->portals.size();++i)
                        if(original->portals[i].edge.axis==0&&original->portals[i]!=revised->portals[i])return 24;
                }
                std::printf("entrance seed=%llu variant=%d\n",(unsigned long long)seed,pick?int(pick->variant):-1);
            }
            const auto west=G::planBiomeRegion(cfg,*biome,network,{-1,-1});
            const auto east=G::planBiomeRegion(cfg,*biome,network,{0,-1});
            const auto repeat=G::planBiomeRegion(cfg,*biome,network,{0,-1});
            if(!west||!east||!repeat||!connected(*west)||!connected(*east)||signature(*east)!=signature(*repeat))return 3;
            for(const auto* sector:{&*west,&*east})for(const auto& edit:sector->volumes)
                if(edit.role!=G::VolumeRole::Clearance)return 26;
            if(west->structure!=G::RockStructure::Eroded||east->structure!=G::RockStructure::Fractured)return 14;
            const auto graph=signature(*west)^signature(*east)*0x9e3779b97f4a7c15ULL;
            if(side==128){
                profileSignature=graph;
                graphs.insert(graph);roomCounts.insert(east->chambers.size());edgeCounts.insert(west->routes.size()+east->routes.size());
            }else if(profileSignature!=graph)return 4;
            int shared=0;std::optional<G::Portal> matching;
            for(size_t i=0;i<4;++i)for(size_t j=0;j<4;++j)
                if(west->portals[i].edge==east->portals[j].edge){
                    if(west->portals[i]!=east->portals[j]||!west->portalEnabled[i]||!east->portalEnabled[j])return 5;
                    ++shared;matching=west->portals[i];
                }
            if(shared!=1||!matching)return 6;
            const auto terrain=G::prepareBoundedGeometry(cfg,registry,*biome,input,*active);
            if(!terrain){std::printf("seed=%llu side=%u rejected\n",(unsigned long long)seed,unsigned(side));return 7;}
            for(const auto* plan:{&*west,&*east})for(const auto& chamber:plan->chambers){
                const auto p=plan->nodes[chamber.node].point;
                const auto x=uint16_t(p.x*side/2560),z=uint16_t(p.z*side/2560);
                if(terrain->cells.at({plan->key.x,-1})->at(x,z)!=0)return 8;
            }
            // Flood inward from the chunk frame: no isolated islands on
            // any interior sample, without assumptions about remote edges.
            for(const auto& key:active->owners()){
                const auto& rock=*terrain->cells.at(key);
                const auto edge=size_t(side),len=edge*edge;
                std::vector<uint8_t> seen(len);
                std::vector<size_t> pending;
                const auto enqueue=[&](size_t x,size_t z){
                    const auto i=z*edge+x;
                    if(!seen[i]&&rock.at(uint16_t(x),uint16_t(z))){seen[i]=1;pending.push_back(i);}
                };
                for(size_t a=0;a<edge;++a){
                    enqueue(a,0);enqueue(a,edge-1);enqueue(0,a);enqueue(edge-1,a);
                }
                for(size_t i=0;i<pending.size();++i){
                    const auto x=pending[i]%edge,z=pending[i]/edge;
                    if(x>0)enqueue(x-1,z);if(x+1<edge)enqueue(x+1,z);
                    if(z>0)enqueue(x,z-1);if(z+1<edge)enqueue(x,z+1);
                }
                for(size_t z=0;z<edge;++z)for(size_t x=0;x<edge;++x)
                    if(rock.at(uint16_t(x),uint16_t(z))&&!seen[z*edge+x])return 19;
            }
            // The sector without the chosen entrance must have a real
            // roof, not a row of floating remnants over a shallow portal.
            const auto roofX=entrance==0?-1:0;
            for(uint16_t x=side/5;x<4*side/5;x+=2){
                const auto xq=uint16_t(x*2560/side+1280/side);
                const auto s=G::baseSurface(cfg,*biome,roofX,xq);
                if(!s)return 15;
                const auto below=s->chunkZ*2560+s->zQ-80;
                int64_t key=below/2560,cell=below%2560;
                if(cell<0){--key;cell+=2560;}
                if(terrain->cells.at({roofX,key})->at(x,uint16_t(cell*side/2560))==0){
                    std::printf("missing nominal roof: seed=%llu side=%u xq=%u\n",(unsigned long long)seed,unsigned(side),unsigned(xq));
                    return 16;
                }
            }
            const auto raw=F::FieldStore::create(cfg,registry,terrain->cells,active->fieldLimits());
            if(!raw)return 10;
            const auto prepared=raw->prepare(raw->read(),1,1,{},active->owners());
            if(prepared.error!=F::PublishError::None)return 11;
            const auto root=prepared.prepared.preview();
            const F::a1::Origin origin{{0,0},1,2};
            const T::View view{{601,1,256,2},1,1,1,true};
            std::vector<T::FieldOwnerBinding> bindings;
            for(const auto key:active->owners()){
                auto shape=root->derived(key);
                if(!shape)return 12;
                bindings.push_back({key,bindings.size()+1,shape->owner.revision,1,0});
            }
            const double seamZ=-1280.+matching->centerQ*.5;
            const auto geom=T::FieldTraversalView::build(root,view,origin,1,std::move(bindings),
                {{-160.,seamZ-120.},{160.,seamZ+120.}},
                [&](const auto& r,const auto& o,const auto& v){
                    return r==root&&o.chunk==origin.chunk&&o.revision==origin.revision&&v.receipt==view.receipt&&v.tick==view.tick?
                        T::Availability::Valid:T::Availability::Invalid;
                },[](const F::Material&){return uint64_t(0);},64,16384,1048576);
            const std::vector<T::PathPoint> lr{{{-100.,seamZ},0},{{100.,seamZ},0}};
            const std::vector<T::PathPoint> rl{{{100.,seamZ},0},{{-100.,seamZ},0}};
            const T::CapsuleProfile body{1,30.,86.,0.};
            if(!geom||T::sweepCapsulePath(view,body,lr,*geom).evidence.status!=T::Availability::Valid||
               T::sweepCapsulePath(view,body,rl,*geom).evidence.status!=T::Availability::Valid){
                std::printf("physical seam refused: seed=%llu side=%u z=%.2f\n",(unsigned long long)seed,unsigned(side),seamZ);return 13;
            }
            // Prefer the shoulder opposite the seeded entrance, then derive
            // an actual supported candidate from the field (not a guessed Z).
            const T::Vec2 near{entrance==0?-400.:400.,126.};
            const auto startCandidate=G::findStandingSpawn(view,body,*geom,near,220.);
            if(!startCandidate||std::abs(startCandidate->capsuleCenter.x-near.x)>180.){
                std::printf("spawn candidate rejected: seed=%llu side=%u\n",(unsigned long long)seed,unsigned(side));return 18;
            }
            const auto& entry=entrance==0?*east:*west;
            const auto lip=std::find_if(entry.portals.begin(),entry.portals.end(),[&](const auto& portal){
                return portal.edge.axis==1&&portal.edge.lo==entry.key&&portal.edge.hi.z==0;
            });
            if(lip==entry.portals.end())return 20;
            const T::Vec2 mouth{entry.key.x*1280.+lip->centerQ*.5,120.};
            const auto arrive=G::findDescentArrival(view,body,*geom,mouth,lip->clearanceQ*.5,80.,850.);
            if(arrive){
                ++arrivals;
                const auto p=arrive->capsuleCenter;
                if(T::sweepCapsulePath(view,body,{{{p.x,mouth.z},0},{p,0}},*geom,1,1024).evidence.status!=
                    T::Availability::Valid)return 21;
            }else ++rejectedArrivals;
            if(side==128){
                // Fingerprint occupancy rather than the metadata containing the seed.
                uint64_t material=14695981039346656037ULL;
                for(const auto& key:active->owners())for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x){
                    const bool solid=terrain->cells.at(key)->at(x,z)!=0;
                    material^=solid?1:0;material*=1099511628211ULL;
                }
                fields.insert(material);
            }
            std::printf("seed=%llu side=%u rooms=%zu+%zu routes=%zu+%zu contours=%zu\n",
               (unsigned long long)seed,unsigned(side),west->chambers.size(),east->chambers.size(),
               west->routes.size(),east->routes.size(),terrain->contourRuns);
        }
    }
    if(graphs.size()!=seeds.size()||fields.size()!=seeds.size()||roomCounts.size()<2||edgeCounts.size()<2)return 9;
    std::printf("GP-060: distinct plans=%zu distinct matter fields=%zu room counts=%zu route counts=%zu\n",
        graphs.size(),fields.size(),roomCounts.size(),edgeCounts.size());
    std::printf("Descent geometry: %zu natural supported arrivals, %zu need a valid entrance landing.\n",arrivals,rejectedArrivals);
    std::printf("Shared viable entrance: %zu/%zu seeds; %zu recovered by alternate mouths.\n",
        common,seeds.size(),corrected);
    if(!corrected)return 25;
}
