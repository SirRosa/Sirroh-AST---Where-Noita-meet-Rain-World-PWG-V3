#include "WorldField/Visual/V1ArtGrid.h"
#include <cstdio>
#include <cstdlib>
using namespace pwg;
using namespace pwg::gp060;

static unsigned checks=0;
static void check(bool result,const char* label) {
    ++checks; if(!result) { std::fprintf(stderr,"FAIL: %s\n",label); std::exit(1); }
}
int main() {
    field::Config a{1,1,1,123,1,10,1,128},b{1,1,1,123,1,5,1,256};
    field::Key far{INT64_MIN,INT64_MAX};
    for(auto f:{a,b}) for(uint8_t q:std::array<uint8_t,2>{5,10}) {
        auto grid=artGrid(f,{3,q,uint64_t(q)});
        check(grid&&grid->pixelsPerChunk==2560/q,"physical span preserved");
        const auto factor=grid->pixelsPerChunk/f.side;
        for(uint16_t pixel=0;pixel<grid->pixelsPerChunk;++pixel) {
            auto address=sampleMaterialAddress(far,pixel,grid->pixelsPerChunk-1-pixel,*grid,f);
            check(address&&address->chunk==far,"large coordinates undisturbed");
            check(address->x==pixel/factor&&address->z==(grid->pixelsPerChunk-1-pixel)/factor,
                  "exact floor and no interpolating material ID");
        }
        check(!sampleMaterialAddress(far,grid->pixelsPerChunk,0,*grid,f),"upper edge exclusive");
        check(!sampleMaterialAddress(far,0,0,{grid->pixelsPerChunk,0},f),"malformed grid rejected");
        const auto last=sampleMaterialAddress({-1,0},grid->pixelsPerChunk-1,0,*grid,f);
        const auto first=sampleMaterialAddress({0,0},0,0,*grid,f);
        check(last&&first&&last->x==f.side-1&&first->x==0,"negative seam covers adjacent cells");
    }
    check(!artGrid(a,{2,5,10}),"version mismatches rejected");
    check(!artGrid(a,{3,3,10}),"unadmitted pitch rejected");
    check(!artGrid(a,{3,5,0}),"missing visual identity rejected");
    auto wrong=a; wrong.side=64; wrong.cellCmNumerator=20;
    check(!artGrid(wrong,{3,5,10}),"different density is not admitted silently");
    std::printf("GP-060 V1 art grid: %u checks PASS (5/2.5cm, 128/10+256/5; offline)\n",checks);
}
