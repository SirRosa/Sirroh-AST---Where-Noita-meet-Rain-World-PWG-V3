#include "WorldField/Plan/G2RegionPlan.h"
#include <cstdio>
#include <cstdlib>

using namespace pwg;
using namespace pwg::gp060;
static unsigned checks=0;
static void check(bool result,const char* label) {
    ++checks; if(!result) { std::fprintf(stderr,"FAIL: %s\n",label); std::exit(1); }
}
static bool reaches(const RegionPlan& p,uint32_t start,uint32_t goal,bool acceptsReturn) {
    std::array<bool,64> seen{}; seen[start]=true;
    for(size_t round=0;round<p.nodes.size();++round)
        for(const auto& route:p.routes)
            if(acceptsReturn||route.role!=RouteRole::Return)
                if(seen[route.from]) seen[route.to]=true;
    return seen[goal];
}
int main() {
    field::Config a{1,1,1,1234567,1,10,1,128};
    auto b=a; b.side=256; b.cellCmNumerator=5;
    const RegionConfig c{{1,2,200,300,42},11,12,13,900};
    for(int64_t x=-6;x<=6;++x) for(int64_t z=-6;z<=6;++z) {
        const RegionKey key{x,z};
        const auto secondary=planRegion(b,c,key), main=planRegion(a,c,key);
        check(main&&secondary,"region built");
        const auto& p=*main;
        check(p.nodes.size()<=64&&p.routes.size()<=256&&p.volumes.size()<=256,"hard bounds");
        check(p.portals==secondary->portals&&p.geometryInputsHash==secondary->geometryInputsHash&&
              p.routes.size()==secondary->routes.size(),"same profile-independent inputs");
        uint32_t dropTo=0; size_t drops=0;
        for(size_t i=0;i<p.routes.size();++i) {
            const auto& r=p.routes[i]; const auto &s=secondary->routes[i];
            check(r.id==i&&r.from<p.nodes.size()&&r.to<p.nodes.size()&&r.from!=r.to,"valid stable IDs");
            check(r.from==s.from&&r.to==s.to&&r.role==s.role&&
                  r.requiredCapability==s.requiredCapability,"profile-independent directed graph");
            const auto u=p.nodes[r.from].point,v=p.nodes[r.to].point;
            check((u.x==v.x)!=(u.z==v.z),"axis-aligned route");
            if(r.role==RouteRole::Drop) {
                ++drops; dropTo=r.to;
                check(v.z<u.z&&r.requiredCapability==12,"explicit drop");
            }
        }
        check(drops==1&&reaches(p,0,dropTo,false),"drop works in one direction");
        check(!reaches(p,dropTo,0,false)&&reaches(p,dropTo,0,true),"explicit different return");
        check(p.requiredRouteIds.size()==p.routes.size(),"all test routes required");
        std::array<unsigned,3> counts{};
        for(const auto& v:p.volumes) {
            ++counts[static_cast<unsigned>(v.role)];
            check(v.min.x<v.maxExclusive.x&&v.min.z<v.maxExclusive.z&&
                  v.ownerRoute<p.routes.size(),"bounded half-open volume");
            check(v.role==VolumeRole::Clearance ? v.material==0 : v.material==42,"volume semantics");
        }
        check(counts[0]==p.routes.size()&&counts[1]==counts[0]&&counts[2]==counts[0],"every route has three masks");
    }
    check(!planRegion(a,{{1,2,200,300,42},11,12,13,100},{0,0}),"reject overlapped drop/return");
    check(!planRegion(a,{{1,2,200,300,42},11,12,13,INT32_MAX},{0,0}),"reject oversized branch");
    check(!planRegion(a,c,{INT64_MAX,0}),"reject nonrepresentable edge");
    std::printf("GP-060 RegionPlan: %u checks PASS (bounded fixture graph, two profiles; offline)\n",checks);
}
