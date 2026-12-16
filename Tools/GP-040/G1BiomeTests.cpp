#include "WorldField/Biome/G1Biome.h"
#include <cstdio>
#include <cstdlib>

using namespace pwg;
using namespace pwg::gp060;
static unsigned checks=0;
static void check(bool result,const char* label) {
    ++checks;
    if(!result) { std::fprintf(stderr,"FAIL: %s\n",label); std::exit(1); }
}
static int64_t altitude(SurfaceAddress p) { return p.chunkZ*BiomeSpanQ+p.zQ; }

int main() {
    field::Config a{1,1,1,20261216,1,10,1,128};
    auto b=a; b.side=256; b.cellCmNumerator=5;
    const BiomeProfile A{1,11,12,100,{42,7}}, B{2,21,22,400,{42}};
    const auto flat=BiomeConfig::create(A,B,1,200,40,0);
    const auto uneven=BiomeConfig::create(A,B,1,200,40,320);
    check(bool(flat)&&bool(uneven),"configs");
    const auto shuffled=BiomeConfig::create({1,11,12,100,{7,42}},B,1,200,40,0);
    check(shuffled&&shuffled->hash()==flat->hash(),"material order normalized");
    check(flat->hash()!=uneven->hash(),"changed tuning changes config hash");
    check(!BiomeConfig::create(A,A,1,200,40,0),"duplicate family rejected");
    check(!sampleBiome(a,*flat,{0,0},2560,0),"invalid X rejected");
    check(!sampleBiome(a,*flat,{0,0},0,2560),"invalid Z rejected");
    check(!baseSurface(a,*uneven,INT64_MAX,1),"overflow rejected");
    check(!sampleBiome(a,*flat,{0,INT64_MIN},0,0),"unrepresentable depth rejected");
    for(int64_t x=-24;x<=24;++x) {
        const auto before=baseSurface(a,*uneven,x,2559), after=baseSurface(a,*uneven,x+1,0);
        check(before&&after&&std::llabs(altitude(*before)-altitude(*after))<=1,"continuous X seam");
        for(uint16_t q=0;q<2560;q+=41) {
            const auto one=sampleBiome(a,*uneven,{x,-1},q,2300);
            const auto two=sampleBiome(b,*uneven,{x,-1},q,2300);
            check(one&&two&&one->depthQ==two->depthQ&&one->weightB==two->weightB&&
                one->variantA==two->variantA&&one->variantB==two->variantB,"same address across profiles");
            check(uint32_t(one->weightA)+one->weightB==65535,"normalized weights");
        }
    }
    const auto shifted=BiomeConfig::create(A,B,1,200,40,320,-379);
    check(shifted&&shifted->hash()!=uneven->hash(),"new offset changes canonical identity");
    for(int64_t x=-12;x<=12;++x) for(uint16_t q:std::array<uint16_t,3>{0,1371,2559}) {
        const auto before=baseSurface(a,*uneven,x,q),after=baseSurface(b,*shifted,x,q);
        check(before&&after&&altitude(*after)==altitude(*before)-379,"offset preserves physical relief across profiles");
    }
    const auto above=sampleBiome(a,*flat,{0,0},0,1);
    check(above&&above->depthQ==-1,"signed above surface");
    const auto shallow=sampleBiome(a,*flat,{0,-1},0,2400);
    const auto middle=sampleBiome(a,*flat,{0,-1},0,2360);
    const auto deep=sampleBiome(a,*flat,{0,-1},0,2320);
    check(shallow&&middle&&deep,"depth transition samples");
    check(shallow->weightB==0&&middle->weightB==32767&&deep->weightB==65535,"blend endpoints");
    check(middle->familyA==1&&middle->familyB==2&&middle->variantA==12,"discrete family and variant IDs");
    std::printf("GP-060 G1: %u checks PASS (128/10 + 256/5; synthetic profiles; offline)\n",checks);
}
