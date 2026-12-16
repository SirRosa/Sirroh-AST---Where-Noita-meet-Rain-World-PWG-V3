#include "WorldField/Plan/G3BoundedCandidate.h"
#include <cstdio>
#include <set>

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
int main(){
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,180,90,120,0);
    if(!registry||!biome)return 1;
    std::set<uint64_t> graphs,fields;
    std::set<size_t> roomCounts,edgeCounts;
    for(uint64_t seed:{847ULL,251ULL,1415ULL,9341ULL,11ULL,721ULL,3367ULL,8029ULL}){
        uint64_t profileSignature=0;
        for(uint16_t side:std::array<uint16_t,2>{128,256}){
            const F::Config cfg{601,2,0x52363047454e31ULL,seed,1,uint32_t(1280/side),1,side};
            const auto entrance=int64_t(seed%2)-1;
            const G::RegionConfig network{{1,1,200,300,42},11,12,13,650,G::CaveSurfaceBoundary{0,entrance},true};
            const G::GeometryFixtureInput input{network,7,42,1,1,180,615,false,false};
            const auto active=F::a2::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,-1},{0,0}},512);
            if(!active)return 2;
            const auto west=G::planRegion(cfg,network,{-1,-1});
            const auto east=G::planRegion(cfg,network,{0,-1});
            const auto repeat=G::planRegion(cfg,network,{0,-1});
            if(!west||!east||!repeat||!connected(*west)||!connected(*east)||signature(*east)!=signature(*repeat))return 3;
            const auto graph=signature(*west)^signature(*east)*0x9e3779b97f4a7c15ULL;
            if(side==128){
                profileSignature=graph;
                graphs.insert(graph);roomCounts.insert(east->chambers.size());edgeCounts.insert(west->routes.size()+east->routes.size());
            }else if(profileSignature!=graph)return 4;
            int shared=0;
            for(size_t i=0;i<4;++i)for(size_t j=0;j<4;++j)
                if(west->portals[i].edge==east->portals[j].edge){
                    if(west->portals[i]!=east->portals[j]||!west->portalEnabled[i]||!east->portalEnabled[j])return 5;
                    ++shared;
                }
            if(shared!=1)return 6;
            const auto terrain=G::prepareBoundedGeometry(cfg,registry,*biome,input,*active);
            if(!terrain){std::printf("seed=%llu side=%u rejected\n",(unsigned long long)seed,unsigned(side));return 7;}
            for(const auto* plan:{&*west,&*east})for(const auto& chamber:plan->chambers){
                const auto p=plan->nodes[chamber.node].point;
                const auto x=uint16_t(p.x*side/2560),z=uint16_t(p.z*side/2560);
                if(terrain->cells.at({plan->key.x,-1})->at(x,z)!=0)return 8;
            }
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
    if(graphs.size()!=8||fields.size()!=8||roomCounts.size()<2||edgeCounts.size()<2)return 9;
    std::printf("GP-060: distinct plans=%zu distinct matter fields=%zu room counts=%zu route counts=%zu\n",
        graphs.size(),fields.size(),roomCounts.size(),edgeCounts.size());
}
