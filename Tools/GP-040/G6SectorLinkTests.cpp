#include "WorldField/Plan/G6SectorLink.h"
#include "WorldField/Plan/G3BoundedCandidate.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
#include "Traversal/FieldTraversalView.h"
#include <cstdio>

int main() {
    namespace W=pwg::gp060::wide;
    for(uint64_t seed:{847ULL,251ULL,1415ULL,9341ULL})for(int64_t edge:{-9LL,-1LL,0LL,1LL,2LL,8LL}){
        const auto west=W::edgeHeight(seed,edge-1),middle=W::edgeHeight(seed,edge),east=W::edgeHeight(seed,edge+1);
        for(int32_t step:std::array<int32_t,3>{10,20,40}){
            const auto left=W::linkBand(edge-1,5120-step/2,west,middle,W::upperAscent(4400),W::contrastingSector(edge-1));
            const auto right=W::linkBand(edge,-5120+step/2,middle,east,W::upperAscent(4400),W::contrastingSector(edge));
            if(!left||!right||left->floorQ!=right->floorQ||left->ceilingQ!=right->ceilingQ)return 1;
            if(left->ceilingQ-left->floorQ<420||middle-left->ceilingQ<40)return 2;
        }
    }
    const auto left=W::linkBand(0,4400,W::edgeHeight(847,0),W::edgeHeight(847,1),W::upperAscent(4400),false);
    if(!left||left->floorQ!=W::upperAscent(4400)||W::linkBand(0,0,1200,1400,700,false))return 3;
    namespace F=pwg::field;namespace G=pwg::gp060;namespace T=pwg::traversal;
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,200,40,360,-157);
    if(!registry||!biome)return 4;
    for(uint16_t side:std::array<uint16_t,2>{128,256}){
        const F::Config cfg{601,1,W::GeneratorHash,847,1,uint32_t(1280/side),1,side};
        auto west=W::buildChunk(cfg,*registry,*biome,{1,0},1,1,7,42,96);
        auto east=W::buildChunk(cfg,*registry,*biome,{2,0},1,1,7,42,0);
        if(!west||!east)return 5;
        unsigned open=0;
        for(uint16_t z=0;z<side;++z){
            const auto a=(*west)->at(uint16_t(side-1),z)!=0,b=(*east)->at(0,z)!=0;
            if(a!=b)return 6;
            if(!a&&z*1280u/side>=390&&z*1280u/side<=600)++open;
        }
        if(open<180u/(1280/side))return 7;
    }
    const F::Config f{601,1,W::GeneratorHash,847,1,10,1,128};
    const auto active=F::a2::ActiveSet::create(f,{{-1,0},{0,0},{1,0},{2,0}},512);
    if(!active)return 8;
    const G::GeometryFixtureInput input{{{1,2,200,300,42},11,12,13,900},7,42,1,1,96,0,false,true};
    const auto terrain=G::prepareBoundedGeometry(f,registry,*biome,input,*active);
    if(!terrain)return 9;
    const auto raw=F::FieldStore::create(f,registry,terrain->cells,active->fieldLimits());
    if(!raw)return 10;
    const auto prepared=raw->prepare(raw->read(),1,1,{},active->owners());
    if(prepared.error!=F::PublishError::None)return 11;
    const auto roof=prepared.prepared.preview();
    const T::View view{{601,1,256,2},1,1,1,true};
    const F::a1::Origin origin{{0,0},1,4};
    std::vector<T::FieldOwnerBinding> bindings;
    for(const auto key:active->owners()){
        const auto shape=roof->derived(key);
        if(!shape)return 12;
        bindings.push_back({key,bindings.size()+1,shape->owner.revision,1,0});
    }
    const auto geom=T::FieldTraversalView::build(roof,view,origin,1,std::move(bindings),
        {{1810.,100.},{3460.,950.}},
        [&](const auto& r,const auto& o,const auto& v){
            return r==roof&&o.chunk==origin.chunk&&o.revision==origin.revision&&v.receipt==view.receipt&&v.tick==view.tick?
              T::Availability::Valid:T::Availability::Invalid;
        },[](const F::Material&){return uint64_t(0);},64,16384,1048576);
    if(!geom)return 13;
    std::vector<T::PathPoint> cross;
    for(int x=2200;x<=3090;x+=10){
        const int64_t k=x>=2560?1:0;
        const int32_t xQ=2*(x-int(k)*5120);
        const auto l=W::linkBand(k,xQ,W::edgeHeight(847,k),W::edgeHeight(847,k+1),
            W::upperAscent(4400),W::contrastingSector(k));
        if(!l)return 14;
        cross.push_back({{double(x),l->floorQ*.5+112.},0});
    }
    const T::CapsuleProfile body{1,30.,86.,0.};
    const auto out=T::sweepCapsulePath(view,body,cross,*geom,128,65536).evidence.status;
    std::reverse(cross.begin(),cross.end());
    const auto back=T::sweepCapsulePath(view,body,cross,*geom,128,65536).evidence.status;
    std::printf("GP-060: aperture agrees at both profiles and mixed tiers; contour=%zu; physical cross=%d reverse=%d\n",
       terrain->contourRuns,int(out),int(back));
    if(out!=T::Availability::Valid||back!=T::Availability::Valid){
        for(size_t i=1;i<cross.size();++i){
            const auto a=T::sweepCapsulePath(view,body,{cross[i-1],cross[i]},*geom,2,2048).evidence.status;
            if(a!=T::Availability::Valid)std::printf("link pinch x=%.1f to %.1f (status=%d)\n",cross[i-1].center.x,cross[i].center.x,int(a));
        }
        return 15;
    }
}
