// CP53: reproduce the exact CP52 failed grant append against the actual
// production parser, without logging or persisting grant selectors.
#define PWG_GP050_PORTABLE_TEST 1
#include "Physics2D/GP020Terrain/J3DeveloperGrants32.h"
#include "Physics2D/GP020Terrain/J3NativeRegistry32.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <cstdlib>
namespace J=d32::terrain::j3;
namespace G=J::developer;
struct Handle{uint64_t id=0;bool valid()const noexcept{return id!=0;}bool operator==(const Handle&)const=default;};
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
int main(int argc,char** argv){
    CHECK(argc==2);
    std::ifstream in(argv[1],std::ios::binary);CHECK(bool(in));
    const std::string failed{std::istreambuf_iterator<char>(in),{}};
    CHECK(!failed.empty()&&failed.size()<G::MaxDeveloperGrantFileBytes);
    CHECK(!G::Parser(failed).parse()); // exact rejected native pilot file
    const std::string generation="\"generation\": \"1\"";
    const auto first=failed.find(generation),second=failed.find(generation,first+generation.size());
    CHECK(first!=std::string::npos&&second!=std::string::npos&&failed.find(generation,second+generation.size())==std::string::npos);
    std::string fixed=failed;fixed.replace(second,generation.size(),"\"generation\": \"2\"");
    const auto parsed=G::Parser(fixed).parse();
    CHECK(parsed&&parsed->count==2);
    const auto& a=parsed->grants[0];const auto& b=parsed->grants[1];
    CHECK(a.subject==2&&a.grantGeneration==1&&a.kind==G::Kind::JoinNew&&a.previousPawnGeneration==0);
    CHECK(b.subject==3&&b.grantGeneration==2&&b.kind==G::Kind::JoinNew&&b.previousPawnGeneration==0&&a.id!=b.id);
    // Original first row remains unchanged, and the new row is appended.
    const auto endFirst=fixed.find('}',first);
    CHECK(endFirst!=std::string::npos&&endFirst<second);
    const std::string initial=fixed.substr(0,endFirst+1)+"]}";
    const auto orig=G::Parser(initial).parse();
    CHECK(orig&&orig->count==1&&orig->grants[0]==a&&orig->scope==parsed->scope);
    const auto utc=std::min(a.expiresUtc,b.expiresUtc)-30;
    const G::Time now{utc,G::Clock::time_point(std::chrono::seconds(100))};
    G::GrantRegistry<Handle> grants(parsed->scope,1,true);
    CHECK(grants.load(initial,now)&&grants.size()==1);
    J::NativePeerRegistry<Handle> native(parsed->scope.domainEpoch,64,J::DeveloperNativePolicy{});
    const auto host=native.reserveDeveloperHost(grants,{1});CHECK(host&&native.attach(*host,{{1},{2},{3},{4}}));
    const auto bindFirst=grants.bind(a.id,{5},parsed->scope,native.developerLifecycle<G::Lifecycle>({G::DeveloperIssuer,2},true),now);
    CHECK(bindFirst.code==G::BindCode::Fresh&&bindFirst.ticket);
    const auto firstPeer=native.reserveDeveloper(grants,*bindFirst.ticket,{5},now);CHECK(firstPeer);
    J::NativeObjects<Handle> firstObjects{{5},{6},{7},{8}};
    CHECK(native.attach(*firstPeer,firstObjects));
    CHECK(grants.consume(*bindFirst.ticket,{5},now)&&native.publishDeveloper(*firstPeer,firstObjects));
    CHECK(native.close(*firstPeer,{5})&&native.confirmDeveloperRetired(*firstPeer,{5}));
    CHECK(!grants.load(failed,now)&&grants.size()==1);
    CHECK(grants.load(fixed,now)&&grants.size()==2);
    CHECK(!grants.bind(a.id,{9},parsed->scope,native.developerLifecycle<G::Lifecycle>({G::DeveloperIssuer,2},true),now).ticket);
    const auto bindNew=grants.bind(b.id,{9},parsed->scope,native.developerLifecycle<G::Lifecycle>({G::DeveloperIssuer,3},true),now);
    CHECK(bindNew.code==G::BindCode::Fresh&&bindNew.ticket&&bindNew.ticket->grantGeneration==2);
    const auto nextPeer=native.reserveDeveloper(grants,*bindNew.ticket,{9},now);
    CHECK(nextPeer&&nextPeer->principal.subject==3&&nextPeer->incarnation>firstPeer->incarnation);
    std::cout<<"CP53_ACTUAL_GRANT_APPEND "<<checks<<"/"<<checks<<" PASS\n";
}
