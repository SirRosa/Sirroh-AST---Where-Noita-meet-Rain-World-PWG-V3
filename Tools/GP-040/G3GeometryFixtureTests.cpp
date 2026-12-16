#include "WorldField/Plan/G3GeometryFixture.h"
#include <cstdio>
#include <cstdlib>
using namespace pwg;
using namespace pwg::gp060;
static unsigned checks=0;
static void check(bool result,const char* label) {
    ++checks; if(!result) { std::fprintf(stderr,"FAIL: %s\n",label); std::exit(1); }
}
int main() {
    const auto biome=BiomeConfig::create({1,11,12,100,{7}}, {2,21,22,400,{42}}, 1,200,40,0);
    const auto registry=field::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    check(biome&&registry,"fixture inputs");
    const GeometryFixtureInput cfg{{{1,2,200,300,42},11,12,13,900},7,42,1,1};
    for(uint16_t side:std::array<uint16_t,2>{128,256}) {
        field::Config f{1,1,1,20261216,1,uint32_t(1280/side),1,side};
        for(int64_t x=-1;x<=1;++x) for(int64_t z=-3;z<=-2;++z) for(int axis:{0,1}) {
            const auto edge=canonicalEdge({x,z},{x+(axis==0),z+(axis==1)});
            const auto p=edge?planPortal(f,cfg.regions.portals,*edge,0):std::nullopt;
            check(bool(p),"subsurface portal exists");
            const auto seam=p->center.chunk;
            const field::Key prior{seam.x-(axis==0),seam.z-(axis==1)};
            const auto a=buildGeometryFixtureChunk(f,*registry,*biome,cfg,prior);
            const auto b=buildGeometryFixtureChunk(f,*registry,*biome,cfg,seam);
            check(a&&b,"chunks built in both regions");
            const auto at=uint16_t(uint32_t(axis==0?p->center.zQ:p->center.xQ)*side/2560);
            const auto before=axis==0?(*a)->at(side-1,at):(*a)->at(at,side-1);
            const auto after=axis==0?(*b)->at(0,at):(*b)->at(at,0);
            check(before==0&&after==0,"subsurface clearance crosses seam");
            const auto replay=buildGeometryFixtureChunk(f,*registry,*biome,cfg,prior);
            check(replay&&(*replay)->contentHash()==(*a)->contentHash(),"order-independent chunk");
            const auto cells=(*a)->copyCells();
            check(std::any_of(cells.begin(),cells.end(),[](auto id){return id!=0;}),
                "surrounding solid terrain remains");
        }
        auto sculpted=cfg; sculpted.diagnosticSkirtQ=240;
        const auto baseline=buildGeometryFixtureChunk(f,*registry,*biome,cfg,{0,-3});
        const auto carved=buildGeometryFixtureChunk(f,*registry,*biome,sculpted,{0,-3});
        check(baseline&&carved,"bounded sculpting");
        const auto plain=(*baseline)->copyCells(),soft=(*carved)->copyCells();
        size_t removed=0;
        for(size_t i=0;i<plain.size();++i) {
            if(plain[i]!=soft[i]) { check(plain[i]!=0&&soft[i]==0,"no existing air closed"); ++removed; }
        }
        check(removed!=0,"organic skirt changes geometry rather than a palette");
        auto rooms=cfg; rooms.chamberRadiusQ=1024;
        const auto closed=buildGeometryFixtureChunk(f,*registry,*biome,cfg,{0,-3});
        const auto vault=buildGeometryFixtureChunk(f,*registry,*biome,rooms,{0,-3});
        const auto repeat=buildGeometryFixtureChunk(f,*registry,*biome,rooms,{0,-3});
        check(closed&&vault&&repeat&&(*vault)->contentHash()==(*repeat)->contentHash(),
            "chamber deterministic");
        const auto beforeRoom=(*closed)->copyCells(),afterRoom=(*vault)->copyCells();
        size_t widened=0;
        for(size_t i=0;i<beforeRoom.size();++i) if(beforeRoom[i]!=afterRoom[i]) {
            check(beforeRoom[i]!=0&&afterRoom[i]==0,"no existing air closed by chambers"); ++widened;
        }
        check(widened>0,"asymmetric chamber widens actual geometry");
        auto bad=cfg; bad.upperSolid=65535;
        check(!buildGeometryFixtureChunk(f,*registry,*biome,bad,{0,-1}),"reject unknown material");
        check(!buildGeometryFixtureChunk(f,*registry,*biome,cfg,{INT64_MAX,-1}),"reject overflow");
    }
    std::printf("GP-060 G3: %u checks PASS (subsurface opening and order; offline)\n",checks);
}
