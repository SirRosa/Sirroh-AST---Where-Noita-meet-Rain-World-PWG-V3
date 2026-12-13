#include "Physics2D/GP020Terrain/J3GP050Negotiation32.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Persistence/F5Journal.h"
#include "Integration/GP050ToolIntake.h"
#include <iostream>
#include <cstdlib>
namespace M=d32::terrain::j3::gp050profile;
namespace F=pwg::field;
namespace A=F::a2;
namespace R=A::f5;
static unsigned checks=0;
#define CHECK(x) do { ++checks; if(!(x)) { std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<"\n";std::exit(1); } } while(false)
int main(){
    using M::Result;
    auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true},{123,3,1,2800,32,1,0,true}});
    auto changedRegistry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true},{123,3,1,2801,32,1,0,true}});
    CHECK(registry&&changedRegistry);
    pwg::gp050::ValidatedIntent intent{};
    intent.key={7,"server-connection",3,1,"server-session",9};
    CHECK(pwg::gp050::keyOf(intent.key).scope.connectionIncarnation.valid());
    CHECK(pwg::gp050::canonicalPayload(intent).size()==52);
    for(uint16_t side:{uint16_t(128),uint16_t(256)}){
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=42;cfg.seed=847;
        const auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
        A::j3wire::Identity id{cfg,registry,9,9,{{0,0},1,2},*active,true};
        CHECK(id.valid()&&R::format(id)==2);
        for(uint8_t np:{uint8_t(9),uint8_t(10),uint8_t(11)}){
            const auto offer=M::make(id,np,R::format(id));CHECK(offer);
            CHECK(M::match(id,np,R::format(id),*offer)==Result::Accepted);
            // Reject every single-byte alteration in fixed envelope, not only
            // malformed headers. No fallback to legacy because bytes match size.
            for(size_t pos=0;pos<M::Bytes;++pos){
                auto corrupt=*offer;corrupt[pos]^=1;
                CHECK(M::match(id,np,R::format(id),corrupt)!=Result::Accepted);
            }
            for(size_t n=0;n<M::Bytes;++n)
                CHECK(M::match(id,np,R::format(id),std::span(*offer).first(n))==Result::Malformed);
            std::vector<uint8_t> extra(offer->begin(),offer->end());extra.push_back(0);
            CHECK(M::match(id,np,R::format(id),extra)==Result::Malformed);
            auto flip=[&](size_t pos){auto bytes=*offer;bytes[pos]^=1;return M::match(id,np,R::format(id),bytes);};
            CHECK(flip(4)==Result::Profile);CHECK(flip(6)==Result::Intent);
            CHECK(flip(8)==Result::Durable);CHECK(flip(10)==Result::Field);
            CHECK(flip(12)==Result::Schema);CHECK(flip(16)==Result::Action);
            CHECK(flip(17)==Result::Policy);CHECK(flip(18)==Result::Identity);CHECK(flip(50)==Result::Closure);
            for(uint8_t other:{uint8_t(9),uint8_t(10),uint8_t(11)})
                if(other!=np)CHECK(M::match(id,other,R::format(id),*offer)==Result::Action);
            CHECK(!M::make(id,5,R::format(id)));
            CHECK(!M::make(id,np,1));CHECK(!M::make(id,np,3));
            auto wrong=id;wrong.generalizedMaterials=false;
            CHECK(R::format(wrong)==1);CHECK(!M::make(wrong,np,R::format(wrong)));
            CHECK(M::match(wrong,np,R::format(wrong),*offer)==Result::LocalUnsupported);
            wrong=id;wrong.config.schema++;CHECK(!M::make(wrong,np,R::format(wrong)));
            wrong=id;wrong.config.generatorVersion++;CHECK(M::match(wrong,np,R::format(wrong),*offer)==Result::Identity);
            wrong=id;wrong.config.generatorHash++;CHECK(M::match(wrong,np,R::format(wrong),*offer)==Result::Identity);
            wrong=id;wrong.config.seed++;CHECK(M::match(wrong,np,R::format(wrong),*offer)==Result::Identity);
            wrong=id;wrong.registry=changedRegistry;CHECK(M::match(wrong,np,R::format(wrong),*offer)==Result::Identity);
            wrong=id;auto other=A::scaledfixture::SelectFixture(wrong.config,side==128?256:128);CHECK(other);
            wrong.active=*other;CHECK(M::match(wrong,np,R::format(wrong),*offer)==Result::Identity);
            wrong=id;auto subset=A::ActiveSet::create(cfg,{{0,0}},512);CHECK(subset);
            wrong.active=*subset;CHECK(M::match(wrong,np,R::format(wrong),*offer)==Result::Closure);
            std::cout<<"product profile "<<side<<" NP"<<unsigned(np)<<" F5v"<<R::format(id)<<" PASS\n";
        }
    }
    std::cout<<"M1 portable version policy PASS "<<checks<<" checks; network callsite NOT_RUN\n";
}
