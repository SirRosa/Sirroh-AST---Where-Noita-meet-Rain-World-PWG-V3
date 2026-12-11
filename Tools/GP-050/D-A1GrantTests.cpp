#include "Physics2D/GP020Terrain/J3DeveloperGrants32.h"
#include "Physics2D/GP020Terrain/J3DeveloperNetwork32.h"
#include "Physics2D/GP020Terrain/J3DeveloperGrantFileWin32.h"
#include <fstream>
#include "WorldField/ScaledFixtureA.h"
#include <iostream>
#include <cstdlib>
namespace D=d32::terrain::j3::developer;
namespace F=pwg::field;
namespace A=F::a2;
struct Handle {uint64_t object=0,serial=0;bool live=true;bool valid()const noexcept{return object&&serial&&live;}bool operator==(const Handle& b)const noexcept{return object==b.object&&serial==b.serial;}};
using Registry=D::GrantRegistry<Handle>;
static unsigned checks=0;
#define CHECK(x) do { ++checks; if(!(x)) {std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";std::exit(1);} } while(false)
static std::string hex(const D::Profile& p){std::string s;for(auto b:p){s+="0123456789abcdef"[b>>4];s+="0123456789abcdef"[b&15];}return s;}
static std::string row(std::string id,uint64_t subject,uint64_t generation,uint64_t previous,uint64_t expires,bool revoke=false){
    return "{\"id\":\""+id+"\",\"subject\":\""+std::to_string(subject)+"\",\"generation\":\""+std::to_string(generation)+"\",\"previousPawnGeneration\":\""+std::to_string(previous)+"\",\"expiresUtc\":\""+std::to_string(expires)+"\",\"kind\":\""+(previous?"ReconnectExisting":"JoinNew")+"\",\"revoked\":"+(revoke?"true":"false")+"}";
}
static std::string doc(const D::Scope& s,std::string rows){
    return "{\"version\":1,\"session\":\""+std::string(s.session.value.data(),s.session.bytes)+"\",\"domainEpoch\":\""+std::to_string(s.domainEpoch)+"\",\"profile\":\""+hex(s.profile)+"\",\"grants\":["+rows+"]}";
}
static D::Lifecycle life(uint64_t s,D::Life l,uint64_t g=0,bool slot=true){return {{D::DeveloperIssuer,s},l,g,slot};}
static D::Time now(uint64_t utc=1000,uint64_t steady=100){return {utc,D::Clock::time_point(std::chrono::seconds(steady))};}
static D::BindResult<Handle> bind(Registry& r,const char* id,Handle h,const D::Scope& s,D::Lifecycle l,D::Time t=now()){return r.bind(D::Exact(id),h,s,l,t);}
int main(){
    const auto local=D::NetworkScope::make(false,"");CHECK(local);
    CHECK(local->accepts(D::IPv4{127,0,0,1}));CHECK(!local->accepts(D::IPv4{127,0,0,2}));
    CHECK(!local->accepts(D::IPv4{192,168,0,2}));CHECK(!local->accepts(D::IPv4{8,8,8,8}));
    std::array<uint8_t,16> v6{};v6[15]=1;CHECK(local->accepts(v6));v6[0]=0xff;CHECK(!local->accepts(v6));
    v6={};v6[10]=v6[11]=255;v6[12]=127;v6[15]=1;CHECK(local->accepts(v6));
    CHECK(!D::NetworkScope::make(true,""));CHECK(!D::NetworkScope::make(false,"10.0.0.1"));
    CHECK(!D::NetworkScope::make(true,"8.8.8.8"));CHECK(!D::NetworkScope::make(true,"10.0.0.1;10.0.0.1"));
    CHECK(!D::NetworkScope::make(true,"10.0.0.01"));CHECK(!D::NetworkScope::make(true,"10.0.0.*"));
    const auto lan=D::NetworkScope::make(true,"192.168.0.2;172.31.0.1;10.1.2.3");CHECK(lan);
    CHECK(lan->accepts(D::IPv4{192,168,0,2}));CHECK(lan->accepts(D::IPv4{172,31,0,1}));
    CHECK(!lan->accepts(D::IPv4{192,168,0,3}));CHECK(!lan->accepts(D::IPv4{172,32,0,1}));
    v6[12]=10;v6[13]=1;v6[14]=2;v6[15]=3;CHECK(lan->accepts(v6));
    // Actual Windows read from a new isolated scratch path, no project Saved.
    const auto scratch=std::filesystem::temp_directory_path()/("GP050-D-A1-"+std::to_string(::GetCurrentProcessId()));
    const auto folder=scratch/"GP050",path=folder/"DeveloperGrants.json";
    CHECK(std::filesystem::create_directories(folder));
    CHECK(!D::readGrantFile(path));
    auto write=[&](std::string_view bytes){std::ofstream f(path,std::ios::binary|std::ios::trunc);f.write(bytes.data(),std::streamsize(bytes.size()));f.close();CHECK(bool(f));};
    write("");CHECK(!D::readGrantFile(path));
    write(std::string(D::MaxDeveloperGrantFileBytes+1,'x'));CHECK(!D::readGrantFile(path));
    write(std::string(D::MaxDeveloperGrantFileBytes,'a'));const auto max=D::readGrantFile(path);CHECK(max&&max->size()==D::MaxDeveloperGrantFileBytes);
    CHECK(!D::readGrantFile(std::filesystem::path("GP050/DeveloperGrants.json")));
    CHECK(!D::readGrantFile(folder/"other.json"));
    auto materials=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    for(uint16_t side:{uint16_t(128),uint16_t(256)}){
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=42;cfg.seed=847;
        const auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
        A::j3wire::Identity identity{cfg,materials,9,9,{{0,0},1,2},*active,true};
        for(uint8_t np:{uint8_t(9),uint8_t(10)}){
            const auto profile=d32::terrain::j3::gp050profile::make(identity,np,2);CHECK(profile);
            const D::Scope scope{D::Exact("session-123"),9,*profile};
            const auto first=row("first",17,1,0,1100), second=row("second",17,2,31,1150), other=row("other",18,3,0,1150);
            const auto content=doc(scope,first);
            const auto opts="?Name=Peer?PWGv3GrantId=first?PWGv3M1Profile="+hex(scope.profile);
            const auto travel=D::parseTravel(opts);CHECK(travel&&travel->grant==D::Exact("first")&&travel->profile==scope.profile);
            CHECK(!D::parseTravel(opts+"?PWGv3GrantId=other"));
            CHECK(!D::parseTravel(opts+"?pwgv3m1profile="+hex(scope.profile)));
            CHECK(!D::parseTravel("?PWGv3GrantId=first"));
            CHECK(!D::parseTravel("?PWGv3GrantId=first?PWGv3M1Profile=invalid"));
            CHECK(!D::parseTravel(std::string(4097,'x')));
            CHECK(D::parseProfile(hex(scope.profile))==scope.profile);
            Registry disabled(scope,1,false);CHECK(!disabled.load(content,now()));CHECK(!bind(disabled,"first",{1,1},scope,life(17,D::Life::NeverAdmitted)).ticket);
            write(content);const auto loaded=D::readGrantFile(path);CHECK(loaded&&*loaded==content);
            Registry r(scope,1,true);CHECK(r.load(*loaded,now()));CHECK(r.size()==1);
            CHECK(!bind(r,"missing",{1,1},scope,life(17,D::Life::NeverAdmitted)).ticket);
            CHECK(!bind(r,"first",{1,1,false},scope,life(17,D::Life::NeverAdmitted)).ticket);
            CHECK(!bind(r,"first",{1,1},scope,life(17,D::Life::Occupied)).ticket);
            CHECK(!bind(r,"first",{1,1},scope,life(17,D::Life::Retired,31)).ticket);
            CHECK(!bind(r,"first",{1,1},scope,life(17,D::Life::NeverAdmitted,0,false)).ticket);
            CHECK(!bind(r,"first",{1,1},scope,life(18,D::Life::NeverAdmitted)).ticket);
            auto mismatch=scope;mismatch.domainEpoch++;
            CHECK(!bind(r,"first",{1,1},mismatch,life(17,D::Life::NeverAdmitted)).ticket);
            mismatch=scope;mismatch.profile[18]^=1;
            CHECK(!bind(r,"first",{1,1},mismatch,life(17,D::Life::NeverAdmitted)).ticket);
            mismatch=scope;mismatch.session=D::Exact("different");
            CHECK(!bind(r,"first",{1,1},mismatch,life(17,D::Life::NeverAdmitted)).ticket);
            const auto a=bind(r,"first",{1,1},scope,life(17,D::Life::NeverAdmitted));
            CHECK(a.code==D::BindCode::Fresh&&a.ticket&&a.ticket->source==D::Source::Developer);
            const auto dupe=bind(r,"first",{1,1},scope,life(17,D::Life::Occupied));
            CHECK(dupe.code==D::BindCode::AlreadyBound&&dupe.ticket==a.ticket);
            CHECK(!bind(r,"first",{1,2},scope,life(17,D::Life::NeverAdmitted)).ticket);
            CHECK(!r.consume(*a.ticket,{1,2},now()));
            auto forged=*a.ticket;forged.grantGeneration++;
            CHECK(!r.consume(forged,{1,1},now()));
            CHECK(r.consume(*a.ticket,{1,1},now()));
            CHECK(r.admissionLive(*a.ticket,{1,1},now()));
            CHECK(!r.consume(*a.ticket,{1,1},now()));
            CHECK(!bind(r,"first",{1,1},scope,life(17,D::Life::NeverAdmitted)).ticket);
            CHECK(r.load(doc(scope,first+","+second+","+other),now()));CHECK(r.size()==3);
            CHECK(!bind(r,"second",{1,2},scope,life(17,D::Life::Occupied,31)).ticket);
            CHECK(!bind(r,"second",{1,2},scope,life(17,D::Life::Retired,30)).ticket);
            CHECK(!bind(r,"second",{1,1},scope,life(17,D::Life::Retired,31)).ticket);
            const auto b=bind(r,"second",{1,2},scope,life(17,D::Life::Retired,31));
            CHECK(b.code==D::BindCode::Fresh&&b.ticket);
            CHECK(r.revoke(*a.ticket,{1,1,false})); // old exact ticket only
            CHECK(!r.revoke(*a.ticket,{1,1,false}));
            CHECK(r.pending(*b.ticket,{1,2},now()));
            CHECK(!r.revoke(*b.ticket,{1,1,false}));
            CHECK(r.revoke(*b.ticket,{1,2,false}));
            CHECK(!r.pending(*b.ticket,{1,2},now()));
            CHECK(!bind(r,"second",{1,3},scope,life(17,D::Life::Retired,31)).ticket);
            CHECK(!bind(r,"other",{1,2},scope,life(18,D::Life::NeverAdmitted)).ticket);
            const auto c=bind(r,"other",{1,3},scope,life(18,D::Life::NeverAdmitted));
            CHECK(c.code==D::BindCode::Fresh&&c.ticket);
            CHECK(!r.revoke(*b.ticket,{1,2,false}));
            CHECK(r.pending(*c.ticket,{1,3},now()));
            // operator revocation of exact bound row (not a resurrection)
            CHECK(r.load(doc(scope,first+","+second+","+row("other",18,3,0,1150,true)),now()));
            CHECK(!r.pending(*c.ticket,{1,3},now()));
            CHECK(!r.consume(*c.ticket,{1,3},now()));
            CHECK(!r.load(doc(scope,first+","+second+","+other),now()));
            CHECK(!r.load(content,now()));
            CHECK(!r.load(doc(scope,row("first",17,1,0,1200)+","+second+","+other),now()));
            CHECK(r.size()==3);
            r.close();CHECK(!r.load(content,now()));CHECK(!r.principalFor(D::Exact("first")));
            Registry expiry(scope,1,true);CHECK(expiry.load(content,now()));
            CHECK(!bind(expiry,"first",{1,1},scope,life(17,D::Life::NeverAdmitted),now(1100,100)).ticket);
            Registry steady(scope,1,true);CHECK(steady.load(content,now()));
            CHECK(!bind(steady,"first",{1,1},scope,life(17,D::Life::NeverAdmitted),now(1000,200)).ticket);
            Registry rollback(scope,1,true);CHECK(rollback.load(content,now()));
            CHECK(!bind(rollback,"first",{1,1},scope,life(17,D::Life::NeverAdmitted),now(999,101)).ticket);
            CHECK(!bind(rollback,"first",{1,1},scope,life(17,D::Life::NeverAdmitted),now(1001,99)).ticket);
            Registry boundExpiry(scope,1,true);CHECK(boundExpiry.load(content,now()));
            const auto exp=bind(boundExpiry,"first",{1,1},scope,life(17,D::Life::NeverAdmitted));CHECK(exp.ticket);
            CHECK(!boundExpiry.consume(*exp.ticket,{1,1},now(1100,200)));
            Registry barrier(scope,1,true);CHECK(barrier.load(content,now()));
            const auto attached=bind(barrier,"first",{2,1},scope,life(17,D::Life::NeverAdmitted));CHECK(attached.ticket);
            CHECK(barrier.consume(*attached.ticket,{2,1},now()));
            CHECK(barrier.admissionLive(*attached.ticket,{2,1},now()));
            CHECK(barrier.load(doc(scope,row("first",17,1,0,1100,true)),now()));
            CHECK(!barrier.admissionLive(*attached.ticket,{2,1},now()));
            Registry malformed(scope,1,true);
            CHECK(!malformed.load(doc(scope,row("host",1,1,0,1100)),now()));
            CHECK(!malformed.load(doc(scope,row("long",17,1,0,4601)),now()));
            CHECK(!malformed.load(doc(scope,first+","+first),now()));
            CHECK(!malformed.load(doc(scope,second+","+first),now()));
            CHECK(!malformed.load(doc(scope,first+","+row("other",18,1,0,1100)),now()));
            auto bad=content;bad.replace(bad.find("\"version\":1"),11,"\"version\":2");CHECK(!malformed.load(bad,now()));
            bad=content;bad.insert(bad.find("\"session\""),"\"version\":1,");CHECK(!malformed.load(bad,now()));
            bad=content;bad.replace(bad.find("\"17\""),4,"\"18446744073709551616\"");CHECK(!malformed.load(bad,now()));
            bad=content;bad.replace(bad.find("\"17\""),4,"\"017\"");CHECK(!malformed.load(bad,now()));
            CHECK(!malformed.load(content+" {}",now()));CHECK(!malformed.load(std::string(D::MaxDeveloperGrantFileBytes+1,' '),now()));
            for(size_t n=0;n<content.size();++n)CHECK(!malformed.load(std::string_view(content).substr(0,n),now()));
            std::string all;
            for(uint64_t i=1;i<=D::MaxDeveloperGrants;++i){if(!all.empty())all+=",";all+=row("g-"+std::to_string(i),100+i,i,0,1100);}
            CHECK(malformed.load(doc(scope,all),now()));CHECK(malformed.size()==64);
            CHECK(!malformed.load(doc(scope,all+","+row("extra",200,65,0,1100)),now()));CHECK(malformed.size()==64);
            std::cout<<"A1 profile "<<side<<" NP"<<unsigned(np)<<" PASS\n";
        }
    }
    CHECK(std::filesystem::remove(path));CHECK(std::filesystem::remove(folder));CHECK(std::filesystem::remove(scratch));
    std::cout<<"A1 portable grants + Windows local file + network policy PASS "<<checks<<" checks; actual UE channel NOT_RUN\n";
}
