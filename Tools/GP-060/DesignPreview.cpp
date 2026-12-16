#include "WorldField/Biome/G1Biome.h"
#include "WorldField/Plan/G6ImplicitCave.h"
#include <fstream>
#include <cstdlib>
#include <iostream>

namespace F=pwg::field; namespace G=pwg::gp060;
// Presentation only: render the material actually produced by the generator.
// No gameplay session, collision test, assertion suite, or acceptance claim.
int main(int argc,char** argv){
    if(argc!=3)return 1;
    const auto seed=std::strtoull(argv[1],nullptr,10);
    if(!seed)return 1;
    constexpr int side=128,left=-2,bottom=-2,columns=4,rows=3,w=columns*side,h=rows*side;
    constexpr int visibleTop=64,shown=(rows-1)*side+visibleTop;
    const F::Config cfg{601,2,0x52363047454e31ULL,seed,1,10,1,side};
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,180,90,540,0,true);
    if(!biome)return 2;
    std::vector<uint8_t> voxels(w*h),native(w*h);
    constexpr int pitch=2560/side;
    for(int x=0;x<w;++x){
        const auto cap=G::baseSurface(cfg,*biome,left+x/side,uint16_t((x%side)*pitch+pitch/2));
        if(!cap)return 3;
        const auto surface=int32_t(cap->chunkZ*2560+cap->zQ);
        const auto worldX=left*2560+x*pitch+pitch/2;
        for(int y=0;y<h;++y){
            const auto z=bottom*2560+y*pitch+pitch/2;
            native[size_t(y)*w+x]=z<=surface;
            voxels[size_t(y)*w+x]=G::erosion::solid(seed,worldX,z,surface);
        }
    }
    G::erosion::closeTrappedPores(voxels,native,w,h);
    const auto exists=[&](int x,int y){return x>=0&&x<w&&y>=0&&y<h&&voxels[y*w+x];};
    std::ofstream out(argv[2],std::ios::binary);
    out<<"P6\n"<<w<<" "<<shown<<"\n255\n";
    for(int y=shown-1;y>=0;--y)for(int x=0;x<w;++x){
        const bool rock=exists(x,y);
        const auto n=[&](int dx,int dy){return exists(x+dx,y+dy);};
        const bool rim=rock&&(!n(0,1)||!n(0,-1)||!n(1,0)||!n(-1,0));
        const int fade=22*y/shown;
        const int hand=rock?(rim?16:0):0;
        const uint8_t rgb[3]={uint8_t(rock?45+fade+hand:150+fade),
            uint8_t(rock?50+fade+hand:153+fade),uint8_t(rock?48+fade+hand:138+fade)};
        out.write(reinterpret_cast<const char*>(rgb),3);
    }
    if(!out)return 4;
    std::cout<<"Generated cross-section seed="<<seed<<" profile=128/10 width_cm=5120 height_cm=3200\n";
}
