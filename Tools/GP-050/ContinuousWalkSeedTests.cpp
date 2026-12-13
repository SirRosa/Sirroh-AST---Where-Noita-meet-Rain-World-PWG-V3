// CP102: two pawns in the existing native FrozenDomain, explicit experimental
// sidecar for cold authority reconstruction. No production transport changed.
#include "Physics2D/GP020Topology/JointedSeed32.h"
#include <iostream>
#include <cstdlib>
using namespace d32;
using namespace d32::topology;
static void check(bool b,const char* why){if(!b){std::cerr<<"FAIL "<<why<<std::endl;std::exit(1);}}
static constexpr Key a{1,1},b{1,2};
static Seed initial(){
    Seed s{};s.epoch=1;s.frame=0;s.revision=1;s.geometryRevision=1;s.originId=1;s.high=5;s.ownPlayer=11;s.nativeOrigin=0;
    s.bodies={{a,Shape::Capsule,{30,86},80,0,true,false,{{-480,86},{}}},
              {b,Shape::Capsule,{30,86},80,0,true,false,{{-300,86},{}}}};
    std::vector<XZ> v{{600,30},{0,30},{0,0},{-600,0}};
    for(size_t i=0;i+1<v.size();++i){
        auto x=v[i],y=v[i+1];
        s.segments.push_back({{1,i+3},x,y,true,i?v[i-1]:XZ{x.x+100,x.z},i+2<v.size()?v[i+2]:XZ{y.x-100,y.z},0});
    }
    s.members={{11,1,a,0,{a,0,0,false},0},{12,1,b,0,{b,0,0,false},0}};
    check(valid(s),"initial seed");return s;
}
static void step(FrozenDomain& d,float speed){
    check(d.step(d.receipt().frame+1,{{a,speed,0,speed!=0},{b,speed,0,speed!=0}}),"two pawn tick");
}
int main(){
    auto s=initial();ContinuousDomainState initialSteps{s.epoch,s.frame,s.geometryRevision,{{a,{}},{b,{}}}};
    auto legacy=FrozenDomain::fromAuthority(s);check(legacy&&!legacy->experimentalStepsAt(0),"legacy unchanged");
    auto host=FrozenDomain::fromAuthority(s,&initialSteps);check(bool(host),"experimental authority");
    for(int i=0;i<30;++i)step(*host,0);
    uint64_t cut=0;
    for(int i=0;i<300;++i){
        step(*host,120);
        const auto* side=host->experimentalStepsAt(host->receipt().frame);check(side&&side->plans.size()==2,"sidecar roster");
        if(side->plans[1].second.phase==1&&host->experimentalFootPlan(b)&&!host->ground(b).support.id){cut=host->receipt().frame;break;}
    }
    check(cut!=0,"active virtual stance on real native air");
    const auto base=host->receipt();const auto saved=*host->experimentalStepsAt(cut);
    auto bad=saved;bad.frame++;check(!FrozenDomain::fromAuthority(base,&bad),"wrong frame rejected");
    bad=saved;bad.geometryRevision++;check(!FrozenDomain::fromAuthority(base,&bad),"wrong geometry rejected");
    bad=saved;bad.plans[1].first=a;check(!FrozenDomain::fromAuthority(base,&bad),"duplicate pawn rejected");
    bad=saved;bad.plans[1].second.upper={1,999};check(!FrozenDomain::fromAuthority(base,&bad),"missing target rejected");
    bad=saved;bad.plans[1].second.speedLimit=10.f;check(!FrozenDomain::fromAuthority(base,&bad),"speed bound rejected");
    auto client=FrozenDomain::fromAuthority(base,&saved);check(bool(client),"cold active plan reconstruction");
    for(int i=0;i<20;++i){step(*host,120);step(*client,120);}
    auto final=host->receipt();auto plan=host->stepPlanHash();auto native=host->hash();
    float error=0;
    for(size_t i=0;i<final.bodies.size();++i){
        auto x=final.bodies[i].pose.p,y=client->receipt().bodies[i].pose.p;
        error=std::max(error,std::hypot(x.x-y.x,x.z-y.z));
    }
    check(error<1.f,"cold two pawn position agreement");
    check(host->restore(cut),"authority rollback");
    for(int i=0;i<20;++i)step(*host,120);
    check(host->hash()==native&&host->stepPlanHash()==plan,"native and plan replay hash");
    std::cout<<"CONTINUOUS_FROZEN_DOMAIN_PASS cut="<<cut<<" coldErrorCm="<<error<<" nativeHash="<<native<<" planHash="<<plan<<std::endl;
}
