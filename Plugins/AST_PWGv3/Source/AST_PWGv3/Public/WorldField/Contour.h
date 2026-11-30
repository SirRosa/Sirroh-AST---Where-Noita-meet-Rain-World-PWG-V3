#pragma once
#include "Field.h"
#include <set>

namespace pwg::field {
struct Point {
    int32_t x=0,z=0;
    friend bool operator==(Point a,Point b){return a.x==b.x&&a.z==b.z;}
};
struct Edge {
    Point a;uint8_t dir=0; // E,N,W,S; solid LEFT, empty RIGHT
    friend bool operator==(Edge a,Edge b){return a.a==b.a&&a.dir==b.dir;}
    friend bool operator<(Edge a,Edge b){
        return a.a.x<b.a.x||(a.a.x==b.a.x&&(a.a.z<b.a.z||(a.a.z==b.a.z&&a.dir<b.dir)));
    }
};
inline Point step(Point p,int d){static constexpr int dx[]={1,0,-1,0},dz[]={0,1,0,-1};return {p.x+dx[d],p.z+dz[d]};}
struct Run {
    Point ghostBefore,a,b,ghostAfter;
    uint8_t direction=0;
    // Feature identity includes the FULL dependency bundle + (a,direction), not just owner revision.
};
enum class BuildError {None,Invalid,MissingHalo,AddressOverflow,EdgeBudget,Topology};
struct Contour {
    Stamp owner;
    std::array<Stamp,9> dependencies{};
    std::vector<Run> runs;
    size_t unitEdges=0;
};
struct ContourResult {BuildError error=BuildError::Invalid;std::shared_ptr<const Contour> value;};
class Halo {
    std::array<std::shared_ptr<const Chunk>,9> chunks_;
    uint16_t n_=0;const Registry& registry_;
public:
    explicit Halo(const Registry& r):registry_(r){}
    BuildError bind(const Chunks& chunks,Key center,uint16_t n){
        if(!validSide(n))return BuildError::Invalid;
        n_=n;
        for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x){
            auto key=neighbor(center,x,z);if(!key)return BuildError::AddressOverflow;
            auto i=chunks.find(*key);if(i==chunks.end())return BuildError::MissingHalo;
            if(!i->second||i->second->side()!=n||i->second->stamp().key!=*key)return BuildError::Invalid;
            chunks_[size_t((z+1)*3+x+1)]=i->second;
        }
        return BuildError::None;
    }
    const auto& chunks()const{return chunks_;}
    bool solid(int x,int z)const{
        // Boundary queries are within [-1,n] on both axes.
        int cx=x<0?-1:(x>=n_?1:0),cz=z<0?-1:(z>=n_?1:0);
        const auto id=chunks_[size_t((cz+1)*3+cx+1)]->at(uint16_t(x-cx*n_),uint16_t(z-cz*n_));
        const auto* m=registry_.find(id);return m&&m->solid;
    }
    bool boundary(Edge e)const{
        int x=e.a.x,z=e.a.z;
        switch(e.dir){
        case 0:return solid(x,z)&&!solid(x,z-1);
        case 1:return solid(x-1,z)&&!solid(x,z);
        case 2:return solid(x-1,z-1)&&!solid(x-1,z);
        default:return solid(x,z-1)&&!solid(x-1,z-1);
        }
    }
    std::optional<Edge> next(Edge e)const{
        const Point p=step(e.a,e.dir);
        // Left-most turn keeps diagonal solid cells as separate 4-connected components.
        for(int turn:{1,0,3,2}){Edge q{p,uint8_t((e.dir+turn)%4)};if(boundary(q))return q;}
        return {};
    }
    std::optional<Edge> previous(Edge e)const{
        for(int d=0;d<4;++d){
            Edge q{step(e.a,(d+2)%4),uint8_t(d)};
            if(boundary(q)){auto n=next(q);if(n&&*n==e)return q;}
        }
        return {};
    }
};
inline ContourResult contours(const Chunks& chunks,Key center,uint16_t side,
                               const Registry& registry,size_t maxUnitEdges=65536){
    Halo halo(registry);auto status=halo.bind(chunks,center,side);
    if(status!=BuildError::None)return {status,{}};
    // Validate material IDs even if the caller supplied chunks made with another registry.
    for(const auto& c:halo.chunks())for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x)
        if(!registry.find(c->at(x,z)))return {BuildError::Invalid,{}};
    auto result=std::make_shared<Contour>();result->owner=halo.chunks()[4]->stamp();
    for(size_t i=0;i<9;++i)result->dependencies[i]=halo.chunks()[i]->stamp();
    std::set<Edge> edges;
    auto put=[&](Edge e){if(halo.boundary(e))edges.insert(e);};
    for(int z=0;z<side;++z)for(int x=0;x<side;++x){
        if(!halo.solid(x,z))continue;
        // Only the owning solid cell emits an exposed edge; never duplicate a seam.
        put({{x,z},0});put({{x+1,z},1});put({{x+1,z+1},2});put({{x,z+1},3});
        if(edges.size()>maxUnitEdges)return {BuildError::EdgeBudget,{}};
    }
    result->unitEdges=edges.size();
    size_t emitted=0;
    for(const auto& e:edges){
        auto prev=halo.previous(e);if(!prev)return {BuildError::Topology,{}};
        if(prev->dir==e.dir&&edges.count(*prev))continue; // inside a maximal straight run
        Edge last=e;size_t length=1;
        auto next=halo.next(last);if(!next)return {BuildError::Topology,{}};
        while(next->dir==e.dir&&edges.count(*next)){
            last=*next;++length;next=halo.next(last);
            if(!next||length>edges.size())return {BuildError::Topology,{}};
        }
        result->runs.push_back({prev->a,e.a,step(last.a,last.dir),step(next->a,next->dir),e.dir});
        emitted+=length;
    }
    if(emitted!=edges.size())return {BuildError::Topology,{}};
    return {BuildError::None,std::move(result)};
}
} // namespace pwg::field
