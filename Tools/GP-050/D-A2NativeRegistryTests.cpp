#define PWG_GP050_PORTABLE_TEST 1
#include "D-A2-Generated/J3NativeRegistry32.h"
#include "Physics2D/GP020Terrain/J3DeveloperGrants32.h"
#include "WorldField/ScaledFixtureA.h"
#include <iostream>
#include <cstdlib>
namespace J=d32::terrain::j3;namespace D=J::developer;namespace F=pwg::field;namespace A=F::a2;
struct H{uint64_t id=0,serial=0;bool live=true;bool valid()const noexcept{return id&&serial&&live;}bool operator==(const H& b)const noexcept{return id==b.id&&serial==b.serial;}};
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
int main(){
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    for(uint16_t side:{uint16_t(128),uint16_t(256)}){
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=42;cfg.seed=847;
        const auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
        A::j3wire::Identity identity{cfg,reg,9,9,{{0,0},1,2},*active,true};
        auto profile=J::gp050profile::make(identity,9,2);CHECK(profile);
        D::Scope scope{D::Exact("session"),9,*profile};D::GrantRegistry<H> grants(scope,1,true);
        const D::Time now{1000,D::Clock::time_point(std::chrono::seconds(100))};
        std::string hex;for(auto b:*profile){hex+="0123456789abcdef"[b>>4];hex+="0123456789abcdef"[b&15];}
        const auto doc="{\"version\":1,\"session\":\"session\",\"domainEpoch\":\"9\",\"profile\":\""+hex+"\",\"grants\":[{\"id\":\"a\",\"subject\":\"2\",\"generation\":\"1\",\"previousPawnGeneration\":\"0\",\"expiresUtc\":\"1100\",\"kind\":\"JoinNew\",\"revoked\":false},{\"id\":\"b\",\"subject\":\"2\",\"generation\":\"2\",\"previousPawnGeneration\":\"8\",\"expiresUtc\":\"1100\",\"kind\":\"ReconnectExisting\",\"revoked\":false}]}";
        CHECK(grants.load(doc,now));J::NativePeerRegistry<H> dev(9,64,J::DeveloperNativePolicy{}),production(9,64);
        const J::VerifiedConnection<H> proof{9,{100,100},1,{100,1}};
        CHECK(!dev.reserve(proof));CHECK(production.reserve(proof));
        CHECK(!production.reserveDeveloperHost(grants,{1,1}));
        const auto host=dev.reserveDeveloperHost(grants,{1,1});CHECK(host);
        CHECK(dev.source(*host,{1,1})==J::NativeConnectionSource::DeveloperLocalHost);
        CHECK(!dev.reserveDeveloperHost(grants,{1,2}));
        CHECK(dev.attach(*host,{{1,1},{2,1},{3,1},{4,1}}));
        const auto bind=grants.bind(D::Exact("a"),{10,1},scope,{{D::DeveloperIssuer,2},D::Life::NeverAdmitted,0,true},now);
        CHECK(bind.code==D::BindCode::Fresh&&bind.ticket);
        CHECK(!production.reserveDeveloper(grants,*bind.ticket,{10,1},now));
        CHECK(!dev.reserveDeveloper(grants,*bind.ticket,{10,2},now));
        auto forged=*bind.ticket;forged.grantGeneration++;
        CHECK(!dev.reserveDeveloper(grants,forged,{10,1},now));
        const auto remote=dev.reserveDeveloper(grants,*bind.ticket,{10,1},now);CHECK(remote);
        CHECK(dev.source(*remote,{10,1})==J::NativeConnectionSource::DeveloperGrant);
        CHECK(dev.attachment(*remote,{10,1})==false);
        CHECK(!dev.reserveDeveloper(grants,*bind.ticket,{10,1},now));
        CHECK(!dev.attach(*remote,{{10,2},{11,1},{12,1},{13,1}}));
        CHECK(dev.attach(*remote,{{10,1},{11,1},{12,1},{13,1}}));
        CHECK(!dev.attach(*remote,{{10,1},{11,1},{12,1},{13,1}}));
        CHECK(grants.consume(*bind.ticket,{10,1},now));
        CHECK(!dev.reserveDeveloper(grants,*bind.ticket,{10,1},now));
        CHECK(dev.close(*remote,{10,1,false}));
        const auto again=grants.bind(D::Exact("b"),{10,2},scope,{{D::DeveloperIssuer,2},D::Life::Retired,8,true},now);
        CHECK(again.code==D::BindCode::Fresh&&again.ticket);
        const auto successor=dev.reserveDeveloper(grants,*again.ticket,{10,2},now);CHECK(successor&&successor->incarnation>remote->incarnation);
        CHECK(!dev.close(*remote,{10,1,false}));CHECK(dev.attachment(*successor,{10,2})==false);
        CHECK(grants.revoke(*bind.ticket,{10,1,false}));
        CHECK(grants.pending(*again.ticket,{10,2},now));
        CHECK(dev.close(*successor,{10,2,false}));CHECK(grants.revoke(*again.ticket,{10,2,false}));
        CHECK(!dev.reserveDeveloper(grants,*again.ticket,{10,2},now));
        std::cout<<"A2 native registry profile "<<side<<" PASS\n";
    }
    std::cout<<"A2 native registry proposal PASS "<<checks<<" checks; actual UE Login/membership NOT_RUN\n";
}
