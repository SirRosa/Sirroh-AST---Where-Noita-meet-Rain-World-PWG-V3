#include "WorldField/Plan/G3GeometryFixture.h"
#include <fstream>
#include <cstdio>

namespace F=pwg::field;
namespace G=pwg::gp060;
int main(int argc,char** argv) {
    if(argc!=3) return 2;
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}}, {2,21,22,400,{42}}, 1,200,40,0);
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    if(!biome||!registry) return 3;
    const G::GeometryFixtureInput cfg{{{1,2,200,300,42},11,12,13,900},7,42,1,1};
    for(size_t variant=0;variant<2;++variant) {
        const uint16_t side=variant?256:128;
        const F::Config f{1,1,1,20261216,1,uint32_t(1280/side),1,side};
        F::Chunks data;
        for(int z=-4;z<0;++z) for(int x=-2;x<2;++x) {
            const F::Key key{x,z};
            const auto part=G::buildGeometryFixtureChunk(f,*registry,*biome,cfg,key);
            if(!part) return 4;
            data.emplace(key,*part);
        }
        std::ofstream out(argv[1+variant],std::ios::binary);
        if(!out) return 5;
        out<<"P6\n"<<4*side<<" "<<4*side<<"\n255\n";
        // Debug occupancy only: light=air, two neutral values=material IDs.
        for(int py=4*side-1;py>=0;--py) for(int px=0;px<4*side;++px) {
            const auto id=data.at({px/side-2,py/side-4})->at(uint16_t(px%side),uint16_t(py%side));
            const uint8_t shade=id==0?238:id==7?71:40;
            for(int rgb=0;rgb<3;++rgb) out.put(char(shade));
        }
        if(!out) return 6;
        std::printf("GP-060 diagnostic occupancy %d x %d, seed 20261216, %u/%.0f\n",
            4*side,4*side,unsigned(side),double(f.cellCmNumerator));
    }
}
