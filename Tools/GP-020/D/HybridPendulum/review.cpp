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
    auto k=[](uint64_t id){return Key{9,id};};
    Seed s;s.epoch=9;s.nativeOrigin=100;s.revision=1;s.geometryRevision=2;s.originId=1;s.high=14;s.ownPlayer=1;
    s.segments={{k(1),{-5000,0},{5000,0}}};
    s.bodies={{k(2),Shape::Capsule,{30,80},80,0,true,false,{{-180,81},{},0,0}},
              {k(3),Shape::Capsule,{30,80},80,0,true,false,{{180,81},{},0,0}}};
    s.members={{1,1,k(2),0,{k(2),0,0,false},0},{2,1,k(3),0,{k(3),0,0,false},0}};
    s.bodies.insert(s.bodies.end(),l->bodies.begin(),l->bodies.end());s.joints.assign(l->joints.begin(),l->joints.end());
    auto group=l->group;group.id=d.group;group.kind=Assembly::HybridPendulum;s.groups.push_back(group);
    check(valid(s),"complete full-contact local seed is valid");
    check(!wire::v1Assemblies(s),"hybrid cannot be emitted by legacy v1");
    s.groups[0].kind=Assembly::NativePendulum;
    check(wire::v1Assemblies(s),"legacy group remains recognized");
    check(!valid(s),"full contact cannot masquerade as legacy");
    s.groups[0].kind=Assembly::HybridPendulum;
    auto bad=s;bad.bodies[3].noContacts=true;check(!valid(bad),"hybrid rejects hidden rod");
    bad=s;bad.bodies[4].noContacts=true;check(!valid(bad),"hybrid rejects hidden payload");
    bad=s;bad.joints.pop_back();check(!valid(bad),"hybrid rejects missing joint");
    bad=s;bad.groups.clear();check(!valid(bad),"hybrid rejects orphan joints");
    auto frozen=FrozenDomain::fromAuthority(s);
    check(bool(frozen),"existing FrozenDomain accepts complete hybrid closure");
    bool stepped=bool(frozen);
    for(int frame=1;stepped&&frame<=90;++frame)
        stepped=frozen->step(frame,{{k(2),350,0,false},{k(3),-350,0,false}});
    check(stepped,"existing FrozenDomain two-pawn replay advances 90 frames");
    // Review is local-only: no fabricated transport stamp.
    World world(9,4,8*1024*1024,61);
    check(hybrid::stage(world,d,9),"full-contact staged using existing World32");
    check(world.healthy(),"existing solver healthy");
    std::cout<<"HYBRID_REVIEW_RESULT "<<n-fail<<"/"<<n<<(fail?" FAIL":" PASS")<<"\n";
    return fail?1:0;
}
