// GP050-D: C22 baseline only. No new handshake or ABI is tested here.
#include "Physics2D/GP020Terrain/J3VersionedAdmission32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "WorldField/J3FieldWireA.h"
#include "WorldField/ScaledFixtureA.h"
#include <iostream>
#include <cstdlib>
namespace C=d32::terrain::j3;
namespace W=d32::wire;
namespace F=pwg::field;
namespace J=F::a2::j3wire;
static unsigned checks=0;
#define CHECK(x) do { ++checks; if(!(x)) { std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<"\n"; std::exit(1); } } while(false)
int main(){
    CHECK(C::compatibleRejoin(C::SessionRejoinProfile,C::SessionRejoinProfile));
    for(unsigned version=0;version<256;++version){
        auto peer=C::SessionRejoinProfile;peer.version=static_cast<uint8_t>(version);
        CHECK(C::compatibleRejoin(C::SessionRejoinProfile,peer)==(version==C::RejoinVersion));
    }
    auto bad=C::SessionRejoinProfile;bad.magic^=1;
    CHECK(!C::compatibleRejoin(C::SessionRejoinProfile,bad));
    CHECK(!C::compatibleRejoin(bad,C::SessionRejoinProfile));
    for(unsigned n=0;n<256;++n){
        const auto protocol=static_cast<uint8_t>(n);
        auto p=C::npProfile(protocol);auto t=C::npTransport(protocol);
        const bool recognized=n==3||n==5||n==6||n==7||n==8||n==9||n==10;
        CHECK(bool(p)==recognized&&bool(t)==recognized);
        if(recognized) CHECK(C::npProtocol(*p,*t,C::npTraversal(protocol))==protocol);
    }
    CHECK(C::npTraversal(9)==W::TraversalReceipt::Version1);
    CHECK(C::npTraversal(10)==W::TraversalReceipt::Version2Owners);
    CHECK(C::npProtocol(W::Profile::Attached,W::transport::Profile::Scaled,W::TraversalReceipt::Version1)==0);
    CHECK(J::version(F::a2::ActiveSet::legacy())==1);
    for(uint16_t side:{uint16_t(128),uint16_t(256)}){
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=42;cfg.seed=847;
        auto active=F::a2::scaledfixture::SelectFixture(cfg,side);
        CHECK(active);CHECK(J::version(*active)==2);
        auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        CHECK(reg);
        const auto base=J::identityHash(cfg,*reg);
        auto changed=cfg;changed.generatorVersion++;CHECK(J::identityHash(changed,*reg)!=base);
        changed=cfg;changed.generatorHash++;CHECK(J::identityHash(changed,*reg)!=base);
        changed=cfg;changed.schema++;CHECK(J::identityHash(changed,*reg)!=base);
        changed=cfg;changed.seed++;CHECK(J::identityHash(changed,*reg)!=base);
        changed=cfg;changed.cellCmNumerator++;CHECK(J::identityHash(changed,*reg)!=base);
        auto different=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2600,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        CHECK(different);CHECK(J::identityHash(cfg,*different)!=base);
        std::cout<<"field profile "<<side<<" identity sensitivity PASS\n";
    }
    std::cout<<"C22 baseline PASS "<<checks<<" checks; GP050 negotiation NOT_RUN\n";
}
