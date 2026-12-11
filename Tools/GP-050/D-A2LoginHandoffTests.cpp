#define PWG_GP050_PORTABLE_TEST 1
#include "D-A2-Generated/J3DeveloperLoginHandoff32.h"
#include "WorldField/ScaledFixtureA.h"
#include <iostream>
#include <cstdlib>
namespace J=d32::terrain::j3;namespace D=J::developer;namespace F=pwg::field;namespace A=F::a2;
struct H{uint64_t id=0,serial=0;bool live=true;bool valid()const noexcept{return id&&serial&&live;}bool operator==(const H& b)const noexcept{return id==b.id&&serial==b.serial;}};
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
int main(){
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    for(uint16_t side:{uint16_t(128),uint16_t(256)})for(uint8_t np:{uint8_t(9),uint8_t(10)}){
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=42;cfg.seed=847;
        const auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
        A::j3wire::Identity identity{cfg,reg,9,9,{{0,0},1,2},*active,true};
        auto profile=J::gp050profile::make(identity,np,2);CHECK(profile);
        D::Scope scope{D::Exact("session"),9,*profile};D::GrantRegistry<H> grants(scope,1,true);
        const D::Time now{1000,D::Clock::time_point(std::chrono::seconds(100))};
        std::string hex;for(auto b:*profile){hex+="0123456789abcdef"[b>>4];hex+="0123456789abcdef"[b&15];}
        std::string rows;for(uint64_t i=1;i<=5;++i){
            if(i!=1)rows+=",";
            rows+="{\"id\":\"g"+std::to_string(i)+"\",\"subject\":\"2\",\"generation\":\""+std::to_string(i)+"\",\"previousPawnGeneration\":\""+(i==5?std::string("8"):std::string("0"))+"\",\"expiresUtc\":\"1100\",\"kind\":\""+(i==5?std::string("ReconnectExisting"):std::string("JoinNew"))+"\",\"revoked\":false}";
        }
        const auto doc="{\"version\":1,\"session\":\"session\",\"domainEpoch\":\"9\",\"profile\":\""+hex+"\",\"grants\":["+rows+"]}";
        CHECK(grants.load(doc,now));J::NativePeerRegistry<H> native(9,64,J::DeveloperNativePolicy{});
        auto host=native.reserveDeveloperHost(grants,{1,1});CHECK(host);
        CHECK(native.attach(*host,{{1,1},{2,1},{3,1},{4,1}}));
        auto reserve=[&](uint64_t i,bool reconnect=false){
            H ch{10,i};const auto id=D::Exact("g"+std::to_string(i));
            const auto bind=grants.bind(id,ch,scope,{{D::DeveloperIssuer,2},reconnect?D::Life::Retired:D::Life::NeverAdmitted,reconnect?8u:0u,true},now);
            CHECK(bind.code==D::BindCode::Fresh&&bind.ticket);
            auto pc=native.reserveDeveloper(grants,*bind.ticket,ch,now);CHECK(pc);
            return std::pair{*bind.ticket,*pc};
        };
        // Failure before Super::Login returns: close exact native row, no spawn.
        auto [t1,p1]=reserve(1);
        D::LoginHandoff<H> a(t1,p1,D::LoginMode::InitialPair,p1.incarnation,p1.incarnation,now.steady);
        CHECK(a.stage()==D::LoginStage::Reserved);
        CHECK(!a.spawnAllowed(t1.channel,{11,1},now.steady));
        CHECK(!a.cancel(p1,{10,2}));
        CHECK(native.close(p1,{10,1,false}));CHECK(grants.revoke(t1,{10,1,false}));
        CHECK(a.cancel(p1,{10,1,false}));CHECK(!a.cancel(p1,{10,1,false}));
        // Timeout after controller creation before possession, no renewed budget.
        auto [t2,p2]=reserve(2);
        D::LoginHandoff<H> b(t2,p2,D::LoginMode::InitialPair,p2.incarnation,p2.incarnation,now.steady);
        CHECK(!b.recordController(p1,t2.channel,{11,2},now.steady));
        CHECK(b.recordController(p2,t2.channel,{11,2},now.steady));
        CHECK(!b.recordController(p2,t2.channel,{11,2},now.steady));
        CHECK(b.spawnAllowed(t2.channel,{11,2},now.steady));
        CHECK(!b.spawnAllowed(t2.channel,{11,3},now.steady));
        CHECK(b.spawnExpired(now.steady+D::LoginSpawnBudget));
        CHECK(!b.spawnAllowed(t2.channel,{11,2},now.steady+D::LoginSpawnBudget));
        CHECK(native.close(p2,{10,2,false}));CHECK(grants.revoke(t2,{10,2,false}));CHECK(b.cancel(p2,{10,2,false}));
        // Exact attach then failed activation, cancellation preserves new row.
        auto [t3,p3]=reserve(3);
        D::LoginHandoff<H> c(t3,p3,D::LoginMode::InitialPair,p3.incarnation,p3.incarnation,now.steady);
        CHECK(c.recordController(p3,t3.channel,{11,3},now.steady));
        J::NativeObjects<H> o3{{10,3},{11,3},{12,3},{13,3}};
        const auto pp3=native.attach(p3,o3);CHECK(pp3);
        CHECK(c.recordAttachment(p3,o3,*pp3,now.steady));
        CHECK(grants.consume(t3,t3.channel,now));
        CHECK(!c.published(p3,o3));CHECK(c.handToOwner(p3,o3));
        CHECK(!c.handToOwner(p3,o3));CHECK(c.pendingActivation(p3,o3));
        CHECK(native.close(p3,{10,3,false}));CHECK(grants.revoke(t3,{10,3,false}));CHECK(c.cancel(p3,{10,3,false}));
        // No earlier callback can modify the fresh successor.
        auto [t4,p4]=reserve(4);
        D::LoginHandoff<H> x(t4,p4,D::LoginMode::InitialPair,p4.incarnation,p4.incarnation,now.steady);
        CHECK(!x.cancel(p3,{10,3,false}));CHECK(!x.recordController(p3,t3.channel,{11,4},now.steady));
        CHECK(x.recordController(p4,t4.channel,{11,4},now.steady));
        J::NativeObjects<H> o4{{10,4},{11,4},{12,4},{13,4}};
        const auto pp4=native.attach(p4,o4);CHECK(pp4);
        CHECK(!x.recordAttachment(p4,o3,*pp4,now.steady));
        CHECK(x.recordAttachment(p4,o4,*pp4,now.steady));CHECK(!x.recordAttachment(p4,o4,*pp4,now.steady));
        CHECK(grants.consume(t4,t4.channel,now));
        CHECK(x.handToOwner(p4,o4));CHECK(grants.admissionLive(t4,t4.channel,now));
        CHECK(x.published(p4,o4));CHECK(!x.cancel(p4,t4.channel));CHECK(!x.published(p4,o4));
        CHECK(native.close(p4,{10,4,false})); // normal actual owner retirement
        auto [t5,p5]=reserve(5,true);
        bool rejected=false;try{D::LoginHandoff<H> invalid(t5,p5,D::LoginMode::LiveDomain,77,8,now.steady);}catch(const std::invalid_argument&){rejected=true;}
        CHECK(rejected);D::LoginHandoff<H> live(t5,p5,D::LoginMode::LiveDomain,77,9,now.steady);
        CHECK(live.logicalSerial()==77&&live.generation()==9&&live.mode()==D::LoginMode::LiveDomain);
        CHECK(live.recordController(p5,t5.channel,{11,5},now.steady));
        CHECK(!live.cancel(p4,t4.channel));
        CHECK(native.close(p5,t5.channel));CHECK(grants.revoke(t5,t5.channel));CHECK(live.cancel(p5,t5.channel));
        std::cout<<"A2 handoff profile "<<side<<" NP"<<unsigned(np)<<" PASS\n";
    }
    std::cout<<"A2 exact pre-login handoff PASS "<<checks<<" checks; actual UE channel NOT_RUN\n";
}
