#include "WorldField/Plan/G2Portals.h"
#include <cstdio>
#include <cstdlib>
using namespace pwg;
using namespace pwg::gp060;
static unsigned checks=0;
static void check(bool result,const char* label) {
    ++checks; if(!result) { std::fprintf(stderr,"FAIL: %s\n",label); std::exit(1); }
}
int main() {
    field::Config a{1,1,1,20261216,1,10,1,128};
    auto b=a; b.side=256; b.cellCmNumerator=5;
    const PortalConfig c{1,2,200,300,42};
    for(int64_t x=-9;x<=9;++x) for(int64_t z=-9;z<=9;++z) {
        const RegionKey first{x,z};
        const auto ours=regionPortals(a,c,first);
        check(bool(ours),"region prepared");
        for(const RegionKey n: {RegionKey{x+1,z},RegionKey{x,z+1}}) {
            const auto one=canonicalEdge(first,n),two=canonicalEdge(n,first);
            check(one&&two&&*one==*two,"edge order independent");
            const auto expected=planPortal(a,c,*one,0);
            const auto theirs=regionPortals(b,c,n);
            check(expected&&theirs,"profiles prepared");
            check(std::count(ours->begin(),ours->end(),*expected)==1&&
              std::count(theirs->begin(),theirs->end(),*expected)==1,"one identical shared portal");
            check(one->axis==0 ? expected->center.chunk.x==one->hi.x*2&&expected->center.xQ==0 :
                expected->center.chunk.z==one->hi.z*2&&expected->center.zQ==0,"canonical physical seam");
            check(expected->centerQ>expected->clearanceQ&&
                expected->centerQ+expected->clearanceQ<5120,"corner guard");
        }
    }
    check(!canonicalEdge({0,0},{1,1}),"reject diagonal");
    check(!canonicalEdge({0,0},{0,0}),"reject same region");
    check(!canonicalEdge({INT64_MIN,0},{INT64_MAX,0}),"reject wraparound");
    check(!regionPortals(a,c,{INT64_MAX,0}),"reject overflow at boundary");
    check(!regionPortals(a,{1,2,200,3000,42},{0,0}),"reject oversized clearance");
    check(!regionPortals(a,c,{INT64_MAX/2+1,0}),"reject unrepresentable physical origin");
    std::printf("GP-060 G2: %u checks PASS (canonical portal foundation; offline)\n",checks);
}
