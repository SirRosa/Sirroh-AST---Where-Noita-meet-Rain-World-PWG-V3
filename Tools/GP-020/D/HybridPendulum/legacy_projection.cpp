// This TU deliberately compiles against untouched v1. A compile-only
// native build must not stage the experimental shared Assembly overlay.
#include "NativeCandidate/Presentation32.h"
#include <iostream>
using namespace d32;using namespace d32::topology;using namespace d32::hybrid;
int main(){
    Descriptor d;d.epoch=9;d.first=10;d.group=10;d.generation=3;d.feature=42;d.geometryRevision=2;d.anchor={0,450};
    auto legacy=d;legacy.rodContact=false;
    Seed s;s.epoch=9;s.nativeOrigin=100;s.revision=1;s.geometryRevision=2;s.originId=1;s.high=3;s.ownPlayer=1;
    auto k=[](uint64_t id){return Key{9,id};};
    s.segments={{k(1),{-5000,0},{5000,0}}};
    s.bodies={{k(2),Shape::Capsule,{30,80},80,0,true,false,{{-180,81},{},0,0}},
              {k(3),Shape::Capsule,{30,80},80,0,true,false,{{180,81},{},0,0}}};
    s.members={{1,1,k(2),0,{k(2),0,0,false},0},{2,1,k(3),0,{k(3),0,0,false},0}};
    int n=0,fail=0;auto check=[&](const char* l,bool ok){++n;fail+=!ok;std::cout<<(ok?"PASS ":"FAIL ")<<l<<"\n";};
    check("existing v1 compatible explicit noncontact fixture accepted",appendV1(s,legacy)&&valid(s));
    CommittedIdentity id{s.epoch,s.frame,s.revision,s.geometryRevision,s.originId,d.group,d.generation,d.feature,s.ownPlayer,s.nativeOrigin};
    check("legacy native kind cannot activate new presentation",!projectCommitted(d,s,id,Assembly::NativePendulum));
    check("legacy passive rig kind cannot activate new presentation",!projectCommitted(d,s,id,Assembly::PassiveRig));
    // Deliberately invalid enum ONLY in negative test; no assigned wire code.
    auto unknown=static_cast<Assembly>(255);auto bad=s;bad.groups[0].kind=unknown;
    check("unrecognized kind cannot bypass shared v1 validator",!valid(bad)&&!projectCommitted(d,bad,id,unknown));
    check("noncontact descriptor cannot activate H even with unknown kind",!projectCommitted(legacy,bad,id,unknown));
    std::cout<<"HYBRID_LEGACY_PROJECTION_RESULT "<<n-fail<<"/"<<n<<(fail?" FAIL":" PASS")<<"\n";return fail?1:0;
}
