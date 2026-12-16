#include "WorldField/Plan/G3GeometryFixture.h"
#include "WorldField/Plan/G6GuidedCave.h"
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
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,180,90,540,0,true);
    if(!registry||!biome)return 2;
    auto region=G::RegionConfig{{1,1,200,232,42},11,12,13,650,G::CaveSurfaceBoundary{0,int64_t(seed%2)-1},true};
    region.carveApproach=true;
    std::vector<uint8_t> voxels(w*h);
    bool drawn=false;
    for(uint8_t choice=0;choice<8&&!drawn;++choice){
        region.entryChoice=choice;
        const G::GeometryFixtureInput input{region,7,42,1,1,148,610,false,false};
        drawn=true;
        for(int z=0;z<rows&&drawn;++z)for(int x=0;x<columns;++x){
            const auto part=G::buildGeometryFixtureChunk(cfg,*registry,*biome,input,{left+x,bottom+z});
            if(!part){drawn=false;break;}
            for(int j=0;j<side;++j)for(int i=0;i<side;++i)
                voxels[(z*side+j)*w+x*side+i]=(*part)->at(uint16_t(i),uint16_t(j))?1:0;
        }
    }
    if(!drawn){std::cout<<"No geometric proposal for seed "<<seed<<"\n";return 3;}
    std::vector<uint8_t> native(voxels.size());
    for(int x=0;x<w;++x){
        const auto top=G::baseSurface(cfg,*biome,left+x/side,uint16_t((x%side)*20+10));
        if(!top)return 5;
        const auto ztop=top->chunkZ*2560+top->zQ;
        for(int y=0;y<h;++y)
            native[size_t(y)*w+x]=bottom*2560+y*20+10<=ztop;
    }
    G::guided::prepareGuide(voxels,native,w,h);
    const auto relieved=G::guided::relaxExistingThroats(voxels,w,h,7);
    G::guided::keepReadableEntrances(voxels,native,w,h,6);
    G::guided::prepareGuide(voxels,native,w,h);
    G::guided::contourField(voxels,native,w,h,left*2560,bottom*2560,20,seed);
    const auto shaped=G::guided::relaxExistingThroats(voxels,w,h,7);
    G::guided::keepReadableEntrances(voxels,native,w,h,6);
    std::cout<<"Neck geometry adjusted across "<<relieved+shaped<<" cells\n";
    G::guided::prepareGuide(voxels,native,w,h);
    const auto sky=G::guided::boundaryReach(voxels,w,h,false);
    const auto rock=G::guided::boundaryReach(voxels,w,h,true);
    size_t closed=0,isolated=0;
    for(size_t p=0;p<voxels.size();++p){
        if(!voxels[p]&&!sky[p])++closed;
        if(voxels[p]&&!rock[p])++isolated;
    }
    std::cout<<"Visible geometry: "<<closed<<" closed air cells, "<<isolated<<" unrooted rock cells\n";
    if(closed||isolated)return 6;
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
