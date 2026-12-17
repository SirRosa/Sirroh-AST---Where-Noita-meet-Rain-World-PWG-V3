#include "WorldField/Plan/G6GuidedWindow.h"
#include <iostream>

namespace G=pwg::gp060;
namespace F=pwg::field;

int main(){
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},
        {2,21,22,400,{42}},1,180,90,540,0,true);
    if(!registry||!biome)return 1;
    constexpr std::pair<uint64_t,uint64_t> expected[]{
        {3367,0xbad74e9eb43756efULL}, {11,0xc94d4bca58f84762ULL},
        {42,0x48730e9bb582045bULL}, {5150,0x14978f461010fcf9ULL}};
    for(const auto& [seed,fingerprint]:expected){
        const F::Config cfg{601,2,0x52363047454e31ULL,seed,1,10,1,128};
        const auto candidate=G::buildGuidedWindow128(cfg,*registry,*biome,1,1);
        if(!candidate||candidate->fingerprint!=fingerprint||
           candidate->voxels.size()!=size_t(G::GuidedWindow128::w)*G::GuidedWindow128::h)return 2;
        uint64_t recomputed=14695981039346656037ULL;
        for(auto voxel:candidate->voxels)recomputed=(recomputed^voxel)*1099511628211ULL;
        if(recomputed!=fingerprint)return 3;
        std::cout<<"seed="<<seed<<" unchanged_field="<<std::hex<<fingerprint<<std::dec
            <<" cells="<<candidate->voxels.size()<<'\n';
    }
}
