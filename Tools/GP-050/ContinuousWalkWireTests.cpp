// CP103: existing topology codec, explicit experimental V3 receipt;
// round trip actual in-progress gait, not invented source states.
#include "Physics2D/GP020Wire/TopologyWire32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3NPCompact32.h"
#include <iostream>
#include <cstdlib>
using namespace d32;
using namespace d32::topology;
namespace W=d32::wire;
using TP=pwg::j3transport::Profile;
static constexpr Key a{1,1},b{1,2};
static constexpr auto V=W::TraversalReceipt::Version3Steps;
static constexpr auto V2=W::TraversalReceipt::Version2Owners;
static void check(bool b,const char* why){if(!b){std::cerr<<"FAIL "<<why<<std::endl;std::exit(1);}}
static Seed initial(TP tp,int kind){
    Seed s{};s.epoch=1;s.frame=0;s.revision=1;s.geometryRevision=1;s.originId=1;s.ownPlayer=11;s.nativeOrigin=0;s.transportProfile=tp;
    s.bodies={{a,Shape::Capsule,{30,86},80,0,true,false,{{-480,86},{}}},
              {b,Shape::Capsule,{30,86},80,0,true,false,{{-300,86},{}}}};
    std::vector<XZ> v;
    if(kind==0)v={{600,30},{0,30},{0,0},{-600,0}};
    else if(kind==3)v={{600,0},{25,0},{25,-20},{-25,-20},{-25,0},{-600,0}};
    else v={{600,0},{5,0},{5,5},{0,5},{0,0},{-600,0}};
    for(size_t i=0;i+1<v.size();++i){
        auto x=v[i],y=v[i+1];
        s.segments.push_back({{1,i+3},x,y,true,i?v[i-1]:XZ{x.x+100,x.z},i+2<v.size()?v[i+2]:XZ{y.x-100,y.z},0});
    }
    s.high=2+s.segments.size();
    s.members={{11,1,a,0,{a,0,0,false},0},{12,1,b,0,{b,0,0,false},0}};
    check(valid(s),"initial seed");return s;
}
static void step(FrozenDomain& d,float speed){
    check(d.step(d.receipt().frame+1,{{a,speed,0,speed!=0},{b,speed,0,speed!=0}}),"two pawn tick");
}
static void run(TP tp,int kind){
    auto s=initial(tp,kind);
    ContinuousDomainState initialSteps{s.epoch,s.frame,s.geometryRevision,{{a,{}},{b,{}}}};
    auto host=FrozenDomain::fromAuthority(s,&initialSteps);check(bool(host),"host");
    for(int i=0;i<30;++i)step(*host,0);
    uint64_t cut=0;
    for(int i=0;i<400;++i){
        step(*host,120);
        const auto* side=host->experimentalStepsAt(host->receipt().frame);
        if(side&&side->plans[1].second.phase==1&&side->plans[1].second.kind==kind&&
           host->experimentalFootPlan(b)&&!host->ground(b).support.id){cut=host->receipt().frame;break;}
    }
    check(cut!=0,"actual requested active step");
    W::Packet packet{};packet.geometry.world=1;packet.geometry.fieldEpoch=1;packet.geometry.transaction=1;packet.geometry.job=1;packet.geometry.digest[0]=42;
    packet.seed=host->receipt();packet.steps=*host->experimentalStepsAt(cut);
    auto bytes=W::encode(packet,W::Profile::Legacy,tp,V);check(bool(bytes),"encode V3");
    auto legacy=packet;legacy.steps.reset();
    auto old=W::encode(legacy,W::Profile::Legacy,tp,V2);check(bool(old),"encode V2");
    size_t active=0;for(auto& x:packet.steps->plans)active+=x.second.phase!=0;
    check(bytes->size()==old->size()+2+active*W::StepStampBytes,"exact suffix budget");
    check(!W::encode(packet,W::Profile::Legacy,tp,V2),"no silent strip");
    check(!W::encode(legacy,W::Profile::Legacy,tp,V),"no implicit idle");
    check(!W::decode(*bytes,W::Profile::Legacy,tp,V2)&&!W::decode(*old,W::Profile::Legacy,tp,V),"incompatible version rejects");
    auto decoded=W::decode(*bytes,W::Profile::Legacy,tp,V);check(decoded&&decoded->steps,"decode V3");
    check(decoded->steps->plans==packet.steps->plans,"exact plan values");
    auto canonical=W::encode(*decoded,W::Profile::Legacy,tp,V);check(canonical==bytes,"canonical byte roundtrip");
    namespace J=d32::terrain::j3;
    check(J::npProtocol(W::Profile::Legacy,tp,V)==0,"V3 cannot accidentally select legacy NP");
    if(tp==TP::Scaled)check(J::npProtocol(W::Profile::Legacy,tp,V2)==J::TraversalOwnersScaledNP,"NP10 unchanged");
    // Generic packet-local compression feasibility only; this deliberately
    // does not change the production archive codec or claim its NP budget.
    const auto compressed=J::npcompact::packLocal(*bytes,W::HeaderBytes,W::profileCap(W::Profile::Legacy,tp,V));
    check(compressed&&J::npcompact::unpackLocal(*compressed,bytes->size(),W::HeaderBytes,W::profileCap(W::Profile::Legacy,tp,V))==bytes,"bounded packet-local codec roundtrip");
    W::Gate gate(W::Profile::Legacy,tp,V);
    check(gate.inspect(*bytes,legacy)==W::Admission::RequiresReseed,"gate requires reconstruction");
    auto client=FrozenDomain::fromAuthority(decoded->seed,&*decoded->steps);check(bool(client),"native validation of decoded plan");
    check(gate.commit(*bytes,legacy,W::Admission::RequiresReseed),"gate commit after reconstruction");
    check(gate.inspect(*bytes,legacy)==W::Admission::Duplicate,"exact duplicate");
    auto bad=*bytes;bad.pop_back();check(!W::decode(bad,W::Profile::Legacy,tp,V),"truncated");
    bad=*bytes;bad.push_back(0);check(!W::decode(bad,W::Profile::Legacy,tp,V),"trailing");
    auto forged=packet;forged.steps->plans[1].second.upper={1,999};
    check(!W::encode(forged,W::Profile::Legacy,tp,V),"missing key rejected");
    forged=packet;forged.steps->plans[1].second.speedLimit=10;
    check(!W::encode(forged,W::Profile::Legacy,tp,V),"excess speed rejected");
    forged=packet;forged.steps->frame++;
    check(!W::encode(forged,W::Profile::Legacy,tp,V),"scope mismatch");
    forged=packet;forged.steps->plans[1].second.upperX+=.01f;
    // Syntax may admit a bounded numeric value. Native validation must
    // reject invalid anchor geometry before installing the replacement.
    auto malformed=W::encode(forged,W::Profile::Legacy,tp,V);check(bool(malformed),"syntactic invalid-anchor candidate");
    auto malformedDecoded=W::decode(*malformed,W::Profile::Legacy,tp,V);
    check(malformedDecoded&&!FrozenDomain::fromAuthority(malformedDecoded->seed,&*malformedDecoded->steps),"native invalid anchor rejected");
    for(int i=0;i<20;++i){step(*host,120);step(*client,120);}
    float error=0;for(size_t i=0;i<host->receipt().bodies.size();++i){
        auto x=host->receipt().bodies[i].pose.p,y=client->receipt().bodies[i].pose.p;
        error=std::max(error,std::hypot(x.x-y.x,x.z-y.z));
    }
    check(error<1.f,"cold continuation");
    std::cout<<"WIRE_V3_PASS profile="<<int(tp)<<" kind="<<kind<<" cut="<<cut<<" bytes="<<bytes->size()<<" extra="<<bytes->size()-old->size()<<" coldErrorCm="<<error<<std::endl;
}
int main(){for(auto tp:{TP::Legacy,TP::Scaled})for(int kind:{0,3,4})run(tp,kind);std::cout<<"CONTINUOUS_WIRE_PASS (offline only)"<<std::endl;}
