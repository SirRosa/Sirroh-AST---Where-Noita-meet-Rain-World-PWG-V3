#include "WorldField/Plan/G3BoundedCandidate.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include <cstdio>
namespace W=pwg::gp060::wide;
int main(){
    for(uint64_t seed:{847ULL,251ULL,9341ULL})for(int64_t k:{-129LL,-5LL,-1LL,0LL,1LL,34LL,93LL}){
        const auto l=W::sectorAddress(4*k-3,2559),r=W::sectorAddress(4*k-2,0);
        if(!l||!r||l->sector!=k-1||r->sector!=k||l->xQ!=5119||r->xQ!=-5120)return 1;
        if(W::joinedSkyline(seed,*l)!=W::edgeHeight(seed,k)||
           W::joinedSkyline(seed,*r)!=W::edgeHeight(seed,k))return 2;
        for(uint16_t step:std::array<uint16_t,2>{10,20}){
            const auto a=W::sectorAddress(4*k-3,uint16_t(2560-step/2));
            const auto b=W::sectorAddress(4*k-2,uint16_t(step/2));
            const auto ae=W::sectorAddress(4*k-3,uint16_t(2560-3*step/2));
            const auto be=W::sectorAddress(4*k-2,uint16_t(3*step/2));
            if(!a||!b||!ae||!be||W::joinedSkyline(seed,*a)!=W::joinedSkyline(seed,*b)||
               W::joinedSkyline(seed,*ae)!=W::joinedSkyline(seed,*be))return 3;
        }
    }
    const auto a=W::sectorAddress(INT64_MIN,0),b=W::sectorAddress(INT64_MAX,2559);
    if(!a||!b||W::sectorAddress(0,2560))return 4;
    if(W::joinedSkyline(847,{0,-800})!=W::skyline(-800))return 5;
    namespace F=pwg::field;namespace G=pwg::gp060;
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,200,40,360,-157);
    if(!registry||!biome)return 6;
    for(const uint16_t side:std::array<uint16_t,2>{128,256})for(int64_t edge:{-1LL,0LL,1LL,7LL}){
        const F::Config f{601,1,W::GeneratorHash,847,1,uint32_t(1280/side),1,side};
        const int64_t k=4*edge-2;
        for(uint16_t detail:std::array<uint16_t,2>{0,96}){
            const auto left=W::buildChunk(f,*registry,*biome,{k-1,0},1,1,7,42,detail);
            const auto right=W::buildChunk(f,*registry,*biome,{k,0},1,1,7,42,detail);
            if(!left||!right)return 7;
            unsigned matches=0;
            for(uint16_t z=0;z<side;++z){
                const bool westSolid=(*left)->at(uint16_t(side-1),z)!=0,eastSolid=(*right)->at(0,z)!=0;
                if(westSolid!=eastSolid)return 8;
                if(westSolid)++matches;
            }
            if(!matches||matches==side)return 9;
        }
    }
    const F::Config renderField{601,1,W::GeneratorHash,847,1,10,1,128};
    const auto active=F::a2::ActiveSet::create(renderField,{{-1,0},{0,0},{1,0},{2,0}},512);
    if(!active)return 10;
    const G::GeometryFixtureInput input{{{1,2,200,300,42},11,12,13,900},7,42,1,1,96,0,false,true};
    const auto terrain=G::prepareBoundedGeometry(renderField,registry,*biome,input,*active);
    if(!terrain)return 11;
    const auto store=F::FieldStore::create(renderField,registry,terrain->cells,active->fieldLimits());
    if(!store)return 12;
    const auto prepared=store->prepare(store->read(),1,1,{},active->owners());
    if(prepared.error!=F::PublishError::None||!G::freshFixtureAnchors(prepared.prepared.preview()))return 13;
    std::printf("GP-060: joined gameplay view has %zu/%zu contour runs, owners=%zu.\n",
       terrain->contourRuns,active->maxRuns(),active->owners().size());
    std::puts("GP-060: 21 canonical borders + exact occupied-cell agreement on generated edge columns in both profiles and detail tiers.");
}
