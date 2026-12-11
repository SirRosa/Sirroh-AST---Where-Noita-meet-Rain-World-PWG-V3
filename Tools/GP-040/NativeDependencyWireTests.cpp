// CP380: focused wire regression; does not execute old traversal suites.
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"
#include <iostream>
#include <cstdlib>
#include <vector>
namespace C=d32::terrain::j3;
namespace TW=C::traversalwire;
namespace W=d32::wire;
namespace T=pwg::traversal;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;return EXIT_FAILURE;}}while(false)
static unsigned checks=0;
int main(){
    C::TerrainActionDependency d;
    d.scope={17,9,1,1};d.sequence=2;d.start=10;d.expires=20;
    d.definition=1;d.definitionRevision=1;d.asset=1;d.assetRevision=1;d.profile=6;
    d.initial=C::TerrainStartClip{1,0.,1.};
    C::NativeActionTarget32 n;
    auto& a=n.activation;auto& c=a.content;
    c.request={17,9,9,1};c.baseTx=0;c.nextTx=1;c.job=1;c.geometryRevision=1;
    c.origin={{0,0},1,2};c.digest[0]=1;
    a.completedDomainTick=0;a.activationTick=1;a.nativeOutputFrame=1;
    n.body={9,3};n.ref={T::Source::Body,3,9,1,1,.25};
    n.shapeRevision=1;n.capabilities=1;n.localAnchor={-20,10};
    d.nativeFront=n;
    constexpr auto Mode=W::TraversalReceipt::Version2Owners;
    CHECK(!TW::encode(d));
    const auto bytes=TW::encode(d,Mode);CHECK(bytes);
    CHECK(bytes->size()==TW::HeaderBytes+TW::StartBytes+TW::NativeFrontBytes);
    CHECK(!TW::decode(*bytes));CHECK(!TW::decodeReachPreview(*bytes));
    const auto decoded=TW::decode(*bytes,Mode);CHECK(decoded&&decoded->nativeFront);
    CHECK(decoded->nativeFront->body==n.body&&d32::sameRef(decoded->nativeFront->ref,n.ref));
    CHECK(decoded->nativeFront->activation==a&&decoded->nativeFront->capabilities==1);
    CHECK(decoded->nativeFront->localAnchor.x==-20&&decoded->nativeFront->localAnchor.z==10);
    CHECK(TW::encode(*decoded,Mode)==bytes);
    auto truncated=*bytes;truncated.pop_back();CHECK(!TW::decode(truncated,Mode));
    auto trailing=*bytes;trailing.push_back(0);CHECK(!TW::decode(trailing,Mode));
    auto bad=d;bad.nativeFront->ref.bundle=2;CHECK(!TW::encode(bad,Mode));
    bad=d;bad.nativeFront->body.epoch=8;CHECK(!TW::encode(bad,Mode));
    bad=d;bad.nativeFront->capabilities=0;CHECK(!TW::encode(bad,Mode));
    bad=d;bad.initial.reset();CHECK(!TW::encode(bad,Mode));
    bad=d;bad.nativeFront->ref.source=T::Source::Terrain;CHECK(!TW::encode(bad,Mode));
    bad=d;bad.targets[0].emplace();CHECK(!TW::encode(bad,Mode));
    bad=d;bad.nativeFront->ref={T::Source::POI,42,2,1,4,.5};
    const auto poi=TW::encode(bad,Mode);CHECK(poi);
    CHECK(!TW::decode(*poi));
    CHECK(TW::decode(*poi,Mode)->nativeFront->ref.owner==42);
    // Syntax-only fixture. The real terrain/physical owner is independently
    // tested by Vault12OwnerSeam and Vault13NP10Owner; never infer reach or clearance from these bytes.
    auto target=[&](int left,int right,int z,uint64_t parameter){
        T::TerrainTargetDescriptor t;
        t.activation=a;
        t.run.a={right,z};t.run.b={left,z};t.run.ghostBefore={right,z-3};t.run.ghostAfter={left,z-3};t.run.direction=2;
        t.feature.fieldEpoch=c.request.fieldEpoch;t.feature.owner={0,0};t.feature.start=t.run.a;t.feature.direction=2;t.feature.originRevision=c.origin.revision;
        for(int zoff=-1;zoff<=1;++zoff)for(int xoff=-1;xoff<=1;++xoff){
            auto& h=t.feature.halo[size_t((zoff+1)*3+xoff+1)];h.key={xoff,zoff};h.epoch=c.request.fieldEpoch;h.revision=1;
        }
        t.parameter=parameter;return t;
    };
    for(uint64_t type:{7u,8u,9u,10u,12u,13u})for(int side:{-1,1})for(double pos:(type==9||type==10)?std::vector<double>{0.,.45,double(.45f)}:std::vector<double>{double(.4f),double(.5f)}){
        auto v=d;v.nativeFront.reset();v.asset=type;v.definition=2*type+uint64_t(side>0);v.expires=v.start+300;
        v.initial=C::TerrainStartClip{1,pos,1.};
        v.targets[0]=target(0,(type==7||type==8||type==9||type==10)?2:5,9,side>0?0:T::ParameterOne);
        v.targets[1]=target(0,(type==7||type==8||type==9||type==10)?2:5,9,side>0?T::ParameterOne:0);
        v.targets[2]=target(-120,120,0,T::ParameterOne/2);
        CHECK(C::vaultRunDependencyShape(v));CHECK(C::vaultRunStartSpeed(pos,type)==((type==9||type==10)?300.:165.));
        const auto legacy=TW::encode(v),modern=TW::encode(v,Mode);CHECK(legacy&&modern&&legacy==modern);
        CHECK(TW::decode(*legacy)&&TW::decode(*modern,Mode));
        CHECK(TW::decode(*legacy)->initial->position==pos&&TW::decode(*modern,Mode)->initial->position==pos);
        CHECK(TW::encode(*TW::decode(*legacy))==legacy&&TW::encode(*TW::decode(*modern,Mode),Mode)==modern);
        CHECK(!TW::decodeReachPreview(*legacy)&&!TW::encodeReachPreview(v));
        auto wrong=v;wrong.initial->position=std::nextafter(pos,1.);CHECK(!TW::encode(wrong)&&!TW::encode(wrong,Mode));
        wrong=v;wrong.initial->position=(type==9||type==10)?double(.4f):0.;CHECK(!TW::encode(wrong));
        wrong=v;wrong.initial->rate=.5;CHECK(!TW::encode(wrong));
        wrong=v;wrong.initial->section=2;CHECK(!TW::encode(wrong));
        wrong=v;wrong.expires=wrong.start+299;CHECK(!TW::encode(wrong));
        wrong=v;wrong.expires=wrong.start+301;CHECK(!TW::encode(wrong));
        wrong=v;wrong.definition=2*type+uint64_t(side<0);CHECK(!TW::encode(wrong));
        wrong=v;wrong.targets[1]=wrong.targets[0];CHECK(!TW::encode(wrong));
        wrong=v;wrong.targets[2].reset();CHECK(!TW::encode(wrong));
        wrong=v;wrong.targets[2]->parameter=0;CHECK(!TW::encode(wrong));
        wrong=v;wrong.targets[3]=wrong.targets[2];CHECK(!TW::encode(wrong));
        wrong=v;wrong.targets[0]->run.ghostBefore.z+=1;
        wrong.targets[0]->run.ghostAfter.z+=1;CHECK(!TW::encode(wrong));
        wrong=v;wrong.nativeFront=n;CHECK(!TW::encode(wrong,Mode));
        wrong=v;wrong.targets={};wrong.nativeFront=n;CHECK(!TW::encode(wrong,Mode));
        wrong=v;wrong.asset=14;CHECK(!TW::encode(wrong));
        for(uint64_t other:{7u,8u,9u,10u,12u,13u})if(other!=type){wrong=v;wrong.asset=other;CHECK(!TW::encode(wrong)&&!TW::encode(wrong,Mode));}
        // New type must not widen the original run variant's start policy.
        CHECK((type==9||type==10)?C::vaultRunStartSpeed(pos,15)==(pos==0.?150.:300.):!C::vaultRunStartSpeed(pos,15));
        std::cout<<"VAULT_WIRE type="<<type<<" side="<<side<<" start="<<pos<<" bytes="<<legacy->size()<<" PASS\n";
    }
    for(uint64_t type:{9u,10u,14u,15u}){
        CHECK(C::vaultRunStartSpeed(double(.45f),type)==300.);
        CHECK(C::vaultRunStartSpeed(.45,type)==300.);
        CHECK(!C::vaultRunStartSpeed(double(std::nextafter(.45f,0.f)),type));
        CHECK(!C::vaultRunStartSpeed(double(std::nextafter(.45f,1.f)),type));
        CHECK(!C::vaultRunStartSpeed(std::nextafter(.45,0.),type));
        CHECK(!C::vaultRunStartSpeed(std::nextafter(.45,1.),type));
    }
    for(uint64_t type:{7u,8u,12u,13u}){
        CHECK(!C::vaultRunStartSpeed(.45,type));
        CHECK(!C::vaultRunStartSpeed(double(.45f),type));
    }
    std::cout<<"PASS "<<checks<<" native dependency wire checks\n";
    return EXIT_SUCCESS;
}
