#include "WorldField/Plan/G5RouteRepair.h"
#include <cstdio>
#include <cstdlib>
using namespace pwg::gp060;
static unsigned checks=0;
static void check(bool result,const char* label) {
    ++checks; if(!result) { std::fprintf(stderr,"FAIL: %s\n",label); std::exit(1); }
}
int main() {
    unsigned candidate=0,staged=0,dropped=0;
    const auto repair=[&](uint32_t id,uint8_t i) { check(id==7&&candidate==0,"stable route and baseline"); candidate=i+1; ++staged; return true; };
    const auto drop=[&](uint32_t id) { check(id==7&&candidate>0,"discard only staged candidate"); candidate=0; ++dropped; };
    const auto ready=repairRouteBounded(7,[](uint32_t){return RouteEvidence::Pass;},repair,drop);
    check(ready.status==RouteResolution::Accepted&&staged==0,"already good never rebuilt");
    const auto blocked=repairRouteBounded(7,[](uint32_t){return RouteEvidence::Blocked;},repair,drop);
    check(blocked.status==RouteResolution::Rejected&&staged==3&&dropped==3&&candidate==0,"three at most and fail closed");
    const auto missing=repairRouteBounded(7,[&](uint32_t){return candidate?RouteEvidence::Unavailable:RouteEvidence::Blocked;},repair,drop);
    check(missing.status==RouteResolution::Unresolved&&candidate==0&&missing.repairs==1,"unavailable is not false rejection");
    const auto repaired=repairRouteBounded(7,[&](uint32_t){return candidate==2?RouteEvidence::Pass:RouteEvidence::Blocked;},repair,drop);
    check(repaired.status==RouteResolution::Repaired&&repaired.repairs==2&&candidate==2,"publish only verified candidate");
    std::printf("GP-060 G5 policy: %u checks PASS (bounded repair and rollback; offline)\n",checks);
}
