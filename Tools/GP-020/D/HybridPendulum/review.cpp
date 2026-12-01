#include "HybridPendulum.h"
#include "AuthorityReceipt32.h"
#include "../GP020Wire/TopologyWire32.h"
#include <iostream>
using namespace d32;
int main(){
    using namespace topology;
    int n=0,fail=0;
    auto check=[&](bool ok,const char* msg){++n;if(!ok)++fail;std::cout<<(ok?"PASS ":"FAIL ")<<msg<<"\n";};
    hybrid::Descriptor d;d.epoch=9;d.first=10;d.group=10;d.generation=1;d.feature=42;d.geometryRevision=2;d.anchor={0,450};
    auto l=hybrid::describe(d);if(!l)return 2;
    Seed s;s.epoch=9;s.geometryRevision=2;s.high=14;
    s.bodies.assign(l->bodies.begin(),l->bodies.end());s.joints.assign(l->joints.begin(),l->joints.end());
    auto group=l->group;group.id=d.group;group.kind=Assembly::HybridPendulum;s.groups.push_back(group);
    check(!wire::v1Assemblies(s),"hybrid cannot be emitted by legacy v1");
    s.groups[0].kind=Assembly::NativePendulum;
    check(wire::v1Assemblies(s),"legacy group remains recognized");
    check(!valid(s),"full contact cannot masquerade as legacy");
    s.groups[0].kind=Assembly::HybridPendulum;
    // Fill exact remaining required seed metadata using existing fixture conventions.
    // Review is deliberately local-only: no fabricated transport stamp.
    World world(9,4,8*1024*1024,61);
    check(hybrid::stage(world,d,9),"full-contact staged using existing World32");
    check(world.healthy(),"existing solver healthy");
    std::cout<<"HYBRID_REVIEW_RESULT "<<n-fail<<"/"<<n<<(fail?" FAIL":" PASS")<<"\n";
    return fail?1:0;
}
